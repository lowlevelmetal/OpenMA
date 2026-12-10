#pragma once

// MATriggerPoint (MoeClassInfo 0x0034d78c, 0xa0 bytes, vtables 0x0030f2c8,
// 0x0030f2c0 at +0x20, 0x0030f2b8 at +0x24; local/re/maps/ai.md 3.2): a
// trigger with a position, the base of the radius triggers. It tests nothing
// itself (its Update is a no-op). The editor slots 16-18 (MA 0x00175050,
// 0x001751a0, 0x001752d0) are not ported.

#include "core/Math.h"
#include "game/mission/triggers/MATrigger.h"

#include <memory>

namespace ma::game {

class MATriggerPoint : public MATrigger {
public:
    // MA 0x00175150 (unnamed; the constructor, also inlined in MA 0x00175370
    // Create): MATrigger's; ForceUpToLandHeight on. The original does not
    // set the point (+0x90..+0x98 keep what the "Moe\MoeEntity" heap gave);
    // OpenMA starts it at the origin. LoadProperties reads TriggerPoint with
    // the field as the default, so only a record without the key sees it.
    MATriggerPoint();
    // MA 0x00175370 MATriggerPoint::Create (0xa0 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x00175180 (scalar deleting), MA 0x00175020 (the destructor)
    ~MATriggerPoint() override;
    // slot 2: MA 0x0016dee0 (G29's shared wrapper of MoeEntity's
    // ResolveTemplate), as inherited. slot 3: MA 0x001025d0, MATrigger's
    // body. slots 7, 9, 10, 11: MA 0x00104630 (nothing), 0x001044c0
    // (MoeEntity's Activate), 0x00124670 (nothing), 0x001025c0 (true): as
    // inherited.
    // slot 4 (+0x10) MA 0x00175040 (unnamed): "Trigger Point (Generic)".
    const char* typeName() const override;
    // slot 14 (+0x38) MA 0x001750f0 MATriggerPoint::CopyFrom: unless
    // keepIdentity the point and ForceUpToLandHeight; then MATrigger's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00175010 MATriggerPoint::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // +0x20 slot 0: MA 0x00175440 MATriggerPoint::SaveProperties
    // (TriggerPoint vec3, TriggerForceUpToLandHeight int32), then MATrigger's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x001755d0 MATriggerPoint::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;

    // MA 0x00173180 (unnamed; OpenMA: SetPoint): the point.
    void setPoint(const Vec3& point) { m_point = point; }
    const Vec3& point() const { return m_point; }
    bool forceUpToLandHeight() const { return m_forceUpToLandHeight; }

protected:
    Vec3 m_point{};                    // +0x90 TriggerPoint
    bool m_forceUpToLandHeight = true; // +0x9c TriggerForceUpToLandHeight (no reader in this unit)
};

} // namespace ma::game
