#include "engine/physics/MoePhysics.h"

#include "core/Scalar.h"
#include "engine/core/GameTimer.h"

namespace ma::engine {

namespace {

constexpr float kRateSnap = 0.005f;         // MA 0x3205ec
constexpr float kReverseFactor = 3.0f;      // MA 0x2ecd40
constexpr float kFullTurn = 360.0f;         // MA 0x306af4
constexpr float kHalfTurn = 180.0f;         // MA 0x2fd4dc
constexpr float kInertiaNumerator = 12.0f;  // MA 0x312b8c
constexpr float kInertiaMassScale = 200.0f; // MA 0x2fd514

// The first half of MA 0x002171f0 and MA 0x00217470: both angles wrapped into
// [0, 360) and rounded, then the shortest difference from `a` to `b` in
// [-180, 180), rounded. The sign test of the difference reads the unrounded
// value (FST, then FCOMP).
struct WrappedAngles {
    float a;
    float b;
    float diff;
};

WrappedAngles wrapAngles(float angle, float target) {
    WrappedAngles w{};
    w.a = static_cast<float>(math::fmod(angle, kFullTurn));
    w.b = static_cast<float>(math::fmod(target, kFullTurn));
    if (w.a < 0.0f)
        w.a += kFullTurn;
    if (w.b < 0.0f)
        w.b += kFullTurn;
    const X87 d = static_cast<X87>(w.b) - w.a;
    w.diff = static_cast<float>(d);
    if (d < 0.0)
        w.diff += kFullTurn;
    if (w.diff >= kHalfTurn)
        w.diff -= kFullTurn;
    return w;
}

// The end of both: one wrap of the 53-bit result into [0, 360).
X87 wrapOnce(X87 r) {
    if (r < 0.0)
        r += kFullTurn;
    if (r >= kFullTurn)
        r -= kFullTurn;
    return r;
}

} // namespace

// MA 0x002170c0 MoePhysics::ApproachRate
X87 MoePhysics::approachRate(float current, float target, float accel, std::uint32_t dtMs) {
    const float diff = target - current;
    if (math::abs(diff) <= kRateSnap)
        return target;
    float step = static_cast<float>(msToSeconds(dtMs) * accel);
    // Reversing direction accelerates three times as fast.
    if ((target >= 0.0f && current < 0.0f) || (target <= 0.0f && current > 0.0f) ||
        (diff < 0.0f && target >= 0.0f) || (diff > 0.0f && target <= 0.0f))
        step *= kReverseFactor;
    if (math::abs(diff) <= step)
        return target;
    if (diff < 0.0f)
        return static_cast<X87>(current) - step;
    return static_cast<X87>(step) + current;
}

// MA 0x002171f0 (unnamed; OpenMA: MoePhysics::StepAngleTowardAtRate). cdecl in
// the original.
X87 MoePhysics::stepAngleTowardAtRate(float angle, float target, float rate, std::uint32_t dtMs) {
    const float dt = static_cast<float>(msToSeconds(dtMs));
    const WrappedAngles w = wrapAngles(angle, target);
    const float step = dt * rate;
    if (math::abs(w.diff) <= step)
        return w.b;
    const X87 r = w.diff < 0.0f ? static_cast<X87>(w.a) - step : static_cast<X87>(step) + w.a;
    return wrapOnce(r);
}

// MA 0x00217330 (unnamed; OpenMA: MoePhysics::AngleDirection180)
int MoePhysics::angleDirection180(float from, float to) {
    const float f = static_cast<float>(math::wrapDegrees180(from));
    const X87 t87 = math::wrapDegrees180(to);
    const float t = static_cast<float>(t87);
    const float diff = static_cast<float>(t87 - f);
    if (math::abs(diff) < kRateSnap)
        return 0;
    return t < f ? -1 : 1;
}

// MA 0x00217470 MoePhysics::StepAngleToward. (MA 0x0021746c, which the
// analysis lists as a function, is the four NOP bytes of alignment before it.)
X87 MoePhysics::stepAngleToward(float angle, float target, float* rate, std::uint32_t dtMs) {
    const float dt = static_cast<float>(msToSeconds(dtMs));
    const WrappedAngles w = wrapAngles(angle, target);
    const float step = dt * *rate;
    const float remaining = static_cast<float>(math::abs(w.diff));
    if (math::abs(step) >= remaining) {
        *rate = 0.0f;
        return w.b;
    }
    return wrapOnce(static_cast<X87>(step) + w.a);
}

// MA 0x002175c0 MoePhysics::RemoveNormalComponent
void MoePhysics::removeNormalComponent(const Vec3& in, Vec3& out, const Vec3& normal) {
    const Vec3 v = in;
    out = v;
    if ((v.x < 0.0f && normal.x > 0.0f) || (v.x > 0.0f && normal.x < 0.0f))
        out.x = 0.0f;
    if (v.y > 0.0f && normal.y < 0.0f)
        out.y = 0.0f;
    if ((v.z < 0.0f && normal.z > 0.0f) || (v.z > 0.0f && normal.z < 0.0f))
        out.z = 0.0f;
}

// MA 0x00218080 (unnamed; OpenMA: MoePhysics::DampedSpring), cdecl. Its
// callers are MACorporal's (MA 0x000e7e70, 0x000e80b0).
X87 MoePhysics::dampedSpring(float& x, float& v, float k, float c) {
    const X87 dt = gameTimer().frameDt();
    const X87 vNew = (-(static_cast<X87>(k) * x) - static_cast<X87>(c) * v) * dt + v;
    v = static_cast<float>(vNew);
    const X87 xNew = vNew * dt + x;
    x = static_cast<float>(xNew);
    return xNew;
}

// MA 0x002180b0 (unnamed; OpenMA: MoePhysics::InverseInertia)
void MoePhysics::inverseInertia(Vec3& out, float mass) {
    if (mass == 0.0f) {
        out = {0.0f, 0.0f, 0.0f};
        return;
    }
    const auto k = static_cast<float>(static_cast<X87>(kInertiaNumerator) /
                                      (static_cast<X87>(mass) * kInertiaMassScale));
    out = {k, k, k};
}

} // namespace ma::engine
