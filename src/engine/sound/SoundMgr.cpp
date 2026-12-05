#include "engine/sound/SoundMgr.h"

#include "core/Crc32.h"
#include "core/Transform.h"
#include "engine/bootstrap/StaticObjects.h"
#include "engine/core/GameTimer.h"
#include "engine/core/Memory.h"
#include "engine/sound/SoundMemory.h"
#include "engine/sound/SoundResource.h"
#include "engine/sound/SoundStream.h"
#include "engine/sound/SoundVoice.h"
#include "engine/sound/WMAStream.h"
#include "engine/sound/WaveBank.h"
#include "engine/sound/WaveBankStream.h"
#include "vfs/FileManager.h"
#include "vfs/Path.h"
#include "vfs/StreamIO.h"

#include <chrono>
#include <string>

namespace ma::engine {

namespace {

// The stopwatch SoundMgr::Update times itself with (MA 0x367510).
Stopwatch& updateStopwatch() {
    return statics::soundStopwatches()[0];
}

} // namespace

// MA 0x0002dde0 DSStreamPoolEntry::Flush
void DSStreamPoolEntry::flush(audio::Mixer& mixer) {
    mixer.discontinuity(stream);
    if ((mixer.getStatus(stream) & audio::kStreamStatusPaused) != 0)
        mixer.pause(stream, audio::kPauseResume);
    mixer.flush(stream);
    while ((mixer.getStatus(stream) & audio::kStreamStatusPlaying) != 0) {
    }
    inUse = false;
}

// MA 0x0002f9d0 SoundMgr::SoundMgr: the lists and maps, the "SoundMgr" heap,
// the listener (at the origin, facing +Z with +Y up), distance, rolloff and
// doppler factors 1, and the default master volumes: SFX 0xc000, Speech
// 0xffff, Music 0x8000.
SoundMgr::SoundMgr() {
    mem::createHeap(0x7fffffff, "SoundMgr", &m_heap);
    m_stopStreamThread = false;
    setMasterVolume(kVolumeSfx, 0xc000);
    setMasterVolume(kVolumeSpeech, 0xffff);
    setMasterVolume(kVolumeMusic, 0x8000);
    m_duckCount = 0;
    m_unknown68 = 0x11;
}

// MA 0x0002f430 SoundMgr::~SoundMgr
SoundMgr::~SoundMgr() {
    shutdown();
}

// MA 0x0002d7d0 SoundMgr::Lock
void SoundMgr::lock() {
    if (m_directSound)
        m_lockMutex.lock();
}

// MA 0x0002d7f0 SoundMgr::Unlock
void SoundMgr::unlock() {
    if (m_directSound)
        m_lockMutex.unlock();
}

// MA 0x0002d820 SoundMgr::GetListenerPosition
bool SoundMgr::getListenerPosition(Vec3* out) const {
    if (!m_directSound || !out)
        return false;
    *out = m_listenerPosition;
    return true;
}

// MA 0x0002d850 SoundMgr::GetListenerVelocity (no DirectSound test)
bool SoundMgr::getListenerVelocity(Vec3* out) const {
    if (!out)
        return false;
    *out = m_listenerVelocity;
    return true;
}

// MA 0x0002d880 SoundMgr::EndFrameStats
void SoundMgr::endFrameStats() {
    m_lastPlays2D = m_plays2D;
    m_lastPlays3D = m_plays3D;
    m_plays2D = 0;
    m_plays3D = 0;
    auto& stopwatches = statics::soundStopwatches();
    stopwatches[1].reset();
    stopwatches[2].reset();
    stopwatches[3].reset();
    stopwatches[4].reset();
    stopwatches[0].reset();
}

// MA 0x0002d8e0 SoundMgr::CreateVoicePools: 4 mix, 60 3D and 174 2D voices,
// each with its buffer, in that order.
bool SoundMgr::createVoicePools() {
    m_mixVoices.clear();
    m_3dVoices.clear();
    m_2dVoices.clear();
    for (int i = 0; i < kMixVoices; ++i)
        m_mixVoices.push_back(std::make_unique<SoundVoice>(this, kVoiceMix));
    for (int i = 0; i < k3DVoices; ++i)
        m_3dVoices.push_back(std::make_unique<SoundVoice>(this, kVoice3D));
    for (int i = 0; i < k2DVoices; ++i)
        m_2dVoices.push_back(std::make_unique<SoundVoice>(this, kVoice2D));
    m_2dHighWater = 0;
    m_3dHighWater = 0;
    m_mixHighWater = 0;
    return true;
}

// MA 0x0002da40 SoundMgr::NewResource
SoundResource* SoundMgr::newResource() {
    return new SoundResource(this);
}

// MA 0x0002dab0 SoundMgr::Alloc3DVoice, 0x0002dbc0 Alloc2DVoice,
// 0x0002dcd0 AllocMixVoice (the same code on each pool):
//   1. the voice at the high mark when it is free (the mark moves on);
//   2. else the first free voice (the mark raised to its index, not past it);
//   3. else the first voice, in pool order, whose priority is at most the
//      one asked for, released (its holder is told) and taken.
bool SoundMgr::allocFromPool(std::vector<std::unique_ptr<SoundVoice>>& pool, std::int32_t& highWater,
                             std::int32_t priority, SoundVoice** out) {
    if (!m_directSound)
        return false;
    const auto size = static_cast<std::int32_t>(pool.size());
    if (highWater < size && !pool[static_cast<std::size_t>(highWater)]->isAllocated()) {
        *out = pool[static_cast<std::size_t>(highWater)].get();
        ++highWater;
        (*out)->markAllocated();
        (*out)->setPriority(priority);
        return true;
    }
    for (std::int32_t i = 0; i < size; ++i) {
        SoundVoice* voice = pool[static_cast<std::size_t>(i)].get();
        if (!voice->isAllocated()) {
            *out = voice;
            if (highWater <= i)
                highWater = i;
            voice->markAllocated();
            voice->setPriority(priority);
            return true;
        }
    }
    for (std::int32_t i = 0; i < size; ++i) {
        SoundVoice* voice = pool[static_cast<std::size_t>(i)].get();
        if (voice->priority() <= priority) {
            voice->release(1);
            *out = voice;
            voice->markAllocated();
            voice->setPriority(priority);
            return true;
        }
    }
    return false;
}

bool SoundMgr::alloc3DVoice(std::int32_t priority, SoundVoice** out) {
    return allocFromPool(m_3dVoices, m_3dHighWater, priority, out);
}

bool SoundMgr::alloc2DVoice(std::int32_t priority, SoundVoice** out) {
    return allocFromPool(m_2dVoices, m_2dHighWater, priority, out);
}

bool SoundMgr::allocMixVoice(std::int32_t priority, SoundVoice** out) {
    return allocFromPool(m_mixVoices, m_mixHighWater, priority, out);
}

// MA 0x0002de40 SoundMgr::AllocVoice
bool SoundMgr::allocVoice(std::int32_t type, std::int32_t priority, SoundVoice** out) {
    if (type == kVoiceMix)
        return allocMixVoice(priority, out);
    if (type == kVoice3D)
        return alloc3DVoice(priority, out);
    if (type == kVoice2D)
        return alloc2DVoice(priority, out);
    return false;
}

// MA 0x0002de90 SoundMgr::SetListenerPosition
bool SoundMgr::setListenerPosition(const Vec3* position) {
    if (!m_directSound || !position)
        return false;
    m_directSound->setListenerPosition(*position, audio::Apply::Deferred);
    m_listenerPosition = *position;
    return true;
}

// MA 0x0002df10 SoundMgr::SetListenerVelocity
bool SoundMgr::setListenerVelocity(const Vec3* velocity) {
    if (!m_directSound || !velocity)
        return false;
    m_directSound->setListenerVelocity(*velocity, audio::Apply::Deferred);
    m_listenerVelocity = *velocity;
    return true;
}

// MA 0x0002df90 SoundMgr::SetListenerOrientation
bool SoundMgr::setListenerOrientation(Transform& transform) {
    if (!m_directSound)
        return false;
    Vec3 front;
    Vec3 top;
    transform.getDirectionUp(&front, &top);
    m_directSound->setListenerOrientation(front, top, audio::Apply::Deferred);
    m_listenerFront = front;
    m_listenerTop = top;
    return true;
}

// MA 0x0002e030 SoundMgr::SetDopplerFactor
bool SoundMgr::setDopplerFactor(float factor) {
    if (!m_directSound)
        return false;
    if (!(factor > 0.0f) || !(factor < 10.0f))
        return false;
    m_directSound->setDopplerFactor(factor, audio::Apply::Deferred);
    m_dopplerFactor = factor;
    return true;
}

// MA 0x0002e090 SoundMgr::SetGlobalHeadroom: the headroom in 6 dB steps
// (decibels / -6, truncated) on bins 4, 5, 0, 1, 2, 3, in that order; the
// steps times -6 kept.
bool SoundMgr::setGlobalHeadroom(std::int32_t decibels) {
    if (!m_directSound)
        return false;
    if (decibels < -42 || decibels > 0)
        return false;
    const std::int32_t steps = decibels / -6;
    const auto headroom = static_cast<std::uint32_t>(steps);
    for (const std::uint32_t bin : {4u, 5u, 0u, 1u, 2u, 3u})
        if (!m_directSound->setMixBinHeadroom(bin, headroom))
            return false;
    m_globalHeadroom = steps * -6;
    return true;
}

// MA 0x0002e140 SoundMgr::DownloadEffectsImage: the DSP image read through
// the game's file system (read, whole file) and handed to DirectSound. The
// port has no DSP: the image is read and set aside (docs/parity/audio.md).
bool SoundMgr::downloadEffectsImage(std::string_view path) {
    bool ok = false;
    vfs::StreamIO stream;
    if (stream.open(m_files, path, vfs::StreamIO::kRead | vfs::StreamIO::kWholeFile)) {
        ok = m_directSound != nullptr;
        stream.close();
    }
    return ok;
}

// MA 0x0002e210 SoundMgr::ReleaseDSStream
void SoundMgr::releaseDSStream(audio::VoiceHandle stream) {
    for (const auto& entry : m_dsStreamPool) {
        if (entry->stream == stream) {
            if (m_directSound)
                entry->flush(*m_directSound);
            return;
        }
    }
}

// MA 0x0002e250 SoundMgr::DestroyWaveBanks
void SoundMgr::destroyWaveBanks() {
    const sound::OsUsageMark before = sound::osUsageMark();
    // Each bank's destructor takes it out of the list.
    while (!m_waveBanks.empty()) {
        WaveBankBase* bank = m_waveBanks.front();
        if (!bank) {
            m_waveBanks.pop_front(); // OpenMA: the original would loop forever
            continue;
        }
        delete bank;
    }
    sound::returnOsShrink(before, m_heap);
}

// MA 0x0002e2e0 SoundMgr::Update
bool SoundMgr::update() {
    bool ok = false;
    updateStopwatch().start(false);
    // OpenMA: the game time the stream thread's fades read.
    publishStreamClock(gameTimer().gameTime());
    if (m_directSound) {
        ok = true;
        for (auto it = m_activeVoices.begin(); it != m_activeVoices.end();) {
            SoundVoice* voice = *it;
            ++it;
            if (!voice->isAllocated())
                continue;
            if (!voice->isPlaying()) {
                if (voice->isReleaseRequested() || (voice->testFlag4() && !voice->isPendingStart()))
                    voice->release(1);
            } else {
                voice->updateManualAttenuation();
            }
        }
        m_2dHighWater = 0;
        m_3dHighWater = 0;
        m_mixHighWater = 0;
        for (std::int32_t i = 0; i < kMixVoices; ++i)
            if (m_mixVoices[static_cast<std::size_t>(i)]->isAllocated() && m_mixHighWater <= i)
                m_mixHighWater = i + 1;
        for (std::int32_t i = 0; i < k3DVoices; ++i)
            if (m_3dVoices[static_cast<std::size_t>(i)]->isAllocated() && m_3dHighWater <= i)
                m_3dHighWater = i + 1;
        for (std::int32_t i = 0; i < k2DVoices; ++i)
            if (m_2dVoices[static_cast<std::size_t>(i)]->isAllocated() && m_2dHighWater <= i)
                m_2dHighWater = i + 1;
        m_directSound->commitDeferredSettings();
        m_directSound->doWork();
    }
    updateStopwatch().stop();
    return ok;
}

// MA 0x0002e420 SoundMgr::PauseAll: the streams (bit 0, under the lock) and
// the allocated active voices (bit 1).
bool SoundMgr::pauseAll(bool pause, std::uint32_t what) {
    if (!m_directSound)
        return false;
    if ((what & kPauseStreams) != 0 && !m_streams.empty()) {
        std::lock_guard guard(m_lockMutex);
        for (SoundStream* stream : m_streams)
            stream->pause(pause);
    }
    if ((what & kPauseVoices) != 0) {
        for (auto it = m_activeVoices.begin(); it != m_activeVoices.end(); ++it)
            if ((*it)->isAllocated())
                (*it)->pause(pause);
    }
    return true;
}

// MA 0x0002e4b0 SoundMgr::DuckAll: on the first duck every stream and every
// allocated active voice is ducked; the count goes up. Returns false, as the
// original.
bool SoundMgr::duckAll() {
    if (!m_directSound)
        return false;
    if (m_duckCount == 0) {
        if (!m_streams.empty()) {
            std::lock_guard guard(m_lockMutex);
            for (SoundStream* stream : m_streams)
                stream->duck(true);
        }
        for (auto it = m_activeVoices.begin(); it != m_activeVoices.end(); ++it)
            if ((*it)->isAllocated())
                (*it)->duck();
    }
    ++m_duckCount;
    return false;
}

// MA 0x0002e540 SoundMgr::UnduckAll: the reverse when the count drops to 0.
bool SoundMgr::unduckAll() {
    if (!m_directSound || m_duckCount <= 0)
        return false;
    if (--m_duckCount == 0) {
        if (!m_streams.empty()) {
            std::lock_guard guard(m_lockMutex);
            for (SoundStream* stream : m_streams)
                stream->duck(false);
        }
        for (auto it = m_activeVoices.begin(); it != m_activeVoices.end(); ++it)
            if ((*it)->isAllocated())
                (*it)->unduck();
    }
    return true;
}

// MA 0x0002e5e0 SoundMgr::DestroyAllStreams: each stream deleted (its
// destructor closes it, which takes it out of the list), under the lock.
void SoundMgr::destroyAllStreams() {
    lock();
    while (!m_streams.empty()) {
        SoundStream* stream = m_streams.front();
        if (stream)
            delete stream;
        if (!m_streams.empty() && m_streams.front() == stream)
            m_streams.pop_front(); // OpenMA: a stream not open stays listed (the original loops forever)
    }
    unlock();
}

// MA 0x0002e630 SoundMgr::StreamThreadProc: every 33 ms, each stream's Update
// under the lock, until Shutdown asks it to stop.
void SoundMgr::streamThreadProc() {
    do {
        std::this_thread::sleep_for(std::chrono::milliseconds(kStreamThreadMs));
        runStreamUpdates();
    } while (!m_stopStreamThread.load());
}

void SoundMgr::runStreamUpdates() {
    lock();
    for (SoundStream* stream : m_streams)
        stream->update();
    unlock();
}

// MA 0x0002e6a0 SoundMgr::StartStreamThread
void SoundMgr::startStreamThread() {
    if (m_streamThread.joinable() || !m_streamThreadEnabled)
        return;
    // OpenMA: the stop flag is cleared before the thread starts (the
    // original's thread clears it itself, which races with Shutdown).
    m_stopStreamThread = false;
    m_streamThread = std::thread([this] { streamThreadProc(); });
}

// MA 0x0002e6e0 SoundMgr::GetMasterVolume
std::int32_t SoundMgr::masterVolume(std::int32_t type) const {
    const auto it = m_masterVolumes.find(type);
    return it == m_masterVolumes.end() ? 0 : it->second;
}

// MA 0x0002e730 SoundMgr::FindResource
SoundResource* SoundMgr::findResource(std::uint32_t hash) const {
    if (hash == 0)
        return nullptr;
    const auto it = m_resources.find(hash);
    return it == m_resources.end() ? nullptr : it->second;
}

// MA 0x0002e780 SoundMgr::FreeAllResources: until the map is empty, the
// first resource unloaded (which takes it out) and freed.
void SoundMgr::freeAllResources() {
    while (!m_resources.empty()) {
        SoundResource* resource = m_resources.begin()->second;
        if (!resource) {
            m_resources.erase(m_resources.begin()); // OpenMA: the original would loop forever
            continue;
        }
        resource->unload();
        delete resource;
    }
}

// MA 0x0002e7f0 SoundMgr::DestroyVoicePools
bool SoundMgr::destroyVoicePools() {
    if (!m_mixVoices.empty()) {
        for (auto& voice : m_mixVoices)
            voice.reset();
        for (auto& voice : m_3dVoices)
            voice.reset();
        for (auto& voice : m_2dVoices)
            voice.reset();
        m_mixVoices.clear();
        m_3dVoices.clear();
        m_2dVoices.clear();
        m_2dHighWater = 0;
        m_3dHighWater = 0;
        m_mixHighWater = 0;
    }
    freeAllResources();
    return true;
}

// MA 0x0002e9c0 SoundMgr::DestroyDSStreamPool: each pooled stream flushed
// when playing and waited for, released, its packets freed.
void SoundMgr::destroyDSStreamPool() {
    while (!m_dsStreamPool.empty()) {
        std::unique_ptr<DSStreamPoolEntry> entry = std::move(m_dsStreamPool.front());
        m_dsStreamPool.pop_front();
        if (m_directSound) {
            const std::uint32_t status = m_directSound->getStatus(entry->stream);
            if ((status & audio::kStreamStatusPlaying) != 0) {
                m_directSound->flush(entry->stream);
                while ((m_directSound->getStatus(entry->stream) & audio::kStreamStatusPlaying) != 0) {
                }
            }
            m_directSound->release(entry->stream);
        }
        entry->packets.reset();
    }
}

// MA 0x0002ea90 SoundMgr::UnregisterStream
bool SoundMgr::unregisterStream(SoundStream* stream) {
    if (!stream || m_streams.empty())
        return false;
    bool found = false;
    lock();
    for (auto it = m_streams.begin(); it != m_streams.end(); ++it) {
        if (*it == stream) {
            m_streams.erase(it);
            found = true;
            break;
        }
    }
    unlock();
    return found;
}

// MA 0x0002eb00 SoundMgr::UnregisterWaveBank
bool SoundMgr::unregisterWaveBank(WaveBankBase* bank) {
    const sound::OsUsageMark before = sound::osUsageMark();
    bool found = false;
    for (auto it = m_waveBanks.begin(); it != m_waveBanks.end(); ++it) {
        if (*it == bank) {
            m_waveBanks.erase(it);
            found = true;
            break;
        }
    }
    sound::returnOsShrink(before, m_heap);
    return found;
}

// MA 0x0002ebb0 SoundMgr::RemoveActiveVoice
bool SoundMgr::removeActiveVoice(SoundVoice* voice) {
    if (!voice)
        return false;
    for (auto it = m_activeVoices.begin(); it != m_activeVoices.end(); ++it) {
        if (*it == voice) {
            m_activeVoices.erase(it);
            return true;
        }
    }
    return false;
}

// MA 0x0002ede0 SoundMgr::CreateStream
bool SoundMgr::createStream(std::string_view name, std::int32_t volumeType, SoundStream** out) {
    const std::uint32_t hash = crc32::hashStringNoCase(name);
    if (SoundResource* resource = findResource(hash)) {
        // A bank entry: the bank's file (WaveBank+8, the only bank class),
        // the entry's offset, size and format.
        const auto* bank = static_cast<const WaveBank*>(resource->bank());
        const audio::WaveFormat format =
            resource->format() ? *resource->format() : audio::WaveFormat{}; // copied
        auto* stream = new WaveBankStream(this);
        std::shared_ptr<const RandomAccessFile> file = bank ? bank->file() : nullptr;
        if (!stream->open(file, resource->offset(), resource->size(), &format)) {
            delete stream;
            return false;
        }
        lock(); // OpenMA: the list is the stream thread's too
        m_streams.push_back(stream);
        unlock();
        stream->setVolumeType(volumeType);
        stream->setMasterVolume(masterVolume(volumeType));
        *out = stream;
        return true;
    }
    // A loose file: opened directly (CreateFileA on the absolute path).
    if (!m_files || !m_files->exists(name))
        return false;
    const std::string absolute = m_files->currentDirectory().makeAbsolute(name);
    std::shared_ptr<const RandomAccessFile> file = m_files->openDriveFile(absolute);
    if (!file)
        return false;
    SoundStream* stream = new WaveBankStream(this);
    if (!stream->open(file, 0, 0, nullptr)) {
        delete stream;
        stream = new WMAStream(this);
        if (!stream->open(file, 0, 0, nullptr)) {
            delete stream;
            return false; // CloseHandle
        }
    }
    stream->setVolumeType(volumeType);
    stream->setMasterVolume(masterVolume(volumeType));
    lock();
    m_streams.push_back(stream);
    unlock();
    *out = stream;
    return true;
}

// MA 0x0002f070 SoundMgr::AcquireDSStream: a free pooled stream with the
// packet count and channel count, re-formatted; or a new one.
DSStreamPoolEntry* SoundMgr::acquireDSStream(const audio::WaveFormat& format, std::uint32_t packetCount) {
    if (!m_directSound)
        return nullptr;
    const audio::WaveFormat dsFormat = format.formatTag == audio::kFormatXboxAdpcm
                                           ? audio::WaveFormat::xboxAdpcm(format.channels, format.samplesPerSec)
                                           : audio::WaveFormat::pcm(format.channels, format.samplesPerSec,
                                                                    format.bitsPerSample);
    for (const auto& entry : m_dsStreamPool) {
        if (!entry->inUse && entry->packetCount == packetCount && entry->channels == format.channels) {
            m_directSound->setFormat(entry->stream, dsFormat);
            entry->inUse = true;
            return entry.get();
        }
    }
    audio::StreamDesc desc;
    desc.maxAttachedPackets = packetCount;
    desc.format = dsFormat;
    const audio::VoiceHandle stream = m_directSound->createStream(desc);
    if (stream == 0)
        return nullptr;
    auto entry = std::make_unique<DSStreamPoolEntry>();
    entry->inUse = true;
    entry->packetCount = packetCount;
    entry->channels = format.channels;
    entry->stream = stream;
    m_dsStreamPool.push_back(std::move(entry));
    return m_dsStreamPool.back().get();
}

// MA 0x0002f1a0 SoundMgr::CreateWaveBank: a bank, listed.
WaveBank* SoundMgr::createWaveBank() {
    auto* bank = new WaveBank(this);
    m_waveBanks.push_back(bank);
    return bank;
}

// MA 0x0002f230 SoundMgr::Shutdown: the streams destroyed, the master volumes
// forgotten, the active voices dropped, the stream thread stopped, the
// voices, resources, pooled streams and banks destroyed, DirectSound
// released.
bool SoundMgr::shutdown() {
    const sound::OsUsageMark before = sound::osUsageMark();
    if (!m_streams.empty())
        destroyAllStreams();
    m_masterVolumes.clear();
    m_activeVoices.clear();
    if (m_streamThread.joinable()) {
        m_stopStreamThread = true;
        m_streamThread.join();
    }
    destroyVoicePools();
    destroyDSStreamPool();
    destroyWaveBanks();
    if (m_directSound)
        m_directSound = nullptr; // IDirectSound_Release (the mixer is the app's)
    sound::returnOsShrink(before, m_heap);
    return true;
}

// MA 0x0002f330 SoundMgr::RemoveResource: the first entry holding it.
void SoundMgr::removeResource(SoundResource* resource) {
    for (auto it = m_resources.begin(); it != m_resources.end(); ++it) {
        if (it->second == resource) {
            m_resources.erase(it);
            return;
        }
    }
}

// MA 0x0002f4f0 SoundMgr::Init: DirectSound, -6 dB of headroom, the effects
// image, the digital output test, the stream thread and the voice pools.
bool SoundMgr::init() {
    if (m_directSound)
        return true;
    const sound::OsUsageMark before = sound::osUsageMark();
    // DirectSoundCreate
    m_directSound = m_mixer.get();
    if (!m_directSound || !setGlobalHeadroom(-6) || !downloadEffectsImage("Sound\\Images\\DsMinFX.bin")) {
        shutdown();
        return false;
    }
    // XGetAudioFlags: surround or AC3; XGetAVPack: SCART, HDTV or S-Video
    // carry the digital output.
    if ((m_audioFlags & 0x10002) != 0) {
        switch (m_avPack) {
        case 0:
        case 1:
        case 4:
            m_digitalOutput = true;
            break;
        default:
            break;
        }
    }
    startStreamThread();
    if (!createVoicePools())
        return false;
    sound::chargeOsGrowth(before, m_heap);
    return true;
}

// MA 0x0002f610 SoundMgr::PlaySample
bool SoundMgr::playSample(const char* name, std::int32_t volumeType, std::int32_t voiceType, std::int32_t priority,
                          SoundVoice** out) {
    if (!m_directSound || voiceType == 0)
        return false;
    SoundResource* resource = nullptr;
    if (voiceType == kVoice2D || voiceType == kVoice3D) {
        if (!name || *name == '\0')
            return false;
        const std::uint32_t hash = crc32::hashStringNoCase(name);
        resource = findResource(hash);
        if (!resource) {
            // Not in a bank: a loose file.
            resource = newResource();
            if (!resource->loadFile(name)) {
                resource->unload();
                delete resource;
                return false;
            }
            m_resources[hash] = resource;
        }
    }
    if (!allocVoice(voiceType, priority, out))
        return false;
    if (!(*out)->bindResource(resource))
        return false;
    if (resource)
        resource->addRef();
    (*out)->setPendingStart();
    (*out)->setVolumeType(volumeType);
    (*out)->setMasterVolume(masterVolume(volumeType));
    m_activeVoices.push_back(*out); // MA 0x0002ed20 (an STLport push_back)
    (*out)->notifyChanged();
    return true;
}

// MA 0x0002f730 SoundMgr::SetMasterVolume
bool SoundMgr::setMasterVolume(std::int32_t type, std::int32_t volume) {
    m_masterVolumes[type] = volume;
    if (m_directSound) {
        if (!m_streams.empty()) {
            std::lock_guard guard(m_lockMutex);
            for (SoundStream* stream : m_streams)
                if (stream->volumeType() == type)
                    stream->setMasterVolume(volume);
        }
        for (SoundVoice* voice : m_activeVoices)
            if (voice->isAllocated() && voice->volumeType() == type)
                voice->setMasterVolume(volume);
    }
    return false;
}

// MA 0x0002f7f0 SoundMgr::RegisterBankEntry: a resource for every entry
// whose hash has none yet (a loose file or an earlier bank keeps its own).
bool SoundMgr::registerBankEntry(WaveBankBase* bank, const WaveBankEntry* entry, void* context) {
    auto* self = static_cast<SoundMgr*>(context);
    if (!self->findResource(entry->entry.nameHash)) {
        SoundResource* resource = self->newResource();
        resource->initFromBankEntry(bank, entry);
        const std::uint32_t hash = entry->entry.nameHash;
        if (resource)
            self->m_resources[hash] = resource;
    }
    return true;
}

// MA 0x0002f920 SoundMgr::LoadWaveBank: a bank opened and its entries
// registered; a bank that does not open is deleted.
bool SoundMgr::loadWaveBank(std::string_view path) {
    const sound::OsUsageMark before = sound::osUsageMark();
    WaveBank* bank = createWaveBank();
    const bool ok = bank->open(path);
    if (!ok)
        delete bank;
    else
        bank->forEachEntry(&SoundMgr::registerBankEntry, this);
    sound::chargeOsGrowth(before, m_heap);
    return ok;
}

SoundVoice* SoundMgr::poolVoice(std::int32_t type, int index) const {
    const std::vector<std::unique_ptr<SoundVoice>>* pool = nullptr;
    if (type == kVoiceMix)
        pool = &m_mixVoices;
    else if (type == kVoice3D)
        pool = &m_3dVoices;
    else if (type == kVoice2D)
        pool = &m_2dVoices;
    if (!pool || index < 0 || static_cast<std::size_t>(index) >= pool->size())
        return nullptr;
    return (*pool)[static_cast<std::size_t>(index)].get();
}

} // namespace ma::engine
