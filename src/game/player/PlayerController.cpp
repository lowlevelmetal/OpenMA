#include "game/player/PlayerController.h"

#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntity.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "game/camera/MACameraFree.h"
#include "game/camera/MACameraThird.h"
#include "game/entity/MACorporal.h"
#include "game/player/ControlMap.h"
#include "game/player/G03Pending.h"
#include "game/player/GameOptions.h"
#include "game/player/MAPlayer.h"
#include "game/world/World.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
namespace pending = g03_pending;

// --- PlayerController ---------------------------------------------------------------------

// MA 0x00197720 PlayerController::PlayerController
PlayerController::PlayerController() = default;

// MA 0x001974e0 PlayerController::~PlayerController (the events' destructors,
// MA 0x000117e0, are no-ops; then the interface's vtable)
PlayerController::~PlayerController() = default;

// MA 0x00197540 PlayerController::Bind
void PlayerController::bind(MoeEntity* camera, MoeEntity* vehicle, MAPlayerHUD* hud) {
    m_camera = camera;
    m_vehicle = vehicle;
    if (vehicle == nullptr) {
        m_weaponLoadout = nullptr;
    } else {
        // +0xbc of the vehicle (every vehicle is an MACorporal).
        const MACorporal* corporal = asCorporal(vehicle);
        m_weaponLoadout = corporal != nullptr ? corporal->weaponLoadout() : nullptr;
    }
    m_hud = hud;
    m_dirty.fill(0);
}

// MA 0x001979c0 PlayerController::OnAction
void PlayerController::onAction(const InputEvent& event) {
    const std::int32_t id = event.id;
    if (id > input_action::Black) {
        for (int i = 0; i <= input_action::EndOfFrame; ++i)
            dispatchAction(i);
        bind(nullptr, nullptr, nullptr);
        return;
    }
    // OpenMA: a negative id (never sent) would index before the events.
    if (id < 0)
        return;
    m_events[static_cast<std::size_t>(id)] = event;
    m_dirty[static_cast<std::size_t>(id)] = 1;
}

// MA 0x00197590 PlayerController::OnActionInactive
void PlayerController::onActionInactive(const InputEvent& event) {
    if (event.id == input_action::EndOfFrame) {
        deactivate();
        bind(nullptr, nullptr, nullptr);
    }
}

// MA 0x001975c0
const char* PlayerController::behaviourName() const {
    return "Generic Default Behavior";
}

// MA 0x001975d0 PlayerController::OnAltMode
void PlayerController::onAltMode() {
    m_altMode = dirty(input_action::AltMode) && m_events[input_action::AltMode].value != 0.0f;
}

// MA 0x00197600 (named PlayerController::OnHeadingReset)
void PlayerController::onHeadingReset() {
    if (m_camera != nullptr && dirty(input_action::HeadingReset) && m_altMode &&
        m_events[input_action::HeadingReset].value != 0.0f && m_camera->isKindOf(classId("MACameraThird"))) {
        static_cast<MACameraThird*>(m_camera)->undoHeadingOffset(); // MA 0x000e2570
    }
}

// MA 0x00197650
void PlayerController::applyHeadingOffset(float direction, int id) {
    if (m_camera != nullptr && dirty(id) && m_altMode &&
        m_events[static_cast<std::size_t>(id)].value != 0.0f &&
        m_camera->isKindOf(classId("MACameraThird"))) {
        static_cast<MACameraThird*>(m_camera)->addHeadingOffset(direction); // MA 0x000e3000
    }
}

// MA 0x001979a0
void PlayerController::onHeadingLeft() {
    applyHeadingOffset(-1.0f, input_action::HeadingLeft);
}

// MA 0x001979b0
void PlayerController::onHeadingRight() {
    applyHeadingOffset(1.0f, input_action::HeadingRight);
}

// MA 0x001976b0 (named PlayerController::OnWhite)
void PlayerController::onWhite() {
    if (m_events[input_action::White].value != 0.0f)
        World::get().setFrameByte41(true);
}

// MA 0x001976d0 (named PlayerController::OnBlack)
void PlayerController::onBlack() {
    if (!GameOptions::get().isMultiplayer())
        return;
    const bool down = m_events[input_action::Black].value != 0.0f;
    World::get().netSlot18(m_owner, down);
}

// MA 0x001977b0 PlayerController::DispatchAction
void PlayerController::dispatchAction(int id) {
    if (id >= 0 && id <= input_action::Black && m_dirty[static_cast<std::size_t>(id)] == 0)
        return;
    switch (id) {
    case 1:
        onAltMode();
        return;
    case 3:
        onJumpJets();
        return;
    case 4:
        onThrottle();
        return;
    case 5:
        onLookPitch();
        return;
    case 6:
        onAction6();
        return;
    case 7:
        onAction7();
        return;
    case 8:
        onTurn();
        return;
    case 9:
        onTwist();
        return;
    case 10:
        onAction10();
        return;
    case 11:
        onAction11();
        return;
    case 12:
        onSpecial();
        return;
    case 13:
        onCycleWeapon();
        return;
    case 14:
        onAction14();
        return;
    case 15:
        onSelectEnergy();
        return;
    case 16:
        onSelectBallistic();
        return;
    case 17:
        onSelectMissile();
        return;
    case 18:
        onFireDefensive();
        return;
    case 19:
        onAction19();
        return;
    case 20:
        onFire();
        return;
    case 22:
        onAction22();
        return;
    case 23:
        onAction23();
        return;
    case 24:
        onAction24();
        return;
    case 25:
        onHeadingReset();
        return;
    case 26:
        onHeadingLeft();
        return;
    case 27:
        onHeadingRight();
        return;
    case 28:
        onToggleSteer();
        return;
    case 29:
        onWhite();
        return;
    case 30:
        onBlack();
        return;
    case 31:
        onFrameEnd();
        return;
    default: // 0, 2, 21 and anything else: no handler
        return;
    }
}

// --- NullController -------------------------------------------------------------------------

// MA 0x00183e30 NullController::NullController
NullController::NullController() = default;

// MA 0x00183e60 (the destructor)
NullController::~NullController() = default;

// MA 0x00183e70
void NullController::bind(MoeEntity* camera, MoeEntity* vehicle, MAPlayerHUD* hud) {
    PlayerController::bind(camera, vehicle, hud);
    if (m_camera != nullptr && !m_camera->isKindOf(classId("MACameraFree")))
        m_camera = nullptr;
}

// MA 0x00183eb0 NullController::ReadFreeCameraInput
void NullController::readFreeCameraInput(float& a, float& b, float& c, float& d, float& e, float& f) const {
    a = dirty(4) ? m_events[4].value : 0.0f;
    b = dirty(8) ? m_events[8].value : 0.0f;
    c = dirty(5) ? m_events[5].value : 0.0f;
    d = dirty(10) ? m_events[10].value : 0.0f;
    e = dirty(7) ? m_events[7].value : 0.0f;
    f = dirty(11) ? m_events[11].value : 0.0f;
}

// MA 0x00183f90 NullController::CreateFreeCamera
MoeEntity* NullController::createFreeCamera(engine::MoeEntityLibrary* library, MoeEntity* parent) {
    MoeEntity* camera = library->createEntity(classId("MACameraFree"));
    if (camera != nullptr) {
        camera->setUid(library->allocateUid());
        library->registerUid(*camera);
        camera->attachTo(parent, true);
        camera->activate();
    }
    return camera;
}

// MA 0x00184060 NullController::GetCamera
MoeEntity* NullController::getCamera(engine::MoeEntityLibrary* library, MoeEntity* parent) {
    if (m_freeCamera == nullptr) {
        // MAPlayer::FindFreeCamera on the parent (OpenMA: none without one).
        m_freeCamera = parent != nullptr ? MAPlayer::findFreeCameraOf(*parent) : nullptr;
        if (m_freeCamera == nullptr && library != nullptr && parent != nullptr)
            m_freeCamera = createFreeCamera(library, parent);
    }
    return m_freeCamera;
}

// MA 0x00183fe0 NullController::Update
void NullController::onFrameEnd() {
    if (m_altMode || m_camera == nullptr)
        return;
    if (!m_camera->isKindOf(classId("MACameraFree")))
        return;
    float a = 0.0f;
    float b = 0.0f;
    float c = 0.0f;
    float d = 0.0f;
    float e = 0.0f;
    float f = 0.0f;
    readFreeCameraInput(a, b, c, d, e, f);
    static_cast<MACameraFree*>(m_camera)->move(a, b, c, d, e, f); // MA 0x0013ed40
}

} // namespace ma::game
