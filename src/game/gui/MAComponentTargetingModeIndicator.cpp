#include "game/gui/MAComponentTargetingModeIndicator.h"

#include "engine/bootstrap/Registry.h"
#include "engine/movie/Movie.h"
#include "engine/movie/MovieManager.h"
#include "engine/sprite/Sprite2DMgr.h"
#include "game/gui/G37Pending.h"
#include "game/gui/MAComponentMovie.h"
#include "game/hud/MAPlayerHUD.h"
#include "game/player/GameOptions.h"
#include "game/player/MAPlayer.h"
#include "moe/PropertyBag.h"

#include <format>

namespace ma::game {

namespace pending = pendingG37;

// MA 0x000b48d0 MAComponentTargetingModeIndicator::ctor
MAComponentTargetingModeIndicator::MAComponentTargetingModeIndicator() {
    m_colours.fill(Rgba8{0x80, 0x80, 0x80, 0xff});
    m_alphas.fill(0x80);
    m_flags |= kNodeFlag1 | kNodeFlag10;
}

// MA 0x000b49b0 MAComponentTargetingModeIndicator::dtor, MA 0x000b4a80 (deleting)
MAComponentTargetingModeIndicator::~MAComponentTargetingModeIndicator() = default;

// MA 0x000b4a20 MAComponentTargetingModeIndicator::Create
std::unique_ptr<engine::RuntimeObj> MAComponentTargetingModeIndicator::create() {
    return std::make_unique<MAComponentTargetingModeIndicator>();
}

std::uint32_t MAComponentTargetingModeIndicator::staticClassId() {
    static const std::uint32_t id = engine::classId("MAComponentTargetingModeIndicator");
    return id;
}

// MA 0x000b44d0 MAComponentTargetingModeIndicator::GetRuntimeClass
const moe::ClassInfo& MAComponentTargetingModeIndicator::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAComponentTargetingModeIndicator");
    return info;
}

// MA 0x000b5010 MAComponentTargetingModeIndicator::LoadProperties
bool MAComponentTargetingModeIndicator::loadProperties(const moe::DBPropertyBag& bag) {
    using moe::Variant;
    m_playerId = bag.get("PlayerID", Variant::makeUInt32(m_playerId)).asUInt32();
    m_additive = bag.get("AdditiveBlend", Variant::makeInt32(m_additive ? 1 : 0)).asInt32() != 0;
    for (std::size_t i = 0; i < kModes; ++i) {
        m_spriteFiles[i] =
            bag.get(std::format("SpriteFile{}", i), Variant::makeString(m_spriteFiles[i])).asString();
        m_colours[i] = variantColour(bag.get(std::format("DiffuseColor{}", i), colourVariant(m_colours[i])));
        m_alphas[i] = bag.get(std::format("SpriteAlpha{}", i), Variant::makeInt32(m_alphas[i])).asInt32();
    }
    return MAComponent::loadProperties(bag);
}

// MA 0x000b5380 MAComponentTargetingModeIndicator::WriteAttributes
bool MAComponentTargetingModeIndicator::saveProperties(moe::DBPropertyBag& bag) {
    using moe::Variant;
    bag.set("PlayerID", Variant::makeUInt32(m_playerId));
    bag.set("AdditiveBlend", Variant::makeInt32(m_additive ? 1 : 0));
    for (std::size_t i = 0; i < kModes; ++i) {
        bag.set(std::format("SpriteFile{}", i), Variant::makeString(m_spriteFiles[i]));
        bag.set(std::format("DiffuseColor{}", i), colourVariant(m_colours[i]));
        bag.set(std::format("SpriteAlpha{}", i), Variant::makeInt32(m_alphas[i]));
    }
    return MAComponent::saveProperties(bag);
}

// MA 0x000b4700 MAComponentTargetingModeIndicator::Initialize, MA 0x000b470e (its tail)
bool MAComponentTargetingModeIndicator::initialize() {
    if (!GoGuiComponent::initialize())
        return false;
    engine::MovieManager* movies = engine::MovieManager::get(nullptr); // MA 0x00206640
    for (std::size_t i = 0; i < kModes; ++i) {
        if (m_spriteFiles[i].empty())
            continue;
        if (!movies->loadDescriptor(m_spriteFiles[i], &m_sprites[i])) // MA 0x002066b0
            return false;
    }
    return true;
}

// MA 0x000b44e0 MAComponentTargetingModeIndicator::Release
void MAComponentTargetingModeIndicator::release() {
    for (engine::Movie*& sprite : m_sprites)
        MAComponentMovie::releaseMovie(sprite); // slot 2, then slot 0 (deleting)
    GoGuiComponent::release();
}

// MA 0x000b4760 MAComponentTargetingModeIndicator::Render
bool MAComponentTargetingModeIndicator::render() {
    if (!MAComponent::render())
        return false;
    const engine::GoGuiRect r = viewport();
    if (formShowsOutlines())
        engine::Sprite2DMgr::get()->drawFrame(rectInts(r).data(),
                                              kOutlineColour); // MA 0x000111d0, 0x00048780
    // The original reads the mode here; see readMode. OpenMA: a mode past
    // the two sprites (the HUD's byte holds 0 or 1) draws nothing instead of
    // reading past them.
    if (m_mode >= kModes || m_sprites[m_mode] == nullptr)
        return true;
    engine::Movie* sprite = m_sprites[m_mode];
    const Rgba8& c = m_colours[m_mode];
    const Rgba8 colour = {c[0], c[1], c[2], static_cast<std::uint8_t>(m_alphas[m_mode])};
    sprite->setRect(r.x, r.y, r.width, r.height); // slot 12
    sprite->setColor(colour);                     // slot 14
    sprite->setBlend(m_additive ? 3 : 2);         // slot 21
    sprite->draw();                               // slot 22
    return true;
}

// MA 0x000b4520 MAComponentTargetingModeIndicator::Update
bool MAComponentTargetingModeIndicator::update() {
    if (!GoGuiComponent::update()) // MA 0x00011690
        return false;
    if (m_mode < kModes && m_sprites[m_mode] != nullptr)
        m_sprites[m_mode]->update(); // slot 20
    if (isDrawnByForm())
        readMode(); // OpenMA: the frame-rate split of Render
    return true;
}

// The mode read of MA 0x000b4760
void MAComponentTargetingModeIndicator::readMode() {
    if (GameOptions::get().game() == nullptr) // MA 0x000e5620, +0x124
        return;
    MAPlayer* player = PlayerList::local(static_cast<std::int32_t>(m_playerId)); // MA 0x000d2e70
    if (player == nullptr || player->hud() == nullptr)                           // +0xf4
        return;
    m_mode = player->hud()->selectedGroup();
}

} // namespace ma::game
