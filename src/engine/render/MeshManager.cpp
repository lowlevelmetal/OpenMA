#include "engine/render/MeshManager.h"

#include "engine/render/IndexData.h"
#include "engine/render/VertexData.h"
#include "engine/render/mgMesh.h"

namespace ma::engine {

// MA 0x00039e30
MeshManager::MeshManager(xgfx::Device* device, MaterialManager* materials)
    : m_device(device), m_materials(materials) {}

// MA 0x00039ed0 (MA 0x00039fb0 deleting)
MeshManager::~MeshManager() {
    if (!m_meshes.empty())
        deleteAllMeshes(); // MA 0x00039dc0
    if (!m_vertexData.empty())
        deleteAllVertexData(); // MA 0x00039d60
    if (!m_indexData.empty())
        deleteAllIndexData(); // MA 0x00039d90
}

std::list<VertexData*>::iterator MeshManager::add(VertexData* data) {
    return m_vertexData.insert(m_vertexData.end(), data); // MA 0x00039fd0
}

std::list<IndexData*>::iterator MeshManager::add(IndexData* data) {
    return m_indexData.insert(m_indexData.end(), data); // MA 0x0003a010
}

std::list<mgMesh*>::iterator MeshManager::add(mgMesh* mesh) {
    return m_meshes.insert(m_meshes.end(), mesh); // MA 0x0003a050
}

// MA 0x00039dc0: each mesh's deleting destructor (slot 0) takes it out of
// the list.
bool MeshManager::deleteAllMeshes() {
    while (!m_meshes.empty()) {
        mgMesh* mesh = m_meshes.front();
        if (mesh == nullptr) { // OpenMA: the original would loop for ever
            m_meshes.pop_front();
            continue;
        }
        delete mesh;
    }
    return true;
}

// MA 0x00039d60
bool MeshManager::deleteAllVertexData() {
    while (!m_vertexData.empty()) {
        VertexData* data = m_vertexData.front();
        if (data == nullptr) {
            m_vertexData.pop_front();
            continue;
        }
        delete data;
    }
    return true;
}

// MA 0x00039d90
bool MeshManager::deleteAllIndexData() {
    while (!m_indexData.empty()) {
        IndexData* data = m_indexData.front();
        if (data == nullptr) {
            m_indexData.pop_front();
            continue;
        }
        delete data;
    }
    return true;
}

// MA 0x00039750: each class from its own heap (MeshHeap 0x50 bytes,
// VertexGroup 0x50, IndexList 0x2c); the resource interface returned.
CachedResource* MeshManager::createResource(const char* name, std::int32_t type) {
    (void)name;
    switch (type) {
    case kMesh:
        return new IndexedTriangleListMesh(this);
    case kVertexData:
        return new VertexData(this);
    case kIndexData:
        return new IndexData(this);
    default:
        return nullptr;
    }
}

// MA 0x00039b30 (MeshHeap::Alloc 0x50 bytes; 0x54 for the point sprites)
mgMesh* MeshManager::createMeshOfType(std::int32_t type) {
    switch (type) {
    case kIndexedTriangleList:
        return new IndexedTriangleListMesh(this);
    case kIndexedTriangleStrip:
        return new IndexedTriangleStripMesh(this);
    case kLines:
        return new LineMesh(this);
    case kPoints:
        return new PointMesh(this);
    case kPointSprites:
        return new PointSpriteMesh(this);
    default:
        return nullptr;
    }
}

// MA 0x00039d10
bool MeshManager::createMesh(std::int32_t type, VertexGroup* vertices, IndexList* indices,
                             mgMaterialBase* material, mgMesh** out) {
    mgMesh* mesh = createMeshOfType(type);
    if (mesh == nullptr) { // OpenMA: the original goes on with a null mesh
        *out = nullptr;
        return false;
    }
    if (!mesh->init(vertices, indices, material)) { // MA 0x000411c0
        *out = nullptr;
        return false;
    }
    mesh->addRef(); // slot 28
    *out = mesh;
    return true;
}

// MA 0x00039ce0
bool MeshManager::find(const char* name, mgMesh** out) {
    bool cached = false;
    CachedResource* resource = findOrLoad(name, &cached, kMesh); // slot 2
    if (resource == nullptr)
        return false;
    *out = static_cast<mgMesh*>(resource);
    return true;
}

// MA 0x00039ca0
bool MeshManager::clone(mgMesh* mesh, mgMesh** out) {
    if (*out == mesh)
        return true;
    *out = createMeshOfType(mesh->type()); // slot 13, MA 0x00039b30
    if (*out == nullptr)                   // OpenMA: the original goes on with a null mesh
        return true;
    (*out)->copyFrom(*mesh); // slot 2
    (*out)->addRef();        // slot 28
    return true;
}

// MA 0x000398f0
bool MeshManager::createVertexGroup(std::uint32_t fvf, std::int32_t count, const void* data,
                                    VertexGroup** out) {
    if (count != 0) {
        auto* vertices = new VertexData(this);
        if (vertices->create(fvf, count, data, m_device)) { // MA 0x00040790
            vertices->addRef();                             // slot 8
            *out = vertices;
            return true;
        }
        vertices->release(); // slot 9 (the count is 0: deleted)
    }
    *out = nullptr;
    return false;
}

// MA 0x00039a20 IndexList::Create
bool MeshManager::createIndexList(std::int32_t count, const std::uint16_t* indices, IndexList** out) {
    auto* list = new IndexData(this);
    const bool created = list->create(count, indices, m_device); // MA 0x00040bd0
    if (!created) {
        list->release(); // slot 7
        *out = nullptr;
    } else {
        list->addRef(); // slot 6
        *out = list;
    }
    return created;
}

// MA 0x000399f0 VertexData::FindOrLoad
bool MeshManager::findVertexData(const char* name, VertexData** out) {
    bool cached = false;
    CachedResource* resource = findOrLoad(name, &cached, kVertexData); // slot 2
    if (resource == nullptr)
        return false;
    *out = static_cast<VertexData*>(resource);
    return true;
}

// MA 0x00039b00 IndexData::FindOrLoad
bool MeshManager::findIndexData(const char* name, IndexData** out) {
    bool cached = false;
    CachedResource* resource = findOrLoad(name, &cached, kIndexData); // slot 2
    if (resource == nullptr)
        return false;
    *out = static_cast<IndexData*>(resource);
    return true;
}

} // namespace ma::engine
