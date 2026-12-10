#pragma once

// What unit E07 (the scene manager and the scene-node base) holds of other
// units' classes while they are ported in parallel or later
// (local/re/port/PLAN.md 4.7): forward declarations of the classes it keeps
// pointers to, and the plain data it keeps by value. Every call into these
// classes goes through engine/scene/E07Pending.h until their units land; the
// unit that ports a class replaces the declaration here with its header.
// (The volumes, the frustum test and the spatial databases are unit E18's,
// engine/spatial; the heaps unit E01's, engine/core/Memory.h.)

// The render-state override a node carries (render.md 7) is unit E03's
// MaterialRenderState; its constructor (MA 0x0003d530) and Merge (MA
// 0x0003d570) are E05's and still pending.
#include "engine/render/MaterialRenderState.h"

#include <cstdint>

namespace ma::engine {

// Unit E03 (renderer core) and E05 (its lights).
class mgD3DRenderer;
class D3DLight;        // the light object the renderer makes (renderer slot +0x98)
class mgD3DCamera;     // the camera a CameraNode keeps at +0x168 (vtable 0x2ea0e0)
class VertexShaderRef; // a vertex shader reference (mesh slots +0x1c/+0x2c)
class mgMaterialBase;  // the abstract material E05's mgMaterial derives from

// Unit E04 (meshes): what an Object3D draws.
class mgMesh;
class VertexData; // a mesh's vertices (mesh slot +0x20)
class IndexData;  // a mesh's indices (mesh slot +0x24)

// Unit E06 (the 2D layer).
class Sprite2DMgr;

// Unit E08 (scene rendering): the renderer of the views and the two scene
// query objects SceneMgr owns (+0x18 from MA 0x000516a0, +0x1c from MA
// 0x00051e00); engine/scene/SceneRenderer.h and SceneQueries.h.
class SceneRenderer;
class SceneCollisionQuery;
class SceneRayQuery;

// Unit E10 (scene node types and their shaders): engine/scene/AnimationMgr.h
// and SceneShaders.h.
class AnimationMgr;
class ShadowVolumeShader; // MA 0x000592b0, 0x28 bytes, the shadow volumes' extrusion
class LightmapPassShader; // MA 0x00058f40, 0x14 bytes, the roads' lightmap pass

} // namespace ma::engine
