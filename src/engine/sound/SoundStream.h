#pragma once

// The engine's sound streams (mgSound, local/re/maps/audio.md 3.5): music and
// voice-over played from disk in packets rather than from memory. SoundStream
// is the abstract interface (vtable 0x2e9af8, 19 slots, slots 4-18 pure),
// derived from the engine's Subject so that whoever plays a stream can watch
// it close. Two classes implement it: WaveBankStream (StreamXBoxWAVEBank.cpp,
// PCM and Xbox ADPCM from a .d1Bank or a loose WAV) and WMAStream (WMA files,
// never reached with the retail data).
//
// The streams are updated every 33 ms by SoundMgr's stream thread, under the
// sound lock (SoundMgr::lock), and controlled from the game's thread.

#include "audio/WaveFormat.h"
#include "core/File.h"
#include "engine/scene/Subject.h"

#include <cstdint>
#include <memory>

namespace ma::engine {

class SoundMgr;

class SoundStream : public Subject {
public:
    // slot 0 MA 0x00030f90 SoundStream::`scalar deleting dtor', MA 0x00030f80
    // SoundStream::~SoundStream (restores the vtable, then Subject's)
    ~SoundStream() override = default;

    // slot 4 (+0x10): Open(file, offset, size, format): the data at `offset`
    // in the file (a bank's file, or a loose file from its start).
    virtual bool open(std::shared_ptr<const RandomAccessFile> file, std::uint32_t offset, std::uint32_t size,
                      const audio::WaveFormat* format) = 0;
    // slot 5 (+0x14)
    virtual bool close() = 0;
    // slot 6 (+0x18)
    virtual bool play(bool loop) = 0;
    // slot 7 (+0x1c)
    virtual bool stop() = 0;
    // slot 8 (+0x20): the six speaker levels (0..0xffff): front left, front
    // right, centre, LFE, back left, back right.
    virtual bool setMixBinVolumes(std::int32_t frontLeft, std::int32_t frontRight, std::int32_t center,
                                  std::int32_t lowFrequency, std::int32_t backLeft, std::int32_t backRight) = 0;
    // slot 9 (+0x24)
    virtual bool fadeTo(std::int32_t volume, float seconds, bool stopWhenSilent) = 0;
    // slot 10 (+0x28)
    virtual bool setMasterVolume(std::int32_t volume) = 0;
    // slot 11 (+0x2c)
    virtual bool getVolume(std::int32_t* volume) = 0;
    // slot 12 (+0x30)
    virtual bool setVolumeType(std::int32_t type) = 0;
    // slot 13 (+0x34)
    virtual std::int32_t volumeType() = 0;
    // slot 14 (+0x38)
    virtual bool duck(bool duck) = 0;
    // slot 15 (+0x3c)
    virtual bool pause(bool pause) = 0;
    // slot 16 (+0x40)
    virtual bool isPaused() = 0;
    // slot 17 (+0x44)
    virtual bool isPlaying() = 0;
    // slot 18 (+0x48): the stream thread's work.
    virtual bool update() = 0;

protected:
    SoundStream() = default;
};

} // namespace ma::engine
