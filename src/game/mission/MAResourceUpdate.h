#pragma once

// MAResourceUpdate (MoeClassInfo 0x0034d854, 0xc8 bytes, primary vtable
// 0x0030f958 with 24 slots, property interface 0x0030f950, message receiver
// 0x0030f948; unit G27, local/re/maps/ai.md 3.4): a resource pad, a zone
// around its parent (a corporal or a dummy object) that hands out heat,
// armour or jump-jet charge to the mechs standing in it. Each active zone is
// listed (0x0038924c, StaticInit 0x002363d0); every corporal looks for the
// first zone of its nation (or of none) in its update (MACorporal
// MA 0x000e7930) and calls Enter, Inside and Leave.
//
// The zone keeps a pool of resources (CurrentResources) when MaxResources is
// set; MaxUsage is what one visit may take. Every UsageWait ms while occupied
// the available amount is refilled (to MaxUsage, or what the pool holds);
// every 250 ms an occupant receives ResourceRate2 of it.
//
// Slots it keeps: 2 MA 0x00133f70 (G18, MAEntity's Validate), 11 MA
// 0x001433e0 ("true"); the receiver's slot 0 MA 0x00126890 is MoeEntity's
// HandleMessage. Slots 16-18 (MA 0x00178520, 0x00178670, 0x00178820) and the
// editor's choice list MA 0x00178320 ("<None>", "Heat", "Armor (Hit Points)",
// "Weapon (Primary)", "Weapon (Secondary)", "Weapon (Tactical)", "Weapon
// (Defensive)", "Jump Jet Charge") are the editor's.

#include "core/Math.h"
#include "game/entity/MAEntity.h"

#include <cstdint>
#include <memory>
#include <vector>

namespace ma::game {

class MAResourceUpdate : public MAEntity {
public:
    // ResourceType (the editor's choice list).
    enum Type : std::int32_t {
        None = 0,
        Heat = 1,
        Armor = 2,
        WeaponPrimary = 3,
        WeaponSecondary = 4,
        WeaponTactical = 5,
        WeaponDefensive = 6,
        JumpJetCharge = 7,
    };
    // The interval between two hand-outs to an occupant (ms, unsigned).
    static constexpr std::uint32_t kApplyIntervalMs = 250;

    // MA 0x00178460 MAResourceUpdate::MAResourceUpdate: type None, movement
    // stop on, rate 10, no pool, usage 1000, no wait, radius 3; flag 0x400
    // cleared, 0x108 set.
    MAResourceUpdate();
    // MA 0x00178c90 MAResourceUpdate::Create (0xc8 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 (+0x04) MA 0x00178500 MAResourceUpdate::ScalarDeletingDtor, MA
    // 0x00178260 (the destructor).
    ~MAResourceUpdate() override;
    // slot 3 (+0x0c) MA 0x00178290 MAResourceUpdate::IsValidParent: a parent
    // that is kind of MACorporal or MADummyObj.
    bool isValidParent(engine::MoeEntity* parent) override;
    // slot 4 (+0x10) MA 0x00178280: "Resource Update Modifier".
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x00178980 MAResourceUpdate::Update: while occupied,
    // once UsageWait ms (unsigned) have passed since the last refill, the
    // available amount is refilled; then MAEntity's.
    void update(std::uint32_t dtMs) override;
    // slot 9 (+0x24) MA 0x00178f30 (named maybe_MAResourceUpdate::Activate;
    // the plan's index files it under STL and in no unit, it is ported here
    // with its class): MAEntity's, then the zone is listed and both clocks
    // start at the game time.
    bool activate() override;
    // slot 10 (+0x28) MA 0x00178d40 (named maybe_MAResourceUpdate::Deactivate):
    // the zone leaves the list; then MoeEntity's (MA 0x00070d20, nothing).
    void onRemove() override;
    // slot 14 (+0x38) MA 0x001783b0 MAResourceUpdate::CopyFrom: every setting,
    // whatever keepIdentity says; then MAEntity's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00178250 MAResourceUpdate::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // +0x20 slot 0 MA 0x00178fb0 MAResourceUpdate::SaveProperties
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1 MA 0x001795e0 MAResourceUpdate::LoadProperties:
    // ResourceType, MovementStop, WeaponStop, ResourceRate2 (int32),
    // MaxResources, MaxUsage, UsageWait (uint32), ResourceRadius (float),
    // CurrentResources (int32), ResourcesSupportCollision (bool), then
    // MAEntity's.
    bool loadProperties(const moe::PropertyBag& bag) override;

    // MA 0x001789d0 (unnamed; OpenMA: MAResourceUpdate::Enter): a mech's zone
    // flag for the type is set (MA 0x000ef030); the first occupant refills
    // the available amount and starts the refill clock; one occupant more.
    void enter(engine::MoeEntity* entity);
    // MA 0x00178a50 (unnamed; OpenMA: MAResourceUpdate::Inside): with
    // something available and 250 ms (unsigned) since the last hand-out, the
    // rate is added to the available amount and to the pool (kept at 0 or
    // more), and a mech receives it: heat (kept within 0 and its maximum,
    // MAMech::SetHeat), armour (MechArmor::ApplyDamage of its absolute value)
    // or jump-jet charge (kept within 0 and its maximum). Answers whether the
    // hand-out happened.
    bool inside(engine::MoeEntity* entity);
    // MA 0x001782e0 (unnamed; OpenMA: MAResourceUpdate::Leave): a mech's zone
    // flag is cleared; one occupant fewer.
    void leave(engine::MoeEntity* entity);
    // MA 0x00178c00 (unnamed; OpenMA: MAResourceUpdate::GetPosition): the
    // parent's position (a corporal's, or a dummy object's slot 24), else
    // zero.
    Vec3 position() const;

    // The active zones (0x0038924c..0x00389254).
    static std::vector<MAResourceUpdate*>& activeList();

    std::int32_t resourceType() const { return m_resourceType; }
    float radius() const { return m_radius; }
    std::int32_t rate() const { return m_rate; }
    std::uint32_t maxResources() const { return m_maxResources; }
    std::uint32_t maxUsage() const { return m_maxUsage; }
    std::uint32_t usageWait() const { return m_usageWait; }
    std::int32_t currentResources() const { return m_currentResources; }
    std::int32_t occupants() const { return m_occupants; }
    std::int32_t available() const { return m_available; }
    bool movementStop() const { return m_movementStop; }
    bool weaponStop() const { return m_weaponStop; }
    bool supportsCollision() const { return m_supportsCollision; }

protected:
    // The amount a refill makes available: MaxUsage, or the pool when there
    // is one and it holds less (inlined in Update and Enter).
    std::int32_t refillAmount() const;

    std::int32_t m_resourceType = None;  // +0x98 ResourceType
    bool m_supportsCollision = false;    // +0x9c ResourcesSupportCollision
    bool m_movementStop = true;          // +0x9d MovementStop
    bool m_weaponStop = false;           // +0x9e WeaponStop
    std::int32_t m_rate = 10;            // +0xa0 ResourceRate2
    std::uint32_t m_maxResources = 0;    // +0xa4 MaxResources (0: no pool)
    std::uint32_t m_maxUsage = 1000;     // +0xa8 MaxUsage
    std::uint32_t m_usageWait = 0;       // +0xac UsageWait (ms)
    float m_radius = 3.0f;               // +0xb0 ResourceRadius
    std::int32_t m_currentResources = 0; // +0xb4 CurrentResources (the pool)
    std::int32_t m_occupants = 0;        // +0xb8
    std::uint32_t m_lastRefill = 0;      // +0xbc game ms
    std::uint32_t m_lastApply = 0;       // +0xc0 game ms
    std::int32_t m_available = 0;        // +0xc4
};

} // namespace ma::game
