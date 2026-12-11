#pragma once

// Unit G10's calls into original functions other units port
// (local/re/port/PLAN.md 4.7). Each stub is named after its target, logs
// "pending: <address> <name>" once per call site (core/Pending.h) and returns
// a neutral value. The unit that ports a target replaces the stub's callers
// with the real call and deletes the stub; search for "MA_PENDING(0x<address>".
//
// Reads and writes of other units' objects' fields go through stubs too,
// cited with the owning class's constructor (or the function the field
// belongs to) and the offset, so that the owner finds them the same way.
//
// The brains (unit G11). Each unit embeds its MAAIBrain subclass in the
// original (MAPerson at +0x238, the others at +0x1e4), constructed by the
// unit's constructor and destroyed by its destructor. Until G11 lands the
// constructors' stubs make no brain (null) and every call on a null brain
// is a no-op; Attach answers true so that the units still activate.

#include "core/Math.h"

#include <cstdint>

namespace ma::engine {
class MoeEntity;
} // namespace ma::engine

namespace ma::game {
class MAAIBrain;
class MAMover;
} // namespace ma::game

namespace ma::game::g10_pending {

// --- G11: the brains ----------------------------------------------------------------------------
// MA 0x0018c4e0 MAPersonAIBrain::MAPersonAIBrain, 0x0018ca70
// MAFlyerAIBrain::MAFlyerAIBrain, 0x00190650 MATurretAIBrain::MATurretAIBrain,
// 0x00190940 MATankAIBrain::MATankAIBrain, 0x00190e90
// MAVehicleAIBrain::MAVehicleAIBrain: the owner's brain (null while pending).
MAAIBrain* MAPersonAIBrain_create(MAMover* owner);
MAAIBrain* MAFlyerAIBrain_create(MAMover* owner);
MAAIBrain* MATurretAIBrain_create(MAMover* owner);
MAAIBrain* MATankAIBrain_create(MAMover* owner);
MAAIBrain* MAVehicleAIBrain_create(MAMover* owner);
// MA 0x0018c4d0, 0x0018ca60, 0x00190610, 0x001908d0, 0x00190e30: the
// brains' destructors, which the owners' destructors run.
void MAPersonAIBrain_destroy(MAAIBrain* brain);
void MAFlyerAIBrain_destroy(MAAIBrain* brain);
void MATurretAIBrain_destroy(MAAIBrain* brain);
void MATankAIBrain_destroy(MAAIBrain* brain);
void MAVehicleAIBrain_destroy(MAAIBrain* brain);
// slot 5 (+0x14) Attach(owner): MA 0x0018c9f0 MAPersonAIBrain::Attach,
// 0x0018cd00 (MAFlyerAIBrain), 0x001907e0 (MATurretAIBrain), 0x001908e0
// (MATankAIBrain), 0x00190e40 (MAVehicleAIBrain). True while pending.
bool MAPersonAIBrain_attach(MAAIBrain* brain, MAMover* owner);
bool MAFlyerAIBrain_attach(MAAIBrain* brain, MAMover* owner);
bool MATurretAIBrain_attach(MAAIBrain* brain, MAMover* owner);
bool MATankAIBrain_attach(MAAIBrain* brain, MAMover* owner);
bool MAVehicleAIBrain_attach(MAAIBrain* brain, MAMover* owner);
// slot 6 (+0x18) MA 0x0018bc90 MAAIBrain::Update (every brain's).
void MAAIBrain_update(MAAIBrain* brain);
// slot 10 (+0x28) MA 0x00190620 (MATurretAIBrain's; the others' is the
// "return 0" MA 0x00105c20): MATurret's slot 26 jumps to it.
std::int32_t MATurretAIBrain_slot10(MAAIBrain* brain);
// MAAIBrain +0x84 (constructor MA 0x0018a230 MAAIBrain::MAAIBrain): the
// brain runs (MAMover's "AI Enabled"); a crashing flyer or vehicle clears it.
void MAAIBrain_setEnabled(MAAIBrain* brain, bool enabled);
// MAAIBrain +0x88 (constructor MA 0x0018a230): the current target entity.
engine::MoeEntity* MAAIBrain_target(const MAAIBrain* brain);
// MAPersonAIBrain +0x194 (constructor MA 0x0018c4e0; MAPerson +0x3cc): set
// by the person's attack states when it fires, cleared by the person's
// animation update after it starts the firing animation.
bool MAPersonAIBrain_fired(const MAAIBrain* brain);
void MAPersonAIBrain_clearFired(MAAIBrain* brain);
// MAFlyerAIBrain +0x1ac (constructor MA 0x0018ca70; MAFlyer +0x390): the
// height the helicopter holds.
float MAFlyerAIBrain_holdHeight(const MAAIBrain* brain);

// --- core (a foundation function not ported yet) -----------------------------------------------
// MA 0x00037d00 Vec3::RotateY(in, angle, out): Math::SinCos of the angle,
// out = (c x + s z, y, c z - s x). The kicked vehicle's push; the vector
// unchanged while pending.
Vec3 Vec3_rotateY(const Vec3& v, float angle);

// --- G17: the terrain ---------------------------------------------------------------------------
// MA 0x000de590 MATerrain::GetHeight(position): 0 while pending.
X87 MATerrain_getHeight(const Vec3& position);

// --- G25: MAModSubObjectState -----------------------------------------------------------------
// MAModSubObjectState +0xe0 (constructor MA 0x0015d530): its flags; bit 0
// marks a turret's (or tank turret's) yaw node, bit 1 its barrel's pitch
// node. 0 while pending.
std::uint32_t MAModSubObjectState_flags(const engine::MoeEntity* modifier);

// --- G43 ------------------------------------------------------------------------------------------
// MA 0x00114070 (unnamed): the signed difference between two headings in
// degrees (MAPerson's animation update compares the body's heading with its
// target heading). 0 while pending.
X87 headingDelta_114070(float heading, float targetHeading);

} // namespace ma::game::g10_pending
