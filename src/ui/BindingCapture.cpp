#include "ui/BindingCapture.h"

#include "input/VirtualPad.h"
#include "platform/Input.h"

#include <algorithm>
#include <format>
#include <optional>

namespace ma::ui {
namespace {

using input::BindingSlot;
using input::kPadColumn;
using input::Source;
using platform::GamepadAxis;
using platform::GamepadButton;

constexpr float kTriggerPull = 0.5f;

const char* columnName(int column) {
    return column == kPadColumn ? "gamepad" : (column == 0 ? "key" : "alternate key");
}

float axis(const platform::GamepadState& pad, GamepadAxis a) {
    return pad.axes[static_cast<std::size_t>(a)];
}

} // namespace

bool BindingCapture::begin(BindingSlot slot) {
    if (m_settings == nullptr || !input::slotExists(slot))
        return false;
    m_active = true;
    m_started = false;
    m_slot = slot;
    m_startTime = -1.0;
    m_duplicate = false;
    m_triggers.clear();
    m_message =
        slot.column == kPadColumn
            ? std::format("{}: press a gamepad button or pull a trigger. Delete clears, Escape cancels.",
                          input::controlLabel(slot.control))
            : std::format("{}: press a key, click a mouse button or turn the wheel. Delete clears.",
                          input::controlLabel(slot.control));
    return true;
}

void BindingCapture::cancel() {
    if (m_active)
        finish(Outcome::Cancelled);
}

bool BindingCapture::clear(BindingSlot slot) {
    if (m_settings == nullptr || !input::slotExists(slot) || input::slotSource(*m_settings, slot).none())
        return false;
    input::setSlotSource(*m_settings, slot, {});
    m_outcome = Outcome::Cleared;
    return true;
}

double BindingCapture::secondsLeft(double now) const {
    if (!m_active)
        return 0.0;
    if (m_startTime < 0.0)
        return kTimeoutSeconds;
    return std::max(0.0, kTimeoutSeconds - (now - m_startTime));
}

void BindingCapture::finish(Outcome outcome) {
    m_active = false;
    m_duplicate = false;
    m_holding = true; // until nothing is held (poll)
    m_outcome = outcome;
    if (outcome != Outcome::Cancelled)
        m_message.clear();
}

BindingCapture::Outcome BindingCapture::takeOutcome() {
    const Outcome o = m_outcome;
    m_outcome = Outcome::None;
    return o;
}

bool BindingCapture::anythingHeld(const platform::Input& in) const {
    const input::KeyboardMouseSample s = input::sampleKeyboardMouse(in);
    if (s.keys.any() || s.mouseButtons != 0)
        return true;
    return std::ranges::any_of(in.gamepads(), [](const platform::GamepadState& p) {
        return p.buttons.any() || axis(p, GamepadAxis::LeftTrigger) > kTriggerPull ||
               axis(p, GamepadAxis::RightTrigger) > kTriggerPull;
    });
}

void BindingCapture::poll(const platform::Input& in, double now) {
    if (!m_active) {
        if (m_holding && !anythingHeld(in))
            m_holding = false;
        return;
    }
    const bool padColumn = m_slot.column == kPadColumn;
    // Each pad's triggers: a pull is taken when it crosses half its travel.
    std::optional<Source> padSource;
    for (const platform::GamepadState& pad : in.gamepads()) {
        const float lt = axis(pad, GamepadAxis::LeftTrigger);
        const float rt = axis(pad, GamepadAxis::RightTrigger);
        auto it = std::ranges::find_if(m_triggers, [&](const Triggers& t) { return t.padId == pad.id; });
        const float lastLt = it != m_triggers.end() ? it->left : 1.0f;
        const float lastRt = it != m_triggers.end() ? it->right : 1.0f;
        if (it != m_triggers.end()) {
            it->left = lt;
            it->right = rt;
        } else {
            m_triggers.push_back({pad.id, lt, rt});
        }
        if (padSource)
            continue;
        for (std::size_t b = 0; b < pad.pressed.size(); ++b) {
            const auto button = static_cast<GamepadButton>(b);
            if (pad.pressed.test(b) && button != GamepadButton::Guide) {
                padSource = Source::padButton(button);
                break;
            }
        }
        if (!padSource && lt > kTriggerPull && lastLt <= kTriggerPull)
            padSource = Source::padAxis(GamepadAxis::LeftTrigger, 1);
        if (!padSource && rt > kTriggerPull && lastRt <= kTriggerPull)
            padSource = Source::padAxis(GamepadAxis::RightTrigger, 1);
    }
    // The press that started the capture is not taken.
    if (!m_started) {
        m_started = true;
        m_startTime = now;
        return;
    }
    if (now - m_startTime > kTimeoutSeconds) {
        finish(Outcome::Cancelled);
        m_message = "No new binding: the time ran out.";
        return;
    }
    if (in.keyPressed(platform::Key::Delete)) {
        input::setSlotSource(*m_settings, m_slot, {});
        finish(Outcome::Cleared);
        return;
    }
    std::optional<Source> got;
    if (padColumn) {
        if (in.keyPressed(platform::Key::Escape)) {
            finish(Outcome::Cancelled);
            m_message.clear();
            return;
        }
        got = padSource;
    } else {
        if (padSource && (*padSource == Source::padButton(GamepadButton::East) ||
                          *padSource == Source::padButton(GamepadButton::Back))) {
            finish(Outcome::Cancelled);
            m_message.clear();
            return;
        }
        if (!in.keysPressedThisFrame().empty())
            got = Source::key(in.keysPressedThisFrame().front());
        for (int b = 1; !got && b <= 5; ++b)
            if (in.mousePressed(static_cast<platform::MouseButton>(b)))
                got = Source::mouse(static_cast<platform::MouseButton>(b));
        if (!got && in.mouseWheel().y > 0.0f)
            got = Source::wheel(1);
        if (!got && in.mouseWheel().y < 0.0f)
            got = Source::wheel(-1);
    }
    if (!got)
        return;
    if (m_duplicate && *got == m_pending) {
        input::Rebinder r(*m_settings);
        r.capture(m_slot, m_pending);
        r.forceAssign(m_slot);
        finish(Outcome::Moved);
        return;
    }
    BindingSlot other;
    switch (input::Rebinder(*m_settings).capture(m_slot, *got, &other)) {
    case input::CaptureResult::Assigned:
        finish(Outcome::Assigned);
        break;
    case input::CaptureResult::Duplicate:
        m_duplicate = true;
        m_pending = *got;
        m_duplicateOf = other;
        m_message = std::format("{} is {}'s {}. Press it again to move it here.", input::sourceLabel(*got),
                                input::controlLabel(other.control), columnName(other.column));
        break;
    case input::CaptureResult::Rejected:
        m_duplicate = false;
        if (got->kind == Source::Kind::Key && input::reservedKey(static_cast<platform::Key>(got->code)))
            m_message = "F10, F11 and F12 are OpenMA's own keys (frame counter, full screen, screenshot).";
        else
            m_message = std::format("{} cannot be used here.", input::sourceLabel(*got));
        break;
    }
}

} // namespace ma::ui
