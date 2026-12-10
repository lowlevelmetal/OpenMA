#pragma once

// Unit E13's calls into original functions other units port
// (local/re/port/PLAN.md 4.7). Each stub is named after its target, logs
// "pending: <address> <name>" once per call site (core/Pending.h) and returns
// a neutral value. The unit that ports a target replaces the stub's body (or
// its callers' calls) with the real call and deletes it; search for
// "MA_PENDING(0x<address>".
//
// Calls through other units' vtables cite the implementation the game uses
// and the slot. The renderer and its camera (unit E03), the scene node base
// and the scene manager (E07) and the spatial tests (E18) have landed and are
// called directly.

#include "engine/render/MaterialRenderState.h"

#include <cstdint>

namespace ma::engine {

class IndexList;
class SceneNode;
class VertexGroup;
class VertexShaderRef;
class mgMaterialBase;
class mgMesh;
class mgTexture;

namespace e13pending {

// --- E04: vertex groups, index lists, meshes ----------------------------------------------
// VertexGroup slots (the vertex buffer the renderer's slot 11 makes, MA
// 0x000398f0): +0x08 Lock(flags), +0x0c Unlock, +0x10 the engine FVF flags,
// +0x14 (its result is not used; the vertex count, probably), +0x18 the
// stride in bytes, +0x24 the release (the references left).
void* vertexGroupLock(VertexGroup* vertices, std::uint32_t flags);
void vertexGroupUnlock(VertexGroup* vertices);
std::uint32_t vertexGroupFvf(VertexGroup* vertices);
std::int32_t vertexGroupSlot5(VertexGroup* vertices);
std::int32_t vertexGroupStride(VertexGroup* vertices);
std::int32_t vertexGroupRelease(VertexGroup* vertices);
// IndexList slots (renderer slot 12, MA 0x00039a20 IndexList::Create): +0x04
// (called before a patch strip is written; its meaning is not known), +0x0c
// Lock, +0x10 Unlock, +0x1c the release (the references left).
void indexListSlot1(IndexList* indices);
std::uint16_t* indexListLock(IndexList* indices);
void indexListUnlock(IndexList* indices);
std::int32_t indexListRelease(IndexList* indices);
// mgMesh slots (vtable 0x2eb168): +0x1c MA 0x000415a0 SetVertexShader, +0x20
// its vertex group (with a new reference), +0x24 its index list (likewise),
// +0x74 the release (MA 0x0003c500).
void meshSetVertexShader(mgMesh* mesh, VertexShaderRef* shader);
VertexGroup* meshVertexGroup(mgMesh* mesh);
IndexList* meshIndexList(mgMesh* mesh);
void meshRelease(mgMesh* mesh);

// --- E05: materials ------------------------------------------------------------------------
// MA 0x0003d550 (unnamed): a material's render state set to the terrain's
// defaults: the mask gets 0x117, the bits become 0x427 (gouraud shading,
// normal blend, z writes, ...), alpha 0.5f and scale 1.0f.
void renderStateSetDefaults(MaterialRenderState& state);
// Slot 15 (+0x3c) of the DETAIL material (type 2) and the DETAIL_BLENDED
// material (type 3): their textures and parameters (render.md 7).
struct DetailMaterialParams {
    std::int32_t replace = 0;    // +0x00 1 unless the terrain modulates the detail
    mgTexture* base = nullptr;   // +0x04
    mgTexture* detail = nullptr; // +0x08
    float blend = 0.0f;          // +0x0c
};
struct DetailBlendedMaterialParams {
    mgTexture* base = nullptr;    // +0x00
    mgTexture* detail = nullptr;  // +0x04
    mgTexture* detail1 = nullptr; // +0x08
    float blend = 0.0f;           // +0x0c
    bool modulate = false;        // +0x10
};
void detailMaterialSetParams(mgMaterialBase* material, const DetailMaterialParams& params);
void detailBlendedMaterialSetParams(mgMaterialBase* material, const DetailBlendedMaterialParams& params);

// --- E10: light nodes -------------------------------------------------------------------
// LightNode slot 48 (+0xc0, MA 0x0005bea0 LightNode::SetOn): the shadow
// light TerrainSceneNode::Render switches off around the DETAIL_BLENDED draw.
void lightNodeSetOn(SceneNode* light, bool on);

} // namespace e13pending
} // namespace ma::engine
