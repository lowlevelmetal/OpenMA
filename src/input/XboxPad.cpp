#include "input/XboxPad.h"

#include "input/Channels.h"
#include "input/Ftol.h"

#include <cmath>

namespace ma::input {
namespace {

bool validPort(int port) {
    return port >= 0 && port < kPortCount;
}

} // namespace

float analogButtonValue(std::uint8_t raw) {
    // MA 0x000276c0 XboxPad::TranslateToChannels: the byte is compared with
    // 32.0f and multiplied by the float 1/255; the x87 product of a byte and
    // a float is exact, so one float multiplication rounds it the same way.
    const float b = static_cast<float>(raw);
    if (b < kAnalogThreshold)
        return 0.0f;
    return b * kAnalogScale;
}

float stickValue(std::int16_t raw) {
    // MA 0x000276c0 XboxPad::TranslateToChannels. The scaled value is
    // stored as a float (exact product, one rounding); |v| <= 0.3f reads as
    // 0. The rescale runs on the x87 stack at 53 bits, (v - 0.3f) or
    // (0.3f + v) over (1.0f - 0.3f), and is rounded to float when stored,
    // so it is computed in double here.
    const float v = static_cast<float>(raw) * kStickScale;
    if (std::fabs(v) <= kStickDeadZone)
        return 0.0f;
    const double dz = static_cast<double>(kStickDeadZone);
    const double num = v <= 0.0f ? dz + static_cast<double>(v) : static_cast<double>(v) - dz;
    return static_cast<float>(num / (1.0 - dz));
}

XInputPort XboxPad::source(int port) const {
    if (!m_source || !validPort(port))
        return {};
    return (*m_source)[static_cast<std::size_t>(port)];
}

void XboxPad::update(ChannelTable& table) {
    // MA 0x00027a10 XboxPad::Update.
    if (!m_initialised) {
        m_initialised = true;
        init();
    }
    pollDevices();
    translateToChannels(table);
}

bool XboxPad::init() {
    // MA 0x00027910 XboxPad::Init: XInitDevices, XGetDevices, then each
    // port's 0x60-byte block zeroed and the plugged-in ports opened.
    for (int p = 0; p < kPortCount; ++p) {
        const auto i = static_cast<std::size_t>(p);
        m_ports[i] = Port{};
        m_seen[i] = source(p).connected;
        if (m_seen[i])
            m_ports[i].open = true;
    }
    m_inserted = 0;
    m_removed = 0;
    return true;
}

void XboxPad::completeRequests() {
    // OpenMA: a rumble request is in flight from XInputSetState until the
    // controller's next output report, a few milliseconds: longer than the
    // microseconds between two requests of one Rumble::Update, shorter than
    // a frame or the work between two calls into the mixer (inferred).
    for (Port& port : m_ports)
        port.pending = false;
}

void XboxPad::pollDevices() {
    // A request made last frame has completed by now (completeRequests).
    completeRequests();

    // MA 0x00027980 XboxPad::PollDevices. XGetDeviceChanges: what was
    // plugged in or pulled out since the last call.
    m_inserted = 0;
    m_removed = 0;
    for (int p = 0; p < kPortCount; ++p) {
        const auto i = static_cast<std::size_t>(p);
        const bool now = source(p).connected;
        if (now && !m_seen[i])
            m_inserted |= 1u << p;
        if (!now && m_seen[i])
            m_removed |= 1u << p;
        m_seen[i] = now;
    }
    for (int p = 0; p < kPortCount; ++p) {
        const auto i = static_cast<std::size_t>(p);
        const std::uint32_t bit = 1u << p;
        Port& port = m_ports[i];
        if (m_removed & bit)
            port.open = false; // XInputClose; the block keeps the last report
        if (m_inserted & bit) {
            port.open = true;
            port.actual = {}; // OpenMA: a newly plugged-in controller's motors are off
        }
        if (port.open) {
            const XInputPort s = source(p);
            if (s.connected)
                port.state = s.gamepad; // XInputGetState
        }
    }
}

void XboxPad::translateToChannels(ChannelTable& table) const {
    // MA 0x000276c0 XboxPad::TranslateToChannels. A closed port writes
    // nothing, so its channels keep their last values until it reopens.
    for (int p = 0; p < kPortCount; ++p) {
        const Port& port = m_ports[static_cast<std::size_t>(p)];
        if (!port.open)
            continue;
        const int device = p + 1;
        for (int bit = 0; bit < 8; ++bit)
            table.setChannel(static_cast<float>((port.state.buttons >> bit) & 1), kChDpadUp + bit, device);
        for (int b = 0; b < kAnalogButtonCount; ++b)
            table.setChannel(analogButtonValue(port.state.analog[static_cast<std::size_t>(b)]), kChA + b,
                             device);
        table.setChannel(stickValue(port.state.thumbLX), kChLeftX, device);
        table.setChannel(stickValue(port.state.thumbLY), kChLeftY, device);
        table.setChannel(stickValue(port.state.thumbRX), kChRightX, device);
        table.setChannel(stickValue(port.state.thumbRY), kChRightY, device);
    }
}

bool XboxPad::isConnected(int port) const {
    // MA 0x000278f0 XboxPad::IsConnected: the handle is non-zero.
    return validPort(port) && m_ports[static_cast<std::size_t>(port)].open;
}

bool XboxPad::setRumble(float left, float right, int port) {
    // MA 0x00027830 XboxPad::SetRumble.
    if (!validPort(port))
        return false; // OpenMA: the original indexes the block unchecked
    if (left > 1.0f)
        left = 1.0f;
    if (right > 1.0f)
        right = 1.0f;
    Port& p = m_ports[static_cast<std::size_t>(port)];
    if (!p.open || p.pending)
        return false;
    // x times 65535.0f on the x87 stack (exact), truncated by _ftol2 into
    // wLeftMotorSpeed / wRightMotorSpeed.
    if (left >= 0.0f)
        p.feedback.left = static_cast<std::uint16_t>(detail::ftol(static_cast<double>(left) * kMotorScale));
    if (right >= 0.0f)
        p.feedback.right = static_cast<std::uint16_t>(detail::ftol(static_cast<double>(right) * kMotorScale));
    // XInputSetState: queued, so dwStatus reads ERROR_IO_PENDING and the
    // function reports true.
    p.pending = true;
    p.actual = p.feedback;
    return true;
}

const XInputGamepad& XboxPad::state(int port) const {
    static const XInputGamepad kNone{};
    return validPort(port) ? m_ports[static_cast<std::size_t>(port)].state : kNone;
}

XboxPad::Motors XboxPad::requested(int port) const {
    return validPort(port) ? m_ports[static_cast<std::size_t>(port)].feedback : Motors{};
}

XboxPad::Motors XboxPad::motors(int port) const {
    if (!validPort(port))
        return {};
    const Port& p = m_ports[static_cast<std::size_t>(port)];
    return p.open ? p.actual : Motors{};
}

bool XboxPad::rumblePending(int port) const {
    return validPort(port) && m_ports[static_cast<std::size_t>(port)].pending;
}

} // namespace ma::input
