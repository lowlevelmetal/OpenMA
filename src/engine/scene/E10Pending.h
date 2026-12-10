#pragma once

// Unit E10's calls into original functions other units port
// (local/re/port/PLAN.md 4.7). Each stub is named after its target, logs
// "pending: <address> <name>" once per call site (core/Pending.h) and returns
// a neutral value. The unit that ports a target replaces the stub's body (or
// its callers' calls) with the real call and deletes it; search for
// "MA_PENDING(0x<address>".
//
// Calls through other units' vtables cite the implementation the game uses
// and the slot. The stubs units E07 and E08 already have for the same
// targets (the light's Enable/SetColor/GetColor, MaterialRenderState's
// constructor and reset, the mesh's reference count, material and vertex
// shader, the sprite batch) are theirs (engine/scene/E07Pending.h,
// E08Pending.h) and are called from there.

#include "core/Math.h"
#include "engine/scene/SceneTypes.h"

#include <cstdint>
#include <string_view>

namespace ma {
class Transform;
}

namespace ma::engine {

class AnimationMgr;
class GrannyResource;
class IndexList;
class VertexGroup;
class mgTexture;

namespace pending {

// --- E04: vertex groups and index lists (renderer slots 11 and 12) -------------------------
// The vertex data's (vtable 0x2eaf9c) slot 2 Lock (MA 0x000402a0) with the
// flags given, slot 3 Unlock (MA 0x000402d0) and slot 9 Release (MA
// 0x0003c500); the index list's (vtable 0x2eb090) slot 7 Release (MA
// 0x0003c500). Lock gives null while pending.
float* vertexGroupLock(VertexGroup* vertices, std::uint32_t flags);
void vertexGroupUnlock(VertexGroup* vertices);
void vertexGroupRelease(VertexGroup* vertices);
void indexListRelease(IndexList* list);

// --- E05: the renderer's light objects ---------------------------------------------------------
// The directional light (vtable 0x2eaaa0), the point light (0x2eaad0) and the
// spot light (0x2eab08): slot 7 (+0x1c) the position (point MA 0x0003de30,
// spot MA 0x0003e220); slot 9 (+0x24) the direction from a Transform
// (directional MA 0x0003db90, spot MA 0x0003e250) or the point light's range
// (MA 0x0003de60); the point light's slot 12 (+0x30, MA 0x00196670) its
// range; the spot light's slots 13-18 (+0x34..+0x48, MA 0x0003e2a0,
// 0x0003df20, 0x0003e2c0, 0x0003df30, 0x0003e2e0, 0x0003df40) its range and
// inner and outer angles (radians), set and get. The getters give 0 while
// pending.
void lightSetPosition(D3DLight* light, const Vec3& position);
void lightSetDirection(D3DLight* light, const Transform& rotation);
void pointLightSetRange(D3DLight* light, float range);
float pointLightRange(D3DLight* light);
void spotLightSetRange(D3DLight* light, float range);
float spotLightRange(D3DLight* light);
void spotLightSetInnerAngle(D3DLight* light, float radians);
float spotLightInnerAngle(D3DLight* light);
void spotLightSetOuterAngle(D3DLight* light, float radians);
float spotLightOuterAngle(D3DLight* light);

// --- the engine's resource cache (vtable 0x31a834) ----------------------------------------
// MA 0x001ff670 ResourceCache::FindOrLoadByCrc (the plan gives it unit G27,
// a game unit, though the engine's caches all inherit it): the resource of
// `type` for the file's CRC, from the cache (`*cached` true) or made through
// the cache's slot 1 (load by name, MA 0x001ff5f0, which calls slot 4
// CreateResource and the resource's Load) and registered; AddRef'd either
// way. Null while pending.
GrannyResource* resourceCacheFindOrLoadByCrc(AnimationMgr* cache, std::string_view name, bool* cached,
                                             std::int32_t type);
// MA 0x001ff630 (the cache root's slot 3, a foundation function of the fmt
// module in the plan): the resource's CRC removed from the cache's map (MA
// 0x000275a0, vfs's). Called by the resource base's destructor.
void resourceCacheRemove(AnimationMgr* cache, GrannyResource* resource);

// --- E06: the 2D layer ---------------------------------------------------------------------
// MA 0x00048d00 (the sprite batch draws a texture's region `source` (u0, v0,
// u1, v1 in texels) into `rect` (left, top, width, height in pixels) in the
// colour B, G, R, A; the last argument is 1 at the camera overlay's call).
// False while pending.
bool spriteBatchDrawTexture(void* batch, mgTexture* texture, const std::int32_t (&source)[4],
                            const std::int32_t (&rect)[4], const std::uint8_t* bgra, bool flag);

} // namespace pending
} // namespace ma::engine
