#include "game/weapons/BlastDamage.h"

#include "core/Scalar.h"
#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntity.h"
#include "engine/physics/MoeImpactInfo.h"
#include "engine/scene/SceneNode.h"
#include "engine/spatial/SDS.h"
#include "game/entity/MACorporal.h"
#include "game/entity/MAEntity.h"
#include "game/mech/MAMessages.h"
#include "game/world/World.h"

#include <vector>

namespace ma::game {

using engine::classId;
using engine::MoeEntity;

// MA 0x0018ef00 BlastDamage::Fire
void BlastDamage::fire(const Vec3& center, MoeEntity* source) {
    m_center = center;
    m_source = source;
    if (m_radius == 0.0f || m_amount == 0) // a NaN radius goes on
        return;
    engine::SDS* sds = World::get().sds(); // MA 0x000cb000, 0x00070b30 (+0x18)
    if (sds == nullptr)
        return;
    static std::vector<void*> found; // 0x003894e4 (atexit MA 0x002382b0)
    found.clear();
    if (sds->querySphere(m_center, m_radius, found) == 0) // slot 5 (+0x14)
        return;
    for (std::size_t i = 0; i < found.size(); ++i) {
        auto* owner = static_cast<MoeEntity*>(static_cast<engine::SceneNode*>(found[i])->owner()); // +0x150
        if (owner != nullptr)
            damageEntity(owner);
    }
}

// MA 0x0018ed10 BlastDamage::DamageEntity
void BlastDamage::damageEntity(MoeEntity* entity) {
    if (entity == nullptr || entity->hasFlag(engine::moe_flag::Flag100))
        return;
    if (!entity->isKindOf(classId("MAEntity"))) // 0x00388b08
        return;
    const MAEntity* target = asMAEntity(entity);
    if (target == nullptr || target->indestructible() || target->hitPoints() <= 0) // +0x94, +0x88
        return;
    if (!entity->isKindOf(classId("MACorporal")) || entity->isKindOf(classId("MAProjectile")))
        return;
    if (!entity->isCollidable()) // slot 6
        return;
    const MACorporal* corporal = asCorporal(entity);
    engine::SceneNode* node = corporal != nullptr ? corporal->sceneNode() : nullptr; // +0xa8
    if (node == nullptr)
        return;
    const Vec3 offset = node->worldSphere().center - m_center;            // MA 0x000300e0 (+0xd8)
    const X87 distance = math::fastLength3(offset.x, offset.y, offset.z); // MA 0x00030110
    if (distance > m_radius)
        return;
    engine::MoeImpactInfo impact;
    impact.initFromBody(nullptr); // MA 0x0021b030
    impact.leverArm = Vec3{};
    impact.normal = Vec3{0.0f, 1.0f, 0.0f};
    impact.other = m_source;
    impact.contact = nullptr;
    MADamageMsg msg(entity, m_source); // MA 0x00188670 (receiver, sender)
    msg.impact = impact;
    msg.splash = true;
    msg.post(); // MA 0x00188760
}

} // namespace ma::game
