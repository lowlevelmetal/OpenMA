#pragma once

// What unit G12's AI states share: the game clock, the class ids they test,
// the unit's body and mover, the Follow update the 'Mech and the person run,
// and the two danger points the person's Flee reads.

#include "core/Math.h"

#include <cstdint>

namespace ma::engine {
class MoeAIBrainRoot;
class MoeEntity;
class MoePhysicsBody;
} // namespace ma::engine

namespace ma::game {
class MAMover;
class MAPhysicsBody;
} // namespace ma::game

namespace ma::game::ai_state {

// The game clock (Timer 0x00364610, seconds) and its whole milliseconds
// (0x00364608).
X87 gameTime();
std::uint32_t gameTimeMs();

// The class ids the states test (the globals 0x00388b78 MAPerson,
// 0x00388b84 MAFlyer, 0x00388e60 MATank, 0x00388d58 MAAttack; MAMech is
// class_ids::MAMech()).
std::uint32_t personClassId();
std::uint32_t tankClassId();
std::uint32_t attackClassId();

// The entity's MACorporal physics body (MA 0x000e5e30
// MACorporal::GetPhysicsBody), always an MAPhysicsBody; null for none or a
// stand-in (OpenMA: the original reads it unchecked).
engine::MoePhysicsBody* bodyOf(engine::MoeEntity* entity);
MAPhysicsBody* physicsOf(engine::MoeEntity* entity);
// The entity as an MAMover; null for none or a stand-in.
MAMover* asMover(engine::MoeEntity* entity);
// MA 0x0006bf50 MoeEntityLibrary::FindByUID(uid, true) through the owner's
// library (+0x68); null without one (OpenMA).
engine::MoeEntity* findByUid(engine::MoeEntity* owner, std::uint32_t uid);

// The Follow update after the class's own prologue: MA 0x0019c300
// MAMechFollowState::OnUpdate and MA 0x001a0f50 MAPersonFollowState::OnUpdate
// from their FindByUID of the followed entity on (the two bodies are the
// same).
void updateFollow(engine::MoeAIBrainRoot* brain);

// The globals 0x00387e90 (a flag) and 0x00387e9c, 0x00387ea8 (two points)
// that the person's Flee (MA 0x001a0100) and the vehicle's Driving state
// (MA 0x001a81e0, unit G42) read: points to keep 20 units away from. No code
// in the executable writes them (static zeroes: inferred, a feature left
// off), so the flag stays false in retail; OpenMA keeps them settable for
// tests.
struct DangerPoints {
    bool active = false; // 0x00387e90
    Vec3 first;          // 0x00387e9c
    Vec3 second;         // 0x00387ea8
};
DangerPoints& dangerPoints();

} // namespace ma::game::ai_state
