#include "game/hud/ReticleCaster.h"

#include "engine/scene/SceneMgr.h"
#include "engine/scene/SceneNode.h"
#include "game/entity/MACorporal.h"
#include "game/hud/G14Pending.h"

namespace ma::game {

namespace pending = g14_pending;
using engine::MoeEntity;

// The nation every side treats as friendly (MA 0x00197b90, 0x001997e0).
inline constexpr std::int32_t kNeutralNation = 6;

// MA 0x001a8990 TargetRayFilter::Accept (unit G20) through the filter's slot 0.
bool TargetRayFilter::accept(engine::SceneNode* node) {
    return pending::TargetRayFilter_accept(m_shooter, node);
}

// MA 0x00197b90 ReticleCaster::IsFriendly. OpenMA: a vehicle that is no
// MAEntity (never the case: the HUD's vehicle is a corporal) counts as none.
bool ReticleCaster::isFriendly(const MACorporal& entity) const {
    const MAEntity* vehicle = asMAEntity(m_vehicle);
    return entity.nation() == kNeutralNation || vehicle == nullptr || entity.nation() == vehicle->nation();
}

// MA 0x00197bc0 ReticleCaster::CastRay
bool ReticleCaster::castRay(const Ray& ray, float length, Vec3* outPoint, bool* outDamageable,
                            bool* outFriendly, std::uint32_t* outUid) const {
    TargetRayFilter filter(m_vehicle);
    engine::SceneQuery query;
    query.initRayFiltered(ray, length, &filter); // MA 0x00051fb0
    query.type = static_cast<std::int32_t>(engine::SceneQueryType::Type3);
    engine::SceneQueryResult result;
    // OpenMA: no scene (a test's HUD), no hit.
    const bool hit = m_scene != nullptr && m_scene->rayQuery(query, result); // MA 0x0004b7c0
    *outDamageable = false;
    *outFriendly = false;
    if (!hit)
        return hit;
    *outPoint = ray.pointAt(result.distance); // MA 0x001f7d50
    if (result.node == nullptr)
        return hit;
    auto* owner = static_cast<MoeEntity*>(result.node->owner()); // node +0x150
    MACorporal* corporal = asCorporal(owner);
    if (corporal == nullptr)
        return hit;
    *outUid = corporal->uid();
    if (corporal->indestructible())
        return hit;
    *outDamageable = true;
    if (isFriendly(*corporal))
        *outFriendly = true;
    return hit;
}

// MA 0x00197cd0 ReticleCaster::GetAimPoint. The original asks IsKindOf
// (MACorporal) of the target and ignores the answer, then calls its slot 36.
// OpenMA: a target that is no MACorporal (the targets are movers) has no
// target point.
bool ReticleCaster::getAimPoint(const Ray& ray, float length, MoeEntity* target, Vec3* outPoint,
                                bool* outDamageable, bool* outFriendly, std::uint32_t* outUid) const {
    *outFriendly = false;
    bool hit = false;
    if (target != nullptr) {
        MACorporal* corporal = asCorporal(target);
        hit = corporal != nullptr && corporal->getTargetPoint(*outPoint); // slot 36 (+0x90)
    } else {
        hit = castRay(ray, length, outPoint, outDamageable, outFriendly, outUid);
    }
    if (!hit)
        *outPoint = ray.pointAt(length);
    return hit;
}

} // namespace ma::game
