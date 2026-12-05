#pragma once

// The members of unit G04's entity classes (MAEntity, MACorporal,
// MADummyObj) and of their physics body (unit E16) that the World and the
// Game reach on entities they hold as MoeEntity: players' vehicles, spawn
// points, the level's corporals. Each helper is the class's own member.
//
// OpenMA: the original reads them unchecked, knowing the class. Until every
// subclass is ported an entity can be a stand-in (a plain MoeEntity), and
// until MAPhysicsBody (unit G07) lands a corporal has no body; such an
// entity, or none, answers a neutral value and takes no write.

#include "core/Vector.h"
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/physics/MoePhysicsBody.h"
#include "game/entity/MACorporal.h"
#include "game/entity/MADummyObj.h"
#include "game/entity/MAEntity.h"

#include <cstdint>

namespace ma::game::entity_access {

// --- MAEntity -------------------------------------------------------------------------------

inline std::int32_t hitPoints(engine::MoeEntity* e) { // +0x88
    const MAEntity* m = asMAEntity(e);
    return m != nullptr ? m->hitPoints() : 0;
}
inline std::int32_t nation(engine::MoeEntity* e) { // +0x90
    const MAEntity* m = asMAEntity(e);
    return m != nullptr ? m->nation() : 0;
}
inline bool indestructible(engine::MoeEntity* e) { // +0x94
    const MAEntity* m = asMAEntity(e);
    return m != nullptr && m->indestructible();
}
inline std::int32_t shadowCasterType(engine::MoeEntity* e) { // +0x74
    const MAEntity* m = asMAEntity(e);
    return m != nullptr ? m->shadowCasterType() : 0;
}
inline std::int32_t shadowReceiverType(engine::MoeEntity* e) { // +0x78
    const MAEntity* m = asMAEntity(e);
    return m != nullptr ? m->shadowReceiverType() : 0;
}

// --- MADummyObj -----------------------------------------------------------------------------

// slot 24 (+0x60) MA 0x000d3cb0: the position (+0x98).
inline Vec3 dummyPosition(engine::MoeEntity* e) {
    if (e == nullptr || !e->isKindOf(engine::classId("MADummyObj")))
        return Vec3{};
    return static_cast<MADummyObj*>(e)->position();
}

// --- MACorporal -----------------------------------------------------------------------------

inline std::uint32_t flags(engine::MoeEntity* e) { // +0x9c
    const MACorporal* c = asCorporal(e);
    return c != nullptr ? c->corporalFlags() : 0;
}
inline void setFlags(engine::MoeEntity* e, std::uint32_t value) {
    if (MACorporal* c = asCorporal(e))
        c->setCorporalFlags(value);
}
inline engine::SceneNode* sceneNode(engine::MoeEntity* e) { // +0xa8
    const MACorporal* c = asCorporal(e);
    return c != nullptr ? c->sceneNode() : nullptr;
}
// MA 0x000e5e30 MACorporal::GetPhysicsBody (+0xa0)
inline engine::MoePhysicsBody* body(engine::MoeEntity* e) {
    const MACorporal* c = asCorporal(e);
    return c != nullptr ? c->physicsBody() : nullptr;
}
// MA 0x000e7700 MACorporal::GetPosition, MA 0x000e7760 MACorporal::GetHeading
inline Vec3 position(engine::MoeEntity* e) {
    const MACorporal* c = asCorporal(e);
    return c != nullptr ? c->position() : Vec3{};
}
inline X87 heading(engine::MoeEntity* e) {
    const MACorporal* c = asCorporal(e);
    return c != nullptr ? c->heading() : 0.0;
}
// MA 0x000e76b0, MA 0x000e7790
inline void setPosition(engine::MoeEntity* e, const Vec3& p) {
    if (MACorporal* c = asCorporal(e))
        c->setPosition(p);
}
inline void setHeading(engine::MoeEntity* e, float h) {
    if (MACorporal* c = asCorporal(e))
        c->setHeading(h);
}
inline std::uint32_t weaponLoadoutUid(engine::MoeEntity* e) { // +0xb8
    const MACorporal* c = asCorporal(e);
    return c != nullptr ? c->weaponLoadoutUid() : 0;
}
inline void setWeaponLoadout(engine::MoeEntity* e, std::uint32_t templateUid, engine::MoeEntity* loadout) {
    if (MACorporal* c = asCorporal(e))
        c->setWeaponLoadout(templateUid, loadout); // +0xb8, +0xbc
}
inline void setModifierTree(engine::MoeEntity* e, engine::MoeEntity* tree) { // +0xc0
    if (MACorporal* c = asCorporal(e))
        c->setModifierTree(tree);
}
// +0x114, +0x118, +0x11c: MAGameState's collision schedule.
inline float collisionInterval(engine::MoeEntity* e) {
    const MACorporal* c = asCorporal(e);
    return c != nullptr ? c->collisionInterval() : 0.0f;
}
inline float collisionTime(engine::MoeEntity* e) {
    const MACorporal* c = asCorporal(e);
    return c != nullptr ? c->lastCollisionTime() : 0.0f;
}
inline void setCollisionTime(engine::MoeEntity* e, float time) {
    if (MACorporal* c = asCorporal(e))
        c->setLastCollisionTime(time);
}
inline std::int32_t collisionThrottled(engine::MoeEntity* e) {
    const MACorporal* c = asCorporal(e);
    return c != nullptr ? c->collisionThrottled() : 0;
}
// MA 0x000e9b20 MACorporal::LoadMTB(0, 0)
inline void loadMtb(engine::MoeEntity* e) {
    if (MACorporal* c = asCorporal(e))
        c->loadMtb(false, false);
}
// MA 0x000e8570 (OpenMA: MACorporal::ClonePowerupDrops)
inline void clonePowerupDrops(engine::MoeEntity* e) {
    if (MACorporal* c = asCorporal(e))
        c->clonePowerupDrops();
}
// MA 0x000e96d0 (OpenMA: MACorporal::RefillWeaponGroups)
inline void refillWeaponGroups(engine::MoeEntity* e, std::uint32_t count) {
    if (MACorporal* c = asCorporal(e))
        c->refillWeaponGroups(count);
}
// MA 0x000e5dc0 (OpenMA: MACorporal::ApplyShadowType)
inline void applyShadowType(engine::MoeEntity* e) {
    if (MACorporal* c = asCorporal(e))
        c->applyShadowType();
}
// slot 34 (+0x88): MACorporal's is MA 0x000e7c60 FreezeSteer, which takes
// one argument and ignores it (`ret 4`); the caller passes the player index.
inline void slot34(engine::MoeEntity* e, std::int32_t /*player*/) {
    if (MACorporal* c = asCorporal(e))
        c->freezeSteer();
}

} // namespace ma::game::entity_access
