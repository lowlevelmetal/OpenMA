// Unit E10's pending stubs (engine/scene/E10Pending.h). Calls through a
// vtable cite the implementation the game uses and say which slot.
#include "engine/scene/E10Pending.h"

#include "core/Pending.h"

namespace ma::engine::pending {

// --- E04 -------------------------------------------------------------------------------------

float* vertexGroupLock(VertexGroup* vertices, std::uint32_t flags) {
    (void)vertices;
    (void)flags;
    MA_PENDING(0x000402a0, "VertexData slot 2 (Lock)");
    return nullptr;
}

void vertexGroupUnlock(VertexGroup* vertices) {
    (void)vertices;
    MA_PENDING(0x000402d0, "VertexData slot 3 (Unlock)");
}

void vertexGroupRelease(VertexGroup* vertices) {
    (void)vertices;
    MA_PENDING(0x0003c500, "VertexData slot 9 (Release)");
}

void indexListRelease(IndexList* list) {
    (void)list;
    MA_PENDING(0x0003c500, "IndexData slot 7 (Release)");
}

// --- E05 -------------------------------------------------------------------------------------

void lightSetPosition(D3DLight* light, const Vec3& position) {
    (void)light;
    (void)position;
    MA_PENDING(0x0003de30, "point/spot light slot 7 (+0x1c, the position)");
}

void lightSetDirection(D3DLight* light, const Transform& rotation) {
    (void)light;
    (void)rotation;
    MA_PENDING(0x0003db90, "directional/spot light slot 9 (+0x24, the direction)");
}

void pointLightSetRange(D3DLight* light, float range) {
    (void)light;
    (void)range;
    MA_PENDING(0x0003de60, "point light slot 9 (+0x24, the range)");
}

float pointLightRange(D3DLight* light) {
    (void)light;
    MA_PENDING(0x00196670, "point light slot 12 (+0x30, the range)");
    return 0.0f;
}

void spotLightSetRange(D3DLight* light, float range) {
    (void)light;
    (void)range;
    MA_PENDING(0x0003e2a0, "spot light slot 13 (+0x34, the range)");
}

float spotLightRange(D3DLight* light) {
    (void)light;
    MA_PENDING(0x0003df20, "spot light slot 14 (+0x38, the range)");
    return 0.0f;
}

void spotLightSetInnerAngle(D3DLight* light, float radians) {
    (void)light;
    (void)radians;
    MA_PENDING(0x0003e2c0, "spot light slot 15 (+0x3c, the inner angle)");
}

float spotLightInnerAngle(D3DLight* light) {
    (void)light;
    MA_PENDING(0x0003df30, "spot light slot 16 (+0x40, the inner angle)");
    return 0.0f;
}

void spotLightSetOuterAngle(D3DLight* light, float radians) {
    (void)light;
    (void)radians;
    MA_PENDING(0x0003e2e0, "spot light slot 17 (+0x44, the outer angle)");
}

float spotLightOuterAngle(D3DLight* light) {
    (void)light;
    MA_PENDING(0x0003df40, "spot light slot 18 (+0x48, the outer angle)");
    return 0.0f;
}

// --- the resource cache ---------------------------------------------------------------------

GrannyResource* resourceCacheFindOrLoadByCrc(AnimationMgr* cache, std::string_view name, bool* cached,
                                             std::int32_t type) {
    (void)cache;
    (void)name;
    (void)type;
    if (cached != nullptr)
        *cached = false;
    MA_PENDING(0x001ff670, "ResourceCache::FindOrLoadByCrc");
    return nullptr;
}

void resourceCacheRemove(AnimationMgr* cache, GrannyResource* resource) {
    (void)cache;
    (void)resource;
    MA_PENDING(0x001ff630, "ResourceCache slot 3 (forget a resource)");
}

// --- E06 -------------------------------------------------------------------------------------

bool spriteBatchDrawTexture(void* batch, mgTexture* texture, const std::int32_t (&source)[4],
                            const std::int32_t (&rect)[4], const std::uint8_t* bgra, bool flag) {
    (void)batch;
    (void)texture;
    (void)source;
    (void)rect;
    (void)bgra;
    (void)flag;
    MA_PENDING(0x00048d00, "SpriteBatch (draw a texture region)");
    return false;
}

} // namespace ma::engine::pending
