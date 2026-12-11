#include "game/gui/MAComponentSlider.h"

#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/gogui/GoGuiForm.h"
#include "engine/movie/Movie.h"
#include "game/entity/MACorporal.h"
#include "game/entity/MAEntity.h"
#include "game/frontend/MAGoGuiDispatch.h"
#include "game/frontend/MenuInput.h"
#include "game/gui/G35Pending.h"
#include "game/gui/MAComponentLink.h"
#include "game/mech/MAMech.h"
#include "game/mech/MAMover.h"
#include "game/mech/MechArmor.h"
#include "game/player/GameOptions.h"
#include "game/player/MAPlayer.h"
#include "game/weapons/MABarrel.h"
#include "game/world/GameClassIds.h"
#include "input/Channels.h"
#include "moe/PropertyBag.h"

#include <format>

namespace ma::game {

namespace pending = pendingG35;

const float MAComponentSlider::kRepeatSeconds = 0.25f;

namespace {

// The 128 the alpha is scaled by (0x002eb7c0), the 1.2 of the heat bar
// (0x002ecff0) and the 0.01 of the defense percentage (0x002f5c84).
constexpr float k128 = 128.0f;
constexpr float kHeatMargin = 1.2f;
constexpr float kPercent = 0.01f;

using MenuTest = bool (input::ChannelTable::*)(int) const;
bool menu(MenuTest test, int device) {
    const input::ChannelTable* table = menu_input::channels();
    return table != nullptr && (table->*test)(device);
}

} // namespace

// MA 0x000a8a50 MAComponentSlider::ctor
MAComponentSlider::MAComponentSlider() {
    m_flags |= kNodeFlag1 | kNodeFlag10;
}

// MA 0x000a85b0 MAComponentSlider::dtor, MA 0x000a8b10 MAComponentSlider::ScalarDeletingDtor
MAComponentSlider::~MAComponentSlider() = default;

// MA 0x000a8e60 MAComponentSlider::Create
std::unique_ptr<engine::RuntimeObj> MAComponentSlider::create() {
    return std::make_unique<MAComponentSlider>();
}

std::uint32_t MAComponentSlider::staticClassId() {
    static const std::uint32_t id = engine::classId("MAComponentSlider");
    return id;
}

MAComponentSlider* MAComponentSlider::from(engine::GoGuiComponent* component) {
    return component != nullptr && component->isKindOf(staticClassId())
               ? static_cast<MAComponentSlider*>(component)
               : nullptr;
}

// MA 0x000a85a0 MAComponentSlider::GetRuntimeClass
const moe::ClassInfo& MAComponentSlider::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAComponentSlider");
    return info;
}

// MA 0x000a9c10 MAComponentSlider::LoadProperties
bool MAComponentSlider::loadProperties(const moe::DBPropertyBag& bag) {
    using moe::Variant;
    m_playerId = bag.get("PlayerID", Variant::makeUInt32(m_playerId)).asUInt32();
    m_type = bag.get("SliderType", Variant::makeInt32(m_type)).asInt32();
    m_numValues = bag.get("NumValues", Variant::makeInt32(m_numValues)).asInt32();
    m_flash = bag.get("FlashComponent", Variant::makeInt32(m_flash ? 1 : 0)).asInt32() != 0;
    m_useUpper = bag.get("UseUpperLimit", Variant::makeInt32(m_useUpper ? 1 : 0)).asInt32() != 0;
    m_upper = bag.get("FlashRangeUpperLimit", Variant::makeFloat(m_upper)).asFloat();
    m_useLower = bag.get("UseLowerLimit", Variant::makeInt32(m_useLower ? 1 : 0)).asInt32() != 0;
    m_lower = bag.get("FlashRangeLowerLimit", Variant::makeFloat(m_lower)).asFloat();
    m_maxAlpha = bag.get("MaxOpaqueAlpha", Variant::makeFloat(m_maxAlpha)).asFloat();
    m_minAlpha = bag.get("MinOpaqueAlpha", Variant::makeFloat(m_minAlpha)).asFloat();
    for (std::size_t i = 0; i < kFlashStages; ++i)
        m_stageTimes[i] =
            bag.get(std::format("TimeAtFlashStage{}", i), Variant::makeFloat(m_stageTimes[i])).asFloat();
    return MAComponentMaskedImage::loadProperties(bag);
}

// MA 0x000a9400 MAComponentSlider::WriteAttributes
bool MAComponentSlider::saveProperties(moe::DBPropertyBag& bag) {
    using moe::Variant;
    bag.set("PlayerID", Variant::makeUInt32(m_playerId));
    bag.set("SliderType", Variant::makeInt32(m_type));
    bag.set("NumValues", Variant::makeInt32(m_numValues));
    bag.set("FlashComponent", Variant::makeInt32(m_flash ? 1 : 0));
    bag.set("UseUpperLimit", Variant::makeInt32(m_useUpper ? 1 : 0));
    bag.set("FlashRangeUpperLimit", Variant::makeFloat(m_upper));
    bag.set("UseLowerLimit", Variant::makeInt32(m_useLower ? 1 : 0));
    bag.set("FlashRangeLowerLimit", Variant::makeFloat(m_lower));
    bag.set("MaxOpaqueAlpha", Variant::makeFloat(m_maxAlpha));
    bag.set("MinOpaqueAlpha", Variant::makeFloat(m_minAlpha));
    for (std::size_t i = 0; i < kFlashStages; ++i)
        bag.set(std::format("TimeAtFlashStage{}", i), Variant::makeFloat(m_stageTimes[i]));
    return MAComponentMaskedImage::saveProperties(bag);
}

// MA 0x000a8880 MAComponentSlider::Render
bool MAComponentSlider::render() {
    if (m_reference > 0.0f && !MAComponentMaskedImage::render())
        return false;
    return true;
}

// The tail MA 0x000a88a0 and MA 0x000a8990 share: the position kept in 0 ..
// NumValues - 1 (a negative one first), the value its share of NumValues - 1
// (an x87 division of the integers), stored, then 0 below 0 (`test ah, 5`)
// and 1 above 1 (`test ah, 0x41`; NaN stays).
void MAComponentSlider::setPosition(std::int32_t position) {
    const std::int32_t last = m_numValues - 1;
    std::int32_t p = position;
    if (p < 0)
        p = 0;
    else if (p > last)
        p = last;
    m_position = p;
    const X87 value = static_cast<X87>(p) / static_cast<X87>(last);
    if (value < 0.0)
        m_reference = 0.0f;
    else if (value > 1.0)
        m_reference = 1.0f;
    else
        m_reference = static_cast<float>(value);
}

// MA 0x000a88a0
void MAComponentSlider::step(std::int32_t delta) {
    m_position =
        static_cast<std::int32_t>(static_cast<std::uint32_t>(m_position) + static_cast<std::uint32_t>(delta));
    setPosition(m_position);
}

// MA 0x000a8990
void MAComponentSlider::setValueSnapped(float value) {
    const std::int32_t last = m_numValues - 1;
    const std::int32_t position =
        ftol32(static_cast<X87>(value) * static_cast<X87>(last) + static_cast<X87>(0.5f)); // 0x002e9e64
    m_position = position;
    setPosition(position);
}

// MA 0x000a8930
bool MAComponentSlider::canMove(bool up) const {
    if (m_type != kHorizontal && m_type != kVertical)
        return false;
    if (up)
        return m_reference > 0.0f; // `test ah, 0x41 / jz`: ordered greater
    return m_reference < 1.0f;     // `test ah, 5 / jp`: ordered less
}

// MA 0x000a8d40 (named MAComponentCheck::Slot24)
bool MAComponentSlider::takesInput() const {
    return m_state > 1 && m_state < 5;
}

// MA 0x000a8b30 (named MAComponentSlider::SetValue)
void MAComponentSlider::updateFlash(float value) {
    if (!m_flash)
        return;
    // `test ah, 1`: below the lower limit (or NaN) is outside; `test ah,
    // 0x41 / jnp`: at or below the upper limit is inside.
    const bool aboveLower = !m_useLower || value >= m_lower;
    const bool belowUpper = !m_useUpper || value <= m_upper;
    if (!(aboveLower && belowUpper)) {
        m_stage = 0;
        m_alpha = ftol32(static_cast<X87>(m_maxAlpha) * static_cast<X87>(k128));
        return;
    }
    const X87 dt = engine::gameTimer().frameDt(); // the double 0x00364600
    const float dtF = static_cast<float>(dt);     // stored over the argument
    const X87 elapsed = dt + static_cast<X87>(m_stageTime);
    m_stageTime = static_cast<float>(elapsed);
    const std::int32_t stage = m_stage;
    const X87 span = static_cast<X87>(m_maxAlpha) - static_cast<X87>(m_minAlpha);
    switch (stage) {
    case 0:
        m_flashAlpha = m_maxAlpha;
        break;
    case 1:
        m_flashAlpha = static_cast<float>(static_cast<X87>(m_flashAlpha) -
                                          span / static_cast<X87>(m_stageTimes[1]) * static_cast<X87>(dtF));
        break;
    case 2:
        m_flashAlpha = m_minAlpha;
        break;
    case 3:
        m_flashAlpha = static_cast<float>(span / static_cast<X87>(m_stageTimes[3]) * static_cast<X87>(dtF) +
                                          static_cast<X87>(m_flashAlpha));
        break;
    default:
        break;
    }
    // Kept between the alphas (`test ah, 0x41`: the minimum when it is
    // greater, the maximum when the result is greater than it).
    const float atLeastMin = m_minAlpha > m_flashAlpha ? m_minAlpha : m_flashAlpha;
    m_flashAlpha = atLeastMin > m_maxAlpha ? m_maxAlpha : atLeastMin;
    m_alpha = ftol32(static_cast<X87>(m_flashAlpha) * static_cast<X87>(k128));
    // The stage ends when its time is passed (ordered greater, the unrounded
    // sum compared).
    if (!(elapsed > static_cast<X87>(m_stageTimes[static_cast<std::size_t>(stage)])))
        return;
    m_stage = (stage + 1) % kFlashStages;
    for (int tries = 0; m_stageTimes[static_cast<std::size_t>(m_stage)] == 0.0f && tries < kFlashStages;
         ++tries)
        m_stage = (m_stage + 1) % kFlashStages;
    m_stageTime = 0.0f;
}

// MA 0x000a8d60 MAComponentSlider::HandleInput
void MAComponentSlider::handleInput() {
    const int device = MAGoGuiDispatch::menuDevice(); // 0x003838f8
    MenuTest morePressed = nullptr, moreHeld = nullptr, lessPressed = nullptr, lessHeld = nullptr;
    if (m_type == kHorizontal) {
        morePressed = &input::ChannelTable::menuRightPressed; // MA 0x0001cce0
        moreHeld = &input::ChannelTable::menuRightHeld;       // MA 0x0001cd20
        lessPressed = &input::ChannelTable::menuLeftPressed;  // MA 0x0001cc70
        lessHeld = &input::ChannelTable::menuLeftHeld;        // MA 0x0001ccb0
    } else if (m_type == kVertical) {
        morePressed = &input::ChannelTable::menuUpPressed;   // MA 0x0001cb90
        moreHeld = &input::ChannelTable::menuUpHeld;         // MA 0x0001cbd0
        lessPressed = &input::ChannelTable::menuDownPressed; // MA 0x0001cc00
        lessHeld = &input::ChannelTable::menuDownHeld;       // MA 0x0001cc40
    } else {
        return;
    }
    // Held past the repeat time: `test ah, 0x41 / jz`, ordered greater.
    const bool repeat = m_held > kRepeatSeconds;
    if (menu(morePressed, device) || (menu(moreHeld, device) && repeat)) {
        step(1);
        m_held = 0.0f;
    } else if (menu(lessPressed, device) || (menu(lessHeld, device) && repeat)) {
        step(-1);
        m_held = 0.0f;
    } else {
        m_held = static_cast<float>(engine::gameTimer().frameDt() + static_cast<X87>(m_held)); // 0x00364600
    }
}

// MA 0x000a8ec0 MAComponentSlider::Update
bool MAComponentSlider::update() {
    if (!GoGuiComponent::update()) // MA 0x00011690
        return false;
    if (m_type >= kHorizontal && m_type <= kVertical) {
        if (m_state >= 2 && m_state <= 4)
            handleInput();
        updateFlash(m_reference);
        return true;
    }
    if (formFlag3c()) {
        m_reference = m_testValue;
        updateFlash(m_reference);
        return true;
    }
    if (GameOptions::get().game() == nullptr) // MA 0x000e5620, +0x124
        return true;
    MAPlayer* player = PlayerList::local(static_cast<std::int32_t>(m_playerId)); // MA 0x000d2e70
    if (player == nullptr)
        return true;
    engine::MoeEntity* vehicle = player->vehicle(); // MA 0x000d2880
    if (vehicle == nullptr)
        return true;
    // +0x84 and +0x88: MAEntity's hit points. OpenMA: a vehicle that is not
    // an MAEntity (none is) has none.
    const MAEntity* entity =
        vehicle->isKindOf(class_ids::MAEntity()) ? static_cast<const MAEntity*>(vehicle) : nullptr;
    const std::int32_t hitPoints = entity != nullptr ? entity->hitPoints() : 0;
    const bool isMech = vehicle->isKindOf(class_ids::MAMech()); // 0x00387e8c
    switch (m_type) {
    case kHealth:
        if (isMech) {
            if (hitPoints == 0) {
                m_reference = 0.0f;
                break;
            }
            const MechArmor* armor = static_cast<MAMech&>(*vehicle).armor(); // +0x1e4
            // OpenMA: a mech without armour (MAMech's armour
            // is never null; the original reads it unchecked) has a maximum of 0.
            const std::int32_t maximum = armor != nullptr ? armor->maxHitPoints(0) : 0; // MA 0x00104e70
            if (maximum != 0)
                m_reference = static_cast<float>(static_cast<X87>(armor->hitPoints(0)) /
                                                 static_cast<X87>(maximum)); // MA 0x00104eb0
        } else {
            const std::int32_t maximum = entity != nullptr ? entity->maxHitPoints() : 0;
            if (maximum != 0)
                m_reference = static_cast<float>(static_cast<X87>(hitPoints) / static_cast<X87>(maximum));
        }
        break;
    case kJumpJets:
        if (isMech && hitPoints != 0)
            m_reference = static_cast<float>(static_cast<X87>(static_cast<MAMech&>(*vehicle).fuel()) /
                                             static_cast<X87>(static_cast<MAMech&>(*vehicle).jumpDuration()));
        break;
    case kHeat:
        if (isMech && hitPoints != 0 && static_cast<MAMech&>(*vehicle).mechType() != 0x16) {
            const X87 limit =
                static_cast<X87>(static_cast<MAMech&>(*vehicle).heatMax()) * static_cast<X87>(kHeatMargin);
            const X87 heat = static_cast<MAMech&>(*vehicle).heat();
            // `test ah, 0x41`: the limit unless it is greater than the heat.
            const X87 shown = limit > heat ? heat : limit;
            if (!(limit == 0.0)) // `test ah, 0x44 / jnp`: skipped when equal
                m_reference = static_cast<float>(shown / limit);
        }
        break;
    case kDefensePercent:
        if (hitPoints != 0)
            m_reference = static_cast<float>(
                static_cast<X87>(static_cast<std::int32_t>(MABarrel::playerCharge(player->index()))) *
                static_cast<X87>(kPercent)); // MA 0x00109b00, +0xa8
        else
            m_reference = 0.0f;
        break;
    case kDefenseMeter:
        if (vehicle->isKindOf(class_ids::MAMover()))                                          // 0x00388b2c
            m_reference = static_cast<float>(static_cast<MAMover*>(vehicle)->defenseMeter()); // MA 0x00106ec0
        break;
    case kWeaponGroupCharge:
        // The original calls the corporal's MA 0x000e7a90 without a class
        // test. OpenMA: 0 for a vehicle that is not a corporal.
        m_reference = vehicle->isKindOf(class_ids::MACorporal())
                          ? static_cast<float>(static_cast<MACorporal*>(vehicle)->selectedGroupC56b0())
                          : 0.0f;
        break;
    case kWeaponGroupValue:
        if (hitPoints != 0)
            m_reference = vehicle->isKindOf(class_ids::MACorporal())
                              ? static_cast<float>(static_cast<MACorporal*>(vehicle)->selectedGroupValue())
                              : 0.0f; // MA 0x000e6150
        else
            m_reference = 0.0f;
        break;
    default:
        break;
    }
    updateFlash(m_reference);
    return true;
}

// --- MAComponentSliderArrow ---------------------------------------------------------------------

// MA 0x000a7f60 MAComponentSliderArrow::ctor
MAComponentSliderArrow::MAComponentSliderArrow() {
    m_flags |= kNodeFlag1 | kNodeFlag10;
}

// MA 0x000a7e70 MAComponentSliderArrow::dtor, MA 0x000a7fa0 (deleting)
MAComponentSliderArrow::~MAComponentSliderArrow() = default;

// MA 0x000a80c0 MAComponentSliderArrow::Create
std::unique_ptr<engine::RuntimeObj> MAComponentSliderArrow::create() {
    return std::make_unique<MAComponentSliderArrow>();
}

std::uint32_t MAComponentSliderArrow::staticClassId() {
    static const std::uint32_t id = engine::classId("MAComponentSliderArrow");
    return id;
}

// MA 0x000a7e60 MAComponentSliderArrow::GetRuntimeClass
const moe::ClassInfo& MAComponentSliderArrow::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAComponentSliderArrow");
    return info;
}

// MA 0x000a8460 MAComponentSliderArrow::LoadProperties
bool MAComponentSliderArrow::loadProperties(const moe::DBPropertyBag& bag) {
    using moe::Variant;
    m_upArrow = bag.get("UpArrow", Variant::makeInt32(m_upArrow ? 1 : 0)).asInt32() != 0;
    m_linkedId = bag.get("LinkedID", Variant::makeUInt32(m_linkedId)).asUInt32();
    return MAComponentSprite::loadProperties(bag);
}

// MA 0x000a82b0 MAComponentSliderArrow::WriteAttributes
bool MAComponentSliderArrow::saveProperties(moe::DBPropertyBag& bag) {
    using moe::Variant;
    bag.set("UpArrow", Variant::makeInt32(m_upArrow ? 1 : 0));
    bag.set("LinkedID", Variant::makeUInt32(m_linkedId));
    return MAComponentSprite::saveProperties(bag);
}

// MA 0x000a7e90 MAComponentSliderArrow::Initialize
bool MAComponentSliderArrow::initialize() {
    if (!MAComponentSprite::initialize())
        return false;
    // MA 0x000c32f0 + MA 0x000c3380 (unit G37) with the slider class 0x00384554.
    m_linked = (MAComponentLink::setLinkClassFilter(MAComponentSlider::staticClassId()),
                MAComponentLink::findLinked(m_form, m_linkedId));
    return true;
}

// MA 0x000a7ed0
bool MAComponentSliderArrow::pressedBy(const MAComponentSlider& /*slider*/) const {
    // Both of the slider's tests are MA 0x001a9fa0, `return false`.
    return false;
}

// MA 0x000a7fc0 MAComponentSliderArrow::Update
bool MAComponentSliderArrow::update() {
    if (!MAComponentSprite::update())
        return false;
    const MAComponentSlider* slider = MAComponentSlider::from(m_linked); // IsKindOf 0x00384554
    // MA 0x000a8d40, MA 0x000a8930
    if (slider != nullptr && slider->takesInput() && slider->canMove(m_upArrow))
        m_componentFlags |= kVisible;
    else
        m_componentFlags &= ~kVisible;
    if (m_sprite == nullptr)
        return true;
    const bool pressed = slider != nullptr && pressedBy(*slider);
    const std::int32_t half = m_sprite->frameCount() / 2; // slot 17
    // OpenMA: a sprite of fewer than two frames (the original divides by
    // zero) keeps its frame.
    if (half == 0)
        return true;
    m_frameInHalf = (m_framesAdvanced + m_frameInHalf) % half;
    const std::int32_t frames = m_sprite->frameCount();
    m_sprite->gotoFrame(((pressed ? half : 0) + m_frameInHalf) % frames); // slot 7
    return true;
}

} // namespace ma::game
