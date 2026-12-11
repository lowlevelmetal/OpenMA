#include "game/gui/MAComponentStatText.h"

#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "game/entity/MACorporal.h"
#include "game/gui/G37Pending.h"
#include "game/player/GameOptions.h"
#include "game/player/MAPlayer.h"
#include "game/weapons/MAWeaponLoadout.h"
#include "moe/PropertyBag.h"

#include <format>

namespace ma::game {

namespace pending = pendingG37;

namespace {

// The fraction Update starts from (the bits 0xbf800000).
constexpr float kNoValue = -1.0f;

} // namespace

// MA 0x000b5900 MAComponentStatText::ctor
MAComponentStatText::MAComponentStatText() {
    m_textFromId = false;
    m_flags |= kNodeFlag1 | kNodeFlag10;
}

// MA 0x000b5690 MAComponentStatText::dtor, MA 0x000b59f0 MAComponentStatText::ScalarDeletingDtor
MAComponentStatText::~MAComponentStatText() = default;

// MA 0x000b5ec0 MAComponentStatText::Create
std::unique_ptr<engine::RuntimeObj> MAComponentStatText::create() {
    return std::make_unique<MAComponentStatText>();
}

std::uint32_t MAComponentStatText::staticClassId() {
    static const std::uint32_t id = engine::classId("MAComponentStatText");
    return id;
}

// MA 0x000b5680 MAComponentStatText::GetRuntimeClass
const moe::ClassInfo& MAComponentStatText::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAComponentStatText");
    return info;
}

// MA 0x000b6ac0 MAComponentStatText::LoadProperties
bool MAComponentStatText::loadProperties(const moe::DBPropertyBag& bag) {
    using moe::Variant;
    m_playerId = bag.get("PlayerID", Variant::makeUInt32(m_playerId)).asUInt32();
    m_statType = bag.get("StatType", Variant::makeInt32(m_statType)).asInt32();
    m_flash = bag.get("FlashComponent", Variant::makeInt32(m_flash ? 1 : 0)).asInt32() != 0;
    m_flashingColour = variantColour(bag.get("FlashingFontColor", colourVariant(m_flashingColour)));
    m_useUpperLimit = bag.get("UseUpperLimit", Variant::makeInt32(m_useUpperLimit ? 1 : 0)).asInt32() != 0;
    m_upperLimit = bag.get("FlashRangeUpperLimit", Variant::makeFloat(m_upperLimit)).asFloat();
    m_useLowerLimit = bag.get("UseLowerLimit", Variant::makeInt32(m_useLowerLimit ? 1 : 0)).asInt32() != 0;
    m_lowerLimit = bag.get("FlashRangeLowerLimit", Variant::makeFloat(m_lowerLimit)).asFloat();
    m_maxAlpha = bag.get("MaxOpaqueAlpha", Variant::makeFloat(m_maxAlpha)).asFloat();
    m_minAlpha = bag.get("MinOpaqueAlpha", Variant::makeFloat(m_minAlpha)).asFloat();
    for (std::size_t i = 0; i < kFlashStages; ++i)
        m_stageTimes[i] =
            bag.get(std::format("TimeAtFlashStage{}", i), Variant::makeFloat(m_stageTimes[i])).asFloat();
    return MAComponentDebugText::loadProperties(bag);
}

// MA 0x000b62e0 MAComponentStatText::WriteAttributes
bool MAComponentStatText::saveProperties(moe::DBPropertyBag& bag) {
    using moe::Variant;
    bag.set("PlayerID", Variant::makeUInt32(m_playerId));
    bag.set("StatType", Variant::makeInt32(m_statType));
    bag.set("FlashComponent", Variant::makeInt32(m_flash ? 1 : 0));
    bag.set("FlashingFontColor", colourVariant(m_flashingColour));
    bag.set("UseUpperLimit", Variant::makeInt32(m_useUpperLimit ? 1 : 0));
    bag.set("FlashRangeUpperLimit", Variant::makeFloat(m_upperLimit));
    bag.set("UseLowerLimit", Variant::makeInt32(m_useLowerLimit ? 1 : 0));
    bag.set("FlashRangeLowerLimit", Variant::makeFloat(m_lowerLimit));
    bag.set("MaxOpaqueAlpha", Variant::makeFloat(m_maxAlpha));
    bag.set("MinOpaqueAlpha", Variant::makeFloat(m_minAlpha));
    for (std::size_t i = 0; i < kFlashStages; ++i)
        bag.set(std::format("TimeAtFlashStage{}", i), Variant::makeFloat(m_stageTimes[i]));
    return MAComponentDebugText::saveProperties(bag);
}

// MA 0x000b5f20 MAComponentStatText::Initialize
bool MAComponentStatText::initialize() {
    if (!MAComponentDebugText::initialize())
        return false;
    refreshVehicle();
    m_savedColour = m_colours[kFlashState]; // +0xe2..+0xe5 into +0x158..+0x15b
    return true;
}

// MA 0x000b5fc0 MAComponentStatText::Update
bool MAComponentStatText::update() {
    bool result = MAComponentDebugText::update();
    float value = kNoValue;
    if (m_statType == kStatAmmo) {
        const bool stat = updateAmmo(&value);
        result = result && stat;
    } else if (m_statType == kStatLives) {
        const bool stat = updateLives(&value);
        result = result && stat;
    } else {
        setTextA("Invalid Value");
    }
    if (formFlag3c()) // the form's +0x3c (the editor)
        value = m_testValue;
    updateFlash(value);
    decideTypingDone(); // OpenMA: the frame-rate split of the text's Render
    return result;
}

// MA 0x000b5d30
bool MAComponentStatText::updateAmmo(float* fraction) {
    refreshVehicle();
    if (m_vehicle == nullptr) {
        setTextA(""); // 0x002e8393
        return true;
    }
    // +0xbc and +0x104 of the vehicle (MACorporal's loadout and selected
    // weapon group). OpenMA: a vehicle that is not a corporal (none is) has
    // no loadout.
    const MACorporal* corporal = asCorporal(m_vehicle);
    engine::MoeEntity* loadout = corporal != nullptr ? corporal->weaponLoadout() : nullptr;
    if (loadout == nullptr) {
        setTextA("");
        return true;
    }
    const std::int32_t group = corporal->selectedWeaponGroup();
    if (asWeaponLoadout(loadout)->groupMaxAmmo(group) == 0) { // MA 0x000c5d30
        setTextA("");
        return true;
    }
    const std::int32_t current = asWeaponLoadout(loadout)->groupCurrentAmmo(group); // MA 0x000c5c90
    const auto currentF = static_cast<float>(current);                              // FILD, FSTP
    const std::int32_t maximum = asWeaponLoadout(loadout)->groupMaxAmmo(group);
    *fraction = static_cast<float>(static_cast<X87>(currentF) / static_cast<X87>(maximum));
    // The original branches on the fraction being 0 and sets the same text
    // either way: "%d" (0x0052b09c) of the current ammunition (MA 0x00200d70).
    setTextA(std::format("{}", current));
    return true;
}

// MA 0x000b5c60
bool MAComponentStatText::updateLives(float* fraction) {
    if (GameOptions::get().game() != nullptr) { // MA 0x000e5620, +0x124
        if (const MAPlayer* player =
                PlayerList::local(static_cast<std::int32_t>(m_playerId))) { // MA 0x000d2e70
            // "x%d" (0x002f7534) of the lives (+0xd0), MA 0x00200d70.
            setTextA(std::format("x{}", player->lives()));
            *fraction = static_cast<float>(player->lives());
            return true;
        }
    }
    setTextA("");
    return false;
}

// MA 0x000b5a10 (assembly)
void MAComponentStatText::updateFlash(float value) {
    if (!m_flash)
        return;
    // Ordered comparisons: a NaN value is outside both limits.
    const bool aboveLower = !m_useLowerLimit || value >= m_lowerLimit;
    const bool belowUpper = !m_useUpperLimit || value <= m_upperLimit;
    if (!(aboveLower && belowUpper)) {
        m_flashStage = 0;
        m_colours[kFlashState] = m_savedColour;
        m_alphas[kFlashState] = m_maxAlpha;
        return;
    }
    m_colours[kFlashState] = m_flashingColour;
    // The frame time (the double 0x00364600) rounded to float for the ramps;
    // the timer's sum stays unrounded for the stage test below.
    const X87 frame = engine::gameTimer().frameDt();
    const auto dt = static_cast<float>(frame);
    const X87 timer = frame + static_cast<X87>(m_flashTimer);
    m_flashTimer = static_cast<float>(timer);
    const std::int32_t stage = m_flashStage;
    const X87 range = static_cast<X87>(m_maxAlpha) - static_cast<X87>(m_minAlpha);
    switch (stage) {
    case 0:
        m_flashAlpha = m_maxAlpha;
        break;
    case 1:
        m_flashAlpha = static_cast<float>(static_cast<X87>(m_flashAlpha) -
                                          range / static_cast<X87>(m_stageTimes[1]) * static_cast<X87>(dt));
        break;
    case 2:
        m_flashAlpha = m_minAlpha;
        break;
    case 3:
        m_flashAlpha = static_cast<float>(range / static_cast<X87>(m_stageTimes[3]) * static_cast<X87>(dt) +
                                          static_cast<X87>(m_flashAlpha));
        break;
    default:
        break;
    }
    // max(min, alpha) unless that is above the maximum; `test ah, 0x41`: a
    // NaN alpha is kept.
    const float raised = (m_minAlpha > m_flashAlpha) ? m_minAlpha : m_flashAlpha;
    const float alpha = (raised > m_maxAlpha) ? m_maxAlpha : raised;
    m_flashAlpha = alpha;
    m_alphas[kFlashState] = alpha;
    // The stage ends once the unrounded timer is past its time.
    if (!(timer > static_cast<X87>(m_stageTimes[static_cast<std::size_t>(stage)])))
        return;
    std::int32_t next = (stage + 1) % static_cast<std::int32_t>(kFlashStages);
    m_flashStage = next;
    for (std::int32_t i = 0; m_stageTimes[static_cast<std::size_t>(next)] == 0.0f && i < 4; ++i) {
        next = (next + 1) % static_cast<std::int32_t>(kFlashStages);
        m_flashStage = next;
    }
    m_flashTimer = 0.0f;
}

// The vehicle read of MA 0x000b5f20 and MA 0x000b5d30
void MAComponentStatText::refreshVehicle() {
    m_vehicle = nullptr;
    if (GameOptions::get().game() == nullptr) // MA 0x000e5620, +0x124
        return;
    if (MAPlayer* player = PlayerList::local(static_cast<std::int32_t>(m_playerId))) // MA 0x000d2e70
        m_vehicle = player->vehicle();                                               // MA 0x000d2880
}

} // namespace ma::game
