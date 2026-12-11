#pragma once

// MAFlyerAIBrain, the brain of a plane, helicopter or dropship (vtable
// 0x00311818, 15 slots, 0x1c4 bytes; unit G11, local/re/maps/ai.md 2.1):
// MAAIBrain's ground steering plus a height it holds over the ground, the
// obstacles and its target (+0x1ac), which it climbs or sinks to by setting
// the body's free velocity. A dropship's brain only lands (the landing
// state replaces the others at Attach).
//
// Slots it keeps: 0-4 the machine's, 6 MAAIBrain::Update, 8-12 MAAIBrain's;
// it adds slot 14.
// Parity record: docs/parity/G11-ai-brains.md.

#include "game/ai/MAAIBrain.h"

namespace ma::game {

class MAFlyerAIBrain : public MAAIBrain {
public:
    // MA 0x0018ca70 MAFlyerAIBrain::MAFlyerAIBrain: MAAIBrain's, the members
    // as declared (a height of 15), then patrol (key MAPatrol), defend
    // (MADefend), follow (MAFollow) and attack (key 0).
    MAFlyerAIBrain();
    // slot 0: MA 0x0018cce0 (scalar deleting), MA 0x0018ca60 (the body).
    ~MAFlyerAIBrain() override;

    // slot 5 (+0x14) MA 0x0018cd00 (unnamed; OpenMA: Attach): MAAIBrain's;
    // for a flyer the Engagement Radius as the radius and its position as the
    // reference (+0x164); a dropship's states become the landing state and
    // it holds its current height without climbing.
    bool attach(engine::MoeEntity* owner) override;
    // slot 7 (+0x1c) MA 0x00190e80 (MAAIBrain's Refresh copy).
    void refresh() override;
    // slot 13 (+0x34) MA 0x0018d3c0 (unnamed; OpenMA: MoveTo): see the
    // definition.
    bool moveTo(const Vec3& point, bool run, bool face, float speed, bool jump) override;
    // slot 14 (+0x38) MA 0x0018cdf0 (unnamed; OpenMA: AfterMove): the probe
    // (slot 9) while moving.
    virtual void afterMove();

    // --- non-virtual -------------------------------------------------------------
    // MA 0x0018ce00 (unnamed; OpenMA: SetHeight)(offset, overGround,
    // overTarget): see the definition.
    void setHeight(float offset, bool overGround, bool overTarget);
    // MA 0x0018d010, 0x0018d130, 0x0018d270 (unnamed; OpenMA: ClimbHelicopter,
    // ClimbDropship, ClimbPlane; the brain picks them by MAFlyer's IsHelicopter
    // +0x3ac, IsDropShip +0x3cc and IsPlane +0x3cd, the keys unit G10 read from
    // the flyer's properties): the free velocity toward the height,
    // see the definitions.
    bool climbHelicopter();
    bool climbDropship();
    bool climbPlane();

    // --- fields (offsets of the original) -----------------------------------------------
    std::uint32_t m_unknown194[6] = {}; // +0x194..+0x1a8 (the flyer states'; no reader in this unit)
    float m_height = 15.0f;             // +0x1ac the height to hold
    std::uint32_t m_unknown1b0 = 0;     // +0x1b0 (not set by the constructor)
    std::int32_t m_throttleMode = 3;    // +0x1b4 3: the helper's first parameter takes the throttle
    bool m_lowObstacle = false;         // +0x1b8 the last forward probe met something within 50
    std::uint32_t m_unknown1bc = 0;     // +0x1bc
    bool m_byte1c0 = true;              // +0x1c0
    bool m_climbing = true;             // +0x1c1 climbing to the height first (at least 7 a second)
    bool m_byte1c2 = false;             // +0x1c2
    bool m_byte1c3 = false;             // +0x1c3
};

} // namespace ma::game
