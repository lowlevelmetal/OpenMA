#pragma once

// MABuilding (MoeClassInfo 0x0034c72c, 0x268 bytes, primary vtable 0x00302960
// with 42 slots, scene node observer 0x00302944 at +0x98, message receiver
// 0x0030294c at +0x24, property interface 0x00302954 at +0x20; unit G20,
// local/re/maps/subobj.md 6.1-6.3): a building. A direct hit from a
// projectile (or anything whose corporal flags have 0x8000000) whose damage
// exceeds MinDamThres punches a hole into the model (the CSG cutter of
// BuildingHoleCutter.h), with smoke, fire, glass and concrete effects; at
// most one hole within 5 units of the previous one, 21 in all. Destroyed, it
// becomes its DestroyedBuilding template (an MABuildingDestroyed with the
// "_CS" collapse model), whose model gets the recorded holes cut again, one
// per frame, before the building deletes itself and the collapse plays. A
// damaged building flickers its LIGHTS node (on real time) and keeps its
// hole smokes until they finish. Shots of the AI (projectiles no player
// fired) do 60% of their damage to buildings.
//
// Slots kept from MACorporal: 0, 5, 6, 8, 12, 13, 15, 19, 21-41; slot 2 MA
// 0x0017ad30 and slot 3 MA 0x00126cd0 are copies of MACorporal's Validate
// and IsValidParent (it inherits them). Slots 16-18 (MA 0x00117060,
// 0x00117230, 0x001172a0) are the editor's. Note that Update (slot 7) does
// not call MACorporal's: a building does not move.

#include "core/Math.h"
#include "game/entity/MACorporal.h"

#include <cstdint>
#include <memory>
#include <vector>

namespace ma::engine {
class SceneNode;
} // namespace ma::engine

namespace ma::game {

class MABuildingDestroyed;

// A recorded hole (20 bytes, the vector at +0x188).
struct BuildingHole {
    float radius = 0.0f; // +0x00 (the projectile's BuildingHoleRadius)
    Vec3 position;       // +0x04 (the hit point, world)
    float time = 0.0f;   // +0x10 (the game time, seconds)
};

// The block at +0x198 (0x6c bytes) that MA 0x0018e260 (named
// maybe_MABuilding::WindowCutParams::Init) fills: six empty containers and
// six numbers. Nothing in the game reads it (its destructor MA 0x0018e2c0
// frees the containers); the element types of the containers are not known.
struct WindowCutParams {
    // MA 0x0018e260: the containers empty, +0x10 = 0, the numbers below.
    WindowCutParams() = default;

    std::vector<std::uint32_t> list0;  // +0x00
    std::uint32_t unknown0c = 0;       // +0x0c (not set)
    std::uint32_t unknown10 = 0;       // +0x10
    std::uint32_t unknown14 = 0;       // +0x14 (not set)
    float value18 = 20.0f;             // +0x18
    float value1c = 10.0f;             // +0x1c
    std::int32_t value20 = 50;         // +0x20
    std::int32_t value24 = 100;        // +0x24
    std::int32_t value28 = 100;        // +0x28
    std::int32_t value2c = 100;        // +0x2c
    std::vector<std::uint32_t> list30; // +0x30
    std::vector<std::uint32_t> list3c; // +0x3c
    std::vector<std::uint32_t> list48; // +0x48
    std::vector<std::uint32_t> list54; // +0x54
    std::vector<std::uint32_t> list60; // +0x60
};

class MABuilding : public MACorporal {
public:
    // MA 0x00117e80 MABuilding::MABuilding: MACorporal's; no holes, no
    // template, the window block initialised, the hole normal (0.01, 0.01,
    // 0.01), +0x254 = 1.0, the rest 0; shadow caster type 1; flags 0x4 and
    // 0x4000 cleared and 0x10000 set; collidable (MoeEntity's), the node's
    // bits too when it has one; the group flag 0x8.
    MABuilding();
    // MA 0x00118350 MABuilding::Create (0x268 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // --- primary vtable 0x00302960 ------------------------------------------------------------
    // slot 1 (+0x04) MA 0x00118400 MABuilding::`scalar deleting dtor', MA
    // 0x00117fe0 MABuilding::~MABuilding (the smoke list, the window block,
    // the holes, then MACorporal's).
    ~MABuilding() override;
    // slot 4 (+0x10) MA 0x001171d0: "Building".
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x00117820 MABuilding::Update
    void update(std::uint32_t dtMs) override;
    // slot 9 (+0x24) MA 0x00118070 MABuilding::Activate: MACorporal's; the
    // model's INTERIOR (hidden), WINDOWS (its "_in" nodes typed 0x65 and
    // "_out" nodes 0x66 for the cutter), EXTERIOR and LIGHTS nodes; the
    // LIGHTS shown as the environment's night lights say.
    bool activate() override;
    // slot 10 (+0x28) MA 0x00117a60 MABuilding::OnRemove: MACorporal's, the
    // four nodes forgotten, the smoke list emptied.
    void onRemove() override;
    // slot 11 (+0x2c) MA 0x001174f0 MABuilding::Preload: the destroyed
    // template spawned, pre-activated and destroyed; the five effects
    // preloaded; then MACorporal's. True when all of it succeeded.
    bool preActivate() override;
    // slot 14 (+0x38) MA 0x001171e0 MABuilding::CopyFrom: DestroyedBuilding
    // and MinDamThres whatever keepIdentity is, then MACorporal's. (The
    // original asks IsExactly(MABuilding), ignores the answer and reads the
    // fields whatever src is; OpenMA reads them from an MABuilding only.)
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00117050 MABuilding::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // --- message receiver (+0x24, vtable 0x0030294c) -------------------------------------------
    // slot 0 MA 0x00118b20 MABuilding::OnMessage: a damage message from a
    // projectile no player fired first has the projectile's damage cut to
    // ftol(damage * 0.6) (the projectile keeps it); then MACorporal's; then
    // OnDamage for a damage message, OnDestroyed for a destroyed one.
    void handleMessage(engine::MoeMsg& msg) override;

    // --- property interface (+0x20, vtable 0x00302954) -----------------------------------------
    // slot 0 MA 0x00118590 MABuilding::SaveProperties: DestroyedBuilding and
    // MinDamThres (uint32), then MACorporal's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x00118bc0 MABuilding::LoadProperties: likewise, the current
    // values by default.
    bool loadProperties(const moe::PropertyBag& bag) override;

    // --- non-virtual ----------------------------------------------------------------------------
    // MA 0x00118710 MABuilding::OnDamage (named maybe_MASpawner::SpawnUnit
    // once)
    void onDamage(const engine::MoeMsg& msg);
    // MA 0x00117680 MABuilding::OnDestroyed
    void onDestroyed();
    // MA 0x00117380 MABuilding::CutHole(model, hole): true without cutting
    // when free memory is short (below 0x1f4000); otherwise the cutter's
    // Begin, Cut and End, answering whether any mesh was cut.
    bool cutHole(engine::SceneNode* model, const BuildingHole& hole);
    // MA 0x00117440 MABuilding::CopyTransformTo(destroyed): the body's
    // position, heading, pitch and roll, the model's position and rotation;
    // then appended to this building's parent.
    void copyTransformTo(MACorporal& destroyed);
    // MA 0x001175d0 MABuilding::IsNearLastHole: within 5 of the last hole
    // (squared distance below 25; the original repeats the same comparison
    // once per hole).
    bool isNearLastHole(const BuildingHole& hole) const;
    // MA 0x00117300 MABuilding::IsNearHoleSmoke: a smoke's local position
    // within sqrt(1000) of `position` (model space).
    bool isNearHoleSmoke(const Vec3& position) const;
    // MA 0x00118420 MABuilding::SpawnHoleSmoke(hitPoint, model, forward):
    // fewer than 4 smokes: a BD_HoleSmoke_MD effect under the model, 2
    // forward of the hit point in model space; when no smoke is near, placed,
    // its emitter's x and z velocity scaled by the hole normal, started and
    // tracked (otherwise it stays, idle).
    void spawnHoleSmoke(const Vec3& hitPoint, engine::SceneNode* model, const Vec3& forward);
    // MA 0x00117110 MABuilding::SpawnGlassShatter, 0x00117150 SpawnFire,
    // 0x00117190 SpawnConcreteHit (localPosition, node): an effect through
    // the environment (MAEnvironment::SpawnBuildingFire), at most 6, 4 and 6
    // per hit (the counters reset by OnDamage).
    void spawnGlassShatter(const Vec3& local, engine::SceneNode* node);
    void spawnFire(const Vec3& local, engine::SceneNode* node);
    void spawnConcreteHit(const Vec3& local, engine::SceneNode* node);

    std::uint32_t destroyedTemplate() const { return m_destroyedBuilding; }
    const std::vector<BuildingHole>& holes() const { return m_holes; }
    const WindowCutParams& windowCutParams() const { return m_windowCut; }
    std::int32_t flickerCount() const { return m_flickerCount; }
    const Vec3& holeNormal() const { return m_holeNormal; }
    bool collapsePending() const { return m_collapsePending; }
    MACorporal* destroyedBuilding() const { return m_destroyed; }
    std::uint32_t collapseHoleIndex() const { return m_collapseHoleIndex; }
    engine::SceneNode* interiorNode() const { return m_interior; }
    // MA 0x000e22c0 (unnamed; OpenMA: MABuilding::ShowInterior(on), filed
    // under unit G15 by the plan, ported at the wave-4 merge): the INTERIOR
    // node (+0x244), when there is one, shown or hidden (SetVisible(on, 1)).
    void showInterior(bool on);
    engine::SceneNode* windowsNode() const { return m_windows; }
    engine::SceneNode* exteriorNode() const { return m_exterior; }
    engine::SceneNode* lightsNode() const { return m_lights; }
    const std::vector<engine::SceneNode*>& holeSmokes() const { return m_holeSmokes; }
    std::uint32_t fireCount() const { return m_fireCount; }
    std::uint32_t glassCount() const { return m_glassCount; }
    std::uint32_t concreteCount() const { return m_concreteCount; }
    float unknown254() const { return m_unknown254; }
    std::uint32_t unknown258() const { return m_unknown258; }

private:
    std::vector<BuildingHole> m_holes;     // +0x188 (MA 0x001182d0 push_back, 0x00117b30, 0x00117a30)
    std::uint32_t m_destroyedBuilding = 0; // +0x194 DestroyedBuilding
    WindowCutParams m_windowCut;           // +0x198
    // +0x204..+0x213: not set by the constructor, no reader found.
    std::uint32_t m_flickerTime = 0;        // +0x214 (GetTickCount ms)
    std::int32_t m_flickerCount = 0;        // +0x218
    std::uint32_t m_fireCount = 0;          // +0x21c
    std::uint32_t m_glassCount = 0;         // +0x220
    std::uint32_t m_concreteCount = 0;      // +0x224
    Vec3 m_holeNormal{0.01f, 0.01f, 0.01f}; // +0x228
    bool m_collapsePending = false;         // +0x234
    MACorporal* m_destroyed = nullptr;      // +0x238 the MABuildingDestroyed made
    std::uint32_t m_collapseHoleIndex = 0;  // +0x23c
    // +0x240: not set by the constructor, no reader found.
    engine::SceneNode* m_interior = nullptr;      // +0x244 INTERIOR
    engine::SceneNode* m_windows = nullptr;       // +0x248 WINDOWS
    engine::SceneNode* m_exterior = nullptr;      // +0x24c EXTERIOR
    engine::SceneNode* m_lights = nullptr;        // +0x250 LIGHTS
    float m_unknown254 = 1.0f;                    // +0x254 (no reader found)
    std::uint32_t m_unknown258 = 0;               // +0x258 (no reader found)
    std::vector<engine::SceneNode*> m_holeSmokes; // +0x25c (MA 0x00118310 push_back)
};

// The entity as an MABuilding: null when it is none.
MABuilding* asBuilding(engine::MoeEntity* entity);

} // namespace ma::game
