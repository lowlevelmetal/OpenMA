#pragma once

// The original's pad driver (mgCore's Xbox layer, 0x27830-0x27a10;
// docs/parity/input.md): the four ports' handles, the last
// XInputGetState report of each, the rumble feedback block, and the
// translation of a report into the channel table. XAPI itself is replaced:
// the reports come from OpenMA's virtual controllers (a PortStates array
// the owner keeps up to date), and the motor speeds a rumble request sets
// are read back by the owner and sent to the SDL pads behind the port.

#include "input/XInputState.h"

#include <array>
#include <cstdint>

namespace ma::input {

class ChannelTable;

// XboxPad::TranslateToChannels's constants (0x33d908, 0x2e97f4, 0x2e97f0,
// 0x33d90c) and XboxPad::SetRumble's (0x2e97f8).
inline constexpr float kAnalogThreshold = 32.0f;
inline constexpr float kAnalogScale = 0.003921569f; // 1/255
inline constexpr float kStickScale = 3.051851e-05f; // 1/32767
inline constexpr float kStickDeadZone = 0.3f;
inline constexpr float kMotorScale = 65535.0f;

// The analog-button rule of XboxPad::TranslateToChannels: 0 below 32,
// byte/255 from 32 up (no rescale, so the channel jumps from 0 to 0.1255).
float analogButtonValue(std::uint8_t raw);
// Its stick rule, per axis (a square dead zone): raw/32767; 0 within 0.3
// (inclusive), else rescaled to (v -/+ 0.3)/(1 - 0.3).
float stickValue(std::int16_t raw);

class XboxPad {
public:
    // Where XInputGetState's reports come from (OpenMA's virtual
    // controllers). Not owned; null reads as four empty ports.
    void setSource(const PortStates* ports) { m_source = ports; }

    // MA 0x00027a10 XboxPad::Update: Init once, then PollDevices and
    // TranslateToChannels.
    void update(ChannelTable& table);
    // MA 0x00027910 XboxPad::Init: clears the four port blocks and opens
    // every port that has a controller. Returns true, as the original does.
    bool init();
    // MA 0x00027980 XboxPad::PollDevices: the insertions and removals since
    // the last call, closing and opening ports (removal first), then the
    // report of every open port.
    void pollDevices();
    // MA 0x000276c0 XboxPad::TranslateToChannels: every open port p writes
    // device p+1: the 8 digital buttons, the 8 analog buttons, the 4 axes.
    void translateToChannels(ChannelTable& table) const;
    // MA 0x000278f0 XboxPad::IsConnected.
    bool isConnected(int port) const;
    // MA 0x00027830 XboxPad::SetRumble: each motor's speed is
    // ftol(min(x, 1) x 65535) when x >= 0 (a negative x keeps that motor).
    // Nothing is sent to a closed port or while the port's last request is
    // pending. True when the request went out.
    bool setRumble(float left, float right, int port);

    // XGetDeviceChanges's masks from the last poll (Input::GetDeviceChanges
    // 0x0001c400 returns them).
    std::uint32_t insertedMask() const { return m_inserted; }
    std::uint32_t removedMask() const { return m_removed; }

    // The port's last report (XINPUT_STATE.Gamepad, +0x08 of its block).
    const XInputGamepad& state(int port) const;
    // OpenMA (frame rate): how many polls have read the source, so that its
    // owner can tell whether a game frame read the reports it left.
    std::uint64_t polls() const { return m_polls; }
    struct Motors {
        std::uint16_t left = 0;
        std::uint16_t right = 0;
        bool operator==(const Motors&) const = default;
    };
    // The feedback block's motor speeds (+0x5c / +0x5e): what the last
    // request set, kept while the port is closed.
    Motors requested(int port) const;
    // What the controller's motors run at: the last request sent to it
    // since it was plugged in, nothing while the port is closed. OpenMA
    // sends this to the SDL pads behind the port.
    Motors motors(int port) const;
    // Whether a request is in flight (dwStatus == ERROR_IO_PENDING).
    bool rumblePending(int port) const;
    // OpenMA: the requests in flight complete (XInputSetState finishing
    // its USB transfer, inferred to take a few milliseconds). The poll and
    // each entry into the rumble mixer (Rumble.h) call it, so of the
    // requests one call of the mixer makes to a port only the first goes
    // out, while requests from separate calls all do.
    void completeRequests();

private:
    struct Port {
        bool open = false; // the XInputOpen handle is non-zero
        XInputGamepad state;
        Motors feedback;      // the XINPUT_FEEDBACK block's speeds
        Motors actual;        // OpenMA: the motors of the controller in the port
        bool pending = false; // dwStatus == ERROR_IO_PENDING
    };
    XInputPort source(int port) const;

    const PortStates* m_source = nullptr;
    std::array<Port, kPortCount> m_ports{};
    std::array<bool, kPortCount> m_seen{}; // what the last init/poll saw plugged in
    std::uint32_t m_inserted = 0;          // 0x366d44
    std::uint32_t m_removed = 0;           // 0x366d40
    bool m_initialised = false;            // 0x366ecc bit 0
    std::uint64_t m_polls = 0;             // OpenMA: polls()
};

} // namespace ma::input
