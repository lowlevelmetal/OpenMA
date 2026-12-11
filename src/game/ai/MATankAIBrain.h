#pragma once

// MATankAIBrain, the brain of a tank or boat (vtable 0x003119ec, 14 slots,
// 0x1b0 bytes; unit G11, local/re/maps/ai.md 2.1): patrol, defend, follow
// and attack, a weapon choice by the barrels' priority and range (slot 8)
// and the ground MoveTo.
//
// Slots it keeps: 0-4 the machine's, 6 MAAIBrain::Update, 9-12 MAAIBrain's.
// Parity record: docs/parity/G11-ai-brains.md.

#include "game/ai/MAAIBrain.h"

namespace ma::game {

class MATankAIBrain : public MAAIBrain {
public:
    // MA 0x00190940 MATankAIBrain::MATankAIBrain: MAAIBrain's, the members as
    // declared, then patrol (key MAPatrol), defend (MADefend), follow
    // (MAFollow) and attack (key 0).
    MATankAIBrain();
    // slot 0: MA 0x00190b80 (scalar deleting), MA 0x001908d0 (the body).
    ~MATankAIBrain() override;

    // slot 5 (+0x14) MA 0x001908e0 (unnamed; OpenMA: Attach): MAAIBrain's;
    // for a tank the Engagement Radius as the radius.
    bool attach(engine::MoeEntity* owner) override;
    // slot 7 (+0x1c) MA 0x00190920 (unnamed): MAAIBrain's Refresh, then the
    // path database cached again.
    void refresh() override;
    // slot 8 (+0x20) MA 0x00190c60 (unnamed; OpenMA: SelectWeaponGroup): see
    // the definition.
    engine::MoeEntity* selectWeaponGroup() override;
    // slot 13 (+0x34) MA 0x00190ba0 (unnamed; OpenMA: MoveTo): the throttle
    // (30, 100 to run, or the speed's percent of the maximum) and the face
    // flag to the helper, arrival within 10, the probe.
    bool moveTo(const Vec3& point, bool run, bool face, float speed, bool jump) override;

    // --- fields (offsets of the original) -----------------------------------------------
    std::int32_t m_attackMode = 2;      // +0x194 MATankAttackState's manoeuvre (0-4; unit G42's states)
    std::uint32_t m_unknown198[4] = {}; // +0x198..+0x1a4
    float m_evadeTime = 0.0f;           // +0x1a8 when the last evasion began (G42)
    bool m_byte1ac = false;             // +0x1ac
};

} // namespace ma::game
