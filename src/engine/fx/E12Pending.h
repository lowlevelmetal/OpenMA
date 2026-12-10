#pragma once

// Unit E12's calls into original functions other units port
// (local/re/port/PLAN.md 4.7): the mgFX manager and sequencer (unit E11,
// whose state the emitters and the effect node read and write), the meshes
// and vertex groups (unit E04). Each stub is named after its target, logs
// "pending: <address> <name>" once per call site (core/Pending.h) and returns
// a neutral value (null, 0, false, a zero vector); none dereferences the
// object it is given. The unit that ports a target replaces the stub's
// callers' calls with the real ones and deletes it; search for
// "MA_PENDING(0x<address>".
//
// The sequencer's fields are reached through accessors cited with the
// sequencer's constructor (MA 0x0005e6b0) and their offset. Calls through
// another unit's vtable cite the implementation the game uses and the slot.

#include "core/Math.h"

#include <cstdint>

namespace ma {
class Transform;
}

namespace ma::engine {
class mgMaterialBase;
class mgMesh;
class mgD3DRenderer;
class SceneMgr;
class SceneNode;
class VertexGroup;
class VertexShaderRef;
} // namespace ma::engine

namespace ma::engine::mgfx {

class Controller;
class Emitter;
class Manager;
class Sequencer;
class SequencerListener;

namespace pendingE12 {

// --- E11: the sequencer's fields (mgFX::Sequencer, 0x270 bytes) ----------------------------
// +0x10 .. +0x1c: the render statistics the emitters keep.
enum class SequencerStat : int {
    SpritesDrawn = 0,     // +0x10: point sprites (type 0)
    MeshesDrawn = 1,      // +0x14: mesh instances (type 0)
    OrientedDrawn = 2,    // +0x18: oriented mesh instances (type 2)
    ParticleNodes = 3,    // +0x1c: live particle nodes (type 1)
};
void Sequencer_setStat(Sequencer* sequencer, SequencerStat stat, std::int32_t value);
void Sequencer_addStat(Sequencer* sequencer, SequencerStat stat, std::int32_t delta);
// +0x20: the drift ("wind") velocity. Neutral: zero.
Vec3 Sequencer_drift(const Sequencer* sequencer);
void Sequencer_setDrift(Sequencer* sequencer, const Vec3& drift);
// +0x1c0: the external input slots (a float array). Neutral: null.
float* Sequencer_slots(Sequencer* sequencer);
// +0x1c8: the effect's world position. Neutral: zero.
Vec3 Sequencer_position(const Sequencer* sequencer);
void Sequencer_setPosition(Sequencer* sequencer, const Vec3& position);
// +0x1e0: the effect's world transform (a copy of its node's). Neutral: null
// (the callers then use no rotation).
Transform* Sequencer_transform(Sequencer* sequencer);
void Sequencer_setTransform(Sequencer* sequencer, const Transform& transform);

// --- E11: the sequencer's functions ---------------------------------------------------
// MA 0x0005cfa0 mgFX::Sequencer::GetController(index). Neutral: null.
Controller* Sequencer_GetController(Sequencer* sequencer, std::int32_t index);
// MA 0x0005d130 mgFX::Sequencer::GetMaterial(index, renderer): the string
// table's material `index`, loaded once and add-referenced. Neutral: null.
mgMaterialBase* Sequencer_GetMaterial(Sequencer* sequencer, std::int32_t index, mgD3DRenderer* renderer);
// MA 0x0005d0d0 mgFX::Sequencer::GetModel(index, scene): the string table's
// node file `index`, loaded once, a clone of it. Neutral: null.
engine::SceneNode* Sequencer_GetModel(Sequencer* sequencer, std::int32_t index, SceneMgr* scene);
// MA 0x0005cf90 mgFX::Sequencer::GetEmitter(index). Neutral: null.
Emitter* Sequencer_GetEmitter(Sequencer* sequencer, std::int32_t index);
// MA 0x0005d1b0 mgFX::Sequencer::GetEmitterCount. Neutral: 0.
std::int32_t Sequencer_GetEmitterCount(Sequencer* sequencer);
// MA 0x0005cf20 mgFX::Sequencer::Start
void Sequencer_Start(Sequencer* sequencer);
// MA 0x0005e3d0 mgFX::Sequencer::TriggerEvent(id)
void Sequencer_TriggerEvent(Sequencer* sequencer, std::int32_t id);
// MA 0x0005ee40 mgFX::Sequencer::Stop (event 2)
void Sequencer_Stop(Sequencer* sequencer);
// MA 0x0005ee50 mgFX::Sequencer::OnTransformChanged (event 1)
void Sequencer_OnTransformChanged(Sequencer* sequencer);
// MA 0x0005cf10 mgFX::Sequencer::IsFinished (+0x1bd). Neutral: false.
bool Sequencer_IsFinished(Sequencer* sequencer);
// MA 0x0005d010 mgFX::Sequencer::Render
void Sequencer_Render(Sequencer* sequencer);
// MA 0x0005cf60 mgFX::Sequencer::SetOwnerNode (+0x240), MA 0x0005cf70
// SetHolderNode (+0x244).
void Sequencer_SetOwnerNode(Sequencer* sequencer, engine::SceneNode* node);
void Sequencer_SetHolderNode(Sequencer* sequencer, engine::SceneNode* node);
// MA 0x0005df60 mgFX::Sequencer::AddListener
void Sequencer_AddListener(Sequencer* sequencer, SequencerListener* listener);
// MA 0x0005f1d0 mgFX::Sequencer::CloneFrom(prototype)
void Sequencer_CloneFrom(Sequencer* sequencer, Sequencer* prototype);
// MA 0x0005e6b0 mgFX::Sequencer::Sequencer(manager) in a 0x270-byte block of
// the "mgFX\Sequencer" heap. Neutral: null.
Sequencer* Sequencer_Create(Manager* manager);

// --- E11: the manager ---------------------------------------------------------------------
// MA 0x0005cd70 mgFX::Manager::LoadSequencer(path). Neutral: null.
Sequencer* Manager_LoadSequencer(Manager* manager, const char* path);
// MA 0x0005cce0 mgFX::Manager::AddSequencer
void Manager_AddSequencer(Manager* manager, Sequencer* sequencer);
// MA 0x0005cb80 mgFX::Manager::DestroySequencer (removed from its list and
// deleted)
void Manager_DestroySequencer(Manager* manager, Sequencer* sequencer);

// --- E04: meshes (mgMesh, vtable 0x2eb168) -----------------------------------------------
// slot 4 (+0x10, MA 0x000412b0): the vertex group to draw from.
void Mesh_SetVertexGroup(mgMesh* mesh, VertexGroup* vertices);
// slot 6 (+0x18, MA 0x00041330): the material.
void Mesh_SetMaterial(mgMesh* mesh, mgMaterialBase* material);
// slot 7 (+0x1c, MA 0x000415a0): the vertex shader.
void Mesh_SetVertexShader(mgMesh* mesh, VertexShaderRef* shader);
// slot 8 (+0x20, MA 0x00041360): its vertex group, add-referenced, into
// *out (left as given while pending).
void Mesh_GetVertexGroup(mgMesh* mesh, VertexGroup** out);
// slot 10 (+0x28, MA 0x000413c0): its material, add-referenced, into *out
// (left as given while pending).
void Mesh_GetMaterial(mgMesh* mesh, mgMaterialBase** out);
// slot 17 (+0x44, MA 0x00041450): the vertex count. Neutral: 0.
std::int32_t Mesh_VertexCount(mgMesh* mesh);
// slot 18 (+0x48, MA 0x00041460): the primitives to draw (first, count).
void Mesh_SetPrimitiveRange(mgMesh* mesh, std::uint32_t first, std::uint32_t count);
// slot 29 (+0x74, MA 0x0003c500): one reference fewer.
void Mesh_Release(mgMesh* mesh);

// --- E04: vertex groups -------------------------------------------------------------------
// The slots of the vertex group (constructor MA 0x000406e0): +0x08 Lock(flags)
// (null while pending), +0x0c Unlock, +0x10 its FVF flags (0 while pending),
// +0x24 the release.
void* VertexGroup_Lock(VertexGroup* vertices, std::uint32_t flags);
void VertexGroup_Unlock(VertexGroup* vertices);
std::uint32_t VertexGroup_Fvf(VertexGroup* vertices);
void VertexGroup_Release(VertexGroup* vertices);

} // namespace pendingE12
} // namespace ma::engine::mgfx
