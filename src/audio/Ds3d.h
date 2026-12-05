#pragma once

// DirectSound 3D: the rules by which the Xbox's DirectSound turns a 3D
// voice's position and velocity, the listener and the 3D settings into the
// voice's attenuation, pitch and speaker panning.
//
// DirectSound is a library linked into the executable, which OpenMA replaces
// (class O). The distance attenuation and the doppler shift follow the
// library's own code in the retail executable (cited "DSOUND 0x..."), with
// its x87 intermediates computed in double; the speaker panning is OpenMA's
// (inferred): the original selects HRTF filter pairs from the source's
// azimuth and elevation (DSOUND 0x295745, 0x29560e) and splits front, rear
// and centre by tables (DSOUND 0x295382, 0x29546e), which is not reproduced.

#include "core/Math.h"

#include <array>
#include <cstdint>
#include <span>

namespace ma::audio::ds3d {

// DS3DMODE_*: the processing mode of a 3D voice.
enum class Mode : std::uint32_t { Normal = 0, HeadRelative = 1, Disable = 2 };

inline constexpr float kDefaultMinDistance = 1.0f;   // DS3D_DEFAULTMINDISTANCE
inline constexpr float kDefaultMaxDistance = 1.0e9f; // DS3D_DEFAULTMAXDISTANCE
inline constexpr float kSpeedOfSound = 343.0f;       // DSOUND 0x29d45c, metres per second

// MA 0x33daf8: the rolloff curve MA 0x30d00 SoundVoice::BindResource gives
// every 3D voice (IDirectSoundBuffer_SetRolloffCurve, 16 points). 0.25 is
// missing and 0.1875 stands where it belongs; reproduced as it is.
inline constexpr std::array<float, 16> kGameRolloffCurve = {
    1.0f, 0.9375f, 0.875f, 0.8125f, 0.75f,   0.6875f, 0.625f,  0.5625f,
    0.5f, 0.4375f, 0.375f, 0.3125f, 0.1875f, 0.125f,  0.0625f, 0.0f};

// The listener (DS3DLISTENER) and a voice's 3D settings (DS3DBUFFER, with the
// Xbox's per-voice factors and rolloff curve).
struct Listener {
    Vec3 position;
    Vec3 velocity;
    Vec3 front{0.0f, 0.0f, 1.0f};
    Vec3 top{0.0f, 1.0f, 0.0f};
    float distanceFactor = 1.0f; // DS3D_DEFAULTDISTANCEFACTOR
    float rolloffFactor = 1.0f;  // DS3D_DEFAULTROLLOFFFACTOR
    float dopplerFactor = 1.0f;  // DS3D_DEFAULTDOPPLERFACTOR
};

struct Source {
    Vec3 position;
    Vec3 velocity;
    float minDistance = kDefaultMinDistance;
    float maxDistance = kDefaultMaxDistance;
    Mode mode = Mode::Normal;
    float distanceFactor = 1.0f;
    float rolloffFactor = 1.0f;
    float dopplerFactor = 1.0f;
    std::span<const float> rolloffCurve; // empty: inverse-distance rolloff
    bool muteAtMaxDistance = false;      // DSBCAPS_MUTE3DATMAXDISTANCE
};

// DSOUND 0x294f04: a linear gain in millibels: -10000 for gain <= 0, 0 for
// gain >= 1, else trunc((float)(2000 * log10(gain))). Not clamped below.
std::int32_t gainToMillibels(float gain);

// DSOUND 0x294e86: the inverse-distance rolloff in millibels for
// x = (distance / minDistance - 1) * rolloff: 0 for x < 0, else
// trunc((float)(-2000 * log10(1 + x))).
std::int32_t inverseDistanceMillibels(float x);

// DSOUND 0x295120: the distance attenuation in millibels. 0 up to the
// minimum distance; with muteAtMax -10000 from the maximum distance on;
// beyond the maximum the distance is the maximum. With a rolloff curve of N
// points, the points lie at minDistance + (k + 1) * (max - min) / N and the
// gain is 1 at minDistance, linear between points (a NaN gain, as from a
// zero-width range, gives INT32_MIN like the library); without one, the
// inverse-distance rule scaled by the listener's and the voice's rolloff
// factors.
std::int32_t distanceAttenuation(float distance, const Source& source, float listenerRolloffFactor);

// DSOUND 0x29554c and 0x296ab3: the doppler shift in 1/4096 octave for the
// speed `x` (metres per second, positive when source and listener move
// apart, already scaled by the distance and doppler factors; the original
// keeps it on the x87 stack, so it is a double here): 0 for x == 0; -32767
// at or above 343 (the library's sentinel for "as low as it goes", not an
// octave); +4096 at or below -343; otherwise
// round(4096 * log2((float)(1 - x / 343))), which falls below -4096 as x
// nears 343. A NaN speed gives INT32_MIN, as FISTP stores it.
std::int32_t dopplerPitch(double x);
inline constexpr std::int32_t kDopplerPitchAtSpeedOfSound = -32767;

// The result of the 3D calculation for one voice.
struct Result {
    Vec3 direction; // unit vector listener -> source (zero when on the listener)
    float distance = 0.0f;
    std::int32_t distanceMillibels = 0;
    std::int32_t dopplerPitch = 0; // 1/4096 octave
    // OpenMA's (inferred) speaker pan as millibels for the 3D mix bins:
    // front-left, front-right, back-left, back-right; constant power.
    std::array<std::int32_t, 4> panMillibels{};
};

// The whole calculation for a voice in Normal or HeadRelative mode (the
// caller skips Disable). DSOUND 0x2950cd: the listener-relative position
// (the voice's own in head-relative mode) normalised, its length the
// distance (DSOUND 0x296a42: a component of exactly FLT_MAX makes the
// distance FLT_MAX and leaves the vector as it is); then distance
// attenuation and doppler.
Result calculate(const Listener& listener, const Source& source);

} // namespace ma::audio::ds3d
