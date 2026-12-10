// Unit E08's pending stubs (engine/scene/E08Pending.h). Calls through a
// vtable cite the implementation the game uses and say which slot.
#include "engine/scene/E08Pending.h"

#include "core/Pending.h"

namespace ma::engine::pending {

// --- E04: meshes ------------------------------------------------------------------------

void meshClone(mgMesh* mesh, mgMesh** out) {
    (void)mesh;
    *out = nullptr;
    MA_PENDING(0x00041260, "mgMesh slot 1 (Clone)");
}

void meshSetMaterial(mgMesh* mesh, mgMaterialBase* material) {
    (void)mesh;
    (void)material;
    MA_PENDING(0x00041330, "mgMesh slot 6 (SetMaterial)");
}

void meshSetVertexShader(mgMesh* mesh, VertexShaderRef* shader) {
    (void)mesh;
    (void)shader;
    MA_PENDING(0x000415a0, "mgMesh slot 7 (SetVertexShader)");
}

VertexData* meshVertexData(mgMesh* mesh) {
    (void)mesh;
    MA_PENDING(0x00041360, "mgMesh slot 8 (GetVertexData)");
    return nullptr;
}

IndexData* meshIndexData(mgMesh* mesh) {
    (void)mesh;
    MA_PENDING(0x00041390, "mgMesh slot 9 (GetIndexData)");
    return nullptr;
}

mgMaterialBase* meshMaterial(mgMesh* mesh) {
    (void)mesh;
    MA_PENDING(0x000413c0, "mgMesh slot 10 (GetMaterial)");
    return nullptr;
}

VertexShaderRef* meshVertexShader(mgMesh* mesh) {
    (void)mesh;
    MA_PENDING(0x00041500, "mgMesh slot 11 (GetVertexShader)");
    return nullptr;
}

void meshBounds(mgMesh* mesh, Vec3& min, Vec3& max) {
    (void)mesh;
    (void)min;
    (void)max;
    MA_PENDING(0x00041430, "mgMesh slot 16 (GetBounds)");
}

std::int32_t meshVertexCount(mgMesh* mesh) {
    (void)mesh;
    MA_PENDING(0x00041450, "mgMesh slot 17 (vertex count)");
    return 0;
}

std::int32_t meshIndexCount(mgMesh* mesh) {
    (void)mesh;
    MA_PENDING(0x000414a0, "mgMesh slot 21 (index count)");
    return 0;
}

std::int32_t meshPrimitiveCount(mgMesh* mesh) {
    (void)mesh;
    MA_PENDING(0x000416d0, "mgMesh slot 25 (primitive count)");
    return 0;
}

void meshAddRef(mgMesh* mesh) {
    (void)mesh;
    MA_PENDING(0x0003c4f0, "mgMesh slot 28 (AddRef)");
}

void meshRelease(mgMesh* mesh) {
    (void)mesh;
    MA_PENDING(0x0003c500, "mgMesh slot 29 (Release)");
}

bool meshCopiesOnClone(mgMesh* mesh) {
    (void)mesh;
    MA_PENDING(0x000411f0, "mgMesh slot 30 (copies on clone)");
    return false;
}

const std::byte* vertexDataLock(VertexData* data, std::uint32_t flags) {
    (void)data;
    (void)flags;
    MA_PENDING(0x000402a0, "VertexData slot 2 (Lock)");
    return nullptr;
}

void vertexDataUnlock(VertexData* data) {
    (void)data;
    MA_PENDING(0x000402d0, "VertexData slot 3 (Unlock)");
}

std::uint32_t vertexDataFvf(VertexData* data) {
    (void)data;
    MA_PENDING(0x00040770, "VertexData slot 4 (the FVF, the ICF getter MA 0x0002fbb0)");
    return 0;
}

std::int32_t vertexDataStride(VertexData* data) {
    (void)data;
    MA_PENDING(0x00040770, "VertexData slot 6 (the stride, the ICF getter MA 0x0006d530)");
    return 0;
}

void vertexDataRelease(VertexData* data) {
    (void)data;
    MA_PENDING(0x00040770, "VertexData slot 9 (Release)");
}

const std::uint16_t* indexDataLock(IndexData* data) {
    (void)data;
    MA_PENDING(0x00040c60, "IndexData slot 3 (Lock)");
    return nullptr;
}

void indexDataUnlock(IndexData* data) {
    (void)data;
    MA_PENDING(0x00040c80, "IndexData slot 4 (Unlock)");
}

void indexDataRelease(IndexData* data) {
    (void)data;
    MA_PENDING(0x00041060, "IndexData slot 7 (Release)");
}

// --- E05: materials ------------------------------------------------------------------------

void materialSetRenderState(mgMaterialBase* material, const MaterialRenderState& state) {
    (void)material;
    (void)state;
    MA_PENDING(0x0003c720, "mgMaterial slot 4 (SetRenderState)");
}

const MaterialRenderState* materialRenderState(mgMaterialBase* material) {
    (void)material;
    MA_PENDING(0x0003c550, "mgMaterial slot 5 (GetRenderState)");
    return nullptr;
}

void materialSetColor(mgMaterialBase* material, const std::uint8_t* bgra) {
    (void)material;
    (void)bgra;
    MA_PENDING(0x0003c5c0, "mgMaterial slot 6 (SetColor)");
}

std::int32_t materialRefCount(mgMaterialBase* material) {
    (void)material;
    MA_PENDING(0x0003c4e0, "mgMaterial slot 12 (the reference count)");
    return 0;
}

void materialAddRef(mgMaterialBase* material) {
    (void)material;
    MA_PENDING(0x0003c4f0, "mgMaterial slot 13 (AddRef)");
}

void materialRelease(mgMaterialBase* material) {
    (void)material;
    MA_PENDING(0x0003c500, "mgMaterial slot 14 (Release)");
}

void materialRenderStateReset(MaterialRenderState& state) {
    (void)state;
    MA_PENDING(0x0003d550, "MaterialRenderState reset");
}

// --- E06 and G01 ------------------------------------------------------------------------------

void sprite2DMgrDrawRect(void* batch, const std::int32_t (&rect)[4], const std::uint8_t* bgra,
                         mgMaterialBase* material) {
    (void)batch;
    (void)rect;
    (void)bgra;
    (void)material;
    MA_PENDING(0x00047a20, "Sprite2DMgr::DrawRect");
}

void* renderHelperGet() {
    MA_PENDING(0x00011900, "RenderHelper::Get");
    return nullptr;
}

void renderHelperDrawObb(void* helper, const Obb& box, const std::uint8_t* bgra) {
    (void)helper;
    (void)box;
    (void)bgra;
    MA_PENDING(0x0004a490, "RenderHelper box drawing");
}

void renderHelperDrawSphere(void* helper, const Vec3& center, float radius, std::int32_t segments,
                            const std::uint8_t* bgra) {
    (void)helper;
    (void)center;
    (void)radius;
    (void)segments;
    (void)bgra;
    MA_PENDING(0x0004aea0, "RenderHelper sphere drawing");
}

} // namespace ma::engine::pending
