#pragma once

// The controller monitor (0x1c bytes, constructor MA 0x000c3a90, the
// singleton 0x00383900 that MAGoGuiDispatch::GetControllerMonitor, MA
// 0x00086350 in unit G32, makes; frontend map 3.4): what a screen shows
// while a controller it needs is unplugged. MAGoGuiDispatch's
// HandleControllerRemoved (MA 0x000868d0, G32) loads
// "menus\pause\p_ControllerRemoved.ggf", attaches it here, and dismisses it
// once update() answers that every controller is back.
//
// Attaching walks the form: the text component with tab id 2 gets the
// message (text 0x7d64, or 0x7d65 in a multiplayer game or for a network
// screen) with the lost port's number; tab id 1 is kept; the component with
// tab id 3 is shown only for a local game; for a network screen the colour
// overlay with tab id 4 gets its own colour at full alpha.
//
// Two checks exist. A local game watches the local players' input devices
// (a pad counts as back once START is released on it, in single player);
// a network screen (MANetDispatch's CheckControllers, unit G38, sets the
// global 0x0038495d) watches the active ports (0x0034e19c).
//
// The functions were named MAComponent::Helper_* and Controllers::* before.

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace ma::engine {
class DBNode;
class GoGuiComponent;
class GoGuiForm;
} // namespace ma::engine

namespace ma::game {

class MAComponentDebugText;

// OpenMA: the C runtime's swprintf (MA 0x001d10ba, replaced) for a format
// taking one int, as the message needs: "%%", and %d, %i, %u, %x, %X with the
// flags '-', '0', '+', ' ' and a width; any other conversion, and any after
// the first, is copied as it is.
std::u16string formatWithInt(std::u16string_view format, std::int32_t value);

class ControllerMonitor {
public:
    // The text ids of the message (a printf format taking the port).
    static constexpr std::uint32_t kTextLocal = 0x7d64;
    static constexpr std::uint32_t kTextNetwork = 0x7d65;
    // The tab ids the form's components have.
    static constexpr std::uint32_t kTabPrompt = 1;
    static constexpr std::uint32_t kTabMessage = 2;
    static constexpr std::uint32_t kTabLocalOnly = 3;
    static constexpr std::uint32_t kTabOverlay = 4;
    // The input channel the single-player check reads (START).
    static constexpr int kStartChannel = 4;

    // MA 0x000c3a90 (named MAComponent::Helper_c3a90; OpenMA:
    // ControllerMonitor::ControllerMonitor): no form, no components, port 0;
    // it becomes the singleton. The connected flags are left unset (OpenMA:
    // false; attach sets them before they are read).
    ControllerMonitor();
    ~ControllerMonitor();
    ControllerMonitor(const ControllerMonitor&) = delete;
    ControllerMonitor& operator=(const ControllerMonitor&) = delete;

    // The singleton (0x00383900), the last one constructed (null after its
    // destruction).
    static ControllerMonitor* instance();

    // The byte 0x0038495d: the controller loss was found by a network
    // screen's check of the active ports (1, MA 0x000961b0
    // MANetDispatch::CheckControllers, unit G38) rather than by a local
    // player's (0, MA 0x000862b0 MAGoGuiDispatch::CheckControllers, unit
    // G32). Those units set it here.
    static bool networkCheck();
    static void setNetworkCheck(bool on);

    // MA 0x000c39f0 (named MAComponent::Helper_c39f0): a form is attached.
    bool hasForm() const { return m_form != nullptr; }
    // MA 0x000119d0 (an /OPT:ICF "+0x00 = 0" filed with unit G01): the form
    // forgotten (MAGoGuiDispatch, unit G32, calls it).
    void clearForm() { m_form = nullptr; }
    // MA 0x000c3d20 (named MAComponent::Helper_c3d20; OpenMA: Attach): the
    // form kept; for a network check every port counts as connected and the
    // active ports are checked; the lost port found; then, when the form
    // has a root with a child, that child visited and the rest of the tree
    // walked (walk() on its sibling, then on its child).
    void attach(engine::GoGuiForm* form);
    // MA 0x000c3cb0 (named MAComponent::Helper_c3cb0; OpenMA: Update): the
    // lost port found again, the message rewritten, then the check (the
    // active ports for a network check, else the local players'): whether
    // every controller is connected.
    bool update();

    // MA 0x000c3a00 (named MAComponent::Helper_c3a00; OpenMA:
    // FindLostPort): the port (+0xc) 0, then: for a local check the input
    // device of the first local player whose controller is not connected;
    // for a network check the first port (1-4) not connected.
    void findLostPort();
    // MA 0x000c3ab0 Controllers::CheckActivePorts: for each active port,
    // its connected flag from Input::IsDeviceConnected; true when every
    // active port is connected.
    bool checkActivePorts();
    // MA 0x000c3b70 Controllers::CheckLocalPlayers: for each local player,
    // false (and marked unplugged) when its device is not connected; else,
    // in single player without START released on that device this frame,
    // its connected flag as it is; otherwise marked plugged in. True when
    // all are.
    bool checkLocalPlayers();
    // MA 0x000c3b00 (named MAComponent::Helper_c3b00; OpenMA: UpdateText):
    // the message (kTextLocal, or kTextNetwork in a multiplayer game or for
    // a network check) formatted with the port, into the text component.
    // OpenMA: nothing without one (the original writes through it).
    void updateText();
    // MA 0x000c3c00 (named MAComponent::Helper_c3c00; OpenMA: Visit): one
    // component of the form (see the header comment).
    void visit(engine::GoGuiComponent* component);
    // MA 0x000c3cf0 (named MAComponent::Helper_c3cf0; OpenMA: Walk): from
    // `node` down its child chain, each node visited, then walk() on its
    // sibling.
    void walk(engine::DBNode* node);

    engine::GoGuiForm* form() const { return m_form; }
    engine::GoGuiComponent* prompt() const { return m_prompt; }
    MAComponentDebugText* message() const { return m_message; }
    std::uint32_t port() const { return m_port; }
    bool portConnected(int index) const { return m_connected[static_cast<std::size_t>(index)]; }

private:
    engine::GoGuiForm* m_form = nullptr;        // +0x00
    engine::GoGuiComponent* m_prompt = nullptr; // +0x04, the text with tab id 1
    MAComponentDebugText* m_message = nullptr;  // +0x08, the text with tab id 2
    std::uint32_t m_port = 0;                   // +0x0c, the lost port (1-based) or device
    std::array<bool, 4> m_connected{};          // +0x18, the active ports' connected flags
};

} // namespace ma::game
