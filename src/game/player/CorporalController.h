#pragma once

// The controllers of a player's vehicle (unit G03, local/re/maps/input.md 3.4
// and 4.4, vtables.md 7.9). The plan's names VehicleController,
// HoverController and WalkerController are changed after the behaviour names
// the classes give (slot 5) and the classes their Bind accepts:
//
//   CorporalController (vtable 0x00311180, 0x3b8 bytes; "Default Corporal
//     Behavior"): any MACorporal; weapons, look pitch, steering toggle.
//   FlyerController (vtable 0x00311290; "Default Flyer Behavior"): an
//     MAFlyer; throttle, turn (MAFlyer slot 47) and twist.
//   MoverController (vtable 0x00311488; "Default Mover Behavior"): an
//     MAMover (and the mech type 0x16); throttle, turn (MAMover slot 46),
//     twist and the special button.
//
// The handlers do nothing in alt mode (but the steering toggle, which works
// only there) or while the vehicle is dead (slot 59).

#include "game/player/MouseAim.h"
#include "game/player/PlayerController.h"

namespace ma::game {

// The stick response curve of the look pitch and the twist (input.md 5.1):
// s = the sign of v (+1 for 0 and NaN), d = max(v * s - knee, 0), then
// ((v * v * a) + (d * s) * (d * s) * b) * s rounded to a float and clamped to
// [-1, 1], all in the x87's precision. The constants are data words (MA
// 0x0034da40-0x0034da58) nothing in the executable writes.
struct StickCurve {
    float a = 1.0f;
    float b = 1.0f;
    float knee = 0.5f;
    float rate = 0.0f; // the smoothing rate, per second
};
inline constexpr StickCurve kPitchCurve{1.0f, 1.0f, 0.5f, 4.0f}; // MA 0x0034da40, 44, 48, 4c
inline constexpr StickCurve kTwistCurve{1.0f, 1.0f, 0.5f, 3.5f}; // MA 0x0034da50, 54, 58, 5c
float applyStickCurve(float v, const StickCurve& curve);
// The debug bytes that skip the curve (MA 0x00389410 for the pitch, 0x00389411
// for the twist); zero in retail, and nothing in the executable sets them.
extern bool g_skipPitchCurve;
extern bool g_skipTwistCurve;

class CorporalController : public PlayerController {
public:
    // MA 0x001840b0 (named VehicleController::VehicleController): invert Y on,
    // +0x39d 0, the parameters 0.9, 0.9, 0.4 and 0.3, +0x3ac 0, the smoothed
    // pitch 0.
    CorporalController();
    // slot 0 MA 0x00184400 (deleting), MA 0x00184130 (the destructor).
    ~CorporalController() override;

    // slot 5 (+0x14) MA 0x00184370: "Default Corporal Behavior".
    const char* behaviourName() const override;
    // slot 7 (+0x1c) MA 0x00184110 (named VehicleController::SetInvertY) and
    // slot 8 (+0x20) MA 0x00184120: +0x39c.
    void setInvertY(bool on) override { m_invertY = on; }
    bool invertY() const override { return m_invertY; }
    // slot 9 (+0x24) MA 0x00011690 (true).
    bool drivesCorporal() const override { return true; }
    // slots 10-17: +0x3a0, +0x3a4, +0x3a8, +0x3b0, set and read.
    void setParam0(float v) override { m_param0 = v; } // slot 10 MA 0x00184380
    X87 param0() const override { return m_param0; }   // slot 11 MA 0x00184390
    void setParam1(float v) override { m_param1 = v; } // slot 12 MA 0x001843a0
    X87 param1() const override { return m_param1; }   // slot 13 MA 0x001843b0
    void setParam2(float v) override { m_param2 = v; } // slot 14 MA 0x001843c0
    X87 param2() const override { return m_param2; }   // slot 15 MA 0x001843d0
    void setParam3(float v) override { m_param3 = v; } // slot 16 MA 0x001843e0
    X87 param3() const override { return m_param3; }   // slot 17 MA 0x001843f0

    // slot 26 (+0x68) MA 0x00184150 (named VehicleController::Deactivate): a
    // living vehicle releases its weapon triggers (MA 0x000e61c0).
    void deactivate() override;
    // slot 33 (+0x84) MA 0x00184420 (named VehicleController::OnLookPitch):
    // the look pitch (action 5) through the response curve, the HUD's input
    // scale and the smoothing, inverted unless invert Y is on, to the
    // third-person camera (input.md 5.1). OpenMA: plus the direct mouse
    // aim's pitch (MouseAim.h).
    void onLookPitch() override;
    // slot 41 (+0xa4) MA 0x00184170: on the press, the next weapon group.
    void onCycleWeapon() override;
    // slots 43-45 (+0xac-+0xb4) MA 0x001841b0, 0x001841f0, 0x00184230: on the
    // press, weapon group 0, 1 or 2.
    void onSelectEnergy() override;
    void onSelectBallistic() override;
    void onSelectMissile() override;
    // slot 46 (+0xb8) MA 0x00184270: while the HUD lets the player fire,
    // group 4's trigger follows action 18.
    void onFireDefensive() override;
    // slot 48 (+0xc0) MA 0x001842c0: the selected group's trigger follows
    // action 20.
    void onFire() override;
    // slot 55 (+0xdc) MA 0x00184310 (named VehicleController::OnAltAction28):
    // in alt mode, on the press, the vehicle's steering is toggled
    // (MACorporal slot 35).
    void onToggleSteer() override;

    // slot 59 (+0xec) MA 0x00184350 (named VehicleController::IsTargetDead):
    // no vehicle, or its hit points below 1.
    virtual bool isTargetDead() const;

    X87 smoothedPitch() const { return m_smoothedPitch; }
    // OpenMA: the direct mouse aim waiting to be turned (MouseAim.h).
    const DirectAim& directAim() const { return m_aim; }

protected:
    // MA 0x00184700 (named VehicleController::OnThrottle), slot 32 of the
    // flyer and mover controllers: out of alt mode, with a living vehicle and
    // action 4 dirty, its value to the vehicle's slot 45.
    void throttleToVehicle();
    // MA 0x00184780 (named VehicleController::OnTwist), their slot 37: action
    // 9's value and released time to the vehicle's slot 44.
    void twistToVehicle();

    bool m_invertY = true;        // +0x39c
    std::uint8_t m_byte39d = 0;   // +0x39d (no reader found)
    float m_param0 = 0.9f;        // +0x3a0
    float m_param1 = 0.9f;        // +0x3a4
    float m_param2 = 0.4f;        // +0x3a8
    std::uint32_t m_field3ac = 0; // +0x3ac (no reader found)
    float m_param3 = 0.3f;        // +0x3b0
    float m_smoothedPitch = 0.0f; // +0x3b4
    // OpenMA: the direct mouse aim (not in the original's object).
    DirectAim m_aim;
    // OpenMA: this frame's direct mouse aim from the input layer (once per
    // game frame; the HUD's input scale for the aim slow-down).
    void takeDirectAim();
};

class FlyerController : public CorporalController {
public:
    // MA 0x00184670 (named HoverController::HoverController)
    FlyerController();
    // slot 0 MA 0x001847d0 (deleting), MA 0x00184690 (the destructor).
    ~FlyerController() override;
    // slot 2 (+0x08) MA 0x001846a0: a vehicle that is not an MAFlyer binds
    // nothing but the camera.
    void bind(engine::MoeEntity* camera, engine::MoeEntity* vehicle, MAPlayerHUD* hud) override;
    // slot 5 (+0x14) MA 0x001846f0: "Default Flyer Behavior".
    const char* behaviourName() const override;
    // slot 32 (+0x80) MA 0x00184700 (named VehicleController::OnThrottle):
    // action 4 to the vehicle's slot 45.
    void onThrottle() override;
    // slot 36 (+0x90) MA 0x00184740 (named HoverController::OnTurn): action 8
    // to MAFlyer's slot 47.
    void onTurn() override;
    // slot 37 (+0x94) MA 0x00184780 (named VehicleController::OnTwist):
    // action 9's value and released time to the vehicle's slot 44.
    void onTwist() override;
};

class MoverController : public CorporalController {
public:
    // MA 0x00184f60 (named WalkerController::WalkerController)
    MoverController();
    // slot 0 MA 0x00185080 (deleting), MA 0x00184f80 (the destructor).
    ~MoverController() override;
    // slot 2 (+0x08) MA 0x00184f90: a vehicle that is not an MAMover binds
    // nothing but the camera.
    void bind(engine::MoeEntity* camera, engine::MoeEntity* vehicle, MAPlayerHUD* hud) override;
    // slot 5 (+0x14) MA 0x00184fe0: "Default Mover Behavior".
    const char* behaviourName() const override;
    // slot 32 (+0x80) MA 0x00184700, as FlyerController's.
    void onThrottle() override;
    // slot 36 (+0x90) MA 0x00184ff0 (named WalkerController::OnTurn): action
    // 8 to MAMover's slot 46.
    void onTurn() override;
    // slot 37 (+0x94) MA 0x00184780, as FlyerController's.
    void onTwist() override;
    // slot 40 (+0xa0) MA 0x00185030 (named Controller::OnSpecial): on the
    // press, the vehicle's slot 43 with (1, 0).
    void onSpecial() override;
};

} // namespace ma::game
