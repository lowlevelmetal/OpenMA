#include "game/fx/Decal.h"

#include "core/Scalar.h"
#include "core/Transform.h"
#include "engine/render/MaterialRenderState.h"
#include "engine/render/VertexData.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgMaterialBase.h"
#include "engine/render/mgMesh.h"
#include "engine/scene/Object3D.h"
#include "engine/scene/RenderItem.h"
#include "engine/scene/SceneMgr.h"
#include "engine/spatial/BoundingVolume.h"
#include "engine/spatial/Sphere.h"
#include "engine/terrain/Terrain.h"
#include "game/fx/DecalMeshPool.h"
#include "game/weapons/G09Pending.h"

#include <cstring>
#include <memory>

namespace ma::game {

using engine::MaterialRenderState;
using engine::mgMaterialBase;
using engine::mgMesh;
using engine::Object3D;
using engine::VertexGroup;
namespace pending = g09_pending;

namespace {

// MA 0x002eba48: pi as a float.
constexpr float kPi = 3.1415927f;
// MA 0x0034e174: how far the terrain decals' patches float over the ground
// (a data word only read).
constexpr float kTerrainDecalLift = 0.3f;
// MA 0x002eaa64: added to a conforming decal's size for its bounding sphere.
constexpr float kConformingSphereMargin = 2.0f;
// The byte offset of the UV set in a decal vertex (position, normal, UV).
constexpr std::ptrdiff_t kUvOffset = 0x18;

// The material no longer writes depth: the z-write field set (mask 0x100)
// to off (bit 0x400), as MA 0x00196430 and 0x001971d0 change it.
void disableDepthWrite(mgMaterialBase* material) {
    if (material == nullptr) // OpenMA: the original assumes a material
        return;
    MaterialRenderState state = *material->renderState(); // slot 5
    state.bits &= ~MaterialRenderState::kZWrite;
    state.mask |= MaterialRenderState::kZWriteSet;
    material->setRenderState(state); // slot 4
}

float readFloat(const std::byte* p) {
    float v = 0.0f;
    std::memcpy(&v, p, sizeof v);
    return v;
}

void writeFloat(std::byte* p, float v) {
    std::memcpy(p, &v, sizeof v);
}

} // namespace

// --- Decal ---------------------------------------------------------------------------------

// MA 0x0018d840
bool Decal::notify(engine::Subject* /*subject*/, std::int32_t event) {
    if (event == static_cast<std::int32_t>(engine::SceneEvent::Destroyed))
        m_node = nullptr;
    return true;
}

// MA 0x0018d8d0
const Vec3& Decal::position() const {
    static const Vec3 zero{}; // 0x00389444 (guard bit 0x00389450)
    if (m_node == nullptr)
        return zero;
    return m_node->position(); // MA 0x0004c200
}

// MA 0x0018d870
void Decal::setVisible(bool visible) {
    if (m_node != nullptr)
        m_node->setVisible(visible, 1); // MA 0x0004c180
}

// MA 0x0018d890
void Decal::draw() {
    if (m_node != nullptr)
        static_cast<engine::RenderItem*>(m_node)->render(); // render item (+0x160) slot 1
}

// --- SurfaceDecal ----------------------------------------------------------------------------

// MA 0x001964a0 SurfaceDecal::SurfaceDecal
SurfaceDecal::SurfaceDecal(Object3D* node, mgMaterialBase* material, const Vec3& point, const Vec3& normal,
                           float size, float angle) {
    m_node = node;
    const Mat44 toNode = node->inverseWorldMatrix();      // MA 0x0004c250
    const Vec3 localPoint = toNode.transformPoint(point); // MA 0x001f65f0
    Vec3 localNormal = normal;
    toNode.rotateInPlace(localNormal); // MA 0x001f6770
    Transform world;
    world.setMatrix(node->world()); // MA 0x001f5560 (+0x110)
    float yaw = 0.0f;
    float pitch = 0.0f;
    float roll = 0.0f;
    world.getEuler(&yaw, &pitch, &roll); // MA 0x001f5750
    const auto turn = static_cast<float>((static_cast<X87>(angle) - yaw) - kPi);
    const Mat44 orientation = buildOrientation(localPoint, localNormal, turn);
    buildMesh(orientation, size, material);
    node->addMesh(m_mesh, true); // MA 0x00055450
    node->attachObserver(this);  // the node's Subject (+0x14) slot 1
}

// MA 0x001960c0, slot 0 MA 0x00196140
SurfaceDecal::~SurfaceDecal() {
    if (m_node != nullptr) {
        m_node->detachObserver(this);     // the Subject's slot 2
        m_node->removeMesh(m_mesh, true); // MA 0x00054bf0
    }
    if (DecalMeshPool* pool = decalMeshPool(); pool != nullptr) // OpenMA: the original assumes the pool
        pool->releaseQuad(m_mesh);                              // MA 0x00195790
    if (m_mesh != nullptr)
        m_mesh->release(); // slot 29
}

// MA 0x00196350 SurfaceDecal::BuildOrientation
Mat44 SurfaceDecal::buildOrientation(const Vec3& point, const Vec3& normal, float angle) {
    Vec3 to = normal;
    to.normalize();                                                    // MA 0x00037c50
    Mat44 m = Mat44::fromRotationBetween(Vec3{0.0f, 0.0f, -1.0f}, to); // MA 0x001f8340
    m.m[3][0] = point.x;
    m.m[3][1] = point.y;
    m.m[3][2] = point.z;
    m.m[3][3] = 1.0f;
    const Mat44 roll = Mat44::rotationZ(-angle); // MA 0x001f7e90
    return roll * m;                             // MA 0x001f6830
}

// MA 0x00196160
mgMesh* SurfaceDecal::buildQuad(const Mat44& m, float halfWidth, float halfHeight) {
    (void)engine::mgD3DRenderer::get();                             // MA 0x00033620, the answer unused
    DecalMeshPool* pool = decalMeshPool();                          // 0x00389440
    mgMesh* mesh = pool != nullptr ? pool->acquireQuad() : nullptr; // MA 0x00195590
    if (mesh == nullptr)                                            // OpenMA: no renderer to make the quad
        return nullptr;
    VertexGroup* vertices = nullptr;
    mesh->vertexData(&vertices); // slot 8
    Vec3 normal{0.0f, 0.0f, -1.0f};
    m.rotateInPlace(normal); // MA 0x001f6770
    if (vertices == nullptr) // OpenMA
        return mesh;
    auto* out = static_cast<std::byte*>(vertices->lock(2)); // slot 2
    if (out != nullptr) {
        const float minusW = -halfWidth;
        const float minusH = -halfHeight;
        struct Corner {
            Vec3 p;
            float u, v;
        };
        const Corner corners[4] = {{{minusW, halfHeight, 0.0f}, 0.0f, 1.0f},
                                   {{halfWidth, halfHeight, 0.0f}, 1.0f, 1.0f},
                                   {{minusW, minusH, 0.0f}, 0.0f, 0.0f},
                                   {{halfWidth, minusH, 0.0f}, 1.0f, 0.0f}};
        for (const Corner& c : corners) {
            const Vec3 p = m.transformPoint(c.p); // MA 0x001f65f0
            const float vertex[8] = {p.x, p.y, p.z, normal.x, normal.y, normal.z, c.u, c.v};
            std::memcpy(out, vertex, sizeof vertex);
            out += sizeof vertex;
        }
    }
    vertices->unlock();  // slot 3
    vertices->release(); // slot 9
    return mesh;
}

// MA 0x00196430 SurfaceDecal::BuildMesh
void SurfaceDecal::buildMesh(const Mat44& m, float size, mgMaterialBase* material) {
    m_mesh = buildQuad(m, size, size);
    if (m_mesh != nullptr)
        m_mesh->setMaterial(material); // slot 6
    disableDepthWrite(material);
}

// --- TerrainDecal ----------------------------------------------------------------------------

// MA 0x00197300 TerrainDecal::TerrainDecal
TerrainDecal::TerrainDecal(engine::Terrain* terrain, engine::SceneMgr* sceneMgr, mgMaterialBase* material,
                           const Vec3& position, float size, float angle) {
    m_mesh = buildMesh(terrain, position, size, angle, material);
    engine::mgD3DRenderer* renderer = engine::mgD3DRenderer::get(); // MA 0x00033620
    // A 0x190-byte block of the "SceneMgr\SceneNode" heap.
    m_node = pending::DecalNode_create(renderer, this); // MA 0x001a8850
    if (m_node == nullptr)                              // OpenMA: no node while unit G20 is pending
        return;
    m_node->setPosition(position);   // slot 12
    m_node->setCollidable(false, 1); // MA 0x0004c1c0
    m_node->addMesh(m_mesh, true);   // MA 0x00055450
    m_node->attachObserver(this);    // the node's Subject (+0x14) slot 1
    engine::Sphere sphere;
    sphere.set(position, size); // MA 0x001fac70
    // A 0x24-byte block of the "Math\Volume" heap.
    m_node->setBoundingVolume(std::make_unique<engine::SphereVolume>(sphere), false); // MA 0x0004cd30
    if (sceneMgr != nullptr)                                                          // OpenMA
        sceneMgr->addToScene(m_node, 1, true);                                        // MA 0x0004b670
}

// MA 0x00197060, slot 0 MA 0x001971b0
TerrainDecal::~TerrainDecal() {
    if (m_node != nullptr) {
        m_node->detachObserver(this);
        m_node->removeMesh(m_mesh, true); // MA 0x00054bf0
        if (m_node->meshes().empty())     // +0x168..+0x16c
            m_node->destroyTree();        // slot 4
    }
    if (DecalMeshPool* pool = decalMeshPool(); pool != nullptr) // OpenMA
        pool->releaseGrid(m_mesh);                              // MA 0x001957e0
    if (m_mesh != nullptr)
        m_mesh->release(); // slot 29
}

// MA 0x00196b00 TerrainDecal::ComputeCorners
void TerrainDecal::computeCorners(float size, float angle, Vec3 (&out)[4]) {
    const float minus = -size;
    out[0] = {minus, 0.0f, size};
    out[1] = {size, 0.0f, size};
    out[2] = {size, 0.0f, minus};
    out[3] = {minus, 0.0f, minus};
    float s = 0.0f;
    float c = 0.0f;
    math::sinCos(angle, &s, &c); // MA 0x001f5dc0 (Math::SinCos's thunk)
    for (Vec3& p : out) {
        const float x = p.x;
        const float z = p.z;
        p.x = static_cast<float>(static_cast<X87>(s) * z + static_cast<X87>(c) * x);
        p.z = static_cast<float>(static_cast<X87>(c) * z - static_cast<X87>(s) * x);
    }
}

// MA 0x00196c70 TerrainDecal::ComputeBounds. Every corner sum is stored as a
// float but the last corner's x, which is compared unrounded and rounded
// where it is stored. A NaN never replaces a bound (the comparisons are
// ordered: min takes c only when c < min, max only when c > max).
void TerrainDecal::computeBounds(const Vec3& position, const Vec3 (&corners)[4], Vec3& min, Vec3& max) {
    const Vec3 first{position.x + corners[0].x, corners[0].y + position.y, corners[0].z + position.z};
    min = first;
    max = first;
    const auto extend = [&](X87 x, float z) {
        if (x < min.x)
            min.x = static_cast<float>(x);
        if (z < min.z)
            min.z = z;
        if (x > max.x)
            max.x = static_cast<float>(x);
        if (z > max.z)
            max.z = z;
    };
    for (int i = 1; i < 3; ++i)
        extend(position.x + corners[i].x, corners[i].z + position.z);
    extend(static_cast<X87>(position.x) + corners[3].x, corners[3].z + position.z);
}

// MA 0x00196e70
void TerrainDecal::projectUVs(const Vec2& origin, const Vec2& u, const Vec2& v, std::int32_t count,
                              std::int32_t stride, const std::byte* positions, std::byte* uvs) {
    Vec2 uAxis = u;
    const auto invU = static_cast<float>(1.0 / uAxis.normalize()); // MA 0x00196aa0
    Vec2 vAxis = v;
    const auto invV = static_cast<float>(1.0 / vAxis.normalize());
    for (std::int32_t i = 0; i < count; ++i) {
        const auto dx = static_cast<float>(static_cast<X87>(readFloat(positions)) - origin.x);
        const X87 dz = static_cast<X87>(readFloat(positions + 8)) - origin.y;
        positions += stride;
        writeFloat(uvs, static_cast<float>((uAxis.y * dz + static_cast<X87>(dx) * uAxis.x) * invU));
        writeFloat(uvs + 4, static_cast<float>((vAxis.y * dz + static_cast<X87>(dx) * vAxis.x) * invV));
        uvs += stride;
    }
}

// MA 0x00197100
void TerrainDecal::mapUVs(const Vec3& c0, const Vec3& c1, const Vec3& c3, mgMesh* mesh) {
    if (mesh == nullptr) // OpenMA
        return;
    VertexGroup* vertices = nullptr;
    mesh->vertexData(&vertices); // slot 8
    const Vec2 origin{c0.x, c0.z};
    const Vec2 u{c1.x - c0.x, c1.z - c0.z};
    const Vec2 v{c3.x - c0.x, c3.z - c0.z};
    if (vertices == nullptr) // OpenMA
        return;
    auto* data = static_cast<std::byte*>(vertices->lock(2)); // slot 2
    if (data != nullptr)
        projectUVs(origin, u, v, vertices->count(), vertices->stride(), data, data + kUvOffset); // slots 5, 6
    vertices->unlock();                                                                          // slot 3
    vertices->release();                                                                         // slot 9
}

// MA 0x001971d0 TerrainDecal::BuildMesh
mgMesh* TerrainDecal::buildMesh(engine::Terrain* terrain, const Vec3& position, float size, float angle,
                                mgMaterialBase* material) {
    Vec3 corners[4];
    computeCorners(size, angle, corners);
    Vec3 min;
    Vec3 max;
    computeBounds(position, corners, min, max);
    if (terrain == nullptr) // OpenMA: no terrain while unit G17 is pending
        return nullptr;
    std::int32_t width = 0;
    std::int32_t depth = 0;
    terrain->patchExtent(min, max, &width, &depth);                                // MA 0x000602c0
    const std::int32_t vertices = engine::Terrain::patchVertexCount(width, depth); // MA 0x00060260
    const std::int32_t indices = engine::Terrain::patchIndexCount(width, depth);   // MA 0x00060290
    DecalMeshPool* pool = decalMeshPool();
    mgMesh* mesh =
        pool != nullptr ? pool->acquireGrid(DecalMeshPool::kVertexFormat, vertices, indices) : nullptr;
    if (mesh == nullptr) // OpenMA: no renderer to make the grid
        return nullptr;
    terrain->buildPatchMesh(position, min, max, kTerrainDecalLift, &mesh); // MA 0x00062150
    mesh->setMaterial(material);                                           // slot 6
    mapUVs(corners[0], corners[1], corners[3], mesh);
    disableDepthWrite(material);
    return mesh;
}

// --- ConformingTerrainDecal ----------------------------------------------------------------

// MA 0x001966f0 ConformingTerrainDecal::ConformingTerrainDecal
ConformingTerrainDecal::ConformingTerrainDecal(engine::Terrain* terrain, engine::SceneMgr* sceneMgr,
                                               mgMaterialBase* material, const Vec3& position, float size,
                                               float angle)
    : TerrainDecal(terrain, sceneMgr, material, position, size, angle), m_terrain(terrain),
      m_position(position), m_size(size), m_angle(angle) {
    // The extent is taken of the square unturned (angle 0).
    Vec3 corners[4];
    computeCorners(size, 0.0f, corners);
    Vec3 min;
    Vec3 max;
    computeBounds(m_position, corners, min, max);
    if (terrain == nullptr) // OpenMA
        return;
    terrain->patchExtent(min, max, &m_patchWidth, &m_patchDepth);            // MA 0x000602c0
    const engine::Terrain::SampleIndex sample = terrain->sampleIndexAt(min); // MA 0x0005ff80
    m_sampleZ = sample.z;
    m_sampleX = sample.x;
}

// MA 0x00196610
bool ConformingTerrainDecal::setPosition(const Vec3& position) {
    m_position = position;
    if (m_node != nullptr)   // OpenMA: the original assumes the node
        m_node->markDirty(); // MA 0x0004c540
    return true;
}

// MA 0x00196640
bool ConformingTerrainDecal::setSize(float size) {
    m_size = size;
    if (m_node != nullptr)
        m_node->markDirty();
    return true;
}

// MA 0x00196680
void ConformingTerrainDecal::replaceMesh(mgMesh* mesh) {
    mgMaterialBase* material = nullptr;
    if (m_mesh != nullptr)
        m_mesh->material(&material);  // slot 10, a new reference
    m_node->removeMesh(m_mesh, true); // MA 0x00054bf0
    if (DecalMeshPool* pool = decalMeshPool(); pool != nullptr)
        pool->releaseGrid(m_mesh); // MA 0x001957e0
    if (m_mesh != nullptr)
        m_mesh->release(); // slot 29
    m_mesh = mesh;
    if (mesh != nullptr)             // OpenMA
        mesh->setMaterial(material); // slot 6
    if (material != nullptr)
        material->release();         // material slot 14
    m_node->setPosition(m_position); // slot 12
    m_node->addMesh(m_mesh, true);   // MA 0x00055450
}

// MA 0x00196810 ConformingTerrainDecal::Update: the turned square's patch
// extent; a larger patch takes a new mesh from the pool, a different one
// narrows the drawn range; when the extent or the first sample changed the
// patch is rebuilt at the position, the node's world sphere becomes the
// position with radius size + 2 and the node moves there. The UVs are mapped
// again every time, the corners shifted by the position's offset from the
// node's. True when the patch was rebuilt.
bool ConformingTerrainDecal::update() {
    if (m_node == nullptr)
        return false;
    Vec3 corners[4];
    computeCorners(m_size, m_angle, corners);
    Vec3 min;
    Vec3 max;
    computeBounds(m_position, corners, min, max);
    if (m_terrain == nullptr) // OpenMA
        return false;
    std::int32_t width = 0;
    std::int32_t depth = 0;
    m_terrain->patchExtent(min, max, &width, &depth); // MA 0x000602c0
    bool changed = false;
    if (width > m_patchWidth || depth > m_patchDepth) {
        const std::int32_t vertices = engine::Terrain::patchVertexCount(width, depth);
        const std::int32_t indices = engine::Terrain::patchIndexCount(width, depth);
        DecalMeshPool* pool = decalMeshPool();
        replaceMesh(pool != nullptr ? pool->acquireGrid(DecalMeshPool::kVertexFormat, vertices, indices)
                                    : nullptr); // MA 0x001955e0
        m_patchWidth = width;
        m_patchDepth = depth;
        changed = true;
    } else if (width != m_patchWidth || depth != m_patchDepth) {
        const std::int32_t vertices = engine::Terrain::patchVertexCount(width, depth);
        const std::int32_t indices = engine::Terrain::patchIndexCount(width, depth);
        if (m_mesh != nullptr) {                 // OpenMA
            m_mesh->setVertexRange(0, vertices); // slot 18
            m_mesh->setIndexRange(0, indices);   // slot 22
        }
        m_patchWidth = width;
        m_patchDepth = depth;
        changed = true;
    }
    const engine::Terrain::SampleIndex sample = m_terrain->sampleIndexAt(min); // MA 0x0005ff80
    bool rebuilt = false;
    if (sample.x != m_sampleX || sample.z != m_sampleZ || changed) {
        if (m_mesh != nullptr)                                                           // OpenMA
            m_terrain->buildPatchMesh(m_position, min, max, kTerrainDecalLift, &m_mesh); // MA 0x00062150
        engine::Sphere sphere;
        sphere.set(m_position, m_size + kConformingSphereMargin); // MA 0x001fac70
        engine::Object3D* node = m_node;
        node->markDirty();                                                      // MA 0x0004c540
        if (engine::BoundingVolume* volume = node->volume(); volume != nullptr) // OpenMA
            volume->bounds() = sphere;                                          // the world sphere (+0x04)
        m_node->setPosition(m_position);                                        // slot 12
        m_sampleX = sample.x;
        m_sampleZ = sample.z;
        rebuilt = true;
    }
    const Vec3& at = m_node->position(); // MA 0x0004c200
    const X87 dx = static_cast<X87>(m_position.x) - at.x;
    const X87 dy = static_cast<X87>(m_position.y) - at.y;
    const auto dz = static_cast<float>(static_cast<X87>(m_position.z) - at.z);
    const auto shifted = [&](const Vec3& c) {
        return Vec3{static_cast<float>(c.x + dx), static_cast<float>(c.y + dy), c.z + dz};
    };
    const Vec3 c3 = shifted(corners[3]);
    const Vec3 c1 = shifted(corners[1]);
    const Vec3 c0 = shifted(corners[0]);
    mapUVs(c0, c1, c3, m_mesh);
    return rebuilt;
}

} // namespace ma::game
