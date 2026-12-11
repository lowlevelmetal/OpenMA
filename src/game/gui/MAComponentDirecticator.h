#pragma once

// MAComponentDirecticator (RuntimeClass, parent MAComponentCompass; vtable
// 0x2f8500, 23 slots, 0xfc bytes, descriptor 0x34bbac; frontend map 8.2:
// "HUD: 'Directicator'"): a compass that points at the nearest target of the
// current mission objective. It is linked ("LinkedID", by tab id) to the
// HUD's radar, whose range scales its pulse, and is shown only while the
// radar is there. Its alpha pulses between MinimumAlpha and MaximumAlpha:
// ramps of TimeChanging seconds, holds at each extreme for a time between
// MinTimeAtExtreme and MaxTimeAtExtreme by the target's distance over the
// radar's range times MaxDistanceFactor (nearer holds the bright extreme
// longer). Render is the compass's; it draws only while there is a target.
//
// Frame rate (PLAN 4.11): as the compass (MAComponentCompass.h): slot 22,
// which finds the target and its distance that Update reads, runs at the
// end of update.
//
// The secondary interfaces' thunks (+0xc the editor's attributes, MA 0x000bcf70;
// +0x10 destructor only, MA 0x000bcf80) are not ported (PLAN 4.6).

#include "core/Vector.h"
#include "game/gui/MAComponentCompass.h"

#include <cstdint>
#include <memory>

namespace ma::game {

class MAComponentDirecticator : public MAComponentCompass {
public:
    // pi/2 (0x002ebc70) and 1e38 (0x7e967699, the "no target" distance).
    static constexpr float kHalfPi = std::bit_cast<float>(0x3fc90fdbu);
    static constexpr float kFarAway = std::bit_cast<float>(0x7e967699u);

    // MA 0x000bce40 MAComponentDirecticator::ctor: MAComponentCompass's; no
    // link (id 0, no radar), timer 0, holding (direction 0) after a rise
    // (previous direction 1), the target far away (1e38), radar range 1,
    // alpha 0 to 1, hold times 0 to 1, ramps of 0.25 s, distance factor 1.
    MAComponentDirecticator();
    // MA 0x000bcec0 MAComponentDirecticator::dtor, MA 0x000bcff0 (deleting).
    ~MAComponentDirecticator() override;

    // MA 0x000bcf90 MAComponentDirecticator::Create (0xfc bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x00384918).
    static std::uint32_t staticClassId();

    // slot 0 MA 0x000bce30 MAComponentDirecticator::GetRuntimeClass (descriptor 0x34bbac)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 (+0x10) MA 0x000bdc00 MAComponentDirecticator::LoadProperties:
    // "LinkedID" (uint32), "MinimumAlpha", "MaximumAlpha",
    // "MinTimeAtExtreme", "MaxTimeAtExtreme", "TimeChanging",
    // "MaxDistanceFactor" (floats), then MAComponentCompass's.
    bool loadProperties(const moe::DBPropertyBag& bag) override;
    // slot 5 (+0x14) MA 0x000bd780 MAComponentDirecticator::WriteAttributes.
    bool saveProperties(moe::DBPropertyBag& bag) override;
    // slot 6 (+0x18) MA 0x000bcee0 MAComponentDirecticator::Initialize
    // (assembly): the compass's (its answer when false); the link filter
    // set to MAComponentRadar, the radar found by "LinkedID"; with one, its
    // RadarDist, raised to 1.0 when below (a NaN kept).
    bool initialize() override;
    // slot 8 (+0x20) MA 0x000bcf50 MAComponentDirecticator::GetTypeName.
    const char* typeDescription() const override { return "HUD: 'Directicator'"; }
    // slot 14 (+0x38) MA 0x000bd010 MAComponentDirecticator::Update
    // (assembly; game frames): GoGuiComponent's; hidden (and done) without a
    // radar; shown; the alpha (rising, falling or at the extreme of the last
    // ramp) as ftol(a * 128) clamped to 0..0x80 into TextureAlpha; the timer
    // advanced by the frame time; a ramp ends after TimeChanging, a hold
    // after its time, and the direction turns (the hold's direction is the
    // last ramp's negated). OpenMA: then the frame-rate split of Render.
    bool update() override;
    // slot 15 (+0x3c) MA 0x000bcf60 MAComponentDirecticator::GetHelpText.
    const char* helpText() const override {
        return "Rotating element which points direction to next objective.";
    }
    // slot 22 (+0x58) MA 0x000bd3d0 (named MAComponentDirecticator::Slot22;
    // assembly): drawing on; a = float(compass angle + pi/2); with the
    // vehicle's scene node, the target (findObjectiveTarget) seen from the
    // node's position as a direction (up +Y) whose yaw (Transform::GetEuler)
    // is added to a (unrounded); else drawing off and a.
    X87 headingAngle() override;

    // MA 0x000bd1e0 (named MAComponentDirecticator::Helper_bd1e0; OpenMA:
    // FindObjectiveTarget; assembly): with a vehicle and the current
    // objective enabled, not complete and naming objects: of its objects
    // that are corporals other than the vehicle with a scene node, the one
    // whose world position is nearest `from` (squared distance, strictly
    // less, kept as a float), its FastLength distance into the target
    // distance; drawing off when there is none. Returns that position, or
    // the origin.
    Vec3 findObjectiveTarget(const Vec3& from);

    std::uint32_t linkedId() const { return m_linkedId; }
    engine::GoGuiComponent* radar() const { return m_radar; }
    float timer() const { return m_timer; }
    float direction() const { return m_direction; }
    float previousDirection() const { return m_previousDirection; }
    float targetDistance() const { return m_targetDistance; }
    float radarDistance() const { return m_radarDistance; }

private:
    std::uint32_t m_linkedId = 0;              // +0xc8 "LinkedID"
    engine::GoGuiComponent* m_radar = nullptr; // +0xcc the linked MAComponentRadar
    float m_timer = 0.0f;                      // +0xd0 seconds in the ramp or hold
    float m_direction = 0.0f;                  // +0xd4 1 rising, -1 falling, 0 holding
    float m_previousDirection = 1.0f;          // +0xd8
    float m_targetDistance = kFarAway;         // +0xdc
    float m_radarDistance = 1.0f;              // +0xe0 the radar's RadarDist
    float m_minAlpha = 0.0f;                   // +0xe4 "MinimumAlpha"
    float m_maxAlpha = 1.0f;                   // +0xe8 "MaximumAlpha"
    float m_minTimeAtExtreme = 0.0f;           // +0xec "MinTimeAtExtreme"
    float m_maxTimeAtExtreme = 1.0f;           // +0xf0 "MaxTimeAtExtreme"
    float m_timeChanging = 0.25f;              // +0xf4 "TimeChanging"
    float m_maxDistanceFactor = 1.0f;          // +0xf8 "MaxDistanceFactor"
};

} // namespace ma::game
