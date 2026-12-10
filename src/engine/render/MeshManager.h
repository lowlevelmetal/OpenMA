#pragma once

// The mesh manager (vtable 0x2ea198 under the cache root 0x31a834; 0x18
// bytes; vtables map 7.5 "probably the mesh manager"): the renderer's +0x1c.
// It makes and finds the meshes (the five mesh classes by type), the vertex
// groups and the index lists, and keeps a list of each, which their
// destructors leave; its destructor deletes what remains, meshes first.
//
// Its cache types (slot 4): 0 a mesh (the indexed triangle list), 1 vertex
// data, 2 index data.

#include "engine/render/ResourceCache.h"

#include <cstddef>
#include <cstdint>
#include <list>

namespace ma::xgfx {
class Device;
}

namespace ma::engine {

class IndexData;
class IndexList;
class MaterialManager;
class VertexData;
class VertexGroup;
class mgMaterialBase;
class mgMesh;

namespace mem {
struct Heap;
}

// MA 0x000396f0 MeshHeap::Alloc: the "GraphRend\Geometry\Meshes" heap
// (0x3679c0, made on first use with the flag 0x1000) the meshes are charged
// to (or the heap given).
mem::Heap* meshHeap();

class MeshManager : public ResourceCache {
public:
    // The mesh types (MA 0x00039b30).
    enum MeshType : std::int32_t {
        kIndexedTriangleList = 0,
        kIndexedTriangleStrip = 1,
        kLines = 2,
        kPoints = 3,
        kPointSprites = 4,
    };
    // The cache types (slot 4).
    enum ResourceType : std::int32_t { kMesh = 0, kVertexData = 1, kIndexData = 2 };

    // MA 0x00039e30: the device and the material manager, three empty lists.
    MeshManager(xgfx::Device* device, MaterialManager* materials);
    // slot 0: MA 0x00039fb0 (deleting), MA 0x00039ed0: every mesh, then
    // every vertex group, then every index list deleted.
    ~MeshManager() override;

    // slot 4 MA 0x00039750: a new mesh (type 0, the indexed triangle list),
    // vertex data (1) or index data (2) of this manager; null for another
    // type.
    CachedResource* createResource(const char* name, std::int32_t type) override;

    // MA 0x00039b30: a new mesh of `type` (null for an unknown type).
    mgMesh* createMeshOfType(std::int32_t type);
    // MA 0x00039d10 (renderer slot 8): a mesh of `type` made of the parts,
    // with a reference for the caller.
    bool createMesh(std::int32_t type, VertexGroup* vertices, IndexList* indices, mgMaterialBase* material,
                    mgMesh** out);
    // MA 0x00039ce0 (renderer slot 9): the mesh of a .mesh file (cache type 0).
    bool find(const char* name, mgMesh** out);
    // MA 0x00039ca0 (renderer slot 10; a body with no Ghidra function and in
    // no unit): a new mesh of the same type copying `mesh`, with a reference;
    // nothing when *out is `mesh` already. True.
    bool clone(mgMesh* mesh, mgMesh** out);
    // MA 0x000398f0 (renderer slot 11): vertex data of `count` vertices with
    // the FVF flags, `data` copied in when given; false (and null) for a
    // count of 0 or when it cannot be made.
    bool createVertexGroup(std::uint32_t fvf, std::int32_t count, const void* data, VertexGroup** out);
    // MA 0x00039a20 IndexList::Create (renderer slot 12): index data of
    // `count` indices, copied from `indices` when given.
    bool createIndexList(std::int32_t count, const std::uint16_t* indices, IndexList** out);
    // MA 0x000399f0 VertexData::FindOrLoad: the vertex data of a .geomVert
    // file (cache type 1).
    bool findVertexData(const char* name, VertexData** out);
    // MA 0x00039b00 IndexData::FindOrLoad: the index data of a .geomFace file
    // (cache type 2).
    bool findIndexData(const char* name, IndexData** out);

    // MA 0x00039dc0, 0x00039d60, 0x00039d90: every mesh, vertex group or
    // index list deleted (each leaves its list). True.
    bool deleteAllMeshes();
    bool deleteAllVertexData();
    bool deleteAllIndexData();

    xgfx::Device* device() const { return m_device; }
    MaterialManager* materials() const { return m_materials; }
    const std::list<VertexData*>& vertexData() const { return m_vertexData; }
    const std::list<IndexData*>& indexData() const { return m_indexData; }
    const std::list<mgMesh*>& meshes() const { return m_meshes; }

private:
    friend class IndexData;
    friend class VertexData;
    friend class mgMesh;

    // MA 0x00039fd0, 0x0003a010, 0x0003a050 (list push_back, the node kept
    // by the object at +0x4c, +0x28, +0x4c), MA 0x00039e10, 0x00039df0 (the
    // node erased).
    std::list<VertexData*>::iterator add(VertexData* data);
    std::list<IndexData*>::iterator add(IndexData* data);
    std::list<mgMesh*>::iterator add(mgMesh* mesh);
    void remove(std::list<VertexData*>::iterator node) { m_vertexData.erase(node); }
    void remove(std::list<IndexData*>::iterator node) { m_indexData.erase(node); }
    void remove(std::list<mgMesh*>::iterator node) { m_meshes.erase(node); }

    xgfx::Device* m_device = nullptr;       // +0x04
    MaterialManager* m_materials = nullptr; // +0x08
    std::list<VertexData*> m_vertexData;    // +0x0c
    std::list<IndexData*> m_indexData;      // +0x10
    std::list<mgMesh*> m_meshes;            // +0x14
};

} // namespace ma::engine
