#pragma once

// The modifier bases (local/re/maps/subobj.md 2.1, 2.2, vtables.md 5.2):
//
// MoeEntityModifier (MoeClassInfo 0x00350f84, 0x94 bytes, vtables 0x0031ffb8
// with 25 slots, 0x0031ffac at +0x20, 0x0031ffa4 at +0x24): something that
// acts on a target entity during a time window (StartTime, Duration,
// TimingFlags), scheduled lazily from the game time on the first query after
// a reset.
//
// MoeEntitySubModifier (MoeClassInfo 0x00350fac, 0xc4 bytes, vtables
// 0x003202d0 with 29 slots, 0x003202c8, 0x003202c0): a modifier bound to a
// named sub-object of a model (the .MTB modifier trees; MAModSubObject and its
// 34 subclasses derive from it), with a damage window and a "respond" state
// for scripted responses.

#include "engine/moe/MoeEntity.h"

#include <cstdint>
#include <memory>
#include <string>

namespace ma::engine {

class SceneNode;

class MoeEntityModifier : public MoeEntity {
public:
    // TimingFlags (+0x80).
    static constexpr std::uint32_t kUseStartTime = 0x1;
    static constexpr std::uint32_t kUseDuration = 0x2;

    // MA 0x00213880 MoeEntityModifier::MoeEntityModifier: MoeEntity's; the
    // times, flags and target 0, a reschedule pending; flags
    // (flags & ~0x80) | 0x100.
    MoeEntityModifier();
    // MA 0x00213a90 MoeEntityModifier::Create (0x94 bytes)
    static std::unique_ptr<MoeEntity> create();

    // slot 1 MA 0x00213b40 (scalar deleting), MA 0x002138e0 (the destructor)
    ~MoeEntityModifier() override;
    // slot 2: MA 0x00070e90 (MoeEntity's). slot 3: MA 0x00070d30 (true).
    // slot 4: MA 0x0006d690. slot 7: MA 0x00127c00 (no-op).
    // slot 9 (+0x24) MA 0x00213900 MoeEntityModifier::Reset: MoeEntity's
    // Activate (ResolveSetMembers), then a reschedule pending; answers what
    // ResolveSetMembers answered.
    bool activate() override;
    // slot 10: MA 0x00070d20 (no-op).
    // slot 12 (+0x30) MA 0x00213a60 MoeEntityModifier::ReplaceSetMember: the
    // target follows the replacement, then MoeEntity's.
    void replaceSetMember(std::uint32_t oldUid, std::uint32_t newUid) override;
    // slot 14 (+0x38) MA 0x00213a10 MoeEntityModifier::CopyFrom: StartTime,
    // Duration and TimingFlags (whatever keepIdentity says), then MoeEntity's.
    void copyFrom(const MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00213870 MoeEntityModifier::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // slot 21 (+0x54) MA 0x002139c0 (unnamed; OpenMA: TargetLabel): the empty
    // string (MAModSubObject: "null - Node").
    virtual const char* targetLabel() const;
    // slot 22 (+0x58) GetHelpText: MA 0x00069c50, the shared stub that
    // answers "No description is available".
    virtual const char* helpText() const;
    // slot 23 (+0x5c) MA 0x00213cb0 MoeEntityModifier::IsActiveNow: with a
    // reschedule pending, the window starts now (plus StartTime with flag
    // 0x1) and ends Duration later; then false before the start or (with
    // flag 0x2) after the end. Game time in ms, unsigned compares.
    virtual bool isActiveNow();
    // slot 24 (+0x60) ShouldRun: MA 0x00011690 (true).
    virtual bool shouldRun();

    // +0x20 slot 0: MA 0x00213d20 MoeEntityModifier::SaveProperties
    // (StartTime, Duration, TimingFlags; uint32).
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x00213f30 MoeEntityModifier::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;

    // MA 0x002139d0 MoeEntityModifier::GetTarget: the target UID through the
    // own library's UID map.
    MoeEntity* target() const;
    // MA 0x002139f0 MoeEntityModifier::SetTarget: its UID (0 for none).
    void setTarget(const MoeEntity* entity);
    std::uint32_t targetUid() const { return m_target; }

    std::uint32_t startTime() const { return m_startTime; }
    void setStartTime(std::uint32_t ms) { m_startTime = ms; }
    std::uint32_t duration() const { return m_duration; }
    void setDuration(std::uint32_t ms) { m_duration = ms; }
    std::uint32_t timingFlags() const { return m_timingFlags; }
    void setTimingFlags(std::uint32_t flags) { m_timingFlags = flags; }
    std::uint32_t windowStart() const { return m_windowStart; }
    std::uint32_t windowEnd() const { return m_windowEnd; }
    bool reschedulePending() const { return m_reschedule; }

protected:
    // The schedule as IsActiveNow computes it (MoeEntitySubModifier's slot 23,
    // MA 0x00214310, is the same body).
    bool computeActiveNow();

    std::uint32_t m_startTime = 0;   // +0x74
    std::uint32_t m_duration = 0;    // +0x78
    std::uint32_t m_windowEnd = 0;   // +0x7c
    std::uint32_t m_timingFlags = 0; // +0x80
    std::uint32_t m_windowStart = 0; // +0x84
    bool m_reschedule = true;        // +0x88
    std::uint32_t m_unknown8c = 0;   // +0x8c (0; no reader found)
    std::uint32_t m_target = 0;      // +0x90
};

class MoeEntitySubModifier : public MoeEntityModifier {
public:
    // RespondState (+0xb8).
    static constexpr std::int32_t kRespondNone = 0;
    static constexpr std::int32_t kRespondActivate = 1;
    static constexpr std::int32_t kRespondDeactivate = 2;

    // MA 0x00214590 MoeEntitySubModifier::MoeEntitySubModifier:
    // MoeEntityModifier's; enabled; no name; damage window 0..100; not
    // respond-capable, no node, respond state and warning level 0, not
    // activated; flags | 0x100. (The name hash +0xa4 is left as it is: 0.)
    MoeEntitySubModifier();
    // MA 0x002146a0 MoeEntitySubModifier::Create (0xc4 bytes)
    static std::unique_ptr<MoeEntity> create();

    // slot 1 MA 0x00214750 (scalar deleting), MA 0x00214630 (the destructor)
    ~MoeEntitySubModifier() override;
    // slot 2: MA 0x0016dee0 (MoeEntity's Validate). slot 3: MA 0x0012db10
    // (true). slot 9: MA 0x00214170 (MoeEntityModifier::Reset). slot 10: MA
    // 0x00124670 (no-op).
    // slot 4 (+0x10) MA 0x00214180 MoeEntitySubModifier::GetDisplayName:
    // "Sub-object Modifier".
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x002142e0 MoeEntitySubModifier::Tick (its copy MA
    // 0x00122570 is MAModSubObject's): when ShouldRun, IsActiveNow (slot 23,
    // which the subclasses make do their work); then MoeEntityModifier's
    // Update.
    void update(std::uint32_t dtMs) override;
    // slot 14 (+0x38) MA 0x002148a0 MoeEntitySubModifier::CopyFrom: the name,
    // damage window, respond state, warning level and name hash (whatever
    // keepIdentity says), then MoeEntityModifier's.
    void copyFrom(const MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00214160 MoeEntitySubModifier::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 23 (+0x5c) MA 0x00214310 MoeEntitySubModifier::Update: the same
    // body as MoeEntityModifier::IsActiveNow.
    bool isActiveNow() override;

    // slot 25 (+0x64) MA 0x00214430 MoeEntitySubModifier::Activate
    // (OpenMA: ActivateRespond): the activated byte set.
    virtual void activateRespond();
    // slot 26 (+0x68) MA 0x00214440 MoeEntitySubModifier::Deactivate
    virtual void deactivateRespond();
    // slot 27 (+0x6c) IsDone: MA 0x00011690 (true).
    virtual bool isDone();
    // slot 28 (+0x70) MA 0x00121020 MoeEntitySubModifier::GetNameHash: +0xa4.
    virtual std::uint32_t nameHash() const;

    // +0x20 slot 0: MA 0x00214930 MoeEntitySubModifier::SaveProperties
    // (SubObjectName string; MinDamagePercent, MaxDamagePercent, RespondState
    // int32), then MoeEntityModifier's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x00214bb0 MoeEntitySubModifier::LoadProperties: the
    // same keys, then the name hash = CRC-32 of the name without case (MA
    // 0x0001c280 Crc32::HashStrNoCase, seed 0xffffffff), then
    // MoeEntityModifier's.
    bool loadProperties(const moe::PropertyBag& bag) override;

    // MA 0x00214450 MoeEntitySubModifier::IsActivated
    bool isActivated() const { return m_activated; }

    bool enabled() const { return m_enabled; }
    void setEnabled(bool on) { m_enabled = on; }
    const std::string& subObjectName() const { return m_subObjectName; }
    void setSubObjectName(const std::string& name) { m_subObjectName = name; }
    std::int32_t minDamagePercent() const { return m_minDamagePercent; }
    std::int32_t maxDamagePercent() const { return m_maxDamagePercent; }
    bool respondCapable() const { return m_respondCapable; }
    void setRespondCapable(bool on) { m_respondCapable = on; }
    std::int32_t respondState() const { return m_respondState; }
    void setRespondState(std::int32_t state) { m_respondState = state; }
    std::int32_t warningLevel() const { return m_warningLevel; }

    // The respond helpers on a modifier tree's root (subobj.md 2.2): a
    // pre-order walk from the root that descends only into the root itself,
    // MoeSubObject and MoeEntityReference nodes (MA 0x002143f0, the filter),
    // over the respond-capable sub-modifiers with the given respond state.
    // MA 0x00214510 (named SubModifierTree::CountRespond): how many there are
    // (the callback MA 0x002143b0).
    static int countRespond(MoeEntity& root, std::int32_t state);
    // MA 0x00214540 (named SubModifierTree::ActivateRespond): slot 25 on each
    // (the callback MA 0x00214320).
    static void activateRespondTree(MoeEntity& root, std::int32_t state);
    // MA 0x00214560 (named SubModifierTree::CountRespondDone): how many answer
    // IsDone (the callback MA 0x00214360).
    static int countRespondDone(MoeEntity& root, std::int32_t state);

    // +0xb4: the scene node the sub-modifier is bound to (MAModSubObject's
    // GetNode sets it; World::RemoveModifiersUnderNode reads it).
    SceneNode* boundNode() const { return m_node; }

protected:
    bool m_enabled = true;                 // +0x94
    std::string m_subObjectName;           // +0x98
    std::uint32_t m_nameHash = 0;          // +0xa4
    std::int32_t m_minDamagePercent = 0;   // +0xa8
    std::int32_t m_maxDamagePercent = 100; // +0xac
    bool m_respondCapable = false;         // +0xb0 (set by the MASubObjRespond* constructors)
    SceneNode* m_node = nullptr;           // +0xb4 (MAModSubObject: the bound scene node)
    std::int32_t m_respondState = 0;       // +0xb8
    std::int32_t m_warningLevel = 0;       // +0xbc
    bool m_activated = false;              // +0xc0
};

} // namespace ma::engine
