#pragma once

// MACamera, the base of the game's cameras (MoeClassInfo 0x0034cd90, 0x12c
// bytes, primary vtable 0x003077d8 with 32 slots, property interface
// 0x003077cc at +0x20, message receiver 0x003077c4 at +0x24; unit G15,
// local/re/maps/camera.md 1-3, vtables.md 5.2): "Game Camera". It owns a
// render camera (an MACameraNode in the scene, +0x9c) with its lens, the
// overlays of the fades and the letterbox bars, and the cut-scene sequence a
// camera can be part of (MAActionCamera hands a list of cameras to the first
// one; each runs for its Duration and starts the next). The CameraManager
// puts cameras into the screen's slots; an enabled camera's view (slot 24,
// UpdateView) runs every frame from the Update pass.
//
// Slots it keeps from MAEntity: 0, 5, 6, 8 (no-op), 11-13, 15, 19, 22
// (no-op), 23; the receiver's slot 0 is MA 0x00120500 (unit G13's copy of
// MoeEntity's HandleMessage). Slots 16-18 (MA 0x0013f0b0, 0x0013f500,
// 0x0013f830) are the editor's and not ported.
//
// Frame rate (local/re/port/PLAN.md 4.11): the camera's view is computed in
// game frames only; the render camera is a CameraNode, whose drawing blends
// the previous game frame's world matrix with the current one (unit E10,
// CameraNode::beginView). Game logic (aim rays, targeting) reads the game
// frame's camera.

#include "core/Math.h"
#include "game/entity/MAEntity.h"

#include <cstdint>
#include <list>
#include <memory>
#include <string>
#include <vector>

namespace ma::engine {
class CameraController;
} // namespace ma::engine

namespace ma::game {

class MACameraNode;

class MACamera : public MAEntity {
public:
    // The constants of the class, as stored in the executable.
    static constexpr float kImmediateStart = 0.0002f;  // MA 0x2eba28 (StartSequenceDelayed)
    static constexpr float kDegToRad = 0.017453292f;   // MA 0x2ea128
    static constexpr float kLetterboxHeight = 0.2f;    // 0x3e4ccccd (Activate)
    static constexpr float kLetterboxBottomTop = 0.8f; // 0x3f4ccccd (Activate)
    static constexpr float kBlockerAlpha = 0.15f;      // MA 0x34cdb8 (GetBlockerAlpha)

    // MA 0x001409f0 MACamera::MACamera: no sky, node or position; near 1,
    // far 475, field of view 48; the rotation rates 5000 and 5000 with a
    // multiplier of 1, no deadbands; a Duration of 1; no fades; the
    // transition colour opaque black; a slow-motion scale of 1; the position
    // editable; flag 0x8 set.
    MACamera();
    // MA 0x00140be0 MACamera::Create (0x12c bytes from the "Moe\MoeEntity"
    // heap in the original).
    static std::unique_ptr<engine::MoeEntity> create();

    // --- primary vtable 0x003077d8 --------------------------------------------
    // slot 1 (+0x04) MA 0x00140c90 MACamera::ScalarDeletingDtor, MA 0x00140b70
    // MACamera::~MACamera (the unused list freed, MA 0x001409a0; then
    // MAEntity's).
    ~MACamera() override;
    // slot 2 (+0x08) MA 0x001416f0 MACamera::Validate: MAEntity's; then a
    // parent ("MACamera must have a parent") that is an MAEntity ("MACamera
    // parent must be an MAEntity class").
    bool validate(void* context, std::string& error) override;
    // slot 3 (+0x0c) MA 0x0013f060 MACamera::IsValidParent (and its copy MA
    // 0x000e2320): a parent that is an MAEntity or an MAActionCamera (then
    // MA 0x00070d30, "true").
    bool isValidParent(engine::MoeEntity* parent) override;
    // slot 4 (+0x10) MA 0x0013f3d0: "Game Camera".
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x001408d0 MACamera::Update (and its copy MA
    // 0x000e24c0): a delayed start that is due (game time past the start)
    // starts the sequence (slot 26); a running sequence with a Duration
    // other than 0 arms the fade-out (with a fade-out time and an overlay)
    // and moves on (slot 28) once start + Duration is past; with the view
    // enabled the fades are updated; then MAEntity's (slot 21).
    void update(std::uint32_t dtMs) override;
    // slot 9 (+0x24) MA 0x00140120 MACamera::Activate: MAEntity's; the sky
    // (the first exact MASky of the library's tree, else MASky2); the render
    // camera (CreateRenderCamera); one view update (slot 24 with 0); the
    // manager registers the camera; the environment. A fade time makes the
    // fade overlay (the whole view, the transition colour); a letterboxed
    // camera with a render camera and no bars yet gets two black bars, the
    // top and bottom fifths of the view.
    bool activate() override;
    // slot 10 (+0x28) MA 0x00140460 MACamera::OnRemove (and its copy MA
    // 0x000e22f0, named MACameraThird::Deactivate): MoeEntity's (MA
    // 0x00070d20, nothing); with a render camera: the manager unregisters the
    // camera, the overlays leave the render camera and are released (the top
    // bar, the bottom bar, the fade), the time scale goes back to 1 and the
    // render camera's tree is destroyed.
    void onRemove() override;
    // slot 14 (+0x38) MA 0x0013f3e0 (named MACamera::CopyFrom): without
    // keepIdentity the position, Default Camera and Duration; always the
    // lens, the rotation rates and deadbands, the slow-motion scale, the
    // fade times and the transition colour; then MAEntity's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x0013f050 MACamera::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x0013f370 MACamera::UpdateViewIfActive: with the
    // view enabled, slot 24. True.
    bool syncModelToBody(std::uint32_t dtMs) override;
    // slot 24 (+0x60) UpdateView(dtMs): MA 0x00011b30 (no-op) in the base
    // and in MACameraFree.
    virtual void updateView(std::uint32_t /*dtMs*/) {}
    // slot 25 (+0x64) MA 0x0013fc80 MACamera::GetFollowTarget: the parent;
    // none under an MATerrain; under an MAPlayer the player's vehicle (its
    // first MACorporal child, through its UID).
    virtual engine::MoeEntity* followTarget();
    // slot 26 (+0x68) MA 0x001405c0 MACamera::StartSequence(slot, list,
    // index): the slot kept, the manager activates the camera in it, the start
    // is the game time (as a float), the sequence runs with the list and
    // index kept, the time scale is the slow-motion scale (Timer::SetTimeScale
    // takes only a positive one), then one view update (slot 24 with 0).
    virtual void startSequence(std::int32_t slot, const std::vector<std::uint32_t>* list, std::int32_t index);
    // slot 27 (+0x6c) MA 0x0013fff0 (no Ghidra function; its bytes up to
    // 0x0014004f are also listed as 0x00140000 and FUN_00140010, entry points
    // in the middle of its instructions): StartSequenceDelayed(delay, slot,
    // list, index): a delay below 0.0002 starts the sequence now (slot 26);
    // otherwise (a NaN too) the slot, list and index are kept, the start is
    // the game time plus the delay (rounded to float) and the start pending.
    virtual void startSequenceDelayed(float delay, std::int32_t slot, const std::vector<std::uint32_t>* list,
                                      std::int32_t index);
    // slot 28 (+0x70) MA 0x00140630 MACamera::NextInSequence (and its copy MA
    // 0x000e0780): not running; the next index's entity, when it is an
    // MACamera, starts the sequence (slot 26) with the slot, list and index;
    // without one the time scale goes back to 1 and the manager ends the
    // sequence in the slot.
    virtual void nextInSequence();
    // slot 29 (+0x74) MA 0x00140530 MACamera::OnViewBegin (the render
    // camera's BeginView): the sky placed for the view (MASky MA 0x0012dd90,
    // MASky2 MA 0x0011ade0), the owning player's 3D HUD markers (on), the
    // environment placed for the view (MA 0x000d6280).
    virtual void onViewBegin();
    // slot 30 (+0x78) MA 0x001405b0 MACamera::OnViewEnd: the markers (off).
    virtual void onViewEnd();
    // slot 31 (+0x7c) ConfigureForSlot: MA 0x000117e0 (no-op); the manager
    // calls it whenever it puts the camera into a slot.
    virtual void configureForSlot() {}

    // --- property interface (+0x20, vtable 0x003077cc) -----------------------
    // slot 0 MA 0x00140cb0 MACamera::SaveProperties: DefaultActive (int32),
    // CameraNearPlane, CameraFarPlane, CameraFOV (float), CameraPosition
    // (Vec3), MaxRotationRate, MinRotationRate, RotationRateMultiplier,
    // RotationDeadband, RotationDeadbandInner, Duration (float), LetterBoxed
    // (bool), FadeInTimer, FadeOutTimer, SlowMoScale (float),
    // TransitionFilterColor (uint32 0xAARRGGBB, each component ftol(c * 255)),
    // then MAEntity's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x00141780 MACamera::LoadProperties: the same keys, the
    // current values by default (the colour through ColorF::FromPackedRGBA),
    // then MAEntity's.
    bool loadProperties(const moe::PropertyBag& bag) override;

    // --- non-virtual ---------------------------------------------------------
    // MA 0x0013f390 MACamera::GetTargetPosition(out): the follow target's
    // position (MACorporal::GetPosition) when it is an MACorporal (true);
    // otherwise `out` is left and the answer is false.
    bool targetPosition(Vec3* out);
    // MA 0x0013f4f0 MACamera::GetBlockerAlpha: 0.15.
    static X87 blockerAlpha();
    // MA 0x0013fac0 MACamera::EnableView: unless enabled already, the render
    // camera active, the view enabled, the start the game time (as a float),
    // the HUD visible unless letterboxed (MA 0x000c7390), an
    // MACameraActiveMsg {active} posted to the parent; with a fade-in time
    // and the overlay, the fade-in starts at alpha 1.
    void enableView();
    // MA 0x0013fbe0 MACamera::DisableView: unless disabled already, the render
    // camera inactive, the view disabled, and an MACameraActiveMsg {not
    // active} posted to the parent unless the parent is pending deletion.
    void disableView();
    // MA 0x0013fcd0 MACamera::RotateToward(current, target) in degrees: both
    // wrapped to [0, 360), the difference wrapped to [-180, 180]; the rate
    // |d| * multiplier * |d| degrees a second within [min, max]; the step the
    // frame time times the rate (rounded to float); the target when the
    // difference is no larger than the step, else the current angle moved by
    // the step towards it, wrapped. (The original takes two more arguments it
    // does not read.)
    X87 rotateToward(float current, float target) const;
    // MA 0x0013fdb0 MACamera::CreateRenderCamera: an MACameraNode on the
    // World's renderer added to the scene (dynamic), owned by this camera,
    // inactive, with the lens.
    void createRenderCamera();
    // OpenMA: the render camera went before the camera (the scene torn down
    // while the level's entities live): the camera lets go of it and of its
    // own references to the overlays.
    void forgetRenderNode();
    // MA 0x0013fed0 MACamera::FindEnvironmentUID: the first child of the
    // library's root that is an MAEnvironment becomes +0xd0; the answer is
    // +0xd0 (kept when there is none).
    std::uint32_t findEnvironment();
    // MA 0x0013ff30 MACamera::DrawOwnerHUDMarkers(on): when the follow target
    // is an MACorporal that is the vehicle of a local player (in the player
    // list's order, the first whose vehicle it is), that player's HUD
    // markers (MAPlayer::DrawHUDMarkers), unless turning them on for a
    // vehicle without hit points.
    void drawOwnerHUDMarkers(bool on);
    // MA 0x00140050 MACamera::StartFadeIn: with a fade-in time and the
    // overlay, its end is the game time plus the time and the overlay opaque.
    void startFadeIn();
    // MA 0x001400c0 MACamera::ArmFadeOut: with a fade-out time, when the
    // fade-out has not been set after the game time (as a float), and the
    // sequence's end is no further than the fade-out time away, its end is the
    // time plus the fade-out time.
    void armFadeOut();
    // MA 0x001406e0 MACamera::UpdateFadeIn: the overlay's alpha from 1 to 0
    // over the fade-in time; StartFadeIn when it has no end yet.
    void updateFadeIn();
    // MA 0x001407f0 MACamera::UpdateFadeOut: the overlay's alpha from 0 to 1
    // over the fade-out time; ArmFadeOut when it has no end yet.
    void updateFadeOut();

    // --- fields ------------------------------------------------------------------
    std::uint32_t skyUid() const { return m_skyUid; }
    MACameraNode* renderNode() const { return m_node; }
    const Vec3& position() const { return m_position; }
    void setPosition(const Vec3& p) { m_position = p; }
    float nearPlane() const { return m_nearPlane; }
    float farPlane() const { return m_farPlane; }
    float fov() const { return m_fov; }
    void setLens(float zNear, float zFar, float fov) {
        m_nearPlane = zNear;
        m_farPlane = zFar;
        m_fov = fov;
    }
    bool holdHeading() const { return m_holdHeading; }
    void setHoldHeading(bool on) { m_holdHeading = on; }
    bool isDefaultCamera() const { return m_defaultCamera; }
    void setDefaultCamera(bool on) { m_defaultCamera = on; }
    bool viewEnabled() const { return m_viewEnabled; }
    bool positionEditable() const { return m_positionEditable; }
    float maxRotationRate() const { return m_maxRotationRate; }
    float minRotationRate() const { return m_minRotationRate; }
    float rotationRateMultiplier() const { return m_rotationRateMultiplier; }
    void setRotationRates(float maxRate, float minRate, float multiplier) {
        m_maxRotationRate = maxRate;
        m_minRotationRate = minRate;
        m_rotationRateMultiplier = multiplier;
    }
    float outerDeadband() const { return m_outerDeadband; }
    float innerDeadband() const { return m_innerDeadband; }
    void setDeadbands(float outer, float inner) {
        m_outerDeadband = outer;
        m_innerDeadband = inner;
    }
    std::uint32_t environmentUid() const { return m_environmentUid; }
    bool sequenceRunning() const { return m_sequenceRunning; }
    float duration() const { return m_duration; }
    void setDuration(float d) { m_duration = d; }
    float startTime() const { return m_startTime; }
    bool startPending() const { return m_startPending; }
    const std::vector<std::uint32_t>* sequence() const { return m_sequence; }
    std::int32_t sequenceIndex() const { return m_sequenceIndex; }
    bool letterBoxed() const { return m_letterBoxed; }
    void setLetterBoxed(bool on) { m_letterBoxed = on; }
    engine::CameraController* bottomBar() const { return m_bottomBar; }
    engine::CameraController* topBar() const { return m_topBar; }
    engine::CameraController* fadeOverlay() const { return m_fadeOverlay; }
    float fadeInTime() const { return m_fadeIn; }
    float fadeOutTime() const { return m_fadeOut; }
    void setFadeTimes(float fadeIn, float fadeOut) {
        m_fadeIn = fadeIn;
        m_fadeOut = fadeOut;
    }
    float fadeInEnd() const { return m_fadeInEnd; }
    float fadeOutEnd() const { return m_fadeOutEnd; }
    bool fadeOutActive() const { return m_fadeOutActive; }
    bool fadeInActive() const { return m_fadeInActive; }
    const float* transitionColor() const { return m_transitionColor; }
    float slowMoScale() const { return m_slowMoScale; }
    void setSlowMoScale(float s) { m_slowMoScale = s; }
    std::int32_t slot() const { return m_slot; }

protected:
    std::uint32_t m_skyUid = 0;     // +0x98 the sky entity
    MACameraNode* m_node = nullptr; // +0x9c the render camera
    Vec3 m_position;                // +0xa0 CameraPosition (the third-person camera's ideal position)
    float m_nearPlane = 1.0f;       // +0xac CameraNearPlane
    float m_farPlane = 475.0f;      // +0xb0 CameraFarPlane
    float m_fov = 48.0f;            // +0xb4 CameraFOV (horizontal degrees)
    // +0xb8: no writer in retail. The chase cameras do not turn while it is
    // set; App::DrawDebugCameraInfo draws the default camera's values and
    // Game::Update skips the default camera's position while it is set.
    bool m_holdHeading = false;
    bool m_defaultCamera = false;          // +0xb9 DefaultActive
    bool m_viewEnabled = false;            // +0xba
    bool m_positionEditable = true;        // +0xbb (MACameraPan clears it; the editor's)
    float m_maxRotationRate = 5000.0f;     // +0xbc MaxRotationRate (degrees a second)
    float m_minRotationRate = 5000.0f;     // +0xc0 MinRotationRate
    float m_rotationRateMultiplier = 1.0f; // +0xc4 RotationRateMultiplier
    float m_outerDeadband = 0.0f;          // +0xc8 RotationDeadband
    float m_innerDeadband = 0.0f;          // +0xcc RotationDeadbandInner
    // +0xd0: the environment. The constructor does not set it (the original
    // leaves the heap's value; OpenMA: 0).
    std::uint32_t m_environmentUid = 0;
    bool m_sequenceRunning = false;                         // +0xd4
    float m_duration = 1.0f;                                // +0xd8 Duration (seconds; 0: permanent)
    float m_startTime = 0.0f;                               // +0xdc game seconds
    bool m_startPending = false;                            // +0xe0 a delayed start
    const std::vector<std::uint32_t>* m_sequence = nullptr; // +0xe4 the cameras' UIDs (MAActionCamera's)
    std::int32_t m_sequenceIndex = 0;                       // +0xe8
    bool m_letterBoxed = false;                             // +0xec LetterBoxed
    engine::CameraController* m_bottomBar = nullptr;        // +0xf0
    engine::CameraController* m_topBar = nullptr;           // +0xf4
    engine::CameraController* m_fadeOverlay = nullptr;      // +0xf8
    float m_fadeIn = 0.0f;                                  // +0xfc FadeInTimer (seconds)
    float m_fadeOut = 0.0f;                                 // +0x100 FadeOutTimer
    float m_fadeInEnd = 0.0f;                               // +0x104 game seconds
    float m_fadeOutEnd = 0.0f;                              // +0x108
    bool m_fadeOutActive = false;                           // +0x10c
    bool m_fadeInActive = false;                            // +0x10d
    float m_transitionColor[4] = {1.0f, 0.0f, 0.0f, 0.0f};  // +0x110 alpha, red, green, blue
    float m_slowMoScale = 1.0f;                             // +0x120 SlowMoScale
    std::int32_t m_slot = 0;                                // +0x124 the manager's slot
    std::list<std::uint32_t> m_list128;                     // +0x128 (an empty list; no user found)
};

// The entity as an MACamera: null when it is none (a stand-in included).
MACamera* asMACamera(engine::MoeEntity* entity);
const MACamera* asMACamera(const engine::MoeEntity* entity);

} // namespace ma::game
