#include "game/pickups/MACrateGenerator.h"

#include "core/Scalar.h"
#include "core/Transform.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/sprite/RenderHelper.h"
#include "game/pickups/MAPowerUp.h"
#include "game/pickups/MAPowerupDrop.h"
#include "game/player/GameOptions.h"
#include "game/world/World.h"
#include "moe/PropertyBag.h"

#include <bit>

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using moe::Variant;

namespace {

// The helper arrow's pitch (0xbfc90fdb, -pi/2: pointing down).
constexpr float kArrowPitch = std::bit_cast<float>(0xbfc90fdbu);

} // namespace

// MA 0x00179d90 MACrateGenerator::MACrateGenerator
MACrateGenerator::MACrateGenerator() {
    m_byte80 = 0;
    m_flags = (m_flags & ~engine::moe_flag::Templated) | 0x508u;
}

// MA 0x00179de0 MACrateGenerator::ScalarDeletingDtor, MA 0x00179ca0
MACrateGenerator::~MACrateGenerator() = default;

// MA 0x0017a0d0 MACrateGenerator::Create
std::unique_ptr<MoeEntity> MACrateGenerator::create() {
    return std::make_unique<MACrateGenerator>();
}

// MA 0x00179ce0
const char* MACrateGenerator::typeName() const {
    return "Powerup respawner (Multiplayer only)";
}

// MA 0x00179c90 MACrateGenerator::GetClassInfo
const moe::ClassInfo* MACrateGenerator::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MACrateGenerator");
    return info;
}

// MA 0x00179e00: the game time stored as a float.
bool MACrateGenerator::activate() {
    if (!MADummyObj::activate()) // MA 0x00122280
        return false;
    m_lastRespawn = static_cast<float>(engine::gameTimer().gameTime());
    return true;
}

// MA 0x00179d50 MACrateGenerator::CopyFrom. The original asks
// IsKindOf(MACrateGenerator) of the source and ignores the answer. OpenMA:
// copied only from an MACrateGenerator.
void MACrateGenerator::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(classId("MACrateGenerator")))
        m_respawnTime = static_cast<const MACrateGenerator&>(src).m_respawnTime;
    MADummyObj::copyFrom(src, keepIdentity); // MA 0x0017c1f0
}

// MA 0x00179eb0. The original asks IsKindOf(MAPowerupDrop) of the child and
// ignores the answer.
MoeEntity* MACrateGenerator::nextDrop() {
    if (!child())
        return nullptr;
    MoeEntity* next = nullptr;
    if (m_lastDropUid != 0 && m_library) {
        if (MoeEntity* last = m_library->findByUid(m_lastDropUid, true)) // MA 0x0006bf50
            next = last->sibling();
    }
    if (!next)
        next = child();
    m_lastDropUid = next->uid();
    return next;
}

// MA 0x00179f00. The original reads the library's root (+0x08) once for
// nothing, then again for the terrain (MA 0x0006d6f0).
bool MACrateGenerator::powerupNearby() const {
    // OpenMA: no library, root or terrain finds nothing (the original reads
    // through them).
    MoeEntity* root = m_library ? m_library->root() : nullptr;
    MoeEntity* terrain = root ? root->findChildOfClass(classId("MATerrain")) : nullptr;
    if (!terrain)
        return false;
    for (MoeEntity* c = terrain->child(); c; c = c->sibling()) {
        if (!c->isExactly(classId("MAPowerUp")))
            continue;
        const Vec3 p = static_cast<MAPowerUp*>(c)->position(); // MA 0x000e7700
        const float dx = static_cast<float>(static_cast<X87>(m_position.x) - p.x);
        const float dy = static_cast<float>(static_cast<X87>(m_position.y) - p.y);
        const float dz = static_cast<float>(static_cast<X87>(m_position.z) - p.z);
        if (math::fastLength3(dx, dy, dz) < kBlockRadius) // MA 0x001f5900
            return true;
    }
    return false;
}

// MA 0x00179fb0 MACrateGenerator::Update: on the host of a network game, with
// the game time as a float: a power-up nearby restarts the wait; otherwise,
// once more than RespawnTime has passed, the wait restarts and the next drop
// spawns one power-up at the position (an owned, limited spawn with no key).
// MAEntity's update (MA 0x00124720) follows either way.
void MACrateGenerator::update(std::uint32_t dtMs) {
    if (GameOptions::get().isMultiplayer() && World::get().netIsHost()) { // MA 0x000e5620, 0x000c7260
        const float now = static_cast<float>(engine::gameTimer().gameTime());
        if (powerupNearby()) {
            m_lastRespawn = now;
            MADummyObj::update(dtMs); // MA 0x00124720
            return;
        }
        if (static_cast<X87>(now) - m_lastRespawn > m_respawnTime) {
            m_lastRespawn = now;
            // OpenMA: a child that is no MAPowerupDrop drops nothing (the
            // original calls it as one).
            if (MAPowerupDrop* drop = asPowerupDrop(nextDrop())) {
                std::int32_t spawned = 0;
                drop->spawnPowerups(1, &spawned, m_position, false, 0, true); // MA 0x00188ae0
            }
        }
    }
    MADummyObj::update(dtMs);
}

// MA 0x0017a070: the colour's bytes as stored (B, G, R, A in memory): 00 80
// ff ff.
void MACrateGenerator::drawHelper() {
    engine::RenderHelper* helper = engine::RenderHelper::get(); // MA 0x00011900
    Transform rotation;
    rotation.setEuler(0.0f, kArrowPitch, 0.0f);                                     // MA 0x001f56c0
    helper->drawArrow(m_position, rotation, 10.0f, 1.0f, {0x00, 0x80, 0xff, 0xff}); // MA 0x0004aac0
}

// MA 0x0017a180 MACrateGenerator::SaveProperties
bool MACrateGenerator::saveProperties(moe::PropertyBag& bag) {
    bag.set("RespawnTime", Variant::makeFloat(m_respawnTime));
    return MADummyObj::saveProperties(bag); // MA 0x0017c4a0
}

// MA 0x0017a260 MACrateGenerator::LoadProperties
bool MACrateGenerator::loadProperties(const moe::PropertyBag& bag) {
    m_respawnTime = bag.get("RespawnTime", Variant::makeFloat(m_respawnTime)).asFloat();
    return MADummyObj::loadProperties(bag); // MA 0x0017c580
}

} // namespace ma::game
