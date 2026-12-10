#pragma once

// MATriggerHeight (MoeClassInfo 0x0034d714, 0xa0 bytes, vtables 0x0030eb58,
// 0x0030eb50 at +0x20, 0x0030eb48 at +0x24; local/re/maps/ai.md 3.2): fires
// when the corporals it watches are below (or above) a height. It watches
// the entities its MoeEntityReference children name and the members of a
// set, any of them (combine 1) or all (combine 2). The editor slots 16-18
// (MA 0x00171c00, 0x00171dc0, 0x00171e60) are not ported.

#include "game/mission/triggers/MATrigger.h"

#include <cstdint>
#include <memory>
#include <string>

namespace ma::game {

class MATriggerHeight : public MATrigger {
public:
    // CombineMethod's values (shared with MATriggerDestroyed and
    // MATriggerRadius).
    static constexpr std::int32_t kCombineAny = 1;
    static constexpr std::int32_t kCombineAll = 2;

    // MA 0x00171d50 MATriggerHeight::MATriggerHeight: MATrigger's; combine
    // any, no set, height 0, below; flags | 0x8.
    MATriggerHeight();
    // MA 0x00172070 MATriggerHeight::Create (0xa0 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x00171da0 (scalar deleting), MA 0x00171b70 (the destructor)
    ~MATriggerHeight() override;
    // slot 2 (+0x08) MA 0x00172ee0 (named MAEntityShared_PostLoad, shared
    // with MATriggerDestroyed): MoeEntity's ResolveTemplate (through MA
    // 0x00070e90); then a set UID that the library does not find fails with
    // "Destroyed set does not exist".
    bool validate(void* context, std::string& error) override;
    // slots 3, 9, 10, 11: MA 0x001025d0, 0x001044c0, 0x00124670,
    // 0x001025c0, as inherited.
    // slot 4 (+0x10) MA 0x00171bf0 (unnamed): "Trigger Height".
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x00171f00 MATriggerHeight::Update: nothing while
    // idle. Each child that is exactly a MoeEntityReference names an entity:
    // one that passes counts and, combining any, becomes the triggering
    // entity and fires; one that fails ends the frame when combining all.
    // Then the set's members the same way, skipping a member whose parent is
    // an MASpawner (a set without members counts as passed). Combining all
    // with something passed, the set's UID is the triggering entity and the
    // trigger fires.
    void update(std::uint32_t dtMs) override;
    // slot 12 (+0x30) MA 0x00172800 (named MAEntityShared_RemapEntityUID,
    // shared with MATriggerDestroyed): the set UID follows, then MATrigger's.
    void replaceSetMember(std::uint32_t oldUid, std::uint32_t newUid) override;
    // slot 14 (+0x38) MA 0x00171b90 MATriggerHeight::CopyFrom: unless
    // keepIdentity combine, set, height and below; then MATrigger's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00171b60 MATriggerHeight::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // +0x20 slot 0: MA 0x00172120 MATriggerHeight::SaveProperties
    // (CombineMethod int32, HeightSet uint32, TriggerHeight float,
    // BelowHeight bool), then MATrigger's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x001723c0 MATriggerHeight::LoadProperties. It reads
    // the set from "DestroySet", not the "HeightSet" Save writes (as the
    // original).
    bool loadProperties(const moe::PropertyBag& bag) override;

    // MA 0x00171ce0 (unnamed; OpenMA: MATriggerHeight::Passes): an entity
    // that is kind of MACorporal and whose position's y is below the height
    // (or above it when not "below"); none fails.
    bool passes(engine::MoeEntity* entity) const;

    std::int32_t combineMethod() const { return m_combine; }
    void setCombineMethod(std::int32_t combine) { m_combine = combine; }
    std::uint32_t heightSet() const { return m_heightSet; }
    void setHeightSet(std::uint32_t uid) { m_heightSet = uid; }
    float height() const { return m_height; }
    void setHeight(float height) { m_height = height; }
    bool belowHeight() const { return m_below; }
    void setBelowHeight(bool below) { m_below = below; }

protected:
    std::int32_t m_combine = kCombineAny; // +0x90 CombineMethod
    std::uint32_t m_heightSet = 0;        // +0x94 HeightSet (loaded from DestroySet)
    float m_height = 0.0f;                // +0x98 TriggerHeight
    bool m_below = true;                  // +0x9c BelowHeight
};

} // namespace ma::game
