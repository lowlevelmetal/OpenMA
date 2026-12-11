#include "game/gui/MAComponentDebugText.h"

#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/sprite/Sprite2DMgr.h"
#include "engine/text/TextManager.h"
#include "engine/text/TextWriter.h"
#include "engine/text/mgFont.h"
#include "game/audio/ChatterBox.h"
#include "game/world/World.h"
#include "moe/PropertyBag.h"

#include <algorithm>
#include <bit>
#include <format>

namespace ma::game {

namespace {

// wcslen: the characters before the first NUL.
std::size_t wideLength(std::u16string_view text) {
    const std::size_t nul = text.find(u'\0');
    return nul == std::u16string_view::npos ? text.size() : nul;
}

// The empty string slot 23 answers (0x0052ab14).
constexpr char16_t kEmptyText[1] = {0};

// The writer's shadow colour Initialize gives it (the floats at 0x0034ffd0).
constexpr std::array<float, 4> kShadowColour = {1.0f, 0.0f, 0.0f, 0.0f};

// MA 0x0021c700 TextManager::GetString on the World's text manager (+0x50)
// (u"NULL" for an unknown id). OpenMA: empty without a text manager.
std::u16string_view managerText(std::uint32_t id) {
    const engine::TextManager* text = World::get().textManager();
    return text != nullptr ? std::u16string_view(text->getString(id)) : std::u16string_view();
}

engine::TextRect textRect(const engine::GoGuiRect& r) {
    return {r.x, r.y, r.width, r.height};
}

} // namespace

// MA 0x0008d3d0 MAComponentDebugText::ctor
MAComponentDebugText::MAComponentDebugText() {
    m_flags |= kNodeFlag1 | kNodeFlag10;
    m_colours.fill(Rgba8{0x80, 0x80, 0x80, 0x80});
    m_alphas.fill(1.0f);
}

// MA 0x0008d520 MAComponentDebugText::dtor, MA 0x0008d620 MAComponentDebugText::ScalarDeletingDtor
MAComponentDebugText::~MAComponentDebugText() {
    // OpenMA: the original frees only the wide text here and leaves a writer
    // that Release did not free; the port frees it (m_writer).
}

// MA 0x0008d5c0 MAComponentDebugText::Create
std::unique_ptr<engine::RuntimeObj> MAComponentDebugText::create() {
    return std::make_unique<MAComponentDebugText>();
}

std::uint32_t MAComponentDebugText::staticClassId() {
    static const std::uint32_t id = engine::classId("MAComponentDebugText");
    return id;
}

MAComponentDebugText* MAComponentDebugText::from(engine::GoGuiComponent* component) {
    return component != nullptr && component->isKindOf(staticClassId())
               ? static_cast<MAComponentDebugText*>(component)
               : nullptr;
}

// MA 0x0008c7e0 MAComponentDebugText::GetRuntimeClass
const moe::ClassInfo& MAComponentDebugText::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAComponentDebugText");
    return info;
}

// MA 0x0008e0a0 MAComponentDebugText::LoadProperties
bool MAComponentDebugText::loadProperties(const moe::DBPropertyBag& bag) {
    using moe::Variant;
    m_fontPath = bag.get("FontPath", Variant::makeString(m_fontPath)).asString();
    m_shadow = bag.get("FontShadow", Variant::makeInt32(m_shadow ? 1 : 0)).asInt32() != 0;
    m_additive = bag.get("AdditiveBlend", Variant::makeInt32(m_additive ? 1 : 0)).asInt32() != 0;
    setText(bag.get("FontTextID", Variant::makeUInt32(m_textId)).asUInt32()); // slot 22
    for (std::size_t i = 0; i < kStateColours; ++i) {
        const std::string colourKey = std::format("FontColor{}", i);
        m_colours[i] = variantColour(bag.get(colourKey, colourVariant(m_colours[i])));
        const std::string alphaKey = std::format("FontAlpha{}", i);
        m_alphas[i] = bag.get(alphaKey, Variant::makeFloat(m_alphas[i])).asFloat();
    }
    m_hJustify = bag.get("HorizontalJustification", Variant::makeInt32(m_hJustify)).asInt32();
    m_vJustify = bag.get("VerticalJustification", Variant::makeInt32(m_vJustify)).asInt32();
    m_secondsPerChar = bag.get("SecondsPerChar", Variant::makeFloat(m_secondsPerChar)).asFloat();
    m_nextCharTime = bag.get("TimeToTypeNextChar", Variant::makeFloat(m_nextCharTime)).asFloat();
    m_charsShown = bag.get("NumCharsDisplayed", Variant::makeInt32(m_charsShown)).asInt32();
    m_typingSoundEvent = bag.get("TypingSoundEvent", Variant::makeString(m_typingSoundEvent)).asString();
    return MAComponent::loadProperties(bag);
}

// MA 0x0008e770 MAComponentDebugText::WriteAttributes
bool MAComponentDebugText::saveProperties(moe::DBPropertyBag& bag) {
    using moe::Variant;
    bag.set("FontPath", Variant::makeString(m_fontPath));
    bag.set("FontShadow", Variant::makeInt32(m_shadow ? 1 : 0));
    bag.set("AdditiveBlend", Variant::makeInt32(m_additive ? 1 : 0));
    bag.set("FontTextID", Variant::makeUInt32(m_textId));
    for (std::size_t i = 0; i < kStateColours; ++i) {
        bag.set(std::format("FontColor{}", i), colourVariant(m_colours[i]));
        bag.set(std::format("FontAlpha{}", i), Variant::makeFloat(m_alphas[i]));
    }
    bag.set("HorizontalJustification", Variant::makeInt32(m_hJustify));
    bag.set("VerticalJustification", Variant::makeInt32(m_vJustify));
    bag.set("SecondsPerChar", Variant::makeFloat(m_secondsPerChar));
    bag.set("TimeToTypeNextChar", Variant::makeFloat(m_nextCharTime));
    bag.set("NumCharsDisplayed", Variant::makeInt32(m_charsShown));
    bag.set("TypingSoundEvent", Variant::makeString(m_typingSoundEvent));
    return MAComponent::saveProperties(bag);
}

// MA 0x0008c960 MAComponentDebugText::Initialize
bool MAComponentDebugText::initialize() {
    if (!GoGuiComponent::initialize())
        return false;
    m_nextCharTime = 0.0f;
    m_skipTyping = false;
    if (m_fontPath.empty())
        return true;
    engine::FontManager* fonts = World::get().fontManager(); // MA 0x0007b3e0 on the World: +0x30
    // MA 0x0007b4d0: a new writer. The original makes it without freeing one
    // a previous Initialize made (Release frees it); OpenMA replaces it.
    m_writer = std::make_unique<engine::TextWriter>();
    engine::mgFont* font = nullptr;
    // MA 0x0021cb90 FontManager::LoadFont(path, &font, 0). OpenMA: no font
    // without a font manager (the original's World always has one).
    if (fonts == nullptr || !fonts->loadFont(m_fontPath, &font, false) || font == nullptr) {
        m_writer.reset(); // MA 0x0007b380
        return false;
    }
    m_writer->setFont(font);                 // MA 0x0007b540
    font->release();                         // the font's slot 3 (+0x0c)
    m_writer->setHAlign(m_hJustify);         // MA 0x0007b4b0
    m_writer->setVAlign(m_vJustify);         // MA 0x00207df0 (an /OPT:ICF setter of +0x3c)
    m_writer->setShadow(m_shadow);           // MA 0x0007b490
    m_writer->setShadowColor(kShadowColour); // MA 0x0007b420
    m_writer->setShadowOffset(1, 2);         // MA 0x0007b450
    m_writer->setBlend(m_additive ? 3 : 2);  // MA 0x0007b3d0
    return true;
}

// MA 0x0008cb10 MAComponentDebugText::Release
void MAComponentDebugText::release() {
    stopTypingSound();
    m_writer.reset(); // MA 0x0007b380
    GoGuiComponent::release();
}

// MA 0x0008cf50 MAComponentDebugText::Render
bool MAComponentDebugText::render() {
    if (!MAComponent::render())
        return false;
    if (formShowsOutlines()) {
        engine::Sprite2DMgr* sprites = engine::Sprite2DMgr::get(); // MA 0x000111d0 SpriteBatch::Get
        sprites->drawFrame(rectInts(viewport()).data(), {0xff, 0xff, 0xff, 0xff}); // MA 0x00048780
    }
    if (m_writer == nullptr)
        return false;
    // The state indexes the six entries. OpenMA: a state out of 0-5 (which
    // the dispatch never sets) uses entry 0 instead of reading past them.
    const std::size_t index = (m_state >= 0 && static_cast<std::size_t>(m_state) < kStateColours)
                                  ? static_cast<std::size_t>(m_state)
                                  : 0;
    const ColorF colour = ColorF::fromPacked(packColour(m_colours[index]));
    m_writer->setColor({colour.v[0], colour.v[1], colour.v[2], colour.v[3]}); // MA 0x0007b3f0
    m_writer->setAlpha(m_alphas[index]);                                      // MA 0x0007b3b0
    const engine::TextRect box = textRect(viewport());
    const engine::TextRect clip{0, 0, m_viewportWidth, m_viewportHeight};
    // MA 0x0007ae90 (named mgFont::DrawString) draws each text.
    if (m_typingDone || std::bit_cast<std::uint32_t>(m_secondsPerChar) == kInstantBits) {
        if (m_textFromId) {
            engine::drawText(box, clip, *m_writer, managerText(m_textId));
            return true;
        }
        if (m_textIsWide) {
            engine::drawText(box, clip, *m_writer, m_wideText);
            return true;
        }
        // The original counts the narrow text's leading digits here and
        // does nothing with the count.
        if (!m_text.empty())
            engine::drawText(box, clip, *m_writer, engine::widenAscii(m_text.c_str())); // MA 0x0007ae00
        return true;
    }
    bool exists = false;
    const std::u16string source = typingSource(&exists);
    // wcsncpy of NumCharsDisplayed characters (stopping at the source's
    // end), terminated there.
    const std::size_t shown = m_charsShown > 0 ? static_cast<std::size_t>(m_charsShown) : 0;
    const std::u16string_view typed =
        std::u16string_view(source).substr(0, std::min(shown, wideLength(source)));
    engine::drawText(box, clip, *m_writer, typed);
    // The original sets the typing done here; see decideTypingDone.
    return true;
}

// MA 0x0008d2f0 MAComponentDebugText::Update
bool MAComponentDebugText::update() {
    if (!GoGuiComponent::update())
        return false;
    bool keepSound = false;
    if (isVisible()) {
        if (std::bit_cast<std::uint32_t>(m_secondsPerChar) == kInstantBits || m_skipTyping) {
            m_typingDone = true;
        } else if (!isTypingDone()) {
            const std::int32_t shown = m_charsShown;
            if (static_cast<std::int64_t>(shown) < static_cast<std::int64_t>(textLength())) {
                // Ordered: the game time (a double) past the float time.
                const X87 now = engine::gameTimer().gameTime();
                if (now > static_cast<X87>(m_nextCharTime)) {
                    m_charsShown = shown + 1;
                    m_nextCharTime = static_cast<float>(now + static_cast<X87>(m_secondsPerChar));
                    if (shown + 1 == 1) {
                        stopTypingSound();
                        playTypingSound();
                    }
                }
            }
        }
        keepSound = !m_typingDone && std::bit_cast<std::uint32_t>(m_secondsPerChar) != kInstantBits &&
                    !isTypingSkippedAndDone();
    }
    if (!keepSound)
        stopTypingSound(); // inlined in the original
    decideTypingDone();    // OpenMA: the frame-rate split of Render
    return true;
}

// MA 0x0008d2b0 MAComponentDebugText::SetText
void MAComponentDebugText::setText(std::uint32_t textId) {
    m_textId = textId;
    restartTyping();
}

// MA 0x0008d4f0 MAComponentDebugText::GetText
const char16_t* MAComponentDebugText::getText() const {
    return kEmptyText;
}

// MA 0x0008ced0 MAComponentDebugText::SetTextW
void MAComponentDebugText::setTextW(std::u16string_view text) {
    m_wideText.assign(text.substr(0, wideLength(text)));
    m_textFromId = false;
    m_textIsWide = true;
    restartTyping();
}

// MA 0x0008d640 MAComponentDebugText::SetTextA
void MAComponentDebugText::setTextA(std::string_view text) {
    // The original assigns the C string up to its NUL.
    const std::size_t nul = text.find('\0');
    m_text.assign(text.substr(0, nul == std::string_view::npos ? text.size() : nul));
    m_textFromId = false;
    restartTyping();
}

// MA 0x0008c840
bool MAComponentDebugText::isTypingDone() const {
    return m_typingDone || std::bit_cast<std::uint32_t>(m_secondsPerChar) == kInstantBits;
}

// MA 0x0008c860
bool MAComponentDebugText::isTypingSkippedAndDone() const {
    return m_skipTyping && isTypingDone();
}

// MA 0x0008d250
std::size_t MAComponentDebugText::textLength() const {
    if (m_textFromId)
        return wideLength(managerText(m_textId));
    if (!m_textIsWide)
        return m_text.size();
    return wideLength(m_wideText);
}

// MA 0x0008ce60
void MAComponentDebugText::restartTyping() {
    if (m_skipTyping)
        return;
    m_typingDone = false;
    m_charsShown = 0;
    m_nextCharTime = static_cast<float>(engine::gameTimer().gameTime());
}

// MA 0x0008c890
void MAComponentDebugText::stopTypingSound() {
    if (m_typingSound != 0) {
        ChatterBox::get()->stopEvent(m_typingSound); // MA 0x000d2220, MA 0x000d1290
        m_typingSound = 0;
    }
}

// MA 0x0008ce90
void MAComponentDebugText::playTypingSound() {
    if (m_typingSoundEvent.empty() || formFlag3c())
        return;
    m_typingSound = ChatterBox::get()->playEvent(m_typingSoundEvent, nullptr, false); // MA 0x000d2060
}

std::u16string MAComponentDebugText::typingSource(bool* exists) const {
    *exists = true;
    if (m_textFromId)
        return std::u16string(managerText(m_textId));
    if (m_textIsWide)
        return m_wideText;
    if (m_text.empty()) {
        *exists = false;
        return {};
    }
    return engine::widenAscii(m_text.c_str()); // MA 0x0007ae00
}

void MAComponentDebugText::decideTypingDone() {
    // What MA 0x0008cf50 Render does after drawing the typed prefix, for a
    // component the form draws: it needs a writer and a typing still going.
    if (!isDrawnByForm() || m_writer == nullptr)
        return;
    if (m_typingDone || std::bit_cast<std::uint32_t>(m_secondsPerChar) == kInstantBits)
        return;
    // OpenMA: an empty narrow text is a null source the original's wcslen
    // faults on; the port counts it as empty.
    bool exists = false;
    const std::u16string source = typingSource(&exists);
    m_typingDone = static_cast<std::int64_t>(m_charsShown) == static_cast<std::int64_t>(wideLength(source));
}

} // namespace ma::game
