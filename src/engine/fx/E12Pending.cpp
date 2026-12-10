// Unit E12's pending stubs (engine/fx/E12Pending.h).
#include "engine/fx/E12Pending.h"

#include "core/Pending.h"

namespace ma::engine::mgfx::pendingE12 {

// --- E11: the sequencer's fields ------------------------------------------------------

void Sequencer_setStat(Sequencer* sequencer, SequencerStat stat, std::int32_t value) {
    (void)sequencer;
    (void)stat;
    (void)value;
    MA_PENDING(0x0005e6b0, "mgFX::Sequencer +0x10..+0x1c (render statistics)");
}

void Sequencer_addStat(Sequencer* sequencer, SequencerStat stat, std::int32_t delta) {
    (void)sequencer;
    (void)stat;
    (void)delta;
    MA_PENDING(0x0005e6b0, "mgFX::Sequencer +0x10..+0x1c (render statistics)");
}

Vec3 Sequencer_drift(const Sequencer* sequencer) {
    (void)sequencer;
    MA_PENDING(0x0005e6b0, "mgFX::Sequencer +0x20 (drift velocity)");
    return {};
}

void Sequencer_setDrift(Sequencer* sequencer, const Vec3& drift) {
    (void)sequencer;
    (void)drift;
    MA_PENDING(0x0005e6b0, "mgFX::Sequencer +0x20 (drift velocity)");
}

float* Sequencer_slots(Sequencer* sequencer) {
    (void)sequencer;
    MA_PENDING(0x0005e6b0, "mgFX::Sequencer +0x1c0 (input slots)");
    return nullptr;
}

Vec3 Sequencer_position(const Sequencer* sequencer) {
    (void)sequencer;
    MA_PENDING(0x0005e6b0, "mgFX::Sequencer +0x1c8 (position)");
    return {};
}

void Sequencer_setPosition(Sequencer* sequencer, const Vec3& position) {
    (void)sequencer;
    (void)position;
    MA_PENDING(0x0005e6b0, "mgFX::Sequencer +0x1c8 (position)");
}

Transform* Sequencer_transform(Sequencer* sequencer) {
    (void)sequencer;
    MA_PENDING(0x0005e6b0, "mgFX::Sequencer +0x1e0 (transform)");
    return nullptr;
}

void Sequencer_setTransform(Sequencer* sequencer, const Transform& transform) {
    (void)sequencer;
    (void)transform;
    MA_PENDING(0x0005e6b0, "mgFX::Sequencer +0x1e0 (transform)");
}

// --- E11: the sequencer's functions -----------------------------------------------------

Controller* Sequencer_GetController(Sequencer* sequencer, std::int32_t index) {
    (void)sequencer;
    (void)index;
    MA_PENDING(0x0005cfa0, "mgFX::Sequencer::GetController");
    return nullptr;
}

mgMaterialBase* Sequencer_GetMaterial(Sequencer* sequencer, std::int32_t index, mgD3DRenderer* renderer) {
    (void)sequencer;
    (void)index;
    (void)renderer;
    MA_PENDING(0x0005d130, "mgFX::Sequencer::GetMaterial");
    return nullptr;
}

engine::SceneNode* Sequencer_GetModel(Sequencer* sequencer, std::int32_t index, SceneMgr* scene) {
    (void)sequencer;
    (void)index;
    (void)scene;
    MA_PENDING(0x0005d0d0, "mgFX::Sequencer::GetModel");
    return nullptr;
}

Emitter* Sequencer_GetEmitter(Sequencer* sequencer, std::int32_t index) {
    (void)sequencer;
    (void)index;
    MA_PENDING(0x0005cf90, "mgFX::Sequencer::GetEmitter");
    return nullptr;
}

std::int32_t Sequencer_GetEmitterCount(Sequencer* sequencer) {
    (void)sequencer;
    MA_PENDING(0x0005d1b0, "mgFX::Sequencer::GetEmitterCount");
    return 0;
}

void Sequencer_Start(Sequencer* sequencer) {
    (void)sequencer;
    MA_PENDING(0x0005cf20, "mgFX::Sequencer::Start");
}

void Sequencer_TriggerEvent(Sequencer* sequencer, std::int32_t id) {
    (void)sequencer;
    (void)id;
    MA_PENDING(0x0005e3d0, "mgFX::Sequencer::TriggerEvent");
}

void Sequencer_Stop(Sequencer* sequencer) {
    (void)sequencer;
    MA_PENDING(0x0005ee40, "mgFX::Sequencer::Stop");
}

void Sequencer_OnTransformChanged(Sequencer* sequencer) {
    (void)sequencer;
    MA_PENDING(0x0005ee50, "mgFX::Sequencer::OnTransformChanged");
}

bool Sequencer_IsFinished(Sequencer* sequencer) {
    (void)sequencer;
    MA_PENDING(0x0005cf10, "mgFX::Sequencer::IsFinished");
    return false;
}

void Sequencer_Render(Sequencer* sequencer) {
    (void)sequencer;
    MA_PENDING(0x0005d010, "mgFX::Sequencer::Render");
}

void Sequencer_SetOwnerNode(Sequencer* sequencer, engine::SceneNode* node) {
    (void)sequencer;
    (void)node;
    MA_PENDING(0x0005cf60, "mgFX::Sequencer::SetOwnerNode");
}

void Sequencer_SetHolderNode(Sequencer* sequencer, engine::SceneNode* node) {
    (void)sequencer;
    (void)node;
    MA_PENDING(0x0005cf70, "mgFX::Sequencer::SetHolderNode");
}

void Sequencer_AddListener(Sequencer* sequencer, SequencerListener* listener) {
    (void)sequencer;
    (void)listener;
    MA_PENDING(0x0005df60, "mgFX::Sequencer::AddListener");
}

void Sequencer_CloneFrom(Sequencer* sequencer, Sequencer* prototype) {
    (void)sequencer;
    (void)prototype;
    MA_PENDING(0x0005f1d0, "mgFX::Sequencer::CloneFrom");
}

Sequencer* Sequencer_Create(Manager* manager) {
    (void)manager;
    MA_PENDING(0x0005e6b0, "mgFX::Sequencer::Sequencer");
    return nullptr;
}

// --- E11: the manager ---------------------------------------------------------------------

Sequencer* Manager_LoadSequencer(Manager* manager, const char* path) {
    (void)manager;
    (void)path;
    MA_PENDING(0x0005cd70, "mgFX::Manager::LoadSequencer");
    return nullptr;
}

void Manager_AddSequencer(Manager* manager, Sequencer* sequencer) {
    (void)manager;
    (void)sequencer;
    MA_PENDING(0x0005cce0, "mgFX::Manager::AddSequencer");
}

void Manager_DestroySequencer(Manager* manager, Sequencer* sequencer) {
    (void)manager;
    (void)sequencer;
    MA_PENDING(0x0005cb80, "mgFX::Manager::DestroySequencer");
}

// --- E04: meshes ----------------------------------------------------------------------------

void Mesh_SetVertexGroup(mgMesh* mesh, VertexGroup* vertices) {
    (void)mesh;
    (void)vertices;
    MA_PENDING(0x000412b0, "mgMesh slot +0x10 (vertex group)");
}

void Mesh_SetMaterial(mgMesh* mesh, mgMaterialBase* material) {
    (void)mesh;
    (void)material;
    MA_PENDING(0x00041330, "mgMesh slot +0x18 (SetMaterial)");
}

void Mesh_SetVertexShader(mgMesh* mesh, VertexShaderRef* shader) {
    (void)mesh;
    (void)shader;
    MA_PENDING(0x000415a0, "mgMesh slot +0x1c (SetVertexShader)");
}

void Mesh_GetVertexGroup(mgMesh* mesh, VertexGroup** out) {
    (void)mesh;
    (void)out;
    MA_PENDING(0x00041360, "mgMesh slot +0x20 (vertex group)");
}

void Mesh_GetMaterial(mgMesh* mesh, mgMaterialBase** out) {
    (void)mesh;
    (void)out;
    MA_PENDING(0x000413c0, "mgMesh slot +0x28 (GetMaterial)");
}

std::int32_t Mesh_VertexCount(mgMesh* mesh) {
    (void)mesh;
    MA_PENDING(0x00041450, "mgMesh slot +0x44 (vertex count)");
    return 0;
}

void Mesh_SetPrimitiveRange(mgMesh* mesh, std::uint32_t first, std::uint32_t count) {
    (void)mesh;
    (void)first;
    (void)count;
    MA_PENDING(0x00041460, "mgMesh slot +0x48 (primitive range)");
}

void Mesh_Release(mgMesh* mesh) {
    (void)mesh;
    MA_PENDING(0x0003c500, "mgMesh slot +0x74 (release)");
}

// --- E04: vertex groups ---------------------------------------------------------------------

void* VertexGroup_Lock(VertexGroup* vertices, std::uint32_t flags) {
    (void)vertices;
    (void)flags;
    MA_PENDING(0x000406e0, "VertexGroup slot +0x08 (Lock)");
    return nullptr;
}

void VertexGroup_Unlock(VertexGroup* vertices) {
    (void)vertices;
    MA_PENDING(0x000406e0, "VertexGroup slot +0x0c (Unlock)");
}

std::uint32_t VertexGroup_Fvf(VertexGroup* vertices) {
    (void)vertices;
    MA_PENDING(0x000406e0, "VertexGroup slot +0x10 (FVF)");
    return 0;
}

void VertexGroup_Release(VertexGroup* vertices) {
    (void)vertices;
    MA_PENDING(0x000406e0, "VertexGroup slot +0x24 (release)");
}

} // namespace ma::engine::mgfx::pendingE12
