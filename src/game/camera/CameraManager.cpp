#include "game/camera/CameraManager.h"

#include "engine/render/mgD3DCamera.h"
#include "game/camera/MACamera.h"
#include "game/camera/MACameraNode.h"
#include "game/player/MAPlayer.h"

#include <algorithm>

namespace ma::game {

namespace {

std::unique_ptr<CameraManager> g_manager; // 0x00352480

// The player list's size, the bound of the slot loops.
std::int32_t playerCount() {
    return static_cast<std::int32_t>(PlayerList::players().size());
}

MAPlayer* playerAt(std::int32_t index) {
    return asMAPlayer(PlayerList::getPlayer(index, nullptr)); // MA 0x000d2770
}

} // namespace

// MA 0x000dd470 CameraManager::CameraManager
CameraManager::CameraManager() = default;

// MA 0x00011820 CameraManager::Get
CameraManager& CameraManager::get() {
    if (!g_manager)
        g_manager = std::make_unique<CameraManager>();
    return *g_manager;
}

CameraManager* CameraManager::instance() {
    return g_manager.get();
}

void CameraManager::destroy() {
    g_manager.reset();
}

CameraManager::Slot CameraManager::slot(std::int32_t index) const {
    if (index < 0 || index >= kSlotCount)
        return {};
    return m_slots[static_cast<std::size_t>(index)];
}

CameraManager::Slot* CameraManager::slotRecord(std::int32_t index) {
    if (index < 0 || index >= kSlotCount)
        return nullptr;
    return &m_slots[static_cast<std::size_t>(index)];
}

MACamera* CameraManager::registeredWithUid(std::uint32_t uid) const {
    for (MACamera* camera : m_cameras) {
        if (camera->uid() == uid)
            return camera;
    }
    return nullptr;
}

void CameraManager::showInSlot(MACamera* camera, std::int32_t slot) {
    camera->enableView(); // MA 0x0013fac0
    engine::ViewportRect viewport;
    // OpenMA: a render camera without a renderer camera (tests) takes no
    // viewport.
    if (slotViewport(slot, &viewport) && camera->renderNode() != nullptr &&
        camera->renderNode()->camera() != nullptr)
        camera->renderNode()->setViewport(viewport); // MA 0x00056760
    camera->configureForSlot();                      // slot 31 (+0x7c)
}

// MA 0x000dce10 CameraManager::GetPlayerSlot
std::int32_t CameraManager::playerSlot(std::int32_t playerIndex) {
    MAPlayer* player = playerAt(playerIndex);
    return (player != nullptr ? player->localIndex() : 0) + 1; // MA 0x000d2700
}

// MA 0x000dce30 CameraManager::GetCameraCount
std::int32_t CameraManager::cameraCount() const {
    return static_cast<std::int32_t>(m_cameras.size());
}

// MA 0x000dce40 CameraManager::GetCameraAt
MACamera* CameraManager::cameraAt(std::int32_t index) const {
    if (index < 0 || index >= cameraCount())
        return nullptr;
    return m_cameras[static_cast<std::size_t>(index)];
}

// MA 0x000dce70 CameraManager::FindCameraByUID
bool CameraManager::findCameraByUid(std::uint32_t uid, MACamera** out) const {
    *out = registeredWithUid(uid);
    return *out != nullptr;
}

// MA 0x000dceb0 CameraManager::GetSlotViewport
bool CameraManager::slotViewport(std::int32_t slot, engine::ViewportRect* out) {
    const std::int32_t locals = PlayerList::countLocal(); // MA 0x000d2ec0
    const auto set = [out](std::int32_t x, std::int32_t y, std::int32_t w, std::int32_t h) {
        *out = {x, y, w, h};
        return true;
    };
    switch (slot) {
    case 0:
        return set(0, 0, 640, 480);
    case 1:
        if (locals == 1)
            return set(0, 0, 640, 480);
        if (locals == 2)
            return set(0, 0, 320, 480);
        if (locals == 3 || locals == 4)
            return set(0, 0, 320, 240);
        return false;
    case 2:
        if (locals == 2)
            return set(320, 0, 320, 480);
        if (locals == 3 || locals == 4)
            return set(320, 0, 320, 240);
        return false;
    case 3:
        if (locals == 3 || locals == 4)
            return set(0, 240, 320, 240);
        return false;
    case 4:
        if (locals == 4)
            return set(320, 240, 320, 240);
        return false;
    default:
        return false;
    }
}

// MA 0x000dcfe0 CameraManager::FindDefaultCamera
MACamera* CameraManager::findDefaultCamera() const {
    for (MACamera* camera : m_cameras) {
        if (camera->isDefaultCamera())
            return camera;
    }
    return nullptr;
}

// MA 0x000dd010 CameraManager::RemoveCamera
void CameraManager::removeCamera(MACamera* camera) {
    const auto it = std::find(m_cameras.begin(), m_cameras.end(), camera);
    if (it != m_cameras.end())
        m_cameras.erase(it);
}

// MA 0x000dd060 CameraManager::SetSlotCamera
void CameraManager::setSlotCamera(MACamera* camera, std::int32_t slot, bool enable) {
    if (!enable) {
        camera->disableView(); // MA 0x0013fbe0
        return;
    }
    showInSlot(camera, slot);
    if (Slot* s = slotRecord(slot))
        s->activeUid = camera->uid();
}

// MA 0x000dd0d0 CameraManager::DisableSlotCamera
bool CameraManager::disableSlotCamera(std::int32_t slot) {
    MACamera* camera = registeredWithUid(this->slot(slot).activeUid);
    if (camera == nullptr)
        return false;
    camera->disableView();
    return true;
}

// MA 0x000dd110 CameraManager::DisablePlayerSlots
bool CameraManager::disablePlayerSlots() {
    const std::int32_t count = std::min(playerCount(), kMaxPlayerSlots);
    bool all = true;
    for (std::int32_t i = 1; i <= count; ++i) {
        bool found = false;
        if (MACamera* camera = registeredWithUid(m_slots[static_cast<std::size_t>(i)].activeUid)) {
            camera->disableView();
            found = true;
        }
        all = all && found;
        if (MAPlayer* player = playerAt(i - 1))
            player->setFrozen(true); // MA 0x000d2da0
    }
    return all;
}

// MA 0x000dd1d0 CameraManager::Unregister
void CameraManager::unregisterCamera(MACamera* camera) {
    if (camera->viewEnabled())
        camera->disableView();
    removeCamera(camera);
}

// MA 0x000dd200 CameraManager::ActivateCamera
void CameraManager::activateCamera(MACamera* camera, std::int32_t slot) {
    if (slot == 0) {
        disableSlotCamera(0);
        disablePlayerSlots();
    } else {
        disableSlotCamera(slot);
    }
    showInSlot(camera, slot);
    if (Slot* s = slotRecord(slot))
        s->activeUid = camera->uid();
}

// MA 0x000dd270 CameraManager::Reset
void CameraManager::reset() {
    m_playerCameras.clear();
    m_cameras.clear();
    m_slots.fill({});
}

// MA 0x000dd4a0 CameraManager::Register, MA 0x000dd500 (its copy)
void CameraManager::registerCamera(MACamera* camera) {
    if (registeredWithUid(camera->uid()) != nullptr)
        return;
    m_cameras.push_back(camera);
}

// MA 0x000dd510 CameraManager::CollectPlayerCameras
void CameraManager::collectPlayerCameras(std::int32_t playerIndex) {
    m_playerCameras.clear();
    engine::MoeEntity* player = PlayerList::getPlayer(playerIndex, nullptr);
    if (player == nullptr)
        return;
    for (engine::MoeEntity* c = player->child(); c != nullptr; c = c->sibling()) {
        if (MACamera* camera = asMACamera(c))
            m_playerCameras.push_back(camera);
    }
}

// MA 0x000dd5a0 CameraManager::GetNextPlayerCamera
MACamera* CameraManager::nextPlayerCamera(std::int32_t playerIndex) {
    collectPlayerCameras(playerIndex);
    if (m_playerCameras.empty())
        return nullptr; // OpenMA: the original reads the empty list's first entry
    auto it = m_playerCameras.begin();
    for (; it != m_playerCameras.end(); ++it) {
        if ((*it)->viewEnabled()) {
            ++it;
            break;
        }
    }
    return it == m_playerCameras.end() ? m_playerCameras.front() : *it;
}

// MA 0x000dd5f0 CameraManager::FindPlayerDefaultCamera
MACamera* CameraManager::findPlayerDefaultCamera(std::int32_t playerIndex) {
    collectPlayerCameras(playerIndex);
    for (MACamera* camera : m_playerCameras) {
        if (camera->isDefaultCamera())
            return camera;
    }
    return nullptr;
}

// MA 0x000dd640 CameraManager::SetPlayerCamera
void CameraManager::setPlayerCamera(std::int32_t playerIndex, bool enable) {
    MAPlayer* player = playerAt(playerIndex);
    MACamera* camera = nullptr;
    if (player != nullptr)
        findCameraByUid(player->cameraUid(), &camera);
    if (camera == nullptr) {
        if (!enable)
            return;
        camera = findPlayerDefaultCamera(playerIndex);
        if (camera == nullptr)
            return;
    }
    player = playerAt(playerIndex);
    const std::int32_t slot = (player != nullptr ? player->localIndex() : 0) + 1;
    setSlotCamera(camera, slot, enable);
    if (Slot* s = slotRecord(slot))
        s->playerCameraUid = camera->uid();
}

// MA 0x000dd6c0 CameraManager::InitPlayerCameras
void CameraManager::initPlayerCameras() {
    const std::int32_t count = playerCount();
    for (std::int32_t i = 0; i < count; ++i) {
        MACamera* camera = nullptr;
        if (MAPlayer* player = playerAt(i))
            camera = registeredWithUid(player->cameraUid());
        if (camera == nullptr)
            camera = findPlayerDefaultCamera(i);
        if (camera == nullptr)
            continue;
        MAPlayer* player = playerAt(i);
        const std::int32_t slot = (player != nullptr ? player->localIndex() : 0) + 1;
        showInSlot(camera, slot);
        if (Slot* s = slotRecord(slot)) {
            s->activeUid = camera->uid();
            s->playerCameraUid = camera->uid();
        }
    }
}

// MA 0x000dd7a0 CameraManager::RestoreSlot
bool CameraManager::restoreSlot(std::int32_t slot) {
    if (MACamera* camera = registeredWithUid(this->slot(slot).playerCameraUid)) {
        showInSlot(camera, slot);
        if (Slot* s = slotRecord(slot))
            s->activeUid = camera->uid();
        return true;
    }
    if (slot != 0) {
        // OpenMA: no local player for the slot does nothing (the original
        // reads the index of none).
        if (MAPlayer* player = PlayerList::local(slot - 1)) // MA 0x000d2e70
            setPlayerCamera(player->index(), true);
    }
    return false;
}

// MA 0x000dd840 CameraManager::RestorePlayerSlots
bool CameraManager::restorePlayerSlots() {
    const std::int32_t count = std::min(playerCount(), kMaxPlayerSlots);
    bool all = true;
    for (std::int32_t i = 1; i <= count; ++i) {
        const bool restored = restoreSlot(i);
        all = all && restored;
        if (MAPlayer* player = playerAt(i - 1))
            player->setFrozen(false);
    }
    return all;
}

// MA 0x000dd8b0 CameraManager::EndSequence
void CameraManager::endSequence(std::int32_t slot) {
    if (MACamera* camera = registeredWithUid(this->slot(slot).activeUid))
        camera->disableView();
    if (slot == 0) {
        restoreSlot(0);
        restorePlayerSlots();
        return;
    }
    restoreSlot(slot);
}

} // namespace ma::game
