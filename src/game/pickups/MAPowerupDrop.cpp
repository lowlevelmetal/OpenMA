#include "game/pickups/MAPowerupDrop.h"

#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/physics/MoePhysicsBody.h"
#include "game/entity/MACorporal.h"
#include "game/fx/G21Pending.h"
#include "game/pickups/MAPowerUp.h"
#include "game/player/GameOptions.h"
#include "game/world/World.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using moe::Variant;
namespace pending = g21_pending;
namespace cf = corporal_flag;

// MA 0x00188db0 (the constructor inline in Create)
MAPowerupDrop::MAPowerupDrop() {
    m_flags |= engine::moe_flag::Group;
    m_updateChildren = false; // +0x35
}

// MA 0x001889f0 (scalar deleting), MA 0x00188870
MAPowerupDrop::~MAPowerupDrop() = default;

// MA 0x00188db0 MAPowerupDrop::Create
std::unique_ptr<MoeEntity> MAPowerupDrop::create() {
    return std::make_unique<MAPowerupDrop>();
}

// MA 0x00188960
const char* MAPowerupDrop::typeName() const {
    return "Powerup Drop";
}

// MA 0x00188860 MAPowerupDrop::GetClassInfo
const moe::ClassInfo* MAPowerupDrop::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAPowerupDrop");
    return info;
}

// MA 0x00188890: then MA 0x00070d30 (true). OpenMA: a null parent is not
// valid (the original asks it its class).
bool MAPowerupDrop::isValidParent(MoeEntity* parent) {
    return parent &&
           (parent->isKindOf(classId("MACorporal")) || parent->isKindOf(classId("MACrateGenerator")));
}

// MA 0x00188970. OpenMA: nothing without a library.
bool MAPowerupDrop::preActivate() {
    if (!m_library)
        return true;
    MoeEntity* e =
        World::get().spawnTemplate(m_library, m_powerupTemplate, true, true, false); // MA 0x000cb450
    if (e) {
        m_library->preActivateTree(*e);   // MA 0x0006be30
        m_library->destroyEntityTree(*e); // MA 0x0006c840
    }
    return true;
}

// MA 0x001889b0. The original asks IsKindOf(MAPowerupDrop) of the source and
// ignores the answer. OpenMA: copied only from an MAPowerupDrop.
void MAPowerupDrop::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MAPowerupDrop")))
        m_powerupTemplate = static_cast<const MAPowerupDrop&>(src).m_powerupTemplate;
    MAEntity::copyFrom(src, keepIdentity); // MA 0x00103380
}

// MA 0x00188ae0 MAPowerupDrop::SpawnPowerups. In a network game (unless
// `local`), only the host sends the spawn to the peers (World +0x48 slot 8,
// with this drop's template and count), and the index counts on everywhere.
// Otherwise, with 0 <= spawned < count, a library and the terrain entity,
// each of the NumPowerups power-ups: the template spawned (scene nodes,
// loadouts, activated; a spawn that fails or is no MAPowerUp ends the
// whole loop), keyed keyBase + i when keyBase is not 0, pre-activated,
// made the terrain's first child; its body placed at `at` moved along the
// cross by the running index n (n % 4 picks +x, +z, -x, -z; (n / 4 + 1)
// times 5 when count > 1, else 0); corporal flag 0x100, the visual sync
// (flag 0x1000) cleared, the model synced (slot 21); an owned drop (`limit`,
// or the parent corporal's IsOwned) puts it on the active list and, in a
// network game, starts its expiry; the index counts on.
void MAPowerupDrop::spawnPowerups(std::int32_t count, std::int32_t* spawned, const Vec3& at, bool local,
                                  std::uint32_t keyBase, bool limit) {
    if (!local && GameOptions::get().isMultiplayer()) { // MA 0x000e5620, +0x84
        World& world = World::get();
        if (world.netIsHost())                                                               // MA 0x000c7260
            world.netSendSpawnEffect(count, *spawned, at, m_powerupTemplate, m_numPowerups); // MA 0x000c7310
        ++*spawned;
        return;
    }
    MoeEntity* terrain = pending::MATerrain_instance(); // 0x387d34
    if (!(*spawned < count) || *spawned < 0 || count < 1 || !m_library || !terrain)
        return;
    float stepX = 0.0f;
    float stepZ = 0.0f;
    if (count >= 2) {
        stepZ = kSpacing;
        stepX = kSpacing;
    }
    bool owned = limit;
    if (!limit && parent() && parent()->isKindOf(classId("MACorporal")))
        owned = static_cast<MACorporal*>(parent())->isOwned(); // MA 0x000e77c0
    for (std::uint32_t i = 0; i < m_numPowerups; ++i) {
        MoeEntity* e = World::get().spawnTemplate(m_library, m_powerupTemplate, true, true, true);
        MAPowerUp* powerUp = asPowerUp(e);
        if (!powerUp)
            return; // (the original leaves a spawned entity of another class as it is)
        if (keyBase != 0) {
            e->setKey(i + keyBase);      // +0x38
            m_library->registerByKey(e); // MA 0x0006c6b0
        }
        m_library->preActivateTree(*e);                              // MA 0x0006be30
        e->attachTo(terrain, false);                                 // MA 0x00070bc0
        if (engine::MoePhysicsBody* body = powerUp->physicsBody()) { // MA 0x000e5e30
            float x = at.x;
            float z = at.z;
            const std::int32_t n = *spawned;
            const X87 steps = static_cast<X87>(n / 4 + 1);
            switch (n % 4) {
            case 0:
                x = static_cast<float>(steps * stepX + x);
                break;
            case 1:
                z = static_cast<float>(steps * stepZ + z);
                break;
            case 2:
                x = static_cast<float>(x - steps * stepX);
                break;
            case 3:
                z = static_cast<float>(z - steps * stepZ);
                break;
            default:
                break;
            }
            body->state().position = Vec3{x, at.y, z}; // body +0x48
        }
        powerUp->setCorporalFlags(powerUp->corporalFlags() | cf::GameCritical);
        powerUp->setFlag12(false);   // MA 0x000cec00
        powerUp->syncModelToBody(0); // slot 21 (+0x54)
        if (owned) {
            powerUp->pushActive(); // MA 0x000cfd90
            if (GameOptions::get().isMultiplayer())
                powerUp->startExpiry(); // MA 0x000cef60
        }
        ++*spawned;
    }
}

// MA 0x00188ea0 MAPowerupDrop::SaveAttributes
bool MAPowerupDrop::saveProperties(moe::PropertyBag& bag) {
    bag.set("PowerupDrop", Variant::makeUInt32(m_powerupTemplate));
    bag.set("NumPowerups", Variant::makeUInt32(m_numPowerups));
    return MAEntity::saveProperties(bag); // MA 0x00103ae0
}

// MA 0x00189020 MAPowerupDrop::LoadProperties
bool MAPowerupDrop::loadProperties(const moe::PropertyBag& bag) {
    m_powerupTemplate = bag.get("PowerupDrop", Variant::makeUInt32(m_powerupTemplate)).asUInt32();
    m_numPowerups = bag.get("NumPowerups", Variant::makeUInt32(m_numPowerups)).asUInt32();
    return MAEntity::loadProperties(bag); // MA 0x00103ff0
}

MAPowerupDrop* asPowerupDrop(MoeEntity* entity) {
    return entity && entity->isKindOf(classId("MAPowerupDrop")) ? static_cast<MAPowerupDrop*>(entity)
                                                                : nullptr;
}

} // namespace ma::game
