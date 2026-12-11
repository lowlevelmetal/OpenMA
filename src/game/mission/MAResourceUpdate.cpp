#include "game/mission/MAResourceUpdate.h"

#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "game/entity/MACorporal.h"
#include "game/entity/MADummyObj.h"
#include "game/mech/MechArmor.h"
#include "game/mission/G27Pending.h"
#include "moe/PropertyBag.h"

#include <algorithm>

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using moe::Variant;

namespace pending = g27_pending;

namespace {

constexpr float kZero = 0.0f; // 0x002e83ac

bool isMech(const MoeEntity* e) {
    return e->isKindOf(classId("MAMech"));
}

// 32-bit wrapping addition, as the original's ADD.
std::int32_t wrapAdd(std::int32_t a, std::int32_t b) {
    return static_cast<std::int32_t>(static_cast<std::uint32_t>(a) + static_cast<std::uint32_t>(b));
}

} // namespace

// MA 0x00178460 MAResourceUpdate::MAResourceUpdate
MAResourceUpdate::MAResourceUpdate() {
    m_flags = (m_flags & ~ma_flag::Flag400) | 0x108u;
}

// MA 0x00178c90 MAResourceUpdate::Create
std::unique_ptr<MoeEntity> MAResourceUpdate::create() {
    return std::make_unique<MAResourceUpdate>();
}

// MA 0x00178500 MAResourceUpdate::ScalarDeletingDtor, MA 0x00178260
MAResourceUpdate::~MAResourceUpdate() = default;

std::vector<MAResourceUpdate*>& MAResourceUpdate::activeList() {
    static std::vector<MAResourceUpdate*> list; // 0x0038924c, StaticInit 0x002363d0
    return list;
}

// MA 0x00178290 MAResourceUpdate::IsValidParent
bool MAResourceUpdate::isValidParent(MoeEntity* parent) {
    if (parent == nullptr)
        return false;
    return parent->isKindOf(classId("MACorporal")) || parent->isKindOf(classId("MADummyObj"));
}

// MA 0x00178280
const char* MAResourceUpdate::typeName() const {
    return "Resource Update Modifier";
}

// Inlined in MA 0x00178980 and MA 0x001789d0 (signed comparison).
std::int32_t MAResourceUpdate::refillAmount() const {
    auto amount = static_cast<std::int32_t>(m_maxUsage);
    if (m_maxResources != 0 && !(amount < m_currentResources))
        amount = m_currentResources;
    return amount;
}

// MA 0x00178980 MAResourceUpdate::Update
void MAResourceUpdate::update(std::uint32_t dtMs) {
    if (m_occupants != 0) {
        const std::uint32_t now = engine::gameTimer().gameTimeMs(); // 0x00364608
        if (now - m_lastRefill >= m_usageWait) {
            m_lastRefill = now;
            m_available = refillAmount();
        }
    }
    MAEntity::update(dtMs); // MA 0x00103310
}

// MA 0x00178f30 (named maybe_MAResourceUpdate::Activate)
bool MAResourceUpdate::activate() {
    if (!MAEntity::activate()) // MA 0x00103500
        return false;
    activeList().push_back(this);
    const std::uint32_t now = engine::gameTimer().gameTimeMs();
    m_lastRefill = now;
    m_lastApply = now;
    return true;
}

// MA 0x00178d40 (named maybe_MAResourceUpdate::Deactivate)
void MAResourceUpdate::onRemove() {
    auto& list = activeList();
    const auto it = std::find(list.begin(), list.end(), this);
    if (it != list.end())
        list.erase(it);
    MAEntity::onRemove(); // MA 0x00070d20
}

// MA 0x001783b0 MAResourceUpdate::CopyFrom. The original asks
// IsKindOf(MAResourceUpdate) and ignores the answer. OpenMA: copied only from
// an MAResourceUpdate.
void MAResourceUpdate::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MAResourceUpdate"))) {
        const auto& r = static_cast<const MAResourceUpdate&>(src);
        m_resourceType = r.m_resourceType;
        m_movementStop = r.m_movementStop;
        m_weaponStop = r.m_weaponStop;
        m_rate = r.m_rate;
        m_maxResources = r.m_maxResources;
        m_maxUsage = r.m_maxUsage;
        m_usageWait = r.m_usageWait;
        m_radius = r.m_radius;
        m_currentResources = r.m_currentResources;
        m_supportsCollision = r.m_supportsCollision;
    }
    MAEntity::copyFrom(src, keepIdentity); // MA 0x00103380
}

// MA 0x00178250 MAResourceUpdate::GetClassInfo
const moe::ClassInfo* MAResourceUpdate::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAResourceUpdate");
    return info;
}

// MA 0x00178fb0 MAResourceUpdate::SaveProperties
bool MAResourceUpdate::saveProperties(moe::PropertyBag& bag) {
    bag.set("ResourceType", Variant::makeInt32(m_resourceType));
    bag.set("MovementStop", Variant::makeInt32(m_movementStop ? 1 : 0));
    bag.set("WeaponStop", Variant::makeInt32(m_weaponStop ? 1 : 0));
    bag.set("ResourceRate2", Variant::makeInt32(m_rate));
    bag.set("MaxResources", Variant::makeUInt32(m_maxResources));
    bag.set("MaxUsage", Variant::makeUInt32(m_maxUsage));
    bag.set("UsageWait", Variant::makeUInt32(m_usageWait));
    bag.set("ResourceRadius", Variant::makeFloat(m_radius));
    bag.set("CurrentResources", Variant::makeInt32(m_currentResources));
    bag.set("ResourcesSupportCollision", Variant::makeBool(m_supportsCollision));
    return MAEntity::saveProperties(bag); // MA 0x00103ae0
}

// MA 0x001795e0 MAResourceUpdate::LoadProperties
bool MAResourceUpdate::loadProperties(const moe::PropertyBag& bag) {
    m_resourceType = bag.get("ResourceType", Variant::makeInt32(m_resourceType)).asInt32();
    m_movementStop = bag.get("MovementStop", Variant::makeInt32(m_movementStop ? 1 : 0)).asInt32() != 0;
    m_weaponStop = bag.get("WeaponStop", Variant::makeInt32(m_weaponStop ? 1 : 0)).asInt32() != 0;
    m_rate = bag.get("ResourceRate2", Variant::makeInt32(m_rate)).asInt32();
    m_maxResources = bag.get("MaxResources", Variant::makeUInt32(m_maxResources)).asUInt32();
    m_maxUsage = bag.get("MaxUsage", Variant::makeUInt32(m_maxUsage)).asUInt32();
    m_usageWait = bag.get("UsageWait", Variant::makeUInt32(m_usageWait)).asUInt32();
    m_radius = bag.get("ResourceRadius", Variant::makeFloat(m_radius)).asFloat();
    m_currentResources = bag.get("CurrentResources", Variant::makeInt32(m_currentResources)).asInt32();
    m_supportsCollision =
        bag.get("ResourcesSupportCollision", Variant::makeBool(m_supportsCollision)).asBool();
    return MAEntity::loadProperties(bag); // MA 0x00103ff0
}

// MA 0x001789d0 (unnamed)
void MAResourceUpdate::enter(MoeEntity* entity) {
    if (entity != nullptr && isMech(entity))
        pending::MAMech_SetResourceZoneFlag(entity, m_resourceType, true); // MA 0x000ef030
    if (m_occupants == 0) {
        m_available = refillAmount();
        m_lastRefill = engine::gameTimer().gameTimeMs();
    }
    ++m_occupants;
}

// MA 0x00178a50 (unnamed; assembly checked)
bool MAResourceUpdate::inside(MoeEntity* entity) {
    if (entity == nullptr || m_available == 0)
        return false;
    const std::uint32_t now = engine::gameTimer().gameTimeMs();
    if (now - m_lastApply < kApplyIntervalMs)
        return false;
    const std::int32_t rate = m_rate;
    m_available = wrapAdd(m_available, rate);
    m_lastApply = now;
    m_currentResources = wrapAdd(m_currentResources, rate);
    if (m_currentResources < 0)
        m_currentResources = 0;
    switch (m_resourceType) {
    case Heat:
        if (isMech(entity)) {
            // The sum is stored to a float temporary (FST) but compared with 0
            // before rounding; the maximum is compared with the rounded value.
            const X87 sum = static_cast<X87>(pending::MAMech_Heat(entity)) + static_cast<X87>(rate);
            float heat = static_cast<float>(sum);
            if (sum < kZero)
                heat = 0.0f;
            const float max = pending::MAMech_MaxHeat(entity);
            if (heat > max)
                heat = max;
            pending::MAMech_SetHeat(entity, heat); // MA 0x000ef050
        }
        break;
    case Armor:
        if (isMech(entity)) {
            const auto r = static_cast<std::uint32_t>(rate);
            const std::uint32_t sign = rate < 0 ? 0xffffffffu : 0u;
            const auto amount = static_cast<std::int32_t>((r ^ sign) - sign); // CDQ/XOR/SUB
            // OpenMA: a mech without armour takes nothing (the original's
            // mechs always have it).
            if (MechArmor* armor = pending::MAMech_Armor(entity)) // +0x1e4
                armor->applyDamage(amount, -1, -1);               // MA 0x001052f0
        }
        break;
    case JumpJetCharge:
        if (isMech(entity)) {
            const X87 sum = static_cast<X87>(rate) + pending::MAMech_JumpJetCharge(entity);
            const X87 clamped = sum < kZero ? static_cast<X87>(kZero) : sum;
            const float max = pending::MAMech_JumpJetMax(entity);
            if (!(clamped < max))
                pending::MAMech_SetJumpJetCharge(entity, max);
            else if (sum < kZero)
                pending::MAMech_SetJumpJetCharge(entity, kZero);
            else
                pending::MAMech_SetJumpJetCharge(entity, static_cast<float>(sum));
        }
        break;
    default:
        break;
    }
    return true;
}

// MA 0x001782e0 (unnamed)
void MAResourceUpdate::leave(MoeEntity* entity) {
    if (entity != nullptr && isMech(entity))
        pending::MAMech_SetResourceZoneFlag(entity, m_resourceType, false);
    --m_occupants;
}

// MA 0x00178c00 (unnamed). OpenMA: no parent gives zero (the original asks
// the null parent its class).
Vec3 MAResourceUpdate::position() const {
    MoeEntity* p = parent();
    if (p == nullptr)
        return {};
    if (p->isKindOf(classId("MACorporal")))
        return static_cast<MACorporal*>(p)->position(); // MA 0x000e7700
    if (p->isKindOf(classId("MADummyObj")))
        return static_cast<MADummyObj*>(p)->position(); // slot 24
    return {};
}

} // namespace ma::game
