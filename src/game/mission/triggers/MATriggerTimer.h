#pragma once

// MATriggerTimer (MoeClassInfo 0x0034c3bc, 0xa0 bytes, vtables 0x002ff7a8,
// 0x002ff79c at +0x20, 0x002ff794 at +0x24; local/re/maps/ai.md 3.2): fires
// once its duration (in minutes) has passed since it started. It starts when
// it activates, again whenever its enabled state changes, and, with a mission
// variable, again when the variable first has the required state. With
// "Display on HUD" it publishes the time left (the smallest of all such
// timers this frame) to the single-player HUD (0x0034c3e4, read by
// MASingleHUDScreen::Update). The editor slots 16-18 (MA 0x001025e0,
// 0x00102700, 0x001027a0) are not ported.

#include "game/mission/triggers/MATrigger.h"

#include <memory>

namespace ma::game {

class MATriggerTimer : public MATrigger {
public:
    // The duration's default, minutes (0x40200000).
    static constexpr float kDefaultDuration = 2.5f;
    // Seconds per minute (the float 0x002e9aa4).
    static constexpr float kSecondsPerMinute = 60.0f;
    // The HUD time's "nothing to show" (0xbf800000, also the static's initial
    // value and the float 0x002e8dc4 it is compared with).
    static constexpr float kNoHudTime = -1.0f;

    // MA 0x00102650 MATriggerTimer::MATriggerTimer: MATrigger's; not
    // started, start time 0, duration 2.5 minutes, not started by its
    // variable, not on the HUD; flags | 0x8.
    MATriggerTimer();
    // MA 0x00102910 MATriggerTimer::Create (0xa0 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x001026a0 (scalar deleting), MA 0x00102530 (the destructor)
    ~MATriggerTimer() override;
    // slot 2: MA 0x0016dee0 (MoeEntity's ResolveTemplate). slot 3: MA
    // 0x001025d0 (MATrigger's body). slots 10, 11: MA 0x00124670 (nothing),
    // MA 0x001025c0 (true). All as inherited.
    // slot 4 (+0x10) MA 0x001025b0 (unnamed): "Trigger Timer".
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x00102800 MATriggerTimer::Update: nothing while
    // idle. With a mission variable (1..29): nothing while it differs from
    // the required state; the first time it matches the clock (re)starts
    // and the frame ends. Then, on the HUD, the time left (duration * 60 -
    // (now - start)) replaces the published time when smaller or when
    // nothing is published; and once now - start >= duration * 60 the HUD
    // time is cleared (on the HUD) and the trigger fires.
    void update(std::uint32_t dtMs) override;
    // slot 9 (+0x24) MA 0x001026c0 MATriggerTimer::Activate: MoeEntity's
    // Activate (false stops here); then, outside the editor and not started,
    // started at the game time. True.
    bool activate() override;
    // slot 14 (+0x38) MA 0x00102550 MATriggerTimer::CopyFrom: unless
    // keepIdentity started, start time, duration and HUD; then MATrigger's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00102520 MATriggerTimer::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x001028f0 (unnamed): started at the game time
    // (whichever way the state changed), then MATrigger's (nothing).
    void onEnabledChanged(bool enabled) override;

    // +0x20 slot 0: MA 0x001029c0 MATriggerTimer::SaveProperties
    // (TriggerStarted int32, TrgTimerStart float, TrgTimerDuration float,
    // TrgTimerDisplayOnHUD int32), then MATrigger's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x00102c70 MATriggerTimer::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;

    // The time left the HUD shows (0x0034c3e4), seconds; kNoHudTime for none.
    static float hudTimeLeft();
    static void setHudTimeLeft(float seconds);

    bool started() const { return m_started; }
    float startTime() const { return m_startTime; }
    float duration() const { return m_duration; }
    void setDuration(float minutes) { m_duration = minutes; }
    bool startedByVariable() const { return m_startedByVariable; }
    bool displayOnHud() const { return m_displayOnHud; }
    void setDisplayOnHud(bool on) { m_displayOnHud = on; }

protected:
    // Started now: the flag and the start time (the game clock as a float).
    void start();

    bool m_started = false;              // +0x90 TriggerStarted
    float m_startTime = 0.0f;            // +0x94 TrgTimerStart (seconds of game time)
    float m_duration = kDefaultDuration; // +0x98 TrgTimerDuration (minutes)
    bool m_startedByVariable = false;    // +0x9c (not saved or copied)
    bool m_displayOnHud = false;         // +0x9d TrgTimerDisplayOnHUD
};

} // namespace ma::game
