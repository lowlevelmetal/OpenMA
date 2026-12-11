#include "game/player/MouseAim.h"

#include "engine/bootstrap/Registry.h"
#include "engine/gogui/GoGuiManager.h"
#include "game/app/App.h"
#include "game/frontend/MASingleHUDScreen.h"
#include "game/player/MAPlayer.h"
#include "game/world/World.h"
#include "input/InputLayer.h"
#include "input/MouseAim.h"

#include <algorithm>

namespace ma::game {

void DirectAim::take(const MAPlayer* owner, bool stickInvertY, X87 slowDown) {
    const input::InputLayer* in = World::inputLayer();
    if (in == nullptr || owner == nullptr) {
        clear();
        return;
    }
    const std::uint32_t stamp = in->channels().stamp();
    if (m_taken && stamp == m_stamp)
        return;
    m_taken = true;
    m_stamp = stamp;
    // What the last game frame did not use (the player inactive, the 'Mech
    // unable to turn) is not kept for later.
    if (!m_yawUsed)
        m_yaw = 0.0f;
    if (!m_pitchUsed)
        m_pitch = 0.0f;
    m_yawUsed = false;
    m_pitchUsed = false;
    const input::AimDelta& d = in->aim(owner->port() + 1);
    if (d.empty())
        return;
    const X87 scale = (d.flags & input::kAimSlowDown) != 0 ? slowDown : 1.0;
    // The camera's user pitch rises (+) to look down. A pitch as the stick's
    // goes through the controller's invert as OnLookPitch's value does: with
    // invert Y on (+0x39c set, the original's default) the stick's up raises
    // the camera.
    float raise = -d.pitch;
    if ((d.flags & input::kAimPitchAsStick) != 0)
        raise = stickInvertY ? d.pitch : -d.pitch;
    m_yaw = static_cast<float>(static_cast<X87>(m_yaw) + static_cast<X87>(d.yaw) * scale);
    m_pitch = static_cast<float>(static_cast<X87>(m_pitch) + static_cast<X87>(raise) * scale);
}

float DirectAim::deliver(float& pending, float stick, X87 full, X87 rate) {
    if (pending == 0.0f || !(full > 0.0))
        return stick;
    // The share of a full deflection that turns all that waits, within what
    // the stick leaves of [-1, 1].
    X87 share = static_cast<X87>(pending) / full;
    const X87 most = 1.0 - static_cast<X87>(stick);
    const X87 least = -1.0 - static_cast<X87>(stick);
    bool cut = false;
    if (share > most) {
        share = std::max(most, 0.0);
        cut = true;
    } else if (share < least) {
        share = std::min(least, 0.0);
        cut = true;
    }
    if (!cut) {
        pending = 0.0f;
    } else {
        const X87 cap = rate * DirectAim::kBacklogSeconds;
        pending = static_cast<float>(std::clamp(static_cast<X87>(pending) - share * full, -cap, cap));
    }
    return static_cast<float>(static_cast<X87>(stick) + share);
}

float DirectAim::twist(float stick, X87 rate, std::uint32_t dtMs) {
    m_yawUsed = true;
    // The bodies integrate the yaw rate over the frame's whole milliseconds
    // (MA 0x00219d60 MoePhysics::Step).
    return deliver(m_yaw, stick, rate * static_cast<X87>(dtMs) * 0.001, rate);
}

float DirectAim::pitch(float stick, X87 rate, X87 dt) {
    m_pitchUsed = true;
    return deliver(m_pitch, stick, rate * dt, rate);
}

void DirectAim::reachedPitchLimit(int direction) {
    if ((direction > 0 && m_pitch > 0.0f) || (direction < 0 && m_pitch < 0.0f))
        m_pitch = 0.0f;
}

namespace {

const MASingleHUDScreen* hudScreen() {
    const App* app = App::instance();
    if (app == nullptr || app->phase() != App::Phase::Session)
        return nullptr;
    const engine::GoGuiManager* menus = app->menus();
    engine::GoGuiDispatch* screen = menus != nullptr ? menus->current() : nullptr;
    if (screen == nullptr || screen->classId() != engine::classId("MASingleHUDScreen"))
        return nullptr;
    return static_cast<const MASingleHUDScreen*>(screen);
}

} // namespace

bool menuHasScreen() {
    return hudScreen() == nullptr;
}

bool gameTakesPointer(int port) {
    const MASingleHUDScreen* screen = hudScreen();
    if (screen == nullptr || app_state::paused())
        return false;
    // MA 0x00082e20 (a menu or message the HUD holds the pause for), the
    // start-of-match wait (0x0038385c = 1), input blocked (0x00387cf0).
    if (screen->holdsPause() || MASingleHUDScreen::pauseRequest() == 1 || PlayerList::inputBlocked())
        return false;
    for (std::int32_t i = 0; i < PlayerList::countLocal(); ++i) {
        const MAPlayer* player = PlayerList::local(i);
        if (player != nullptr && player->port() == port && !player->frozen() && player->cameraUid() != 0 &&
            player->controller() != nullptr)
            return true;
    }
    return false;
}

} // namespace ma::game
