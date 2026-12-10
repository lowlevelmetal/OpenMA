#pragma once

// The player controllers (unit G03, local/re/maps/input.md 3.4 and 4.4,
// vtables.md 7.9): what an MAPlayer hands its input events to. The player
// creates the controller its vehicle needs (MAPlayer::CreateVehicleController)
// and binds it each frame to the active camera, the vehicle and the HUD.
// OnAction stores each event and marks its action dirty; the end-of-frame
// event (id 31) runs one handler per dirty action, in id order, through the
// handler slots, then unbinds, which clears the dirty marks.
//
//   PlayerControllerInterface (0x00311e80, 26 slots, all but the destructor
//   _purecall)
//    `- PlayerController (0x00311ee8, 59 slots)
//        |- NullController (0x00311090, 0x3a0 bytes): no vehicle; drives a
//        |  free camera
//        `- CorporalController (0x00311180, 60 slots, 0x3b8 bytes)
//            |- FlyerController (0x00311290)
//            `- MoverController (0x00311488)
//                `- MechControllerBase (0x00311ff0)
//                    `- MechController (0x00311398, 0x3dc bytes)
//
// The handler of action id k is slot 28 + k for ids 3-20, slot 27 + k for
// ids 22-28, slot 28 for id 1, 57 and 58 for ids 29 and 30, and 56 for the
// end of frame (31); ids 0, 2 and 21 have none (MA 0x001977b0
// PlayerController::DispatchAction). Slots 27, 29 and 30 are never
// dispatched.

#include "core/X87.h"
#include "game/player/InputEvent.h"

#include <array>
#include <cstdint>

namespace ma::engine {
class MoeEntity;
class MoeEntityLibrary;
} // namespace ma::engine

namespace ma::game {

class MAPlayer;
class MAPlayerHUD;

// MA vtable 0x00311e80: the abstract base. Slot 0 is its deleting
// destructor (MA 0x001974c0); slots 1-25 are _purecall.
class PlayerControllerInterface {
public:
    PlayerControllerInterface(const PlayerControllerInterface&) = delete;
    PlayerControllerInterface& operator=(const PlayerControllerInterface&) = delete;

    // slot 0 (+0x00) MA 0x001974c0
    virtual ~PlayerControllerInterface() = default;
    // slot 1 (+0x04) SetOwner(player)
    virtual void setOwner(MAPlayer* owner) = 0;
    // slot 2 (+0x08) Bind(camera, vehicle, hud)
    virtual void bind(engine::MoeEntity* camera, engine::MoeEntity* vehicle, MAPlayerHUD* hud) = 0;
    // slot 3 (+0x0c) OnAction(event)
    virtual void onAction(const InputEvent& event) = 0;
    // slot 4 (+0x10) OnActionInactive(event)
    virtual void onActionInactive(const InputEvent& event) = 0;
    // slot 5 (+0x14) the behaviour's name
    virtual const char* behaviourName() const = 0;
    // slot 6 (+0x18) GetCamera(library, parent): the camera the controller
    // makes active, if any
    virtual engine::MoeEntity* getCamera(engine::MoeEntityLibrary* library, engine::MoeEntity* parent) = 0;
    // slot 7 (+0x1c) SetInvertY(on), slot 8 (+0x20) InvertY
    virtual void setInvertY(bool on) = 0;
    virtual bool invertY() const = 0;
    // slot 9 (+0x24) whether it drives a corporal
    virtual bool drivesCorporal() const = 0;
    // slots 10-17: four parameters of the corporal controllers (+0x3a0,
    // +0x3a4, +0x3a8, +0x3b0), set and read; slots 18-25 four more of the
    // mech controller (+0x3c4, +0x3c8, +0x3cc, +0x3d4). No reader found.
    virtual void setParam0(float v) = 0;
    virtual X87 param0() const = 0;
    virtual void setParam1(float v) = 0;
    virtual X87 param1() const = 0;
    virtual void setParam2(float v) = 0;
    virtual X87 param2() const = 0;
    virtual void setParam3(float v) = 0;
    virtual X87 param3() const = 0;
    virtual void setMechParam0(float v) = 0;
    virtual X87 mechParam0() const = 0;
    virtual void setMechParam1(float v) = 0;
    virtual X87 mechParam1() const = 0;
    virtual void setMechParam2(float v) = 0;
    virtual X87 mechParam2() const = 0;
    virtual void setMechParam3(float v) = 0;
    virtual X87 mechParam3() const = 0;

protected:
    PlayerControllerInterface() = default;
};

class PlayerController : public PlayerControllerInterface {
public:
    static constexpr int kEventCount = 31;

    // MA 0x00197720 PlayerController::PlayerController: the pointers 0, the
    // events' constructors, alt mode off.
    PlayerController();
    // slot 0 MA 0x00197790 (deleting), MA 0x001974e0
    // PlayerController::~PlayerController.
    ~PlayerController() override;

    // slot 1 (+0x04) MA 0x00183e50: +0x04.
    void setOwner(MAPlayer* owner) override { m_owner = owner; }
    // slot 2 (+0x08) MA 0x00197540 PlayerController::Bind (its copy
    // MA 0x00184140 fills CorporalController's slot): the camera, the
    // vehicle, its weapon loadout (+0xbc) and the HUD; every dirty mark
    // cleared.
    void bind(engine::MoeEntity* camera, engine::MoeEntity* vehicle, MAPlayerHUD* hud) override;
    // slot 3 (+0x0c) MA 0x001979c0 PlayerController::OnAction: ids 0-30 are
    // stored and marked dirty; a higher id dispatches 0-31 and unbinds.
    void onAction(const InputEvent& event) override;
    // slot 4 (+0x10) MA 0x00197590 PlayerController::OnActionInactive: at the
    // end of the frame, Deactivate and unbind.
    void onActionInactive(const InputEvent& event) override;
    // slot 5 (+0x14) MA 0x001975c0: "Generic Default Behavior".
    const char* behaviourName() const override;
    // slot 6 (+0x18) MA 0x00212410 (an ICF "return 0" with two arguments)
    engine::MoeEntity* getCamera(engine::MoeEntityLibrary* /*library*/,
                                 engine::MoeEntity* /*parent*/) override {
        return nullptr;
    }
    // slot 7 MA 0x00011b30 (no-op), slot 8 MA 0x001a9fa0 (false), slot 9 MA
    // 0x001a9fa0 (false).
    void setInvertY(bool /*on*/) override {}
    bool invertY() const override { return false; }
    bool drivesCorporal() const override { return false; }
    // slots 10-25: MA 0x00011b30 (no-op) for the setters, MA 0x0018d830
    // (0.0f) for the getters.
    void setParam0(float /*v*/) override {}
    X87 param0() const override { return 0.0; }
    void setParam1(float /*v*/) override {}
    X87 param1() const override { return 0.0; }
    void setParam2(float /*v*/) override {}
    X87 param2() const override { return 0.0; }
    void setParam3(float /*v*/) override {}
    X87 param3() const override { return 0.0; }
    void setMechParam0(float /*v*/) override {}
    X87 mechParam0() const override { return 0.0; }
    void setMechParam1(float /*v*/) override {}
    X87 mechParam1() const override { return 0.0; }
    void setMechParam2(float /*v*/) override {}
    X87 mechParam2() const override { return 0.0; }
    void setMechParam3(float /*v*/) override {}
    X87 mechParam3() const override { return 0.0; }

    // slot 26 (+0x68) Deactivate: MA 0x000117e0 (no-op).
    virtual void deactivate() {}
    // slots 27-58: the action handlers. The base's are MA 0x000117e0
    // (no-op) except those named.
    virtual void onAction0() {}         // slot 27 (never dispatched)
    virtual void onAltMode();           // slot 28 (id 1) MA 0x001975d0 PlayerController::OnAltMode
    virtual void onSlot29() {}          // slot 29 (never dispatched)
    virtual void onSlot30() {}          // slot 30 (never dispatched)
    virtual void onJumpJets() {}        // slot 31 (id 3)
    virtual void onThrottle() {}        // slot 32 (id 4)
    virtual void onLookPitch() {}       // slot 33 (id 5)
    virtual void onAction6() {}         // slot 34
    virtual void onAction7() {}         // slot 35
    virtual void onTurn() {}            // slot 36 (id 8)
    virtual void onTwist() {}           // slot 37 (id 9)
    virtual void onAction10() {}        // slot 38
    virtual void onAction11() {}        // slot 39
    virtual void onSpecial() {}         // slot 40 (id 12)
    virtual void onCycleWeapon() {}     // slot 41 (id 13)
    virtual void onAction14() {}        // slot 42
    virtual void onSelectEnergy() {}    // slot 43 (id 15)
    virtual void onSelectBallistic() {} // slot 44 (id 16)
    virtual void onSelectMissile() {}   // slot 45 (id 17)
    virtual void onFireDefensive() {}   // slot 46 (id 18)
    virtual void onAction19() {}        // slot 47
    virtual void onFire() {}            // slot 48 (id 20)
    virtual void onAction22() {}        // slot 49
    virtual void onAction23() {}        // slot 50
    virtual void onAction24() {}        // slot 51
    // slot 52 (id 25) MA 0x00197600 (named PlayerController::OnHeadingReset):
    // in alt mode, a non-zero event undoes the third-person camera's heading
    // offset.
    virtual void onHeadingReset();
    // slot 53 (id 26) MA 0x001979a0: the heading offset to -1; slot 54 (id
    // 27) MA 0x001979b0: to +1.
    virtual void onHeadingLeft();
    virtual void onHeadingRight();
    virtual void onToggleSteer() {} // slot 55 (id 28)
    virtual void onFrameEnd() {}    // slot 56 (id 31)
    // slot 57 (id 29) MA 0x001976b0 (named PlayerController::OnWhite): a
    // non-zero White sets the World's frame byte +0x41.
    virtual void onWhite();
    // slot 58 (id 30) MA 0x001976d0 (named PlayerController::OnBlack): in a
    // network game, the network object hears the player and whether Black is
    // down (World +0x48 slot 18, MA 0x000c73a0).
    virtual void onBlack();

    // --- non-virtual -------------------------------------------------------------
    // MA 0x001977b0 PlayerController::DispatchAction(id): a dirty action
    // (or any id outside 0-30) runs its handler slot.
    void dispatchAction(int id);
    // MA 0x00197650 (unnamed; OpenMA: ApplyHeadingOffset(direction, id)): with
    // a camera, the action dirty, alt mode on and a non-zero event, a
    // third-person camera turns its heading offset by `direction`.
    void applyHeadingOffset(float direction, int id);

    MAPlayer* owner() const { return m_owner; }
    engine::MoeEntity* camera() const { return m_camera; }
    engine::MoeEntity* vehicle() const { return m_vehicle; }
    MAPlayerHUD* hud() const { return m_hud; }
    engine::MoeEntity* weaponLoadout() const { return m_weaponLoadout; }
    const InputEvent& event(int id) const { return m_events[static_cast<std::size_t>(id)]; }
    bool dirty(int id) const { return m_dirty[static_cast<std::size_t>(id)] != 0; }
    bool altMode() const { return m_altMode; }

protected:
    MAPlayer* m_owner = nullptr;                     // +0x04
    engine::MoeEntity* m_camera = nullptr;           // +0x08 the active camera (an MACamera)
    engine::MoeEntity* m_vehicle = nullptr;          // +0x0c
    MAPlayerHUD* m_hud = nullptr;                    // +0x10 the aim object
    engine::MoeEntity* m_weaponLoadout = nullptr;    // +0x14 the vehicle's +0xbc
    std::array<InputEvent, kEventCount> m_events{};  // +0x18
    std::array<std::uint8_t, kEventCount> m_dirty{}; // +0x37c
    bool m_altMode = false;                          // +0x39b
};

class NullController : public PlayerController {
public:
    // MA 0x00183e30 NullController::NullController: no free camera.
    NullController();
    // slot 0 MA 0x00183f70 (deleting), MA 0x00183e60 (the destructor).
    ~NullController() override;
    // slot 2 (+0x08) MA 0x00183e70: PlayerController's, then a camera that
    // is not an MACameraFree is dropped.
    void bind(engine::MoeEntity* camera, engine::MoeEntity* vehicle, MAPlayerHUD* hud) override;
    // slot 6 (+0x18) MA 0x00184060 NullController::GetCamera: the free
    // camera, found among the parent's children (MAPlayer::FindFreeCamera)
    // or else, with a library and a parent, created.
    engine::MoeEntity* getCamera(engine::MoeEntityLibrary* library, engine::MoeEntity* parent) override;
    // slot 56 (+0xe0) MA 0x00183fe0 NullController::Update: out of alt mode,
    // a free camera moves by the sticks.
    void onFrameEnd() override;

    // MA 0x00183eb0 NullController::ReadFreeCameraInput: the values of
    // actions 4, 8, 5, 10, 7 and 11, each 0 unless dirty.
    void readFreeCameraInput(float& a, float& b, float& c, float& d, float& e, float& f) const;
    // MA 0x00183f90 NullController::CreateFreeCamera(library, parent): an
    // MACameraFree from the library with a new UID, registered, appended to
    // the parent and activated (slot 9).
    static engine::MoeEntity* createFreeCamera(engine::MoeEntityLibrary* library, engine::MoeEntity* parent);

    engine::MoeEntity* freeCamera() const { return m_freeCamera; }

private:
    engine::MoeEntity* m_freeCamera = nullptr; // +0x39c
};

} // namespace ma::game
