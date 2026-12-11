#pragma once

// MAMechAIBrain, a mech's brain (vtable 0x0031175c, 14 slots, 0x1f0 bytes;
// unit G11, local/re/maps/ai.md 2.1, 2.5): MAMech embeds it at +0x5a0 (MA
// 0x000f3cd0). It adds the weapon choice by range (slot 8), the mech's
// walking MoveTo (slot 13) and the jump jets the attack state dodges and
// jumps obstacles with. Its states are the mech's patrol, defend, follow
// and attack states (unit G12), which also keep their tactics in the
// fields after +0x194.
//
// Slots it keeps: 0-4 the machine's, 6 MAAIBrain::Update, 9-12 MAAIBrain's.
// Parity record: docs/parity/G11-ai-brains.md.

#include "game/ai/MAAIBrain.h"

namespace ma::game {

class MAMechAIBrain : public MAAIBrain {
public:
    // MA 0x00189220 MAMechAIBrain::MAMechAIBrain: MAAIBrain's, the members
    // as declared, then the mech's states: patrol (key MAPatrol), defend
    // (MADefend), follow (MAFollow) and attack (key 0).
    MAMechAIBrain();
    // slot 0: MA 0x001894c0 (scalar deleting), MA 0x001891b0 (the body,
    // filed with unit G21 in the plan: only MAAIBrain's destructor).
    ~MAMechAIBrain() override;

    // slot 5 (+0x14) MA 0x001894e0 (named maybe_MAMechAIBrain::Attach):
    // MAAIBrain's; for a mech also its Engagement Radius as the brain's
    // radius, its position as the jump reference (+0x164), MA 0x000f1110's
    // jump reference (+0x1d4) and its jump climb (+0x1d8).
    bool attach(engine::MoeEntity* owner) override;
    // slot 7 (+0x1c) MA 0x00190e80 (a copy of MAAIBrain's Refresh, shared
    // with the flyer, turret and vehicle brains).
    void refresh() override;
    // slot 8 (+0x20) MA 0x00189560 (named maybe_MAMechAIBrain::VSlot8;
    // OpenMA: SelectWeaponGroup): see the definition.
    engine::MoeEntity* selectWeaponGroup() override;
    // slot 13 (+0x34) MA 0x00189cd0 (named maybe_MAMechAIBrain::VSlot13;
    // OpenMA: MoveTo): see the definition.
    bool moveTo(const Vec3& point, bool run, bool face, float speed, bool jump) override;

    // --- non-virtual -------------------------------------------------------------
    // MA 0x001898c0 MAMechAIBrain::StartJumpJet(direction, duration, unused,
    // side): with fuel above 1 and the mech in neither jump animation (0x16,
    // 0x17), the jet runs `duration` seconds (at most the fuel) along the
    // direction (normalized), sideways by `side` (0 means 1, clamped to
    // [-1, 1]). Answers whether it started.
    bool startJumpJet(const Vec3& direction, float duration, std::int32_t unused, float side);
    // MA 0x001899f0 (unnamed; OpenMA: StopJumpJet)(clearVelocity): the jet
    // off; with the argument the body's free velocity keeps only a
    // downward y.
    void stopJumpJet(bool clearVelocity);
    // MA 0x00189a60 MAMechAIBrain::UpdateJumpJet: see the definition.
    void updateJumpJet();
    // MA 0x00189b80 MAMechAIBrain::CanJumpOver(obstacle): see the definition.
    bool canJumpOver(engine::MoeEntity* obstacle);
    // MA 0x00189c70 (named maybe_MAMechAIBrain::SetTorsoTurnRate): the body's
    // turn limit becomes |its yaw rate| + the mech's torso turn rate, its
    // turn acceleration 5000.
    void setTorsoTurnRate();

    // --- fields (offsets of the original) -----------------------------------------------
    // +0x194..+0x1b4: the attack state's tactics (unit G12; ai.md 2.5).
    std::uint32_t m_unknown194[4] = {}; // +0x194..+0x1a0
    float m_lastWeaponChange = 0.0f;    // +0x1a4 game seconds
    bool m_byte1a8 = false;             // +0x1a8
    bool m_strafeSide = false;          // +0x1a9 the attack's strafe side (unit G12's states)
    std::uint32_t m_unknown1ac = 0;     // +0x1ac
    float m_pathEndTime = 0.0f;         // +0x1b0 the attack's path end, game seconds (G12)
    std::int32_t m_tactic = 6;          // +0x1b4 the attack state's mode (ai.md 2.5)
    bool m_jumping = false;             // +0x1b8
    Vec3 m_jumpDirection;               // +0x1bc
    float m_jumpEnd = 0.0f;             // +0x1c8 game seconds
    float m_jumpStart = 0.0f;           // +0x1cc
    float m_jumpSide = 0.0f;            // +0x1d0 (not set by the constructor)
    float m_jumpReference = 0.0f;       // +0x1d4 (MA 0x000f1110's answer at Attach)
    float m_jumpClimb = 0.0f;           // +0x1d8 the mech's +0x524 at Attach
    float m_lastDodgeTime = 0.0f;       // +0x1dc (unit G12's attack state)
    float m_dodgeRetryTime = 0.0f;      // +0x1e0
    float m_lastJumpOverTime = 0.0f;    // +0x1e4
    float m_jumpOverRetryTime = 0.0f;   // +0x1e8
    float m_jumpTime = 0.0f;            // +0x1ec CanJumpOver's flight time
};

} // namespace ma::game
