#include "game/fx/DecalMeshPool.h"

#include "engine/render/IndexData.h"
#include "engine/render/MeshManager.h"
#include "engine/render/VertexData.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgMesh.h"

namespace ma::game {

using engine::IndexList;
using engine::MeshManager;
using engine::mgD3DRenderer;
using engine::mgMesh;
using engine::VertexGroup;

namespace {

DecalMeshPool* g_pool = nullptr; // 0x00389440

// The buckets MA 0x00195f00 appends, in order.
struct BucketSize {
    std::int32_t vertices;
    std::int32_t indices;
};
constexpr BucketSize kBuckets[] = {{0x10, 0x20}, {0x20, 0x40}, {0x40, 0x80}, {0x80, 0x100}};

} // namespace

DecalMeshPool* decalMeshPool() {
    return g_pool;
}

// MA 0x0018d860
void setDecalMeshPool(DecalMeshPool* pool) {
    g_pool = pool;
}

// MA 0x00195f00
DecalMeshPool::DecalMeshPool() {
    for (const BucketSize& size : kBuckets)
        m_buckets.push_back(Bucket{size.vertices, size.indices, {}});
}

// MA 0x00195b50
DecalMeshPool::~DecalMeshPool() {
    for (mgMesh* mesh : m_quads)
        if (mesh != nullptr) // OpenMA: the pool keeps no null (see acquire)
            mesh->release(); // slot 29
    m_quads.clear();
    for (Bucket& bucket : m_buckets) {
        for (mgMesh* mesh : bucket.free)
            if (mesh != nullptr)
                mesh->release();
        bucket.free.clear();
    }
}

// MA 0x00195290
mgMesh* DecalMeshPool::createQuad() {
    mgD3DRenderer* renderer = mgD3DRenderer::get(); // MA 0x00033620 Renderer::Get
    if (renderer == nullptr)                        // OpenMA
        return nullptr;
    const std::uint16_t indices[6] = {0, 1, 2, 3, 2, 1};
    VertexGroup* vertices = nullptr;
    renderer->createVertexGroup(kVertexFormat, 4, nullptr, &vertices); // slot 11
    IndexList* list = nullptr;
    renderer->createIndexList(6, indices, &list); // slot 12
    mgMesh* mesh = nullptr;
    renderer->createMesh(MeshManager::kIndexedTriangleList, vertices, list, nullptr, &mesh); // slot 8
    // OpenMA: the original releases both unchecked; a renderer before Init
    // makes neither.
    if (vertices != nullptr)
        vertices->release(); // slot 9
    if (list != nullptr)
        list->release(); // slot 7
    return mesh;
}

// MA 0x00195330
mgMesh* DecalMeshPool::createGrid(std::uint32_t format, std::int32_t vertexCount, std::int32_t indexCount) {
    mgD3DRenderer* renderer = mgD3DRenderer::get(); // MA 0x00033620
    if (renderer == nullptr)                        // OpenMA
        return nullptr;
    VertexGroup* vertices = nullptr;
    renderer->createVertexGroup(format, vertexCount, nullptr, &vertices); // slot 11
    IndexList* list = nullptr;
    renderer->createIndexList(indexCount, nullptr, &list); // slot 12
    mgMesh* mesh = nullptr;
    renderer->createMesh(MeshManager::kIndexedTriangleStrip, vertices, list, nullptr, &mesh); // slot 8
    if (vertices != nullptr)
        vertices->release();
    if (list != nullptr)
        list->release();
    return mesh;
}

// MA 0x001953c0
std::int32_t DecalMeshPool::findBucket(std::int32_t vertices, std::int32_t indices) const {
    const auto count = static_cast<std::int32_t>(m_buckets.size());
    for (std::int32_t i = 0; i < count; ++i) {
        const Bucket& bucket = m_buckets[static_cast<std::size_t>(i)];
        if (vertices <= bucket.vertices && indices <= bucket.indices)
            return i;
    }
    return -1;
}

// MA 0x00195590
mgMesh* DecalMeshPool::acquireQuad() {
    if (m_quads.empty())
        return createQuad();
    mgMesh* mesh = m_quads.back();
    m_quads.pop_back();
    return mesh;
}

// MA 0x001955e0
mgMesh* DecalMeshPool::acquireGrid(std::uint32_t format, std::int32_t vertices, std::int32_t indices) {
    const std::int32_t index = findBucket(vertices, indices);
    if (index == -1)
        return createGrid(format, vertices, indices);
    Bucket& bucket = m_buckets[static_cast<std::size_t>(index)];
    mgMesh* mesh = nullptr;
    if (bucket.free.empty()) {
        mesh = createGrid(format, bucket.vertices, bucket.indices);
    } else {
        mesh = bucket.free.back();
        bucket.free.pop_back();
    }
    if (mesh == nullptr) // OpenMA: no renderer to make one
        return nullptr;
    mesh->setVertexRange(0, vertices); // slot 18
    mesh->setIndexRange(0, indices);   // slot 22
    return mesh;
}

// MA 0x00195790
bool DecalMeshPool::releaseQuad(mgMesh* mesh) {
    if (mesh == nullptr) // OpenMA
        return true;
    if (mesh->refCount() == 1) { // slot 27
        m_quads.push_front(mesh);
        mesh->addRef(); // slot 28
    }
    return true;
}

// MA 0x001957e0
bool DecalMeshPool::releaseGrid(mgMesh* mesh) {
    if (mesh == nullptr) // OpenMA
        return true;
    if (mesh->refCount() == 1) {
        const std::int32_t indices = mesh->indexCount();   // slot 21
        const std::int32_t vertices = mesh->vertexCount(); // slot 17
        const std::int32_t index = findBucket(vertices, indices);
        if (index != -1) {
            m_buckets[static_cast<std::size_t>(index)].free.push_front(mesh);
            mesh->addRef();
        }
    }
    return true;
}

} // namespace ma::game
