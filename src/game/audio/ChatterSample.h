#pragma once

// ChatterSample (vtable 0x311080, 2 slots, 0x24 bytes; audio map 4.4): one
// wave of a playing sound event, on a pooled voice (memory-resident waves)
// or a stream (waves streamed from disc). It waits for its wave's start time,
// is started by its event instance (EventInstance::update), and observes its
// voice or stream: when the sound manager takes the voice back (a sound of
// higher priority stole it) the sample removes itself from its instance and
// goes.
//
// Samples are allocated from the heap "ChatterBox\Sample" (made on first
// use with the small-block pools); the port allocates them with the C++
// allocator and makes the heap all the same. An instance owns its samples
// (raw pointers, as the original: a sample deletes itself in notify).

#include "engine/scene/Subject.h"

#include <cstdint>

namespace ma::engine {
class SoundStream;
class SoundVoice;
} // namespace ma::engine

namespace ma::game {

class ChatterObjWav;
class EventInstance;

class ChatterSample : public engine::SceneObserver {
public:
    // MA 0x00182c40 ChatterSample::operator new (heap "ChatterBox\Sample",
    // 0x00389408 / 0x0038940c, unless a heap is given; none is) and
    // MA 0x00182e20 ChatterSample::ChatterSample: a new sample of `owner`.
    static ChatterSample* create(EventInstance* owner);

    // MA 0x00182e20 ChatterSample::ChatterSample: no wave, voice or stream,
    // start delay 0, not started, not looping, no fade, volume 0.
    explicit ChatterSample(EventInstance* owner);
    // slot 0: MA 0x00182ee0 (deleting), MA 0x00182f00 (the body): a voice is
    // stopped and released (Release(0)); a stream is closed (its slot 5).
    // OpenMA: the closed stream is deleted (the original leaks it: nothing
    // frees a stream after Close); a stream that told the sample it is being
    // closed (notify) is its closer's.
    ~ChatterSample() override;
    ChatterSample(const ChatterSample&) = delete;
    ChatterSample& operator=(const ChatterSample&) = delete;

    // slot 1 MA 0x00182fc0 (unnamed; OpenMA: ChatterSample::Notify): the
    // voice or stream let go of it (any event): the sample detaches from it,
    // leaves its instance's list (MA 0x00182f70) and deletes itself. True.
    bool notify(engine::Subject* subject, std::int32_t event) override;

    // MA 0x00182ca0 ChatterSample::Start: a voice gets the loop flag (set or
    // cleared) and plays; a stream with a fade is set silent at once, plays
    // (looping as the wave says) and fades in to the sample's volume. The
    // result is the last Play's.
    bool start();
    // MA 0x00182d30 ChatterSample::SetVolumeScale: a voice's current volume
    // times `scale` (ftol, clamped to 0..0xffff) becomes its volume. A stream
    // whose volume can be read is faded at once (0 s) back to the sample's
    // own volume: the scaled value is computed and dropped (original quirk).
    // The result is that of the last call made.
    bool setVolumeScale(float scale);

    EventInstance* owner() const { return m_owner; }
    ChatterObjWav* wav() const { return m_wav; }
    engine::SoundVoice* voice() const { return m_voice; }
    engine::SoundStream* stream() const { return m_stream; }
    float startDelay() const { return m_startDelay; }
    bool started() const { return m_started; }
    bool looping() const { return m_looping; }
    float fadeSeconds() const { return m_fadeSeconds; }
    std::int32_t volume() const { return m_volume; }

private:
    friend class EventInstance;

    EventInstance* m_owner = nullptr;        // +0x04
    ChatterObjWav* m_wav = nullptr;          // +0x08
    engine::SoundVoice* m_voice = nullptr;   // +0x0c
    engine::SoundStream* m_stream = nullptr; // +0x10
    float m_startDelay = 0.0f;               // +0x14 the wave's Start Time
    bool m_started = false;                  // +0x18
    bool m_looping = false;                  // +0x19
    float m_fadeSeconds = 0.0f;              // +0x1c a music event's fade
    std::int32_t m_volume = 0;               // +0x20 the event's volume (0..0xffff)
};

} // namespace ma::game
