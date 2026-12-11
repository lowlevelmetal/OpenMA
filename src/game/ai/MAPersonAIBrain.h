#pragma once

// MAPersonAIBrain, an infantryman's brain (vtable 0x003117e0, 14 slots,
// 0x1b4 bytes; unit G11, local/re/maps/ai.md 2.1): every person walks and
// flees; a soldier ("Is Soldier", MAPerson +0x3f0) also patrols, defends,
// follows and attacks (people or buildings). A civilian joins the NPC nation
// (5) when its brain attaches.
//
// Slots it keeps: 0-4 the machine's, 6 MAAIBrain::Update, 8-12 MAAIBrain's.
// Parity record: docs/parity/G11-ai-brains.md.

#include "game/ai/MAAIBrain.h"

namespace ma::game {

class MAPersonAIBrain : public MAAIBrain {
public:
    // MA 0x0018c4e0 MAPersonAIBrain::MAPersonAIBrain: MAAIBrain's, the
    // members as declared, then the walking and flee states (key 0).
    MAPersonAIBrain();
    // slot 0: MA 0x0018c640 (scalar deleting), MA 0x0018c4d0 (the body).
    ~MAPersonAIBrain() override;

    // slot 5 (+0x14) MA 0x0018c9f0 MAPersonAIBrain::Attach: MAAIBrain's; a
    // soldier gets its soldier states; for a person the Engagement Radius
    // becomes the brain's radius and a civilian's nation becomes 5.
    bool attach(engine::MoeEntity* owner) override;
    // slot 7 (+0x1c) MA 0x0018c660 (unnamed): MAAIBrain's Refresh, then the
    // target and its body's position kept (+0x1a4, +0x198).
    void refresh() override;
    // slot 13 (+0x34) MA 0x0018c6a0 (unnamed; OpenMA: MoveTo): arrived
    // within 10 (then only the probe); otherwise the throttle (30, 100 to
    // run, or the speed's percent of the body's maximum) to the helper,
    // which steers without facing, and the probe. Answers arrival.
    bool moveTo(const Vec3& point, bool run, bool face, float speed, bool jump) override;

    // MA 0x0018c770 MAPersonAIBrain::AddSoldierStates(person): the states
    // replaced by patrol (key MAPatrol), defend (MADefend), follow
    // (MAFollow) and the attack (key 0): the building attack when the
    // person's corporal flag 0x20000 is set, the plain attack otherwise.
    void addSoldierStates(engine::MoeEntity* person);

    // --- fields (offsets of the original) -----------------------------------------------
    bool m_fired = false;  // +0x194 set by the attack states when they fire; MAPerson's animation update
                           // starts the firing animation and clears it
    Vec3 m_targetPosition; // +0x198 the target's body at the last refresh
    engine::MoeEntity* m_lastTarget = nullptr; // +0x1a4
    std::uint32_t m_fleeUntilMs = 0;           // +0x1a8 the flight's end, game ms (unit G12's states)
    float m_nextShotTime = 0.0f;               // +0x1ac
    std::int32_t m_spread = 0;                 // +0x1b0
    // +0x1b4: the building attack's starting heading (unit G12's
    // MAPersonBuildingAttackState writes and reads it). Inferred at the
    // wave-4 merge: the unit took the object as 0x1b4 bytes, so the field
    // lies at its end; not checked against the allocation size.
    float m_startHeading = 0.0f;
};

} // namespace ma::game
