// MAPlayer's voice warnings, "Betty" (unit G03): the heat and damage checks
// that queue a warning, and the update that plays the front one when the
// previous warning has finished (the ChatterBox events VO-BB-HeatCritical
// and VO-BB-DamageCritical, split left and right with two local players).
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "game/audio/ChatterBox.h"
#include "game/entity/MAEntity.h"
#include "game/mech/MAMech.h"
#include "game/mech/MechArmor.h"
#include "game/player/G03Pending.h"
#include "game/player/MAPlayer.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
namespace pending = g03_pending;

namespace {

constexpr std::int32_t kHeatRequest = 0;
constexpr std::int32_t kDamageRequest = 1;

// MA 0x000d3e70's constants: the heat above which Betty warns, the scale of
// the heat over it (MA 0x002fa540, 1/15), the delay terms (MA 0x002fa53c,
// 0x002fa538) and the request's threshold (85.0f, 0x42aa0000).
constexpr std::int32_t kHeatWarning = 0x55;
constexpr float kHeatScale = 0.06666667014360428f;
constexpr float kHeatDelayScale = 2.4000000953674316f;
constexpr float kHeatDelayBase = 1.100000023841858f;
constexpr float kHeatThreshold = 85.0f;

// MA 0x000d3dc0's constants (MA 0x002fa528-0x002fa534): the health below
// which Betty warns (also the request's threshold), the floor taken off it,
// and the delay terms.
constexpr float kDamageWarning = 0.3499999940395355f;
constexpr float kDamageFloor = 0.05000000074505806f;
constexpr float kDamageDelayScale = 3.1500000953674316f;
constexpr float kDamageDelayBase = 0.3499999940395355f;

X87 gameTime() {
    return engine::gameTimer().gameTime();
}

// The number of local players, counted inline by the two Play functions.
std::int32_t localCount() {
    std::int32_t count = 0;
    for (const MAPlayer* p : PlayerList::players()) {
        if (p->isLocal())
            ++count;
    }
    return count;
}

} // namespace

// MA 0x000d3200 Betty::PlayHeatCritical
void MAPlayer::playHeatCritical() {
    m_lastHeatWarning = static_cast<float>(gameTime());
    std::string_view event = "VO-BB-HeatCritical";
    if (localCount() > 1)
        event = localIndex() == 0 ? "VO-BB-HeatCritical-LeftChannel" : "VO-BB-HeatCritical-RightChannel";
    m_bettyEvent = ChatterBox::get()->playEvent(event, nullptr, false);
}

// MA 0x000d32a0 Betty::PlayDamageCritical
void MAPlayer::playDamageCritical() {
    m_lastDamageWarning = static_cast<float>(gameTime());
    std::string_view event = "VO-BB-DamageCritical";
    if (localCount() > 1)
        event = localIndex() == 0 ? "VO-BB-DamageCritical-LeftChannel" : "VO-BB-DamageCritical-RightChannel";
    m_bettyEvent = ChatterBox::get()->playEvent(event, nullptr, false);
}

// MA 0x000d3340 Betty::GetHealthFraction
X87 MAPlayer::healthFraction() const {
    float fraction = 1.0f;
    MoeEntity* v = vehicle();
    const MAEntity* e = asMAEntity(v);
    if (e == nullptr || e->maxHitPoints() == 0 || e->indestructible())
        return fraction;
    fraction = static_cast<float>(static_cast<X87>(e->hitPoints()) / static_cast<X87>(e->maxHitPoints()));
    if (v->isKindOf(classId("MAMech"))) {
        if (const MechArmor* armor = asMech(v)->armor()) {                // +0x1e4
            const auto current = static_cast<float>(armor->hitPoints(0)); // MA 0x00104eb0 MechArmor::GetCurHP
            return static_cast<X87>(current) /
                   static_cast<X87>(armor->maxHitPoints(0)); // MA 0x00104e70 MechArmor::GetMaxHP
        }
    }
    return fraction;
}

// MA 0x000d33f0 Betty::GetHeat
std::int32_t MAPlayer::heat() const {
    MoeEntity* v = vehicle();
    const MAEntity* e = asMAEntity(v);
    if (e == nullptr)
        return 0;
    if (e->hitPoints() == 0 && !e->indestructible())
        return 0;
    if (!v->isKindOf(classId("MAMech")))
        return 0;
    return asMech(v)->heatPercent(); // +0x59c
}

// MA 0x000d3d70
void MAPlayer::pushBettyRequest(const BettyRequest& request) {
    m_bettyQueue.push_back(request);
}

// MA 0x000d3ce0 Betty::Update
void MAPlayer::bettyUpdate() {
    if (m_bettyQueue.empty())
        return;
    if (ChatterBox::get()->isEventPlaying(m_bettyEvent))
        return;
    const BettyRequest request = m_bettyQueue.front();
    if (request.kind == kHeatRequest) {
        if (heat() > ftol32(request.threshold))
            playHeatCritical();
    } else if (request.kind == kDamageRequest) {
        if (healthFraction() < static_cast<X87>(request.threshold))
            playDamageCritical();
    }
    // Any other kind (none is ever queued) is dropped as well.
    m_bettyQueue.pop_front(); // MA 0x000d38d0
}

// MA 0x000d41e0
void MAPlayer::scheduleBettyChecks() {
    bool heatQueued = false;
    bool damageQueued = false;
    for (const BettyRequest& r : m_bettyQueue) {
        if (r.kind == kHeatRequest)
            heatQueued = true;
        else if (r.kind == kDamageRequest)
            damageQueued = true;
    }
    if (!heatQueued)
        checkHeat();
    if (!damageQueued)
        checkDamage();
}

// MA 0x000d3e70
void MAPlayer::checkHeat() {
    const std::int32_t h = heat();
    if (h <= kHeatWarning)
        return;
    const auto over = static_cast<X87>(h - kHeatWarning);
    const X87 clamped = over >= 0.0 ? over : 0.0;
    X87 scale = 1.0;
    if (static_cast<X87>(kHeatScale) * clamped < 1.0)
        scale = (over >= 0.0 ? over : 0.0) * static_cast<X87>(kHeatScale);
    const X87 due = (1.0 - scale) * static_cast<X87>(kHeatDelayScale) + static_cast<X87>(kHeatDelayBase) +
                    static_cast<X87>(m_lastHeatWarning);
    if (due < gameTime())
        pushBettyRequest({kHeatRequest, kHeatThreshold});
}

// MA 0x000d3dc0
void MAPlayer::checkDamage() {
    const X87 health = healthFraction();
    const auto stored = static_cast<float>(health);
    if (!(health > 0.0) || !(stored < kDamageWarning))
        return;
    X87 above = static_cast<X87>(stored) - static_cast<X87>(kDamageFloor);
    if (above < 0.0)
        above = 0.0;
    const X87 due = above / (static_cast<X87>(kDamageWarning) - static_cast<X87>(kDamageFloor)) *
                        static_cast<X87>(kDamageDelayScale) +
                    static_cast<X87>(kDamageDelayBase) + static_cast<X87>(m_lastDamageWarning);
    if (due < gameTime())
        pushBettyRequest({kDamageRequest, kDamageWarning});
}

} // namespace ma::game
