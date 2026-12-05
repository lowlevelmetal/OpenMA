#pragma once

// A pooled DirectSound buffer that plays one sound resource (vtable 0x2e9ae8,
// 0x90 bytes, constructor 0x30b60; local/re/maps/audio.md 3.3). SoundMgr makes
// all of them at Init, one buffer each, and hands them out by priority:
//
//   * type 1, 2D: plain buffer, explicit speaker levels (SetMixBinLevels),
//     optional manual distance attenuation (the LFE layers);
//   * type 2, 3D: DSBCAPS_CTRL3D, the game's rolloff curve and the 3D mix
//     bins set on every bind;
//   * type 3, mix: DSBCAPS_CTRL3D | DSBCAPS_MIXIN, a 3D submix other voices
//     are routed into (SetOutputMixVoice); it never plays itself.
//
// A voice is a Subject: whoever holds it observes it and is told (event 0)
// when the voice is released, also when the manager steals it for a sound
// of higher priority.

#include "audio/Mixer.h"
#include "core/Vector.h"
#include "engine/scene/Subject.h"

#include <cstdint>

namespace ma::engine {

class SoundMgr;
class SoundResource;

class SoundVoice : public Subject {
public:
    // The flag word (+0x08).
    static constexpr std::uint32_t kAllocated = 0x1;
    static constexpr std::uint32_t kReleaseRequested = 0x2; // Release before it played: release once stopped
    static constexpr std::uint32_t kFlag4 = 0x4;            // released by Update once stopped and started (no setter found)
    static constexpr std::uint32_t kPendingStart = 0x8;     // bound, Play not called yet
    static constexpr std::uint32_t kLooping = 0x10;
    static constexpr std::uint32_t kDucked = 0x20;
    static constexpr std::uint32_t kLoopRegion = 0x200; // the resource has loop points
    static constexpr std::uint32_t kRoutedToMix = 0x400;
    static constexpr std::uint32_t kManualAttenuation = 0x800;
    static constexpr std::uint32_t kPcm = 0x1000;
    static constexpr std::uint32_t kAdpcm = 0x2000;
    static constexpr std::uint32_t kStopIssued = 0x8000;

    // MA 0x00030b60 SoundVoice::SoundVoice(owner, type): Subject, the fields
    // reset, the buffer of the type made (CreateBuffer).
    SoundVoice(SoundMgr* owner, std::int32_t type);
    // slot 0 MA 0x00030f60 (deleting), MA 0x00030bd0 SoundVoice::~SoundVoice:
    // Release(0), the buffer released.
    ~SoundVoice() override;
    // Slots 1-3 are Subject's.

    // MA 0x0002ff90 SoundVoice::IsAllocated, 0x0002ffa0 MarkAllocated (the
    // flags become exactly kAllocated), 0x0002ffb0 IsPendingStart, 0x0002ffc0
    // SetPendingStart, 0x0002ffd0 (flag 4), 0x0002ffe0 IsReleaseRequested.
    bool isAllocated() const { return (m_flags & kAllocated) != 0; }
    void markAllocated() { m_flags = kAllocated; }
    bool isPendingStart() const { return (m_flags & kPendingStart) != 0; }
    bool setPendingStart() {
        m_flags |= kPendingStart;
        return true;
    }
    bool testFlag4() const { return (m_flags & kFlag4) != 0; }
    bool isReleaseRequested() const { return (m_flags & kReleaseRequested) != 0; }
    // MA 0x0002fff0 SoundVoice::EnableManualAttenuation: 2D voices only.
    bool enableManualAttenuation();
    // MA 0x00030010 SoundVoice::SetPriority, 0x00030020 GetPriority
    bool setPriority(std::int32_t priority) {
        m_priority = priority;
        return true;
    }
    std::int32_t priority() const { return m_priority; }
    // MA 0x00030030: a call into the resource whose result is dropped (a
    // debug print compiled out); nothing to do.
    void notifyChanged() const {}
    // MA 0x00030050 SoundVoice::Reset
    void reset();
    // MA 0x00030130 SoundVoice::Play: from the start, looping when set; the
    // manager's play count of the type.
    bool play();
    // MA 0x000301e0 SoundVoice::Stop
    bool stop();
    // MA 0x00030240 SoundVoice::IsPlaying (a mix voice always is)
    bool isPlaying() const;
    // MA 0x00030280 SoundVoice::IsPaused
    bool isPaused() const;
    // MA 0x000302c0 SoundVoice::Set3DMode: 0 off, 1 normal, 2 head-relative.
    bool set3DMode(std::int32_t mode);
    // MA 0x00030340 SoundVoice::Release (the argument is unused): back to the
    // pool, the holder told; before allocation only marks the request.
    bool release(std::int32_t unused = 1);
    // MA 0x00030480 SoundVoice::SetLooping, 0x000304a0 ClearLooping
    bool setLooping();
    bool clearLooping();
    // MA 0x000304c0 SoundVoice::SetHeadroom: 0..10000 mB.
    bool setHeadroom(std::int32_t millibels);
    // MA 0x000304f0 SoundVoice::SetMixBinLevels: the six speaker levels of a
    // 2D voice (0..0xffff).
    bool setMixBinLevels(std::int32_t frontLeft, std::int32_t frontRight, std::int32_t center,
                         std::int32_t lowFrequency, std::int32_t backLeft, std::int32_t backRight);
    // MA 0x00030610 SoundVoice::SetVolume (the event's volume, 0..0xffff)
    bool setVolume(std::int32_t volume);
    // MA 0x00030690 SoundVoice::SetMasterVolume (its volume type's)
    bool setMasterVolume(std::int32_t volume);
    // MA 0x00030710 SoundVoice::SetVolumeType
    bool setVolumeType(std::int32_t type);
    // MA 0x00030740 SoundVoice::SetOutputMixVoice: routed into a mix voice
    // (null: back out).
    bool setOutputMixVoice(SoundVoice* mixVoice);
    // MA 0x000307a0 SoundVoice::SetMinDistance, 0x00030800 SetMaxDistance
    bool setMinDistance(float distance);
    bool setMaxDistance(float distance);
    // MA 0x00030860 SoundVoice::SetVelocity, 0x00030900 SetPosition
    bool setVelocity(const Vec3& velocity);
    bool setPosition(const Vec3& position);
    // MA 0x000309b0 SoundVoice::CreateBuffer (from the constructor)
    bool createBuffer(std::int32_t type);
    // MA 0x00030a50 SoundVoice::UpdateManualAttenuation (from
    // SoundMgr::Update for playing voices)
    bool updateManualAttenuation();
    // Its volume before the ducking: the event volume times the master
    // volume, scaled down linearly over [min, max] by the FastLength3
    // distance to the listener.
    static std::int32_t attenuatedVolume(const Vec3& position, const Vec3& listener, float minDistance,
                                         float maxDistance, std::int32_t volume, std::int32_t masterVolume);
    // MA 0x00030c40 SoundVoice::Pause
    bool pause(bool pause);
    // MA 0x00030ca0 SoundVoice::Duck, 0x00030cd0 Unduck: -10 dB (volume >> 1).
    bool duck();
    bool unduck();
    // MA 0x00030d00 SoundVoice::BindResource: the resource's format and data
    // into the buffer.
    bool bindResource(SoundResource* resource);

    std::uint32_t flags() const { return m_flags; }
    std::int32_t masterVolume() const { return m_masterVolume; }
    std::int32_t volume() const { return m_volume; }
    std::int32_t volumeType() const { return m_volumeType; } // the getter MA 0x0002fba0 (shared)
    std::uint32_t sampleRate() const { return m_sampleRate; }
    std::int32_t durationMs() const { return m_durationMs; }
    const Vec3& position() const { return m_position; }
    float minDistance() const { return m_minDistance; }
    float maxDistance() const { return m_maxDistance; }
    std::int32_t mixBinLevel(int bin) const { return m_mixBinLevels[bin]; }
    std::int32_t type() const { return m_type; }
    std::int32_t mode3D() const { return m_3dMode; }
    const Vec3& velocity() const { return m_velocity; }
    SoundMgr* owner() const { return m_owner; }
    SoundResource* resource() const { return m_resource; }
    audio::VoiceHandle buffer() const { return m_buffer; }

    // OpenMA: the flag word as the game's code writes it directly.
    void setFlags(std::uint32_t flags) { m_flags = flags; }
    // OpenMA: the last volume sent to the buffer, in millibels (for tests and
    // the debug overlay; DirectSound has no getter the game used).
    std::int32_t lastMillibels() const { return m_lastMillibels; }

private:
    // IDirectSoundBuffer_SetVolume, remembering the value.
    bool applyMillibels(std::int32_t millibels);

    std::uint32_t m_flags = 0;                // +0x08
    std::int32_t m_masterVolume = 0xffff;     // +0x0c
    std::int32_t m_volume = 0;                // +0x10
    std::int32_t m_volumeType = 0;            // +0x14
    std::int32_t m_unknown18 = 0;             // +0x18
    std::int32_t m_unknown1c = 0x2000;        // +0x1c
    std::uint32_t m_sampleRate = 0;           // +0x20
    std::int32_t m_durationMs = 0;            // +0x24
    Vec3 m_position;                          // +0x28
    float m_minDistance = 1.0f;               // +0x34
    float m_maxDistance = 1.0e9f;             // +0x38
    std::int32_t m_mixBinLevels[6] = {0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff}; // +0x3c
    std::int32_t m_priority = 1;              // +0x54
    std::int32_t m_type = 0;                  // +0x58
    std::int32_t m_3dMode = 1;                // +0x5c
    std::int32_t m_unknown60 = 0xffff;        // +0x60
    std::int32_t m_coneInsideAngle = 360;     // +0x64, never sent
    std::int32_t m_coneOutsideAngle = 360;    // +0x68, never sent
    std::int32_t m_unknown6c = 0;             // +0x6c
    std::int32_t m_unknown70 = 0;             // +0x70
    float m_unknown74 = 1.0f;                 // +0x74
    Vec3 m_velocity;                          // +0x78
    SoundMgr* m_owner = nullptr;              // +0x84
    SoundResource* m_resource = nullptr;      // +0x88
    audio::VoiceHandle m_buffer = 0;          // +0x8c, the IDirectSoundBuffer
    std::int32_t m_lastMillibels = 0;         // OpenMA
};

} // namespace ma::engine
