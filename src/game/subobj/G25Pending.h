#pragma once

// Unit G25's calls into original functions other units port and that are not
// ported yet (local/re/port/PLAN.md 4.7). Each stub is named after its
// target, logs "pending: <address> <name>" once (core/Pending.h) and returns
// a neutral value its caller copes with. The unit that ports a target
// replaces the stub's callers with the real call and deletes the stub;
// search for "MA_PENDING(0x<address>".
//
// What the neutral values leave working: the tree-rustle modifier has no
// shader (its meshes keep theirs: a null shader is what the meshes are given
// on removal anyway), the terrain is at height 0 (what MATerrain::GetHeight
// answers without a terrain) and it never rains. The World, the game RNG,
// the ResourceCache, Object3D and the mgFX scene node (units G02, G27, E08,
// E12) are called directly.

#include "core/Math.h"
#include "core/X87.h"

namespace ma::engine {
class VertexShaderRef;
}

namespace ma::game::pendingG25 {

// --- G23: TreeRustleShader (vtable 0x311df8, 0x80 bytes) ---------------------------------
// MA 0x00194c80 TreeRustleShader::Create: a new shader (operator new from the
// "GraphRend\VertexShaders" heap, then its constructor). Neutral: none.
engine::VertexShaderRef* TreeRustleShader_Create();
// MA 0x00194e90 (unnamed): the wind origin, the node's world position (+0x44).
void TreeRustleShader_setOrigin(engine::VertexShaderRef* shader, const Vec3& position);
// MA 0x00194e30 (unnamed): the stiffness (+0x14..+0x1c take (1/2048) / it).
void TreeRustleShader_setStiffness(engine::VertexShaderRef* shader, float stiffness);
// MA 0x00194e50 (unnamed): the frequency (+0x24..+0x2c).
void TreeRustleShader_setFrequency(engine::VertexShaderRef* shader, float frequency);
// MA 0x00194e70 (unnamed): the sway per axis (+0x34..+0x3c).
void TreeRustleShader_setScale(engine::VertexShaderRef* shader, float x, float y, float z);
// MA 0x00194ef0 (unnamed): the ramp distance (+0x50..+0x5c take 1 / it).
void TreeRustleShader_setRampDistance(engine::VertexShaderRef* shader, float distance);
// MA 0x00194ed0 (unnamed): the minimum brightness, 0..255 (+0x70..+0x78).
void TreeRustleShader_setMinBrightness(engine::VertexShaderRef* shader, float brightness);
// MA 0x00194eb0 (unnamed): the maximum brightness, 0..255 (+0x60..+0x68).
void TreeRustleShader_setMaxBrightness(engine::VertexShaderRef* shader, float brightness);

// --- G17: MATerrain ----------------------------------------------------------------------
// MA 0x000de590 MATerrain::GetHeight(position): the terrain's height under
// the point, 0 without a terrain (0x387d38). Neutral: 0.
X87 MATerrain_GetHeight(const Vec3& position);

// --- G18: the weather globals ------------------------------------------------------------
// g_precipEnabled 0x387d0d (MA 0x000d4e60 MAEnvironment::SetPrecipEnabled).
bool MAEnvironment_precipEnabled();
// g_precipIntensity 0x387d10 (MA 0x000d4e30 MAEnvironment::SetPrecipIntensity).
float MAEnvironment_precipIntensity();

} // namespace ma::game::pendingG25
