#pragma once

// granny_control: the playback state of one animation on one or more model
// instances. It keeps the global clock it was last set to and a local clock
// inside the animation; setting the clock advances the local clock by the
// elapsed time times the speed and wraps it into [0, duration] while loops
// remain (a loop count of 0 loops forever). Its weight is the user weight
// times an ease multiplier: easing in ramps 0 -> 1 (or from the current
// value) and easing out the current value -> 0, each over a span of the
// global clock, along a cubic Bezier through four values.
//
// Return values typed double are what the runtime leaves on the x87 stack
// (unrounded); callers round where the original stores them.

#include <array>
#include <cstdint>
#include <vector>

namespace ma::model {

class ModelInstance;
struct AnimationBinding;

class Control {
public:
    // MA 0x74820 Granny::granny_bspline::fn_74820 (made by
    // GrannyPlayControlledAnimation): current clock `startClock`, local
    // clock 0, speed 1, weight 1, one loop, active, no easing, no
    // completion clock.
    Control(float startClock, float localDuration);
    // MA 0x71a60 GrannyFreeControl -> 0x748c0: the control stops driving
    // every model instance it is bound to.
    ~Control();
    Control(const Control&) = delete;
    Control& operator=(const Control&) = delete;

    // MA 0x749f0 Granny::granny_bspline::fn_749f0 (called for every binding
    // by GrannySetModelClock): advance the local clock to the new global
    // clock.
    void setClock(float clock);
    // MA 0x74930.
    float clock() const { return m_currentClock; }

    // MA 0x71aa0 GrannySetControlWeight -> 0x74c50.
    void setWeight(float weight) { m_weight = weight; }
    float weight() const { return m_weight; }
    // MA 0x71ae0 GrannySetControlSpeed -> 0x74cc0; the game plays a reversed
    // animation at minus its speed.
    void setSpeed(float speed) { m_speed = speed; }
    // MA 0x74cb0.
    float speed() const { return m_speed; }
    // MA 0x71ac0 GrannySetControlLoopCount -> 0x74c60: 0 loops forever.
    void setLoopCount(std::int32_t loopCount) { m_loopCount = loopCount; }
    std::int32_t loopCount() const { return m_loopCount; }
    std::int32_t loopIndex() const { return m_loopIndex; }

    // MA 0x71a70 GrannyCompleteControlAt -> 0x74920.
    void completeAt(float clock) {
        m_completionSet = true;
        m_completionClock = clock;
    }
    // MA 0x71a90 -> 0x74a60 (named GrannyFreeControlIfComplete in the maps;
    // it only tests, the game frees the control itself): a completion clock
    // is set and the current clock has reached it.
    bool isComplete() const { return m_completionSet && m_completionClock <= m_currentClock; }
    // MA 0x74d40: true until the control is freed.
    bool isActive() const { return m_active; }

    // MA 0x71b00 -> 0x74cd0 Granny::granny_bspline::fn_74cd0: the global
    // time until the last loop ends at the current speed; 1e9 when looping
    // forever, 0 when the loops are used up. For a speed of 0 the runtime
    // returns the bits of the control's address read as a float (a Granny
    // bug, a value of magnitude ~1e-38 or a NaN); this returns 0, which
    // completes the control at the same frame the game would.
    double durationLeft() const;
    // MA 0x71b10 -> 0x74d80: the animation's duration.
    float localDuration() const { return m_localDuration; }
    // MA 0x71b20 -> 0x74e10: the local clock, unclamped.
    float rawLocalClock() const { return m_localClock; }
    // MA 0x74d50: the local clock clamped to [0, duration].
    float clampedLocalClock() const;
    // MA 0x74c70: whether a loop iteration comes before / after the current
    // one (both when looping forever).
    void loopState(bool& before, bool& after) const;

    // MA 0x71b30 GrannyEaseControlIn -> 0x74e20: ramp the ease multiplier
    // from 0 (or its current value when `fromCurrent`) to 1 over
    // [clock, clock + duration]. Cancels an ease-out. Returns the end clock.
    float easeIn(float duration, bool fromCurrent);
    // MA 0x71b50 GrannyEaseControlOut -> 0x74ea0: ramp it from its current
    // value to 0. Cancels an ease-in. Returns the end clock.
    float easeOut(float duration);
    // MA 0x74b50: the ease multiplier at the current clock.
    double easeCurveMultiplier() const;
    // MA 0x74c30: the multiplier times the weight, the weight the control's
    // samples are accumulated with.
    double effectiveWeight() const;

    // The model instances' bindings to this control (newest first).
    const std::vector<AnimationBinding*>& bindings() const { return m_bindings; }

private:
    friend class ModelInstance;

    // MA 0x74940: wrap the local clock into the animation, counting loops.
    void normalizeLocalClock();
    // MA 0x74ad0: the cubic through curve[0..3] at x in [start, end].
    static double evaluateEaseCurve(const std::array<float, 4>& curve, float start, float x, float end);

    // The runtime's granny_control offsets, for reference.
    float m_currentClock;                  // +0x20
    float m_localClock = 0.0f;             // +0x24
    float m_speed = 1.0f;                  // +0x28
    float m_localDuration;                 // +0x2c
    std::int32_t m_loopIndex = 0;          // +0x30
    std::int32_t m_loopCount = 1;          // +0x34
    bool m_completionSet = false;          // +0x38
    float m_completionClock = 0.0f;        // +0x3c
    bool m_active = true;                  // +0x41
    float m_weight = 1.0f;                 // +0x44
    bool m_easeIn = false;                 // +0x48
    float m_easeInStart = 0.0f;            // +0x4c
    float m_easeInEnd = 0.0f;              // +0x50
    std::array<float, 4> m_easeInCurve{};  // +0x54
    bool m_easeOut = false;                // +0x64
    float m_easeOutStart = 0.0f;           // +0x68
    float m_easeOutEnd = 0.0f;             // +0x6c
    std::array<float, 4> m_easeOutCurve{}; // +0x70

    std::vector<AnimationBinding*> m_bindings;
};

} // namespace ma::model
