#include "game/gui/MAComponentHealth.h"

#include "engine/bootstrap/Registry.h"
#include "engine/sprite/Sprite2DMgr.h"
#include "game/entity/MACorporal.h"
#include "game/entity/MAEntity.h"
#include "game/gui/G34Pending.h"
#include "game/mech/MAMech.h"
#include "game/mech/MechArmor.h"
#include "game/player/GameOptions.h"
#include "game/player/MAPlayer.h"
#include "game/weapons/MAWeaponLoadout.h"
#include "game/world/GameClassIds.h"
#include "moe/PropertyBag.h"

namespace ma::game {

namespace pending = pendingG34;

namespace {

// IMUL: the 32-bit product, which wraps.
std::int32_t mul32(std::int32_t a, std::int32_t b) {
    return static_cast<std::int32_t>(static_cast<std::uint32_t>(a) * static_cast<std::uint32_t>(b));
}

// CDQ / IDIV of a non-zero divisor. OpenMA: INT_MIN / -1 (a divide error
// in the original) gives INT_MIN.
std::int32_t div32(std::int32_t a, std::int32_t b) {
    if (b == -1)
        return static_cast<std::int32_t>(0u - static_cast<std::uint32_t>(a));
    return a / b;
}

} // namespace

// MA 0x0008b850 MAComponentHealth::ctor
MAComponentHealth::MAComponentHealth() {
    m_flags |= kNodeFlag1 | kNodeFlag10;
}

// MA 0x0008b670 MAComponentHealth::dtor, MA 0x0008b8e0 MAComponentHealth::ScalarDeletingDtor
MAComponentHealth::~MAComponentHealth() = default;

// MA 0x0008b9c0 MAComponentHealth::Create
std::unique_ptr<engine::RuntimeObj> MAComponentHealth::create() {
    return std::make_unique<MAComponentHealth>();
}

std::uint32_t MAComponentHealth::staticClassId() {
    static const std::uint32_t id = engine::classId("MAComponentHealth");
    return id;
}

MAComponentHealth* MAComponentHealth::from(engine::GoGuiComponent* component) {
    return component != nullptr && component->isKindOf(staticClassId())
               ? static_cast<MAComponentHealth*>(component)
               : nullptr;
}

// MA 0x0008b660 MAComponentHealth::GetRuntimeClass
const moe::ClassInfo& MAComponentHealth::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAComponentHealth");
    return info;
}

// MA 0x0008b6b0 MAComponentHealth::GetHelpText
const char* MAComponentHealth::helpText() const {
    return "Horizontal or vertical bar which shows % of some stat or action (such as loading).";
}

std::uint32_t MAComponentHealth::colourToUInt(const Rgba8& c) {
    return (static_cast<std::uint32_t>(c[0]) << 16) | (static_cast<std::uint32_t>(c[1]) << 8) | c[2];
}

void MAComponentHealth::colourFromUInt(Rgba8& c, std::uint32_t v) {
    c[2] = static_cast<std::uint8_t>(v);
    c[1] = static_cast<std::uint8_t>(v >> 8);
    c[0] = static_cast<std::uint8_t>(v >> 16);
}

// MA 0x0008c400 MAComponentHealth::LoadProperties
bool MAComponentHealth::loadProperties(const moe::DBPropertyBag& bag) {
    using moe::Variant;
    m_playerId = bag.get("PlayerID", Variant::makeUInt32(m_playerId)).asUInt32();
    colourFromUInt(m_fillColour,
                   bag.get("FillColor", Variant::makeUInt32(colourToUInt(m_fillColour))).asUInt32());
    m_indicator = bag.get("Indicator", Variant::makeInt32(m_indicator)).asInt32();
    m_vertical = bag.get("IndicatorVertical", Variant::makeInt32(m_vertical ? 1 : 0)).asInt32() != 0;
    m_fillAlpha = bag.get("FillAlpha", Variant::makeUInt8(m_fillAlpha)).asUInt8();
    m_drawBorder = bag.get("DrawBorder", Variant::makeInt32(m_drawBorder ? 1 : 0)).asInt32() != 0;
    colourFromUInt(m_borderColour,
                   bag.get("BorderColor", Variant::makeUInt32(colourToUInt(m_borderColour))).asUInt32());
    return MAComponent::loadProperties(bag);
}

// MA 0x0008be40 MAComponentHealth::WriteAttributes
bool MAComponentHealth::saveProperties(moe::DBPropertyBag& bag) {
    using moe::Variant;
    bag.set("FillAlpha", Variant::makeUInt8(m_fillAlpha));
    bag.set("PlayerID", Variant::makeUInt32(m_playerId));
    bag.set("FillColor", Variant::makeUInt32(colourToUInt(m_fillColour)));
    bag.set("Indicator", Variant::makeInt32(m_indicator));
    bag.set("IndicatorVertical", Variant::makeInt32(m_vertical ? 1 : 0));
    bag.set("DrawBorder", Variant::makeInt32(m_drawBorder ? 1 : 0));
    bag.set("BorderColor", Variant::makeUInt32(colourToUInt(m_borderColour)));
    return MAComponent::saveProperties(bag);
}

// MA 0x0008bbf0 MAComponentHealth::Render
bool MAComponentHealth::render() {
    if (!MAComponent::render())
        return false;
    engine::Sprite2DMgr* sprites = engine::Sprite2DMgr::get(); // MA 0x000111d0 SpriteBatch::Get
    engine::GoGuiRect r = viewport();
    std::int32_t length = m_vertical ? r.height : r.width;
    fill(&length);
    if (!m_vertical) {
        r.width = length;
    } else {
        r.y = static_cast<std::int32_t>(
            static_cast<std::uint32_t>(r.y) +
            (static_cast<std::uint32_t>(r.height) - static_cast<std::uint32_t>(length)));
        r.height = length;
    }
    m_fillColour[3] = m_fillAlpha;
    sprites->drawRect(rectInts(r).data(), m_fillColour, nullptr); // MA 0x00047a20
    if (m_drawBorder) {
        m_borderColour[3] = m_fillAlpha;
        sprites->drawThickFrame(rectInts(viewport()).data(), m_borderColour, 2); // MA 0x000480a0
    }
    return true;
}

// MA 0x0008ba20
void MAComponentHealth::fill(std::int32_t* length) {
    if (GameOptions::get().game() != nullptr) { // MA 0x000e5620, +0x124
        if (MAPlayer* player = PlayerList::local(static_cast<std::int32_t>(m_playerId))) // MA 0x000d2e70
            m_vehicle = player->vehicle();                                               // MA 0x000d2880
    }
    if (m_vehicle == nullptr && m_indicator != kCustom)
        return;
    switch (m_indicator) {
    case kOverallHealth:
        if (m_vehicle->isKindOf(class_ids::MAMech())) {
            const MechArmor* armor = static_cast<MAMech*>(m_vehicle)->armor();          // +0x1e4
            const std::int32_t maximum = armor != nullptr ? armor->maxHitPoints(0) : 0; // MA 0x00104e70
            if (maximum != 0)
                *length = div32(mul32(armor->hitPoints(0), *length), maximum); // MA 0x00104eb0
        } else {
            // +0x84 and +0x88 of the vehicle (MAEntity's hit points). OpenMA:
            // a vehicle that is not an MAEntity (none is) reads as 0.
            const auto* entity = m_vehicle->isKindOf(class_ids::MAEntity())
                                     ? static_cast<const MAEntity*>(m_vehicle)
                                     : nullptr;
            const std::int32_t maximum = entity != nullptr ? entity->maxHitPoints() : 0;
            if (maximum != 0)
                *length = div32(mul32(entity->hitPoints(), *length), maximum);
        }
        break;
    case kJumpJets:
        if (m_vehicle->isKindOf(class_ids::MAMech())) {
            const MAMech* mech = static_cast<const MAMech*>(m_vehicle);
            const float capacity = mech->jumpDuration(); // +0x514
            if (!(capacity == 0.0f))                     // skipped when ordered equal: NaN goes on
                *length = ftol32(static_cast<X87>(mech->fuel()) / capacity * static_cast<X87>(*length));
        }
        break;
    case kHeat:
        if (m_vehicle->isKindOf(class_ids::MAMech())) {
            const MAMech* mech = static_cast<const MAMech*>(m_vehicle);
            const X87 a = mech->heatMax();       // +0x590
            const X87 b = mech->heat();          // +0x598
            const X87 smaller = (a > b) ? b : a; // `test ah, 0x41`: a when less, equal or unordered
            if (!(a == 0.0))
                *length = ftol32(static_cast<X87>(*length) / a * smaller);
        }
        break;
    case kCustom:
        if (m_customMax != 0)
            *length = static_cast<std::int32_t>(static_cast<std::uint32_t>(mul32(m_customValue, *length)) /
                                                m_customMax);
        break;
    default:
        fillAmmo(length);
        break;
    }
}

// MA 0x0008b900
void MAComponentHealth::fillAmmo(std::int32_t* length) const {
    if (m_vehicle == nullptr || !m_vehicle->isKindOf(class_ids::MACorporal()))
        return;
    const MAWeaponLoadout* loadout =
        asWeaponLoadout(static_cast<const MACorporal*>(m_vehicle)->weaponLoadout()); // +0xbc
    if (loadout == nullptr)
        return;
    if (m_indicator < kAmmoPrimary || m_indicator > kAmmoDefensive)
        return;
    const std::int32_t type = m_indicator - kAmmoPrimary;
    const std::int32_t maximum = loadout->groupMaxAmmo(type); // MA 0x000c5d30
    if (maximum == 0)
        return;
    *length = div32(mul32(loadout->groupCurrentAmmo(type), *length), maximum); // MA 0x000c5c90
}

} // namespace ma::game
