// Unit E06's pending stubs (engine/sprite/E06Pending.h).
#include "engine/sprite/E06Pending.h"

#include "core/Pending.h"
#include "engine/render/MaterialRenderState.h"
#include "engine/sprite/Sprite2DMgr.h"

namespace ma::engine::e06pending {

// --- G01 ----------------------------------------------------------------------------------

Sprite2DMgr* spriteBatchGet() {
    MA_PENDING(0x000111d0, "SpriteBatch::Get");
    return Sprite2DMgr::current();
}

// --- E04: the sprite layers' internals ------------------------------------------------------

void layerFill(Sprite2DLayer& layer) {
    (void)layer;
    MA_PENDING(0x00047690, "Sprite2DLayer (fill)");
}

mgMesh* layerAcquire(Sprite2DLayer& layer) {
    (void)layer;
    MA_PENDING(0x000476e0, "Sprite2DLayer (acquire)");
    return nullptr;
}

void layerReleaseAll(Sprite2DLayer& layer) {
    // The flush (MA 0x00047890) is this unit's; the release of the free
    // meshes is E04's.
    layer.flush();
    MA_PENDING(0x00047970, "Sprite2DLayer (release all)");
}

mgMesh* makeLineMesh(Sprite2DMgr& manager) {
    (void)manager;
    MA_PENDING(0x00047180, "Sprite2DMgr line mesh");
    return nullptr;
}

mgMesh* makeLayer0Mesh() {
    MA_PENDING(0x00047470, "Sprite2DMgr layer 0 mesh");
    return nullptr;
}

mgMesh* makeLayer1Mesh() {
    MA_PENDING(0x00047480, "Sprite2DMgr layer 1 mesh");
    return nullptr;
}

mgMesh* makeLayer2Mesh() {
    MA_PENDING(0x00047490, "Sprite2DMgr layer 2 mesh");
    return nullptr;
}

mgMesh* makeLayer3Mesh() {
    MA_PENDING(0x000474a0, "Sprite2DMgr layer 3 mesh");
    return nullptr;
}

void rotatedRectCorners(const std::int32_t* rect, float angle, float* topRight, float* topLeft,
                        float* bottomRight, float* bottomLeft) {
    (void)angle;
    MA_PENDING(0x00046f60, "rotated rectangle corners");
    const auto x0 = static_cast<float>(rect[0]);
    const auto y0 = static_cast<float>(rect[1]);
    const auto x1 = static_cast<float>(rect[0] + rect[2]);
    const auto y1 = static_cast<float>(rect[1] + rect[3]);
    topRight[0] = x1, topRight[1] = y0, topRight[2] = 0.0f;
    topLeft[0] = x0, topLeft[1] = y0, topLeft[2] = 0.0f;
    bottomRight[0] = x1, bottomRight[1] = y1, bottomRight[2] = 0.0f;
    bottomLeft[0] = x0, bottomLeft[1] = y1, bottomLeft[2] = 0.0f;
}

// --- E04: mesh and vertex-group slots ---------------------------------------------------------

bool meshSetVertexGroup(mgMesh* mesh, VertexGroup* vertices) {
    (void)mesh;
    (void)vertices;
    MA_PENDING(0x000412b0, "mgMesh slot +0x10 (SetVertexGroup)");
    return false;
}

bool meshSetMaterial(mgMesh* mesh, mgMaterialBase* material) {
    (void)mesh;
    (void)material;
    MA_PENDING(0x00041330, "mgMesh slot +0x18 (SetMaterial)");
    return false;
}

bool meshGetVertexGroup(mgMesh* mesh, VertexGroup** out) {
    (void)mesh;
    *out = nullptr;
    MA_PENDING(0x00041360, "mgMesh slot +0x20 (GetVertexGroup)");
    return false;
}

bool meshGetMaterial(mgMesh* mesh, mgMaterialBase** out) {
    (void)mesh;
    *out = nullptr;
    MA_PENDING(0x000413c0, "mgMesh slot +0x28 (GetMaterial)");
    return false;
}

bool meshSetVertexRange(mgMesh* mesh, std::int32_t first, std::int32_t count) {
    (void)mesh;
    (void)first;
    (void)count;
    MA_PENDING(0x00041460, "mgMesh slot +0x48 (vertex range)");
    return false;
}

bool meshSetPrimitiveRange(mgMesh* mesh, std::int32_t first, std::int32_t count) {
    (void)mesh;
    (void)first;
    (void)count;
    MA_PENDING(0x000414b0, "mgMesh slot +0x58 (primitive range)");
    return false;
}

void meshRelease(mgMesh* mesh) {
    (void)mesh;
    MA_PENDING(0x0003c500, "mgMesh slot +0x74 (release)");
}

void* vertexGroupLock(VertexGroup* vertices, std::uint32_t flags) {
    (void)vertices;
    (void)flags;
    MA_PENDING(0x000402a0, "VertexGroup::Lock");
    return nullptr;
}

void vertexGroupUnlock(VertexGroup* vertices) {
    (void)vertices;
    MA_PENDING(0x000402d0, "VertexGroup::Unlock");
}

std::int32_t vertexGroupCount(VertexGroup* vertices) {
    (void)vertices;
    MA_PENDING(0x000c6eb0, "VertexGroup slot +0x14 (vertex count)");
    return 0;
}

void vertexGroupRelease(VertexGroup* vertices) {
    (void)vertices;
    MA_PENDING(0x0003c500, "VertexGroup slot +0x24 (release)");
}

bool meshGetIndexList(mgMesh* mesh, IndexList** out) {
    (void)mesh;
    *out = nullptr;
    MA_PENDING(0x00041390, "mgMesh slot +0x24 (GetIndexList)");
    return false;
}

std::uint16_t* indexListLock(IndexList* indices) {
    (void)indices;
    MA_PENDING(0x00040c60, "IndexList::Lock");
    return nullptr;
}

void indexListUnlock(IndexList* indices) {
    (void)indices;
    MA_PENDING(0x00040c80, "IndexList::Unlock");
}

void indexListRelease(IndexList* indices) {
    (void)indices;
    MA_PENDING(0x0003c500, "IndexList slot +0x1c (release)");
}

// --- E04: the mesh manager --------------------------------------------------------------------

bool meshManagerCreateMesh(std::int32_t type, VertexGroup* vertices, IndexList* indices,
                           mgMaterialBase* material, mgMesh** out) {
    (void)type;
    (void)vertices;
    (void)indices;
    (void)material;
    *out = nullptr;
    MA_PENDING(0x00039d10, "MeshManager::CreateMesh (by type)");
    return false;
}

bool meshManagerCreateVertexGroupFrom(std::uint32_t fvf, std::int32_t count, const void* data,
                                      VertexGroup** out) {
    (void)fvf;
    (void)count;
    (void)data;
    *out = nullptr;
    MA_PENDING(0x000398f0, "MeshManager::CreateVertexGroup (with data)");
    return false;
}

// --- E05 ----------------------------------------------------------------------------------------

void materialRenderStateConstruct(MaterialRenderState& state) {
    state = MaterialRenderState{};
    MA_PENDING(0x0003d530, "MaterialRenderState::MaterialRenderState");
}

void materialRenderStateReset(MaterialRenderState& state) {
    state = MaterialRenderState{};
    MA_PENDING(0x0003d550, "MaterialRenderState reset");
}

// --- core -----------------------------------------------------------------------------------------

void obbCorners(const Obb& box, Vec3 (&corners)[8]) {
    MA_PENDING(0x001f71e0, "OBB corner points (core)");
    for (Vec3& c : corners)
        c = box.center;
}

} // namespace ma::engine::e06pending
