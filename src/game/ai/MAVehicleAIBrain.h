#pragma once

// MAVehicleAIBrain, a civilian vehicle's brain (vtable 0x00311a24, 14
// slots, 0x1a8 bytes; unit G11, local/re/maps/ai.md 2.1): driving (the
// roads) and following. Its MoveTo turns the body to the point and slows
// down in sharp turns.
//
// Slots it keeps: 0-4 the machine's, 6 MAAIBrain::Update, 8-12 MAAIBrain's.
// Parity record: docs/parity/G11-ai-brains.md.

#include "game/ai/MAAIBrain.h"

namespace ma::game {

class MAVehicleAIBrain : public MAAIBrain {
public:
    // MA 0x00190e90 MAVehicleAIBrain::MAVehicleAIBrain: MAAIBrain's, the
    // members as declared, then driving (key 0) and follow (MAFollow).
    MAVehicleAIBrain();
    // slot 0: MA 0x00190fe0 (scalar deleting), MA 0x00190e30 (the body).
    ~MAVehicleAIBrain() override;

    // slot 5 (+0x14) MA 0x00190e40 (unnamed; OpenMA: Attach): MAAIBrain's,
    // then the unit kept as the vehicle (+0x194).
    bool attach(engine::MoeEntity* owner) override;
    // slot 7 (+0x1c) MA 0x00190e80 (MAAIBrain's Refresh copy).
    void refresh() override;
    // slot 13 (+0x34) MA 0x00191000 (unnamed; OpenMA: MoveTo; ftol): see the
    // definition.
    bool moveTo(const Vec3& point, bool run, bool face, float speed, bool jump) override;

    // --- fields (offsets of the original) -----------------------------------------------
    engine::MoeEntity* m_vehicle = nullptr; // +0x194 (not set by the constructor)
    Vec3 m_fleeFrom;                        // +0x198 the point driven away from (unit G42's states)
    std::uint32_t m_fleeUntilMs = 0;        // +0x1a4 driving is suspended until then (game ms)
};

} // namespace ma::game
