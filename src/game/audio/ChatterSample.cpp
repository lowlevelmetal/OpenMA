#include "game/audio/ChatterSample.h"

#include "core/X87.h"
#include "engine/core/Memory.h"
#include "engine/sound/SoundStream.h"
#include "engine/sound/SoundVoice.h"
#include "game/audio/EventInstance.h"

namespace ma::game {

namespace {

engine::mem::Heap* g_sampleHeap = nullptr; // 0x0038940c

} // namespace

// MA 0x00182c40 ChatterSample::operator new, MA 0x00182e20
ChatterSample* ChatterSample::create(EventInstance* owner) {
    engine::mem::createHeapOnce(g_sampleHeap, 0x7fffffff, "ChatterBox\\Sample", engine::mem::kHeapUsePools);
    return new ChatterSample(owner);
}

// MA 0x00182e20 ChatterSample::ChatterSample
ChatterSample::ChatterSample(EventInstance* owner) : m_owner(owner) {}

// MA 0x00182f00 (the destructor body)
ChatterSample::~ChatterSample() {
    if (m_voice != nullptr) {
        m_voice->stop();     // MA 0x000301e0
        m_voice->release(0); // MA 0x00030340
    }
    if (m_stream != nullptr) {
        m_stream->close(); // slot 5 (+0x14)
        delete m_stream;   // OpenMA: the original leaks the closed stream
    }
}

// MA 0x00182fc0 (OpenMA: ChatterSample::Notify)
bool ChatterSample::notify(engine::Subject* subject, std::int32_t /*event*/) {
    subject->detachObserver(this); // the subject's slot 2
    // OpenMA: a stream notifies only from its Close or its destructor; it is
    // then being closed by someone else (SoundMgr::DestroyAllStreams), and
    // the original's nested Close from the destructor below has no effect.
    if (subject == m_stream)
        m_stream = nullptr;
    m_owner->removeSample(this); // MA 0x00182f70
    delete this;
    return true;
}

// MA 0x00182ca0 ChatterSample::Start
bool ChatterSample::start() {
    bool result = false;
    if (m_voice != nullptr) {
        if (m_looping)
            m_voice->setLooping(); // MA 0x00030480
        else
            m_voice->clearLooping(); // MA 0x000304a0
        result = m_voice->play();    // MA 0x00030130
    }
    if (m_stream != nullptr) {
        if (m_fadeSeconds > 0.0f)
            m_stream->fadeTo(0, 0.0f, false); // slot 9 (+0x24)
        result = m_stream->play(m_looping);   // slot 6 (+0x18)
        if (m_fadeSeconds > 0.0f)
            m_stream->fadeTo(m_volume, m_fadeSeconds, false);
    }
    return result;
}

// MA 0x00182d30 ChatterSample::SetVolumeScale
bool ChatterSample::setVolumeScale(float scale) {
    // FILD of the volume, FMUL of the float scale, _ftol2, clamped.
    const auto scaled = [scale](std::int32_t volume) {
        std::int32_t v = ftol32(static_cast<X87>(volume) * static_cast<X87>(scale));
        if (v > 0xffff)
            v = 0xffff;
        else if (v < 0)
            v = 0;
        return v;
    };
    bool result = false;
    // The voice's volume (MA 0x00071680, the getter of +0x10) scaled, then
    // MA 0x00030610 SoundVoice::SetVolume.
    if (m_voice != nullptr)
        result = m_voice->setVolume(scaled(m_voice->volume()));
    std::int32_t current = 0;
    if (m_stream == nullptr || !m_stream->getVolume(&current)) // slot 11 (+0x2c)
        return result;
    (void)scaled(current); // computed and dropped, as the original
    return m_stream->fadeTo(m_volume, 0.0f, false);
}

} // namespace ma::game
