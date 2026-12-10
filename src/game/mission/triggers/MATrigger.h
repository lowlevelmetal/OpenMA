#pragma once

// MATrigger (MoeClassInfo 0x0034d7b4, 0x90 bytes, vtables 0x0030f448 with 23
// slots, 0x0030f43c at +0x20, 0x0030f434 at +0x24; local/re/maps/ai.md 3.2,
// objects.md 7, vtables.md 5.2): the base of the mission triggers. There is
// no interpreter: a level wires triggers into its tree, each condition class
// tests its condition in Update (slot 7) and calls Fire, which runs the
// MAAction children (their slot 21) and messages the targets that registered
// with it (MASpawner, MAEvent: slot 22, MATriggerMsg).
//
// A trigger is idle once it fired (unless Auto Reset) or while disabled; a
// mission variable (1..29) gates it on that variable having the required
// state. The constructor clears +0x35, so the Update pass never walks a
// trigger's children (its actions and entity references).
//
// Virtual slots are declared where the class introduces or overrides them.
// The editor slots 16-18 (MA 0x001757b0 DeclareAttributes, 0x001759d0
// SetAttribute, 0x00175ab0 GetAttribute) are not ported.

#include "engine/moe/MoeEntity.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace ma::game {

class MATrigger : public engine::MoeEntity {
public:
    // The number of mission variables (0x388670 holds 30 bytes); a trigger's
    // variable takes part only when it is in 1..29.
    static constexpr std::int32_t kMissionVariableCount = 30;

    // MA 0x00175d20 MATrigger::MATrigger: MoeEntity's; no targets, not fired,
    // no auto reset, enabled, no triggering entity, mission variable -1 with
    // the required state 0; the children are not updated (+0x35 cleared);
    // flags & ~0x80.
    MATrigger();
    // MA 0x00175ec0 MATrigger::Create (0x90 bytes from the "Moe\MoeEntity"
    // heap; the port uses the C++ allocator).
    static std::unique_ptr<engine::MoeEntity> create();

    // --- primary vtable 0x0030f448 ---------------------------------------------------------
    // slot 1 (+0x04) MA 0x00175f70 MATrigger::ScalarDeletingDtor, MA
    // 0x00175d90 (the destructor: the target list freed, then MoeEntity's).
    ~MATrigger() override;
    // slot 2 (+0x08): MA 0x00070e90, MoeEntity's ResolveTemplate (inherited).
    // slot 3 (+0x0c) MA 0x00175df0 MATrigger::IsValidParent: a parent that
    // is an MAGroup or an MARoot (none: false). The subclasses' copies MA
    // 0x001025d0 and 0x001732c0 have the same body.
    bool isValidParent(engine::MoeEntity* parent) override;
    // slot 4 (+0x10) MA 0x001757a0 (unnamed): "Trigger (Generic)".
    const char* typeName() const override;
    // slots 7, 9, 10: MA 0x00127c00 (nothing), 0x00070d10 (MoeEntity's
    // Activate), 0x00070d20 (nothing); inherited.
    // slot 11 (+0x2c): MA 0x001433e0 (true, as MoeEntity's).
    // slot 12 (+0x30) MA 0x00175be0 (named MAEntityShared_RemapEntityUID): the
    // target list's first entry, when it is oldUid, becomes newUid; then
    // MoeEntity's ReplaceSetMember. The original's search never advances: a
    // list whose first entry is another UID spins forever. OpenMA leaves the
    // list alone then (a deviation; see the parity record).
    void replaceSetMember(std::uint32_t oldUid, std::uint32_t newUid) override;
    // slot 14 (+0x38) MA 0x001758e0 MATrigger::CopyFrom: unless keepIdentity
    // the auto reset, fired, enabled, mission variable and required state;
    // then MoeEntity's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00175790 MATrigger::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x00011b30 (nothing): told by SetEnabled that the
    // enabled state changed (MATriggerTimer restarts its clock).
    virtual void onEnabledChanged(bool enabled);
    // slot 22 (+0x58) MA 0x00175b50 (named MAEntityShared_FireOnTarget):
    // called by Fire once per live target with that target, which it
    // ignores: it posts an MATriggerMsg (receiver the target, sender this
    // trigger) to every target of the list that is found in the library. A
    // trigger with n live targets so sends each of them n messages.
    virtual void fireOnTarget(engine::MoeEntity* target);

    // --- property interface (+0x20, vtable 0x0030f43c) ----------------------------------------
    // slot 0 MA 0x00175ff0 MATrigger::SaveProperties: TriggerFired,
    // TriggerAutoReset, TriggerEnabled, MissionVariable, VariableState (all
    // int32), then MoeEntity's (true).
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x00176340 MATrigger::LoadProperties: the same keys, each
    // defaulting to the field's value; then MoeEntity's (true).
    bool loadProperties(const moe::PropertyBag& bag) override;

    // --- message receiver (+0x24, vtable 0x0030f434) ------------------------------------------
    // slot 0: MA 0x00127bf0, a thunk to MoeEntity's MA 0x0006d990; slot 1:
    // MA 0x0006dcc0 (inherited).

    // --- non-virtual ---------------------------------------------------------------------------
    // MA 0x00175950 MATrigger::IsIdle: disabled, or fired.
    bool isIdle() const;
    // MA 0x00175970 (unnamed; OpenMA: SetTriggeringEntity): the UID of the
    // entity that set the trigger off (CD1Net sets it for a relayed trigger).
    void setTriggeringEntityUid(std::uint32_t uid) { m_triggeringEntity = uid; }
    // MA 0x00175980 MATrigger::GetTriggeringEntity: that entity, looked up in
    // the library's UID map; none for UID 0.
    engine::MoeEntity* triggeringEntity() const;
    // MA 0x001759a0 MATrigger::SetEnabled: a change of state is told to slot
    // 21 first, then the state is stored.
    void setEnabled(bool enabled);
    // MA 0x00175c10 MATrigger::Fire(force). Unless forced: nothing once
    // fired; in a network game only the host fires, and it relays the
    // trigger (World's net hook) instead of running it, marking it fired
    // unless Auto Reset; a mission variable in 1..29 whose value is not the
    // required state holds it back. Then: fired unless Auto Reset; every
    // target UID the library no longer finds leaves the list and each one it
    // finds goes to slot 22, in list order; then every child that is kind of
    // MAAction performs (its slot 21, with this trigger), in child order.
    void fire(bool force);
    // MA 0x00175f90 (unnamed; OpenMA: AddTarget): the entity's UID joins the
    // target list unless it is there already (MASpawner and MAEvent register
    // when they activate).
    void addTarget(const engine::MoeEntity& entity);

    const std::vector<std::uint32_t>& targets() const { return m_targets; }
    bool fired() const { return m_fired; }
    void setFired(bool fired) { m_fired = fired; }
    bool autoReset() const { return m_autoReset; }
    void setAutoReset(bool on) { m_autoReset = on; }
    bool enabled() const { return m_enabled; }
    std::uint32_t triggeringEntityUid() const { return m_triggeringEntity; }
    std::int32_t missionVariable() const { return m_missionVariable; }
    void setMissionVariable(std::int32_t index) { m_missionVariable = index; }
    bool variableState() const { return m_variableState; }
    void setVariableState(bool state) { m_variableState = state; }

protected:
    // Whether the mission variable takes part (1..29), and whether its value
    // is the required state (the byte compare of Fire and the timer).
    bool hasMissionVariable() const;
    bool missionVariableMatches() const;
    // MoeEntityLibrary::FindByUID(uid, true) on the trigger's library (MA
    // 0x0006bf50). OpenMA: a trigger outside a library finds nothing (the
    // original calls through the null library).
    engine::MoeEntity* findEntity(std::uint32_t uid) const;
    // The test the set-watching triggers (Height, Destroyed, Radius) make on
    // each set member before looking at it: the member has a parent and the
    // parent is kind of MASpawner (an entity a spawner holds, not spawned).
    static bool heldBySpawner(const engine::MoeEntity* member);

    std::vector<std::uint32_t> m_targets; // +0x74 (begin, end, capacity end)
    bool m_fired = false;                 // +0x80 TriggerFired
    bool m_autoReset = false;             // +0x81 TriggerAutoReset
    bool m_enabled = true;                // +0x82 TriggerEnabled
    std::uint32_t m_triggeringEntity = 0; // +0x84
    std::int32_t m_missionVariable = -1;  // +0x88 MissionVariable
    bool m_variableState = false;         // +0x8c VariableState
};

// The entity as an MATrigger: null when it is none (a stand-in or another
// class).
MATrigger* asTrigger(engine::MoeEntity* entity);

} // namespace ma::game
