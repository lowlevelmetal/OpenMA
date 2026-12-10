#include "engine/scene/AnimControl.h"

#include "engine/core/GameTimer.h"
#include "engine/scene/AnimationMgr.h"
#include "fmt/IniFile.h"
#include "model/Control.h"
#include "model/ModelInstance.h"

#include <bit>
#include <utility>

namespace ma::engine {

namespace {

// MA 0x00058990: the completion clock of an animation that loops forever
// (0x7e967699, about 1e38).
const float kNever = std::bit_cast<float>(0x7e967699u);

// The game clock (MA 0x00364610), the double Timer::Tick keeps.
double gameClock() {
    return gameTimer().gameTime();
}

} // namespace

// MA 0x00058c00
AnimControl::AnimControl(std::int32_t id) : m_id(id) {}

// MA 0x00058e90
AnimControl::AnimControl(const AnimControl& other) {
    *this = other;
}

AnimControl::AnimControl(AnimControl&& other) noexcept
    : m_id(other.m_id), m_name(std::move(other.m_name)), m_loopCount(other.m_loopCount),
      m_primary(other.m_primary), m_synchPoint(other.m_synchPoint), m_unknown1c(other.m_unknown1c),
      m_speed(other.m_speed), m_weight(other.m_weight), m_reversed(other.m_reversed),
      m_blendIn(other.m_blendIn), m_blendOut(other.m_blendOut), m_loaded(other.m_loaded),
      m_playing(other.m_playing), m_animation(other.m_animation), m_control(std::move(other.m_control)) {
    other.m_loaded = false;
    other.m_animation = nullptr;
    other.m_playing = false;
}

// MA 0x00058ee0, MA 0x00058cb0
AnimControl& AnimControl::operator=(const AnimControl& other) {
    if (this == &other)
        return *this;
    m_id = other.m_id;
    m_name = other.m_name;
    m_loopCount = other.m_loopCount;
    m_primary = other.m_primary;
    m_synchPoint = other.m_synchPoint;
    m_unknown1c = other.m_unknown1c;
    m_speed = other.m_speed;
    m_weight = other.m_weight;
    m_reversed = other.m_reversed;
    m_blendIn = other.m_blendIn;
    m_blendOut = other.m_blendOut;
    // OpenMA: the reference this one held is released (the original keeps
    // it, a leak).
    GrannyAnimationResource* old = m_loaded ? m_animation : nullptr;
    m_loaded = other.m_loaded;
    // The playing flag is copied, the control is not: a copy of a playing
    // animation has no control (OpenMA treats it as complete; the original
    // keeps whatever +0x3c held).
    m_playing = other.m_playing;
    m_animation = other.m_animation;
    if (m_animation != nullptr) // OpenMA: the original AddRefs it unchecked
        m_animation->addRef();  // slot 2
    if (old != nullptr)
        old->release();
    return *this;
}

// MA 0x00058c50
AnimControl::~AnimControl() {
    if (m_loaded && m_animation != nullptr)
        m_animation->release(); // slot 3
}

void AnimControl::freeControl() {
    m_control.reset(); // MA 0x00071a60 GrannyFreeControl
}

void AnimControl::setAnimation(GrannyAnimationResource* animation) {
    if (animation != nullptr)
        animation->addRef();
    if (m_loaded && m_animation != nullptr)
        m_animation->release();
    m_animation = animation;
    m_loaded = animation != nullptr;
}

// MA 0x00058820 AnimControl::SetWeight
bool AnimControl::setWeight(float weight) {
    m_weight = weight;
    if (m_playing && m_control != nullptr)
        m_control->setWeight(weight); // MA 0x00071aa0
    return true;
}

// MA 0x00058850 AnimControl::SetSpeed
bool AnimControl::setSpeed(float speed) {
    m_speed = speed;
    if (m_playing && m_control != nullptr)
        m_control->setSpeed(m_reversed ? -speed : speed); // MA 0x00071ae0
    return true;
}

// MA 0x00058890
bool AnimControl::updatePlaying() {
    if (!m_playing)
        return false;
    if (m_control == nullptr || m_control->isComplete()) { // MA 0x00071a90
        m_playing = false;
        freeControl();
    }
    return m_playing;
}

// MA 0x000588d0 AnimControl::GetProgress
X87 AnimControl::progress() const {
    if (!m_playing || m_control == nullptr)
        return 0.0;
    float clock = m_control->rawLocalClock();        // MA 0x00071b20
    const X87 duration = m_control->localDuration(); // MA 0x00071b10
    if (m_reversed)
        clock = static_cast<float>(duration - clock);
    // Only C0 is tested (`test ah,1`): below the duration or unordered, so a
    // NaN clock or duration divides.
    if (!(clock >= duration))
        return clock / duration;
    return 0.0;
}

// MA 0x00058930
void AnimControl::reset() const {
    if (m_control != nullptr)
        (void)m_control->localDuration();
}

// MA 0x00058940
bool AnimControl::running() const {
    if (!m_playing)
        return false;
    if (m_loopCount != 1)
        return true;
    if (m_control == nullptr) // OpenMA: see operator=
        return false;
    const float raw = m_control->rawLocalClock();
    const X87 duration = m_control->localDuration();
    const X87 clock = m_reversed ? duration - raw : static_cast<X87>(raw);
    // `test ah,1` as in GetProgress: a NaN still runs.
    return !(clock >= duration);
}

// MA 0x00058990 AnimControl::Play
bool AnimControl::play(model::ModelInstance* instance, float weight, float speed, std::int32_t loopCount) {
    if (m_playing) {
        if (!m_primary)
            return false;
        freeControl();
        m_playing = false;
    }
    // GrannyPlayControlledAnimation (MA 0x00071b70) at the game clock as a
    // float. OpenMA: no instance or no animation makes no control (the
    // original reads through them).
    const model::Animation* animation = m_animation != nullptr ? m_animation->animation() : nullptr;
    if (instance != nullptr && animation != nullptr)
        m_control = model::playControlledAnimation(static_cast<float>(gameClock()), *animation, *instance);
    if (m_control == nullptr) {
        m_playing = false;
        return false;
    }
    m_control->setWeight(weight); // MA 0x00071aa0
    if (0.0f < m_blendIn)
        m_control->easeIn(m_blendIn, m_playing); // MA 0x00071b30 (from 0: not playing here)
    m_playing = true;
    m_speed = speed;
    m_control->setSpeed(m_reversed ? -speed : speed); // MA 0x00071ae0
    if (m_loopCount == -1) {
        m_control->setLoopCount(0);    // MA 0x00071ac0: forever
        m_control->completeAt(kNever); // MA 0x00071a70
        return true;
    }
    m_control->setLoopCount(loopCount);
    if (!m_primary) {
        X87 left = m_control->durationLeft(); // MA 0x00071b00
        if (m_reversed)
            left = -left;
        m_control->completeAt(static_cast<float>(gameClock() + left));
    }
    return true;
}

// MA 0x00058ab0 AnimControl::Stop
bool AnimControl::stop(bool ease) {
    if (!m_playing)
        return false;
    if (m_control == nullptr) { // OpenMA: see operator=
        m_playing = false;
        return true;
    }
    X87 at = 0.0;
    if (ease && 0.0f < m_blendOut)
        at = m_control->easeOut(m_blendOut); // MA 0x00071b50
    else
        at = gameClock();
    m_control->completeAt(static_cast<float>(at)); // MA 0x00071a70
    if (m_playing && m_control->isComplete()) {
        m_playing = false;
        freeControl();
    }
    return true;
}

// MA 0x00058b30
bool AnimControl::setSynchPoint(float point) {
    if (point == kNoSynchPoint || (!(point < 0.0f) && (point < 1.0f || point == 1.0f))) {
        m_synchPoint = point;
        return true;
    }
    return false;
}

// MA 0x00058b80 (the report of a missing key, MA 0x00011a10, is compiled out)
bool AnimControl::loadAnimation(fmt::IniFile& ini, AnimationMgr* manager, float version) {
    std::string file;
    if (ini.scan("animation", " \"%[^\"]", &file) == 0)
        return false;
    GrannyAnimationResource* animation = nullptr;
    if (manager == nullptr || !manager->getAnimation(file, version, &animation)) // OpenMA: the manager check
        return false;
    m_animation = animation;
    m_loaded = true;
    return true;
}

// MA 0x00058d30
bool AnimControl::loadSettings(fmt::IniFile& ini) {
    std::string text;
    if (ini.scan("name", " \"%[^\"]", &text) == 0)
        return false;
    m_name = text;
    if (ini.scan("loop_count", " %i", &m_loopCount) == 0 || ini.scan("primary", " %s", &text) == 0)
        return false;
    if (text == "true")
        m_primary = true;
    else if (text == "false")
        m_primary = false;
    else
        return false;
    float point = 0.0f;
    if (ini.scan("synch_point", " %f", &point) == 0)
        return false;
    if (!setSynchPoint(point))
        return false;
    ini.scan("blend_in_duration", " %f", &m_blendIn);
    ini.scan("blend_out_duration", " %f", &m_blendOut);
    ini.getBool("reversed", m_reversed);
    return true;
}

// MA 0x00058f00
bool AnimControl::load(fmt::IniFile& ini, AnimationMgr* manager, float version) {
    return loadSettings(ini) && loadAnimation(ini, manager, version);
}

} // namespace ma::engine
