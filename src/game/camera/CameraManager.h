#pragma once

// The camera manager (the singleton 0x00352480, 0x80 bytes; unit G15,
// local/re/maps/camera.md 2): every activated camera registers with it, and
// it puts cameras into the screen's slots. Slot 0 is the full screen (the
// cut-scenes), slot i the view of local player i - 1; each slot remembers
// the camera active in it and the player camera to come back to after a
// cut-scene. The viewports are in the 640x480 space (two players side by
// side, three or four in quarters).

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace ma::engine {
struct ViewportRect;
} // namespace ma::engine

namespace ma::game {

class MACamera;

class CameraManager {
public:
    static constexpr int kSlotCount = 13;
    // The players the slot loops cover (slots 1-12).
    static constexpr int kMaxPlayerSlots = 12;

    struct Slot {
        std::uint32_t activeUid = 0;       // +0x00 the camera active in the slot
        std::uint32_t playerCameraUid = 0; // +0x04 the camera to restore after a sequence
    };

    // MA 0x000dd470 CameraManager::CameraManager: both lists empty, every
    // slot 0 (and the singleton set).
    CameraManager();
    CameraManager(const CameraManager&) = delete;
    CameraManager& operator=(const CameraManager&) = delete;

    // MA 0x00011820 CameraManager::Get: the singleton, made on first use
    // (0x80 bytes; never destroyed in the original).
    static CameraManager& get();
    // OpenMA: the singleton when it exists.
    static CameraManager* instance();
    // OpenMA: forgets the singleton (tests, the soft relaunch).
    static void destroy();

    // MA 0x000dce10 CameraManager::GetPlayerSlot(player): the player's local
    // index + 1 (PlayerList::GetPlayer, MAPlayer::GetLocalIndex). OpenMA:
    // slot 1 for no player (the original reads the index of none).
    static std::int32_t playerSlot(std::int32_t playerIndex);
    // MA 0x000dce30 CameraManager::GetCameraCount
    std::int32_t cameraCount() const;
    // MA 0x000dce40 CameraManager::GetCameraAt: none for a negative index.
    // The original's range test (index < 0 and size <= index, as unsigned)
    // lets an index past the end read past the list; OpenMA answers none.
    MACamera* cameraAt(std::int32_t index) const;
    // MA 0x000dce70 CameraManager::FindCameraByUID(uid, out): the first
    // registered camera with the UID (true), or none (false).
    bool findCameraByUid(std::uint32_t uid, MACamera** out) const;
    // MA 0x000dceb0 CameraManager::GetSlotViewport(slot, out): the slot's
    // rectangle for the number of local players (PlayerList::CountLocal);
    // false (and `out` left) for a slot that has none.
    static bool slotViewport(std::int32_t slot, engine::ViewportRect* out);
    // MA 0x000dcfe0 CameraManager::FindDefaultCamera: the first registered
    // camera with Default Camera set.
    MACamera* findDefaultCamera() const;
    // MA 0x000dd010 CameraManager::RemoveCamera: the camera's first entry
    // erased.
    void removeCamera(MACamera* camera);
    // MA 0x000dd060 CameraManager::SetSlotCamera(camera, slot, enable):
    // without `enable` the camera's view is disabled; with it the camera is
    // put into the slot (its view enabled, the slot's viewport, its slot 31)
    // as the slot's active camera.
    void setSlotCamera(MACamera* camera, std::int32_t slot, bool enable);
    // MA 0x000dd0d0 CameraManager::DisableSlotCamera(slot): the registered
    // camera active in the slot has its view disabled; false when none is.
    bool disableSlotCamera(std::int32_t slot);
    // MA 0x000dd110 CameraManager::DisablePlayerSlots: for each player slot
    // (as many as the player list holds, at most 12) the active camera's
    // view disabled and the player frozen (MAPlayer::SetFrozen); true when
    // every slot had a camera.
    bool disablePlayerSlots();
    // MA 0x000dd1d0 CameraManager::Unregister: the view disabled when
    // enabled, then the camera removed.
    void unregisterCamera(MACamera* camera);
    // MA 0x000dd200 CameraManager::ActivateCamera(camera, slot): slot 0 (a
    // cut-scene) first disables slot 0 and every player slot (freezing the
    // players); another slot disables its own camera. Then the camera is put
    // into the slot.
    void activateCamera(MACamera* camera, std::int32_t slot);
    // MA 0x000dd270 CameraManager::Reset: both lists emptied, every slot 0.
    void reset();
    // MA 0x000dd4a0 CameraManager::Register and its copy MA 0x000dd500
    // (named Register_thunk, the one MACamera::Activate calls): appended
    // unless a camera with its UID is registered already.
    void registerCamera(MACamera* camera);
    // MA 0x000dd510 CameraManager::CollectPlayerCameras(player): the scratch
    // list (+0x0c) refilled with the player's children that are MACameras,
    // in order.
    void collectPlayerCameras(std::int32_t playerIndex);
    // MA 0x000dd5a0 CameraManager::GetNextPlayerCamera(player): of the
    // player's cameras, the one after the first whose view is enabled; the
    // first when none is enabled or the enabled one is the last. OpenMA: none
    // for a player without cameras (the original reads the empty list).
    MACamera* nextPlayerCamera(std::int32_t playerIndex);
    // MA 0x000dd5f0 CameraManager::FindPlayerDefaultCamera(player): the
    // player's first camera with Default Camera set.
    MACamera* findPlayerDefaultCamera(std::int32_t playerIndex);
    // MA 0x000dd640 CameraManager::SetPlayerCamera(player, enable): the
    // camera the player last reported active (MAPlayer +0xac), or with
    // `enable` the player's default camera, is set into the player's slot
    // (SetSlotCamera) and recorded as the slot's player camera.
    void setPlayerCamera(std::int32_t playerIndex, bool enable);
    // MA 0x000dd6c0 CameraManager::InitPlayerCameras: for every listed player
    // the camera it last reported active, else its default camera, is put
    // into its slot as both the active and the player camera.
    void initPlayerCameras();
    // MA 0x000dd7a0 CameraManager::RestoreSlot(slot): the slot's player
    // camera is put back into the slot (true). Without one, a player slot
    // asks SetPlayerCamera(the slot's local player, 1) (false).
    bool restoreSlot(std::int32_t slot);
    // MA 0x000dd840 CameraManager::RestorePlayerSlots: every player slot
    // restored and its player unfrozen; true when all were restored.
    bool restorePlayerSlots();
    // MA 0x000dd8b0 CameraManager::EndSequence(slot): the slot's active
    // camera disabled; slot 0 restores itself and the player slots, another
    // slot itself.
    void endSequence(std::int32_t slot);

    // The registered cameras (+0x00), in registration order.
    const std::vector<MACamera*>& cameras() const { return m_cameras; }
    // The scratch list of CollectPlayerCameras (+0x0c).
    const std::vector<MACamera*>& playerCameras() const { return m_playerCameras; }
    // +0x18: the slots. OpenMA: a slot outside 0-12 reads as empty.
    Slot slot(std::int32_t index) const;

private:
    // The steps SetSlotCamera, ActivateCamera, InitPlayerCameras and
    // RestoreSlot each inline: the view enabled (MACamera::EnableView), the
    // slot's viewport given to the render camera when the slot has one
    // (CameraNode::SetViewport), the camera's slot 31 (ConfigureForSlot).
    static void showInSlot(MACamera* camera, std::int32_t slot);
    // The first registered camera with the UID (the loops the functions
    // inline).
    MACamera* registeredWithUid(std::uint32_t uid) const;
    // OpenMA: the slot record, null outside 0-12 (the original does not
    // check).
    Slot* slotRecord(std::int32_t index);

    std::vector<MACamera*> m_cameras;       // +0x00
    std::vector<MACamera*> m_playerCameras; // +0x0c
    std::array<Slot, kSlotCount> m_slots{}; // +0x18
};

} // namespace ma::game
