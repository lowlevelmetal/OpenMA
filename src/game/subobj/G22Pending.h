#pragma once

// Unit G22's calls into original functions other units port and that are not
// ported yet (local/re/port/PLAN.md 4.7). Each stub is named after its
// target, logs "pending: <address> <name>" once (core/Pending.h) and returns
// a neutral value its caller copes with. The unit that ports a target
// replaces the stub's callers with the real call and deletes the stub;
// search for "MA_PENDING(0x<address>".
//
// Reads of another unit's fields (MACorporal +0xa8, MAMech +0x59c, ...) are
// stubbed the same way and cited with the constructor of the class that owns
// the field; calls through another unit's vtables are cited with the slot.
//
// What the neutral values leave working: without the ResourceCache (G27) the
// effect modifiers never get an effect; a target that stands in for a class
// not ported yet has no model, so GetNode binds nothing and IsNearAnyCamera
// answers true (a target without a model counts as near), and the damage
// gate sees it at full health (100 %). The World, the game RNG, MACorporal,
// the sound voices and Object3D (units G02, G04, E02, E08) are called
// directly.

#include "core/Math.h"
#include "core/Random.h"
#include "core/Transform.h"
#include "moe/Variant.h"

#include <array>
#include <cstdint>
#include <span>
#include <string>

namespace ma::vfs {
class FileManager;
}

namespace ma::engine {
class MoeEntity;
class SceneMgr;
class SceneNode;
class mgMesh;          // unit E04 (meshes)
class mgMaterialBase;  // unit E03's abstract material, E05's mgMaterial
class VertexShaderRef; // unit E03: the vertex shader the Shield and UVAnimate modifiers bind
} // namespace ma::engine

namespace ma::game {

// Classes of other units, used through pointers only until they land.
class CameraManager; // G15
class MAEnvironment; // G18
class MechArmor;     // G07
class ResourceCache; // G27
struct MeshPart;     // E04: the resource a mesh keeps at +0x2c
struct FxSequencer;  // E11: mgFX::Sequencer
struct FxEmitter;    // E12: mgFX::Emitter

namespace pendingG22 {

// --- vfs: the file manager singleton (foundation, missing) --------------------------
// MA 0x00026790 FileManager::Get: the vfs foundation has no singleton (the
// port passes file managers explicitly). Neutral: none.
vfs::FileManager* FileManager_Get();

// --- G27: the ResourceCache -----------------------------------------------------------
// MA 0x000fc680 ResourceCache::InstantiateEffect(file): a new mgFX::SceneNode
// playing the .cfx file. Neutral: none.
engine::SceneNode* ResourceCache_InstantiateEffect(ResourceCache* cache, const std::string& file);
// MA 0x000fcc10 ResourceCache::PreloadEffect(file). Neutral: true (nothing to
// preload), so that the activation's preload walk goes on.
bool ResourceCache_PreloadEffect(ResourceCache* cache, const std::string& file);

// --- G05: MAMech --------------------------------------------------------------------
// MA 0x000ef020 (unnamed): whether the resource (1..7) is in use this frame
// (the byte MAMech +0x4c0 + type).
bool MAMech_resourceActive(engine::MoeEntity& mech, std::int32_t type);
// MAMech +0x59c: the heat in percent.
std::int32_t MAMech_heatPercent(const engine::MoeEntity& mech);
// MAMech +0x1e4: the location armour.
MechArmor* MAMech_armor(const engine::MoeEntity& mech);

// --- G07: MechArmor ------------------------------------------------------------------
// MA 0x00104e90 MechArmor::GetPercent(location): 0 outside 0..5.
std::int32_t MechArmor_GetPercent(MechArmor* armor, std::int32_t location);
// MA 0x00104f30 MechArmor::LocationFromHitNode(node): -1 without an armour or
// a node.
std::int32_t MechArmor_LocationFromHitNode(MechArmor* armor, engine::SceneNode* node);

// --- G15: the cameras ----------------------------------------------------------------
// MA 0x00011820 CameraManager::Get (creates it on first use). Neutral: none.
CameraManager* CameraManager_Get();
// CameraManager +0x00/+0x04: its list of cameras (MACamera entities).
std::span<engine::MoeEntity* const> CameraManager_cameras(CameraManager* manager);
// MACamera +0xba: the camera's view is enabled.
bool MACamera_viewEnabled(const engine::MoeEntity& camera);
// MACamera +0xa0: its position.
Vec3 MACamera_position(const engine::MoeEntity& camera);
// MACamera +0xb0: its far plane.
float MACamera_farPlane(const engine::MoeEntity& camera);

// --- G18: MAEnvironment and the weather globals --------------------------------------
// g_precipEnabled 0x387d0d (MA 0x000d4e60 MAEnvironment::SetPrecipEnabled).
bool MAEnvironment_precipEnabled();
// g_precipIntensity 0x387d10 (MA 0x000d4e30 MAEnvironment::SetPrecipIntensity).
float MAEnvironment_precipIntensity();
// g_rainEffect 0x387d0c (key RainEffect, MA 0x000da690 MAEnvironment::LoadProperties).
bool MAEnvironment_rainEffect();
// MA 0x000d4ee0 MAEnvironment::Get (0x387d00). Neutral: none.
MAEnvironment* MAEnvironment_Get();
// MA 0x000d4e00 MAEnvironment::GetDirectionalColor: its four floats (+0xa8).
std::array<float, 4> MAEnvironment_GetDirectionalColor(MAEnvironment* environment);

// --- G34 ---------------------------------------------------------------------------
// MA 0x000d4ef0 (named ColorF::ToPackedARGB): the colour as A8R8G8B8.
std::uint32_t ColorF_ToPackedARGB(const std::array<float, 4>& colour);

// --- G13: the Variant conversions of a Transform ------------------------------------
// MA 0x0011d640 (unnamed): a type-14 Variant holding the transform.
// Neutral: a None Variant.
moe::Variant Variant_fromTransform(const Transform& transform);
// MA 0x0011eff0 (unnamed): the type-14 Variant's transform (converting other
// types first). Neutral: the identity Euler form.
Transform Variant_asTransform(const moe::Variant& value);

// --- E11/E12: mgFX --------------------------------------------------------------------
// The effect node is an mgFX::SceneNode (a SceneNode); its own calls:
void FxNode_SetEmissionRate(engine::SceneNode* effect, float rate); // MA 0x0020e440
// MA 0x0020e4a0: the rate of the last emitter (0 without a sequencer).
X87 FxNode_GetEmissionRate(engine::SceneNode* effect);
void FxNode_SetDriftVelocity(engine::SceneNode* effect, const Vec3& velocity); // MA 0x0020e3f0
void FxNode_MarkStopped(engine::SceneNode* effect);                            // MA 0x0020e500
bool FxNode_IsFinished(engine::SceneNode* effect);                             // MA 0x0020e510
void FxNode_Start(engine::SceneNode* effect);                                  // MA 0x0020e340
void FxNode_TriggerEvent(engine::SceneNode* effect, std::int32_t event);       // MA 0x0020e330
// mgFX::SceneNode +0x16c: its sequencer.
FxSequencer* FxNode_sequencer(engine::SceneNode* effect);
// mgFX::SceneNode +0x190: the precipitation intensity it follows.
void FxNode_setRainIntensity(engine::SceneNode* effect, float intensity);
// MA 0x0005cf90 mgFX::Sequencer::GetEmitter(index).
FxEmitter* FxSequencer_GetEmitter(FxSequencer* sequencer, std::int32_t index);
// mgFX::Emitter slot 8 (+0x20): MA 0x002105b0 mgFX::Emitter::SetAlphaOverride.
void FxEmitter_SetAlphaOverride(FxEmitter* emitter, float alpha);

// --- E04/E05: the meshes of an Object3D and their materials -------------------------
// mgMesh slot 8 (+0x20, MA 0x00041360): its +0x2c resource, add-referenced.
MeshPart* Mesh_part(engine::mgMesh* mesh);
// mgMesh slot 7 (+0x1c, MA 0x000415a0): binds the vertex shader.
void Mesh_SetVertexShader(engine::mgMesh* mesh, engine::VertexShaderRef* shader);
// The +0x2c resource's slot 9 (+0x24): releases it.
void MeshPart_Release(MeshPart* part);
// mgMesh slot 10 (+0x28, MA 0x000413c0): its material, add-referenced.
engine::mgMaterialBase* Mesh_material(engine::mgMesh* mesh);
// mgMaterial slot 9 (+0x24, MA 0x0003c840): the diffuse colour as B, G, R,
// 0xff bytes.
std::array<std::uint8_t, 4> Material_diffuse(engine::mgMaterialBase* material);
// mgMaterial slot 14 (+0x38) and mgMesh slot 29 (+0x74): MA 0x0003c500, the
// release.
void Material_Release(engine::mgMaterialBase* material);
void Mesh_Release(engine::mgMesh* mesh);

} // namespace pendingG22
} // namespace ma::game
