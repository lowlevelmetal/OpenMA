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
// What the neutral values leave working: without the World there is no
// resource cache, so the effect modifiers never get an effect; without
// MACorporal a target has no model, so GetNode binds nothing and
// IsNearAnyCamera answers true (a target without a model counts as near); the
// damage gate sees a target at full health (100 %).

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
class SoundVoice; // unit E02
} // namespace ma::engine

namespace ma::game {

// Classes of other units, used through pointers only until they land.
class CameraManager;    // G15
class MAEnvironment;    // G18
class MechArmor;        // G07
class ResourceCache;    // G27
class World;            // G02
struct MeshResource;    // E04: mgMesh
struct MeshPart;        // E04: the resource a mesh keeps at +0x2c
struct Material;        // E05: mgMaterial
struct VertexShaderRef; // E03/E05: the vertex shader the Shield and UVAnimate modifiers bind
struct FxSequencer;     // E11: mgFX::Sequencer
struct FxEmitter;       // E12: mgFX::Emitter

namespace pendingG22 {

// --- vfs: the file manager singleton (foundation, missing) --------------------------
// MA 0x00026790 FileManager::Get: the vfs foundation has no singleton (the
// port passes file managers explicitly). Neutral: none.
vfs::FileManager* FileManager_Get();

// --- G02: the World and the Game ----------------------------------------------------
// MA 0x000cb000 World::Get (creates the World on first use). Neutral: none.
World* World_Get();
// World +0x58: the game's ResourceCache (the effect and model cache).
ResourceCache* World_resourceCache(World* world);
// World +0x14: the scene manager (read through MA 0x0002fba0, an /OPT:ICF
// "+0x14" getter).
engine::SceneMgr* World_sceneMgr(World* world);
// MA 0x000c74a0 GameRandom::Get: the game's MT19937 (0x384980, reseeded from
// the clock). Neutral: a stand-in stream of the stub's, seeded 4357.
MTRandom& GameRandom_Get();
// 0x387ad8, set by MA 0x000ccec0 Game::UnloadLevel: the level is unloading.
bool Game_unloading();

// --- G27: the ResourceCache -----------------------------------------------------------
// MA 0x000fc680 ResourceCache::InstantiateEffect(file): a new mgFX::SceneNode
// playing the .cfx file. Neutral: none.
engine::SceneNode* ResourceCache_InstantiateEffect(ResourceCache* cache, const std::string& file);
// MA 0x000fcc10 ResourceCache::PreloadEffect(file). Neutral: true (nothing to
// preload), so that the activation's preload walk goes on.
bool ResourceCache_PreloadEffect(ResourceCache* cache, const std::string& file);

// --- G04: MAEntity and MACorporal -----------------------------------------------------
// MAEntity +0x9c: the entity flags (0x100 game critical, 0x100000 frozen).
std::uint32_t MAEntity_flags(const engine::MoeEntity& entity);
// MAEntity +0x8c: the remaining hit points in percent. Neutral: 100.
std::int32_t MAEntity_healthPercent(const engine::MoeEntity& entity);
// MACorporal slot 26 (+0x68): the warning level (MACorporal's returns 0).
std::int32_t MACorporal_warningLevel(engine::MoeEntity& entity);
// MACorporal +0xa8: the model's root scene node. Neutral: none.
engine::SceneNode* MACorporal_model(const engine::MoeEntity& entity);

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

// --- E02: the sound voices -------------------------------------------------------------
void SoundVoice_Play(engine::SoundVoice* voice);                              // MA 0x00030130
bool SoundVoice_IsPlaying(engine::SoundVoice* voice);                         // MA 0x00030240
void SoundVoice_SetPosition(engine::SoundVoice* voice, const Vec3& position); // MA 0x00030900
void SoundVoice_Release(engine::SoundVoice* voice, std::int32_t mode);        // MA 0x00030340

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

// --- E08/E04/E05: an Object3D's meshes and their materials ---------------------------
// Object3D +0x168: how many meshes it holds.
std::int32_t Object3D_meshCount(engine::SceneNode* node);
// MA 0x00054310 Object3D::GetMesh(index), add-referenced.
MeshResource* Object3D_GetMesh(engine::SceneNode* node, std::int32_t index);
// mgMesh slot 8 (+0x20, MA 0x00041360): its +0x2c resource, add-referenced.
MeshPart* Mesh_part(MeshResource* mesh);
// mgMesh slot 7 (+0x1c, MA 0x000415a0): binds the vertex shader.
void Mesh_SetVertexShader(MeshResource* mesh, VertexShaderRef* shader);
// The +0x2c resource's slot 9 (+0x24): releases it.
void MeshPart_Release(MeshPart* part);
// mgMesh slot 10 (+0x28, MA 0x000413c0): its material, add-referenced.
Material* Mesh_material(MeshResource* mesh);
// mgMaterial slot 9 (+0x24, MA 0x0003c840): the diffuse colour as B, G, R,
// 0xff bytes.
std::array<std::uint8_t, 4> Material_diffuse(Material* material);
// mgMaterial slot 14 (+0x38) and mgMesh slot 29 (+0x74): MA 0x0003c500, the
// release.
void Material_Release(Material* material);
void Mesh_Release(MeshResource* mesh);

} // namespace pendingG22
} // namespace ma::game
