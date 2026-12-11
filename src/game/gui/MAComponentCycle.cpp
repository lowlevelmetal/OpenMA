#include "game/gui/MAComponentCycle.h"

#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/gogui/GoGuiForm.h"
#include "engine/movie/Movie.h"
#include "engine/movie/MovieManager.h"
#include "engine/sprite/Sprite2DMgr.h"
#include "engine/text/TextManager.h"
#include "engine/text/TextWriter.h"
#include "engine/text/mgFont.h"
#include "game/audio/ChatterBox.h"
#include "game/frontend/MAGoGuiDispatch.h"
#include "game/frontend/MenuInput.h"
#include "game/gui/MAComponentMovie.h"
#include "game/world/World.h"
#include "input/Channels.h"
#include "moe/PropertyBag.h"

#include <format>

namespace ma::game {

const float MAComponentCycle::kRepeatSeconds = 0.25f;

namespace {

// The shadow colour Initialize gives the writer: {1, 0, 0, 0.1f} (built on
// the stack, 0x3dcccccd).
constexpr std::array<float, 4> kShadowColour = {1.0f, 0.0f, 0.0f, 0.1f};

// The 128 the alphas are scaled by (0x002eb7c0) and its reciprocal
// (0x002eb7cc).
constexpr float k128 = 128.0f;
constexpr float kInv128 = 0.0078125f;

// The menu helpers on the process's channel table (MA 0x0001cb90 ...); no
// input layer presses or holds nothing.
using MenuTest = bool (input::ChannelTable::*)(int) const;
bool menu(MenuTest test, int device) {
    const input::ChannelTable* table = menu_input::channels();
    return table != nullptr && (table->*test)(device);
}

// MA 0x000b8b10 Input::GetChannelStateDuration; 0 without an input layer.
X87 channelDuration(int channel, int device) {
    const input::ChannelTable* table = menu_input::channels();
    return table != nullptr ? table->stateDuration(channel, device) : 0.0;
}

engine::TextRect textRect(const engine::GoGuiRect& r) {
    return {r.x, r.y, r.width, r.height};
}

// The editor outline (MA 0x00048780) in a colour.
void drawOutline(const engine::GoGuiRect& r, const Rgba8& colour) {
    engine::Sprite2DMgr::get()->drawFrame(rectInts(r).data(), colour); // MA 0x000111d0
}

} // namespace

// MA 0x000b9b70 MAComponentCycle::ctor
MAComponentCycle::MAComponentCycle() {
    m_framesPerItem.fill(1);
    m_colours.fill(Rgba8{0x80, 0x80, 0x80, 0x80});
    m_alphas.fill(1.0f);
    m_flags |= kNodeFlag1 | kNodeFlag10;
}

// MA 0x000b9da0 MAComponentCycle::dtor, MA 0x000ba020 MAComponentCycle::ScalarDeletingDtor
// (the item vector's STLport destruction, MA 0x000b9710, is std::vector's)
MAComponentCycle::~MAComponentCycle() = default;

// MA 0x000b9fc0 MAComponentCycle::Create
std::unique_ptr<engine::RuntimeObj> MAComponentCycle::create() {
    return std::make_unique<MAComponentCycle>();
}

std::uint32_t MAComponentCycle::staticClassId() {
    static const std::uint32_t id = engine::classId("MAComponentCycle");
    return id;
}

MAComponentCycle* MAComponentCycle::from(engine::GoGuiComponent* component) {
    return component != nullptr && component->isKindOf(staticClassId())
               ? static_cast<MAComponentCycle*>(component)
               : nullptr;
}

// MA 0x000b7e20 MAComponentCycle::GetRuntimeClass
const moe::ClassInfo& MAComponentCycle::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAComponentCycle");
    return info;
}

// MA 0x000baf40 MAComponentCycle::LoadProperties
bool MAComponentCycle::loadProperties(const moe::DBPropertyBag& bag) {
    using moe::Variant;
    m_fontPath = bag.get("FontPath", Variant::makeString(m_fontPath)).asString();
    m_shadow = bag.get("FontShadow", Variant::makeInt32(m_shadow ? 1 : 0)).asInt32() != 0;
    m_additive = bag.get("AdditiveBlend", Variant::makeInt32(m_additive ? 1 : 0)).asInt32() != 0;
    m_cycleSound = bag.get("CycleSound", Variant::makeString(m_cycleSound)).asString();
    m_activateSound = bag.get("ActivateSound", Variant::makeString(m_activateSound)).asString();
    m_loop = bag.get("LoopComponents", Variant::makeInt32(m_loop ? 1 : 0)).asInt32() != 0;
    m_vertical = bag.get("ListVertically", Variant::makeInt32(m_vertical ? 1 : 0)).asInt32() != 0;
    m_scrollTime = bag.get("ScrollTime", Variant::makeFloat(m_scrollTime)).asFloat();
    m_hJustify = bag.get("HorizontalJustification", Variant::makeInt32(m_hJustify)).asInt32();
    m_vJustify = bag.get("VerticalJustification", Variant::makeInt32(m_vJustify)).asInt32();
    // The 0-128 alphas: a float default (the percent times 128, stored),
    // read as an integer, scaled by 1/128 and limited to 1 (`test ah, 5`:
    // 1 when not less, NaN included). The key is read a second time for
    // the value.
    const auto percentOf = [&bag](const char* key, float percent) {
        const Variant fallback = Variant::makeFloat(static_cast<float>(static_cast<X87>(percent) * k128));
        const X87 first = static_cast<X87>(bag.get(key, fallback).asInt32()) * static_cast<X87>(kInv128);
        if (!(first < 1.0))
            return 1.0f;
        return static_cast<float>(static_cast<X87>(bag.get(key, fallback).asInt32()) *
                                  static_cast<X87>(kInv128));
    };
    m_focusedAlpha = percentOf("FocusedAlpha", m_focusedAlpha);
    m_unfocusedAlpha = percentOf("UnFocusedAlpha", m_unfocusedAlpha);
    m_focusedAlpha = bag.get("FocusedPercentAlpha", Variant::makeFloat(m_focusedAlpha)).asFloat();
    m_unfocusedAlpha = bag.get("UnFocusedPercentAlpha", Variant::makeFloat(m_unfocusedAlpha)).asFloat();
    m_maxItems = bag.get("MaxItems", Variant::makeInt32(m_maxItems)).asInt32();
    m_pressSpritePath = bag.get("PressSpritePath", Variant::makeString(m_pressSpritePath)).asString();
    for (std::size_t i = 0; i < kTypes; ++i) {
        m_colours[i] = variantColour(bag.get(std::format("FontColor{}", i), colourVariant(m_colours[i])));
        m_alphas[i] = bag.get(std::format("FontAlpha{}", i), Variant::makeFloat(m_alphas[i])).asFloat();
        m_spritePaths[i] =
            bag.get(std::format("SpriteItemTypePath{}", i), Variant::makeString(m_spritePaths[i])).asString();
    }
    return MAComponent::loadProperties(bag);
}

// MA 0x000bbb40 MAComponentCycle::WriteAttributes
bool MAComponentCycle::saveProperties(moe::DBPropertyBag& bag) {
    using moe::Variant;
    bag.set("FontPath", Variant::makeString(m_fontPath));
    bag.set("FontShadow", Variant::makeInt32(m_shadow ? 1 : 0));
    bag.set("AdditiveBlend", Variant::makeInt32(m_additive ? 1 : 0));
    bag.set("CycleSound", Variant::makeString(m_cycleSound));
    bag.set("ActivateSound", Variant::makeString(m_activateSound));
    bag.set("LoopComponents", Variant::makeInt32(m_loop ? 1 : 0));
    bag.set("ListVertically", Variant::makeInt32(m_vertical ? 1 : 0));
    bag.set("ScrollTime", Variant::makeFloat(m_scrollTime));
    bag.set("HorizontalJustification", Variant::makeInt32(m_hJustify));
    bag.set("VerticalJustification", Variant::makeInt32(m_vJustify));
    bag.set("FocusedPercentAlpha", Variant::makeFloat(m_focusedAlpha));
    bag.set("UnFocusedPercentAlpha", Variant::makeFloat(m_unfocusedAlpha));
    bag.set("MaxItems", Variant::makeInt32(m_maxItems));
    bag.set("PressSpritePath", Variant::makeString(m_pressSpritePath));
    for (std::size_t i = 0; i < kTypes; ++i) {
        bag.set(std::format("FontColor{}", i), colourVariant(m_colours[i]));
        bag.set(std::format("FontAlpha{}", i), Variant::makeFloat(m_alphas[i]));
        bag.set(std::format("SpriteItemTypePath{}", i), Variant::makeString(m_spritePaths[i]));
    }
    return MAComponent::saveProperties(bag);
}

// MA 0x000b84a0
bool MAComponentCycle::loadSprite(engine::Movie** sprite, const std::string& path) {
    if (path.empty())
        return true;
    engine::MovieManager* movies = engine::MovieManager::get(nullptr); // MA 0x00206640
    return movies->loadDescriptor(path, sprite);                       // MA 0x002066b0
}

// MA 0x000bc550 MAComponentCycle::Initialize
bool MAComponentCycle::initialize() {
    if (!GoGuiComponent::initialize())
        return false;
    if (!m_fontPath.empty()) {
        engine::FontManager* fonts = World::get().fontManager(); // MA 0x0007b3e0 on the World: +0x30
        // MA 0x0007b4d0: a new writer (the original overwrites one an earlier
        // Initialize made; OpenMA replaces it).
        m_writer = std::make_unique<engine::TextWriter>();
        engine::mgFont* font = nullptr;
        // MA 0x0021cb90 FontManager::LoadFont(path, &font, 0). OpenMA: no font
        // without a font manager.
        if (fonts == nullptr || !fonts->loadFont(m_fontPath, &font, false) || font == nullptr) {
            m_writer.reset(); // MA 0x0007b380
            return false;
        }
        m_writer->setFont(font);                 // MA 0x0007b540
        font->release();                         // the font's slot 3 (+0x0c)
        m_writer->setHAlign(m_hJustify);         // MA 0x0007b4b0
        m_writer->setVAlign(m_vJustify);         // MA 0x00207df0
        m_writer->setShadow(m_shadow);           // MA 0x0007b490
        m_writer->setBlend(m_additive ? 3 : 2);  // MA 0x0007b3d0
        m_writer->setShadowColor(kShadowColour); // MA 0x0007b420
        m_writer->setShadowOffset(1, 2);         // MA 0x0007b450
    }
    bool ok = true;
    if (!m_pressSpritePath.empty())
        ok = loadSprite(&m_pressSprite, m_pressSpritePath);
    // The item sprites, in order, until the answer is false (the first is
    // loaded even after the press sprite failed).
    for (std::size_t i = 0; i < kTypes; ++i) {
        const bool loaded = loadSprite(&m_sprites[i], m_spritePaths[i]);
        ok = ok && loaded;
        if (!ok)
            break;
    }
    if (m_form != nullptr && formFlag3c())
        fillPlaceholderItems();
    return ok;
}

// MA 0x000b84e0 MAComponentCycle::Release
void MAComponentCycle::release() {
    m_writer.reset(); // MA 0x0007b380
    MAComponentMovie::releaseMovie(m_pressSprite);
    for (engine::Movie*& sprite : m_sprites)
        MAComponentMovie::releaseMovie(sprite);
    GoGuiComponent::release();
}

// MA 0x000b8aa0 (named MAComponentCycle::OnParentStateChanged)
void MAComponentCycle::onStateChanged(std::int32_t oldState, std::int32_t newState) {
    if (oldState != newState) {
        if (m_listener != nullptr)
            m_listener->onCycleStateChanged(); // slot 2
        if (newState == kStatePressed && !m_activateSound.empty() && !formFlag3c())
            ChatterBox::get()->playEvent(m_activateSound, nullptr, false); // MA 0x000d2060
    }
    GoGuiComponent::onStateChanged(oldState, newState);
}

// --- the items -----------------------------------------------------------------------------------

// MA 0x000bc360 MAComponentCycle::AddItem (the item built by MA 0x000b9b00,
// appended by the STLport insert MA 0x000b9e60 and its helpers MA 0x000b98d0,
// 0x000b9930, 0x000b9a10, 0x000b9f8b, which std::vector replaces)
void MAComponentCycle::addItem(std::u16string_view text, std::uint32_t id, std::int32_t value, bool active) {
    Item item;
    // wcslen: the text up to its first NUL.
    const std::size_t nul = text.find(u'\0');
    item.text = std::u16string(nul == std::u16string_view::npos ? text : text.substr(0, nul));
    item.id = id;
    item.value = value;
    item.active = active;
    m_items.push_back(std::move(item));
    if (m_selected < 1) // a selection below 1 becomes 0
        m_selected = 0;
}

// MA 0x000bc420
void MAComponentCycle::addItemA(std::string_view text, std::uint32_t id, std::int32_t value, bool active) {
    const std::string narrow(text);
    addItem(engine::widenAscii(narrow.c_str()), id, value, active); // MA 0x0007ae00
}

// MA 0x000bc4a0 MAComponentCycle::Clear (the erase MA 0x000bc450 and its
// copy MA 0x000bc2f0 are std::vector's)
void MAComponentCycle::clear() {
    m_items.clear();
    m_selected = -1;
}

// MA 0x000b8410
std::int32_t MAComponentCycle::indexOfId(std::uint32_t id) const {
    for (std::size_t i = 0; i < m_items.size(); ++i)
        if (m_items[i].id == id)
            return static_cast<std::int32_t>(i);
    return -1;
}

// MA 0x000b86f0
std::uint32_t MAComponentCycle::itemId(std::uint32_t index) const {
    return index < m_items.size() ? m_items[index].id : 0;
}

// MA 0x000b8730
std::int32_t MAComponentCycle::itemValue(std::int32_t index) const {
    if (m_items.empty() || index < 0 || index >= itemCount())
        return -1;
    return m_items[static_cast<std::size_t>(index)].value;
}

// --- the selection -------------------------------------------------------------------------------

// MA 0x000b90f0 (named MAComponentCycle::GetSelectedIndex)
std::uint32_t MAComponentCycle::selectedId() const {
    const auto index = static_cast<std::uint32_t>(m_selected);
    return index < m_items.size() ? m_items[index].id : 0;
}

// MA 0x000b9130
std::int32_t MAComponentCycle::selectedValue() const {
    return itemValue(m_selected);
}

// MA 0x000b86a0 MAComponentCycle::GetSelectedText
std::u16string MAComponentCycle::selectedText() const {
    if (m_items.empty() || m_selected < 0)
        return {};
    // OpenMA: a selection past the items (the original reads past them)
    // gives the empty text.
    if (m_selected >= itemCount())
        return {};
    return m_items[static_cast<std::size_t>(m_selected)].text;
}

// MA 0x000b8630
std::string MAComponentCycle::selectedTextA() const {
    if (m_items.empty() || m_selected < 0 || m_selected >= itemCount())
        return {};
    const std::u16string& text = m_items[static_cast<std::size_t>(m_selected)].text;
    // wcslen + 1 characters, at most 0x104, each its low byte.
    std::string out;
    const std::size_t count = std::min<std::size_t>(text.size(), 0x103);
    for (std::size_t i = 0; i < count; ++i)
        out.push_back(static_cast<char>(text[i]));
    return out;
}

// MA 0x000b8440 MAComponentCycle::SetSelected
bool MAComponentCycle::setSelected(std::uint32_t id, bool notify) {
    const std::int32_t index = indexOfId(id);
    if (index < 0)
        return false;
    m_selected = index;
    if (notify && m_listener != nullptr)
        m_listener->onCycleSelectionChanged(); // slot 1
    return true;
}

// MA 0x000b8b60
bool MAComponentCycle::setSelectedIndex(std::int32_t index, bool notify) {
    if (index < 0 || index >= itemCount())
        return false;
    m_selected = index;
    if (notify && m_listener != nullptr)
        m_listener->onCycleSelectionChanged();
    return true;
}

// MA 0x000b8340
void MAComponentCycle::selectFirst() {
    m_selected = 0;
    if (m_listener != nullptr)
        m_listener->onCycleSelectionChanged();
}

// MA 0x000b8360
void MAComponentCycle::startScroll(bool forward) {
    const std::int32_t step = m_gap + m_itemHeight;
    m_scrollOffset = forward ? step : -step;
}

// MA 0x000b8c40
bool MAComponentCycle::selectPrevious() {
    if (m_items.empty())
        return false;
    if (m_selected == 0) {
        if (!m_loop)
            return false;
        if (itemCount() < 3 && m_vertical)
            return false;
        m_selected = itemCount() - 1;
    } else {
        --m_selected;
    }
    if (m_listener != nullptr)
        m_listener->onCycleSelectionChanged();
    if (m_vertical) {
        m_scrollingBack = true;
        m_scrollingForward = false;
        m_scrollOffset = -(m_gap + m_itemHeight);
    }
    if (m_limitsOn) {
        const std::int32_t low = indexOfId(m_lowLimitId);
        if (low > 0 && m_selected <= low)
            return true;
    }
    if (!m_cycleSound.empty() && !formFlag3c() && isVisible())
        ChatterBox::get()->playEvent(m_cycleSound, nullptr, false); // MA 0x000d2060
    return true;
}

// MA 0x000b8d90
bool MAComponentCycle::selectNext() {
    if (m_items.empty() || m_scrollingBack || m_scrollingForward)
        return false;
    if (m_selected < itemCount() - 1) {
        ++m_selected;
    } else {
        if (!m_loop)
            return false;
        if (itemCount() < 3 && m_vertical)
            return false;
        m_selected = 0;
    }
    if (m_listener != nullptr)
        m_listener->onCycleSelectionChanged();
    if (m_vertical) {
        m_scrollingForward = true;
        m_scrollingBack = false;
        startScroll(true);
    }
    if (m_limitsOn) {
        const std::int32_t high = indexOfId(m_highLimitId);
        if (high > 0 && high <= m_selected)
            return true;
    }
    if (!m_cycleSound.empty() && !formFlag3c() && isVisible())
        ChatterBox::get()->playEvent(m_cycleSound, nullptr, false);
    return true;
}

// MA 0x000b8830
bool MAComponentCycle::canMove(bool up) const {
    bool can = true;
    if (!m_loop || (itemCount() < 3 && m_vertical)) {
        if (!up) {
            if (!m_scrollingForward && itemCount() - 1 <= m_selected)
                can = false;
        } else if (!m_scrollingBack && m_selected < 1) {
            can = false;
        }
    }
    if (m_limitsOn && can && !m_loop) {
        const std::int32_t low = indexOfId(m_lowLimitId);
        const std::int32_t high = indexOfId(m_highLimitId);
        if ((low > 0 && up && m_selected <= low) || (high > 0 && !up && high <= m_selected))
            return false;
    }
    return can;
}

// MA 0x000b85e0
bool MAComponentCycle::takesInput() const {
    return m_port != -1 || (m_state > 1 && m_state < 5);
}

// MA 0x000b8a70
bool MAComponentCycle::isHighlighted() const {
    if (m_port != -1)
        return true;
    return m_state == kStateFocused || m_state == kStatePressed;
}

// --- update ---------------------------------------------------------------------------------------

// MA 0x000b8960
std::int32_t MAComponentCycle::scrollStep() {
    // `test ah, 0x44 / jnp`: 0 when ScrollTime equals 0 (NaN goes on).
    if (m_scrollTime == 0.0f)
        return 0;
    const std::int32_t speed =
        ftol32(static_cast<X87>(m_itemHeight + m_gap) / static_cast<X87>(m_scrollTime)); // pixels a second
    const X87 fraction = math::fmod(m_scrollRemainder, 1.0f);                            // MA 0x001f5880
    m_scrollRemainder = static_cast<float>(fraction);
    const X87 moved =
        engine::gameTimer().frameDt() * static_cast<X87>(speed) + fraction; // the double 0x00364600
    m_scrollRemainder = static_cast<float>(moved);
    return ftol32(moved);
}

// MA 0x000b89e0
void MAComponentCycle::advanceScroll() {
    if (m_scrollingBack) {
        m_scrollOffset = static_cast<std::int32_t>(static_cast<std::uint32_t>(m_scrollOffset) +
                                                   static_cast<std::uint32_t>(scrollStep()));
        // `jns` on the sum, then ScrollTime compared equal to 0 (`jp`: NaN
        // keeps scrolling).
        if (m_scrollOffset >= 0 || m_scrollTime == 0.0f) {
            m_scrollingBack = false;
            m_scrollOffset = 0;
        }
    } else if (m_scrollingForward) {
        m_scrollOffset = static_cast<std::int32_t>(static_cast<std::uint32_t>(m_scrollOffset) -
                                                   static_cast<std::uint32_t>(scrollStep()));
        if (m_scrollOffset <= 0 || m_scrollTime == 0.0f) {
            m_scrollingForward = false;
            m_scrollOffset = 0;
        }
    }
}

// MA 0x000b8ee0
void MAComponentCycle::handleInput() {
    const int device = m_port == -1 ? MAGoGuiDispatch::menuDevice() : m_port + 1; // 0x003838f8
    const X87 dt = engine::gameTimer().frameDt();                                 // the double 0x00364600
    // A held direction's time: dt added, limited to the repeat time (`test
    // ah, 5 / jnp`: the sum unless it is not less, NaN included).
    const auto accumulate = [dt](float held) {
        const X87 sum = dt + static_cast<X87>(held);
        return sum < static_cast<X87>(kRepeatSeconds) ? static_cast<float>(sum) : kRepeatSeconds;
    };
    if (m_vertical) {
        // Down moves to the next item: pressed, or held for the repeat time
        // (`test ah, 1`: ordered not-less) while not scrolling.
        if (menu(&input::ChannelTable::menuDownPressed, device) || // MA 0x0001cc00
            (menu(&input::ChannelTable::menuDownHeld, device) &&   // MA 0x0001cc40
             m_downHeld >= kRepeatSeconds && !m_scrollingBack && !m_scrollingForward)) {
            selectNext();
        } else if (menu(&input::ChannelTable::menuDownHeld, device)) {
            m_downHeld = accumulate(m_downHeld);
        } else {
            m_downHeld = 0.0f;
        }
        // Up moves to the previous item likewise (the scroll flags as Down
        // left them).
        if (menu(&input::ChannelTable::menuUpPressed, device) || // MA 0x0001cb90
            (menu(&input::ChannelTable::menuUpHeld, device) &&   // MA 0x0001cbd0
             m_upHeld >= kRepeatSeconds && !m_scrollingBack && !m_scrollingForward)) {
            selectPrevious();
        } else if (menu(&input::ChannelTable::menuUpHeld, device)) {
            m_upHeld = accumulate(m_upHeld);
        } else {
            m_upHeld = 0.0f;
        }
        return;
    }
    // Horizontal: Right (channel 3) to the next item when pressed or held
    // past the repeat time (`test ah, 0x41`: ordered greater) while not
    // scrolling; Left (channel 2) likewise to the previous.
    const auto heldPast = [this, device](int channel) {
        if (menu_input::bind(channel, device)->value == 0.0f) // MA 0x0001c440 (`test ah, 0x44 / jnp`)
            return false;
        if (!(channelDuration(channel, device) > static_cast<X87>(kRepeatSeconds))) // 0x002eba2c
            return false;
        return !m_scrollingBack && !m_scrollingForward;
    };
    if (menu(&input::ChannelTable::menuRightPressed, device) ||
        heldPast(input::kChDpadRight)) // MA 0x0001cce0
        selectNext();
    if (menu(&input::ChannelTable::menuLeftPressed, device) || heldPast(input::kChDpadLeft)) // MA 0x0001cc70
        selectPrevious();
}

// MA 0x000b8390
void MAComponentCycle::updateSprites() {
    if (m_pressSprite != nullptr)
        m_pressSprite->update(); // slot 20
    for (std::size_t i = 0; i < kTypes; ++i) {
        engine::Movie* sprite = m_sprites[i];
        if (sprite == nullptr)
            continue;
        const std::int32_t before = sprite->currentFrame(); // slot 8
        sprite->update();
        const std::int32_t after = sprite->currentFrame();
        const std::int32_t advanced =
            after < before ? sprite->frameCount() + (after - before) : after - before;
        // OpenMA: a zero multiplier (never set) would divide by zero.
        if (m_framesPerItem[i] != 0)
            m_frameOffset[i] = (m_frameOffset[i] + advanced) % m_framesPerItem[i];
    }
}

// MA 0x000b93d0 MAComponentCycle::Update
bool MAComponentCycle::update() {
    advanceScroll();
    if (!GoGuiComponent::update())
        return false;
    if (!m_scrollingBack && !m_scrollingForward && takesInput())
        handleInput();
    updateSprites();
    // OpenMA: Render's writes the game frames read (see the header).
    if (isDrawnByForm())
        prepareDraw();
    return true;
}

// --- render ---------------------------------------------------------------------------------------

// MA 0x000b7e30
std::int32_t MAComponentCycle::computeItemHeight() const {
    std::int32_t height = -1;
    if (m_writer != nullptr) {
        // MA 0x0007b390 TextWriter::AcquireFont, MA 0x0007b5f0 the line
        // height, the font released (slot 3). OpenMA: a writer always has a
        // font (the original would call through null).
        if (engine::mgFont* font = m_writer->acquireFont()) {
            height = font->lineHeight();
            font->release();
        }
    }
    for (const std::size_t type : {std::size_t{3}, std::size_t{2}}) {
        if (engine::Movie* sprite = m_sprites[type]) {
            if (height <= sprite->height() + 1) // slot 16
                height = sprite->height() + 1;
        }
    }
    return height;
}

// MA 0x000b8570
bool MAComponentCycle::layout() {
    const std::int32_t height = computeItemHeight();
    m_itemHeight = height;
    // OpenMA: a zero height (a font without lines and no sprites) would
    // divide by zero; it lays nothing out.
    if (height == -1 || height == 0)
        return false;
    std::int32_t shown = m_viewportHeight / height;
    if (shown > 2)
        shown = 3;
    m_itemsShown = shown;
    if (shown < 2) {
        m_gap = 0;
        return true;
    }
    m_gap = (m_viewportHeight - shown * height) / (shown - 1);
    return true;
}

// MA 0x000b8bc0
std::int32_t MAComponentCycle::spriteFrame(std::int32_t index, int type) const {
    const engine::Movie* sprite = m_sprites[static_cast<std::size_t>(type)];
    if (sprite == nullptr)
        return -1;
    const std::int32_t frames = sprite->frameCount(); // slot 17
    const std::int32_t value = itemValue(index) < frames - 1 ? itemValue(index) : frames - 1;
    // OpenMA: a sprite without frames (the original divides by zero).
    if (frames == 0)
        return -1;
    const auto t = static_cast<std::size_t>(type);
    return (m_frameOffset[t] + m_framesPerItem[t] * value) % frames;
}

// MA 0x000b8780
bool MAComponentCycle::drawSprite(engine::Movie* sprite, const engine::GoGuiRect& rect) {
    if (!MAComponent::render())
        return false;
    if (sprite != nullptr) {
        sprite->setRect(rect.x, rect.y, rect.width, rect.height); // slot 12
        sprite->setBlend(m_additive ? 3 : 2);                     // slot 21
        sprite->draw();                                           // slot 22
        return true;
    }
    if (formShowsOutlines())
        drawOutline(rect, kOutlineColour);
    return true;
}

// MA 0x000b9180
void MAComponentCycle::drawItem(std::int32_t index, const engine::GoGuiRect& rect, int type,
                                int colourState) {
    engine::GoGuiRect spriteRect = {rect.x, rect.y, 0, 0};
    engine::GoGuiRect text = rect;
    engine::Movie* sprite = m_sprites[static_cast<std::size_t>(type)];
    if (sprite != nullptr) {
        const std::int32_t frame = spriteFrame(index, type);
        if (frame >= 0 && frame < sprite->frameCount())
            sprite->gotoFrame(frame);         // slot 7
        spriteRect.width = sprite->width();   // slot 15
        spriteRect.height = sprite->height(); // slot 16
        // 0x80 0x80 0x80 and the focused or unfocused alpha times 128.
        const float alpha = isHighlighted() ? m_focusedAlpha : m_unfocusedAlpha;
        const Rgba8 colour = {
            0x80, 0x80, 0x80,
            static_cast<std::uint8_t>(ftol32(static_cast<X87>(alpha) * static_cast<X87>(k128)))};
        if (m_pressSprite != nullptr && colourState == 4) {
            // Pressed: sprite 2 at the item's frame, the press sprite over it.
            // OpenMA: without sprite 2 (the original calls through null)
            // only the press sprite is drawn.
            if (engine::Movie* under = m_sprites[2]) {
                under->setColor(colour); // slot 14
                under->gotoFrame(frame);
                drawSprite(under, spriteRect);
            }
            m_pressSprite->setColor(colour);
            drawSprite(m_pressSprite, spriteRect);
        } else {
            sprite->setColor(colour);
            drawSprite(sprite, spriteRect);
        }
    }
    if (m_writer == nullptr || !m_drawText)
        return;
    // The text right of the sprite, in the state's colour and alpha.
    text.x += spriteRect.width;
    text.width -= spriteRect.width;
    const auto c = static_cast<std::size_t>(colourState);
    const ColorF colour = ColorF::fromPacked(packColour(m_colours[c]));       // MA 0x0008c8c0
    m_writer->setColor({colour.v[0], colour.v[1], colour.v[2], colour.v[3]}); // MA 0x0007b3f0
    m_writer->setAlpha(m_alphas[c]);                                          // MA 0x0007b3b0
    const engine::TextRect clip{0, 0, text.width, text.height};
    engine::drawText(textRect(text), clip, *m_writer,
                     m_items[static_cast<std::size_t>(index)].text); // MA 0x0007ae90
}

template <class F>
bool MAComponentCycle::forEachDrawnItem(F&& item) {
    if (m_selected < 0 || m_selected >= itemCount())
        return false;
    if (!layout())
        return false;
    const std::int32_t count = itemCount();
    if (m_itemsShown >= 1) {
        // The selected item, a row down when three show.
        engine::GoGuiRect r = {m_viewportX, m_viewportY + m_scrollOffset, m_viewportWidth, m_itemHeight};
        if (m_itemsShown > 2)
            r.y += m_gap + m_itemHeight;
        int type = 0;
        int colourState = 0;
        if (!m_items[static_cast<std::size_t>(m_selected)].active) {
            if (m_scrollOffset == 0 && isHighlighted())
                type = colourState = 1;
        } else if (m_scrollOffset != 0 || !isHighlighted()) {
            type = colourState = 2;
        } else {
            type = 3;
            colourState = m_state == kStatePressed ? 4 : 3;
        }
        item(m_selected, r, type, colourState);
    }
    if (!m_vertical)
        return true;
    const auto typeOf = [this](std::int32_t index) {
        return m_items[static_cast<std::size_t>(index)].active ? 2 : 0;
    };
    // The next item, below.
    if (((m_loop && count > 2) || m_selected < count - 1) && m_itemsShown > 1) {
        engine::GoGuiRect r = {m_viewportX, 0, m_viewportWidth, m_itemHeight};
        const std::int32_t step = m_gap + m_itemHeight;
        r.y = m_viewportY + m_scrollOffset + (m_itemsShown > 2 ? step * 2 : step);
        if (r.y + m_itemHeight <= m_viewportHeight + m_viewportY) {
            std::int32_t next = m_selected + 1;
            if (next >= count)
                next = 0;
            const int type = typeOf(next);
            item(next, r, type, type);
        }
    }
    // The previous item, above.
    if (((m_loop && count > 2) || m_selected != 0) && m_itemsShown > 2) {
        const engine::GoGuiRect r = {m_viewportX, m_viewportY + m_scrollOffset, m_viewportWidth,
                                     m_itemHeight};
        if (r.y >= m_viewportY) {
            std::int32_t previous = m_selected - 1;
            if (previous < 0)
                previous += count;
            const int type = typeOf(previous);
            item(previous, r, type, type);
        }
    }
    return true;
}

// OpenMA: MA 0x000b9430's game-state writes (see the header).
void MAComponentCycle::prepareDraw() {
    forEachDrawnItem([this](std::int32_t index, const engine::GoGuiRect&, int type, int colourState) {
        engine::Movie* sprite = m_sprites[static_cast<std::size_t>(type)];
        if (sprite == nullptr)
            return;
        const std::int32_t frame = spriteFrame(index, type);
        if (frame >= 0 && frame < sprite->frameCount())
            sprite->gotoFrame(frame);
        if (m_pressSprite != nullptr && colourState == 4 && m_sprites[2] != nullptr)
            m_sprites[2]->gotoFrame(frame);
    });
}

// MA 0x000b9430 MAComponentCycle::Render
bool MAComponentCycle::render() {
    if (!MAComponent::render())
        return false;
    if (formShowsOutlines())
        drawOutline(viewport(), {0xff, 0xff, 0xff, 0xff});
    return forEachDrawnItem([this](std::int32_t index, const engine::GoGuiRect& r, int type,
                                   int colourState) { drawItem(index, r, type, colourState); });
}

// MA 0x000bc4d0
bool MAComponentCycle::fillPlaceholderItems() {
    const std::int32_t count = m_maxItems < 1 ? 4 : m_maxItems;
    m_items.clear(); // MA 0x000bc450
    if (m_items.empty()) {
        for (std::int32_t i = 0; i < count; ++i) {
            // swprintf(L"Item %d") (0x002f8360)
            const std::string text = std::format("Item {}", i);
            addItem(std::u16string(text.begin(), text.end()), 0, i, true);
        }
    }
    return true;
}

} // namespace ma::game
