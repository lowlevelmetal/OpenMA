#pragma once

// MAModSubObjectMoeEFX (MoeClassInfo 0x0034cf74, 0x134 bytes, vtables
// 0x00308b80, 0x00308b78 at +0x20, 0x00308b70 at +0x24, the node listener
// 0x00308b68 at +0xc4; local/re/maps/subobj.md 5.6, fx.md 9.6): spawns an
// effect entity (an MAEffect or MARubble template of the global entities) at
// the bound node when its time window opens: the offset turned by the
// target's heading, the spawned body's heading the target's. While the
// window stays open the spawned model's scale steps from its own towards
// MaxScale by ScaleDelta per second, every axis bounded below by MinScale.x
// (the original's; kept), and its heading is set to Orientation, which the
// spawn accumulated the target's heading into.
//
// In the editor (MoeEntityLibrary::editorMode(), never set in retail) the
// spawn is made without activation, its modifier tree loaded and reset, and
// placed by MA 0x0014af20; the spawned tree is then ticked by the modifier.

#include "core/Math.h"
#include "game/subobj/MAModSubObject.h"

#include <cstdint>
#include <memory>
#include <string>

namespace ma::game {

class MAModSubObjectMoeEFX : public MAModSubObject {
public:
    // Degrees to radians (0x002ea128).
    static constexpr float kDegToRad = 0.017453292f;

    // MA 0x0014ae50 MAModSubObjectMoeEFX::MAModSubObjectMoeEFX:
    // MAModSubObject's; no template, nothing spawned, a spawn pending; the
    // scales 1 (current, MaxScale, MinScale), the deltas, offset and
    // orientation 0; the scale is captured from the spawn.
    MAModSubObjectMoeEFX();
    // MA 0x0014b6e0 MAModSubObjectMoeEFX::Create (0x134 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x0014af00 (scalar deleting), MA 0x0014aa50 (the
    // destructor); the listener's slot 0 MA 0x0014ae40.
    ~MAModSubObjectMoeEFX() override;
    // slot 2 (+0x08) MA 0x0014bd80 (named maybe_MAModSubObjectMoeEFX::
    // ResolveTemplate): the parent's answer (MA 0x00170970); then, when the
    // library has a template library and a template is named, the template
    // must be found there ("%s effect template (%d) is missing").
    bool validate(void* context, std::string& error) override;
    // slot 4: MA 0x00122450 ("MAModSubObject", inherited).
    // slot 7 (+0x1c) MA 0x0014ad00 MAModSubObjectMoeEFX::Tick: the step is
    // remembered (+0xe4), then the parent's (MA 0x00122570).
    void update(std::uint32_t dtMs) override;
    // slot 9 (+0x24) MA 0x0014aaa0 MAModSubObjectMoeEFX::Reset: the parent's;
    // nothing spawned, a spawn pending. (Its answer is the parent's.)
    bool activate() override;
    // slot 10 (+0x28) MA 0x0014b060 MAModSubObjectMoeEFX::OnRemove: a spawned
    // entity still in the library is marked for deletion (outside the editor
    // an MARubble with a model first has its bit 19 cleared and its model's
    // owner forgotten) and forgotten; then the parent's.
    void onRemove() override;
    // slot 11 (+0x2c) MA 0x0014b600 MAModSubObjectMoeEFX::Preload: with a
    // library and a template, the template is spawned (scene nodes and
    // loadouts, not activated), its tree pre-activated and destroyed; a
    // failure is reported to the World ("%s: Failed to precache %s(%d) %s",
    // "%s: Template ID %d does not exist in the global database"). And'ed
    // with the parent's (true).
    bool preActivate() override;
    // slot 14 (+0x38) MA 0x0014ad50 MAModSubObjectMoeEFX::CopyFrom: unless
    // keepIdentity, the template, the scales and deltas, the spawned UID, the
    // offset and the orientation; then the parent's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x0014aa40 MAModSubObjectMoeEFX::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x0014ad20 (unnamed): "Entity Effect".
    const char* targetLabel() const override;
    // slot 22 (+0x58) MA 0x0014aa80 (unnamed): "Attaches an Entity Effect to
    // the sub object".
    const char* helpText() const override;
    // slot 23 (+0x5c) MA 0x0014b790 MAModSubObjectMoeEFX::Update: inside the
    // time window; a pending spawn is made at the bound node's world
    // position (SpawnEffectEntity; the editor's branch spawns, loads and
    // places it, and answers false when the template does not spawn); then
    // the spawned corporal's model scale is captured once, stepped
    // (MAModSubObject::StepClamp with sign 1, minimum MinScale.x for every
    // axis, maximum MaxScale) and set (slot 14), and its body's heading set
    // to Orientation; in the editor its tree is ticked with the remembered
    // step. True.
    bool isActiveNow() override;
    // +0x24 slot 0: MA 0x00120940 (inherited).

    // +0x20 slot 0: MA 0x0014b990 MAModSubObjectMoeEFX::SaveProperties
    // (MAEffectID uint32; MinScale, MaxScale, ScaleDelta, OffsetDelta vec3;
    // Orientation float), then the parent's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x0014be40 MAModSubObjectMoeEFX::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;

    // MA 0x0014b4f0 MAModSubObjectMoeEFX::SpawnEffectEntity(template,
    // position, unused, pitch, roll): the World spawns the template in the
    // modifier's library (scene nodes, loadouts, activated), the spawn is
    // attached to the terrain entity (0x00387d34) at the end; the offset is
    // turned about Y by the target body's heading (Vec3::RotateY, in place)
    // and the heading added to Orientation; the spawn's body is placed at
    // position + offset with the target's heading and the given pitch and
    // roll; its corporal flag 0x1000 is cleared and its UID remembered.
    void spawnEffectEntity(std::uint32_t templateUid, const Vec3& position, std::int32_t unused, float pitch,
                           float roll);
    // MA 0x0014af20 MAModSubObjectMoeEFX::PlaceEffectEntity (the editor's):
    // with the spawn in the library, a bound node and the spawn's model; a
    // model without a parent joins the scene; outside the editor the offset
    // is turned and the heading accumulated as SpawnEffectEntity does; the
    // model and then the corporal are placed at the node's world position
    // plus the offset.
    void placeEffectEntity();

    std::uint32_t effectId() const { return m_effectId; }
    std::uint32_t spawnedUid() const { return m_spawnedUid; }
    bool spawnPending() const { return m_spawnPending; }
    const Vec3& scale() const { return m_scale; }
    const Vec3& maxScale() const { return m_maxScale; }
    const Vec3& minScale() const { return m_minScale; }
    const Vec3& scaleDelta() const { return m_scaleDelta; }
    const Vec3& offsetDelta() const { return m_offsetDelta; }
    float orientation() const { return m_orientation; }
    bool captureScale() const { return m_captureScale; }

protected:
    std::uint32_t m_effectId = 0;      // +0xe0 (template UID, key MAEffectID)
    std::uint32_t m_lastDtMs = 0;      // +0xe4 (Tick's step; not set by the constructor)
    std::uint32_t m_spawnedUid = 0;    // +0xe8
    bool m_spawnPending = true;        // +0xec
    Vec3 m_scale{1.0f, 1.0f, 1.0f};    // +0xf0 (the spawn's scale as stepped)
    Vec3 m_maxScale{1.0f, 1.0f, 1.0f}; // +0xfc (key MaxScale)
    Vec3 m_minScale{1.0f, 1.0f, 1.0f}; // +0x108 (key MinScale; only x is used)
    Vec3 m_scaleDelta{};               // +0x114 (per second, key ScaleDelta)
    Vec3 m_offsetDelta{};              // +0x120 (key OffsetDelta; turned in place by each spawn)
    float m_orientation = 0.0f;        // +0x12c (degrees, key Orientation; accumulates the headings)
    bool m_captureScale = true;        // +0x130
};

} // namespace ma::game
