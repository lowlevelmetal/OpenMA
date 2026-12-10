// Unit E13's pending stubs (engine/terrain/E13Pending.h). Calls through a
// vtable cite the implementation the game uses and say which slot.
#include "engine/terrain/E13Pending.h"

#include "core/Pending.h"

namespace ma::engine::e13pending {

// --- E04: vertex groups, index lists, meshes ----------------------------------------------
// The vertex group is the class of vtable 0x2eaf9c, the index list IndexData
// (vtable 0x2eb090), the mesh the indexed mesh family of vtable 0x2eb168.

void* vertexGroupLock(VertexGroup* vertices, std::uint32_t flags) {
    (void)vertices;
    (void)flags;
    MA_PENDING(0x000402a0, "VertexGroup::Lock (slot 2)");
    return nullptr;
}

void vertexGroupUnlock(VertexGroup* vertices) {
    (void)vertices;
    MA_PENDING(0x000402d0, "VertexGroup::Unlock (slot 3)");
}

std::uint32_t vertexGroupFvf(VertexGroup* vertices) {
    (void)vertices;
    MA_PENDING(0x0002fbb0, "VertexGroup slot 4 (the FVF flags, an ICF getter)");
    return 0;
}

std::int32_t vertexGroupSlot5(VertexGroup* vertices) {
    (void)vertices;
    MA_PENDING(0x000c6eb0, "VertexGroup slot 5 (an ICF getter)");
    return 0;
}

std::int32_t vertexGroupStride(VertexGroup* vertices) {
    (void)vertices;
    MA_PENDING(0x0006d530, "VertexGroup slot 6 (the stride, an ICF getter)");
    return 0;
}

std::int32_t vertexGroupRelease(VertexGroup* vertices) {
    (void)vertices;
    MA_PENDING(0x0003c500, "VertexGroup slot 9 (Release)");
    return 0;
}

void indexListSlot1(IndexList* indices) {
    (void)indices;
    MA_PENDING(0x0002fbd0, "IndexList slot 1 (an ICF getter)");
}

std::uint16_t* indexListLock(IndexList* indices) {
    (void)indices;
    MA_PENDING(0x00040c60, "IndexList::Lock (slot 3)");
    return nullptr;
}

void indexListUnlock(IndexList* indices) {
    (void)indices;
    MA_PENDING(0x00040c80, "IndexList::Unlock (slot 4)");
}

std::int32_t indexListRelease(IndexList* indices) {
    (void)indices;
    MA_PENDING(0x0003c500, "IndexList slot 7 (Release)");
    return 0;
}

void meshSetVertexShader(mgMesh* mesh, VertexShaderRef* shader) {
    (void)mesh;
    (void)shader;
    MA_PENDING(0x000415a0, "mgMesh::SetVertexShader (slot 7)");
}

VertexGroup* meshVertexGroup(mgMesh* mesh) {
    (void)mesh;
    MA_PENDING(0x00041360, "mgMesh slot 8 (its vertex group)");
    return nullptr;
}

IndexList* meshIndexList(mgMesh* mesh) {
    (void)mesh;
    MA_PENDING(0x00041390, "mgMesh slot 9 (its index list)");
    return nullptr;
}

void meshRelease(mgMesh* mesh) {
    (void)mesh;
    MA_PENDING(0x0003c500, "mgMesh slot 29 (Release)");
}

// --- E05: materials ------------------------------------------------------------------------

void renderStateSetDefaults(MaterialRenderState& state) {
    (void)state;
    MA_PENDING(0x0003d550, "MaterialRenderState defaults (0x117, 0x427)");
}

void detailMaterialSetParams(mgMaterialBase* material, const DetailMaterialParams& params) {
    (void)material;
    (void)params;
    MA_PENDING(0x00045020, "DetailMaterial slot 15 (its parameters)");
}

void detailBlendedMaterialSetParams(mgMaterialBase* material, const DetailBlendedMaterialParams& params) {
    (void)material;
    (void)params;
    MA_PENDING(0x000449c0, "DetailBlendedMaterial slot 15 (its parameters)");
}

// --- E10: light nodes -------------------------------------------------------------------

void lightNodeSetOn(SceneNode* light, bool on) {
    (void)light;
    (void)on;
    MA_PENDING(0x0005bea0, "LightNode::SetOn (slot 48)");
}

} // namespace ma::engine::e13pending
