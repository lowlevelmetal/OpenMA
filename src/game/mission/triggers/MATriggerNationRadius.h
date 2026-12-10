#pragma once

// MATriggerNationRadius (MoeClassInfo 0x0034d6c4, 0xb4 bytes, vtables
// 0x0030e8a8, 0x0030e8a0 at +0x20, 0x0030e898 at +0x24; local/re/maps/ai.md
// 3.2): the multiplayer zone trigger (95 instances in the mp levels). It
// fires when 'Mechs are in the sphere around its point: of one nation (or
// any nation when none is set), or, exclusive, all of one nation. With Auto
// Reset it fires again at most every "constant fire time" seconds while the
// zone stays held. The editor slots 16-18 (MA 0x001709a0, 0x00170b70,
// 0x00170c30) are not ported.

#include "core/Math.h"
#include "game/mission/triggers/MATriggerPoint.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace ma::game {

class MATriggerNationRadius : public MATriggerPoint {
public:
    // The defaults (0x42480000, 0x40000000).
    static constexpr float kDefaultRadius = 50.0f;
    static constexpr float kDefaultConstantFireTime = 2.0f;

    // MA 0x00170af0 MATriggerNationRadius::MATriggerNationRadius:
    // MATriggerPoint's (MA 0x00175150); radius 50, any nation (-1),
    // exclusive, constant fire time 2 s, last fired at 0; flags | 0x8.
    MATriggerNationRadius();
    // MA 0x00170d10 MATriggerNationRadius::Create (0xb4 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x00170b50 (scalar deleting), MA 0x001708d0 (the destructor)
    ~MATriggerNationRadius() override;
    // slot 2 (+0x08) MA 0x00170970 (named MAEntityShared_PostLoad; also
    // MAModSubObject's): the answer of MA 0x0016dee0, MoeEntity's
    // ResolveTemplate. As inherited.
    // slot 3: MA 0x001732c0 (MATrigger's body). slots 10, 11: MA 0x0017b690
    // (nothing), 0x001732b0 (true). As inherited.
    // slot 4 (+0x10) MA 0x00170990 (unnamed): "Trigger Nation Radius".
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x001712c0 MATriggerNationRadius::Update: nothing
    // while idle; the 'Mechs CollectMechsInRadius finds: with any, unless
    // Auto Reset is on and no more than the constant fire time has passed
    // since it last fired, the last fire time becomes the game time, the
    // first 'Mech found the triggering entity and the trigger fires.
    void update(std::uint32_t dtMs) override;
    // slot 9 (+0x24) MA 0x001708f0 (named maybe_MATriggerNationRadius::
    // Activate): MoeEntity's Activate (false stops here); the last fire time
    // 0. True.
    bool activate() override;
    // slot 14 (+0x38) MA 0x00170910 MATriggerNationRadius::CopyFrom: unless
    // keepIdentity radius, nation, constant fire time and exclusive; then
    // MATriggerPoint's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 19 (+0x4c) MA 0x00170cd0 (shared with MATriggerRadius): the
    // editor's helper sphere.
    void drawHelper() override;
    // slot 20 (+0x50) MA 0x001708c0 MATriggerNationRadius::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // +0x20 slot 0: MA 0x00171010 MATriggerNationRadius::SaveProperties
    // (m_fRadius float, m_nNation int32, m_fConstantFireTime float,
    // m_bExclusive int32), then MATriggerPoint's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x001713b0 MATriggerNationRadius::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;

    // MA 0x00170dc0 (unnamed; OpenMA: CollectMechsInRadius; cdecl): `out`
    // cleared, then the UIDs of the 'Mechs the World's spatial database has
    // in the sphere whose FastLength3 distance (of the float differences) is
    // within the radius. Not exclusive: those of the nation (all when the
    // nation is negative). Exclusive: those of one nation, the first found
    // deciding it, and none at all as soon as a second nation is in; the
    // nation asked for only counts after a 'Mech whose nation is below -1
    // (as the original).
    static void collectMechsInRadius(const Vec3& centre, float radius, std::vector<std::uint32_t>& out,
                                     std::int32_t nation, bool exclusive);

    float radius() const { return m_radius; }
    void setRadius(float radius) { m_radius = radius; }
    std::int32_t nation() const { return m_nation; }
    void setNation(std::int32_t nation) { m_nation = nation; }
    bool exclusive() const { return m_exclusive; }
    void setExclusive(bool on) { m_exclusive = on; }
    float constantFireTime() const { return m_constantFireTime; }
    void setConstantFireTime(float seconds) { m_constantFireTime = seconds; }
    float lastFireTime() const { return m_lastFireTime; }

protected:
    float m_radius = kDefaultRadius;                     // +0xa0 m_fRadius
    std::int32_t m_nation = -1;                          // +0xa4 m_nNation
    bool m_exclusive = true;                             // +0xa8 m_bExclusive
    float m_constantFireTime = kDefaultConstantFireTime; // +0xac m_fConstantFireTime (seconds)
    float m_lastFireTime = 0.0f;                         // +0xb0 (game time; not saved or copied)
};

} // namespace ma::game
