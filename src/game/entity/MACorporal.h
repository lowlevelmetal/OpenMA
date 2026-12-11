#pragma once

// MACorporal, the "corporeal" entity: an MAEntity with a 3D model, a physics
// body, collisions, damage handling, destruction and effects (MoeClassInfo
// 0x0034be38, 0x188 bytes, primary vtable 0x002fcd40 with 42 slots, scene
// node observer 0x002fcd28 at +0x98, message receiver 0x002fcd30 at +0x24,
// property interface 0x002fcd38 at +0x20; unit G04, local/re/maps/mech.md 1
// and 6.1, vtables.md 5.2 and 5.3, gameobj.md 6, subobj.md 7). It is the base
// of MAMover (and so of every unit and projectile), MABuilding, MAEffect,
// MAPowerUp, the wrecks and the sky objects: 22 classes.
//
// Slots it keeps: 4 is "Generic 3D Object", 5 and 6 are MA 0x000cec20 (unit
// G02: MoeEntity's SetCollidable, then the scene node's collidable bits) and
// MA 0x000cfb70 (unit G21: +0x36), written here; 12, 13, 19 MoeEntity's,
// 22 and 23 MAEntity's. Slots 16-18 (MA 0x000e5a20 DeclareAttributes,
// 0x000ea5b0 SetAttribute, 0x000e6800 GetAttribute) are the editor's.

#include "core/Math.h"
#include "engine/scene/Subject.h"
#include "game/entity/G04Types.h"
#include "game/entity/MAEntity.h"
#include "game/world/roads/RoadDef.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace ma::engine {
class MoeMsg;
struct SceneCollisionHit;
struct MaterialRenderState;
struct Sphere;
} // namespace ma::engine

namespace ma::game {

class PlayerTargeting; // unit G14: the player's aim object

// MACorporal's flag word (+0x9c) as the code uses it; the keys of the
// properties that load it are named where they have one.
namespace corporal_flag {
inline constexpr std::uint32_t SteerFrozen = 0x1;         // slots 34/35 toggle it
inline constexpr std::uint32_t WeaponGroupSelected = 0x2; // a weapon group was selected
inline constexpr std::uint32_t Flag4 = 0x4;               // destroyed messages act on it
inline constexpr std::uint32_t Dying = 0x8;               // waiting for the model swap
inline constexpr std::uint32_t LightsDisabled = 0x10;     // LightsDisabled
inline constexpr std::uint32_t LightsOn = 0x20;           // LightsOn
inline constexpr std::uint32_t MechCrush = 0x40;          // MechStepDestroy
inline constexpr std::uint32_t DisabledMarker = 0x80;     // the disabled marker replaced the model
inline constexpr std::uint32_t GameCritical = 0x100;      // CorporalGameCritical
inline constexpr std::uint32_t AmbientPlayed = 0x200;     // the SoundEvent was played
inline constexpr std::uint32_t ForceLandHeight = 0x400;   // CorporalForceLandHeight
inline constexpr std::uint32_t AlignToTerrain = 0x800;    // the model follows the ground's slope
// LoadModel sets 0x1000 for a corporal that is not an MAMover (outside the
// editor) and 0x2000 otherwise; spawned effects, wrecks and corporals moved
// to the terrain clear 0x1000.
inline constexpr std::uint32_t StaticModel = 0x1000;
inline constexpr std::uint32_t NotStaticModel = 0x2000;
inline constexpr std::uint32_t CastShadows = 0x8000;                // CorporalCastShadows
inline constexpr std::uint32_t TransparentBlockingCamera = 0x10000; // TransparentBlockingCamera
inline constexpr std::uint32_t IgnoreCollision = 0x20000;           // +0x144 names an entity to pass through
inline constexpr std::uint32_t IgnoreUntilApart = 0x40000;          // ... until the nodes no longer touch
inline constexpr std::uint32_t Flag80000 = 0x80000;                 // OnRemove destroys the node's tree
inline constexpr std::uint32_t MechTopples = 0x200000;              // MechTopples
inline constexpr std::uint32_t Toppling = 0x400000;                 // falling over
inline constexpr std::uint32_t IsFlammable = 0x800000;              // IsFlammable
inline constexpr std::uint32_t IsCombustible = 0x1000000;           // IsCombustible
inline constexpr std::uint32_t Burning = 0x2000000;                 // burning down
inline constexpr std::uint32_t HasRespondStates = 0x4000000;        // the modifier tree has respond state 1
inline constexpr std::uint32_t TreeGroup = 0x10000000;              // TreeGroup
inline constexpr std::uint32_t Removed = 0x20000000;        // DontExecuteOrPoseExecute; also set on removal
inline constexpr std::uint32_t ForcesCameraUp = 0x40000000; // ForcesCameraUp
inline constexpr std::uint32_t Flag80000000 = 0x80000000;   // cleared when a player's corporal is removed
// MA 0x000eb280 MACorporal::MACorporal
inline constexpr std::uint32_t ConstructorDefault = 0x8008c424;
} // namespace corporal_flag

// The physics parameters a corporal keeps until its body exists (MA
// 0x000e5880 MACorporal::AllocPhysicsInfo: 0x2c bytes from the
// "Moe\PhysicsInfo" pool, zeroed by the constructor).
struct CorporalPhysicsInfo {
    Vec3 position;             // +0x00 CorporalPos
    float mass = 0;            // +0x0c CorporalMass
    float maxSpeed = 0;        // +0x10 CorporalMaxSpeed
    float maxAccel = 0;        // +0x14 CorporalMaxAccel
    float maxAngularSpeed = 0; // +0x18 CorporalMaxAngularSpeed
    float maxAngularAccel = 0; // +0x1c CorporalMaxAngularAccel
    float gravity = 0;         // +0x20 CorporalGravity
    float collision = 0;       // +0x24 CorporalCollision
    float heading = 0;         // +0x28 CorporalHeading
};

class MACorporal : public MAEntity, public engine::SceneObserver {
public:
    // MA 0x000eb280 MACorporal::MACorporal: the members as declared, the
    // physics info allocated, flag 0x100 cleared and 0x400 and 0x8 set,
    // +0x80 = 1.
    MACorporal();
    // MA 0x000eb5c0 MACorporal::Create (0x188 bytes).
    static std::unique_ptr<engine::MoeEntity> create();
    // OpenMA, the soft relaunch (which stands in for XLaunchNewImage): the
    // game-ms times "Bld-Metal Hits" last played (0x00387e30, 0x00387e34)
    // back to 0, as a new process finds them. The next session's game time
    // starts at 0 again, and the old times kept its first hit sounds quiet.
    static void forgetHitSoundTimes();

    // --- primary vtable 0x002fcd40 --------------------------------------------
    // slot 0 (+0x00) MA 0x000e8920 (unnamed; OpenMA:
    // MACorporal::SetExecuteEnabled): flag 0x800; a corporal whose execution
    // is disabled gets the disabled marker as its scene node (a cone and a
    // sphere 40 above it, MA 0x000e6680).
    void setExecuteEnabled(bool enabled) override;
    // slot 1 (+0x04) MA 0x000eb670 MACorporal::`scalar deleting dtor',
    // 0x000eb4c0 (the destructor: the body and the physics info freed).
    ~MACorporal() override;
    // slot 2 (+0x08) MA 0x000ea350 MACorporal::Validate
    bool validate(void* context, std::string& error) override;
    // slot 3 (+0x0c) MA 0x000e6750 MACorporal::IsValidParent: MATerrain,
    // MAGroup, MAPlayer or MASpawner; an MAPlayer that has no MACorporal
    // child yet. (MA 0x00126cd0 is an identical copy in the slot of nine
    // subclasses, which inherit this.)
    bool isValidParent(engine::MoeEntity* parent) override;
    // slot 4 (+0x10) MA 0x000e5fb0: "Generic 3D Object".
    const char* typeName() const override;
    // slot 5 (+0x14) MA 0x000cec20 (unit G02's body): MoeEntity's, then the
    // node's collidable bits (both).
    void setCollidable(bool collidable) override;
    // slot 6 (+0x18) MA 0x000cfb70 (unit G21's body): +0x36.
    bool isCollidable() const override;
    // slot 7 (+0x1c) MA 0x000e9530 MACorporal::Update
    void update(std::uint32_t dtMs) override;
    // slot 8 (+0x20) MA 0x000ea2c0 MACorporal::Execute
    void execute(std::uint32_t dtMs) override;
    // slot 9 (+0x24) MA 0x000eeb20 MACorporal::Activate
    bool activate() override;
    // slot 10 (+0x28) MA 0x000e5990 (unnamed; OpenMA: MACorporal::OnRemove)
    void onRemove() override;
    // slot 11 (+0x2c) MA 0x000e9c20 MACorporal::Preload
    bool preActivate() override;
    // slot 14 (+0x38) MA 0x000eab80 MACorporal::CopyFromTemplate
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 15 (+0x3c) MA 0x000e7680 (unnamed; OpenMA: MACorporal::SetVisible):
    // +0x34, and the node's visible bits outside the editor.
    void setVisible(bool visible) override;
    // slot 20 (+0x50) MA 0x000e5950 MACorporal::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x000e8ac0 MACorporal::SyncModelToBody
    bool syncModelToBody(std::uint32_t dtMs) override;
    // slot 24 (+0x60) MA 0x000e6060 (unnamed; OpenMA:
    // MACorporal::CopyNodePoses): each node of `source`'s tree gives its
    // local position and rotation to the node of the same name under `dest`.
    virtual void copyNodePoses(engine::SceneNode* source, engine::SceneNode* dest);
    // slot 25 (+0x64) MA 0x000ea000 MACorporal::ProcessCollisions
    virtual void processCollisions();
    // slot 26 (+0x68) MA 0x00105c20 (an ICF "return 0"; no caller found in
    // this unit).
    virtual std::int32_t slot26() { return 0; }
    // slot 27 (+0x6c) MA 0x000e8fb0 (unnamed; OpenMA:
    // MACorporal::HandOverTo): the replacement takes the body's place,
    // optionally the model's poses, this corporal's parent and attacker;
    // this one is removed.
    virtual void handOverTo(MACorporal* replacement, bool copyPoses);
    // slot 28 (+0x70) MA 0x000e8de0 (unnamed; OpenMA:
    // MACorporal::SwapToDestroyed) and its tail MA 0x000e8f10: topples a
    // topplable corporal, otherwise replaces it with its destroyed template.
    virtual bool swapToDestroyed(bool copyPoses);
    // slot 29 (+0x74) MA 0x000e77f0 MACorporal::SpawnEffect
    virtual void spawnEffect(std::uint32_t templateUid, const Vec3& position, float heading, float pitch,
                             float roll, bool attach, std::uint32_t attachArg);
    // slot 30 (+0x78) MA 0x00011b30 (no-op): the per-class hook Update calls
    // after the body's step (MAMech MA 0x000f4870: animation, footfalls).
    virtual void updateAfterStep(std::uint32_t /*dtMs*/) {}
    // slot 31 (+0x7c) MA 0x000e8c80 MACorporal::SpawnHitEffect
    virtual void spawnHitEffect(engine::MoeEntity* sender, const engine::MoeMsg& msg);
    // slot 32 (+0x80) MA 0x000e7290 (unnamed; OpenMA:
    // MACorporal::SpawnDestructionEffect): DestroyedEffect at the body.
    virtual void spawnDestructionEffect();
    // slot 33 (+0x84) MA 0x000e7cc0 (unnamed; OpenMA:
    // MACorporal::ShouldCollideWith): not the terrain, executing, not a
    // shield nor a projectile.
    virtual bool shouldCollideWith(engine::MoeEntity* other);
    // slot 34 (+0x88) MA 0x000e7c60 (unnamed; OpenMA: MACorporal::FreezeSteer)
    virtual bool freezeSteer();
    // slot 35 (+0x8c) MA 0x000e61e0 (unnamed; OpenMA: MACorporal::ToggleSteer)
    virtual void toggleSteer();
    // slot 36 (+0x90) MA 0x000e6580 (unnamed; OpenMA:
    // MACorporal::GetTargetPoint): the target node's world position, else the
    // centre of the node's world bounds; false without a node.
    virtual bool getTargetPoint(Vec3& out);
    // slot 37 (+0x94) MA 0x000e8680 MACorporal::LoadModel
    virtual bool loadModel();
    // slot 38 (+0x98) MA 0x000e6ee0 MACorporal::PreDamage
    virtual void preDamage(const engine::MoeMsg& msg);
    // slot 39 (+0x9c) MA 0x000e7080 MACorporal::ApplyDamage(msg, wasAlive,
    // isAlive)
    virtual void applyDamage(const engine::MoeMsg& msg, bool wasAlive, bool isAlive);
    // slot 40 (+0xa0) MA 0x000e5fa0: an ICF no-op with four arguments (in all
    // 22 classes); ApplyDamage calls it with the sender, the impact's +0x48,
    // the hit point and the normal.
    virtual void slot40(engine::MoeEntity* /*sender*/, const void* /*contact*/, const Vec3& /*point*/,
                        const Vec3& /*normal*/) {}
    // slot 41 (+0xa4) MA 0x00011b30 (no-op): PostDamage(msg).
    virtual void postDamage(const engine::MoeMsg& /*msg*/) {}

    // --- message receiver (+0x24, vtable 0x002fcd30) -------------------------
    // slot 0 MA 0x000e8c40 MACorporal::OnMessage: MoeEntity's, then damage
    // (0x65) and destroyed (0x66) messages. (MA 0x00130940 is an identical
    // copy six subclasses' receivers use; they inherit this.)
    void handleMessage(engine::MoeMsg& msg) override;

    // --- property interface (+0x20, vtable 0x002fcd38) -----------------------
    // slot 0 MA 0x000eb690 MACorporal::SaveProperties
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x000ecee0 MACorporal::LoadProperties
    bool loadProperties(const moe::PropertyBag& bag) override;

    // --- scene node observer (+0x98, vtable 0x002fcd28) ----------------------
    // slot 0 MA 0x000eb4b0 (the thunk to the deleting destructor).
    // slot 1 MA 0x000e7e40 (unnamed; OpenMA: MACorporal::Notify): the node
    // destroyed (event 2) clears the node pointers and deletes the corporal.
    bool notify(engine::Subject* subject, std::int32_t event) override;

    // --- non-virtual -------------------------------------------------------------
    // MA 0x000e5920 (unnamed; OpenMA: SetWeaponBits): +0x108 takes `bits`
    // where `mask` is set; +0x10c = value.
    void setWeaponBits(std::uint32_t bits, std::uint32_t mask, std::uint32_t value);
    // +0x108 (bit 1: a barrel fired this frame) and +0x10c (the barrel's
    // index); the recoil modifiers' ShouldRun (unit G24) reads them.
    std::uint32_t weaponBits() const { return m_weaponBits; }
    std::uint32_t weaponValue() const { return m_weaponValue; }
    // MA 0x000e5dc0 (unnamed; OpenMA: ApplyShadowType)
    void applyShadowType();
    // MA 0x000e5e30 MACorporal::GetPhysicsBody
    engine::MoePhysicsBody* physicsBody() const { return m_body; }
    // MA 0x000e5e40 MACorporal::OnDamageMessage
    void onDamageMessage(const engine::MoeMsg& msg);
    // MA 0x000e6220 MACorporal::UpdateRespondState
    void updateRespondState();
    // MA 0x000e6300 (unnamed; OpenMA: SetLightsOn)
    void setLightsOn(bool on);
    // MA 0x000e6350 MACorporal::CreatePhysicsBody
    void createPhysicsBody();
    // MA 0x000e6520 MACorporal::FindTargetNode
    bool findTargetNode();
    // MA 0x000e65e0 (unnamed; OpenMA: InitLights)
    void initLights();
    // MA 0x000e6be0 MACorporal::SendCollisionDamage
    void sendCollisionDamage(const engine::SceneCollisionHit& contact, MACorporal* other);
    // MA 0x000e7310 MACorporal::OnDestroyedMessage
    void onDestroyedMessage(const engine::MoeMsg& msg);
    // MA 0x000e76b0 (unnamed; OpenMA: SetPosition), 0x000e7700
    // MACorporal::GetPosition, 0x000e7760 GetHeading, 0x000e7790 (OpenMA:
    // SetHeading): the physics info until the body exists, then the body.
    void setPosition(const Vec3& position);
    Vec3 position() const;
    // OpenMA: the body's position and angles, the corporal's own without a
    // body (MACorporal.cpp).
    Vec3 bodyPosition() const;
    Vec3 bodyAngles() const;
    X87 heading() const;
    void setHeading(float heading);
    // MA 0x000e77c0 (unnamed; OpenMA: IsOwned): spawned by a spawner, or a
    // player's.
    bool isOwned() const;
    // MA 0x000e78e0 (unnamed; OpenMA: Remove): flag 0x20000000; a player's
    // corporal hides its node, any other is deleted.
    void remove();
    // MA 0x000e7930 (unnamed; OpenMA: UpdateResourceZone): enters, stays in
    // or leaves the first resource zone of its nation (or of none).
    std::int32_t updateResourceZone();
    // MA 0x000e7ab0 (named MAEntity::SetWeaponTrigger): `hud` is the aim
    // object (the player's MAPlayerHUD, unit G14, called through its base
    // PlayerTargeting's slots 10-13), null for a corporal no player aims.
    void setWeaponTrigger(const void* input, PlayerTargeting* hud, std::int32_t group, std::uint32_t arg);
    // MA 0x000e7c90 (unnamed; OpenMA: IgnoreCollisionsWith)
    void ignoreCollisionsWith(const engine::MoeEntity& other);
    // MA 0x000e7d30 MACorporal::RequestRespondState
    void requestRespondState(std::int32_t state);
    // MA 0x000e7d80 (unnamed; OpenMA: NotifyWeaponGroupSelected)
    void notifyWeaponGroupSelected();
    // MA 0x000e7de0 (unnamed; OpenMA: SetLightsDisabled)
    void setLightsDisabled(bool disabled);
    // MA 0x000e7e70 MACorporal::AlignToTerrain
    void alignToTerrain();
    // MA 0x000e80b0 (unnamed; OpenMA: AlignToNormal)
    void alignToNormal(const Vec3& normal);
    // MA 0x000e83c0 MACorporal::PlayAmbientEvent
    void playAmbientEvent();
    // MA 0x000e84c0 (unnamed; OpenMA: SpawnPowerups)
    void spawnPowerups();
    // MA 0x000e8570 (unnamed; OpenMA: ClonePowerupDrops)
    void clonePowerupDrops();
    // MA 0x000e85c0 MACorporal::UpdatePathBlockers
    void updatePathBlockers();
    // MA 0x000e8b90 (unnamed; OpenMA: SnapToTerrain)
    void snapToTerrain();
    // MA 0x000e90b0 (named MAEntity::SelectWeaponGroup), 0x000e9120 (named
    // MAEntity::CycleWeaponGroup)
    bool selectWeaponGroup(std::int32_t group);
    void cycleWeaponGroup();
    // MA 0x000e9200 (named MAEntity::TriggerDefensive), 0x000e9220 (named
    // MAEntity::TriggerSelected)
    void triggerDefensive(const void* input, PlayerTargeting* hud);
    void triggerSelected(const void* input, PlayerTargeting* hud);
    // MA 0x000e9260, 0x000e9290 (unnamed)
    void selectWeaponGroupFor(std::int32_t group);
    bool modelBounds(engine::Sphere& out);
    // MA 0x000e92b0 (unnamed; OpenMA: UpdateToppling), 0x000e9430 (unnamed;
    // OpenMA: UpdateBurning)
    void updateToppling(std::uint32_t dtMs);
    void updateBurning();
    // MA 0x000e96d0 (unnamed; OpenMA: RefillWeaponGroups)
    void refillWeaponGroups(std::uint32_t count);
    // MA 0x000e9b20 MACorporal::LoadMTB
    bool loadMtb(bool cacheOnly, bool force);
    // MA 0x000e9ee0 (unnamed; OpenMA: UpdateIgnoredCollision)
    void updateIgnoredCollision();
    // MA 0x000ee980 MACorporal::LoadRoadNodes
    bool loadRoadNodes();
    // MA 0x000e6110, 0x000e6150, 0x000e6180, 0x000e61a0, 0x000e61c0,
    // 0x000e62a0, 0x000e62d0, 0x000e7a90: the loadout's answers (0 without a
    // loadout). countSelectedBarrels answers the loadout's count of the
    // selected group's barrels (MAComponentSpriteStat's "Number of Barrels"
    // reads it).
    bool groupInRange(std::int32_t group);
    X87 selectedGroupValue();
    std::int32_t countSelectedBarrels();
    X87 groupC56b0(std::int32_t group);
    void releaseTriggers();
    void resetWeapons();
    void resetWeaponGroups();
    X87 selectedGroupC56b0();

    // MA 0x000e5960 MACorporal::FindTargetNodeCallback (a traversal callback;
    // the found modifier goes into the static MA 0x00387df8).
    static bool findTargetNodeCallback(engine::MoeEntity& entity);
    // MA 0x000e5fc0 (unnamed; OpenMA: CopyModifierPoseCB): for a rotate,
    // orient or respond modifier, its node's pose goes to the node of the
    // same name in `corporal`'s model.
    static bool copyModifierPoseCB(engine::MoeEntity& modifier, MACorporal& corporal);
    // MA 0x000e6680 (unnamed; OpenMA: BuildDisabledMarker): the marker's
    // meshes (MA 0x00387e00, 0x00387e04).
    static bool buildDisabledMarker();
    // MA 0x000e82f0 (unnamed; OpenMA: AccumulateBounds): merges the world
    // spheres of the subtree's bounded, active nodes into `out`.
    static bool accumulateBounds(engine::Sphere& out, engine::SceneNode* node, bool haveOne);
    // MA 0x000e83e0 (unnamed; OpenMA: HighestCorner): the highest corner of
    // an OBB volume, from -100; false for other volumes.
    static bool highestCorner(const engine::BoundingVolume* volume, float& out);
    // MA 0x000e9e50 (unnamed; OpenMA: FlashCollision): the debug highlight
    // of a corporal that collided (off in retail).
    static void flashCollision(engine::MoeEntity* entity);

    // --- fields --------------------------------------------------------------------
    std::uint32_t corporalFlags() const { return m_corporalFlags; }
    void setCorporalFlags(std::uint32_t flags) { m_corporalFlags = flags; }
    // MA 0x000cec00 (unnamed; OpenMA: MACorporal::SetFlag12), emitted among
    // the Game's code (game/world/CorporalFlags.cpp): bit 12 of the flags
    // (+0x9c), the visual-sync opt-out MAGameState::ShouldSyncVisual tests,
    // set to `on`. MAModSubObjectMoeEFX::Update (G23) and
    // MAPowerupDrop::SpawnPowerups (G21) call it.
    void setFlag12(bool on);
    // MA 0x000c6c90 MACorporal::SetFlag19, emitted among the weapon
    // loadout's code (game/weapons/CorporalFlag19.cpp, unit G08): bit 19 of
    // the flags (+0x9c, Flag80000: OnRemove destroys the node's tree) set to
    // `on`. World::DetachForVehicleSwap (G02) and a sub-object modifier
    // (G23) call it.
    void setFlag19(bool on);
    const CorporalPhysicsInfo* physicsInfo() const { return m_physicsInfo.get(); }
    engine::SceneNode* sceneNode() const { return m_node; }
    // +0xac, LoadModel's node (the person attack states test it, unit G12).
    engine::SceneNode* modelNode() const { return m_modelNode; }
    std::int32_t collisionType() const { return m_collisionType; }
    std::uint32_t weaponLoadoutUid() const { return m_weaponLoadoutUid; }
    engine::MoeEntity* weaponLoadout() const { return m_weaponLoadout; }
    engine::MoeEntity* modifierTree() const { return m_modifierTree; }
    void setModifierTree(engine::MoeEntity* tree) { m_modifierTree = tree; }
    float modelSwapDelay() const { return m_modelSwapDelay; }
    std::uint32_t destroyedTemplate() const { return m_destroyedTemplate; }
    std::uint32_t destroyedEffect() const { return m_destroyedEffect; }
    std::uint32_t hitEffect() const { return m_hitEffect; }
    std::uint32_t damageThreshold() const { return m_damageThreshold; }
    float modelTop() const { return m_modelTop; }
    float modelRadius() const { return m_modelRadius; }
    const std::string& decalMaterial() const { return m_decalMaterial; }
    std::int32_t selectedWeaponGroup() const { return m_selectedWeaponGroup; }
    std::int32_t lastAttacker() const { return m_lastAttacker; }
    void setLastAttacker(std::int32_t index) { m_lastAttacker = index; }
    float lastCollisionTime() const { return m_lastCollisionTime; }
    // +0x114, +0x118, +0x11c as MAGameState's collision schedule reads and
    // writes them (MA 0x00181ba0, 0x00181e70, 0x00181ef0): the interval
    // between collision checks, the time of the next one, and 0 for a
    // corporal checked every frame.
    float collisionInterval() const { return m_unknown114; }
    void setLastCollisionTime(float time) { m_lastCollisionTime = time; }
    std::int32_t collisionThrottled() const { return m_unknown11c; }
    // +0xb8 and +0xbc, as Game::ApplyPlayerWeaponLoadout sets them.
    void setWeaponLoadout(std::uint32_t templateUid, engine::MoeEntity* loadout) {
        m_weaponLoadoutUid = templateUid;
        m_weaponLoadout = loadout;
    }
    const std::string& modelPath() const { return m_modelPath; }
    // +0x120 rewritten by MAMech's limb skinning (MA 0x000f5f30, unit G05).
    void setModelPath(const std::string& path) { m_modelPath = path; }
    const std::string& mtbPath() const { return m_mtbPath; }
    const std::string& soundEvent() const { return m_soundEvent; }
    // +0xc4: the 3D mix voice the corporal's sound events are routed into
    // (unit G30's EventInstance::PlayWav allocates it; released on Deactivate).
    SoundVoice* mixVoice() const { return m_voice; }
    void setMixVoice(SoundVoice* voice) { m_voice = voice; }
    // +0x184: the blob shadow's decal (unit G30's BlobShadowHandler::
    // HandleShadow stamps it; a decal of unit G09).
    void* shadowDecal() const { return m_shadowDecal; }
    void setShadowDecal(void* decal) { m_shadowDecal = decal; }
    // +0x144: the entity a corporal with flag 0x20000 passes through.
    std::uint32_t ignoredUid() const { return m_ignoredUid; }
    std::uint32_t spawnerUid() const { return m_spawnerUid; }
    void setSpawnerUid(std::uint32_t uid) { m_spawnerUid = uid; }
    std::int32_t shadowType() const { return m_shadowType; }
    const Vec3& toppleDirection() const { return m_toppleDirection; }
    bool hasRoads() const { return m_hasRoads; }
    bool isBridge() const { return m_isBridge; }
    bool forceLandHeight() const { return m_forceLandHeight; }
    float initialHeight() const { return m_initialHeight; }
    std::int32_t respondState() const { return m_respondState; }
    // +0x178 and +0x17c: the respond state being reached and the one requested
    // (MATurretAttackState::OnUpdate, unit G42, waits while either is set).
    std::int32_t respondActivating() const { return m_respondActivating; }
    std::int32_t respondRequested() const { return m_respondRequested; }

protected:
    // +0x98: the observer base (engine::SceneObserver).
    std::uint32_t m_corporalFlags = corporal_flag::ConstructorDefault; // +0x9c
    engine::MoePhysicsBody* m_body = nullptr;                          // +0xa0 (owned)
    std::unique_ptr<CorporalPhysicsInfo> m_physicsInfo;                // +0xa4 until the body exists
    engine::SceneNode* m_node = nullptr;                               // +0xa8
    engine::SceneNode* m_modelNode = nullptr;                          // +0xac LoadModel's node
    std::uint32_t m_unknownB0 = 0;                                     // +0xb0 (no reader found)
    std::int32_t m_collisionType = 0;                                  // +0xb4 (2: crushable or topplable)
    std::uint32_t m_weaponLoadoutUid = 0;                              // +0xb8 WeaponLoadout
    engine::MoeEntity* m_weaponLoadout = nullptr;                      // +0xbc the MAWeaponLoadout child
    engine::MoeEntity* m_modifierTree = nullptr;                       // +0xc0 the attached .mtb tree
    SoundVoice* m_voice = nullptr;                                     // +0xc4
    float m_modelSwapDelay = 0;                                        // +0xc8 ModelSwapDelay
    float m_swapTime = 0;                                              // +0xcc (not set by the constructor)
    std::uint32_t m_destroyedTemplate = 0;                             // +0xd0 CorporalDestroyed
    std::uint32_t m_destroyedEffect = 0;                               // +0xd4 DestroyedEffect
    std::uint32_t m_hitEffect = 0;                                     // +0xd8 HitEffect
    std::uint32_t m_damageThreshold = 0;                               // +0xdc
    float m_modelTop = 0;                      // +0xe0 world bounds' top above the position
    float m_modelRadius = 0;                   // +0xe4 half the larger horizontal extent
    engine::SceneNode* m_lightsNode = nullptr; // +0xe8 a building's "LIGHTS" node
    std::string m_decalMaterial = "/tmpDev/crack/Env_cementcrack.mat"; // +0xec CorporalDecalMaterial
    std::uint32_t m_unknownF8 = 0;                                     // +0xf8 (no reader found)
    std::uint32_t m_resourceZoneUid = 0;                               // +0xfc
    engine::SceneNode* m_targetNode = nullptr;                         // +0x100
    std::int32_t m_selectedWeaponGroup = 0;                            // +0x104
    std::uint32_t m_weaponBits = 0;                                    // +0x108
    std::uint32_t m_weaponValue = 0;                                   // +0x10c
    std::int32_t m_lastAttacker = -1;                                  // +0x110 the attacker's player index
    float m_unknown114 = 0.1f;      // +0x114 (MAGameState: the collision interval)
    float m_lastCollisionTime = 0;  // +0x118
    std::int32_t m_unknown11c = 1;  // +0x11c (0 under a player: checked every frame)
    std::string m_modelPath;        // +0x120 Corporal3DObj
    std::string m_mtbPath;          // +0x12c CorporalMTB
    std::string m_soundEvent;       // +0x138 SoundEvent
    std::uint32_t m_ignoredUid = 0; // +0x144
    std::uint32_t m_spawnerUid = 0; // +0x148
    std::int32_t m_shadowType = 0;  // +0x14c CorporalShadowType
    Vec3 m_toppleDirection;         // +0x150 (not set by the constructor)
    float m_burnStartHitPoints = 0; // +0x15c (not set by the constructor)
    // +0x160: the road nodes (the tools build fills it); its STLport helpers
    // (MA 0x000e9ae0, 0x000ea320, 0x000eb130, 0x000eb230) are std::vector's.
    std::vector<RoadNode> m_roadNodes;
    bool m_hasRoads = false;              // +0x16c a .road file exists
    bool m_isBridge = false;              // +0x16d the model path names a bridge
    bool m_forceLandHeight = false;       // +0x16e flag 0x400 at load
    float m_initialHeight = 0;            // +0x170 the loaded position's y
    std::int32_t m_respondState = 2;      // +0x174
    std::int32_t m_respondActivating = 0; // +0x178
    std::int32_t m_respondRequested = 0;  // +0x17c
    std::int32_t m_respondCount = 0;      // +0x180
    void* m_shadowDecal = nullptr;        // +0x184 the blob shadow's decal (owned; unit G09's class)
};

// The entity as an MACorporal: null when it is none (OpenMA: a stand-in of
// a subclass not ported yet is a plain MoeEntity, and is none).
MACorporal* asCorporal(engine::MoeEntity* entity);

} // namespace ma::game
