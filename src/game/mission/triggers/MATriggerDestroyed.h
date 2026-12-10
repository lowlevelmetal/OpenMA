#pragma once

// MATriggerDestroyed (MoeClassInfo 0x0034d73c, 0x9c bytes, vtables
// 0x0030ed28, 0x0030ed20 at +0x20, 0x0030ed18 at +0x24; local/re/maps/ai.md
// 3.2): fires when the entities it watches are destroyed, down to a damage
// level in percent of their hit points. It watches the entities its
// MoeEntityReference children name and the members of a set, any of them
// (combine 1) or all (combine 2); an entity the library no longer finds
// counts as destroyed. The editor slots 16-18 (MA 0x00172730, 0x00172890,
// 0x00172920) are not ported.

#include "game/mission/triggers/MATrigger.h"

#include <cstdint>
#include <memory>
#include <string>

namespace ma::game {

class MATriggerDestroyed : public MATrigger {
public:
    static constexpr std::int32_t kCombineAny = 1;
    static constexpr std::int32_t kCombineAll = 2;
    // The percentage scale (the float 0x002e95d0) and 2^32 (0x002e98bc), which
    // the x87 adds to a damage level read as a negative int.
    static constexpr float kPercent = 100.0f;
    static constexpr float kTwoPow32 = 4294967296.0f;

    // MA 0x00172830 (unnamed; the constructor, also inlined in MA 0x00172a80
    // Create): MATrigger's; combine any, no set, damage level 0; flags | 0x8.
    MATriggerDestroyed();
    // MA 0x00172a80 MATriggerDestroyed::Create (0x9c bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x00172870 (scalar deleting), MA 0x001726a0 (the destructor)
    ~MATriggerDestroyed() override;
    // slot 2 (+0x08) MA 0x00172ee0 (shared with MATriggerHeight):
    // MoeEntity's ResolveTemplate; then a set UID that the library does not
    // find fails with "Destroyed set does not exist".
    bool validate(void* context, std::string& error) override;
    // slots 3, 9, 10, 11: MA 0x001025d0, 0x001044c0, 0x00124670,
    // 0x001025c0, as inherited.
    // slot 4 (+0x10) MA 0x00172720 (unnamed): "Trigger Destroyed".
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x00172b70 MATriggerDestroyed::Update: nothing
    // while idle. Each child that is exactly a MoeEntityReference names an
    // entity: a destroyed one counts and, combining any, fires; one that is
    // not ends the frame when combining all. Then the set: an entity that is
    // no MoeEntitySet ends the frame (its type name asked and dropped); a set
    // without members counts and, combining any, fires; its members as the
    // references, skipping a member whose parent is an MASpawner. Combining
    // all with something destroyed, the trigger fires. (It never sets the
    // triggering entity.)
    void update(std::uint32_t dtMs) override;
    // slot 12 (+0x30) MA 0x00172800 (shared with MATriggerHeight): the set
    // UID follows, then MATrigger's.
    void replaceSetMember(std::uint32_t oldUid, std::uint32_t newUid) override;
    // slot 14 (+0x38) MA 0x001726c0 MATriggerDestroyed::CopyFrom: unless
    // keepIdentity combine, set and damage level; then MATrigger's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00172690 MATriggerDestroyed::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // +0x20 slot 0: MA 0x00172cd0 MATriggerDestroyed::SaveProperties
    // (CombineMethod int32, DestroySet uint32, DamageLevel uint32), then
    // MATrigger's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x00172f50 MATriggerDestroyed::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;

    // MA 0x001729a0 (named maybe_MATriggerDestroyed::IsDestroyed): none is
    // destroyed; otherwise only an MAEntity without flag 0x100 can be. Its
    // health is hit points / maximum (a 'Mech: its armour's current / maximum
    // hit points of location 0, or 0 without armour); destroyed when
    // health * 100 <= the damage level (an unsigned int).
    bool isDestroyed(engine::MoeEntity* entity) const;

    std::int32_t combineMethod() const { return m_combine; }
    void setCombineMethod(std::int32_t combine) { m_combine = combine; }
    std::uint32_t destroySet() const { return m_destroySet; }
    void setDestroySet(std::uint32_t uid) { m_destroySet = uid; }
    std::uint32_t damageLevel() const { return m_damageLevel; }
    void setDamageLevel(std::uint32_t level) { m_damageLevel = level; }

protected:
    std::int32_t m_combine = kCombineAny; // +0x90 CombineMethod
    std::uint32_t m_destroySet = 0;       // +0x94 DestroySet
    std::uint32_t m_damageLevel = 0;      // +0x98 DamageLevel (percent)
};

} // namespace ma::game
