#pragma once

// MATriggerRadius (MoeClassInfo 0x0034d764, 0xd0 bytes, vtables 0x0030eea0,
// 0x0030ee98 at +0x20, 0x0030ee90 at +0x24; local/re/maps/ai.md 3.2,
// numerics.md 3): fires when the corporals it watches are inside (or
// outside) a sphere around its point, which can follow an entity (Radius
// Entity). It watches the entities its MoeEntityReference children name and
// the members of a set, any of them (combine 1) or all (combine 2); or, with
// a nation to compare and "any inside", any corporal of that nation the
// scene's spatial database finds in the sphere. Distances are
// Math::FastLength3 approximations, never true lengths.
//
// It fires on a change of state only: RadiusState remembers the In/Out
// result it fired on and is cleared whenever a frame ends without a match;
// with a random reset, the state is also cleared a random time after
// firing. The fields StateChangeOnly and NationInverse are saved, loaded and
// copied but nothing reads them. The editor slots 16-18 (MA 0x001732d0,
// 0x001736d0, 0x001738a0) are not ported.

#include "core/Math.h"
#include "game/mission/triggers/MATriggerPoint.h"

#include <cstdint>
#include <memory>
#include <string>

namespace ma::game {

class MATriggerRadius : public MATriggerPoint {
public:
    static constexpr std::int32_t kCombineAny = 1;
    static constexpr std::int32_t kCombineAll = 2;
    // InRadiusCheck's values and a corporal's state against the sphere.
    static constexpr std::int32_t kInside = 1;
    static constexpr std::int32_t kOutside = 2;
    // The radius's default (0x42480000).
    static constexpr float kDefaultRadius = 50.0f;

    // MA 0x00173590 MATriggerRadius::MATriggerRadius: MATriggerPoint's;
    // radius 50, combine any, state 0, check inside, state change only, not
    // inverse, no set, no nation (-1), no random reset (0..0, at 0), no
    // radius entity; flags | 0x8.
    MATriggerRadius();
    // MA 0x00173a70 MATriggerRadius::Create (0xd0 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x00173620 (scalar deleting), MA 0x001731b0 (the destructor)
    ~MATriggerRadius() override;
    // slot 2 (+0x08) MA 0x00174780 (named maybe_MATriggerRadius::PostLoad):
    // MoeEntity's ResolveTemplate (through MA 0x0016dee0); then a set UID
    // that the library FINDS fails with "Radius set does not exist" (the
    // test is the other way round from MATriggerDestroyed's; kept).
    bool validate(void* context, std::string& error) override;
    // slot 3 (+0x0c): MA 0x001732c0, MATrigger's body. slots 10, 11: MA
    // 0x0017b690 (nothing), 0x001732b0 (true). As inherited.
    // slot 4 (+0x10) MA 0x001732a0 (unnamed): "Trigger Radius".
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x00173c80 MATriggerRadius::Update (see the .cpp).
    void update(std::uint32_t dtMs) override;
    // slot 9 (+0x24) MA 0x00173640 (named maybe_MATriggerRadius::Activate):
    // MoeEntity's Activate (false stops here); a radius entity that is no
    // corporal (or not found) is dropped; one with a physics body moves the
    // point to the body's position, else to its physics info's position
    // when it has one. True.
    bool activate() override;
    // slot 12 (+0x30) MA 0x00173560 MATriggerRadius::RemapEntityUID: the set
    // UID follows, then MATrigger's.
    void replaceSetMember(std::uint32_t oldUid, std::uint32_t newUid) override;
    // slot 14 (+0x38) MA 0x001731d0 MATriggerRadius::CopyFrom: unless
    // keepIdentity every field but the reset time; then MATriggerPoint's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 19 (+0x4c) MA 0x00170cd0 (unnamed, shared with
    // MATriggerNationRadius): the editor's helper, a 20-segment sphere of the
    // radius at the point.
    void drawHelper() override;
    // slot 20 (+0x50) MA 0x001731a0 MATriggerRadius::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // +0x20 slot 0: MA 0x00174000 MATriggerRadius::SaveProperties
    // (EncounterRadius float, CombineMethod int32, RadiusSet uint32,
    // StateChangeOnly, InRadiusCheck, RadiusState, UseRndReset,
    // NationInverse int32, RndResetTimeMin, RndResetTimeMax float,
    // NationCompare int32, RadiusEntity uint32), then MATriggerPoint's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x001747f0 MATriggerRadius::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;

    // MA 0x00173a10 (named maybe_MATriggerRadius::FireAndScheduleReset): when
    // the state is not the In/Out check yet, it becomes it and the trigger
    // fires; with a random reset, the reset time is then the game time plus
    // a draw of the game RNG in [min, max).
    void fireOnStateChange();

    // MA 0x00173b20 (named maybe_MATriggerPoint::AnyOfNationInRadius;
    // cdecl): whether the World's spatial database has, in the sphere, a
    // scene node owned by a corporal of the nation (inverse: of another
    // nation); the first one found is remembered (0x003891ec,
    // lastNationHit). No distance test beyond the database's.
    static bool anyOfNationInRadius(const Vec3& centre, float radius, std::int32_t nation, bool inverse);
    // 0x003891ec: the UID of the corporal AnyOfNationInRadius found last.
    static std::uint32_t lastNationHit();

    float radius() const { return m_radius; }
    void setRadius(float radius) { m_radius = radius; }
    std::int32_t combineMethod() const { return m_combine; }
    void setCombineMethod(std::int32_t combine) { m_combine = combine; }
    std::int32_t radiusState() const { return m_radiusState; }
    void setRadiusState(std::int32_t state) { m_radiusState = state; }
    std::int32_t inRadiusCheck() const { return m_inRadiusCheck; }
    void setInRadiusCheck(std::int32_t check) { m_inRadiusCheck = check; }
    bool stateChangeOnly() const { return m_stateChangeOnly; }
    bool nationInverse() const { return m_nationInverse; }
    std::uint32_t radiusSet() const { return m_radiusSet; }
    void setRadiusSet(std::uint32_t uid) { m_radiusSet = uid; }
    std::int32_t nationCompare() const { return m_nationCompare; }
    void setNationCompare(std::int32_t nation) { m_nationCompare = nation; }
    bool useRandomReset() const { return m_useRandomReset; }
    void setRandomReset(bool on, float minSeconds, float maxSeconds) {
        m_useRandomReset = on;
        m_resetTimeMin = minSeconds;
        m_resetTimeMax = maxSeconds;
    }
    float resetTimeMin() const { return m_resetTimeMin; }
    float resetTimeMax() const { return m_resetTimeMax; }
    float resetTime() const { return m_resetTime; }
    std::uint32_t radiusEntity() const { return m_radiusEntity; }
    void setRadiusEntity(std::uint32_t uid) { m_radiusEntity = uid; }

protected:
    // In/Out of a corporal at `position` against the sphere around `centre`
    // (the differences stored as floats, FastLength3 <= radius: inside).
    std::int32_t stateOf(const Vec3& position, const Vec3& centre) const;

    float m_radius = kDefaultRadius;        // +0xa0 EncounterRadius
    std::int32_t m_combine = kCombineAny;   // +0xa4 CombineMethod
    std::int32_t m_radiusState = 0;         // +0xa8 RadiusState (the state fired on; 0 none)
    std::int32_t m_inRadiusCheck = kInside; // +0xac InRadiusCheck
    bool m_stateChangeOnly = true;          // +0xb0 StateChangeOnly (not read)
    bool m_nationInverse = false;           // +0xb1 NationInverse (not read)
    std::uint32_t m_radiusSet = 0;          // +0xb4 RadiusSet
    std::int32_t m_nationCompare = -1;      // +0xb8 NationCompare
    bool m_useRandomReset = false;          // +0xbc UseRndReset
    float m_resetTimeMin = 0.0f;            // +0xc0 RndResetTimeMin (seconds)
    float m_resetTimeMax = 0.0f;            // +0xc4 RndResetTimeMax
    float m_resetTime = 0.0f;               // +0xc8 (game time; not saved or copied)
    std::uint32_t m_radiusEntity = 0;       // +0xcc RadiusEntity
};

} // namespace ma::game
