#include "game/mission/triggers/MATriggerRadius.h"

#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityReference.h"
#include "engine/moe/MoeEntitySet.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/scene/SceneNode.h"
#include "engine/spatial/SDS.h"
#include "game/entity/MACorporal.h"
#include "game/entity/MAEntity.h"
#include "game/mission/triggers/MATrigger.h"
#include "game/mission/triggers/TriggerHelpers.h"
#include "game/world/GameClassIds.h"
#include "game/world/GameRandom.h"
#include "moe/PropertyBag.h"

#include <vector>

namespace ma::game {

using engine::MoeEntity;
using moe::Variant;

namespace {

// 0x003891ec: the corporal AnyOfNationInRadius found last.
std::uint32_t g_lastNationHit = 0;

} // namespace

// MA 0x00173590 MATriggerRadius::MATriggerRadius
MATriggerRadius::MATriggerRadius() {
    m_flags |= engine::moe_flag::Group;
}

// MA 0x00173a70 MATriggerRadius::Create
std::unique_ptr<MoeEntity> MATriggerRadius::create() {
    return std::make_unique<MATriggerRadius>();
}

// MA 0x00173620 (scalar deleting), MA 0x001731b0 (the destructor)
MATriggerRadius::~MATriggerRadius() = default;

// MA 0x00174780 (named maybe_MATriggerRadius::PostLoad; assembly checked:
// the error is given when FindByUID answers an entity)
bool MATriggerRadius::validate(void* context, std::string& error) {
    if (!MATriggerPoint::validate(context, error)) // MA 0x0016dee0, 0x00070e90
        return false;
    if (m_radiusSet != 0 && findEntity(m_radiusSet) != nullptr) {
        error = "Radius set does not exist";
        return false;
    }
    return true;
}

// MA 0x001732a0 (unnamed)
const char* MATriggerRadius::typeName() const {
    return "Trigger Radius";
}

// MA 0x00173c80 MATriggerRadius::Update (assembly checked). Nothing while
// idle. A radius entity moves the point to its physics body's position (one
// the library no longer finds is dropped). With a random reset, a state
// older than the reset time is cleared. Then:
//  * combining any, checking inside, with a nation to compare: a corporal of
//    that nation in the sphere (AnyOfNationInRadius) becomes the triggering
//    entity and the trigger fires on the change of state; the frame ends
//    there either way;
//  * otherwise each child that is exactly a MoeEntityReference and names a
//    corporal, then each member of the set (a set that is no MoeEntitySet
//    ends the frame; a member that is gone, held by a spawner or no
//    corporal is passed over), is In or Out (FastLength3 of the float
//    differences against the radius, a tie counts as in). One that matches
//    the check counts and, combining any, becomes the triggering entity and
//    the trigger fires on the change of state (a set member only when the
//    state is not that already); one that does not clears the state and
//    ends the frame when combining all. Combining all with a match, the
//    set's UID is the triggering entity and the trigger fires on the change.
//    The state is then cleared.
void MATriggerRadius::update(std::uint32_t dtMs) {
    MATriggerPoint::update(dtMs); // MA 0x00104630 (nothing)
    if (isIdle())                 // MA 0x00175950
        return;
    if (m_radiusEntity != 0) {
        MoeEntity* e = findEntity(m_radiusEntity);
        if (e == nullptr) {
            m_radiusEntity = 0;
        } else {
            // OpenMA: the original takes the physics body of whatever it
            // found (MA 0x000e5e30) and reads its position without a test.
            const MACorporal* corporal = asCorporal(e);
            if (corporal != nullptr && corporal->physicsBody() != nullptr)
                m_point = corporal->physicsBody()->state().position; // body +0x48
        }
    }
    const Vec3 centre = m_point;
    if (m_useRandomReset && m_radiusState != 0 &&
        engine::gameTimer().gameTime() > static_cast<X87>(m_resetTime)) // 0x00364610
        m_radiusState = 0;

    if (m_combine == kCombineAny && m_inRadiusCheck == kInside && m_nationCompare != -1) {
        if (anyOfNationInRadius(centre, m_radius, m_nationCompare, false)) {
            m_triggeringEntity = g_lastNationHit;
            fireOnStateChange();
        }
        return;
    }

    bool matched = false;
    for (MoeEntity* c = child(); c != nullptr; c = c->sibling()) {
        if (!c->isExactly(class_ids::MoeEntityReference())) // 0x525480
            continue;
        MoeEntity* e = findEntity(static_cast<engine::MoeEntityReference*>(c)->referenceUid());
        if (e == nullptr || !e->isKindOf(class_ids::MACorporal())) // 0x387df4
            continue;
        const std::int32_t state = stateOf(static_cast<MACorporal*>(e)->position(), centre); // MA 0x000e7700
        if (m_inRadiusCheck == state) {
            matched = true;
            if (m_combine == kCombineAny) {
                m_triggeringEntity = e->uid();
                fireOnStateChange();
                return;
            }
        } else if (m_combine == kCombineAll) {
            m_radiusState = 0;
            return;
        }
    }
    if (m_radiusSet != 0) {
        MoeEntity* set = findEntity(m_radiusSet);
        if (set != nullptr) {
            if (!set->isKindOf(class_ids::MoeEntitySet())) // 0x368788
                return;
            const auto& members = static_cast<engine::MoeEntitySet*>(set)->members();
            for (std::size_t i = 0; i < members.size(); ++i) {
                MoeEntity* e = findEntity(members[i]);
                if (e == nullptr || heldBySpawner(e) || !e->isKindOf(class_ids::MACorporal()))
                    continue;
                const std::int32_t state = stateOf(static_cast<MACorporal*>(e)->position(), centre);
                if (m_inRadiusCheck == state) {
                    matched = true;
                    if (m_combine == kCombineAny) {
                        if (m_radiusState == m_inRadiusCheck)
                            return;
                        m_triggeringEntity = e->uid();
                        fireOnStateChange();
                        return;
                    }
                } else if (m_combine == kCombineAll) {
                    m_radiusState = 0;
                    return;
                }
            }
        }
    }
    if (m_combine == kCombineAll && matched) {
        m_triggeringEntity = m_radiusSet;
        fireOnStateChange();
    }
    m_radiusState = 0;
}

// MA 0x00173640 (named maybe_MATriggerRadius::Activate; assembly checked)
bool MATriggerRadius::activate() {
    if (!MATriggerPoint::activate()) // MA 0x001044c0, 0x00070d10
        return false;
    if (m_radiusEntity == 0)
        return true;
    MoeEntity* e = findEntity(m_radiusEntity);
    if (e == nullptr || !e->isKindOf(class_ids::MACorporal())) {
        m_radiusEntity = 0;
        return true;
    }
    const auto* corporal = static_cast<const MACorporal*>(e);
    if (const engine::MoePhysicsBody* body = corporal->physicsBody()) { // MA 0x000e5e30
        setPoint(body->state().position);                               // MA 0x00173180
        return true;
    }
    if (const CorporalPhysicsInfo* info = corporal->physicsInfo()) // +0xa4
        setPoint(info->position);
    return true;
}

// MA 0x00173560 MATriggerRadius::RemapEntityUID
void MATriggerRadius::replaceSetMember(std::uint32_t oldUid, std::uint32_t newUid) {
    if (m_radiusSet == oldUid)
        m_radiusSet = newUid;
    MATrigger::replaceSetMember(oldUid, newUid); // MA 0x00175be0
}

// MA 0x001731d0 MATriggerRadius::CopyFrom. OpenMA: from this class only (the
// original ignores the answer of its IsKindOf).
void MATriggerRadius::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(engine::classId("MATriggerRadius"))) {
        const auto& t = static_cast<const MATriggerRadius&>(src);
        m_nationInverse = t.m_nationInverse;
        m_radius = t.m_radius;
        m_combine = t.m_combine;
        m_radiusSet = t.m_radiusSet;
        m_stateChangeOnly = t.m_stateChangeOnly;
        m_inRadiusCheck = t.m_inRadiusCheck;
        m_radiusState = t.m_radiusState;
        m_useRandomReset = t.m_useRandomReset;
        m_resetTimeMin = t.m_resetTimeMin;
        m_resetTimeMax = t.m_resetTimeMax;
        m_nationCompare = t.m_nationCompare;
        m_radiusEntity = t.m_radiusEntity;
    }
    MATriggerPoint::copyFrom(src, keepIdentity); // MA 0x001750f0
}

// MA 0x00170cd0 (unnamed)
void MATriggerRadius::drawHelper() {
    drawTriggerSphere(m_point, m_radius);
}

// MA 0x001731a0 MATriggerRadius::GetClassInfo
const moe::ClassInfo* MATriggerRadius::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MATriggerRadius");
    return info;
}

// MA 0x00174000 MATriggerRadius::SaveProperties
bool MATriggerRadius::saveProperties(moe::PropertyBag& bag) {
    bag.set("EncounterRadius", Variant::makeFloat(m_radius));
    bag.set("CombineMethod", Variant::makeInt32(m_combine));
    bag.set("RadiusSet", Variant::makeUInt32(m_radiusSet));
    bag.set("StateChangeOnly", Variant::makeInt32(m_stateChangeOnly ? 1 : 0));
    bag.set("InRadiusCheck", Variant::makeInt32(m_inRadiusCheck));
    bag.set("RadiusState", Variant::makeInt32(m_radiusState));
    bag.set("UseRndReset", Variant::makeInt32(m_useRandomReset ? 1 : 0));
    bag.set("NationInverse", Variant::makeInt32(m_nationInverse ? 1 : 0));
    bag.set("RndResetTimeMin", Variant::makeFloat(m_resetTimeMin));
    bag.set("RndResetTimeMax", Variant::makeFloat(m_resetTimeMax));
    bag.set("NationCompare", Variant::makeInt32(m_nationCompare));
    bag.set("RadiusEntity", Variant::makeUInt32(m_radiusEntity));
    return MATriggerPoint::saveProperties(bag); // MA 0x00175440
}

// MA 0x001747f0 MATriggerRadius::LoadProperties: the floats stored from the
// x87 return.
bool MATriggerRadius::loadProperties(const moe::PropertyBag& bag) {
    m_radius = bag.get("EncounterRadius", Variant::makeFloat(m_radius)).asFloat();
    m_combine = bag.get("CombineMethod", Variant::makeInt32(m_combine)).asInt32();
    m_radiusSet = bag.get("RadiusSet", Variant::makeUInt32(m_radiusSet)).asUInt32();
    m_stateChangeOnly =
        bag.get("StateChangeOnly", Variant::makeInt32(m_stateChangeOnly ? 1 : 0)).asInt32() != 0;
    m_inRadiusCheck = bag.get("InRadiusCheck", Variant::makeInt32(m_inRadiusCheck)).asInt32();
    m_radiusState = bag.get("RadiusState", Variant::makeInt32(m_radiusState)).asInt32();
    m_useRandomReset = bag.get("UseRndReset", Variant::makeInt32(m_useRandomReset ? 1 : 0)).asInt32() != 0;
    m_nationInverse = bag.get("NationInverse", Variant::makeInt32(m_nationInverse ? 1 : 0)).asInt32() != 0;
    m_resetTimeMin = bag.get("RndResetTimeMin", Variant::makeFloat(m_resetTimeMin)).asFloat();
    m_resetTimeMax = bag.get("RndResetTimeMax", Variant::makeFloat(m_resetTimeMax)).asFloat();
    m_nationCompare = bag.get("NationCompare", Variant::makeInt32(m_nationCompare)).asInt32();
    m_radiusEntity = bag.get("RadiusEntity", Variant::makeUInt32(m_radiusEntity)).asUInt32();
    return MATriggerPoint::loadProperties(bag); // MA 0x001755d0
}

// MA 0x00173a10 (named maybe_MATriggerRadius::FireAndScheduleReset; assembly
// checked: the draw plus the unrounded game clock, rounded when stored)
void MATriggerRadius::fireOnStateChange() {
    if (m_radiusState == m_inRadiusCheck)
        return;
    m_radiusState = m_inRadiusCheck;
    fire(false); // MA 0x00175c10
    if (!m_useRandomReset)
        return;
    const X87 delay =
        GameRandom::get().randFloatRange(m_resetTimeMin, m_resetTimeMax); // MA 0x000c74a0, 0x001f7110
    m_resetTime = static_cast<float>(delay + engine::gameTimer().gameTime());
}

// MA 0x00173b20 (named maybe_MATriggerPoint::AnyOfNationInRadius; assembly
// checked). The database holds scene nodes, whose owner (+0x150) is their
// entity.
bool MATriggerRadius::anyOfNationInRadius(const Vec3& centre, float radius, std::int32_t nation,
                                          bool inverse) {
    engine::SDS* sds = triggerSpatialDatabase(); // MA 0x000cb000, 0x00070b30
    if (sds == nullptr)
        return false;
    std::vector<void*> hits;
    if (sds->querySphere(centre, radius, hits) == 0) // slot 5
        return false;
    for (void* hit : hits) {
        auto* owner = static_cast<MoeEntity*>(static_cast<engine::SceneNode*>(hit)->owner());
        if (owner == nullptr || !owner->isKindOf(class_ids::MACorporal())) // 0x387df4
            continue;
        const std::int32_t ownerNation = static_cast<MAEntity*>(owner)->nation(); // +0x90
        if (inverse ? nation != ownerNation : nation == ownerNation) {
            g_lastNationHit = owner->uid();
            return true;
        }
    }
    return false;
}

std::uint32_t MATriggerRadius::lastNationHit() {
    return g_lastNationHit;
}

std::int32_t MATriggerRadius::stateOf(const Vec3& position, const Vec3& centre) const {
    const auto dx = static_cast<float>(static_cast<X87>(position.x) - centre.x);
    const auto dy = static_cast<float>(static_cast<X87>(position.y) - centre.y);
    const auto dz = static_cast<float>(static_cast<X87>(position.z) - centre.z);
    const X87 length = math::fastLength3(dx, dy, dz); // MA 0x001f5900
    return length <= static_cast<X87>(m_radius) ? kInside : kOutside;
}

} // namespace ma::game
