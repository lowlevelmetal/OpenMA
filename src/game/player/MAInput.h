#pragma once

// MAInput, "Gamepad (user control)" (MoeClassInfo 0x0034cdbc, 0x8f4 bytes,
// primary vtable 0x00307a00 with 24 slots, property interface 0x003079f4 at
// +0x20, message receiver 0x003079ec at +0x24; unit G03, local/re/maps/
// input.md 4.1): the child of an MAPlayer that reads one pad. Activated, it
// takes the player's port and sets up its control map from the player's
// profile; every frame (its Update) it evaluates the actions and posts one
// MAInputMsg per active action, then the end-of-frame marker, to the player.
// A camera-only pad ("CameraController") uses device 4 and posts nothing.
//
// Slots kept: 0, 5, 6, 12, 13, 15 and 19 MoeEntity's; 8 MA 0x00011b30 and
// 10 MA 0x00124670 (no-ops), 11 MA 0x00011690 (true), 21-23 MAEntity's;
// the receiver's slot 0 MA 0x0006d990 (MoeEntity's HandleMessage). Slots
// 16-18 (MA 0x00142300 DeclareAttributes: "Input", "Camera Controller";
// 0x001426b0, 0x00142700) are the editor's.

#include "game/entity/MAEntity.h"
#include "game/player/ControlMap.h"

#include <cstdint>
#include <memory>

namespace ma::game {

class MAInput : public MAEntity {
public:
    // MA 0x001424f0 MAInput::MAInput: device 0, not camera-only, connected,
    // the control map's constructor, both bindings on channel 0 (D-pad up)
    // of device 0; MoeEntity's flag 0x8 set.
    MAInput();
    // MA 0x00142800 MAInput::Create (0x8f4 bytes from "Moe\MoeEntity").
    static std::unique_ptr<engine::MoeEntity> create();

    // --- primary vtable 0x00307a00 ------------------------------------------
    // slot 1 (+0x04) MA 0x001428b0 MAInput::ScalarDeletingDtor, MA 0x00142590
    // MAInput::~MAInput (the control map, then MAEntity's).
    ~MAInput() override;
    // slot 2 (+0x08) MA 0x001429a0 MAInput::Validate: MAEntity's, then "MAInput
    // must have a parent" and "MAInput parent must be a player".
    bool validate(void* context, std::string& error) override;
    // slot 3 (+0x0c) MA 0x001422c0: a parent, which is an MAPlayer unless the
    // pad is camera-only.
    bool isValidParent(engine::MoeEntity* parent) override;
    // slot 4 (+0x10) MA 0x001423a0: "Gamepad (user control)".
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x00142740 MAInput::Tick: a connected pad that is
    // gone marks the input disconnected (a camera-only one stops there).
    // Under an MAPlayer, a pad not camera-only on device 0 with two or more
    // local players takes the player's port, then the actions are sent.
    void update(std::uint32_t dtMs) override;
    // slot 9 (+0x24) MA 0x00142600 MAInput::Activate: MAEntity's; the two
    // bindings become Back on device 0 and Y on device 4; under an MAPlayer
    // the player's input is marked active, the device is its port + 1 (4
    // for a camera-only pad) and the control map is set up from the first
    // local player's profile or the second's.
    bool activate() override;
    // slot 14 (+0x38) MA 0x001424b0 MAInput::CopyFrom: the device, then
    // MAEntity's (MA 0x00103380).
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x001422b0 MAInput::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // --- property interface (+0x20, vtable 0x003079f4) -----------------------
    // slot 0 MA 0x001428d0 MAInput::SaveProperties: CameraController (int32)
    // only; MAEntity's keys are not written.
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x00142a30 MAInput::LoadProperties: CameraController (int32,
    // 0 by default) only.
    bool loadProperties(const moe::PropertyBag& bag) override;

    // --- non-virtual -------------------------------------------------------------
    // MA 0x00142360 MAInput::IsConnected: a connected pad that is not
    // camera-only is asked again (Input::IsDeviceConnected) and marked
    // disconnected when gone; answers the connected byte.
    bool isConnected();
    // MA 0x001423b0 MAInput::SendActions(player): the control map evaluated;
    // one MAInputMsg (to the player's receiver, from this one, with the
    // device) per active action, then one more with the last event fetched
    // (action 30's) renumbered 31.
    void sendActions(engine::MoeEntity* player);

    std::int32_t device() const { return m_device; }
    void setDevice(std::int32_t device) { m_device = device; }
    bool cameraOnly() const { return m_cameraOnly; }
    void setCameraOnly(bool on) { m_cameraOnly = on; }
    bool connected() const { return m_connected; }
    void setConnected(bool on) { m_connected = on; }
    ControlMap& controlMap() { return m_controlMap; }
    const ControlMap& controlMap() const { return m_controlMap; }

private:
    std::int32_t m_device = 0; // +0x98 1-4
    bool m_cameraOnly = false; // +0x9c CameraController
    bool m_connected = true;   // +0x9d
    ControlMap m_controlMap;   // +0xa0
    const float* m_bindingA;   // +0x8ec (Back on device 0 once active; no reader found)
    const float* m_bindingB;   // +0x8f0 (Y on device 4 once active; no reader found)
};

// The entity as an MAInput: null when it is none (a stand-in included).
MAInput* asMAInput(engine::MoeEntity* entity);

} // namespace ma::game
