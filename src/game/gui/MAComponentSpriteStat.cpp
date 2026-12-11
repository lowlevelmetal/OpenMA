#include "game/gui/MAComponentSpriteStat.h"

#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/movie/Movie.h"
#include "game/entity/MACorporal.h"
#include "game/entity/MAEntity.h"
#include "game/gui/StatMath.h"
#include "game/mech/MAMech.h"
#include "game/mech/MAMover.h"
#include "game/mech/MechArmor.h"
#include "game/player/GameOptions.h"
#include "game/player/MAPlayer.h"
#include "game/weapons/MABarrel.h"
#include "game/weapons/MAWeaponLoadout.h"
#include "game/weapons/MAWpnGrp.h"
#include "game/world/GameClassIds.h"
#include "moe/PropertyBag.h"

#include <cstdio>

namespace ma::game {

using stat_math::div32;
using stat_math::mul32;

namespace {

// The key of flash stage `i` ("TimeAtFlashStage%d").
std::string stageKey(int i) {
    char key[32];
    std::snprintf(key, sizeof key, "TimeAtFlashStage%d", i);
    return key;
}

// The vehicle's hit points (MAEntity +0x88), which the jump-jet, heat and
// charged-weapon statistics test for 0. OpenMA: a vehicle that is not an
// MAEntity (none is) reads as 0.
std::int32_t hitPoints(const engine::MoeEntity& vehicle) {
    return vehicle.isKindOf(class_ids::MAEntity()) ? static_cast<const MAEntity&>(vehicle).hitPoints() : 0;
}

// The vehicle as an MACorporal, whose loadout (+0xbc) and selected group
// (+0x104) the original reads from any vehicle. OpenMA: null for a vehicle
// that is not one (none is).
MACorporal* asCorporal(engine::MoeEntity& vehicle) {
    return vehicle.isKindOf(class_ids::MACorporal()) ? static_cast<MACorporal*>(&vehicle) : nullptr;
}

} // namespace

// MA 0x000af740 MAComponentSpriteStat::ctor
MAComponentSpriteStat::MAComponentSpriteStat() {
    m_flags |= kNodeFlag1 | kNodeFlag10;
}

// MA 0x000af480 MAComponentSpriteStat::dtor, MA 0x000af7f0 MAComponentSpriteStat::ScalarDeletingDtor
MAComponentSpriteStat::~MAComponentSpriteStat() = default;

// MA 0x000afa20 MAComponentSpriteStat::Create
std::unique_ptr<engine::RuntimeObj> MAComponentSpriteStat::create() {
    return std::make_unique<MAComponentSpriteStat>();
}

std::uint32_t MAComponentSpriteStat::staticClassId() {
    static const std::uint32_t id = engine::classId("MAComponentSpriteStat");
    return id;
}

// MA 0x000af470 MAComponentSpriteStat::GetRuntimeClass
const moe::ClassInfo& MAComponentSpriteStat::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAComponentSpriteStat");
    return info;
}

// MA 0x000b0820 MAComponentSpriteStat::LoadProperties
bool MAComponentSpriteStat::loadProperties(const moe::DBPropertyBag& bag) {
    using moe::Variant;
    m_statType = bag.get("StatType", Variant::makeInt32(m_statType)).asInt32();
    m_playerId = bag.get("PlayerID", Variant::makeUInt32(m_playerId)).asUInt32();
    m_flashComponent = bag.get("FlashComponent", Variant::makeInt32(m_flashComponent ? 1 : 0)).asInt32() != 0;
    m_useUpperLimit = bag.get("UseUpperLimit", Variant::makeInt32(m_useUpperLimit ? 1 : 0)).asInt32() != 0;
    m_flashUpperLimit = bag.get("FlashRangeUpperLimit", Variant::makeFloat(m_flashUpperLimit)).asFloat();
    m_useLowerLimit = bag.get("UseLowerLimit", Variant::makeInt32(m_useLowerLimit ? 1 : 0)).asInt32() != 0;
    m_flashLowerLimit = bag.get("FlashRangeLowerLimit", Variant::makeFloat(m_flashLowerLimit)).asFloat();
    m_maxAlpha = bag.get("MaxOpaqueAlpha", Variant::makeFloat(m_maxAlpha)).asFloat();
    m_minAlpha = bag.get("MinOpaqueAlpha", Variant::makeFloat(m_minAlpha)).asFloat();
    for (int i = 0; i < kFlashStages; ++i) {
        float& time = m_stageTimes[static_cast<std::size_t>(i)];
        time = bag.get(stageKey(i), Variant::makeFloat(time)).asFloat();
    }
    return MAComponentSprite::loadProperties(bag);
}

// MA 0x000b00c0 MAComponentSpriteStat::WriteAttributes
bool MAComponentSpriteStat::saveProperties(moe::DBPropertyBag& bag) {
    using moe::Variant;
    bag.set("StatType", Variant::makeInt32(m_statType));
    bag.set("PlayerID", Variant::makeUInt32(m_playerId));
    bag.set("FlashComponent", Variant::makeInt32(m_flashComponent ? 1 : 0));
    bag.set("UseUpperLimit", Variant::makeInt32(m_useUpperLimit ? 1 : 0));
    bag.set("FlashRangeUpperLimit", Variant::makeFloat(m_flashUpperLimit));
    bag.set("UseLowerLimit", Variant::makeInt32(m_useLowerLimit ? 1 : 0));
    bag.set("FlashRangeLowerLimit", Variant::makeFloat(m_flashLowerLimit));
    bag.set("MaxOpaqueAlpha", Variant::makeFloat(m_maxAlpha));
    bag.set("MinOpaqueAlpha", Variant::makeFloat(m_minAlpha));
    for (int i = 0; i < kFlashStages; ++i)
        bag.set(stageKey(i), Variant::makeFloat(m_stageTimes[static_cast<std::size_t>(i)]));
    return MAComponentSprite::saveProperties(bag);
}

// MA 0x000aea80 MAComponentStatSwipe::Initialize (the slot both classes share)
bool MAComponentSpriteStat::initialize() {
    if (!MAComponentSprite::initialize())
        return false;
    if (m_sprite != nullptr)
        m_sprite->pause(); // slot 4
    return true;
}

// MA 0x000af4a0 MAComponentSpriteStat::Render
bool MAComponentSpriteStat::render() {
    if (m_shown && !MAComponentSprite::render())
        return false;
    return true;
}

// MA 0x000afa80 MAComponentSpriteStat::Update
bool MAComponentSpriteStat::update() {
    m_shown = true;
    if (!MAComponentSprite::update()) {
        m_shown = false;
        return false;
    }
    if (m_sprite == nullptr) {
        m_shown = false;
        return true;
    }
    float value = kNoValue;
    const std::int32_t frames = m_sprite->frameCount(); // slot 17
    std::int32_t frame = 0;
    if (formFlag3c()) {
        // The editor: the test value is the fraction.
        value = m_testValue;
        frame = ftol32(static_cast<X87>(frames) * static_cast<X87>(value));
    } else {
        if (GameOptions::get().game() == nullptr) { // MA 0x000e5620, +0x124
            m_shown = false;
            return true;
        }
        MAPlayer* player = PlayerList::local(static_cast<std::int32_t>(m_playerId)); // MA 0x000d2e70
        if (player == nullptr) {
            m_shown = false;
            return true;
        }
        engine::MoeEntity* vehicle = player->vehicle(); // MA 0x000d2880
        if (vehicle == nullptr) {
            m_shown = false;
            return true;
        }
        switch (m_statType) {
        case kArmor:
            if (vehicle->isKindOf(class_ids::MAMech())) {
                // OpenMA: a 'Mech without armour (MAMech's armour
                // is never null; the original reads it unchecked) reads a maximum of 0.
                const MechArmor* armor = static_cast<MAMech&>(*vehicle).armor();
                const std::int32_t maximum = armor != nullptr ? armor->maxHitPoints(0) : 0; // MA 0x00104e70
                if (maximum != 0) {
                    frame = div32(mul32(armor->hitPoints(0), frames), maximum); // MA 0x00104eb0
                    // FILD / FIDIV, FSTP float (the hit points read again).
                    value =
                        static_cast<float>(static_cast<X87>(armor->hitPoints(0)) / static_cast<X87>(maximum));
                }
            } else {
                // +0x84 and +0x88 (MAEntity's hit points). OpenMA: a vehicle
                // that is not an MAEntity (none is) reads as 0.
                const auto* entity = vehicle->isKindOf(class_ids::MAEntity())
                                         ? static_cast<const MAEntity*>(vehicle)
                                         : nullptr;
                const std::int32_t maximum = entity != nullptr ? entity->maxHitPoints() : 0;
                if (maximum != 0) {
                    value =
                        static_cast<float>(static_cast<X87>(entity->hitPoints()) / static_cast<X87>(maximum));
                    frame = ftol32(static_cast<X87>(frames) * static_cast<X87>(value));
                }
            }
            break;
        case kJumpJetRecharge:
            if (vehicle->isKindOf(class_ids::MAMech()) && hitPoints(*vehicle) != 0) {
                const float duration = static_cast<MAMech&>(*vehicle).jumpDuration();
                // The fraction is stored before the duration is tested.
                value =
                    static_cast<float>(static_cast<X87>(static_cast<MAMech&>(*vehicle).fuel()) / duration);
                // FCOMP 0.0f, `test ah, 0x44 / jnp`: skipped when ordered equal.
                if (!(duration == 0.0f))
                    frame = ftol32(static_cast<X87>(frames) * static_cast<X87>(value));
            }
            break;
        case kHeat:
            if (vehicle->isKindOf(class_ids::MAMech()) && hitPoints(*vehicle) != 0) {
                const float maximumHeat = static_cast<MAMech&>(*vehicle).heatMax();
                const X87 scaled = static_cast<X87>(maximumHeat) * static_cast<X87>(kHeatScale); // unrounded
                const X87 heat = static_cast<MAMech&>(*vehicle).heat();
                const X87 shown = (scaled > heat) ? heat : scaled; // `test ah, 0x41`: scaled unless greater
                if (!(scaled == 0.0)) {
                    value = static_cast<float>(shown / static_cast<X87>(maximumHeat));
                    frame = ftol32(static_cast<X87>(frames) / scaled * shown);
                }
            }
            break;
        case kWeaponType: {
            MACorporal* corporal = asCorporal(*vehicle);
            engine::MoeEntity* loadout = corporal != nullptr ? corporal->weaponLoadout() : nullptr; // +0xbc
            if (loadout == nullptr) {
                m_shown = false; // the frame and the flash still run
            } else if (engine::MoeEntity* group = asWeaponLoadout(&*loadout)->findGroup(
                           corporal->selectedWeaponGroup())) { // MA 0x000c5180, +0x104
                frame = stat_math::add32(mul32(asWpnGrp(&*group)->barrelClassName(), 3),
                                         asWpnGrp(&*group)->upgradeLevel()); // +0x9c * 3 + +0xb0
            }
            break;
        }
        case kChargedWeapon:
            if (hitPoints(*vehicle) != 0) {
                const std::int32_t percent = static_cast<std::int32_t>(
                    MABarrel::playerCharge(player->index())); // MA 0x00109b00, +0xa8
                value = static_cast<float>(static_cast<X87>(percent) * static_cast<X87>(kPercent));
                frame = ftol32(static_cast<X87>(frames) * static_cast<X87>(value));
            }
            break;
        case kJumpJetAvailable: {
            m_componentFlags &= ~kVisible;
            MACorporal* corporal = asCorporal(*vehicle);
            engine::MoeEntity* loadout = corporal != nullptr ? corporal->weaponLoadout() : nullptr; // +0xbc
            if (loadout != nullptr && asWeaponLoadout(&*loadout)->findGroup(3) != nullptr) {
                m_componentFlags |= kVisible;
                frame = 0;
            }
            if (!isVisible()) {
                m_shown = false;
                return true;
            }
            break;
        }
        case kDefenseType:
            m_componentFlags &= ~kVisible;
            if (vehicle->isKindOf(class_ids::MAMover())) {
                const std::int32_t type = static_cast<const MAMover*>(vehicle)->defenseType(); // +0x1bc
                if (type >= 1 && type <= 4) {
                    frame = type - 1;
                    m_componentFlags |= kVisible;
                }
            }
            if (!isVisible()) {
                m_shown = false;
                return true;
            }
            break;
        case kNumberOfBarrels: {
            MACorporal* corporal = asCorporal(*vehicle);
            const std::int32_t barrels =
                corporal != nullptr ? corporal->countSelectedBarrels() : 0; // MA 0x000e6180
            if (barrels < 2) {
                m_componentFlags &= ~kVisible;
                m_shown = false;
                return true;
            }
            m_componentFlags |= kVisible;
            frame = barrels - 2;
            break;
        }
        default:
            break;
        }
    }
    // SETLE / DEC / AND: below 1 gives 0; then at most frames - 1.
    if (frame <= 0)
        frame = 0;
    const std::int32_t last = stat_math::sub32(frames, 1);
    if (frame >= last)
        frame = last;
    m_sprite->gotoFrame(frame); // slot 7
    flash(value);
    return true;
}

// MA 0x000af810 (named maybe_MAComponentSpriteStat::Helper_af810)
void MAComponentSpriteStat::flash(float value) {
    if (!m_flashComponent)
        return;
    // FCOMP and `test ah, 1 / jz`, `test ah, 0x41 / jnp`: both ordered.
    const bool aboveLower = !m_useLowerLimit || value >= m_flashLowerLimit;
    const bool belowUpper = !m_useUpperLimit || value <= m_flashUpperLimit;
    if (!(aboveLower && belowUpper)) {
        m_flashStage = 0;
        m_alpha = ftol32(static_cast<X87>(m_maxAlpha) * static_cast<X87>(kAlphaScale));
        return;
    }
    const X87 dt = engine::gameTimer().frameDt(); // the double 0x00364600
    const std::int32_t stage = m_flashStage;
    const float dtStored = static_cast<float>(dt);           // FST float (the argument's slot)
    const X87 elapsed = dt + static_cast<X87>(m_flashTimer); // FADD float
    m_flashTimer = static_cast<float>(elapsed);              // FST float; elapsed stays unrounded
    const X87 range = static_cast<X87>(m_maxAlpha) - static_cast<X87>(m_minAlpha);
    switch (stage) {
    case 0:
        m_flashAlpha = m_maxAlpha;
        break;
    case 1:
        m_flashAlpha =
            static_cast<float>(static_cast<X87>(m_flashAlpha) -
                               range / static_cast<X87>(m_stageTimes[1]) * static_cast<X87>(dtStored));
        break;
    case 2:
        m_flashAlpha = m_minAlpha;
        break;
    case 3:
        m_flashAlpha =
            static_cast<float>(range / static_cast<X87>(m_stageTimes[3]) * static_cast<X87>(dtStored) +
                               static_cast<X87>(m_flashAlpha));
        break;
    default:
        break;
    }
    // `test ah, 0x41 / jnz`: the minimum only when ordered greater, then the
    // maximum only when ordered smaller.
    const float atLeastMin = (m_minAlpha > m_flashAlpha) ? m_minAlpha : m_flashAlpha;
    m_flashAlpha = (atLeastMin > m_maxAlpha) ? m_maxAlpha : atLeastMin;
    m_alpha = ftol32(static_cast<X87>(m_flashAlpha) * static_cast<X87>(kAlphaScale));
    // OpenMA: a stage outside 0-3 (none is ever set) reads no time (the
    // original reads past the array).
    if (stage < 0 || stage >= kFlashStages)
        return;
    // The unrounded time in the stage against the stage's, ordered greater.
    if (!(elapsed > static_cast<X87>(m_stageTimes[static_cast<std::size_t>(stage)])))
        return;
    std::int32_t next = (stage + 1) % kFlashStages;
    m_flashStage = next;
    for (int tries = 0; m_stageTimes[static_cast<std::size_t>(next)] == 0.0f && tries < kFlashStages;
         ++tries) {
        next = (next + 1) % kFlashStages;
        m_flashStage = next;
    }
    m_flashTimer = 0.0f;
}

} // namespace ma::game
