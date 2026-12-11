#include "game/structures/BuildingMeshCut.h"

#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/render/IndexData.h"
#include "engine/render/VertexData.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgMaterialBase.h"
#include "engine/render/mgMesh.h"
#include "engine/scene/Object3D.h"
#include "engine/scene/SceneNode.h"
#include "engine/spatial/Intersect.h"
#include "game/audio/ChatterBox.h"
#include "game/structures/BuildingDamage.h"
#include "game/structures/MABuilding.h"

#include <cstring>

namespace ma::game {

using engine::IndexList;
using engine::mgMesh;
using engine::SceneNode;
using engine::VertexGroup;

namespace {

constexpr std::uint32_t kFvfNormal = 0x2;
constexpr std::uint32_t kFvfTex1 = 0x1000;
constexpr std::uint32_t kFvfTex2 = 0x2000;
constexpr float kLargeTriangleArea = 1.81f; // MA 0x001a3030
constexpr std::size_t kGlassEvery = 30;     // PlayGlassHit: every 30th new vertex
constexpr std::size_t kConcreteEvery = 60;  // PlayConcreteHit
constexpr std::size_t kFireEvery = 50;      // SpawnFires

// MA 0x001a3200 (unnamed): the length of the node's world x axis ((1, 0, 0)
// through the world matrix's 3x3, Vec3::RotateByMatrix3, then
// Math::SqrtClamped of ((z z + y y) + x x)).
float xAxisScale(const SceneNode& node) {
    Vec3 axis{1.0f, 0.0f, 0.0f};
    node.world().rotateInPlace(axis); // MA 0x001f6770
    const X87 x = axis.x;
    const X87 y = axis.y;
    const X87 z = axis.z;
    return static_cast<float>(math::sqrtClamped(static_cast<float>((z * z + y * y) + x * x)));
}

// MA 0x001a2f40 (unnamed): the vertices written into the group's memory
// (locked with flag 2) in its format's layout.
void writeVertices(const std::vector<CutVertex>& vertices, VertexGroup& group) {
    const std::int32_t stride = group.stride(); // slot 6
    const std::uint32_t fvf = group.fvf();      // slot 4
    auto* memory = static_cast<std::uint8_t*>(group.lock(2)); // slot 2
    if (memory == nullptr)
        return;
    for (const CutVertex& v : vertices) {
        auto* out = reinterpret_cast<float*>(memory);
        std::size_t k = 0;
        out[k++] = v.position.x;
        out[k++] = v.position.y;
        out[k++] = v.position.z;
        if ((fvf & kFvfNormal) != 0) {
            out[k++] = v.normal.x;
            out[k++] = v.normal.y;
            out[k++] = v.normal.z;
        }
        if ((fvf & kFvfTex1) != 0 || (fvf & kFvfTex2) != 0) {
            out[k++] = v.uv0.x;
            out[k++] = v.uv0.y;
            if ((fvf & kFvfTex2) != 0) {
                out[k++] = v.uv1.x;
                out[k++] = v.uv1.y;
            }
        }
        memory += stride;
    }
    group.unlock(); // slot 3
}

// MA 0x001a3510 (unnamed): a triangle-list mesh (type 0) of new vertex and
// index data in the format given, its bounds made (slot 15).
mgMesh* buildMesh(const std::vector<CutVertex>& vertices, const std::vector<std::uint16_t>& indices,
                  std::uint32_t fvf) {
    engine::mgD3DRenderer* renderer = engine::mgD3DRenderer::get(); // MA 0x00033620
    if (renderer == nullptr)                                         // OpenMA: no renderer in tests
        return nullptr;
    VertexGroup* group = nullptr;
    renderer->createVertexGroup(fvf, static_cast<std::int32_t>(vertices.size()), nullptr, &group); // slot 11
    if (group != nullptr)
        writeVertices(vertices, *group);
    IndexList* list = nullptr;
    renderer->createIndexList(static_cast<std::int32_t>(indices.size()), indices.data(), &list); // slot 12
    mgMesh* mesh = nullptr;
    renderer->createMesh(0, group, list, nullptr, &mesh); // slot 8
    if (list != nullptr)
        list->release();
    if (group != nullptr)
        group->release();
    if (mesh != nullptr)
        mesh->updateBounds(); // slot 15
    return mesh;
}

// MA 0x001a4120 (unnamed): a mesh of `mesh`'s triangles listed in
// `triangles`: none gives no mesh (false); all of them gives the mesh itself
// (AddRef'd); otherwise a clone (renderer slot 10) with a new index list of
// those triangles.
bool buildFromTriangles(const std::vector<std::uint16_t>& triangles, mgMesh* mesh, mgMesh** out) {
    *out = nullptr;
    if (triangles.empty())
        return false;
    if (static_cast<std::int32_t>(triangles.size()) == mesh->primitiveCount()) { // slot 25
        *out = mesh;
        mesh->addRef(); // slot 28
        return true;
    }
    engine::mgD3DRenderer* renderer = engine::mgD3DRenderer::get();
    if (renderer == nullptr)
        return false;
    renderer->cloneMesh(mesh, out); // slot 10
    if (*out == nullptr)
        return false;
    IndexList* source = nullptr;
    (*out)->indexData(&source); // slot 9
    IndexList* list = nullptr;
    renderer->createIndexList(static_cast<std::int32_t>(triangles.size() * 3), nullptr, &list); // slot 12
    if (source != nullptr && list != nullptr) {
        std::uint16_t* dst = list->lock();             // slot 3
        const std::uint16_t* src = source->lock();     // slot 3
        if (dst != nullptr && src != nullptr) {
            for (const std::uint16_t t : triangles) {
                const std::size_t i = static_cast<std::size_t>(t) * 3;
                *dst++ = src[i];
                *dst++ = src[i + 1];
                *dst++ = src[i + 2];
            }
        }
        list->unlock();
        source->unlock();
        (*out)->setIndexData(list); // slot 5
    }
    if (source != nullptr)
        source->release();
    if (list != nullptr)
        list->release();
    return true;
}

} // namespace

// MA 0x001a2d90
CutVertex unpackVertex(const std::uint8_t* memory, std::uint32_t fvf) {
    const auto* in = reinterpret_cast<const float*>(memory);
    CutVertex v;
    std::size_t k = 0;
    v.position = Vec3{in[0], in[1], in[2]};
    k = 3;
    if ((fvf & kFvfNormal) != 0) {
        v.normal = Vec3{in[3], in[4], in[5]};
        k = 6;
    }
    if ((fvf & (kFvfTex1 | kFvfTex2)) != 0) {
        v.uv0 = Vec2{in[k], in[k + 1]};
        k += 2;
    }
    if ((fvf & kFvfTex2) != 0)
        v.uv1 = Vec2{in[k], in[k + 1]};
    return v;
}

// MA 0x001a3130
bool vertexDifference(const CutVertex& a, const CutVertex& b, CutVertex& out, std::uint32_t fvf) {
    out.position.x = a.position.x - b.position.x;
    out.position.y = a.position.y - b.position.y;
    out.position.z = a.position.z - b.position.z;
    if ((fvf & kFvfNormal) != 0) {
        out.normal.x = a.normal.x - b.normal.x;
        out.normal.y = a.normal.y - b.normal.y;
        out.normal.z = a.normal.z - b.normal.z;
    }
    if ((fvf & (kFvfTex1 | kFvfTex2)) != 0) {
        out.uv0.x = a.uv0.x - b.uv0.x;
        out.uv0.y = a.uv0.y - b.uv0.y;
    }
    if ((fvf & kFvfTex2) != 0) {
        out.uv1.x = a.uv1.x - b.uv1.x;
        out.uv1.y = a.uv1.y - b.uv1.y;
    }
    return true;
}

// MA 0x001a3cb0
BuildingMeshCut::BuildingMeshCut(const Vec3& centre, float radius, SceneNode* node, mgMesh* mesh,
                                 mgMesh* shardMesh, engine::MoeEntityLibrary* library, void* owner, bool glass,
                                 bool fire, bool concrete)
    : m_radius(radius), m_centre(centre), m_node(node), m_mesh(mesh), m_shardMesh(shardMesh),
      m_library(library), m_owner(owner), m_glass(glass), m_fire(fire), m_concrete(concrete) {
    m_nodeScale = xAxisScale(*node);
    m_scale = node->scale(); // MA 0x0004c240
    m_localRadius = static_cast<float>(static_cast<X87>(m_radius) / m_nodeScale);
}

// MA 0x001a3de0
BuildingMeshCut::~BuildingMeshCut() {
    if (m_mesh != nullptr) {
        m_mesh->release(); // slot 29
        m_mesh = nullptr;
    }
}

// MA 0x001a4fb0
bool BuildingMeshCut::step() {
    if (m_step < 6) {
        ++m_step;
        runStep();
        return true;
    }
    m_step = 0;
    runStep();
    return true;
}

// MA 0x001a4ee0
void BuildingMeshCut::runStep() {
    if (m_done)
        return;
    switch (m_step) {
    case 2:
        computeLocalCentre();
        classify();
        return;
    case 3:
        subdivideCut(m_mesh, m_cut, &m_pieces);
        return;
    case 4:
        rebuildKept();
        return;
    case 5:
        if (m_mesh != nullptr)
            m_mesh->release();
        m_mesh = m_pieces; // the pieces' reference moves over
        m_pieces = nullptr;
        classify();
        addShards();
        return;
    case 6:
        if (m_glass)
            playGlassHit(m_node);
        if (m_concrete)
            playConcreteHit(m_node);
        if (m_fire)
            spawnFires(m_node);
        return;
    default:
        return;
    }
}

// MA 0x001a2ee0
bool BuildingMeshCut::computeLocalCentre() {
    const Mat44 inverse = m_node->inverseWorldMatrix(); // the world (+0x110) inverted (MA 0x001f6870)
    m_localCentre = inverse.transformPoint(m_centre);  // MA 0x001f65f0
    return true;
}

// MA 0x001a43a0
bool BuildingMeshCut::classify() {
    if (m_mesh == nullptr) // OpenMA: the original classifies unchecked
        return false;
    classifyTriangles(m_mesh, m_unused2, m_cut, m_kept);
    if (static_cast<std::int32_t>(m_kept.size()) == m_mesh->primitiveCount()) { // slot 25
        m_done = true;
        return false;
    }
    return true;
}

// MA 0x001a3e90
bool BuildingMeshCut::classifyTriangles(mgMesh* mesh, std::vector<std::uint16_t>& unused,
                                        std::vector<std::uint16_t>& cut, std::vector<std::uint16_t>& kept) {
    IndexList* list = nullptr;
    mesh->indexData(&list); // slot 9
    VertexGroup* group = nullptr;
    mesh->vertexData(&group); // slot 8
    const std::uint16_t* indices = list != nullptr ? list->lock() : nullptr;
    const auto* vertices = group != nullptr ? static_cast<const std::uint8_t*>(group->lock(1)) : nullptr;
    const std::int32_t stride = group != nullptr ? group->stride() : 0;
    const float radiusSq = static_cast<float>(static_cast<X87>(m_radius) * m_radius);
    unused.clear();
    cut.clear();
    kept.clear();
    const std::int32_t count = mesh->primitiveCount(); // slot 25
    if (indices != nullptr && vertices != nullptr) {
        const auto scaled = [&](std::uint16_t index) {
            const auto* p = reinterpret_cast<const float*>(vertices + static_cast<std::ptrdiff_t>(index) * stride);
            return Vec3{p[0] * m_scale.x, m_scale.y * p[1], m_scale.z * p[2]};
        };
        const Vec3 point{m_scale.x * m_localCentre.x, m_localCentre.y * m_scale.y, m_localCentre.z * m_scale.z};
        for (std::uint32_t t = 0; static_cast<std::int32_t>(t & 0xffff) < count; ++t) {
            const std::uint16_t* tri = indices + static_cast<std::size_t>(t) * 3;
            const Vec3 v2 = scaled(tri[2]);
            const Vec3 v1 = scaled(tri[1]);
            const Vec3 v0 = scaled(tri[0]);
            const X87 distanceSq = engine::pointTriangleDistSq(point, v0, v1, v2, nullptr, nullptr); // MA 0x001f95b0
            const auto index = static_cast<std::uint16_t>(t);
            if (distanceSq <= radiusSq || distanceSq != distanceSq)
                cut.push_back(index);
            else
                kept.push_back(index);
        }
    }
    if (list != nullptr) {
        list->unlock();  // slot 4
        list->release(); // slot 7
    }
    if (group != nullptr) {
        group->unlock();  // slot 3
        group->release(); // slot 9
    }
    return true;
}

// MA 0x001a42a0 (with MA 0x001a3ac0, the kept list copied first)
bool BuildingMeshCut::rebuildKept() {
    if (m_mesh == nullptr)
        return false;
    const std::vector<std::uint16_t> kept = m_kept;
    mgMesh* rebuilt = nullptr;
    buildFromTriangles(kept, m_mesh, &rebuilt); // MA 0x001a4120
    auto* object = static_cast<engine::Object3D*>(m_node);
    object->removeMesh(m_mesh, false); // MA 0x00054bf0
    m_mesh->release();
    if (rebuilt != nullptr)
        object->addMesh(rebuilt, false); // MA 0x00055450
    m_mesh = rebuilt;
    return true;
}

// MA 0x001a4e90: the rim (MA 0x001a4ae0) as one more mesh of the node.
bool BuildingMeshCut::addShards() {
    mgMesh* shards = nullptr;
    if (m_mesh != nullptr)
        buildShards(m_mesh, m_kept, m_cut, m_shardMesh, &shards);
    if (shards != nullptr) {
        static_cast<engine::Object3D*>(m_node)->addMesh(shards, false); // MA 0x00055450
        shards->release();                                             // slot 29
        m_shards = shards;
    }
    return true;
}

// MA 0x001a4310 (unnamed): the shard mesh's indices, each plus `offset`,
// appended.
void BuildingMeshCut::appendShardIndices(mgMesh* shardMesh, std::uint32_t offset) {
    IndexList* list = nullptr;
    shardMesh->indexData(&list); // slot 9
    if (list == nullptr)
        return;
    const std::uint16_t* src = list->lock(); // slot 3
    const std::int32_t count = list->count(); // slot 1
    for (std::int32_t i = 0; src != nullptr && i < count; ++i)
        m_newIndices.push_back(static_cast<std::uint16_t>(src[i] + offset));
    list->unlock();  // slot 4
    list->release(); // slot 7
}

// MA 0x001a4950 (unnamed): one vertex per shard-mesh vertex, its first two
// floats taken as (s, t) on the triangle: base + s A + t B (MA 0x001a2e00)
// over the whole record. (Which of the edge differences the original pairs
// with s is read from the pseudocode: s with v1 - v0.)
void BuildingMeshCut::instanceShard(mgMesh* shardMesh, const CutVertex& base, const CutVertex& a,
                                    const CutVertex& b) {
    VertexGroup* group = nullptr;
    shardMesh->vertexData(&group); // slot 8
    if (group == nullptr)
        return;
    const std::int32_t count = group->count();  // slot 5
    const std::int32_t stride = group->stride(); // slot 6
    const auto* memory = static_cast<const std::uint8_t*>(group->lock(1));
    const std::size_t first = m_newVertices.size();
    m_newVertices.resize(first + static_cast<std::size_t>(count)); // MA 0x001a43f0
    static_assert(sizeof(CutVertex) == 12 * sizeof(float));
    for (std::int32_t i = 0; memory != nullptr && i < count; ++i) {
        float st[2];
        std::memcpy(st, memory + static_cast<std::ptrdiff_t>(i) * stride, sizeof st);
        float baseRows[12];
        float sRows[12];
        float tRows[12];
        float out[12];
        std::memcpy(baseRows, &base, sizeof baseRows);
        std::memcpy(sRows, &a, sizeof sRows);
        std::memcpy(tRows, &b, sizeof tRows);
        building_damage::evalBasis3x4(st, baseRows, tRows, sRows, out);
        std::memcpy(&m_newVertices[first + static_cast<std::size_t>(i)], out, sizeof out);
    }
    group->unlock();  // slot 3
    group->release(); // slot 9
}

// MA 0x001a4a20 (unnamed): a large triangle (MA 0x001a3030) gets a shard:
// the shard mesh mapped onto it from v0 along v1 - v0 and v2 - v0.
bool BuildingMeshCut::shardTriangle(const std::uint8_t* v0, const std::uint8_t* v1, const std::uint8_t* v2,
                                    std::uint32_t fvf, mgMesh* shardMesh) {
    const CutVertex p0 = unpackVertex(v0, fvf);
    const CutVertex p1 = unpackVertex(v1, fvf);
    const CutVertex p2 = unpackVertex(v2, fvf);
    if (!isLargeTriangle(p0.position, p1.position, p2.position))
        return false;
    CutVertex a;
    CutVertex b;
    vertexDifference(p1, p0, a, fvf); // MA 0x001a3130
    vertexDifference(p2, p0, b, fvf);
    const auto offset = static_cast<std::uint32_t>(m_newVertices.size());
    instanceShard(shardMesh, p0, a, b);
    appendShardIndices(shardMesh, offset);
    return true;
}

// MA 0x001a4ae0 (unnamed): with triangles to cut, the rim: the pieces'
// vertices and kept triangles, a shard on each large cut triangle, made into
// a mesh with the pieces' material whose triangles within the radius are
// then dropped (MA 0x001a3e90, 0x001a4120). The new vertices stay for the
// effects of step 6.
bool BuildingMeshCut::buildShards(mgMesh* mesh, const std::vector<std::uint16_t>& kept,
                                  const std::vector<std::uint16_t>& cut, mgMesh* shardMesh, mgMesh** out) {
    if (cut.empty())
        return true;
    *out = nullptr;
    m_newVertices.clear(); // MA 0x001a3270
    m_newIndices.clear();
    VertexGroup* group = nullptr;
    mesh->vertexData(&group); // slot 8
    IndexList* list = nullptr;
    mesh->indexData(&list); // slot 9
    if (group == nullptr || list == nullptr) {
        if (group != nullptr)
            group->release();
        if (list != nullptr)
            list->release();
        return true;
    }
    const std::int32_t stride = group->stride();
    const std::uint32_t fvf = group->fvf();
    const auto* memory = static_cast<const std::uint8_t*>(group->lock(1));
    const std::uint16_t* indices = list->lock();
    if (memory != nullptr && indices != nullptr) {
        if (!kept.empty()) {
            const std::int32_t count = group->count();
            m_newVertices.resize(static_cast<std::size_t>(count));
            for (std::int32_t i = 0; i < count; ++i)
                m_newVertices[static_cast<std::size_t>(i)] =
                    unpackVertex(memory + static_cast<std::ptrdiff_t>(i) * stride, fvf); // MA 0x001a2d90
            for (const std::uint16_t t : kept) {
                const std::size_t i = static_cast<std::size_t>(t) * 3;
                m_newIndices.push_back(indices[i]);
                m_newIndices.push_back(indices[i + 1]);
                m_newIndices.push_back(indices[i + 2]);
            }
        }
        if (shardMesh != nullptr) {
            for (const std::uint16_t t : cut) {
                const std::size_t i = static_cast<std::size_t>(t) * 3;
                shardTriangle(memory + static_cast<std::ptrdiff_t>(indices[i]) * stride,
                              memory + static_cast<std::ptrdiff_t>(indices[i + 1]) * stride,
                              memory + static_cast<std::ptrdiff_t>(indices[i + 2]) * stride, fvf, shardMesh);
            }
        }
    }
    list->unlock();
    list->release();
    group->unlock();
    group->release();
    if (m_newVertices.empty())
        return true;
    mgMesh* rim = buildMesh(m_newVertices, m_newIndices, fvf); // MA 0x001a3510
    if (rim == nullptr)
        return true;
    engine::mgMaterialBase* material = nullptr;
    mesh->material(&material); // slot 10
    rim->setMaterial(material); // slot 6
    if (material != nullptr)
        material->release();
    classifyTriangles(rim, m_unused2, m_cut, m_kept); // MA 0x001a3e90
    const std::vector<std::uint16_t> rimKept = m_kept;
    buildFromTriangles(rimKept, rim, out); // MA 0x001a4120
    rim->release();
    return true;
}

// MA 0x001a4450
bool BuildingMeshCut::subdivideCut(mgMesh* mesh, const std::vector<std::uint16_t>& cut, mgMesh** out) {
    *out = nullptr;
    if (mesh == nullptr)
        return false;
    VertexGroup* group = nullptr;
    mesh->vertexData(&group);
    IndexList* list = nullptr;
    mesh->indexData(&list);
    if (group == nullptr || list == nullptr) {
        if (group != nullptr)
            group->release();
        if (list != nullptr)
            list->release();
        return false;
    }
    const auto* memory = static_cast<const std::uint8_t*>(group->lock(1));
    const std::uint16_t* indices = list->lock();
    const std::int32_t stride = group->stride();
    const std::uint32_t fvf = group->fvf();
    std::vector<CutVertex> vertices;
    std::vector<std::uint16_t> triangles;
    building_damage::Subdivider subdivider;
    subdivider.setLists(&vertices, &triangles); // MA 0x001a8d50
    X87 minArea = static_cast<X87>(m_radius) * 3.0f;
    subdivider.minArea = static_cast<float>(minArea);
    if (10.0 <= minArea)
        subdivider.minArea = 10.0f;
    subdivider.centre = m_localCentre;
    subdivider.radiusSq = static_cast<float>(static_cast<X87>(m_radius) * m_radius);
    subdivider.scale = m_scale;
    if (memory != nullptr && indices != nullptr) {
        for (const std::uint16_t t : cut) {
            const std::uint16_t* tri = indices + static_cast<std::size_t>(t) * 3;
            const std::uint8_t* p0 = memory + static_cast<std::ptrdiff_t>(tri[0]) * stride;
            const std::uint8_t* p1 = memory + static_cast<std::ptrdiff_t>(tri[1]) * stride;
            const std::uint8_t* p2 = memory + static_cast<std::ptrdiff_t>(tri[2]) * stride;
            const float area = static_cast<float>(subdivider.area(*reinterpret_cast<const Vec3*>(p0),
                                                                   *reinterpret_cast<const Vec3*>(p1),
                                                                   *reinterpret_cast<const Vec3*>(p2))); // MA 0x001a8a30
            const std::uint32_t base = static_cast<std::uint32_t>(vertices.size());
            const std::uint32_t n0 = base;
            const std::uint32_t n1 = base + 1;
            const std::uint32_t n2 = base + 2;
            vertices.resize((n2 & 0xffff) + 1); // MA 0x001a3b70 / the shrink
            vertices[n0 & 0xffff] = unpackVertex(p0, fvf);
            vertices[n1 & 0xffff] = unpackVertex(p1, fvf);
            vertices[n2 & 0xffff] = unpackVertex(p2, fvf);
            if (12.0f <= area)
                subdivider.split(n0, n1, n2, area); // MA 0x001a9570
            else
                subdivider.emit(n0, n1, n2);
        }
    }
    if (vertices.empty()) {
        *out = mesh;
        mesh->addRef(); // slot 28
    } else {
        *out = buildMesh(vertices, triangles, fvf); // MA 0x001a3510
        if (*out != nullptr) {
            engine::mgMaterialBase* material = nullptr;
            mesh->material(&material); // slot 10
            (*out)->setMaterial(material); // slot 6
            if (material != nullptr)
                material->release();
        }
    }
    list->unlock();
    list->release();
    group->unlock();
    group->release();
    return true;
}

// MA 0x001a3310 (named Building::PlayGlassHit)
void BuildingMeshCut::playGlassHit(SceneNode* node) {
    const std::size_t count = m_newVertices.size() / kGlassEvery;
    if (ChatterBox* chatter = ChatterBox::get())                                     // MA 0x000d2220
        chatter->playEventAt("Bld-GlassHits", node->worldPosition(), false);        // MA 0x000d20d0
    auto* building = static_cast<MABuilding*>(static_cast<engine::MoeEntity*>(m_owner)); // +0x90
    for (std::size_t i = 1; i < count; ++i)
        building->spawnGlassShatter(m_newVertices[i * kGlassEvery].position, node); // MA 0x00117110
}

// MA 0x001a33b0 (named Building::PlayConcreteHit)
void BuildingMeshCut::playConcreteHit(SceneNode* node) {
    if (ChatterBox* chatter = ChatterBox::get())
        chatter->playEventAt("Bld-ConcHits", node->worldPosition(), false);
    auto* building = static_cast<MABuilding*>(static_cast<engine::MoeEntity*>(m_owner));
    for (std::size_t k = kConcreteEvery; k < m_newVertices.size(); k += kConcreteEvery)
        building->spawnConcreteHit(m_newVertices[k].position, node); // MA 0x00117190
}

// MA 0x001a3470 BuildingMeshCut::SpawnFires
void BuildingMeshCut::spawnFires(SceneNode* node) {
    auto* building = static_cast<MABuilding*>(static_cast<engine::MoeEntity*>(m_owner));
    for (std::size_t k = kFireEvery; k < m_newVertices.size(); k += kFireEvery)
        building->spawnFire(m_newVertices[k].position, node); // MA 0x00117150
}

// MA 0x001a3030
bool BuildingMeshCut::isLargeTriangle(const Vec3& a, const Vec3& b, const Vec3& c) const {
    const float e1x = static_cast<float>((static_cast<X87>(b.x) - a.x) * m_scale.x);
    const float e1y = static_cast<float>((static_cast<X87>(b.y) - a.y) * m_scale.y);
    const float e1z = static_cast<float>((static_cast<X87>(b.z) - a.z) * m_scale.z);
    const float e2x = static_cast<float>((static_cast<X87>(c.x) - a.x) * m_scale.x);
    const float e2y = static_cast<float>((static_cast<X87>(c.y) - a.y) * m_scale.y);
    const float e2z = static_cast<float>((static_cast<X87>(c.z) - a.z) * m_scale.z);
    const X87 length = math::fastLength3(static_cast<float>(static_cast<X87>(e2z) * e1y - static_cast<X87>(e2y) * e1z),
                                         static_cast<float>(static_cast<X87>(e1z) * e2x - static_cast<X87>(e2z) * e1x),
                                         static_cast<float>(static_cast<X87>(e2y) * e1x - static_cast<X87>(e1y) * e2x));
    return kLargeTriangleArea < length * 0.5;
}

} // namespace ma::game
