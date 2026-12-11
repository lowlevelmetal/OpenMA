#include "engine/scene/Object3D.h"

#include "core/StringUtil.h"
#include "engine/core/FrameHashTable.h"
#include "engine/core/Memory.h"
#include "engine/render/IndexData.h"
#include "engine/render/VertexData.h"
#include "engine/render/VertexShaderRef.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgMaterialBase.h"
#include "engine/render/mgMesh.h"
#include "engine/scene/SceneQuery.h"
#include "engine/scene/SceneShaders.h"
#include "engine/spatial/BoundingVolume.h"
#include "engine/spatial/Intersect.h"
#include "fmt/IniFile.h"
#include "vfs/FileManager.h"

#include <algorithm>
#include <string>

namespace ma::engine {

using namespace node_flags;

namespace {

// The resources every Object3D shares, made by the first one and released
// with the last (MA 0x003683cc, 0x003683d0, 0x003683d4, 0x003683d8).
ShadowVolumeShader* g_shadowVolumeShader = nullptr;  // 0x3683cc
LightmapPassShader* g_lightmapPassShader = nullptr;  // 0x3683d0
mgMaterialBase* g_projectedShadowMaterial = nullptr; // 0x3683d4
mgMaterialBase* g_shadowVolumeMaterial = nullptr;    // 0x3683d8

// The opacities of the shadow shader (MA 0x3dcccccd, 0x3f000000 pushed as
// immediates).
constexpr float kVisibleVolumeAlpha = 0.1f;
constexpr float kVolumeAlpha = 0.5f;
// MA 0x002ebfac: the radii above the node's centre the volume starts from.
constexpr float kExtrusionRadii = 1.5f;
// MA 0x002e9e64
constexpr float kHalf = 0.5f;
// MA 0x002ea0d0: a mesh box whose squared diagonal is below this is empty.
constexpr float kEmptyBoxSq = kNormalizeEpsilon;

// A blend mode of a render state that makes an item transparent: the
// override's blend bit (mask bit 1) with the mode (bits 2-4) 2 alpha, 3
// additive or 4 subtractive (render.md 7).
bool blendsTransparent(const MaterialRenderState& state) {
    if ((state.mask & 0x2u) == 0)
        return false;
    const std::uint32_t mode = (state.bits >> 2) & 7u;
    return mode == 3 || mode == 4 || mode == 2;
}

// The release of a shared material: the reference count read first, then
// Release; the last reference clears the pointer.
void releaseShared(mgMaterialBase*& material) {
    if (material == nullptr) // OpenMA: while E05 is pending none is made
        return;
    const std::int32_t references = material->refCount(); // slot 12
    material->release();                                  // slot 14
    if (references == 1)
        material = nullptr;
}

template <typename Shader>
void releaseShared(Shader*& shader) {
    if (shader == nullptr)
        return;
    const std::int32_t references = shader->refCount(); // slot 1
    shader->release();                                  // slot 3
    if (references == 1)
        shader = nullptr;
}

} // namespace

// MA 0x00054eb0 Object3D::Object3D
Object3D::Object3D(mgD3DRenderer* renderer) : m_renderer(renderer) {
    m_type = static_cast<std::int32_t>(SceneNodeType::Object3D);
    if (g_projectedShadowMaterial == nullptr)
        g_projectedShadowMaterial = createProjectedShadowMaterial();
    else
        g_projectedShadowMaterial->addRef(); // slot 13
    if (g_shadowVolumeMaterial == nullptr)
        g_shadowVolumeMaterial = createShadowVolumeMaterial();
    else
        g_shadowVolumeMaterial->addRef();
    if (g_shadowVolumeShader == nullptr) {
        vertexShaderHeap(); // MA 0x00367638 "GraphRend\\VertexShaders", made on first use
        g_shadowVolumeShader = new ShadowVolumeShader(3); // MA 0x000592b0 in a 0x28-byte block
    }
    // AddRef'd whether it was just made or not (a made shadow shader starts at
    // 0 references, the lightmap-pass shader at 1).
    g_shadowVolumeShader->addRef(); // slot 2
    if (g_lightmapPassShader == nullptr) {
        vertexShaderHeap(); // MA 0x00367638 "GraphRend\\VertexShaders", made on first use
        g_lightmapPassShader = new LightmapPassShader(); // MA 0x00058f40 in a 0x14-byte block
    }
    g_lightmapPassShader->addRef();
}

// MA 0x000550b0 Object3D::~Object3D
Object3D::~Object3D() {
    for (mgMesh* m : m_meshes)
        if (m != nullptr) // OpenMA: a failed copy leaves a null mesh
            m->release(); // slot 29
    m_meshes.clear();
    if (m_shadowMesh != nullptr)
        m_shadowMesh->release(); // slot 29
    releaseShared(g_projectedShadowMaterial);
    releaseShared(g_shadowVolumeMaterial);
    releaseShared(g_shadowVolumeShader);
    releaseShared(g_lightmapPassShader);
}

VertexShaderRef* Object3D::shadowVolumeShader() {
    return g_shadowVolumeShader;
}

VertexShaderRef* Object3D::lightmapPassShader() {
    return g_lightmapPassShader;
}

mgMaterialBase* Object3D::projectedShadowMaterial() {
    return g_projectedShadowMaterial;
}

mgMaterialBase* Object3D::shadowVolumeMaterial() {
    return g_shadowVolumeMaterial;
}

// OpenMA (see the header): as an Object3D's own release of the shader.
void Object3D::releaseSharedResources() {
    releaseShared(g_lightmapPassShader);
}

// OpenMA (see the header).
void Object3D::forgetSharedResources() {
    g_shadowVolumeShader = nullptr;
    g_lightmapPassShader = nullptr;
    g_projectedShadowMaterial = nullptr;
    g_shadowVolumeMaterial = nullptr;
}

// MA 0x00053e70: a SOLID material (type 0) whose render state overrides
// (mask | 0x21) with bit 0 and bit 9 set and bit 1 cleared.
mgMaterialBase* Object3D::createProjectedShadowMaterial() const {
    mgMaterialBase* material = nullptr;
    if (m_renderer != nullptr) // OpenMA: a scene without a renderer (SceneMgr's null check)
        m_renderer->createMaterial(0, &material); // renderer slot +0x34
    MaterialRenderState state;
    state.construct();   // MA 0x0003d530
    state.setDefaults(); // MA 0x0003d550
    state.mask |= 0x1u | 0x20u;
    state.bits = (state.bits & ~0x2u) | 0x1u | 0x200u;
    if (material != nullptr)             // OpenMA: none before the renderer's Init
        material->setRenderState(state); // material slot 4
    return material;
}

// MA 0x00054530: a SOLID material whose own render state gains (mask |
// 0x113) bits 0, 2, 8 and 10 with bits 1, 3 and 4 cleared, coloured
// (1, 1, 1, 0x80).
mgMaterialBase* Object3D::createShadowVolumeMaterial() const {
    mgMaterialBase* material = nullptr;
    if (m_renderer != nullptr) // OpenMA: a scene without a renderer
        m_renderer->createMaterial(0, &material);
    MaterialRenderState state;
    if (material != nullptr)              // OpenMA: none before the renderer's Init
        state = *material->renderState(); // slot 5
    state.bits = (state.bits & ~0x18u) | 0x4u | 0x400u;
    state.mask |= 0x2u | 0x100u | 0x1u | 0x10u;
    state.bits = (state.bits & ~0x2u) | 0x1u | 0x100u;
    const std::uint8_t color[4] = {0x01, 0x01, 0x01, 0x80};
    if (material != nullptr) {
        material->setRenderState(state); // slot 4
        material->setDiffuse(color);     // slot 6
    }
    return material;
}

// --- SceneNode slots ------------------------------------------------------------------------

// MA 0x00055270 Object3D::Clone (in the "SceneMgr\SceneNode" heap, SceneNode::operator new)
SceneNode* Object3D::clone() {
    auto* copy = new Object3D(m_renderer);
    copy->copyFrom(*this); // slot 9; its result is not checked
    return copy;
}

// MA 0x00055340 Object3D::CopyFrom: the node's copy, the renderer, the
// meshes appended (a mesh that copies on clone is cloned, the others shared
// and AddRef'd), the shadow mesh shared, the shadow type through the slots.
bool Object3D::copyFrom(const SceneNode& other) {
    SceneNode::copyFrom(other);
    const auto& source = static_cast<const Object3D&>(other);
    m_renderer = source.m_renderer;
    m_files = source.m_files; // OpenMA
    for (mgMesh* m : source.m_meshes) {
        if (m == nullptr || !m->isUnique()) { // slot 30 (OpenMA: a null mesh is shared as it is)
            m_meshes.push_back(m);
            if (m != nullptr)
                m->addRef(); // slot 28
        } else {
            mgMesh* copy = nullptr;
            m->clone(&copy); // slot 1
            m_meshes.push_back(copy);
        }
    }
    m_shadowMesh = source.m_shadowMesh;
    if (m_shadowMesh != nullptr)
        m_shadowMesh->addRef();                                // slot 28
    setShadowType(const_cast<Object3D&>(source).shadowType()); // slots 27 and 28
    return true;
}

// MA 0x0020e410 (an /OPT:ICF GetInterface shared with mgFX::SceneNode and
// others): id 1 gives the render item (+0x160).
bool Object3D::getInterface(std::int32_t id, void** out) {
    if (id != 1)
        return false;
    *out = static_cast<RenderItem*>(this);
    return true;
}

// MA 0x00054ca0 Object3D::ClearBoundingVolume (SceneNode's clears bit 11, so
// the box is always made)
void Object3D::clearBoundingVolume() {
    SceneNode::clearBoundingVolume();
    if ((m_flags & kVolumeSet) == 0)
        setVolumeFromMeshes();
}

// MA 0x00053e20 Object3D::SetShadowType
bool Object3D::setShadowType(std::int32_t type) {
    m_shadowType = type;
    return SceneNode::setShadowType(type);
}

// MA 0x00053e00 Object3D::LoadExtra
bool Object3D::loadExtra(fmt::IniFile& ini, float version) {
    (void)version;
    return loadMeshes(ini); // slot 47
}

// MA 0x00054ce0 Object3D::PostLoad
bool Object3D::postLoad() {
    if ((m_flags & kNoVolume) != 0 && (m_flags & kVolumeSet) == 0)
        setVolumeFromMeshes();
    return true;
}

// MA 0x00054ba0 (named Object3D::QueryType3): MA 0x0004cde0 and MA
// 0x0004ce40 without filling the result, then the meshes.
bool Object3D::queryType3(const SceneQuery& query, SceneQueryResult& result, bool* descend) {
    const bool inside = testQuerySphere(query, false, &result);
    *descend = inside;
    if (inside && testQueryVolume(query, false, &result))
        return intersectMeshes(query, result);
    return false;
}

// MA 0x000554d0 Object3D::LoadMeshes. A missing count or mesh line is
// reported (MA 0x00011a10, compiled out) and fails; a mesh the renderer does
// not find, or that does not add, ends the loop with failure. Either way a
// node left with exactly one mesh of 4 vertices is marked a quad.
bool Object3D::loadMeshes(fmt::IniFile& ini) {
    std::int32_t count = 0;
    bool loaded = true;
    if (ini.scan("num_meshes", " %i", &count) == 0) {
        loaded = false;
    } else {
        for (std::int32_t i = 0; i < count; ++i) {
            const std::optional<std::string_view> line = ini.nextKey("mesh");
            if (!line) {
                loaded = false;
                break;
            }
            std::string name;
            fmt::scan(*line, " \"%[^\"]", &name);
            mgMesh* m = nullptr;
            // OpenMA: a scene without a renderer finds no mesh.
            if (m_renderer == nullptr || !m_renderer->findMesh(name.c_str(), &m) || !addMesh(m, true)) {
                loaded = false;
                break;
            }
            FrameHashTable::get();
            // MA 0x002ec0a0: "shadow/" then the mesh's name.
            const std::string shadowName = "shadow/" + name;
            mgMesh* shadow = nullptr;
            if (m_files != nullptr && m_files->exists(shadowName)) { // MA 0x00024920 File::Exists
                FrameHashTable::get();
                const bool found = m_renderer->findMesh(shadowName.c_str(), &shadow);
                FrameHashTable::get();
                if (found) {
                    m_shadowMesh = shadow;
                    shadow->setMaterial(g_shadowVolumeMaterial);   // slot 6
                    shadow->setVertexShader(g_shadowVolumeShader); // slot 7
                    m_shadowType = kShadowVolume;
                }
            }
            m->release(); // slot 29: the renderer's reference
            FrameHashTable::get();
        }
    }
    if (m_meshes.size() == 1 && m_meshes.front()->vertexCount() == 4) // slot 17
        m_isQuad = true;
    return loaded;
}

// --- render item slots ---------------------------------------------------------------------

// MA 0x00053ed0 Object3D::Render
bool Object3D::render() {
    // OpenMA (frame rate): the blended world matrix (the current one at alpha 1).
    m_renderer->setWorldMatrix(RenderItem::drawnWorld(*this)); // renderer slot +0x74
    for (mgMesh* m : m_meshes)
        m_renderer->drawMeshWithParams(m, m_accumRenderState); // renderer slot +0x7c
    return true;
}

// MA 0x00054070 Object3D::RenderShadowVolume: only a visible shadow caster
// that is not a quad; a transparent one only when asked. The visible
// volumes (debug mode 4) are drawn with the node's render state at opacity
// 0.1; the others plainly at 0.5, with the node's own render state forced to
// the mode-1 field (bits 5-6) for the draw.
bool Object3D::renderShadowVolume(const Vec3& lightDir, bool transparent, bool visible) {
    if (m_shadowMesh == nullptr)
        return false;
    if ((m_flags & kVisible) == 0 || (m_flags & kCastsShadow) == 0 || m_isQuad)
        return true;
    if (!transparent && !visible && isTransparent())
        return true;
    g_shadowVolumeShader->setLightDirection(lightDir); // MA 0x000593f0
    setShadowExtrusion(lightDir);
    g_shadowVolumeShader->setRadius(worldSphere().radius); // +0xe4, MA 0x00027ba0
    m_renderer->setWorldMatrix(RenderItem::drawnWorld(*this));
    if (visible) {
        g_shadowVolumeShader->setAlpha(kVisibleVolumeAlpha); // MA 0x0021b0c0
        m_renderer->drawMeshWithParams(m_shadowMesh, m_accumRenderState);
        return true;
    }
    const std::uint32_t field = (m_renderState.bits >> 5) & 3u;
    if (field != 1) {
        m_renderState.bits = (m_renderState.bits & ~0x40u) | 0x20u;
        m_renderState.mask |= 0x4u;
    }
    g_shadowVolumeShader->setAlpha(kVolumeAlpha);
    m_renderer->drawMesh(m_shadowMesh); // renderer slot +0x80
    if (field != 1) {
        m_renderState.bits ^= ((field << 5) ^ m_renderState.bits) & 0x60u;
        m_renderState.mask |= 0x4u;
    }
    return true;
}

// MA 0x00054000 (named Object3D::ShadowVolumeSide). The light's -y is
// stored as a float; the quotient is unrounded until the store.
void Object3D::setShadowExtrusion(const Vec3& lightDir) const {
    const float down = -lightDir.y;
    // OpenMA (frame rate): the drawn position (MA 0x0004c900 at alpha 1).
    const Vec3 position = RenderItem::drawnWorld(*this).row(3);
    const X87 length =
        (static_cast<X87>(position.y) + static_cast<X87>(worldSphere().radius) * kExtrusionRadii) / down;
    const float extrusion = length > 0.0 ? static_cast<float>(length) : 0.0f;
    g_shadowVolumeShader->setExtrusion(extrusion); // MA 0x00070b40
}

// MA 0x000541c0 Object3D::RenderProjectedShadow: each mesh drawn with the
// projected-shadow material through world x projection.
bool Object3D::renderProjectedShadow(const Mat44& projection) {
    if ((m_flags & kVisible) == 0 || (m_flags & kCastsShadow) == 0 || m_isQuad || isTransparent())
        return true;
    // MA 0x001f6830 Matrix4::operator* (world first)
    m_renderer->setWorldMatrix(RenderItem::drawnWorld(*this) * projection);
    for (mgMesh* m : m_meshes) {
        mgMaterialBase* saved = nullptr;
        m->material(&saved);                       // slot 10
        m->setMaterial(g_projectedShadowMaterial); // slot 6
        m_renderer->drawMesh(m);
        m->setMaterial(saved); // slot 6
        if (saved != nullptr)
            saved->release(); // slot 14
    }
    return true;
}

// MA 0x00053f10 Object3D::RenderLightmapPass and its loop MA 0x00053f40:
// each mesh drawn again with the renderer's helper material and the
// lightmap-pass shader set up for the mesh's vertex format, then given its
// material and shader back.
bool Object3D::renderLightmapPass() {
    m_renderer->setWorldMatrix(RenderItem::drawnWorld(*this));
    for (mgMesh* m : m_meshes) {
        mgMaterialBase* savedMaterial = nullptr;
        m->material(&savedMaterial); // slot 10
        VertexShaderRef* savedShader = nullptr;
        m->vertexShader(&savedShader);                          // slot 11
        mgMaterialBase* helper = m_renderer->overlayMaterial(); // renderer slot +0xb8
        m->setMaterial(helper);                                 // slot 6
        VertexGroup* data = nullptr;
        m->vertexData(&data); // slot 8
        // MA 0x00058fb0. OpenMA: the original reads a missing group's FVF
        // unchecked.
        g_lightmapPassShader->setFvf(data != nullptr ? data->fvf() : 0); // slot 4
        if (data != nullptr)
            data->release();                      // slot 9
        m->setVertexShader(g_lightmapPassShader); // slot 7
        m_renderer->drawMeshWithParams(m, m_accumRenderState);
        m->setMaterial(savedMaterial);   // slot 6
        m->setVertexShader(savedShader); // slot 7
        // The original releases the saved material without a check.
        if (savedMaterial != nullptr)
            savedMaterial->release();
        if (savedShader != nullptr)
            savedShader->release(); // slot 3
        if (helper != nullptr)
            helper->release();
    }
    return true;
}

// MA 0x00054280 Object3D::IsTransparent: the node's accumulated override,
// else the first mesh's material.
bool Object3D::isTransparent() {
    if (blendsTransparent(m_accumRenderState))
        return true;
    if (m_meshes.empty())
        return false;
    mgMaterialBase* material = nullptr;
    if (m_meshes.front() != nullptr)           // OpenMA: a failed copy leaves a null mesh
        m_meshes.front()->material(&material); // slot 10
    // Slot 5. OpenMA: the mesh may have no material.
    const MaterialRenderState* state = material != nullptr ? material->renderState() : nullptr;
    const bool transparent = state != nullptr && blendsTransparent(*state);
    if (material != nullptr)
        material->release();
    return transparent;
}

// --- meshes and bounds ----------------------------------------------------------------------

// MA 0x00054310 Object3D::GetMesh
mgMesh* Object3D::mesh(std::uint32_t index) const {
    if (index >= m_meshes.size())
        return nullptr;
    mgMesh* m = m_meshes[index];
    if (m != nullptr) // OpenMA: a failed copy leaves a null mesh
        m->addRef();  // slot 28
    return m;
}

void Object3D::setVolumeFromMeshes() {
    setBoundingVolume(computeBoundsFromMeshes(), false); // MA 0x0004cd30 SceneNode::SetBoundingVolume
    m_flags &= ~kVolumeSet;
}

// MA 0x00055450 Object3D::AddMesh
bool Object3D::addMesh(mgMesh* m, bool updateBounds) {
    m_meshes.push_back(m);
    m->addRef(); // slot 28
    if (updateBounds && (m_flags & kVolumeSet) == 0)
        setVolumeFromMeshes();
    return true;
}

// MA 0x00054bf0 (unnamed)
bool Object3D::removeMesh(mgMesh* m, bool updateBounds) {
    const auto it = std::find(m_meshes.begin(), m_meshes.end(), m);
    if (it == m_meshes.end())
        return false;
    m_meshes.erase(it);
    if (m != nullptr)
        m->release(); // slot 29
    if (updateBounds && (m_flags & kVolumeSet) == 0)
        setVolumeFromMeshes();
    return true;
}

// MA 0x000548d0 Object3D::ComputeBoundsFromMeshes. The running box starts
// as zero and takes the first mesh's box; each corner then takes the mesh's
// value unless it is already beyond it (a NaN takes it). The centre's x and
// z are sums rounded before the halving (z stored, x spilled), y is not; the
// half extents subtract the rounded centre, y the unrounded one.
std::unique_ptr<BoundingVolume> Object3D::computeBoundsFromMeshes() const {
    Vec3 min;
    Vec3 max;
    for (std::size_t i = 0; i < m_meshes.size(); ++i) {
        Vec3 meshMin;
        Vec3 meshMax;
        if (m_meshes[i] != nullptr)
            m_meshes[i]->bounds(&meshMin, &meshMax); // slot 16
        if (i == 0) {
            min = meshMin;
            max = meshMax;
        }
        for (int a = 0; a < 3; ++a) {
            if (!(min[a] < meshMin[a]))
                min[a] = meshMin[a];
        }
        for (int a = 0; a < 3; ++a) {
            if (!(max[a] > meshMax[a]))
                max[a] = meshMax[a];
        }
    }
    const X87 sumZ = static_cast<X87>(max.z) + min.z;
    const X87 sumY = static_cast<X87>(max.y) + min.y;
    const float sumX = static_cast<float>(static_cast<X87>(max.x) + min.x);
    const float centerZ = static_cast<float>(sumZ * kHalf);
    const X87 centerY = sumY * kHalf;
    const float centerX = static_cast<float>(static_cast<X87>(sumX) * kHalf);
    const float extentZ = static_cast<float>(static_cast<X87>(max.z) - centerZ);
    const float extentY = static_cast<float>(static_cast<X87>(max.y) - centerY);
    const float extentX = static_cast<float>(static_cast<X87>(max.x) - centerX);
    Obb box;
    box.set({centerX, static_cast<float>(centerY), centerZ}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f},
            {0.0f, 0.0f, 1.0f}, extentX, extentY, extentZ); // MA 0x001f74e0 OBB::Set
    // MA 0x001fb320 OBBVolume::OBBVolume in a 0x94-byte block of "Math\Volume"
    return std::make_unique<OBBVolume>(box);
}

// --- mesh queries -------------------------------------------------------------------------

// MA 0x00054350
bool Object3D::intersectMesh(const SceneQuery& query, mgMesh* m, SceneQueryResult& result) {
    Vec3 low;
    Vec3 high;
    m->bounds(&low, &high); // slot 16
    const X87 dx = static_cast<X87>(high.x) - low.x;
    const X87 dy = static_cast<X87>(high.y) - low.y;
    const X87 dz = static_cast<X87>(high.z) - low.z;
    if ((dz * dz + dy * dy) + dx * dx < kEmptyBoxSq)
        return false;
    bool hit = false;
    VertexGroup* vertexData = nullptr;
    m->vertexData(&vertexData); // slot 8
    // OpenMA: a mesh without a part locks nothing (the original calls it unchecked).
    const auto* vertices =
        vertexData != nullptr ? static_cast<const std::byte*>(vertexData->lock(1)) : nullptr;
    IndexList* indexData = nullptr;
    m->indexData(&indexData);                                                          // slot 9
    const std::uint16_t* indices = indexData != nullptr ? indexData->lock() : nullptr; // slot 3
    const bool firstHit = query.findNearest == 0;
    const std::int32_t primitives = m->primitiveCount(); // slot 25
    const std::int32_t indexCount = m->indexCount();     // slot 21
    // Three indices per triangle (a list) or one (a strip). OpenMA: no
    // division by a zero primitive count.
    const int indexStride = primitives != 0 && indexCount / primitives == 3 ? 3 : 1;
    IndexedMesh mesh;
    mesh.vertexStride = vertexData != nullptr ? vertexData->stride() : 0; // VertexData slot 6
    mesh.vertices = vertices;
    mesh.vertexCount = m->vertexCount(); // slot 17
    mesh.indexStride = indexStride;
    mesh.indices = indices;
    mesh.triangleCount = m->primitiveCount(); // slot 25
    Ray ray;
    ray.origin = query.origin;
    ray.dir = query.dir;
    MeshHit meshHit;
    // OpenMA: nothing to test while the mesh's data is pending.
    const bool any = vertices != nullptr && indices != nullptr && rayMesh(ray, mesh, firstHit, &meshHit);
    if (any && query.length > meshHit.t) {
        result.distance = meshHit.t;
        result.triangle[0] = meshHit.v0;
        result.triangle[1] = meshHit.v1;
        result.triangle[2] = meshHit.v2;
        if (query.wantDetails)
            result.point = meshHit.normal;
        hit = true;
    }
    if (indexData != nullptr) {
        indexData->unlock(); // slot 4
    }
    if (vertexData != nullptr) {
        vertexData->unlock(); // slot 3
    }
    if (indexData != nullptr)
        indexData->release(); // slot 7
    if (vertexData != nullptr)
        vertexData->release(); // slot 9
    return hit;
}

// MA 0x000545e0. The ray goes into the node's space through the inverse
// world matrix; its direction is normalized there and the length scaled by
// the factor, so the distances found are in the node's space, and the
// nearest is taken back to world space with the reciprocal (a float). The
// hit triangle goes back through the world matrix; its normal (when the
// query wants details) is (v2 - v0) x (v1 - v0) normalized.
bool Object3D::intersectMeshes(const SceneQuery& query, SceneQueryResult& result) {
    Ray ray;
    ray.origin = query.origin;
    ray.dir = query.dir;
    bool hit = false;
    const Mat44 inverse = inverseWorldMatrix(); // MA 0x0004c250
    inverse.transformPointInPlace(ray.origin);  // MA 0x001f6670
    inverse.rotateInPlace(ray.dir);             // MA 0x001f6770
    const X87 scale = ray.dir.normalize();      // MA 0x00037c50
    const float invScale = static_cast<float>(static_cast<X87>(1.0f) / scale);
    SceneQuery local;
    local.initRay(ray, static_cast<float>(static_cast<X87>(query.length) * scale));
    local.findNearest = query.findNearest;
    local.type = static_cast<std::int32_t>(SceneQueryType::Type3);
    const std::int32_t count = static_cast<std::int32_t>(m_meshes.size());
    for (std::int32_t i = 0; i < count; ++i) {
        mgMesh* m = m_meshes[static_cast<std::size_t>(i)];
        if (count != 1) {
            // With more than one mesh, the ray must hit the sphere around the
            // mesh's box first.
            Vec3 low;
            Vec3 high;
            m->bounds(&low, &high); // slot 16
            const X87 dx = static_cast<X87>(high.x) - low.x;
            const X87 dy = static_cast<X87>(high.y) - low.y;
            const X87 dz = static_cast<X87>(high.z) - low.z;
            const X87 sx = static_cast<X87>(low.x) + high.x;
            const X87 sy = static_cast<X87>(low.y) + high.y;
            const float sz = static_cast<float>(static_cast<X87>(low.z) + high.z);
            const Vec3 center{static_cast<float>(sx * kHalf), static_cast<float>(sy * kHalf),
                              static_cast<float>(static_cast<X87>(sz) * kHalf)};
            const float diagonalSq = static_cast<float>((dz * dz + dy * dy) + dx * dx);
            Sphere sphere;
            sphere.set(center, static_cast<float>(math::sqrtClamped(diagonalSq) * kHalf)); // MA 0x001fac70
            if (raySphere(ray, sphere, nullptr, nullptr) == 0)                             // MA 0x001f8f00
                continue;
        }
        if (intersectMesh(local, m, result)) {
            hit = true;
            if (query.findNearest == 0)
                break;
            local.length = result.distance;
        }
    }
    if (!hit)
        return false;
    result.leaf = this;
    result.distance = static_cast<float>(static_cast<X87>(invScale) * result.distance);
    m_world.transformPointInPlace(result.triangle[0]);
    m_world.transformPointInPlace(result.triangle[1]);
    m_world.transformPointInPlace(result.triangle[2]);
    if (query.wantDetails) {
        const Vec3& v0 = result.triangle[0];
        const Vec3& v1 = result.triangle[1];
        const Vec3& v2 = result.triangle[2];
        const float ax = v1.x - v0.x;
        const X87 ay = static_cast<X87>(v1.y) - v0.y;
        const float az = v1.z - v0.z;
        const float bx = v2.x - v0.x;
        const float by = v2.y - v0.y;
        const float bz = v2.z - v0.z;
        const X87 ny = static_cast<X87>(az) * bx - static_cast<X87>(bz) * ax;
        const X87 nz = static_cast<X87>(by) * ax - ay * bx;
        const X87 nx = static_cast<X87>(bz) * ay - static_cast<X87>(by) * az;
        result.point = {static_cast<float>(nx), static_cast<float>(ny), static_cast<float>(nz)};
        result.point.normalize();
    }
    return true;
}

} // namespace ma::engine
