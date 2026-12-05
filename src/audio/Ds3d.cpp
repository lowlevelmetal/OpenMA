#include "audio/Ds3d.h"

#include "audio/Volume.h"
#include "core/Libm.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace ma::audio::ds3d {
namespace {

// log10(2), the x87's FLDLG2 constant.
constexpr double kLog10Of2 = 0.30102999566398119521;

// CVTTSS2SI: a float truncated toward zero (DSOUND 0x294e56). Values outside
// int32 give INT32_MIN, as the instruction does.
std::int32_t truncToInt(float v) {
    if (!(v > -2147483648.0f && v < 2147483648.0f))
        return INT32_MIN;
    return static_cast<std::int32_t>(v);
}

// _ftol2 (MA 0x1d0a50): a double truncated toward zero to 64 bits. NaN and
// values outside int64 give the integer indefinite, INT64_MIN, whose low 32
// bits are 0.
std::int64_t ftol2(double v) {
    if (!(v > -9223372036854775808.0 && v < 9223372036854775808.0))
        return INT64_MIN;
    return static_cast<std::int64_t>(v);
}

} // namespace

// DSOUND 0x294f04
std::int32_t gainToMillibels(float gain) {
    if (!(gain > 0.0f) && !std::isnan(gain))
        return kMinMillibels;
    if (!(gain < 1.0f) && !std::isnan(gain))
        return 0;
    return truncToInt(static_cast<float>(libm::log2(static_cast<double>(gain)) * kLog10Of2 * 2000.0));
}

// DSOUND 0x294e86
std::int32_t inverseDistanceMillibels(float x) {
    if (x < 0.0f || std::isnan(x)) // FCOMP sets C0 for both
        return 0;
    const double onePlusX = static_cast<double>(x) + 1.0;
    return truncToInt(static_cast<float>(libm::log2(onePlusX) * kLog10Of2 * -2000.0));
}

// DSOUND 0x295120
std::int32_t distanceAttenuation(float distance, const Source& source, float listenerRolloffFactor) {
    const float minDistance = source.minDistance;
    const float maxDistance = source.maxDistance;
    // At or inside the minimum distance (or NaN): no attenuation.
    if (!(distance > minDistance))
        return 0;
    if (source.muteAtMaxDistance && !(distance < maxDistance))
        return kMinMillibels;
    double d = distance;
    if (d > maxDistance)
        d = maxDistance;

    const std::span<const float> curve = source.rolloffCurve;
    if (curve.empty()) {
        const double rolloff = static_cast<double>(listenerRolloffFactor) * source.rolloffFactor;
        const auto x = static_cast<float>((d / minDistance - 1.0) * rolloff);
        return inverseDistanceMillibels(x);
    }

    // The points are spread evenly over (min, max]; the gain is 1 at min.
    const auto count = static_cast<std::uint32_t>(curve.size());
    const double fromMin = d - minDistance;
    const double segment = (static_cast<double>(maxDistance) - minDistance) / static_cast<double>(count);
    const double perSegment = 1.0 / segment;
    const auto perSegmentF = static_cast<float>(perSegment);
    // _ftol2 of the product, its low 32 bits taken as unsigned (a NaN from a
    // zero-width range, max == min, gives index 0).
    auto index = static_cast<std::uint32_t>(ftol2(perSegment * fromMin));
    if (index >= count)
        index = count - 1;
    float y0 = 1.0f;
    float y1 = curve[0];
    double x = fromMin;
    if (index != 0) {
        y0 = curve[index - 1];
        y1 = curve[index];
        x = fromMin - static_cast<double>(index) * segment;
    }
    const double t = static_cast<double>(perSegmentF) * x;
    const auto gain = static_cast<float>((static_cast<double>(y1) - y0) * t + y0);
    return gainToMillibels(gain);
}

// DSOUND 0x29554c (the range checks) and 0x296ab3 (4096 * log2, rounded by FISTP).
std::int32_t dopplerPitch(double x) {
    if (x == 0.0)
        return 0;
    if (!std::isnan(x)) {
        if (!(x < kSpeedOfSound))
            return kDopplerPitchAtSpeedOfSound;
        if (!(x > -kSpeedOfSound))
            return 4096;
    }
    const auto ratio = static_cast<float>(1.0 - x / kSpeedOfSound);
    const double pitch = std::nearbyint(4096.0 * libm::log2(static_cast<double>(ratio)));
    if (!(pitch >= -2147483648.0 && pitch < 2147483648.0))
        return INT32_MIN; // FISTP's integer indefinite
    return static_cast<std::int32_t>(pitch);
}

Result calculate(const Listener& listener, const Source& source) {
    Result r;
    // DSOUND 0x2950cd: the listener-relative position, stored as floats.
    Vec3 rel = source.position;
    if (source.mode != Mode::HeadRelative)
        rel = Vec3{rel.x - listener.position.x, rel.y - listener.position.y, rel.z - listener.position.z};
    // DSOUND 0x296a42: normalised in place, the length returned: 0 for the
    // zero vector; FLT_MAX, the vector left as it is, when a component is
    // exactly FLT_MAX (the library's "infinitely far").
    constexpr float kFar = std::numeric_limits<float>::max();
    if (rel.x == kFar || rel.y == kFar || rel.z == kFar) {
        r.distance = kFar;
    } else if (rel.x != 0.0f || rel.y != 0.0f || rel.z != 0.0f) {
        const double len = std::sqrt(static_cast<double>(rel.x) * rel.x + static_cast<double>(rel.y) * rel.y +
                                     static_cast<double>(rel.z) * rel.z);
        const double inv = 1.0 / len;
        rel = Vec3{static_cast<float>(inv * rel.x), static_cast<float>(inv * rel.y),
                   static_cast<float>(inv * rel.z)};
        r.distance = static_cast<float>(len);
    }
    r.direction = rel;
    r.distanceMillibels = distanceAttenuation(r.distance, source, listener.rolloffFactor);

    // DSOUND 0x29554c: the speed along the direction (velocities relative to
    // the listener's unless head-relative; the differences stay on the x87
    // stack, so they are not rounded to float), z, then y, then x, scaled by
    // the factors.
    double vx = source.velocity.x;
    double vy = source.velocity.y;
    double vz = source.velocity.z;
    if (source.mode != Mode::HeadRelative) {
        vx -= listener.velocity.x;
        vy -= listener.velocity.y;
        vz -= listener.velocity.z;
    }
    const double along = vz * rel.z + vy * rel.y + vx * rel.x;
    // Kept on the x87 stack (not stored as a float) before the range checks.
    const double speed = static_cast<double>(listener.distanceFactor) * source.distanceFactor * along *
                         source.dopplerFactor * listener.dopplerFactor;
    r.dopplerPitch = dopplerPitch(speed);

    // OpenMA (inferred): constant-power pan over the four 3D bins from the
    // direction in the listener's horizontal plane. Head-relative voices
    // use the fixed axes, as DSOUND 0x295745 does.
    Vec3 front{0.0f, 0.0f, 1.0f};
    Vec3 top{0.0f, 1.0f, 0.0f};
    if (source.mode != Mode::HeadRelative) {
        front = listener.front.normalized();
        top = listener.top.normalized();
    }
    const Vec3 right = top.cross(front).normalized();
    // In double, so that an unnormalised FLT_MAX direction cannot overflow;
    // a NaN or degenerate orientation counts as ahead, never as a NaN gain.
    const auto along3 = [&rel](const Vec3& axis) {
        return static_cast<double>(rel.x) * axis.x + static_cast<double>(rel.y) * axis.y +
               static_cast<double>(rel.z) * axis.z;
    };
    double f = along3(front);
    double s = along3(right);
    const double h = std::sqrt(f * f + s * s);
    if (h > 1e-6 && std::isfinite(h)) {
        f = std::clamp(f / h, -1.0, 1.0);
        s = std::clamp(s / h, -1.0, 1.0);
    } else {
        f = 1.0; // on the listener or straight above/below: ahead, as DSOUND's azimuth 0
        s = 0.0;
    }
    const auto wf = static_cast<float>(0.5 * (1.0 + f));
    const auto wr = static_cast<float>(0.5 * (1.0 + s));
    r.panMillibels = {gainToMillibels(std::sqrt(wf * (1.0f - wr))), gainToMillibels(std::sqrt(wf * wr)),
                      gainToMillibels(std::sqrt((1.0f - wf) * (1.0f - wr))),
                      gainToMillibels(std::sqrt((1.0f - wf) * wr))};
    return r;
}

} // namespace ma::audio::ds3d
