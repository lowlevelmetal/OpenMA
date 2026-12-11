#include "game/entity/MAEntity.h"

#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "game/entity/G04Pending.h"
#include "game/player/GameOptions.h"
#include "game/world/World.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using moe::Variant;

std::int32_t hitPercentOf(std::int32_t value, std::int32_t maximum) {
    if (maximum == 0)
        return 0; // OpenMA: a division by zero in the original
    // The product wraps in 32 bits as the original's IMUL does.
    const auto product = static_cast<std::int32_t>(static_cast<std::uint32_t>(value) * 100u);
    if (maximum == -1)
        return static_cast<std::int32_t>(0u - static_cast<std::uint32_t>(product)); // OpenMA: no IDIV trap
    return product / maximum;
}

// MA 0x00103400 MAEntity::MAEntity: the members as declared, and flag 0x400
// cleared over MoeEntity's flags.
MAEntity::MAEntity() {
    m_flags &= ~ma_flag::Flag400;
}

// MA 0x00103280 MAEntity::~MAEntity (the vtables reset, then MoeEntity's).
MAEntity::~MAEntity() = default;

// MA 0x00103a30 MAEntity::Create
std::unique_ptr<MoeEntity> MAEntity::create() {
    return std::make_unique<MAEntity>();
}

// MA 0x00103270 MAEntity::GetClassInfo
const moe::ClassInfo* MAEntity::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAEntity");
    return info;
}

// MA 0x00103f50
bool MAEntity::validate(void* context, std::string& error) {
    const bool resolved = MoeEntity::validate(context, error);
    if (m_maxHitPoints >= 0)
        return resolved;
    if (!error.empty())
        error += "... ";
    error += "Max Hit points is zero or contains a negative value";
    return false;
}

// MA 0x00103310 MAEntity::Update
void MAEntity::update(std::uint32_t dtMs) {
    MoeEntity::update(dtMs);
    syncModelToBody(dtMs);
}

// MA 0x00103500 MAEntity::Activate
bool MAEntity::activate() {
    if (!MoeEntity::activate())
        return false;
    m_hitPercent = hitPercentOf(m_hitPoints, m_maxHitPoints);
    return true;
}

// MA 0x00103380
void MAEntity::copyFrom(const MoeEntity& src, bool keepIdentity) {
    // The original asks IsKindOf(MAEntity) of the source and ignores the
    // answer. OpenMA: the fields are copied only from an MAEntity (a stand-in
    // for a class not ported yet is not one).
    if (src.isKindOf(classId("MAEntity"))) {
        const auto& s = static_cast<const MAEntity&>(src);
        m_maxHitPoints = s.m_maxHitPoints;
        m_hitPoints = s.m_hitPoints;
        m_hitPercent = s.m_hitPercent;
        m_indestructible = s.m_indestructible;
        m_shadowCasterType = s.m_shadowCasterType;
        m_shadowReceiverType = s.m_shadowReceiverType;
        m_shadowDiffuseFactor = s.m_shadowDiffuseFactor;
        if (!keepIdentity)
            m_nation = s.m_nation;
    }
    MoeEntity::copyFrom(src, keepIdentity);
}

// MA 0x00071750: slot 21's default answers true.
bool MAEntity::syncModelToBody(std::uint32_t /*dtMs*/) {
    return true;
}

// MA 0x00103960 MAEntity::TakeDamage
bool MAEntity::takeDamage(std::int32_t amount, MoeEntity* source) {
    if (m_flags & ma_flag::NoDamage)
        return false;
    if (!m_indestructible) {
        // World::Get, then GameOptions::Get +0x84 (a network game).
        if (GameOptions::get().isMultiplayer() && !World::get().netIsHost())
            return false;
        const std::int32_t left = static_cast<std::int32_t>(static_cast<std::uint32_t>(m_hitPoints) -
                                                            static_cast<std::uint32_t>(amount));
        m_hitPoints = left;
        const std::int32_t floored = left < 1 ? 0 : left;
        m_hitPoints = floored < m_maxHitPoints ? floored : m_maxHitPoints;
        m_hitPercent = hitPercentOf(m_hitPoints, m_maxHitPoints);
        if (GameOptions::get().isMultiplayer())
            World::get().netSendDamage(source, this, m_hitPoints, 0, 0); // MA 0x000c7350
    }
    return m_hitPoints == 0;
}

// MA 0x00103ae0 MAEntity::SaveProperties
bool MAEntity::saveProperties(moe::PropertyBag& bag) {
    bag.set("MACurHitPoints", Variant::makeInt32(m_hitPoints));
    bag.set("MAMaxHitPoints", Variant::makeInt32(m_maxHitPoints));
    bag.set("Indestructible", Variant::makeInt32(m_indestructible ? 1 : 0));
    bag.set("Nation", Variant::makeInt32(m_nation));
    bag.set("ShadowCasterType", Variant::makeInt32(m_shadowCasterType));
    bag.set("ShadowReceiverType", Variant::makeInt32(m_shadowReceiverType));
    bag.set("ShadowDiffuseFactor", Variant::makeFloat(m_shadowDiffuseFactor));
    return MoePropertyInterface::saveProperties(bag);
}

// MA 0x00103ff0 (named MAWeaponLoadout::LoadProperties)
bool MAEntity::loadProperties(const moe::PropertyBag& bag) {
    m_hitPoints = bag.get("MACurHitPoints", Variant::makeInt32(m_hitPoints)).asInt32();
    m_maxHitPoints = bag.get("MAMaxHitPoints", Variant::makeInt32(m_maxHitPoints)).asInt32();
    m_nation = bag.get("Nation", Variant::makeInt32(m_nation)).asInt32();
    m_indestructible = bag.get("Indestructible", Variant::makeInt32(0)).asInt32() != 0;
    m_shadowCasterType = bag.get("ShadowCasterType", Variant::makeInt32(m_shadowCasterType)).asInt32();
    m_shadowReceiverType = bag.get("ShadowReceiverType", Variant::makeInt32(m_shadowReceiverType)).asInt32();
    m_shadowDiffuseFactor =
        bag.get("ShadowDiffuseFactor", Variant::makeFloat(m_shadowDiffuseFactor)).asFloat();
    return MoePropertyInterface::loadProperties(bag);
}

// MA 0x00103330
void MAEntity::updateHitPercent() {
    m_hitPercent = hitPercentOf(m_hitPoints, m_maxHitPoints);
}

// MA 0x00104cb0 MAEntity::ActivateCB
bool MAEntity::activateCB(MoeEntity& entity) {
    if (entity.activate())
        entity.setExecuteEnabled(true);
    return true;
}

// MA 0x00103350
std::int32_t shadowModeOf(std::int32_t type) {
    if (type == 0)
        return 1;
    if (type == 1)
        return 2;
    if (type == 2)
        return 3;
    return 0;
}

// MA 0x0011d320 MAEntity::FindEnvironmentUID
std::uint32_t MAEntity::findEnvironmentUid() const {
    if (!m_library)
        return 0;
    MoeEntity* root = m_library->root();
    if (!root)
        return 0;
    for (MoeEntity* c = root->child(); c; c = c->sibling()) {
        if (c->isKindOf(classId("MAEnvironment")))
            return c->uid();
    }
    return 0;
}

MAEntity* asMAEntity(engine::MoeEntity* entity) {
    return entity && entity->isKindOf(engine::classId("MAEntity")) ? static_cast<MAEntity*>(entity) : nullptr;
}

} // namespace ma::game
