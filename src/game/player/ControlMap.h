#pragma once

// The logical actions (unit G03, local/re/maps/input.md 3.2-3.3): a
// ControlMap (0x84c bytes, embedded in MAInput at +0xa0) turns the channel
// table of one pad into 31 actions. Each InputAction (0x44 bytes) lists the
// channels it reads, combines their values into one, and keeps the result in
// an InputEvent; the active bit says whether MAInput sends the event this
// frame. The bindings come from the player profile's thumbstick and button
// layouts.
//
// A binding is a pointer to a channel's value in the input layer's snapshot
// (MA 0x0001c460 InputBinding::Bind, owned by the input module), which every
// reader holds for as long as the table lives.

#include "core/X87.h"
#include "game/player/InputEvent.h"

#include <array>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace ma::game {

// The flag word of an InputAction (+0x24).
namespace input_action_flag {
// The low nibble chooses how several inputs combine (MA 0x00192c00).
inline constexpr std::uint32_t CombineMaxAbs = 0x1;
inline constexpr std::uint32_t CombineMinAbs = 0x2;
inline constexpr std::uint32_t CombineFirstNonZero = 0x4;
inline constexpr std::uint32_t CombineSum = 0x8;
inline constexpr std::uint32_t CombineMask = 0xf;
// 0x10 and 0x100 are set by ClearBindings; no reader found.
inline constexpr std::uint32_t Flag10 = 0x10;
inline constexpr std::uint32_t Flag100 = 0x100;
// Inactive while the shift action (1) is zero, or while it is non-zero.
inline constexpr std::uint32_t SuppressWithoutShift = 0x1000;
inline constexpr std::uint32_t SuppressWithShift = 0x2000;
// Set on every bound action with 0x2000; no reader found.
inline constexpr std::uint32_t Bound = 0x8000;
// The action produced an event this frame (byte +0x26 bit 0).
inline constexpr std::uint32_t Active = 0x10000;
// What ClearBindings sets, and what every binding adds.
inline constexpr std::uint32_t Cleared = 0x111;
inline constexpr std::uint32_t BindingBits = SuppressWithShift | Bound;
} // namespace input_action_flag

// The action ids with a known meaning (input.md 3.4; the names of the static
// table MA 0x00236670 are in inputActionName()).
namespace input_action {
inline constexpr int AltMode = 1;          // "[Debug]": the shift action
inline constexpr int JumpJets = 3;         // "[Jumpjets]"
inline constexpr int Throttle = 4;         // "[ForwardBack1]"
inline constexpr int LookPitch = 5;        // "[ForwardBack2]"
inline constexpr int Lateral = 8;          // "[LeftRight1]"
inline constexpr int Twist = 9;            // "[LeftRight2]"
inline constexpr int Special = 12;         // "[Activate Defense]"
inline constexpr int CycleWeapon = 13;     // "[Cycle Weapon Forward]"
inline constexpr int SelectEnergy = 15;    // "[Weapon1]"
inline constexpr int SelectBallistic = 16; // "[Weapon2]"
inline constexpr int SelectMissile = 17;   // "[Weapon3]"
inline constexpr int FireDefensive = 18;   // "[Weapon4]"
inline constexpr int FireSelected = 20;    // "[Fire Selected Weapon]"
inline constexpr int CycleCamera = 22;     // "[Toggle Camera Adjust Mode]"
inline constexpr int HeadingReset = 25;    // "[Left1]"
inline constexpr int HeadingLeft = 26;     // "[Right1]"
inline constexpr int HeadingRight = 27;    // "[Toggle AI Player]"
inline constexpr int ToggleSteer = 28;     // "[Score Board]"
inline constexpr int White = 29;           // "[Team Chat]"
inline constexpr int Black = 30;           // (the empty name)
inline constexpr int EndOfFrame = 31;      // the marker MAInput sends after the actions
inline constexpr int Count = 31;
} // namespace input_action

// MA 0x00236670 StaticInit_InputActionNames (static-initialiser slot 300):
// thirty bracketed names and one empty string, the table the action ids
// index. Nothing in the executable reads the table (only its destructor,
// MA 0x002382c0, touches it); the port keeps it for tools and tests.
std::string_view inputActionName(int action);
// The static initialiser: (re)builds the table (a no-op for the port's
// constant table; registered in its slot by unit G03's registration).
void constructInputActionNames();

struct InputAction {
    using Inputs = std::vector<const float*>;

    // MA 0x00192f90 InputAction::InputAction: the three lists empty, flags 0,
    // the event's constructor. MA 0x00192ff0 InputAction::~InputAction frees
    // the lists.
    Inputs inputs;           // +0x00 the channels the action reads
    Inputs required;         // +0x0c all must be non-zero (empty in retail)
    Inputs excluded;         // +0x18 all must be zero (empty in retail)
    std::uint32_t flags = 0; // +0x24 input_action_flag
    InputEvent event;        // +0x28

    // MA 0x00192a90 InputAction::CombineSum: the sum from 0, in order.
    static X87 combineSum(const Inputs& inputs);
    // MA 0x00192ac0 InputAction::CombineMaxAbs: the value with the largest
    // magnitude (the first of equals), 0 for none.
    static X87 combineMaxAbs(const Inputs& inputs);
    // MA 0x00192b30 InputAction::CombineMinAbs: the value with the smallest
    // magnitude (the first of equals), starting from the sentinel 2.0; 0 for
    // none or when the sentinel stayed.
    static X87 combineMinAbs(const Inputs& inputs);
    // MA 0x00192bc0 InputAction::CombineFirstNonZero
    static X87 combineFirstNonZero(const Inputs& inputs);
    // MA 0x00192c00 InputAction::Combine(inputs, flags): by the low nibble
    // (1, 2, 4, 8); 0 for any other value.
    static X87 combine(const Inputs& inputs, std::uint32_t flags);
};

class ControlMap {
public:
    static constexpr int kActionCount = input_action::Count;

    // MA 0x00193180 ControlMap::ControlMap: the layouts 0, the byte +0x0c
    // 0, the actions constructed. (The device, +0x00, is left as it was in
    // the original; the port starts it at 0.)
    ControlMap();
    // MA 0x00193060 ControlMap::~ControlMap (the actions destroyed).
    ~ControlMap();
    ControlMap(const ControlMap&) = delete;
    ControlMap& operator=(const ControlMap&) = delete;

    // MA 0x00193e00 ControlMap::Init(device, secondProfile): the device,
    // then Setup.
    void init(int device, bool secondProfile);
    // MA 0x00193db0 ControlMap::Setup(secondProfile): the thumbstick and
    // button layouts of profile 1 (0x386380/0x386384) or 2 (0x384b10/
    // 0x384b14), then ClearBindings, BindWhiteBlack, BindThumbsticks and
    // BindButtons.
    void setup(bool secondProfile);
    // MA 0x00193080 ControlMap::ClearBindings: every action's lists emptied,
    // flags 0x111, the event's id its index, and the event primed with
    // Update(1, 0) then three Update(0, 0).
    void clearBindings();
    // MA 0x001931b0 ControlMap::BindWhiteBlack: action 29 reads White,
    // action 30 Black, in every layout.
    void bindWhiteBlack();
    // MA 0x00193270 ControlMap::BindThumbsticks: the default layout (any
    // value but 1) gives the left stick's Y to the throttle (4) and X to the
    // lateral (8), the right stick's Y to the look pitch (5) and X to the
    // twist (9); layout 1 (southpaw) swaps the sticks.
    void bindThumbsticks();
    // MA 0x00193510 ControlMap::BindButtons: the six button layouts of
    // input.md 3.3 (values outside 1-5 use layout 0; the menu offers 0-2).
    void bindButtons();

    // MA 0x00192da0 ControlMap::EvaluateAll: actions 0-30 in order; the
    // shift state becomes true after action 1 when its value is non-zero.
    void evaluateAll();
    // MA 0x00192d00 ControlMap::EvaluateAction(i, shift): without inputs or
    // with its modifiers unsatisfied the event is updated with 0 and the
    // action inactive; otherwise with the combined value and active. Then
    // 0x1000 (without shift) or 0x2000 (with shift) makes it inactive. The
    // time is the game's in milliseconds (0x00364608).
    void evaluateAction(int i, bool shift);
    // MA 0x00192c80 ControlMap::ModifiersSatisfied(i): the required inputs'
    // largest magnitude is non-zero (or there are none) and the excluded
    // inputs' is zero (or there are none).
    bool modifiersSatisfied(int i) const;
    // MA 0x00192a60 ControlMap::GetActionEvent(i, out): copies the event and
    // answers the active bit.
    bool getActionEvent(int i, InputEvent& out) const;

    int device() const { return m_device; }
    int stickScheme() const { return m_stickScheme; }
    int buttonScheme() const { return m_buttonScheme; }
    std::uint8_t byteC() const { return m_byteC; }
    // The layouts Setup copies from the profile (+0x04, +0x08), set
    // directly (OpenMA: for tools and tests; the bindings follow on the next
    // Bind* calls).
    void setSchemes(int stickScheme, int buttonScheme) {
        m_stickScheme = stickScheme;
        m_buttonScheme = buttonScheme;
    }
    const InputAction& action(int i) const { return m_actions[static_cast<std::size_t>(i)]; }
    InputAction& action(int i) { return m_actions[static_cast<std::size_t>(i)]; }

private:
    // InputBinding::Bind(channel, device) for this map's device (MA
    // 0x0001c460), appended to the action's inputs (MA 0x00193140
    // InputChannelVector::PushBack and its reallocation MA 0x00192df0, a
    // std::vector here).
    void bind(int action, int channel);
    void markBound(int action);

    std::int32_t m_device = 0;                         // +0x00 1-4 (0 = any pad)
    std::int32_t m_stickScheme = 0;                    // +0x04
    std::int32_t m_buttonScheme = 0;                   // +0x08
    std::uint8_t m_byteC = 0;                          // +0x0c (0; no reader found)
    std::array<InputAction, kActionCount> m_actions{}; // +0x10
};

// MA 0x0001c460 InputBinding::Bind(channel, device), the lookup the input
// module owns: the value of the snapshot entry the input layer (World's,
// set by the app) keeps for the channel. OpenMA: without an input layer, or
// for a channel or device out of range, a value that stays 0.
const float* bindInputChannel(int channel, int device);

} // namespace ma::game
