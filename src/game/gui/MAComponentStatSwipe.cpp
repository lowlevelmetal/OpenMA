#include "game/gui/MAComponentStatSwipe.h"

#include "engine/bootstrap/Registry.h"
#include "engine/movie/Movie.h"
#include "game/entity/MAEntity.h"
#include "game/gui/StatMath.h"
#include "game/mech/MAMech.h"
#include "game/mech/MechArmor.h"
#include "game/player/GameOptions.h"
#include "game/player/MAPlayer.h"
#include "game/weapons/MABarrel.h"
#include "game/world/GameClassIds.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using stat_math::div32;
using stat_math::mul32;

// MA 0x000aebf0 MAComponentStatSwipe::ctor
MAComponentStatSwipe::MAComponentStatSwipe() {
    m_flags |= kNodeFlag1 | kNodeFlag10;
}

// MA 0x000aea60 MAComponentStatSwipe::dtor, MA 0x000aec30 MAComponentStatSwipe::ScalarDeletingDtor
MAComponentStatSwipe::~MAComponentStatSwipe() = default;

// MA 0x000aef00 MAComponentStatSwipe::Create
std::unique_ptr<engine::RuntimeObj> MAComponentStatSwipe::create() {
    return std::make_unique<MAComponentStatSwipe>();
}

std::uint32_t MAComponentStatSwipe::staticClassId() {
    static const std::uint32_t id = engine::classId("MAComponentStatSwipe");
    return id;
}

// MA 0x000aea50 MAComponentStatSwipe::GetRuntimeClass
const moe::ClassInfo& MAComponentStatSwipe::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAComponentStatSwipe");
    return info;
}

// MA 0x000af2b0 MAComponentStatSwipe::LoadProperties
bool MAComponentStatSwipe::loadProperties(const moe::DBPropertyBag& bag) {
    using moe::Variant;
    m_statType = bag.get("StatType", Variant::makeInt32(m_statType)).asInt32();
    m_swipeType = bag.get("SwipeType", Variant::makeInt32(m_swipeType)).asInt32();
    m_playerId = bag.get("PlayerID", Variant::makeUInt32(m_playerId)).asUInt32();
    return MAComponentSprite::loadProperties(bag);
}

// MA 0x000af040 MAComponentStatSwipe::WriteAttributes
bool MAComponentStatSwipe::saveProperties(moe::DBPropertyBag& bag) {
    using moe::Variant;
    bag.set("StatType", Variant::makeInt32(m_statType));
    bag.set("SwipeType", Variant::makeInt32(m_swipeType));
    bag.set("PlayerID", Variant::makeUInt32(m_playerId));
    return MAComponentSprite::saveProperties(bag);
}

// MA 0x000aea80 MAComponentStatSwipe::Initialize
bool MAComponentStatSwipe::initialize() {
    if (!MAComponentSprite::initialize())
        return false;
    if (m_sprite != nullptr)
        m_sprite->pause(); // slot 4
    return true;
}

// The statistic part of MA 0x000aec50 MAComponentStatSwipe::Update
std::int32_t MAComponentStatSwipe::statValue(engine::MoeEntity& vehicle, std::int32_t playerIndex,
                                             std::int32_t size) const {
    switch (m_statType) {
    case kArmor:
        if (vehicle.isKindOf(class_ids::MAMech())) {
            // OpenMA: a 'Mech without armour (MAMech's armour
            // is never null; the original reads it unchecked) reads a maximum of 0.
            const MechArmor* armor = static_cast<MAMech&>(vehicle).armor();
            const std::int32_t maximum = armor != nullptr ? armor->maxHitPoints(0) : 0; // MA 0x00104e70
            if (maximum != 0)
                return div32(mul32(armor->hitPoints(0), size), maximum); // MA 0x00104eb0
        } else {
            // +0x84 and +0x88 of the vehicle (MAEntity's hit points). OpenMA:
            // a vehicle that is not an MAEntity (none is) reads as 0.
            const auto* entity =
                vehicle.isKindOf(class_ids::MAEntity()) ? static_cast<const MAEntity*>(&vehicle) : nullptr;
            const std::int32_t maximum = entity != nullptr ? entity->maxHitPoints() : 0;
            if (maximum != 0)
                return div32(mul32(entity->hitPoints(), size), maximum);
        }
        return 0;
    case kJumpJetRecharge:
        if (vehicle.isKindOf(class_ids::MAMech())) {
            const float duration = static_cast<MAMech&>(vehicle).jumpDuration();
            // FCOM 0.0f, `test ah, 0x44 / jnp`: skipped when ordered equal.
            if (!(duration == 0.0f))
                return ftol32(static_cast<X87>(static_cast<MAMech&>(vehicle).fuel()) / duration *
                              static_cast<X87>(size));
        }
        return 0;
    case kHeat:
        if (vehicle.isKindOf(class_ids::MAMech())) {
            const X87 maximum = static_cast<MAMech&>(vehicle).heatMax();
            const X87 heat = static_cast<MAMech&>(vehicle).heat();
            const X87 shown = (maximum > heat) ? heat : maximum; // `test ah, 0x41`: max unless greater
            if (!(maximum == 0.0))
                return ftol32(static_cast<X87>(size) / maximum * shown);
        }
        return 0;
    case kChargedWeapon:
        // The magic-number division by 100 truncates toward zero.
        return mul32(static_cast<std::int32_t>(MABarrel::playerCharge(playerIndex)), size) /
               100; // MA 0x00109b00
    default:
        return 0;
    }
}

// MA 0x000aec50 MAComponentStatSwipe::Update
bool MAComponentStatSwipe::update() {
    if (!MAComponentSprite::update())
        return false;
    if (m_sprite == nullptr)
        return true;
    if (GameOptions::get().game() == nullptr) // MA 0x000e5620, +0x124
        return true;
    MAPlayer* player = PlayerList::local(static_cast<std::int32_t>(m_playerId)); // MA 0x000d2e70
    if (player == nullptr)
        return true;
    engine::MoeEntity* vehicle = player->vehicle(); // MA 0x000d2880
    if (vehicle == nullptr)
        return true;
    const std::int32_t size = (m_swipeType == kToTheLeft || m_swipeType == kToTheRight)
                                  ? m_sprite->width()                      // slot 15
                                  : m_sprite->height();                    // slot 16
    const std::int32_t value = statValue(*vehicle, player->index(), size); // +0xa8
    std::int32_t u = 0;
    std::int32_t v = 0;
    std::int32_t w = 0;
    std::int32_t h = 0;
    switch (m_swipeType) {
    case kToTheRight:
        w = value;
        h = m_sprite->height();
        break;
    case kToTheLeft:
        u = stat_math::sub32(stat_math::sub32(m_sprite->width(), value), 1);
        w = value;
        h = m_sprite->height();
        break;
    case kToTheBottom:
        w = m_sprite->width();
        h = value;
        break;
    case kToTheTop:
        v = stat_math::sub32(stat_math::sub32(m_sprite->height(), value), 1);
        w = m_sprite->width();
        h = value;
        break;
    default:
        w = m_sprite->width();
        h = m_sprite->height();
        break;
    }
    m_sprite->setSourceRect(u, v, w, h); // slot 13
    return true;
}

} // namespace ma::game
