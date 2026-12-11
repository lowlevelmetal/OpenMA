#include "game/player/MAPlayer.h"

#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/moe/MoeMsg.h"
#include "engine/physics/MoePhysicsBody.h"
#include "game/camera/CameraManager.h"
#include "game/camera/MACamera.h"
#include "game/camera/MACameraActiveMsg.h"
#include "game/entity/MACorporal.h"
#include "game/mech/MAMech.h"
#include "game/hud/MAPlayerHUD.h"
#include "game/frontend/PlayerProfile.h"
#include "game/mech/MAMover.h"
#include "game/player/CorporalController.h"
#include "game/player/G03Pending.h"
#include "game/player/GameOptions.h"
#include "game/player/MAInput.h"
#include "game/player/MAInputMsg.h"
#include "game/player/MechAssaultSettings.h"
#include "game/player/MechController.h"
#include "game/player/PlayerController.h"
#include "game/player/PlayerStats.h"
#include "game/world/EntityAccess.h"
#include "game/world/World.h"

#include <algorithm>

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
namespace pending = g03_pending;

namespace {

// 0x00387cf4..0x00387cfc
std::vector<MAPlayer*>& playerList() {
    static std::vector<MAPlayer*> list;
    return list;
}

// 0x00387cf0: input is blocked (PlayerList::SetInputBlocked).
bool g_inputBlocked = false;

// 0x00387c80 and the pairs at 0x00387c88: the vehicles DetachVehicles took
// off their players.
struct DetachedVehicle {
    MoeEntity* vehicle = nullptr; // 0x00387c88 + 8i
    MoeEntity* player = nullptr;  // 0x00387c8c + 8i
};
std::vector<DetachedVehicle> g_detached;

// 0x0034bd5c: a data byte that is 1 in retail (UpdateHUD and
// Game::RenderPlayerHUDs test it).
constexpr bool kHudEnabled = true;

// MA 0x002e83ac and the camera message type.
constexpr std::int32_t kCameraActiveMsgType = 0x68;
constexpr std::int32_t kReplyMsgType = 0x69;
// The mech type CreateVehicleController and CreateHUD treat apart (MAMech
// +0x4bc).
constexpr std::int32_t kMechType16 = 0x16;

MoeEntity* firstChildOfClass(const MoeEntity& entity, std::uint32_t id) {
    for (MoeEntity* c = entity.child(); c != nullptr; c = c->sibling()) {
        if (c->isKindOf(id))
            return c;
    }
    return nullptr;
}

} // namespace

MAPlayer* asMAPlayer(MoeEntity* entity) {
    if (entity == nullptr || entity->standInFor() != 0 || !entity->isKindOf(classId("MAPlayer")))
        return nullptr;
    return static_cast<MAPlayer*>(entity);
}

const MAPlayer* asMAPlayer(const MoeEntity* entity) {
    return asMAPlayer(const_cast<MoeEntity*>(entity));
}

// MA 0x000d3fe0 MAPlayer::MAPlayer
MAPlayer::MAPlayer() {
    m_targetList = pending::TargetList_create();
    m_flags |= engine::moe_flag::Group;
}

// MA 0x000d3c30 (the destructor): the queue, then the target list (MA
// 0x001166d0), then MADummyObj's (MA 0x0017c130).
MAPlayer::~MAPlayer() {
    m_bettyQueue.clear();
    if (m_targetList != nullptr)
        pending::TargetList_destroy(m_targetList);
}

// MA 0x000d42b0 MAPlayer::Create
std::unique_ptr<MoeEntity> MAPlayer::create() {
    return std::make_unique<MAPlayer>();
}

// MA 0x000d2380 MAPlayer::GetClassInfo
const moe::ClassInfo* MAPlayer::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAPlayer");
    return info;
}

// MA 0x000d2410
const char* MAPlayer::typeName() const {
    return "Player";
}

// MA 0x000d23c0
bool MAPlayer::isValidParent(MoeEntity* parent) {
    if (parent == nullptr)
        return false;
    return parent->isKindOf(classId("MATerrain")) || parent->isKindOf(classId("MAGroup"));
}

// MA 0x000d43a0
bool MAPlayer::validate(void* context, std::string& error) {
    if (!MADummyObj::validate(context, error))
        return false;
    if (parent() == nullptr) {
        error = "Player must have a parent";
        return false;
    }
    if (!parent()->isKindOf(classId("MATerrain")) && !parent()->isKindOf(classId("MAGroup"))) {
        error = "Player parent must be MATerrain or MAGroup class";
        return false;
    }
    int corporals = 0;
    for (MoeEntity* c = child(); c != nullptr; c = c->sibling()) {
        if (c->isKindOf(classId("MACorporal")) && ++corporals > 1) {
            error = "Player cannot have > 1 MACorporal child!";
            return false;
        }
    }
    return true;
}

// MA 0x000d2510
void MAPlayer::copyFrom(const MoeEntity& src, bool keepIdentity) {
    MADummyObj::copyFrom(src, keepIdentity);
}

// MA 0x000d4150
bool MAPlayer::activate() {
    if (!MADummyObj::activate())
        return false;
    m_stats = std::make_unique<PlayerStats>();
    PlayerList::add(this);
    return true;
}

// MA 0x000d37e0
void MAPlayer::onRemove() {
    m_stats.reset();
    m_controller.reset();
    if (m_hud != nullptr) {
        delete m_hud; // slot 0 MA 0x00186eb0
        m_hud = nullptr;
    }
    m_hudCreated = false;
    MADummyObj::onRemove();
    PlayerList::remove(this);
}

// MA 0x000d4360
void MAPlayer::update(std::uint32_t dtMs) {
    MADummyObj::update(dtMs);
    if (m_local) {
        scheduleBettyChecks();
        bettyUpdate();
    }
    attachController();
    bindController();
}

// MA 0x000d3450 MAPlayer::Execute
void MAPlayer::execute(std::uint32_t /*dtMs*/) {
    updateHUD();
}

// MA 0x000d3660 MAPlayer::HandleMessage
void MAPlayer::handleMessage(engine::MoeMsg& msg) {
    MADummyObj::handleMessage(msg);
    switch (msg.type()) {
    case MAInputMsg::kType:
        onInputMsg(msg);
        return;
    case kCameraActiveMsgType:
        onCameraActiveMsg(msg);
        return;
    case kReplyMsgType:
        // With a HUD the original reads the message's sender and keeps
        // nothing of it.
        return;
    default:
        return;
    }
}

// MA 0x000d2600 MAPlayer::OnInputMsg
void MAPlayer::onInputMsg(const engine::MoeMsg& msg) {
    const InputEvent& event = static_cast<const MAInputMsg&>(msg).event();
    const InputEvent copy = event;
    if (copy.id == input_action::CycleCamera && copy.value != 0.0f && copy.previousValue == 0.0f) {
        CameraManager& cameras = CameraManager::get();                // MA 0x00011820
        const std::int32_t slot = CameraManager::playerSlot(m_index); // MA 0x000dce10
        // OpenMA: nothing for a player without cameras (the original reads
        // the empty list).
        if (MACamera* next = cameras.nextPlayerCamera(m_index)) // MA 0x000dd5a0
            cameras.activateCamera(next, slot);                 // MA 0x000dd200
    }
    MoeEntity* camera = library() != nullptr ? library()->findByUid(m_cameraUid, true) : nullptr;
    if (!m_controller)
        return;
    if (!m_frozen && camera != nullptr && !g_inputBlocked)
        m_controller->onAction(event);
    else
        m_controller->onActionInactive(event);
}

// MA 0x000d3140 MAPlayer::OnCameraActiveMsg
void MAPlayer::onCameraActiveMsg(engine::MoeMsg& msg) {
    MoeEntity* sender = msg.sender() != nullptr ? static_cast<MoeEntity*>(msg.sender()) : nullptr;
    m_previousCameraUid = m_cameraUid;
    const MACameraActiveMsg* cameraMsg = MACameraActiveMsg::from(msg); // its +0x18
    if (cameraMsg != nullptr && cameraMsg->active) {
        // The original asks IsKindOf(MACamera) of the sender and ignores the
        // answer. OpenMA: a message without a sender (none is sent) is taken
        // as UID 0.
        m_cameraUid = sender != nullptr ? sender->uid() : 0;
        if (m_hud != nullptr)
            m_hud->setCamera(m_cameraUid); // slot 3 MA 0x001850d0
    } else {
        m_cameraUid = 0;
        if (m_hud != nullptr)
            m_hud->setCamera(0);
    }
    if (MoeEntity* v = vehicle()) {
        msg.setReceiver(v);
        msg.post();
    }
}

// MA 0x000d2460 MAPlayer::OnWeaponGroupSelected
void MAPlayer::onWeaponGroupSelected(std::int32_t group, std::uint32_t info) {
    if (m_hud == nullptr)
        return;
    m_hud->selectWeaponGroup(group);                          // slot 4 MA 0x001995f0
    m_hud->setSelectedGroup(static_cast<std::uint8_t>(info)); // +0xe4
}

// MA 0x000d3720 MAPlayer::AttachController
void MAPlayer::attachController() {
    if (m_hudCreated || !m_inputActive)
        return;
    MoeEntity* v = vehicle();
    if (v != nullptr && v->hasFlag(engine::moe_flag::ExecuteEnabled)) {
        // Slot 34 with the player index (MACorporal's MA 0x000e7c60
        // FreezeSteer ignores it).
        entity_access::slot34(v, m_index);
        m_hudCreated = createHUD(v);
        m_loadoutTemplate = v->templateId(); // MA 0x0006d530
        destroyController();
    }
    if (!m_controller) {
        m_controller = createVehicleController(v);
        const bool invert = localIndex() > 0 ? profiles::slot(1).invertY() : profiles::slot(0).invertY();
        if (m_controller)
            m_controller->setInvertY(invert);
    }
}

// MA 0x000d2bc0 MAPlayer::BindController
void MAPlayer::bindController() {
    if (!m_controller)
        return;
    MoeEntity* v = vehicle();
    MoeEntity* camera = library() != nullptr ? library()->findInUidMap(m_cameraUid) : nullptr;
    if (camera != nullptr && !camera->isKindOf(classId("MACamera")))
        camera = nullptr;
    m_controller->bind(camera, v, m_hud);
}

// MA 0x000d2940 MAPlayer::CreateVehicleController
std::unique_ptr<PlayerController> MAPlayer::createVehicleController(MoeEntity* v) {
    std::unique_ptr<PlayerController> controller;
    if (v == nullptr || !v->hasFlag(engine::moe_flag::ExecuteEnabled)) {
        controller = std::make_unique<NullController>();
    } else if (v->isKindOf(classId("MAMech"))) {
        if (asMech(v)->mechType() == kMechType16)
            controller = std::make_unique<MoverController>();
        else
            controller = std::make_unique<MechController>();
    } else if (v->isKindOf(classId("MAFlyer"))) {
        controller = std::make_unique<FlyerController>();
    } else if (v->isKindOf(classId("MAMover"))) {
        controller = std::make_unique<MoverController>();
    } else if (v->isKindOf(classId("MACorporal"))) {
        controller = std::make_unique<CorporalController>();
    } else {
        return nullptr;
    }
    controller->setOwner(this);
    if (MACamera* camera = asMACamera(controller->getCamera(library(), this))) {
        CameraManager& cameras = CameraManager::get();                // MA 0x00011820
        const std::int32_t slot = CameraManager::playerSlot(m_index); // MA 0x000dce10
        cameras.activateCamera(camera, slot);                         // MA 0x000dd200
    }
    return controller;
}

// MA 0x000d3580 MAPlayer::CreateHUD
bool MAPlayer::createHUD(MoeEntity* v) {
    if (v == nullptr)
        return false;
    const MACorporal* corporal = asCorporal(v);
    if (m_hud == nullptr && corporal != nullptr && corporal->weaponLoadout() != nullptr) {
        m_hud = new MAPlayerHUD();                                       // MA 0x00185190 (0x268 bytes)
        m_hud->init(library(), World::get().sceneMgr(), m_cameraUid, v); // slot 1 MA 0x00185360
        m_hud->setFireEnabled(true);                                     // slot 22 MA 0x00185300
        return true;
    }
    return hasMechType16();
}

// MA 0x000d2c20 MAPlayer::UpdateHUD
void MAPlayer::updateHUD() {
    MoeEntity* v = firstChildOfClass(*this, classId("MACorporal"));
    if (!kHudEnabled || m_hud == nullptr || v == nullptr || !v->isKindOf(classId("MAMover")))
        return;
    MACorporal* corporal = asCorporal(v);
    m_hud->update(corporal->groupInRange(corporal->selectedWeaponGroup())); // slot 6 MA 0x00186bb0
}

// MA 0x000d24a0
void MAPlayer::destroyController() {
    m_controller.reset();
}

// MA 0x000d24e0 (named MAPlayer::DestroyCameraController)
void MAPlayer::destroyHUD() {
    if (m_hud != nullptr) {
        delete m_hud; // slot 0 MA 0x00186eb0
        m_hud = nullptr;
    }
    m_hudCreated = false;
}

// MA 0x000d24c0 MAPlayer::DrawHUDMarkers
void MAPlayer::drawHUDMarkers(std::uint32_t arg) {
    if (m_hud != nullptr)
        m_hud->drawMarkers(arg != 0); // slot 8 MA 0x001850c0
}

// MA 0x000d2540
void MAPlayer::setControllerInvertY(bool on) {
    if (m_controller)
        m_controller->setInvertY(on);
}

// MA 0x000d2da0 MAPlayer::SetFrozen
void MAPlayer::setFrozen(bool on) {
    MoeEntity* v = vehicle();
    if (v == nullptr)
        return;
    MACorporal* corporal = asCorporal(v);
    if (on) {
        if (engine::MoePhysicsBody* body = corporal->physicsBody()) {
            body->setKinematic(true);
            body->setKinematicRotation(true);
        }
        corporal->setIndestructible(true);
        m_frozen = true;
        return;
    }
    corporal->setIndestructible(false);
    m_frozen = false;
}

// MA 0x000d2700 MAPlayer::GetLocalIndex
std::int32_t MAPlayer::localIndex() const {
    std::int32_t index = 0;
    for (const MAPlayer* p : playerList()) {
        if (!p->m_local)
            continue;
        if (p == this)
            return index;
        ++index;
    }
    return 0;
}

// MA 0x000d2880 MAPlayer::GetVehicle
MoeEntity* MAPlayer::vehicle() const {
    return firstChildOfClass(*this, classId("MACorporal"));
}

// MA 0x000d2840 MAPlayer::GetVehicleUID
std::uint32_t MAPlayer::vehicleUid() const {
    const MoeEntity* v = vehicle();
    return v != nullptr ? v->uid() : 0;
}

// MA 0x000d2ca0 MAPlayer::FindFreeCamera
MoeEntity* MAPlayer::findFreeCameraOf(const MoeEntity& entity) {
    return firstChildOfClass(entity, classId("MACameraFree"));
}

// MA 0x000d28c0
MoeEntity* MAPlayer::findInput() const {
    const std::uint32_t inputId = classId("MAInput");
    for (MoeEntity* c = child(); c != nullptr; c = c->sibling()) {
        if (c->isKindOf(inputId)) {
            const MAInput* input = asMAInput(c);
            if (input != nullptr && !input->cameraOnly())
                return c;
        }
        if (m_inputUid != 0 && c->uid() == m_inputUid) {
            MoeEntity* first = c->child();
            if (first != nullptr && first->isExactly(inputId)) {
                const MAInput* input = asMAInput(first);
                if (input != nullptr && !input->cameraOnly())
                    return c;
            }
        }
    }
    return nullptr;
}

// MA 0x000d30f0
bool MAPlayer::hasMechType16() const {
    MoeEntity* v = vehicle();
    if (v == nullptr || !v->isKindOf(classId("MAMech")))
        return false;
    return asMech(v)->mechType() == kMechType16;
}

// MA 0x000e5850 MAPlayer::AddStat
void MAPlayer::addStat(std::int32_t stat, std::int32_t amount) {
    PlayerStats& stats = *m_stats;
    const std::int32_t value = stats.get(stat);
    stats.set(stat, static_cast<std::int32_t>(static_cast<std::uint32_t>(value) +
                                              static_cast<std::uint32_t>(amount)));
    (void)stats.get(stat);
}

// MA 0x000d2580
void MAPlayer::setName(std::u16string_view name) {
    m_name.assign(name);
}

// MA 0x000d2f90
void MAPlayer::startPowerupTimer(std::int32_t id) {
    PowerupTimer& timer = m_powerupTimers[static_cast<std::size_t>(m_powerupTimerIndex)];
    timer.id = id;
    timer.started = static_cast<float>(engine::gameTimer().gameTime());
    timer.running = true;
    m_powerupTimerIndex = 0;
}

// MA 0x000d2fe0
X87 MAPlayer::powerupTimeLeft(std::int32_t i, float duration) {
    // OpenMA: only slot 0 exists (the original reads past it for others).
    if (i != 0)
        return 0.0;
    PowerupTimer& timer = m_powerupTimers[0];
    if (!timer.running)
        return 0.0;
    const X87 end = static_cast<X87>(duration) + static_cast<X87>(timer.started);
    const X87 now = engine::gameTimer().gameTime();
    if (end > now)
        return end - now;
    timer.running = false;
    return 0.0;
}

// MA 0x000d2560
std::int32_t MAPlayer::powerupTimerId(std::int32_t i) const {
    return i == 0 ? m_powerupTimers[0].id : 0; // OpenMA: as powerupTimeLeft
}

// --- the player list --------------------------------------------------------------------------

namespace PlayerList {

const std::vector<MAPlayer*>& players() {
    return playerList();
}

// MA 0x000d3f60
void add(MAPlayer* player) {
    auto& list = playerList();
    for (const MAPlayer* p : list) {
        if (p->uid() == player->uid())
            return;
    }
    player->setIndex(static_cast<std::int32_t>(list.size()));
    list.push_back(player);
}

// MA 0x000d36c0
void remove(MAPlayer* player) {
    auto& list = playerList();
    const auto it = std::find(list.begin(), list.end(), player);
    if (it != list.end())
        list.erase(it);
}

void clear() {
    playerList().clear();
    g_detached.clear();
    g_inputBlocked = false;
}

// MA 0x000d2770 PlayerList::GetPlayer
MoeEntity* getPlayer(std::int32_t index, engine::MoeEntityLibrary* library) {
    if (index < 0 || index >= MAPlayer::kMaxPlayers)
        return nullptr;
    if (library == nullptr) {
        const auto& list = playerList();
        if (index < static_cast<std::int32_t>(list.size()))
            return list[static_cast<std::size_t>(index)];
        return nullptr;
    }
    MoeEntity* root = library->root();
    if (root == nullptr || !root->isKindOf(classId("MARoot")))
        return nullptr;
    for (MoeEntity* c = root->child(); c != nullptr; c = c->sibling()) {
        if (!c->isKindOf(classId("MATerrain")))
            continue;
        // The first MATerrain: its index-th MAPlayer child.
        std::int32_t count = 0;
        for (MoeEntity* p = c->child(); p != nullptr; p = p->sibling()) {
            if (p->isKindOf(classId("MAPlayer")) && ++count > index)
                return p;
        }
        return nullptr;
    }
    return nullptr;
}

// MA 0x000d2740
std::uint32_t playerUid(std::int32_t index) {
    const auto& list = playerList();
    if (index < 0 || index >= static_cast<std::int32_t>(list.size()))
        return 0;
    return list[static_cast<std::size_t>(index)]->uid();
}

// MA 0x000d2e70 PlayerList::GetLocal
MAPlayer* local(std::int32_t i) {
    std::int32_t index = 0;
    for (MAPlayer* p : playerList()) {
        if (!p->isLocal())
            continue;
        if (index == i)
            return p;
        ++index;
    }
    return nullptr;
}

// MA 0x000d2ec0 PlayerList::CountLocal
std::int32_t countLocal() {
    std::int32_t count = 0;
    for (const MAPlayer* p : playerList()) {
        if (p->isLocal())
            ++count;
    }
    return count;
}

// MA 0x000d2e20 PlayerList::CollectPlayerCB
bool collectPlayerCB(MoeEntity& entity) {
    if (entity.isExactly(classId("MAPlayer"))) {
        const MAPlayer* player = asMAPlayer(&entity);
        g_detached.push_back({player != nullptr ? player->vehicle() : nullptr, &entity});
    }
    return true;
}

// MA 0x000d2ef0 PlayerList::DetachVehicles
void detachVehicles(engine::MoeEntityLibrary* library, bool reattach) {
    if (!reattach) {
        MoeEntity* root = library != nullptr ? library->root() : nullptr;
        if (root == nullptr)
            return;
        g_detached.clear();
        engine::traversePreOrder(*root, collectPlayerCB);
        for (const DetachedVehicle& d : g_detached) {
            if (d.vehicle != nullptr) // OpenMA: a player without a vehicle (the original unlinks null)
                d.vehicle->unlink();
        }
        return;
    }
    for (const DetachedVehicle& d : g_detached) {
        if (d.vehicle != nullptr)
            d.vehicle->attachTo(d.player, false);
    }
}

// MA 0x000d2cd0
void resetLives() {
    MoeEntity* settings = GameOptions::get().settingsEntity();
    const MechAssaultSettings* s = asMechAssaultSettings(settings);
    const std::int32_t lives = s != nullptr ? s->mechLives() : 0;
    for (MAPlayer* p : playerList())
        p->setLives(lives);
}

// MA 0x000d2d10
void setInputBlocked(bool on) {
    g_inputBlocked = on;
    if (!on || !GameOptions::get().isMultiplayer())
        return;
    const auto& list = playerList();
    for (std::size_t i = 0; i < list.size(); ++i) {
        // The original reads each entry through GetPlayer's bounds (0-11).
        MAPlayer* p = i < static_cast<std::size_t>(MAPlayer::kMaxPlayers) ? list[i] : nullptr;
        if (p == nullptr || !p->isLocal())
            continue;
        MACorporal* v = asCorporal(p->vehicle());
        if (v == nullptr)
            continue;
        if (engine::MoePhysicsBody* body = v->physicsBody()) {
            body->setKinematic(true);
            body->setKinematicRotation(true);
        }
    }
}

bool inputBlocked() {
    return g_inputBlocked;
}

// MA 0x000d3030
void removeNetPlayer(std::int32_t netId) {
    const auto& list = playerList();
    for (std::size_t i = 0; i < list.size(); ++i) {
        MAPlayer* p = i < static_cast<std::size_t>(MAPlayer::kMaxPlayers) ? list[i] : nullptr;
        if (p == nullptr || p->netId() != netId)
            continue;
        p->setCanBeIt(false);
        if (MACorporal* v = asCorporal(p->vehicle())) {
            v->spawnPowerups();
            v->setPendingDelete(true);
        }
        if (World::get().itPlayer() == static_cast<std::int32_t>(i))
            World::get().pickRandomPlayer();
    }
}

// MA 0x000d3460
bool localInputConnected(std::int32_t localIndex) {
    if (localIndex < 0 || localIndex >= countLocal())
        return false;
    MAPlayer* p = local(localIndex);
    if (p == nullptr)
        return false;
    MAInput* input = asMAInput(p->findInput());
    return input != nullptr && input->isConnected();
}

// MA 0x000d34a0
void setLocalInputConnected(std::int32_t localIndex, bool on) {
    if (localIndex < 0 || localIndex >= countLocal())
        return;
    MAPlayer* p = local(localIndex);
    if (p == nullptr)
        return;
    if (MAInput* input = asMAInput(p->findInput()))
        input->setConnected(on);
}

// MA 0x000d34e0
std::int32_t localInputDevice(std::int32_t localIndex) {
    if (localIndex < 0 || localIndex >= countLocal())
        return 0;
    MAPlayer* p = local(localIndex);
    if (p == nullptr)
        return 0;
    const MAInput* input = asMAInput(p->findInput());
    return input != nullptr ? input->device() : 0;
}

} // namespace PlayerList

} // namespace ma::game
