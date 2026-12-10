#include "game/mission/triggers/MATriggerTimer.h"

#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "moe/PropertyBag.h"
#include "game/mission/triggers/MATrigger.h"

namespace ma::game {

using engine::MoeEntity;
using moe::Variant;

namespace {

// 0x0034c3e4: the time left the single-player HUD shows (statically -1.0f).
float g_hudTimeLeft = MATriggerTimer::kNoHudTime;

} // namespace

// MA 0x00102650 MATriggerTimer::MATriggerTimer
MATriggerTimer::MATriggerTimer() {
    m_flags |= engine::moe_flag::Group;
}

// MA 0x00102910 MATriggerTimer::Create
std::unique_ptr<MoeEntity> MATriggerTimer::create() {
    return std::make_unique<MATriggerTimer>();
}

// MA 0x001026a0 (scalar deleting), MA 0x00102530 (the destructor)
MATriggerTimer::~MATriggerTimer() = default;

// MA 0x001025b0 (unnamed)
const char* MATriggerTimer::typeName() const {
    return "Trigger Timer";
}

// MA 0x00102800 MATriggerTimer::Update (assembly checked: the start time is
// the game clock rounded to a float; the time left and the elapsed time are
// computed from the unrounded clock, duration * 60 in the x87's precision;
// the published time is rounded when stored; the fire test is
// duration * 60 <= elapsed, false for NaN).
void MATriggerTimer::update(std::uint32_t dtMs) {
    MATrigger::update(dtMs); // MA 0x00127c00 (nothing)
    if (isIdle())            // MA 0x00175950
        return;
    if (hasMissionVariable()) {
        if (!missionVariableMatches())
            return;
        if (!m_startedByVariable) {
            m_startedByVariable = true;
            m_startTime = static_cast<float>(engine::gameTimer().gameTime());
            return;
        }
    }
    const X87 now = engine::gameTimer().gameTime(); // 0x00364610
    if (m_displayOnHud) {
        const X87 left = static_cast<X87>(m_duration) * kSecondsPerMinute - (now - m_startTime);
        if (left < static_cast<X87>(g_hudTimeLeft) || g_hudTimeLeft == kNoHudTime)
            g_hudTimeLeft = static_cast<float>(left);
    }
    const X87 elapsed = now - m_startTime;
    if (static_cast<X87>(m_duration) * kSecondsPerMinute <= elapsed) {
        if (m_displayOnHud)
            g_hudTimeLeft = kNoHudTime;
        fire(false); // MA 0x00175c10
    }
}

// MA 0x001026c0 MATriggerTimer::Activate
bool MATriggerTimer::activate() {
    if (!MATrigger::activate()) // MA 0x00070d10
        return false;
    if (!engine::MoeEntityLibrary::editorMode() && !m_started) // 0x00368630
        start();
    return true;
}

// MA 0x00102550 MATriggerTimer::CopyFrom. OpenMA: from a timer only (the
// original ignores the answer of its IsKindOf).
void MATriggerTimer::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(engine::classId("MATriggerTimer"))) {
        const auto& t = static_cast<const MATriggerTimer&>(src);
        m_started = t.m_started;
        m_startTime = t.m_startTime;
        m_duration = t.m_duration;
        m_displayOnHud = t.m_displayOnHud;
    }
    MATrigger::copyFrom(src, keepIdentity); // MA 0x001758e0
}

// MA 0x00102520 MATriggerTimer::GetClassInfo
const moe::ClassInfo* MATriggerTimer::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MATriggerTimer");
    return info;
}

// MA 0x001028f0 (unnamed)
void MATriggerTimer::onEnabledChanged(bool enabled) {
    start();
    MATrigger::onEnabledChanged(enabled); // MA 0x00011b30
}

// MA 0x001029c0 MATriggerTimer::SaveProperties
bool MATriggerTimer::saveProperties(moe::PropertyBag& bag) {
    bag.set("TriggerStarted", Variant::makeInt32(m_started ? 1 : 0));
    bag.set("TrgTimerStart", Variant::makeFloat(m_startTime));
    bag.set("TrgTimerDuration", Variant::makeFloat(m_duration));
    bag.set("TrgTimerDisplayOnHUD", Variant::makeInt32(m_displayOnHud ? 1 : 0));
    return MATrigger::saveProperties(bag); // MA 0x00175ff0
}

// MA 0x00102c70 MATriggerTimer::LoadProperties: the floats stored from the
// x87 return.
bool MATriggerTimer::loadProperties(const moe::PropertyBag& bag) {
    m_started = bag.get("TriggerStarted", Variant::makeInt32(m_started ? 1 : 0)).asInt32() != 0;
    m_startTime = bag.get("TrgTimerStart", Variant::makeFloat(m_startTime)).asFloat();
    m_duration = bag.get("TrgTimerDuration", Variant::makeFloat(m_duration)).asFloat();
    m_displayOnHud =
        bag.get("TrgTimerDisplayOnHUD", Variant::makeInt32(m_displayOnHud ? 1 : 0)).asInt32() != 0;
    return MATrigger::loadProperties(bag); // MA 0x00176340
}

float MATriggerTimer::hudTimeLeft() {
    return g_hudTimeLeft;
}

void MATriggerTimer::setHudTimeLeft(float seconds) {
    g_hudTimeLeft = seconds;
}

// Shared by MA 0x001026c0 and 0x001028f0: the flag, then the game clock
// stored as a float.
void MATriggerTimer::start() {
    m_started = true;
    m_startTime = static_cast<float>(engine::gameTimer().gameTime()); // 0x00364610
}

} // namespace ma::game
