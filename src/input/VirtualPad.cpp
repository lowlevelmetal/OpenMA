#include "input/VirtualPad.h"

#include "core/Libm.h"
#include "input/XboxPad.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace ma::input {
namespace {

using platform::GamepadAxis;
using platform::Key;

constexpr std::array<std::uint16_t, 8> kDigitalBits = {
    xbutton::kDpadUp, xbutton::kDpadDown, xbutton::kDpadLeft,  xbutton::kDpadRight,
    xbutton::kStart,  xbutton::kBack,     xbutton::kLeftThumb, xbutton::kRightThumb,
};
constexpr std::size_t kFirstDigital = index(Control::DpadUp);

std::int16_t axisRaw(float v) {
    if (std::isnan(v))
        return 0;
    return static_cast<std::int16_t>(std::lround(std::clamp(v, -1.0f, 1.0f) * 32767.0f));
}

std::int16_t larger(std::int16_t a, std::int16_t b) {
    return std::abs(static_cast<int>(b)) > std::abs(static_cast<int>(a)) ? b : a;
}

float axis(const platform::GamepadState& pad, GamepadAxis a) {
    return pad.axes[static_cast<std::size_t>(a)];
}

} // namespace

KeyboardMouseSample sampleKeyboardMouse(const platform::Input& in) {
    KeyboardMouseSample s;
    for (int k = 0; k < platform::kKeyCount; ++k)
        if (in.keyDown(static_cast<Key>(k)))
            s.keys.set(static_cast<std::size_t>(k));
    for (int b = 1; b <= 5; ++b)
        if (in.mouseDown(static_cast<platform::MouseButton>(b)))
            s.mouseButtons |= 1u << b;
    s.mouseDelta = in.mouseDelta();
    s.mouseCounts = in.mouseCounts();
    s.wheel = in.mouseWheel().y;
    s.position = in.mousePosition();
    s.inside = in.mouseInWindow();
    return s;
}

std::int16_t stickRawFor(float deflection) {
    if (deflection == 0.0f || std::isnan(deflection))
        return 0;
    // Rounded up, so the smallest deflection still clears the dead zone.
    const double a = std::min(static_cast<double>(std::fabs(deflection)), 1.0);
    const double dz = static_cast<double>(kStickDeadZone);
    const double raw = std::min(std::ceil((dz + (1.0 - dz) * a) * 32767.0), 32767.0);
    const auto r = static_cast<std::int16_t>(raw);
    return deflection < 0.0f ? static_cast<std::int16_t>(-r) : r;
}

std::array<std::int16_t, 2> MouseStick::update(Vec2 delta, double dt, const MouseSettings& settings) {
    if (dt > 0.0) {
        const float scale = settings.sensitivity / (kFullDeflectionSpeed * static_cast<float>(dt));
        // A NaN target (a NaN motion, or 0 x inf when dt is below the
        // float range) reads as at rest, so it cannot stick in the stick.
        auto target = [](float v) { return std::isnan(v) ? 0.0f : std::clamp(v, -1.0f, 1.0f); };
        const float tx = target(delta.x * scale * settings.scaleX);
        const float ty = target(-delta.y * scale * settings.scaleY * (settings.invertY ? -1.0f : 1.0f));
        const float k =
            settings.smoothing > 0.0f
                ? 1.0f - static_cast<float>(libm::exp(-dt / static_cast<double>(settings.smoothing)))
                : 1.0f;
        m_x += (tx - m_x) * k;
        m_y += (ty - m_y) * k;
        if (tx == 0.0f && std::fabs(m_x) < kRestThreshold)
            m_x = 0.0f;
        if (ty == 0.0f && std::fabs(m_y) < kRestThreshold)
            m_y = 0.0f;
    }
    return {stickRawFor(m_x), stickRawFor(m_y)};
}

XInputGamepad keyboardMouseReport(const KeyboardMouseSample& sample, const KeyBindings& bindings,
                                  MouseStick& mouse, double dt, const MouseSettings& mouseSettings,
                                  bool mouseLook) {
    auto down = [&sample](Source s) {
        switch (s.kind) {
        case Source::Kind::Key:
            return s.code >= 0 && s.code < platform::kKeyCount &&
                   sample.keys.test(static_cast<std::size_t>(s.code));
        case Source::Kind::MouseButton:
            return s.code > 0 && s.code < 32 && (sample.mouseButtons >> s.code & 1u) != 0;
        case Source::Kind::MouseWheel:
            return s.sign < 0 ? sample.wheel < 0.0f : sample.wheel > 0.0f;
        default:
            return false;
        }
    };
    auto active = [&](Control c) {
        const auto& b = bindings[index(c)];
        return down(b[0]) || down(b[1]);
    };
    auto stick = [&](Control negative, Control positive) {
        return static_cast<std::int16_t>((active(positive) ? 32767 : 0) - (active(negative) ? 32767 : 0));
    };

    XInputGamepad g;
    for (std::size_t i = 0; i < kAnalogButtonCount; ++i)
        if (active(static_cast<Control>(i)))
            g.analog[i] = 255;
    for (std::size_t i = 0; i < kDigitalBits.size(); ++i)
        if (active(static_cast<Control>(kFirstDigital + i)))
            g.buttons |= kDigitalBits[i];
    g.thumbLX = stick(Control::LeftStickLeft, Control::LeftStickRight);
    g.thumbLY = stick(Control::LeftStickDown, Control::LeftStickUp);
    // OpenMA: a diagonal is a full deflection in all, not sqrt(2) of one (the
    // walk's throttle and, in the air, the jump jets' steering read the
    // length of the left stick's vector).
    if (g.thumbLX != 0 && g.thumbLY != 0) {
        g.thumbLX = stickRawFor(g.thumbLX < 0 ? -kKeyDiagonal : kKeyDiagonal);
        g.thumbLY = stickRawFor(g.thumbLY < 0 ? -kKeyDiagonal : kKeyDiagonal);
    }
    g.thumbRX = stick(Control::RightStickLeft, Control::RightStickRight);
    g.thumbRY = stick(Control::RightStickDown, Control::RightStickUp);
    const auto m = mouse.update(mouseLook ? sample.mouseDelta : Vec2{}, dt, mouseSettings);
    g.thumbRX = larger(g.thumbRX, m[0]);
    g.thumbRY = larger(g.thumbRY, m[1]);
    return g;
}

XInputGamepad gamepadReport(const platform::GamepadState& pad, const PadBindings& bindings) {
    auto value = [&pad](Source s) -> std::uint8_t {
        switch (s.kind) {
        case Source::Kind::PadButton:
            return s.code >= 0 && static_cast<std::size_t>(s.code) < pad.buttons.size() &&
                           pad.buttons.test(static_cast<std::size_t>(s.code))
                       ? 255
                       : 0;
        case Source::Kind::PadAxis: {
            if (s.code < 0 || static_cast<std::size_t>(s.code) >= pad.axes.size())
                return 0;
            const float v = pad.axes[static_cast<std::size_t>(s.code)] * static_cast<float>(s.sign);
            if (!(v > 0.0f))
                return 0;
            return static_cast<std::uint8_t>(std::lround(std::min(v, 1.0f) * 255.0f));
        }
        default:
            return 0;
        }
    };
    XInputGamepad g;
    for (std::size_t i = 0; i < kAnalogButtonCount; ++i)
        g.analog[i] = value(bindings[i]);
    for (std::size_t i = 0; i < kDigitalBits.size(); ++i)
        if (value(bindings[kFirstDigital + i]) >= 128)
            g.buttons |= kDigitalBits[i];
    g.thumbLX = axisRaw(axis(pad, GamepadAxis::LeftX));
    g.thumbLY = axisRaw(-axis(pad, GamepadAxis::LeftY));
    g.thumbRX = axisRaw(axis(pad, GamepadAxis::RightX));
    g.thumbRY = axisRaw(-axis(pad, GamepadAxis::RightY));
    return g;
}

void mergeReport(XInputGamepad& into, const XInputGamepad& from) {
    into.buttons |= from.buttons;
    for (std::size_t i = 0; i < kAnalogButtonCount; ++i)
        into.analog[i] = std::max(into.analog[i], from.analog[i]);
    into.thumbLX = larger(into.thumbLX, from.thumbLX);
    into.thumbLY = larger(into.thumbLY, from.thumbLY);
    into.thumbRX = larger(into.thumbRX, from.thumbRX);
    into.thumbRY = larger(into.thumbRY, from.thumbRY);
}

std::vector<int> assignPadPorts(const std::vector<platform::GamepadState>& pads,
                                const ControlSettings& settings) {
    std::vector<int> ports(pads.size(), -1);
    std::array<bool, kPortCount> taken{};
    std::vector<bool> automatic(pads.size(), true);
    for (std::size_t i = 0; i < pads.size(); ++i) {
        if (const auto p = settings.assignedPort(padKey(pads, i))) {
            automatic[i] = false;
            ports[i] = *p >= 0 && *p < kPortCount ? *p : -1;
            if (ports[i] >= 0)
                taken[static_cast<std::size_t>(ports[i])] = true;
        }
    }
    std::size_t next = 0;
    for (std::size_t i = 0; i < pads.size(); ++i) {
        if (!automatic[i])
            continue;
        while (next < taken.size() && taken[next])
            ++next;
        if (next < taken.size())
            ports[i] = static_cast<int>(next++);
    }
    return ports;
}

} // namespace ma::input
