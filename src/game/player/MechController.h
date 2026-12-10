#pragma once

// The mech controllers (unit G03, local/re/maps/input.md 3.4, 5.2-5.4,
// vtables.md 7.9): MechControllerBase (vtable 0x00311ff0) binds only an
// MAMech, handles the jump jets and silences the mover's throttle, turn and
// twist; MechController (vtable 0x00311398, 0x3dc bytes) adds the
// end-of-frame movement: camera-relative legs, the torso's twist and the
// in-air control (MA 0x00184b60 MechController::UpdateMovement).

#include "game/player/CorporalController.h"

namespace ma::game {

class MechControllerBase : public MoverController {
public:
    // MA 0x00197a10 (named maybe_MechControllerBase::MechControllerBase)
    MechControllerBase();
    // slot 0 MA 0x00197b50 (deleting), MA 0x00197a30 (the destructor).
    ~MechControllerBase() override;
    // slot 2 (+0x08) MA 0x00197a80 (named maybe_MechController::Bind): a
    // vehicle that is not an MAMech binds nothing but the camera (through
    // MoverController's Bind).
    void bind(engine::MoeEntity* camera, engine::MoeEntity* vehicle, MAPlayerHUD* hud) override;
    // slot 5 (+0x14) MA 0x00197b40: "Default 'Mech Behavior".
    const char* behaviourName() const override;
    // slot 26 (+0x68) MA 0x00197a40 (named MechController::Deactivate): a
    // living mech's jump jets off (slot 55) and its slot 56; then
    // CorporalController's.
    void deactivate() override;
    // slot 31 (+0x7c) MA 0x00197ad0 MechController::OnJumpJets: out of alt
    // mode, with a living mech and action 3 dirty, the jump jets follow it
    // (MAMech::SetJumpJets).
    void onJumpJets() override;
    // slots 32, 36, 37 (+0x80, +0x90, +0x94): MA 0x000117e0 (no-op) again;
    // the mech reads the sticks in UpdateMovement.
    void onThrottle() override {}
    void onTurn() override {}
    void onTwist() override {}
    // slot 56 (+0xe0): MA 0x000117e0 (no-op).
    void onFrameEnd() override {}
    // slot 59 (+0xec) MA 0x00197b30 (named MechController::IsTargetDead), a
    // copy of CorporalController's.
};

class MechController : public MechControllerBase {
public:
    // MA 0x001847f0 MechController::MechController: the last heading 0, the
    // turn factor 1, +0x3c0 0, the parameters 0.9, 0.9, 0.4 and 0.3, +0x3d0
    // 0, the smoothed twist 0.
    MechController();
    // slot 0 MA 0x00184900 (deleting), MA 0x00184850 (the destructor).
    ~MechController() override;
    // slots 18-25: +0x3c4, +0x3c8, +0x3cc, +0x3d4, set and read.
    void setMechParam0(float v) override { m_mechParam0 = v; } // slot 18 MA 0x00184880
    X87 mechParam0() const override { return m_mechParam0; }   // slot 19 MA 0x00184890
    void setMechParam1(float v) override { m_mechParam1 = v; } // slot 20 MA 0x001848a0
    X87 mechParam1() const override { return m_mechParam1; }   // slot 21 MA 0x001848b0
    void setMechParam2(float v) override { m_mechParam2 = v; } // slot 22 MA 0x001848c0
    X87 mechParam2() const override { return m_mechParam2; }   // slot 23 MA 0x001848d0
    void setMechParam3(float v) override { m_mechParam3 = v; } // slot 24 MA 0x001848e0
    X87 mechParam3() const override { return m_mechParam3; }   // slot 25 MA 0x001848f0
    // slot 26 (+0x68) MA 0x00184920: a living mech with a body and legs
    // stops turning its body (SetBodyTurn(0, 1)); then MechControllerBase's.
    void deactivate() override;
    // slot 56 (+0xe0) MA 0x00184b60 MechController::UpdateMovement.
    void onFrameEnd() override;

    // MA 0x00184970 MechController::ReadSticks(throttle, lateral, twist): the
    // throttle (4) and lateral (8) values, 0 unless dirty; the twist (9)
    // through the response curve, the HUD's input scale and the smoothing
    // (3.5 per second).
    void readSticks(float& throttle, float& lateral, float& twist);

    X87 heading() const { return m_heading; }
    X87 turnFactor() const { return m_turnFactor; }
    X87 smoothedTwist() const { return m_smoothedTwist; }
    std::uint8_t byte3c0() const { return m_byte3c0; }
    std::uint32_t field3d0() const { return m_field3d0; }

private:
    float m_heading = 0.0f;       // +0x3b8 the legs' wanted heading, degrees
    float m_turnFactor = 1.0f;    // +0x3bc
    std::uint8_t m_byte3c0 = 0;   // +0x3c0 (no reader found)
    float m_mechParam0 = 0.9f;    // +0x3c4
    float m_mechParam1 = 0.9f;    // +0x3c8
    float m_mechParam2 = 0.4f;    // +0x3cc
    std::uint32_t m_field3d0 = 0; // +0x3d0 (no reader found)
    float m_mechParam3 = 0.3f;    // +0x3d4
    float m_smoothedTwist = 0.0f; // +0x3d8
};

} // namespace ma::game
