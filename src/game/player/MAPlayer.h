#pragma once

// MAPlayer (MoeClassInfo 0x0034bd34, 0x1e0 bytes, primary vtable 0x002fa4c0
// with 26 slots, property interface 0x002fa4b4 at +0x20, message receiver
// 0x002fa4ac at +0x24; unit G03, local/re/maps/input.md 4.2, gameobj.md 4.5
// and 7): a player in the level, a placeholder under the terrain (or a group)
// whose first MACorporal child is the vehicle it pilots and whose MAInput
// child reads its pad. It keeps the player's camera, the controller that
// turns its input into the vehicle's actions, the HUD, the statistics, the
// lives and respawn data, and the voice warnings ("Betty").
//
// Every activated player is in the player list (0x00387cf4, PlayerList
// below), in activation order; a player's index (+0xa8) is its place there.
//
// Slots kept: 0, 5, 6, 12, 13, 15, 19 MoeEntity's, 11 MA 0x001433e0 (true),
// 21-23 MAEntity's, 24 and 25 MADummyObj's (MA 0x000d3cb0, 0x000d3cc0, given
// to this unit and written inline in MADummyObj.h). The property slots
// MA 0x000d23a0 (SaveProperties) and MA 0x000d23b0 (LoadProperties) are
// copies of MADummyObj's and are inherited. Slots 16-18 (MA 0x000d2420, 0x000d2440,
// 0x000d2450) are the editor's.

#include "core/Math.h"
#include "game/entity/MADummyObj.h"
#include "game/weapons/TargetList.h"

#include <array>
#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <vector>

namespace ma::engine {
class MoeEntityLibrary;
class MoeMsg;
} // namespace ma::engine

namespace ma::game {

class MAInput;
class MAPlayerHUD;
class PlayerController;
class PlayerStats;

class MAPlayer : public MADummyObj {
public:
    // The player list's capacity (PlayerList::GetPlayer's bound) and the
    // index a player has until it is activated.
    static constexpr std::int32_t kMaxPlayers = 12;

    // One request in the voice-warning queue (+0x1ac, an STLport deque of
    // 8-byte entries; MA 0x000d3850, 0x000d38d0, 0x000d3ab0, 0x000d3b92 and
    // 0x000d3d70 are its node allocation, pop_front, map set-up, unwinding
    // and push_back, a std::deque here).
    struct BettyRequest {
        std::int32_t kind = 0;  // 0 heat critical, 1 damage critical
        float threshold = 0.0f; // the heat (85) or health fraction (0.35) to compare with
    };

    // MA 0x000d3fe0 MAPlayer::MAPlayer: MADummyObj's, then the members as
    // declared (index 12, local, may be "it"), the target list's
    // constructor, the queue set up empty, MoeEntity's flag 0x8.
    MAPlayer();
    // MA 0x000d42b0 MAPlayer::Create (0x1e0 bytes from "Moe\MoeEntity").
    static std::unique_ptr<engine::MoeEntity> create();

    // --- primary vtable 0x002fa4c0 --------------------------------------------
    // slot 1 (+0x04) MA 0x000d3da0 (deleting), MA 0x000d3c30 (the
    // destructor: the queue's nodes and the target list freed, then
    // MADummyObj's).
    ~MAPlayer() override;
    // slot 2 (+0x08) MA 0x000d43a0: MADummyObj's (MA 0x00133f70), then
    // "Player must have a parent", "Player parent must be MATerrain or MAGroup
    // class" and "Player cannot have > 1 MACorporal child!".
    bool validate(void* context, std::string& error) override;
    // slot 3 (+0x0c) MA 0x000d23c0: an MATerrain or an MAGroup.
    bool isValidParent(engine::MoeEntity* parent) override;
    // slot 4 (+0x10) MA 0x000d2410: "Player".
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x000d4360: MADummyObj's (MA 0x00124720); a local
    // player's voice warnings scheduled and played; then AttachController and
    // BindController.
    void update(std::uint32_t dtMs) override;
    // slot 8 (+0x20) MA 0x000d3450 MAPlayer::Execute: UpdateHUD.
    void execute(std::uint32_t dtMs) override;
    // slot 9 (+0x24) MA 0x000d4150: MADummyObj's (MA 0x00122280); the
    // statistics created; the player added to the list.
    bool activate() override;
    // slot 10 (+0x28) MA 0x000d37e0: the statistics, the controller and the
    // HUD deleted; MADummyObj's (MA 0x00124670); the player taken off the
    // list.
    void onRemove() override;
    // slot 14 (+0x38) MA 0x000d2510: MADummyObj's (the IsKindOf(MAPlayer)
    // test before it is unused).
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x000d2380 MAPlayer::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // --- message receiver (+0x24, vtable 0x002fa4ac) --------------------------
    // slot 0 MA 0x000d3660 MAPlayer::HandleMessage: MoeEntity's (MA
    // 0x00126890), then input messages (0x67) to OnInputMsg and camera
    // messages (0x68) to OnCameraActiveMsg. A 0x69 with a HUD reads the
    // sender and does nothing more.
    void handleMessage(engine::MoeMsg& msg) override;

    // --- non-virtual -------------------------------------------------------------
    // MA 0x000d2600 MAPlayer::OnInputMsg: the press of action 22 activates
    // the player's next camera; then the event goes to the controller's
    // OnAction while the player is not frozen, its camera exists and input
    // is not blocked, else to OnActionInactive.
    void onInputMsg(const engine::MoeMsg& msg);
    // MA 0x000d3140 MAPlayer::OnCameraActiveMsg: the camera UID moves to
    // +0xb0; an activation takes the sender's UID, a deactivation 0, the HUD
    // hears it; then the message goes on to the vehicle.
    void onCameraActiveMsg(engine::MoeMsg& msg);
    // MA 0x000d2460 MAPlayer::OnWeaponGroupSelected(group, info): the HUD's
    // slot 4 hears the group and its byte +0xe4 takes `info`.
    void onWeaponGroupSelected(std::int32_t group, std::uint32_t info);
    // MA 0x000d3720 MAPlayer::AttachController: until the HUD exists and
    // while the input is active, an enabled vehicle is told the player index
    // (slot 34), gets the HUD, its template becomes the loadout template and
    // the controller is dropped; without a controller one is made for the
    // vehicle and told the profile's invert Y.
    void attachController();
    // MA 0x000d2bc0 MAPlayer::BindController: the controller bound to the
    // active camera (an MACamera, by UID in the library's map), the vehicle
    // and the HUD.
    void bindController();
    // MA 0x000d2940 MAPlayer::CreateVehicleController(vehicle): a
    // NullController without an enabled vehicle; a MechController for an
    // MAMech (a MoverController for mech type 0x16), a FlyerController for
    // an MAFlyer, a MoverController for an MAMover, a CorporalController for
    // any other MACorporal, none otherwise. The controller is told its owner,
    // and a camera it offers is activated in the player's camera slot.
    std::unique_ptr<PlayerController> createVehicleController(engine::MoeEntity* vehicle);
    // MA 0x000d3580 MAPlayer::CreateHUD(vehicle): with a vehicle that has a
    // weapon loadout and no HUD yet, the HUD is made and initialised; true.
    // Otherwise true only for mech type 0x16.
    bool createHUD(engine::MoeEntity* vehicle);
    // MA 0x000d2c20 MAPlayer::UpdateHUD: (0x0034bd5c set, a HUD, a vehicle
    // that is an MAMover) the HUD hears whether the selected weapon group is
    // in range.
    void updateHUD();
    // MA 0x000d24a0 (unnamed; OpenMA: DestroyController)
    void destroyController();
    // MA 0x000d24e0 (named MAPlayer::DestroyCameraController; OpenMA:
    // DestroyHUD): the HUD deleted and marked not created.
    void destroyHUD();
    // MA 0x000d24c0 MAPlayer::DrawHUDMarkers(arg): the HUD's slot 8.
    void drawHUDMarkers(std::uint32_t arg);
    // MA 0x000d2540 (unnamed; OpenMA: SetControllerInvertY): the
    // controller's slot 7.
    void setControllerInvertY(bool on);
    // MA 0x000d2da0 MAPlayer::SetFrozen(on): the vehicle's body marked moved
    // from outside, the vehicle indestructible and the player frozen; or
    // both cleared.
    void setFrozen(bool on);
    // MA 0x000d2700 MAPlayer::GetLocalIndex: the number of local players
    // before this one in the list; 0 when it is not there. (The original
    // takes an argument it ignores.)
    std::int32_t localIndex() const;
    // MA 0x000d2880 MAPlayer::GetVehicle, MA 0x000d2840 GetVehicleUID: the
    // first MACorporal child (0 without one).
    engine::MoeEntity* vehicle() const;
    std::uint32_t vehicleUid() const;
    // MA 0x000d2ca0 MAPlayer::FindFreeCamera: the first MACameraFree child.
    engine::MoeEntity* findFreeCamera() const { return findFreeCameraOf(*this); }
    static engine::MoeEntity* findFreeCameraOf(const engine::MoeEntity& entity);
    // MA 0x000d28c0 (unnamed; OpenMA: FindInput): the first child that is an
    // MAInput and not camera-only; or, when +0xc4 names a UID, the child with
    // that UID whose first child is exactly a non-camera-only MAInput (the
    // child itself is returned, as the original does).
    engine::MoeEntity* findInput() const;
    // MA 0x000d30f0 (unnamed; OpenMA: HasMechType16): the vehicle is an
    // MAMech of type 0x16.
    bool hasMechType16() const;
    // MA 0x000e5850 MAPlayer::AddStat(stat, amount): the statistic plus
    // amount through slots 0 and 1, then slot 0 again.
    void addStat(std::int32_t stat, std::int32_t amount);
    // MA 0x000d2580 (unnamed; OpenMA: SetName), MA 0x000d25d0 (OpenMA: Name):
    // the name a network game gives (+0xc8, a wide string the player owns).
    void setName(std::u16string_view name);
    const std::u16string& name() const { return m_name; }
    // MA 0x000d2f90 (unnamed; OpenMA: StartPowerupTimer(id)): the timer slot
    // (+0x19c; the index +0x1a8 is always 0) takes the id, the game time and
    // runs.
    void startPowerupTimer(std::int32_t id);
    // MA 0x000d2fe0 (unnamed; OpenMA: PowerupTimeLeft(i, duration)): while
    // the slot runs, the time left of `duration` seconds since it started,
    // stopping it at 0. An x87 return.
    X87 powerupTimeLeft(std::int32_t i, float duration);
    // MA 0x000d2560 (unnamed; OpenMA: PowerupTimerId(i))
    std::int32_t powerupTimerId(std::int32_t i) const;

    // --- Betty, the voice warnings --------------------------------------------
    // MA 0x000d3ce0 Betty::Update: with a request queued and Betty silent,
    // the front request is tried: heat critical plays when the heat is above
    // the request's (truncated) threshold, damage critical when the health
    // fraction is below it; the request is dropped whatever its kind.
    void bettyUpdate();
    // MA 0x000d41e0 (unnamed; OpenMA: ScheduleBettyChecks): the heat check
    // unless a heat request is queued, the damage check unless a damage
    // request is.
    void scheduleBettyChecks();
    // MA 0x000d3e70 (unnamed; OpenMA: CheckHeat): above 85 heat, a heat
    // request once 1.1 + 2.4 * (1 - min((heat - 85) / 15, 1)) seconds have
    // passed since the last heat warning.
    void checkHeat();
    // MA 0x000d3dc0 (unnamed; OpenMA: CheckDamage): with a health fraction in
    // (0, 0.35), a damage request once 0.35 + 3.15 * max(h - 0.05, 0) / 0.3
    // seconds have passed since the last damage warning.
    void checkDamage();
    // MA 0x000d3200 Betty::PlayHeatCritical, MA 0x000d32a0
    // Betty::PlayDamageCritical: the time noted; with two local players the
    // first hears the left channel's event and the second the right's.
    void playHeatCritical();
    void playDamageCritical();
    // MA 0x000d3340 Betty::GetHealthFraction: the vehicle's hit points over
    // their maximum (1 without a vehicle, a maximum or for an indestructible
    // one); a mech with armour uses location 0's. An x87 return.
    X87 healthFraction() const;
    // MA 0x000d33f0 Betty::GetHeat: a mech's heat (0 otherwise, and for a
    // vehicle with no hit points that is not indestructible).
    std::int32_t heat() const;
    // MA 0x000d3d70 (unnamed): push_back on the queue.
    void pushBettyRequest(const BettyRequest& request);
    const std::deque<BettyRequest>& bettyQueue() const { return m_bettyQueue; }

    // --- fields ---------------------------------------------------------------------
    // MA 0x000d2390 MAPlayer::GetPort: the pad's port (0-3).
    std::int32_t port() const { return m_port; }
    void setPort(std::int32_t port) { m_port = port; }
    // MA 0x000d2490 (named maybe_MAPlayer::SetInputActive)
    void setInputActive(bool on) { m_inputActive = on; }
    bool inputActive() const { return m_inputActive; }
    std::int32_t index() const { return m_index; }
    void setIndex(std::int32_t index) { m_index = index; }
    std::uint32_t cameraUid() const { return m_cameraUid; }
    void setCameraUid(std::uint32_t uid) { m_cameraUid = uid; }
    std::uint32_t previousCameraUid() const { return m_previousCameraUid; }
    std::int32_t netId() const { return m_netId; }
    void setNetId(std::int32_t id) { m_netId = id; }
    bool hudCreated() const { return m_hudCreated; }
    bool isLocal() const { return m_local; }
    void setLocal(bool on) { m_local = on; }
    bool canBeIt() const { return m_canBeIt; }
    void setCanBeIt(bool on) { m_canBeIt = on; }
    std::uint32_t inputUid() const { return m_inputUid; }
    void setInputUid(std::uint32_t uid) { m_inputUid = uid; }
    std::int32_t lives() const { return m_lives; }
    void setLives(std::int32_t lives) { m_lives = lives; }
    std::int32_t teamSpawnIndex() const { return m_teamSpawnIndex; }
    // +0xd8: the network skin index MAMech's Activate and Preload read (MA
    // 0x000f4f10, 0x000f6150: MAMech::GetMultiplayerSkinName of it); the
    // session's player creation gives the player's team (MA 0x001b2cc0).
    std::uint32_t skinIndex() const { return m_fieldD8; }
    void setSkinIndex(std::uint32_t index) { m_fieldD8 = index; }
    void setTeamSpawnIndex(std::int32_t i) { m_teamSpawnIndex = i; }
    const Vec3& deathPosition() const { return m_deathPosition; }
    void setDeathPosition(const Vec3& p) { m_deathPosition = p; }
    float respawnTime() const { return m_respawnTime; }
    void setRespawnTime(float t) { m_respawnTime = t; }
    PlayerStats* stats() const { return m_stats.get(); }
    PlayerController* controller() const { return m_controller.get(); }
    MAPlayerHUD* hud() const { return m_hud; }
    TargetList& targetList() { return m_targetList; }
    const TargetList& targetList() const { return m_targetList; }
    std::uint32_t loadoutTemplate() const { return m_loadoutTemplate; }
    void setLoadoutTemplate(std::uint32_t uid) { m_loadoutTemplate = uid; }
    bool frozen() const { return m_frozen; }
    // +0xb4: the network key, the peer's global id * 256 + the port + 1
    // (MA 0x001b2cc0 CD1Net::CreateRemotePlayer sets it, MA 0x001adbe0 finds
    // a player by it).
    std::uint16_t netKey() const { return m_fieldB4; }
    void setNetKey(std::uint16_t key) { m_fieldB4 = key; }
    // +0xbc: the lobby's controller info of a network player (0 in the local
    // game; MA 0x001b2cc0).
    std::uint32_t peerInfo() const { return m_fieldBc; }
    void setPeerInfo(std::uint32_t info) { m_fieldBc = info; }
    std::uint32_t fieldD8() const { return m_fieldD8; }

private:
    struct PowerupTimer {
        std::int32_t id = 0;  // +0x19c
        float started = 0.0f; // +0x1a0 the game time it started
        bool running = false; // +0x1a4
    };

    std::int32_t m_index = kMaxPlayers;             // +0xa8 the place in the player list
    std::uint32_t m_cameraUid = 0;                  // +0xac the active camera
    std::uint32_t m_previousCameraUid = 0;          // +0xb0
    std::uint16_t m_fieldB4 = 0;                    // +0xb4 the network key
    std::int32_t m_netId = 0;                       // +0xb8 the network player's id
    std::uint32_t m_fieldBc = 0;                    // +0xbc the lobby's controller info
    bool m_inputActive = false;                     // +0xc0 an MAInput activated under it
    bool m_hudCreated = false;                      // +0xc1
    bool m_local = true;                            // +0xc2 a human on this console
    bool m_canBeIt = true;                          // +0xc3
    std::uint32_t m_inputUid = 0;                   // +0xc4 the UID FindInput looks for
    std::u16string m_name;                          // +0xc8 (owned wide string)
    std::int32_t m_port = 0;                        // +0xcc the pad's port
    std::int32_t m_lives = 0;                       // +0xd0
    std::int32_t m_teamSpawnIndex = 0;              // +0xd4
    std::uint32_t m_fieldD8 = 0;                    // +0xd8 the skin index
    Vec3 m_deathPosition;                           // +0xdc
    float m_respawnTime = 0.0f;                     // +0xe8
    std::unique_ptr<PlayerStats> m_stats;           // +0xec
    std::unique_ptr<PlayerController> m_controller; // +0xf0
    MAPlayerHUD* m_hud = nullptr;                   // +0xf4 (owned; deleted through its slot 0)
    TargetList m_targetList;                        // +0xf8 (0x9c bytes in the original)
    std::uint32_t m_loadoutTemplate = 0;            // +0x194 the vehicle's template
    bool m_frozen = false;                          // +0x198
    std::array<PowerupTimer, 1> m_powerupTimers{};  // +0x19c
    std::int32_t m_powerupTimerIndex = 0;           // +0x1a8
    std::deque<BettyRequest> m_bettyQueue;          // +0x1ac
    float m_lastDamageWarning = 0.0f;               // +0x1d4 game time, seconds
    float m_lastHeatWarning = 0.0f;                 // +0x1d8
    std::uint32_t m_bettyEvent = 0;                 // +0x1dc the event playing
};

// The entity as an MAPlayer: null when it is none (a stand-in included).
MAPlayer* asMAPlayer(engine::MoeEntity* entity);
const MAPlayer* asMAPlayer(const engine::MoeEntity* entity);

// The player list (0x00387cf4..0x00387cfc, an STLport vector of MAPlayer
// pointers) and the functions over it.
namespace PlayerList {

// The list, in activation order.
const std::vector<MAPlayer*>& players();
// MA 0x000d3f60 (unnamed; OpenMA: Add): a player whose UID is not listed
// yet takes the list's size as its index and is appended.
void add(MAPlayer* player);
// MA 0x000d36c0 (unnamed; OpenMA: Remove): the first entry of the player
// removed (later entries move down).
void remove(MAPlayer* player);
// OpenMA: the list emptied (the process starts with it empty; a test or a
// relaunch clears it).
void clear();
// MA 0x000d2770 PlayerList::GetPlayer(index, library): an index outside
// 0-11 gives none. Without a library, the list's entry; with one, the
// index-th MAPlayer child of the first MATerrain child of the library's
// root (an MARoot).
engine::MoeEntity* getPlayer(std::int32_t index, engine::MoeEntityLibrary* library);
// MA 0x000d2740 (unnamed; OpenMA: PlayerUid(index)): the UID of the list's
// entry, 0 outside the list.
std::uint32_t playerUid(std::int32_t index);
// MA 0x000d2e70 PlayerList::GetLocal(i): the i-th local player.
MAPlayer* local(std::int32_t i);
// MA 0x000d2ec0 PlayerList::CountLocal
std::int32_t countLocal();
// MA 0x000d2ef0 PlayerList::DetachVehicles(library, reattach): without
// `reattach`, every exact MAPlayer under the library's root (pre-order, MA
// 0x000d2e20 PlayerList::CollectPlayerCB) and its vehicle are recorded and
// the vehicles unlinked; with it, each recorded vehicle goes back to the
// front of its player's children.
void detachVehicles(engine::MoeEntityLibrary* library, bool reattach);
// MA 0x000d2e20 PlayerList::CollectPlayerCB
bool collectPlayerCB(engine::MoeEntity& entity);
// MA 0x000d2cd0 (unnamed; OpenMA: ResetLives): every listed player gets the
// settings' MechLives.
void resetLives();
// MA 0x000d2d10 (unnamed; OpenMA: SetInputBlocked(on)): the flag 0x00387cf0
// OnInputMsg tests; blocking it in a network game marks each local player's
// vehicle body as moved from outside.
void setInputBlocked(bool on);
bool inputBlocked();
// MA 0x000d3030 (unnamed; OpenMA: RemoveNetPlayer(netId)): each player with
// the id may no longer be "it", its vehicle drops its powerups and is
// deleted; when it was "it", another is picked.
void removeNetPlayer(std::int32_t netId);
// MA 0x000d3460, 0x000d34a0, 0x000d34e0 (unnamed; OpenMA: the local player's
// input): IsConnected, the connected byte, the device.
bool localInputConnected(std::int32_t localIndex);
void setLocalInputConnected(std::int32_t localIndex, bool on);
std::int32_t localInputDevice(std::int32_t localIndex);

} // namespace PlayerList

} // namespace ma::game
