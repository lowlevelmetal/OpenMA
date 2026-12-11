#pragma once

// The reticle's ray cast (unit G14, local/re/maps/camera.md 10.6): what lies
// under the reticle, for the aim point when no target is assigned and for the
// reticle's colour. The HUD keeps one at +0xec (8 bytes: the scene and the
// vehicle, no vtable).

#include "core/Math.h"
#include "engine/scene/SceneQuery.h"

#include <cstdint>

namespace ma::engine {
class MoeEntity;
class SceneMgr;
class SceneNode;
} // namespace ma::engine

namespace ma::game {

class MACorporal;

class ReticleCaster {
public:
    // MA 0x00197b70 (named ReticleCaster::ReticleCaster; the /OPT:ICF
    // two-word constructor src/engine/terrain/Terrain.cpp also cites).
    ReticleCaster(engine::SceneMgr* scene, engine::MoeEntity* vehicle) : m_scene(scene), m_vehicle(vehicle) {}

    // MA 0x00197b90 ReticleCaster::IsFriendly: the entity's nation is 6, or
    // there is no vehicle, or it is the vehicle's.
    bool isFriendly(const MACorporal& entity) const;
    // MA 0x00197bc0 ReticleCaster::CastRay: the first hit of `ray` within
    // `length` (the scene's ray query, type 3, through the targeting filter)
    // into `outPoint`; when the node hit belongs to a corporal its UID goes to
    // `outUid` and, unless it is indestructible, `outDamageable` is set and
    // `outFriendly` tells isFriendly. Both flags are cleared first. Answers
    // whether something was hit.
    bool castRay(const Ray& ray, float length, Vec3* outPoint, bool* outDamageable, bool* outFriendly,
                 std::uint32_t* outUid) const;
    // MA 0x00197cd0 ReticleCaster::GetAimPoint: `outFriendly` cleared; with a
    // target its target point (MACorporal slot 36), without one castRay. When
    // that fails the point is ray.PointAt(length).
    bool getAimPoint(const Ray& ray, float length, engine::MoeEntity* target, Vec3* outPoint,
                     bool* outDamageable, bool* outFriendly, std::uint32_t* outUid) const;

    engine::SceneMgr* scene() const { return m_scene; }
    engine::MoeEntity* vehicle() const { return m_vehicle; }

private:
    engine::SceneMgr* m_scene = nullptr;    // +0x00
    engine::MoeEntity* m_vehicle = nullptr; // +0x04
};

} // namespace ma::game
