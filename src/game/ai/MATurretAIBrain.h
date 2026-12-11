#pragma once

// MATurretAIBrain, a turret's brain (vtable 0x003119b4, 14 slots, 0x1b4
// bytes; unit G11, local/re/maps/ai.md 2.1): patrol and attack, or with a
// spotlight (MATurret +0x888) the spotlight's patrol and sweep. A turret
// does not move: it keeps MAAIBrain's MoveTo. Its AI schedule mode is 1
// (it thinks whenever near a camera).
//
// Slots it keeps: 0-4 the machine's, 6 MAAIBrain::Update, 8, 9, 11-13
// MAAIBrain's. Parity record: docs/parity/G11-ai-brains.md.

#include "game/ai/MAAIBrain.h"

namespace ma::game {

class MATurretAIBrain : public MAAIBrain {
public:
    // MA 0x00190650 MATurretAIBrain::MATurretAIBrain: MAAIBrain's, the
    // members as declared, then patrol and attack (key 0).
    MATurretAIBrain();
    // slot 0: MA 0x001907c0 (scalar deleting), MA 0x00190610 (the body).
    ~MATurretAIBrain() override;

    // slot 5 (+0x14) MA 0x001907e0 (unnamed; OpenMA: Attach): MAAIBrain's,
    // the schedule mode 1, and for a turret with a spotlight the states
    // replaced by the spotlight's sweep and patrol (key 0).
    bool attach(engine::MoeEntity* owner) override;
    // slot 7 (+0x1c) MA 0x00190e80 (MAAIBrain's Refresh copy).
    void refresh() override;
    // slot 10 (+0x28) MA 0x00190620 (unnamed; OpenMA: AimState): 3 with
    // +0x195, 2 with +0x194, 1 with +0x196, 0 otherwise (the attack state
    // sets them).
    std::int32_t aimState() override;

    // --- fields (offsets of the original) -----------------------------------------------
    bool m_aim194 = false;              // +0x194
    bool m_aim195 = false;              // +0x195
    bool m_aim196 = false;              // +0x196
    bool m_byte197 = false;             // +0x197
    std::uint32_t m_unknown198[5] = {}; // +0x198..+0x1a8 (the turret states'; no reader in this unit)
    bool m_byte1ac = true;              // +0x1ac
    std::uint32_t m_unknown1b0 = 0;     // +0x1b0
};

} // namespace ma::game
