#pragma once

// mgSound's sound manager (MA 0x0002d7d0-0x0002f9d0; local/re/maps/audio.md
// 3): the one object (0xb8 bytes, Game+0x10) through which the game plays
// sounds. It owns
//
//   * the DirectSound object, here the audio module's Mixer, which has the
//     Xbox DirectSound's semantics (+0x44; null while sound is off: almost
//     every function checks it first);
//   * three pools of voices made at Init, 4 "mix" voices (3D submixes), 60 3D
//     voices and 174 2D voices, handed out by priority (SoundVoice.h);
//   * the sound resources by the CRC of their lower-cased path: every entry of
//     the loaded .d1Bank wave banks, and loose WAV files loaded on demand;
//   * the open streams (music, voice-over) and a pool of DirectSound streams
//     they reuse; a thread updates the streams every 33 ms under the sound
//     lock (the original's critical section 0x3674f4);
//   * the master volume of each volume type (SFX 0, Speech 1, Music 2), the
//     listener, the ducking count.
//
// OpenMA: the mixer, the game's file manager and the console's audio
// configuration are given before Init (setMixer, setFileManager,
// setXboxAudioConfig); the original asked DirectSound, its own file system
// singleton and XAPI.

#include "audio/Mixer.h"
#include "core/Vector.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <list>
#include <memory>
#include <mutex>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <vector>

namespace ma {
class Transform;
}
namespace ma::vfs {
class FileManager;
}

namespace ma::engine {

namespace mem {
struct Heap;
}

class SoundResource;
class SoundStream;
class SoundVoice;
class WaveBank;
class WaveBankBase;
struct WaveBankEntry;

// One packet slot of a WAVEBank stream (12 bytes; 4 per stream).
struct StreamPacket {
    // +0x00: the XMEDIAPACKET status word, written by the file reads and by
    // DirectSound as the packet plays (audio::kPacketPending while in flight).
    std::shared_ptr<audio::PacketStatus> status = std::make_shared<audio::PacketStatus>(0u);
    std::uint32_t state = 0; // +0x04: kPacketFree, kPacketRead (or 0 once the data ended)
    std::uint32_t size = 0;  // +0x08: the bytes the packet holds
};
inline constexpr std::uint32_t kPacketFree = 0xadeadcab; // to be read
inline constexpr std::uint32_t kPacketRead = 0xdeadbeef; // read issued, to be submitted
inline constexpr std::uint32_t kStreamPackets = 4;

// A DirectSound stream kept for reuse (0x14 bytes, made by
// SoundMgr::acquireDSStream), with its packet slots once a stream used it.
struct DSStreamPoolEntry {
    bool inUse = false;                                              // +0x00
    audio::VoiceHandle stream = 0;                                   // +0x04
    std::uint32_t packetCount = 0;                                   // +0x08
    std::uint32_t channels = 0;                                      // +0x0c
    std::unique_ptr<std::array<StreamPacket, kStreamPackets>> packets; // +0x10

    // MA 0x0002dde0 DSStreamPoolEntry::Flush: Discontinuity, resume when
    // paused, an asynchronous FlushEx, wait until it no longer plays, free.
    void flush(audio::Mixer& mixer);
};

class SoundMgr {
public:
    // The voice types (SoundVoice::type) and the pools' sizes.
    static constexpr std::int32_t kVoice2D = 1;
    static constexpr std::int32_t kVoice3D = 2;
    static constexpr std::int32_t kVoiceMix = 3;
    static constexpr int kMixVoices = 4;
    static constexpr int k3DVoices = 60;
    static constexpr int k2DVoices = 174;
    // The volume types (the `Volume Type` attribute of the sound events).
    static constexpr std::int32_t kVolumeSfx = 0;
    static constexpr std::int32_t kVolumeSpeech = 1;
    static constexpr std::int32_t kVolumeMusic = 2;
    // PauseAll's mask.
    static constexpr std::uint32_t kPauseStreams = 0x1;
    static constexpr std::uint32_t kPauseVoices = 0x2;
    // The stream thread's period (Sleep(0x21)).
    static constexpr int kStreamThreadMs = 33;

    // MA 0x0002f9d0 SoundMgr::SoundMgr
    SoundMgr();
    // MA 0x0002f430 SoundMgr::~SoundMgr
    ~SoundMgr();
    SoundMgr(const SoundMgr&) = delete;
    SoundMgr& operator=(const SoundMgr&) = delete;

    // --- OpenMA: what the original took from the system ----------------------
    // The mixer Init "creates" as its DirectSound object (DirectSoundCreate
    // fails without one).
    void setMixer(std::shared_ptr<audio::Mixer> mixer) { m_mixer = std::move(mixer); }
    // The game's file manager (the original's FileManager singleton): the
    // effects image, loose files and the banks are read through it.
    void setFileManager(vfs::FileManager* files) { m_files = files; }
    vfs::FileManager* fileManager() const { return m_files; }
    // What XGetAudioFlags and XGetAVPack return (Init's digital-output test):
    // by default a console set to stereo, which has no digital output.
    void setXboxAudioConfig(std::uint32_t audioFlags, std::uint32_t avPack) {
        m_audioFlags = audioFlags;
        m_avPack = avPack;
    }
    // Whether Init starts the stream thread (default true). Without it the
    // streams are updated by runStreamUpdates (tests, a fixed-rate job).
    void setStreamThreadEnabled(bool enabled) { m_streamThreadEnabled = enabled; }
    // One pass of the stream thread's loop (MA 0x0002e630 without the sleep):
    // every stream's Update under the sound lock.
    void runStreamUpdates();
    // The game time the streams' fades read (OpenMA: published by update()
    // from the game's timer, see docs/parity/E02-sound.md).
    double streamClock() const { return m_streamClock.load(std::memory_order_relaxed); }
    void publishStreamClock(double seconds) { m_streamClock.store(seconds, std::memory_order_relaxed); }

    // --- The original's API -----------------------------------------------
    // MA 0x0002d7d0 SoundMgr::Lock, 0x0002d7f0 SoundMgr::Unlock: the sound
    // lock (recursive), only while there is a DirectSound object.
    void lock();
    void unlock();
    // MA 0x0002d810 SoundMgr::GetDirectSound
    audio::Mixer* directSound() const { return m_directSound; }
    // MA 0x0002d820 SoundMgr::GetListenerPosition (false without DirectSound)
    bool getListenerPosition(Vec3* out) const;
    // MA 0x0002d850 SoundMgr::GetListenerVelocity
    bool getListenerVelocity(Vec3* out) const;
    // MA 0x0002d880 SoundMgr::EndFrameStats: the frame's play counts to last
    // frame's, the five sound stopwatches reset.
    void endFrameStats();

    // MA 0x0002da40 SoundMgr::NewResource: a resource owned by this manager
    // (from the "SoundMgr" heap), not registered.
    SoundResource* newResource();
    // MA 0x0002de40 SoundMgr::AllocVoice: a voice of the type (1 2D, 2 3D, 3
    // mix) for the priority (SoundMgr::AllocMixVoice 0x0002dcd0,
    // Alloc3DVoice 0x0002dab0, Alloc2DVoice 0x0002dbc0).
    bool allocVoice(std::int32_t type, std::int32_t priority, SoundVoice** out);
    bool allocMixVoice(std::int32_t priority, SoundVoice** out);
    bool alloc3DVoice(std::int32_t priority, SoundVoice** out);
    bool alloc2DVoice(std::int32_t priority, SoundVoice** out);

    // MA 0x0002de90 SoundMgr::SetListenerPosition (deferred until Update)
    bool setListenerPosition(const Vec3* position);
    // MA 0x0002df10 SoundMgr::SetListenerVelocity
    bool setListenerVelocity(const Vec3* velocity);
    // MA 0x0002df90 SoundMgr::SetListenerOrientation: the front and top
    // vectors of the camera's transform (Transform::GetPosDir).
    bool setListenerOrientation(Transform& transform);
    // MA 0x0002e030 SoundMgr::SetDopplerFactor: only 0 < factor < 10.
    bool setDopplerFactor(float factor);
    // MA 0x0002e090 SoundMgr::SetGlobalHeadroom: -42..0 dB in 6 dB steps on
    // the six speaker bins.
    bool setGlobalHeadroom(std::int32_t decibels);
    // MA 0x0002e140 SoundMgr::DownloadEffectsImage
    bool downloadEffectsImage(std::string_view path);
    // MA 0x0002e210 SoundMgr::ReleaseDSStream: the pooled stream back to the
    // pool (flushed).
    void releaseDSStream(audio::VoiceHandle stream);
    // MA 0x0002e250 SoundMgr::DestroyWaveBanks
    void destroyWaveBanks();
    // MA 0x0002e2e0 SoundMgr::Update (once per game frame): voices that
    // stopped are released, the playing ones attenuated; the pools' high
    // marks; CommitDeferredSettings and DirectSoundDoWork.
    bool update();
    // MA 0x0002e420 SoundMgr::PauseAll
    bool pauseAll(bool pause, std::uint32_t what);
    // MA 0x0002e4b0 SoundMgr::DuckAll, 0x0002e540 SoundMgr::UnduckAll
    bool duckAll();
    bool unduckAll();
    // MA 0x0002e5e0 SoundMgr::DestroyAllStreams
    void destroyAllStreams();
    // MA 0x0002e6a0 SoundMgr::StartStreamThread
    void startStreamThread();
    // MA 0x0002e6e0 SoundMgr::GetMasterVolume (0 for a type never set)
    std::int32_t masterVolume(std::int32_t type) const;
    // MA 0x0002e730 SoundMgr::FindResource (null for hash 0)
    SoundResource* findResource(std::uint32_t hash) const;
    // MA 0x0002e780 SoundMgr::FreeAllResources
    void freeAllResources();
    // MA 0x0002e7f0 SoundMgr::DestroyVoicePools
    bool destroyVoicePools();
    // MA 0x0002e9c0 SoundMgr::DestroyDSStreamPool
    void destroyDSStreamPool();
    // MA 0x0002ea90 SoundMgr::UnregisterStream
    bool unregisterStream(SoundStream* stream);
    // MA 0x0002eb00 SoundMgr::UnregisterWaveBank
    bool unregisterWaveBank(WaveBankBase* bank);
    // MA 0x0002ebb0 SoundMgr::RemoveActiveVoice
    bool removeActiveVoice(SoundVoice* voice);
    // MA 0x0002ede0 SoundMgr::CreateStream: a stream of a bank entry, or of a
    // loose file (WAVEBank stream, then WMA stream).
    bool createStream(std::string_view name, std::int32_t volumeType, SoundStream** out);
    // MA 0x0002f070 SoundMgr::AcquireDSStream
    DSStreamPoolEntry* acquireDSStream(const audio::WaveFormat& format, std::uint32_t packetCount);
    // MA 0x0002f1a0 SoundMgr::CreateWaveBank
    WaveBank* createWaveBank();
    // MA 0x0002f230 SoundMgr::Shutdown
    bool shutdown();
    // MA 0x0002f330 SoundMgr::RemoveResource: forgets the resource.
    void removeResource(SoundResource* resource);
    // MA 0x0002f4f0 SoundMgr::Init
    bool init();
    // MA 0x0002f610 SoundMgr::PlaySample(name, volumeType, voiceType,
    // priority, out): a voice of the type with the sample bound, waiting for
    // its first Play.
    bool playSample(const char* name, std::int32_t volumeType, std::int32_t voiceType, std::int32_t priority,
                    SoundVoice** out);
    // MA 0x0002f730 SoundMgr::SetMasterVolume: the type's volume, applied to
    // its live streams and voices. Returns false whatever happens, as the
    // original.
    bool setMasterVolume(std::int32_t type, std::int32_t volume);
    // MA 0x0002f7f0 SoundMgr::RegisterBankEntry (the bank's ForEachEntry
    // callback; `context` is the manager).
    static bool registerBankEntry(WaveBankBase* bank, const WaveBankEntry* entry, void* context);
    // MA 0x0002f920 SoundMgr::LoadWaveBank
    bool loadWaveBank(std::string_view path);

    // --- State (tests and the debug overlay) ---------------------------------
    mem::Heap* heap() const { return m_heap; }
    bool digitalOutput() const { return m_digitalOutput; }
    std::int32_t duckCount() const { return m_duckCount; }
    std::int32_t globalHeadroom() const { return m_globalHeadroom; }
    float dopplerFactor() const { return m_dopplerFactor; }
    float distanceFactor() const { return m_distanceFactor; }
    float rolloffFactor() const { return m_rolloffFactor; }
    const Vec3& listenerFront() const { return m_listenerFront; }
    const Vec3& listenerTop() const { return m_listenerTop; }
    std::uint32_t unknown68() const { return m_unknown68; }
    // The pools' high marks (mix, 3D, 2D).
    std::array<std::int32_t, 3> highWaterMarks() const { return {m_mixHighWater, m_3dHighWater, m_2dHighWater}; }
    // The frame's 2D and 3D play counts, and last frame's.
    std::int32_t plays2D() const { return m_plays2D; }
    std::int32_t plays3D() const { return m_plays3D; }
    std::int32_t lastPlays2D() const { return m_lastPlays2D; }
    std::int32_t lastPlays3D() const { return m_lastPlays3D; }
    SoundVoice* poolVoice(std::int32_t type, int index) const;
    const std::list<SoundVoice*>& activeVoices() const { return m_activeVoices; }
    const std::list<SoundStream*>& streams() const { return m_streams; }
    const std::list<WaveBankBase*>& waveBanks() const { return m_waveBanks; }
    std::size_t resourceCount() const { return m_resources.size(); }
    std::size_t dsStreamPoolSize() const { return m_dsStreamPool.size(); }
    bool streamThreadRunning() const { return m_streamThread.joinable(); }

private:
    friend class SoundVoice;

    // MA 0x0002d8e0 SoundMgr::CreateVoicePools
    bool createVoicePools();
    // MA 0x0002e630 SoundMgr::StreamThreadProc
    void streamThreadProc();
    bool allocFromPool(std::vector<std::unique_ptr<SoundVoice>>& pool, std::int32_t& highWater,
                       std::int32_t priority, SoundVoice** out);

    std::list<SoundStream*> m_streams;                      // +0x00, guarded by the sound lock
    std::list<WaveBankBase*> m_waveBanks;                   // +0x04
    // +0x08, volume type -> 0..0xffff. Both hash maps are STLport hash_maps
    // in the original (operator[] MA 0x0002f3c0, shared by the two).
    std::unordered_map<std::int32_t, std::int32_t> m_masterVolumes;
    mem::Heap* m_heap = nullptr;                            // +0x1c "SoundMgr"
    Vec3 m_listenerPosition;                                // +0x20
    Vec3 m_listenerFront{0.0f, 0.0f, 1.0f};                 // +0x2c
    Vec3 m_listenerTop{0.0f, 1.0f, 0.0f};                   // +0x38
    audio::Mixer* m_directSound = nullptr;                  // +0x44
    std::thread m_streamThread;                             // +0x48
    std::list<std::unique_ptr<DSStreamPoolEntry>> m_dsStreamPool; // +0x4c
    std::unordered_map<std::uint32_t, SoundResource*> m_resources; // +0x50, owned
    std::list<SoundVoice*> m_activeVoices;                  // +0x64
    std::uint32_t m_unknown68 = 0x11;                       // +0x68, set by the constructor, read by nothing found
    std::vector<std::unique_ptr<SoundVoice>> m_mixVoices;   // +0x6c
    std::vector<std::unique_ptr<SoundVoice>> m_3dVoices;    // +0x70
    std::vector<std::unique_ptr<SoundVoice>> m_2dVoices;    // +0x74
    std::int32_t m_duckCount = 0;                           // +0x78
    std::int32_t m_mixHighWater = 0;                        // +0x7c
    std::int32_t m_3dHighWater = 0;                         // +0x80
    std::int32_t m_2dHighWater = 0;                         // +0x84
    std::int32_t m_plays2D = 0;                             // +0x88
    std::int32_t m_plays3D = 0;                             // +0x8c
    std::int32_t m_lastPlays2D = 0;                         // +0x90
    std::int32_t m_lastPlays3D = 0;                         // +0x94
    bool m_digitalOutput = false;                           // +0x98
    Vec3 m_listenerVelocity;                                // +0x9c
    float m_distanceFactor = 1.0f;                          // +0xa8
    float m_rolloffFactor = 1.0f;                           // +0xac
    float m_dopplerFactor = 1.0f;                           // +0xb0
    std::int32_t m_globalHeadroom = 0;                      // +0xb4, dB

    // The critical section 0x3674f4 and the thread's stop flag 0x3674f0
    // (globals in the original).
    std::recursive_mutex m_lockMutex;
    std::atomic<bool> m_stopStreamThread{false};

    // OpenMA
    std::shared_ptr<audio::Mixer> m_mixer;
    vfs::FileManager* m_files = nullptr;
    std::uint32_t m_audioFlags = 0;
    std::uint32_t m_avPack = 6; // XC_AV_PACK_STANDARD
    bool m_streamThreadEnabled = true;
    std::atomic<double> m_streamClock{0.0};
};

} // namespace ma::engine
