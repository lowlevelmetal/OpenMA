#include "game/player/ControlMap.h"

#include "core/Scalar.h"
#include "engine/core/GameTimer.h"
#include "game/frontend/PlayerProfile.h"
#include "game/player/G03Pending.h"
#include "game/world/World.h"
#include "input/Channels.h"
#include "input/InputLayer.h"

namespace ma::game {

namespace pending = g03_pending;
namespace flag = input_action_flag;

namespace {

// The table MA 0x00236670 builds at 0x003894f8 (31 strings of 0xc bytes).
constexpr std::array<std::string_view, input_action::Count> kActionNames = {
    "[Pause]",
    "[Debug]",
    "[Debug Secondary]",
    "[Jumpjets]",
    "[ForwardBack1]",
    "[ForwardBack2]",
    "[ForwardBack3]",
    "[ForwardBack4]",
    "[LeftRight1]",
    "[LeftRight2]",
    "[LeftRight3]",
    "[LeftRight4]",
    "[Activate Defense]",
    "[Cycle Weapon Forward]",
    "[Cycle Weapon Backward]",
    "[Weapon1]",
    "[Weapon2]",
    "[Weapon3]",
    "[Weapon4]",
    "[Weapon Action]",
    "[Fire Selected Weapon]",
    "[Cycle Camera]",
    "[Toggle Camera Adjust Mode]",
    "[Up1]",
    "[Down1]",
    "[Left1]",
    "[Right1]",
    "[Toggle AI Player]",
    "[Score Board]",
    "[Team Chat]",
    "", // 0x00389660: an array of one default-constructed string
};

// The ChannelTable::get value bindings point at when there is nothing to
// read (OpenMA).
constexpr float kNoChannel = 0.0f;

} // namespace

std::string_view inputActionName(int action) {
    if (action < 0 || action >= input_action::Count)
        return {};
    return kActionNames[static_cast<std::size_t>(action)];
}

// MA 0x00236670 StaticInit_InputActionNames
void constructInputActionNames() {}

const float* bindInputChannel(int channel, int device) {
    if (const input::InputLayer* layer = World::inputLayer()) {
        if (const input::ChannelState* state = layer->channels().get(channel, device))
            return &state->value;
    }
    return &kNoChannel;
}

// --- InputAction ---------------------------------------------------------------------------

// MA 0x00192a90 InputAction::CombineSum
X87 InputAction::combineSum(const Inputs& inputs) {
    X87 sum = 0.0;
    for (const float* v : inputs)
        sum += static_cast<X87>(*v);
    return sum;
}

// MA 0x00192ac0 InputAction::CombineMaxAbs
X87 InputAction::combineMaxAbs(const Inputs& inputs) {
    float best = 0.0f;
    for (const float* v : inputs) {
        const float value = *v;
        const auto magnitude = static_cast<float>(math::abs(value));
        if (math::abs(best) < static_cast<X87>(magnitude))
            best = value;
    }
    return best;
}

// MA 0x00192b30 InputAction::CombineMinAbs
X87 InputAction::combineMinAbs(const Inputs& inputs) {
    float best = 2.0f;
    if (inputs.empty())
        return 0.0;
    for (const float* v : inputs) {
        const float value = *v;
        const auto magnitude = static_cast<float>(math::abs(value));
        if (static_cast<X87>(magnitude) < math::abs(best))
            best = value;
    }
    if (best != 2.0f)
        return best;
    return 0.0;
}

// MA 0x00192bc0 InputAction::CombineFirstNonZero
X87 InputAction::combineFirstNonZero(const Inputs& inputs) {
    for (const float* v : inputs) {
        if (static_cast<X87>(*v) != 0.0)
            return *v;
    }
    return 0.0;
}

// MA 0x00192c00 InputAction::Combine
X87 InputAction::combine(const Inputs& inputs, std::uint32_t flags) {
    switch (flags & flag::CombineMask) {
    case flag::CombineMaxAbs:
        return combineMaxAbs(inputs);
    case flag::CombineMinAbs:
        return combineMinAbs(inputs);
    case flag::CombineFirstNonZero:
        return combineFirstNonZero(inputs);
    case flag::CombineSum:
        return combineSum(inputs);
    default:
        return 0.0;
    }
}

// --- ControlMap -----------------------------------------------------------------------------

// MA 0x00193180 ControlMap::ControlMap
ControlMap::ControlMap() = default;

// MA 0x00193060 ControlMap::~ControlMap
ControlMap::~ControlMap() = default;

// MA 0x00193e00 ControlMap::Init
void ControlMap::init(int device, bool secondProfile) {
    m_device = device;
    setup(secondProfile);
}

// MA 0x00193db0 ControlMap::Setup
void ControlMap::setup(bool secondProfile) {
    const int profile = secondProfile ? 1 : 0;
    m_stickScheme = static_cast<std::int32_t>(profiles::slot(profile).thumbstickLayout());
    m_buttonScheme = static_cast<std::int32_t>(profiles::slot(profile).buttonLayout());
    clearBindings();
    bindWhiteBlack();
    bindThumbsticks();
    bindButtons();
}

// MA 0x00193080 ControlMap::ClearBindings
void ControlMap::clearBindings() {
    for (int i = 0; i < kActionCount; ++i) {
        InputAction& a = m_actions[static_cast<std::size_t>(i)];
        a.inputs.clear();
        a.required.clear();
        a.excluded.clear();
        a.flags = flag::Cleared;
        a.event.id = i;
        a.event.update(1.0f, 0);
        a.event.update(0.0f, 0);
        a.event.update(0.0f, 0);
        a.event.update(0.0f, 0);
    }
}

void ControlMap::bind(int action, int channel) {
    m_actions[static_cast<std::size_t>(action)].inputs.push_back(bindInputChannel(channel, m_device));
}

void ControlMap::markBound(int action) {
    m_actions[static_cast<std::size_t>(action)].flags |= flag::BindingBits;
}

// MA 0x001931b0 ControlMap::BindWhiteBlack
void ControlMap::bindWhiteBlack() {
    bind(input_action::White, input::kChWhite);
    markBound(input_action::White);
    bind(input_action::Black, input::kChBlack);
    markBound(input_action::Black);
}

// MA 0x00193270 ControlMap::BindThumbsticks
void ControlMap::bindThumbsticks() {
    using namespace input_action;
    if (m_stickScheme == 0 || m_stickScheme != 1) {
        bind(Throttle, input::kChLeftY);
        bind(Lateral, input::kChLeftX);
        bind(LookPitch, input::kChRightY);
        bind(Twist, input::kChRightX);
    } else {
        bind(Throttle, input::kChRightY);
        bind(Lateral, input::kChRightX);
        bind(LookPitch, input::kChLeftY);
        bind(Twist, input::kChLeftX);
    }
    markBound(Throttle);
    markBound(Lateral);
    markBound(LookPitch);
    markBound(Twist);
}

// MA 0x00193510 ControlMap::BindButtons (the jump table MA 0x00193d94).
void ControlMap::bindButtons() {
    using namespace input_action;
    switch (m_buttonScheme) {
    default: // 0 "A Default", and any value outside 1-5
        bind(JumpJets, input::kChLeftThumb);
        bind(CycleWeapon, input::kChLeftTrigger);
        bind(SelectEnergy, input::kChX);
        bind(SelectBallistic, input::kChY);
        bind(SelectMissile, input::kChB);
        bind(FireSelected, input::kChRightTrigger);
        bind(FireSelected, input::kChA);
        bind(FireDefensive, input::kChRightThumb);
        bind(Special, input::kChRightThumb);
        break;
    case 1: // "B Alternate"
        bind(JumpJets, input::kChLeftThumb);
        bind(CycleWeapon, input::kChRightThumb);
        bind(SelectEnergy, input::kChX);
        bind(SelectBallistic, input::kChY);
        bind(SelectMissile, input::kChB);
        bind(FireSelected, input::kChRightTrigger);
        bind(FireSelected, input::kChA);
        bind(FireDefensive, input::kChLeftTrigger);
        bind(Special, input::kChLeftTrigger);
        break;
    case 2: // "C whacky"
        bind(JumpJets, input::kChLeftTrigger);
        bind(CycleWeapon, input::kChRightThumb);
        bind(SelectEnergy, input::kChX);
        bind(SelectBallistic, input::kChY);
        bind(SelectMissile, input::kChB);
        bind(FireSelected, input::kChRightTrigger);
        bind(FireDefensive, input::kChA);
        bind(Special, input::kChA);
        break;
    case 3: // not reachable from the menu
        bind(JumpJets, input::kChRightThumb);
        bind(CycleWeapon, input::kChLeftTrigger);
        bind(SelectEnergy, input::kChX);
        bind(SelectBallistic, input::kChY);
        bind(SelectMissile, input::kChB);
        bind(FireSelected, input::kChRightTrigger);
        bind(FireSelected, input::kChA);
        bind(FireDefensive, input::kChLeftThumb);
        bind(Special, input::kChLeftThumb);
        break;
    case 4: // not reachable from the menu; nothing cycles the weapons
        bind(JumpJets, input::kChRightThumb);
        bind(SelectEnergy, input::kChX);
        bind(SelectBallistic, input::kChY);
        bind(SelectMissile, input::kChB);
        bind(FireSelected, input::kChRightTrigger);
        bind(FireSelected, input::kChA);
        bind(FireDefensive, input::kChLeftTrigger);
        bind(Special, input::kChLeftTrigger);
        break;
    case 5: // not reachable from the menu; nothing cycles the weapons
        bind(JumpJets, input::kChLeftTrigger);
        bind(SelectEnergy, input::kChX);
        bind(SelectBallistic, input::kChY);
        bind(SelectMissile, input::kChB);
        bind(FireSelected, input::kChRightTrigger);
        bind(FireDefensive, input::kChA);
        bind(Special, input::kChA);
        break;
    }
    // Every layout marks the same eight actions, bound or not.
    markBound(CycleWeapon);
    markBound(JumpJets);
    markBound(SelectEnergy);
    markBound(SelectBallistic);
    markBound(FireSelected);
    markBound(SelectMissile);
    markBound(FireDefensive);
    markBound(Special);
}

// MA 0x00192c80 ControlMap::ModifiersSatisfied
bool ControlMap::modifiersSatisfied(int i) const {
    const InputAction& a = m_actions[static_cast<std::size_t>(i)];
    bool satisfied = true;
    if (!a.required.empty() && InputAction::combine(a.required, flag::CombineMaxAbs) == 0.0)
        satisfied = false;
    if (!a.excluded.empty() && InputAction::combine(a.excluded, flag::CombineMaxAbs) != 0.0)
        return false;
    return satisfied;
}

// MA 0x00192d00 ControlMap::EvaluateAction
void ControlMap::evaluateAction(int i, bool shift) {
    InputAction& a = m_actions[static_cast<std::size_t>(i)];
    const std::uint32_t now = engine::gameTimer().gameTimeMs();
    if (a.inputs.empty() || !modifiersSatisfied(i)) {
        a.event.update(0.0f, now);
        a.flags &= ~flag::Active;
    } else {
        a.event.update(static_cast<float>(InputAction::combine(a.inputs, a.flags)), now);
        a.flags |= flag::Active;
    }
    if (shift ? (a.flags & flag::SuppressWithShift) != 0 : (a.flags & flag::SuppressWithoutShift) != 0)
        a.flags &= ~flag::Active;
}

// MA 0x00192da0 ControlMap::EvaluateAll
void ControlMap::evaluateAll() {
    bool shift = false;
    for (int i = 0; i < kActionCount; ++i) {
        evaluateAction(i, shift);
        if (i == input_action::AltMode && m_actions[input_action::AltMode].event.value != 0.0f)
            shift = true;
    }
}

// MA 0x00192a60 ControlMap::GetActionEvent
bool ControlMap::getActionEvent(int i, InputEvent& out) const {
    const InputAction& a = m_actions[static_cast<std::size_t>(i)];
    out = a.event;
    return (a.flags & flag::Active) != 0;
}

} // namespace ma::game
