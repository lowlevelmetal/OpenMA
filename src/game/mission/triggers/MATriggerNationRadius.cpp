#include "game/mission/triggers/MATriggerNationRadius.h"

#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/scene/SceneNode.h"
#include "engine/spatial/SDS.h"
#include "game/entity/MACorporal.h"
#include "game/mission/triggers/TriggerHelpers.h"
#include "game/world/GameClassIds.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::MoeEntity;
using moe::Variant;

// MA 0x00170af0 MATriggerNationRadius::MATriggerNationRadius
MATriggerNationRadius::MATriggerNationRadius() {
    m_flags |= engine::moe_flag::Group;
}

// MA 0x00170d10 MATriggerNationRadius::Create
std::unique_ptr<MoeEntity> MATriggerNationRadius::create() {
    return std::make_unique<MATriggerNationRadius>();
}

// MA 0x00170b50 (scalar deleting), MA 0x001708d0 (the destructor)
MATriggerNationRadius::~MATriggerNationRadius() = default;

// MA 0x00170990 (unnamed)
const char* MATriggerNationRadius::typeName() const {
    return "Trigger Nation Radius";
}

// MA 0x001712c0 MATriggerNationRadius::Update (assembly checked: the time
// since the last fire is the unrounded clock minus the stored float; it must
// be greater than the constant fire time, false for NaN; the clock is
// rounded to a float when stored)
void MATriggerNationRadius::update(std::uint32_t dtMs) {
    MATriggerPoint::update(dtMs); // MA 0x00104630 (nothing)
    if (isIdle())                 // MA 0x00175950
        return;
    std::vector<std::uint32_t> found;
    collectMechsInRadius(m_point, m_radius, found, m_nation, m_exclusive);
    if (found.empty())
        return;
    const X87 now = engine::gameTimer().gameTime(); // 0x00364610
    if (m_autoReset && !(now - static_cast<X87>(m_lastFireTime) > static_cast<X87>(m_constantFireTime)))
        return;
    m_lastFireTime = static_cast<float>(now);
    m_triggeringEntity = found.front();
    fire(false); // MA 0x00175c10
}

// MA 0x001708f0 (named maybe_MATriggerNationRadius::Activate)
bool MATriggerNationRadius::activate() {
    if (!MATriggerPoint::activate()) // MA 0x001044c0, 0x00070d10
        return false;
    m_lastFireTime = 0.0f;
    return true;
}

// MA 0x00170910 MATriggerNationRadius::CopyFrom. OpenMA: from this class only
// (the original ignores the answer of its IsKindOf).
void MATriggerNationRadius::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(engine::classId("MATriggerNationRadius"))) {
        const auto& t = static_cast<const MATriggerNationRadius&>(src);
        m_radius = t.m_radius;
        m_nation = t.m_nation;
        m_constantFireTime = t.m_constantFireTime;
        m_exclusive = t.m_exclusive;
    }
    MATriggerPoint::copyFrom(src, keepIdentity); // MA 0x001750f0
}

// MA 0x00170cd0 (unnamed)
void MATriggerNationRadius::drawHelper() {
    drawTriggerSphere(m_point, m_radius);
}

// MA 0x001708c0 MATriggerNationRadius::GetClassInfo
const moe::ClassInfo* MATriggerNationRadius::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MATriggerNationRadius");
    return info;
}

// MA 0x00171010 MATriggerNationRadius::SaveProperties
bool MATriggerNationRadius::saveProperties(moe::PropertyBag& bag) {
    bag.set("m_fRadius", Variant::makeFloat(m_radius));
    bag.set("m_nNation", Variant::makeInt32(m_nation));
    bag.set("m_fConstantFireTime", Variant::makeFloat(m_constantFireTime));
    bag.set("m_bExclusive", Variant::makeInt32(m_exclusive ? 1 : 0));
    return MATriggerPoint::saveProperties(bag); // MA 0x00175440
}

// MA 0x001713b0 MATriggerNationRadius::LoadProperties: the floats stored from
// the x87 return.
bool MATriggerNationRadius::loadProperties(const moe::PropertyBag& bag) {
    m_radius = bag.get("m_fRadius", Variant::makeFloat(m_radius)).asFloat();
    m_nation = bag.get("m_nNation", Variant::makeInt32(m_nation)).asInt32();
    m_constantFireTime = bag.get("m_fConstantFireTime", Variant::makeFloat(m_constantFireTime)).asFloat();
    m_exclusive = bag.get("m_bExclusive", Variant::makeInt32(m_exclusive ? 1 : 0)).asInt32() != 0;
    return MATriggerPoint::loadProperties(bag); // MA 0x001755d0
}

// MA 0x00170dc0 (unnamed; assembly checked). The database holds scene nodes,
// whose owner (+0x150) is their entity.
void MATriggerNationRadius::collectMechsInRadius(const Vec3& centre, float radius,
                                                 std::vector<std::uint32_t>& out, std::int32_t nation,
                                                 bool exclusive) {
    out.clear();
    engine::SDS* sds = triggerSpatialDatabase(); // MA 0x000cb000, 0x00070b30
    if (sds == nullptr)
        return;
    std::vector<void*> hits;
    std::int32_t foundNation = -1;
    if (sds->querySphere(centre, radius, hits) == 0) // slot 5
        return;
    for (void* hit : hits) {
        auto* owner = static_cast<MoeEntity*>(static_cast<engine::SceneNode*>(hit)->owner());
        if (owner == nullptr || !owner->isKindOf(class_ids::MAMech())) // 0x387e8c
            continue;
        const auto* mech = static_cast<const MACorporal*>(owner);
        const Vec3 position = mech->position(); // MA 0x000e7700
        const auto dx = static_cast<float>(static_cast<X87>(position.x) - centre.x);
        const auto dy = static_cast<float>(static_cast<X87>(position.y) - centre.y);
        const auto dz = static_cast<float>(static_cast<X87>(position.z) - centre.z);
        if (!(math::fastLength3(dx, dy, dz) <= static_cast<X87>(radius))) // MA 0x001f5900
            continue;
        const std::int32_t mechNation = mech->nation(); // +0x90
        if (exclusive) {
            if (foundNation < -1) {
                if (nation >= 0 && mechNation != nation) {
                    out.clear(); // MA 0x0006bea0
                    return;
                }
            } else if (foundNation >= 0 && mechNation != foundNation) {
                out.clear();
                return;
            }
            foundNation = mechNation;
        } else if (nation >= 0 && nation != mechNation) {
            continue;
        }
        out.push_back(owner->uid()); // MA 0x0006c460
    }
}

} // namespace ma::game
