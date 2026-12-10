// Unit E03's pending stubs (engine/render/E03Pending.h).
#include "engine/render/E03Pending.h"

#include "core/Pending.h"
#include "xgfx/XboxD3D.h"

namespace ma::engine::e03pending {

// --- E04: textures ------------------------------------------------------------------------

xgfx::Texture* textureD3D(mgTexture* texture) {
    (void)texture;
    MA_PENDING(0x0003e8a0, "mgD3DTexture::Create (+0x20, the D3D texture)");
    return nullptr;
}

std::uint32_t textureLevelBytes(mgTexture* texture, std::uint32_t level) {
    (void)texture;
    (void)level;
    MA_PENDING(0x0003ef10, "mgD3DTexture::GetLevelDesc");
    return 0;
}

TextureManager* textureManagerConstruct(xgfx::Device* device) {
    (void)device;
    MA_PENDING(0x0003b8b0, "TextureManager::TextureManager");
    return nullptr;
}

void textureManagerDestroy(TextureManager* textures) {
    (void)textures;
    MA_PENDING(0x0003b8b0, "TextureManager slot 0 (deleting destructor)");
}

bool textureManagerFind(TextureManager* textures, const char* name, mgTexture** out) {
    (void)textures;
    (void)name;
    (void)out;
    MA_PENDING(0x0003b0e0, "TextureManager::Find");
    return false;
}

bool textureManagerCreateTexture(TextureManager* textures, std::int32_t width, std::int32_t height,
                                 std::int32_t levels, std::int32_t format, std::int32_t usage,
                                 mgTexture** out) {
    (void)textures;
    (void)width;
    (void)height;
    (void)levels;
    (void)format;
    (void)usage;
    *out = nullptr;
    MA_PENDING(0x0003b300, "TextureManager::CreateTexture");
    return false;
}

bool textureManagerCreateRenderTarget(TextureManager* textures, std::int32_t size, bool alpha,
                                      std::int32_t a3, mgTexture** out) {
    (void)textures;
    (void)size;
    (void)alpha;
    (void)a3;
    (void)out;
    MA_PENDING(0x0003b3b0, "TextureManager::CreateRenderTarget");
    return false;
}

bool textureManagerDumpStats(TextureManager* textures, std::int32_t a1) {
    (void)textures;
    (void)a1;
    MA_PENDING(0x0003b420, "TextureManager::DumpStats");
    return false;
}

bool textureManagerBeforeReset(TextureManager* textures) {
    (void)textures;
    MA_PENDING(0x0003b210, "TextureManager (before the device reset)");
    return true;
}

// --- E04: meshes ---------------------------------------------------------------------------

MeshManager* meshManagerConstruct(xgfx::Device* device, MaterialManager* materials) {
    (void)device;
    (void)materials;
    MA_PENDING(0x00039e30, "MeshManager::MeshManager");
    return nullptr;
}

void meshManagerDestroy(MeshManager* meshes) {
    (void)meshes;
    MA_PENDING(0x00039e30, "MeshManager slot 0 (deleting destructor)");
}

bool meshManagerCreateMesh(MeshManager* meshes, const char* name, VertexGroup* vertices, IndexList* indices,
                           mgMaterialBase* material, mgMesh** out) {
    (void)meshes;
    (void)name;
    (void)vertices;
    (void)indices;
    (void)material;
    *out = nullptr;
    MA_PENDING(0x00039d10, "MeshManager::CreateMesh");
    return false;
}

bool meshManagerFind(MeshManager* meshes, const char* name, mgMesh** out) {
    (void)meshes;
    (void)name;
    (void)out;
    MA_PENDING(0x00039ce0, "MeshManager::Find");
    return false;
}

bool meshManagerClone(MeshManager* meshes, mgMesh* mesh, mgMesh** out) {
    (void)meshes;
    (void)mesh;
    (void)out;
    MA_PENDING(0x00039ca0, "MeshManager::Clone");
    return true;
}

bool meshManagerCreateVertexGroup(MeshManager* meshes, std::uint32_t fvf, std::int32_t count, std::int32_t a3,
                                  VertexGroup** out) {
    (void)meshes;
    (void)fvf;
    (void)count;
    (void)a3;
    *out = nullptr;
    MA_PENDING(0x000398f0, "MeshManager::CreateVertexGroup");
    return false;
}

bool meshManagerCreateIndexList(MeshManager* meshes, std::int32_t count, const std::uint16_t* indices,
                                IndexList** out) {
    (void)meshes;
    (void)count;
    (void)indices;
    *out = nullptr;
    MA_PENDING(0x00039a20, "IndexList::Create");
    return false;
}

bool meshSetVertexShader(mgMesh* mesh, VertexShaderRef* shader) {
    (void)mesh;
    (void)shader;
    MA_PENDING(0x000415a0, "mgMesh slot +0x1c (SetVertexShader)");
    return false;
}

bool meshGetMaterial(mgMesh* mesh, mgMaterialBase** out) {
    (void)mesh;
    *out = nullptr;
    MA_PENDING(0x000413c0, "mgMesh slot +0x28 (GetMaterial)");
    return false;
}

bool meshGetVertexShader(mgMesh* mesh, VertexShaderRef** out) {
    (void)mesh;
    *out = nullptr;
    MA_PENDING(0x00041500, "mgMesh slot +0x2c (GetVertexShader)");
    return false;
}

std::int32_t meshVertexCount(mgMesh* mesh) {
    (void)mesh;
    MA_PENDING(0x00041450, "mgMesh slot +0x44 (vertex count)");
    return 0;
}

std::int32_t meshPolygonCount(mgMesh* mesh) {
    (void)mesh;
    MA_PENDING(0x00041c40, "mgMesh slot +0x64 (polygon count; the indexed mesh's)");
    return 0;
}

void meshRelease(mgMesh* mesh) {
    (void)mesh;
    MA_PENDING(0x0003c500, "mgMesh slot +0x74 (release)");
}

bool meshBind(mgMesh* mesh, xgfx::Device* device) {
    (void)mesh;
    (void)device;
    MA_PENDING(0x00041520, "mgMesh slot +0x7c (Bind)");
    return false;
}

bool meshDraw(mgMesh* mesh, xgfx::Device* device) {
    (void)mesh;
    (void)device;
    MA_PENDING(0x00041e10, "mgMesh slot +0x80 (Draw; the indexed mesh's)");
    return false;
}

std::int32_t meshDrawParams(mgMesh* mesh) {
    (void)mesh;
    MA_PENDING(0x00105c20, "mgMesh slot +0x84 (draw parameters)");
    return 0;
}

void* vertexGroupLock(VertexGroup* vertices, std::uint32_t flags) {
    (void)vertices;
    (void)flags;
    MA_PENDING(0x000406e0, "VertexGroup slot +0x08 (Lock)");
    return nullptr;
}

void vertexGroupUnlock(VertexGroup* vertices) {
    (void)vertices;
    MA_PENDING(0x000406e0, "VertexGroup slot +0x0c (Unlock)");
}

void vertexGroupRelease(VertexGroup* vertices) {
    (void)vertices;
    MA_PENDING(0x000406e0, "VertexGroup slot +0x24 (release)");
}

void indexListRelease(IndexList* indices) {
    (void)indices;
    MA_PENDING(0x00039a20, "IndexList slot +0x1c (release)");
}

// --- G15 ---------------------------------------------------------------------------------

void materialSetFloatA0(mgMaterialBase* material, float value) {
    (void)material;
    (void)value;
    MA_PENDING(0x000e50f0, "material +0xa0 (mip LOD bias)");
}

// --- E04: vertex shaders ----------------------------------------------------------------

VertexShaderRef* fixedFunctionShaderCreate() {
    MA_PENDING(0x0003b9f0, "FixedFunctionShader::FixedFunctionShader");
    return nullptr;
}

// --- F:fmt -----------------------------------------------------------------------------------

bool saveBitmapBmp(const char* path, std::int32_t width, std::int32_t height, const void* bits,
                   std::int32_t pitch) {
    (void)path;
    (void)width;
    (void)height;
    (void)bits;
    (void)pitch;
    MA_PENDING(0x001fe2a0, "WinBMP::SaveBMP (fmt)");
    return false;
}

} // namespace ma::engine::e03pending
