#include "model/Control.h"

#include "model/ModelInstance.h"
#include "model/X87.h"

namespace ma::model {

using x87::st;
using x87::x;

Control::Control(float startClock, float localDuration)
    : m_currentClock(startClock), m_localDuration(localDuration) {}

// MA 0x748c0 Granny::granny_bspline::fn_748c0: deactivate, then free every
// binding (MA 0x732d0 -> 0x73240), which removes it from its model
// instance.
Control::~Control() {
    m_active = false;
    m_completionSet = false;
    while (!m_bindings.empty())
        m_bindings.front()->instance->unbind(m_bindings.front());
}

// MA 0x749f0 Granny::granny_bspline::fn_749f0. The new local clock is stored
// as a float but compared unrounded: it wraps when it passes the end with
// loops left, or goes below 0 with a loop behind it (or looping forever). A
// NaN takes the not-negative branch and does not wrap.
void Control::setClock(float clock) {
    const double local = (x(clock) - x(m_currentClock)) * x(m_speed) + x(m_localClock);
    m_localClock = st(local);
    bool wrap;
    if (!(local < 0.0))
        wrap = local > x(m_localDuration) && !(m_loopCount != 0 && x87::sub(m_loopCount, 1) <= m_loopIndex);
    else
        wrap = m_loopCount == 0 || m_loopIndex > 0;
    if (wrap)
        normalizeLocalClock();
    m_currentClock = clock;
}

// MA 0x74940 Granny::granny_bspline::fn_74940. Both quotients are stored as
// floats and truncated (the runtime switches the x87 to round-toward-zero
// around the FISTP); a negative remainder is lifted by one duration without
// changing the loop index.
void Control::normalizeLocalClock() {
    m_loopIndex = x87::add(m_loopIndex, x87::fistpChop(x(st(x(m_localClock) / x(m_localDuration)))));
    const std::int32_t loops = x87::fistpChop(x(st(x(m_localClock) / x(m_localDuration))));
    const double remainder = x(m_localClock) - static_cast<double>(loops) * x(m_localDuration);
    m_localClock = st(remainder);
    if (remainder < 0.0)
        m_localClock = st(remainder + x(m_localDuration));
}

// MA 0x74cd0 Granny::granny_bspline::fn_74cd0.
double Control::durationLeft() const {
    if (m_loopCount == 0)
        return x(1.0e9f);
    if (m_loopIndex >= m_loopCount)
        return 0.0;
    if (m_speed == 0.0f)
        return 0.0; // OpenMA: the runtime returns garbage here (see the header)
    const double inverse = 1.0 / x(m_speed);
    const auto loopsLeft = static_cast<double>(x87::sub(x87::sub(m_loopCount, m_loopIndex), 1));
    return (inverse * x(m_localDuration)) * loopsLeft + (x(m_localDuration) - x(m_localClock)) * inverse;
}

// MA 0x74d50 Granny::granny_bspline::fn_74d50.
float Control::clampedLocalClock() const {
    if (m_localClock < 0.0f)
        return 0.0f;
    if (m_localDuration < m_localClock)
        return m_localDuration;
    return m_localClock;
}

// MA 0x74c70 Granny::granny_bspline::fn_74c70.
void Control::loopState(bool& before, bool& after) const {
    if (m_loopCount == 0) {
        before = true;
        after = true;
        return;
    }
    before = 0 < m_loopIndex;
    after = m_loopIndex < x87::sub(m_loopCount, 1);
}

// MA 0x74ad0 Granny::granny_bspline::fn_74ad0 (read from the assembly):
// t = (x - start) / (end - start) clamped to [0, 1] (a NaN stays), s = 1 - t,
// value = ((s c1 + t c2) s t 3 + t c3 t t) + s c0 s s.
double Control::evaluateEaseCurve(const std::array<float, 4>& c, float start, float xv, float end) {
    double t = (x(xv) - x(start)) / (x(end) - x(start));
    if (t < 0.0)
        t = 0.0;
    else if (t > 1.0)
        t = 1.0;
    const double s = 1.0 - t;
    double v = (s * x(c[1]) + t * x(c[2])) * s * t * x(3.0f);
    v = v + t * x(c[3]) * t * t;
    v = v + s * x(c[0]) * s * s;
    return v;
}

// MA 0x74b50 Granny::granny_bspline::fn_74b50 (read from the assembly). When
// both eases are set and the ease-out does not start after the ease-in, the
// value runs along the ease-out curve, then straight from its end value to
// the ease-in curve's start value, then along the ease-in curve; otherwise
// an ease-in under way overrides an ease-out under way.
double Control::easeCurveMultiplier() const {
    const double clock = x(m_currentClock);
    if (!(m_easeInStart < m_easeOutStart) && m_easeOut && m_easeIn) {
        if (clock <= x(m_easeOutEnd))
            return evaluateEaseCurve(m_easeOutCurve, m_easeOutStart, m_currentClock, m_easeOutEnd);
        if (clock <= x(m_easeInStart)) {
            const double t = (clock - x(m_easeOutEnd)) / (x(m_easeInStart) - x(m_easeOutEnd));
            return (1.0 - t) * x(m_easeOutCurve[3]) + t * x(m_easeInCurve[0]);
        }
        if (clock <= x(m_easeInEnd))
            return evaluateEaseCurve(m_easeInCurve, m_easeInStart, m_currentClock, m_easeInEnd);
        return 1.0;
    }
    double value = 1.0;
    if (m_easeOut && clock >= x(m_easeOutStart))
        value = evaluateEaseCurve(m_easeOutCurve, m_easeOutStart, m_currentClock, m_easeOutEnd);
    if (m_easeIn && clock <= x(m_easeInEnd))
        value = evaluateEaseCurve(m_easeInCurve, m_easeInStart, m_currentClock, m_easeInEnd);
    return value;
}

// MA 0x74c30 Granny::granny_bspline::fn_74c30.
double Control::effectiveWeight() const {
    return easeCurveMultiplier() * x(m_weight);
}

// MA 0x74e20 Granny::granny_bspline::fn_74e20. The start value is read
// before the flags change; the end clock is a float sum.
float Control::easeIn(float duration, bool fromCurrent) {
    const float start = m_currentClock;
    const float from = fromCurrent ? st(easeCurveMultiplier()) : 0.0f;
    m_easeIn = true;
    m_easeOut = false;
    const float end = st(x(start) + x(duration));
    m_easeInStart = start;
    m_easeInEnd = end;
    m_easeInCurve = {from, from, 1.0f, 1.0f};
    return end;
}

// MA 0x74ea0 Granny::granny_bspline::fn_74ea0.
float Control::easeOut(float duration) {
    const float start = m_currentClock;
    const float from = st(easeCurveMultiplier());
    m_easeIn = false;
    m_easeOut = true;
    const float end = st(x(start) + x(duration));
    m_easeOutStart = start;
    m_easeOutEnd = end;
    m_easeOutCurve = {from, from, 0.0f, 0.0f};
    return end;
}

} // namespace ma::model
