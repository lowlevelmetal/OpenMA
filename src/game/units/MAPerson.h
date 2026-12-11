#pragma once

// MAPerson, the infantry and the civilians (MoeClassInfo 0x0034c5c0, 0x404
// bytes, primary vtable 0x00301df8 with 47 slots, scene node observer
// 0x00301de0 at +0x98, message receiver 0x00301de8 at +0x24, property
// interface 0x00301df0 at +0x20; unit G10, local/re/maps/mech.md 9, ai.md
// 2.1 and 2.4): an MAMover that walks, runs and fires on foot, steered by its
// embedded MAPersonAIBrain (+0x238, unit G11). A 'Mech moving faster than
// its damage threshold crushes it; its model plays a stand, walk, run, fire
// pose or firing animation chosen from its speed, its turn and its brain's
// shots.
//
// Slots it keeps from MAMover: 0, 5, 6, 8, 11-13, 15, 19, 21-24, 26-29,
// 31-37, 39, 40, 43-46. Slot 2 is MA 0x001378e0, a copy that forwards to MA
// 0x0017ad30 (MACorporal::Validate's copy): it inherits MACorporal's. Slot 10
// is MA 0x001286f0 (unit G09's address), a jump to MACorporal::OnRemove,
// which it inherits. The receiver's slot 0 is MA 0x00110440, MACorporal's
// OnMessage followed by a read of the message's type that is dropped: it
// inherits MACorporal's; slot 1 is MoeEntity's. Slots 16-18 (MA 0x001103a0
// DeclareAttributes, 0x001108c0 SetAttribute, 0x00110960 GetAttribute) are
// the editor's and not ported.

#include "game/mech/MAMover.h"

#include <array>
#include <cstdint>
#include <memory>

namespace ma::game {

// The animations a person plays (MAPerson +0x1e4).
namespace person_anim {
inline constexpr std::int32_t Stand = 0;
inline constexpr std::int32_t Walk = 1;
inline constexpr std::int32_t WalkFast = 2; // never chosen by the update
inline constexpr std::int32_t Run = 3;
inline constexpr std::int32_t FirePose = 4;
inline constexpr std::int32_t Firing = 5;
inline constexpr std::int32_t Count = 8; // the tables' size (6 and 7 unused)
} // namespace person_anim

class MAPerson : public MAMover {
public:
    // MA 0x00110640 MAPerson::MAPerson: see the members; the brain
    // constructed (MA 0x0018c4e0, unit G11); the corporal's flag 0x1000 and
    // MoeEntity's flag 0x8 set; collision type 2.
    MAPerson();
    // MA 0x00110d20 MAPerson::Create (0x404 bytes from the "Moe\MoeEntity"
    // heap in the original).
    static std::unique_ptr<engine::MoeEntity> create();

    // --- primary vtable 0x00301df8 ------------------------------------------------
    // slot 1 (+0x04) MA 0x00110730 MAPerson::ScalarDeletingDtor, MA 0x00110320
    // (the destructor: the brain's destructor MA 0x0018c4d0, then MAMover's).
    ~MAPerson() override;
    // slot 3 (+0x0c) MA 0x00137f50 (named MAEntityShared_IsValidParent_137f50;
    // MATurret's too): false without a parent, true under any MACorporal,
    // otherwise MAMover's.
    bool isValidParent(engine::MoeEntity* parent) override;
    // slot 4 (+0x10) MA 0x00110510: "Civilian".
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x001104d0 MAPerson::Update: the corporal's flag
    // 0x4000 follows IsSoldier, the brain's update (slot 6), then MAMover's.
    void update(std::uint32_t dtMs) override;
    // slot 9 (+0x24) MA 0x00110750 (named maybe_MAPerson::Activate) and its
    // tail MA 0x00110840: see the definition.
    bool activate() override;
    // slot 14 (+0x38) MA 0x001105d0 MAPerson::CopyFrom
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00110310 MAPerson::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 25 (+0x64) MA 0x000117e0 (the shared no-op): a person processes
    // no collisions of its own.
    void processCollisions() override {}
    // slot 30 (+0x78) MA 0x00110a80 (unnamed; OpenMA:
    // MAPerson::UpdateAnimation): see the definition.
    void updateAfterStep(std::uint32_t dtMs) override;
    // slot 38 (+0x98) MA 0x001109e0 (unnamed; OpenMA: MAPerson::PreDamage): a
    // 'Mech crushes the person; anything else goes to MAMover's.
    void preDamage(const engine::MoeMsg& msg) override;
    // slot 41 (+0xa4) MA 0x00110460 (unnamed; OpenMA: MAPerson::PostDamage):
    // the impact moves the body unless rubble or a power-up hit it, then
    // MAMover's.
    void postDamage(const engine::MoeMsg& msg) override;
    // slot 42 (+0xa8) MA 0x00110390: the brain (+0x238).
    MAAIBrain* brain() override { return m_brain.get(); }

    // --- property interface (+0x20, vtable 0x00301df0) ---------------------------
    // slot 0 MA 0x00110dd0 MAPerson::SaveProperties
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x00111080 MAPerson::LoadProperties
    bool loadProperties(const moe::PropertyBag& bag) override;

    // --- scene node observer (+0x98, vtable 0x00301de0) --------------------------
    // slot 0 MA 0x00110630 (the thunk to the deleting destructor); slot 1 is
    // MACorporal's Notify.

    // --- non-virtual -------------------------------------------------------------
    // MA 0x00110590 (unnamed; OpenMA: MAPerson::AnimationHandle): the handle
    // of the state's animation, looked up by name (the model's animation
    // interface, slot 1) on first use and kept.
    std::int32_t animationHandle(std::int32_t state);
    // MA 0x00110520 (unnamed; OpenMA: MAPerson::AnimationProgress): the
    // progress of the animation (slot 5) when it is the last primary one, 1
    // for a primary one at 0; 0 for any other.
    X87 animationProgress(std::int32_t handle);
    // MA 0x00110cd0 (unnamed; OpenMA: MAPerson::StateAnimationProgress): the
    // same for a state's animation (the person attack states, unit G12, ask
    // it for the firing animation).
    X87 stateAnimationProgress(std::int32_t state);

    // --- fields --------------------------------------------------------------------
    std::int32_t animState() const { return m_animState; }
    float walkThreshold() const { return m_walkThreshold; }
    float runThreshold() const { return m_runThreshold; }
    float animRate(std::int32_t state) const { return m_animRates[static_cast<std::size_t>(state)]; }
    bool isSoldier() const { return m_isSoldier; }
    float personEngageRadius() const { return m_personEngageRadius; }
    float engageArc() const { return m_engageArc; }
    float pitchLimit() const { return m_pitchLimit; }
    std::int32_t lastPrimaryAnimation() const { return m_lastPrimaryAnim; }

protected:
    std::int32_t m_animState = person_anim::Stand; // +0x1e4
    float m_walkThreshold = 0.05f;                 // +0x1e8 the speed fraction above which it walks
    float m_runThreshold = 0.3f;                   // +0x1ec ... above which it runs
    float m_unknown1f0 = 0.6f;                     // +0x1f0 (no reader found)
    std::uint32_t m_unknown1f4 = 0;                // +0x1f4 (not set by the constructor; no reader found)
    // +0x1f8: each animation's speed (the editor's AnimStand .. Firing).
    std::array<float, person_anim::Count> m_animRates{1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};
    // +0x218: each animation's handle, -1 until looked up.
    std::array<std::int32_t, person_anim::Count> m_animHandles{-1, -1, -1, -1, -1, -1, -1, -1};
    // +0x238: the MAPersonAIBrain (embedded in the original; unit G11 owns
    // the class, null while it is pending).
    std::unique_ptr<MAAIBrain> m_brain;
    bool m_isSoldier = false;            // +0x3f0 PersonIsSoldier
    float m_personEngageRadius = 100.0f; // +0x3f4 EngageRadius (MAMover's +0x1a0 takes it when 0)
    float m_engageArc = 45.0f;           // +0x3f8 EngageArc
    float m_pitchLimit = 45.0f;          // +0x3fc PitchLimit
    std::int32_t m_lastPrimaryAnim = 0;  // +0x400 (not set by the constructor)
};

// The entity as an MAPerson: null when it is none.
MAPerson* asPerson(engine::MoeEntity* entity);

} // namespace ma::game
