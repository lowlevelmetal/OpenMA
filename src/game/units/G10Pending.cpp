// Unit G10's pending stubs (see G10Pending.h).
#include "game/units/G10Pending.h"

#include "core/Pending.h"

namespace ma::game::g10_pending {

using engine::MoeEntity;

// --- G11 -----------------------------------------------------------------------------------------

MAAIBrain* MAPersonAIBrain_create(MAMover* /*owner*/) {
    MA_PENDING(0x0018c4e0, "MAPersonAIBrain::MAPersonAIBrain");
    return nullptr;
}

MAAIBrain* MAFlyerAIBrain_create(MAMover* /*owner*/) {
    MA_PENDING(0x0018ca70, "MAFlyerAIBrain::MAFlyerAIBrain");
    return nullptr;
}

MAAIBrain* MATurretAIBrain_create(MAMover* /*owner*/) {
    MA_PENDING(0x00190650, "MATurretAIBrain::MATurretAIBrain");
    return nullptr;
}

MAAIBrain* MATankAIBrain_create(MAMover* /*owner*/) {
    MA_PENDING(0x00190940, "MATankAIBrain::MATankAIBrain");
    return nullptr;
}

MAAIBrain* MAVehicleAIBrain_create(MAMover* /*owner*/) {
    MA_PENDING(0x00190e90, "MAVehicleAIBrain::MAVehicleAIBrain");
    return nullptr;
}

void MAPersonAIBrain_destroy(MAAIBrain* /*brain*/) {
    MA_PENDING(0x0018c4d0, "MAPersonAIBrain::~MAPersonAIBrain");
}

void MAFlyerAIBrain_destroy(MAAIBrain* /*brain*/) {
    MA_PENDING(0x0018ca60, "MAFlyerAIBrain::~MAFlyerAIBrain");
}

void MATurretAIBrain_destroy(MAAIBrain* /*brain*/) {
    MA_PENDING(0x00190610, "MATurretAIBrain::~MATurretAIBrain");
}

void MATankAIBrain_destroy(MAAIBrain* /*brain*/) {
    MA_PENDING(0x001908d0, "MATankAIBrain::~MATankAIBrain");
}

void MAVehicleAIBrain_destroy(MAAIBrain* /*brain*/) {
    MA_PENDING(0x00190e30, "MAVehicleAIBrain::~MAVehicleAIBrain");
}

bool MAPersonAIBrain_attach(MAAIBrain* /*brain*/, MAMover* /*owner*/) {
    MA_PENDING(0x0018c9f0, "MAPersonAIBrain::Attach (slot 5)");
    return true;
}

bool MAFlyerAIBrain_attach(MAAIBrain* /*brain*/, MAMover* /*owner*/) {
    MA_PENDING(0x0018cd00, "MAFlyerAIBrain::Attach (slot 5)");
    return true;
}

bool MATurretAIBrain_attach(MAAIBrain* /*brain*/, MAMover* /*owner*/) {
    MA_PENDING(0x001907e0, "MATurretAIBrain::Attach (slot 5)");
    return true;
}

bool MATankAIBrain_attach(MAAIBrain* /*brain*/, MAMover* /*owner*/) {
    MA_PENDING(0x001908e0, "MATankAIBrain::Attach (slot 5)");
    return true;
}

bool MAVehicleAIBrain_attach(MAAIBrain* /*brain*/, MAMover* /*owner*/) {
    MA_PENDING(0x00190e40, "MAVehicleAIBrain::Attach (slot 5)");
    return true;
}

void MAAIBrain_update(MAAIBrain* /*brain*/) {
    MA_PENDING(0x0018bc90, "MAAIBrain::Update (slot 6)");
}

std::int32_t MATurretAIBrain_slot10(MAAIBrain* /*brain*/) {
    MA_PENDING(0x00190620, "MATurretAIBrain slot 10");
    return 0;
}

void MAAIBrain_setEnabled(MAAIBrain* /*brain*/, bool /*enabled*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0x84 (enabled)");
}

MoeEntity* MAAIBrain_target(const MAAIBrain* /*brain*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0x88 (the target)");
    return nullptr;
}

bool MAPersonAIBrain_fired(const MAAIBrain* /*brain*/) {
    MA_PENDING(0x0018c4e0, "MAPersonAIBrain +0x194 (fired)");
    return false;
}

void MAPersonAIBrain_clearFired(MAAIBrain* /*brain*/) {
    MA_PENDING(0x0018c4e0, "MAPersonAIBrain +0x194 (fired, cleared)");
}

float MAFlyerAIBrain_holdHeight(const MAAIBrain* /*brain*/) {
    MA_PENDING(0x0018ca70, "MAFlyerAIBrain +0x1ac (the height held)");
    return 0.0f;
}

// --- core ----------------------------------------------------------------------------------------

Vec3 Vec3_rotateY(const Vec3& v, float /*angle*/) {
    MA_PENDING(0x00037d00, "Vec3::RotateY (core)");
    return v;
}

// --- G17 -----------------------------------------------------------------------------------------

X87 MATerrain_getHeight(const Vec3& /*position*/) {
    MA_PENDING(0x000de590, "MATerrain::GetHeight");
    return 0.0;
}

// --- G25 -----------------------------------------------------------------------------------------

std::uint32_t MAModSubObjectState_flags(const MoeEntity* /*modifier*/) {
    MA_PENDING(0x0015d530, "MAModSubObjectState +0xe0 (flags)");
    return 0;
}

// --- G43 -----------------------------------------------------------------------------------------

X87 headingDelta_114070(float /*heading*/, float /*targetHeading*/) {
    MA_PENDING(0x00114070, "the heading difference");
    return 0.0;
}

} // namespace ma::game::g10_pending
