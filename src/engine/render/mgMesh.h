#pragma once

// Meshes (render map 8.1; vtables map 7.4 and 9): the abstract mesh (vtable
// 0x2eb0c8, 31 slots, all pure but the destructor), mgMesh (vtable 0x2eb168
// with the cached-resource interface at +0x04, vtable 0x2eb144; 34 slots,
// 0x50 bytes; abstract: slot 32, Draw, is pure) and its five classes, one per
// mesh type (MeshManager::CreateMeshOfType, MA 0x00039b30):
//
//   0 IndexedTriangleListMesh  vtable 0x2eb248  every .mesh file (census 4.4)
//   1 IndexedTriangleStripMesh vtable 0x2eb4e8
//   2 LineMesh                 vtable 0x2eb440  indexed line list, or a strip
//   3 PointMesh                vtable 0x2eb398  point list
//   4 PointSpriteMesh          vtable 0x2eb2f0  0x54 bytes: point sprites
//                                               with the embedded program
//                                               0x345cb0 (particles)
//
// A mesh holds its vertex group, index list, material and vertex shader
// reference, each with a reference, and the ranges of vertices and indices
// it draws (the whole of each when set). The renderer binds it (slot 31:
// shader, stream, indices) and draws it (slot 32) once per material pass;
// slot 33 is the value it passes to the material's SetupPass.
//
// Meshes belong to the mesh manager, whose list at +0x14 they join when made
// and leave when deleted. A .mesh file (slot 4 of the resource interface)
// names its vertex data, index data, material and optional shader.

#include "core/Vector.h"
#include "engine/core/ResourceCache.h"

#include <cstddef>
#include <cstdint>
#include <list>
#include <string>

namespace ma::fmt {
class IniFile;
}

namespace ma::xgfx {
class Device;
}

namespace ma::engine {

class IndexList;
class MeshManager;
class VertexGroup;
class VertexShaderRef;
class mgMaterialBase;
class mgMesh;

// The abstract mesh, vtable 0x2eb0c8.
class mgMeshBase {
public:
    // MA 0x00041190 (and the unwinding's)
    mgMeshBase() = default;
    // slot 0: MA 0x000411a0 (deleting)
    virtual ~mgMeshBase() = default;
    mgMeshBase(const mgMeshBase&) = delete;
    mgMeshBase& operator=(const mgMeshBase&) = delete;

    virtual bool clone(mgMesh** out) = 0;                                    // slot 1
    virtual bool copyFrom(const mgMesh& other) = 0;                          // slot 2
    virtual bool setParameter(const float* value) = 0;                       // slot 3
    virtual bool setVertexData(VertexGroup* vertices) = 0;                   // slot 4
    virtual bool setIndexData(IndexList* indices) = 0;                       // slot 5
    virtual bool setMaterial(mgMaterialBase* material) = 0;                  // slot 6
    virtual bool setVertexShader(VertexShaderRef* shader) = 0;               // slot 7
    virtual void vertexData(VertexGroup** out) const = 0;                    // slot 8
    virtual void indexData(IndexList** out) const = 0;                       // slot 9
    virtual void material(mgMaterialBase** out) const = 0;                   // slot 10
    virtual bool vertexShader(VertexShaderRef** out) const = 0;              // slot 11
    virtual const char* name() const = 0;                                    // slot 12
    virtual std::int32_t type() const = 0;                                   // slot 13
    virtual void cacheStats(float* out) const = 0;                           // slot 14
    virtual bool updateBounds() = 0;                                         // slot 15
    virtual bool bounds(Vec3* min, Vec3* max) const = 0;                     // slot 16
    virtual std::int32_t vertexCount() const = 0;                            // slot 17
    virtual bool setVertexRange(std::int32_t first, std::int32_t count) = 0; // slot 18
    virtual std::int32_t firstVertex() const = 0;                            // slot 19
    virtual std::int32_t drawnVertexCount() const = 0;                       // slot 20
    virtual std::int32_t indexCount() const = 0;                             // slot 21
    virtual bool setIndexRange(std::int32_t first, std::int32_t count) = 0;  // slot 22
    virtual std::int32_t firstIndex() const = 0;                             // slot 23
    virtual std::int32_t drawnIndexCount() const = 0;                        // slot 24
    virtual std::int32_t primitiveCount() const = 0;                         // slot 25
    virtual std::int32_t drawnPrimitiveCount() const = 0;                    // slot 26
    virtual int refCount() const = 0;                                        // slot 27
    virtual void addRef() = 0;                                               // slot 28
    virtual int release() = 0;                                               // slot 29
    virtual bool isUnique() const = 0;                                       // slot 30
};

class mgMesh : public mgMeshBase, public CachedResource {
public:
    // MA 0x000416f0: of the manager (+0x1c, and the resource's cache), no
    // name, nothing held; in the manager's list.
    explicit mgMesh(MeshManager* manager);
    // slot 0: MA 0x000416d0 (deleting; the interface's thunk MA 0x000416b0),
    // MA 0x00041610: out of the manager's list; the vertex group, index
    // list, material and shader released.
    ~mgMesh() override;

    // MA 0x000396f0 MeshHeap::Alloc: the memory is the C++ allocator's, the
    // instance charged to meshHeap().
    static void* operator new(std::size_t size);
    static void operator delete(void* p) noexcept;

    // slot 1 MA 0x00041260: a new mesh of this type from the manager
    // (MA 0x00039d10 with no parts) that copies this one (slot 2); released
    // and null when the copy fails.
    bool clone(mgMesh** out) override;
    // slot 2 MA 0x000417a0: the other's manager, name, vertex group and index
    // list; its material, cloned when unique (the clone's own reference
    // dropped after setting it); its shader, cloned when its slot 6 says so;
    // unique when the other is (slot 30). True.
    bool copyFrom(const mgMesh& other) override;
    // slot 3: the /OPT:ICF `return false` (MA 0x0021cca0).
    bool setParameter(const float* value) override {
        (void)value;
        return false;
    }
    // slot 4 MA 0x000412b0: the old one released; the range becomes the
    // whole group (first 0, its count).
    bool setVertexData(VertexGroup* vertices) override;
    // slot 5 MA 0x000412f0: likewise for the indices.
    bool setIndexData(IndexList* indices) override;
    // slot 6 MA 0x00041330
    bool setMaterial(mgMaterialBase* material) override;
    // slot 7 MA 0x000415a0: a new shader replaces the old one (released);
    // the shader's FVF is looked at against the vertex group's (an assertion
    // the retail build reduced to the calls).
    bool setVertexShader(VertexShaderRef* shader) override;
    // slots 8-10 MA 0x00041360, 0x00041390, 0x000413c0: with a new reference.
    void vertexData(VertexGroup** out) const override;
    void indexData(IndexList** out) const override;
    void material(mgMaterialBase** out) const override;
    // slot 11 MA 0x00041500: with a new reference. True.
    bool vertexShader(VertexShaderRef** out) const override;
    // slot 12: the /OPT:ICF getter of +0x20 (MA 0x0002fbb0), the name's text.
    const char* name() const override { return m_name.c_str(); }
    // slot 13: the /OPT:ICF getter of +0x18 (MA 0x00070b30).
    std::int32_t type() const override { return m_type; }
    // slot 14 MA 0x000413f0: no statistics (0, 0).
    void cacheStats(float* out) const override;
    // slot 15 MA 0x00041410: the vertex group's bounding box made again
    // (VertexData::BuildBuffer); false without one.
    bool updateBounds() override;
    // slot 16 MA 0x00041430: the vertex group's bounding box; false without
    // one.
    bool bounds(Vec3* min, Vec3* max) const override;
    // slot 17 MA 0x00041450: the vertex group's count (0 without one).
    std::int32_t vertexCount() const override;
    // slot 18 MA 0x00041460: the vertices drawn, when inside the group.
    bool setVertexRange(std::int32_t first, std::int32_t count) override;
    // slots 19, 20: the /OPT:ICF getters of +0x38 and +0x3c (MA 0x0007b4c0,
    // 0x0006d9a0).
    std::int32_t firstVertex() const override { return m_firstVertex; }
    std::int32_t drawnVertexCount() const override { return m_drawnVertices; }
    // slot 21 MA 0x000414a0: the index list's count (0 without one).
    std::int32_t indexCount() const override;
    // slot 22 MA 0x000414b0
    bool setIndexRange(std::int32_t first, std::int32_t count) override;
    // slots 23, 24: the getters of +0x40 (MA 0x000414f0) and +0x44 (the
    // /OPT:ICF MA 0x0002d810).
    std::int32_t firstIndex() const override { return m_firstIndex; }
    std::int32_t drawnIndexCount() const override { return m_drawnIndices; }
    // slots 27-29: MA 0x0003c4e0, 0x0003c4f0, 0x0003c500 (and the interface's
    // MA 0x0003a200, 0x0003a210, 0x00040490)
    int refCount() const override { return RefCountedResource::refCount(); }
    void addRef() override { RefCountedResource::addRef(); }
    int release() override { return RefCountedResource::release(); }
    // slot 30 MA 0x000411f0 (and the interface's slot 7, MA 0x000416c0): a
    // mesh with a material is unique when it has a shader or its material is
    // unique; otherwise the resource's own flag decides.
    bool isUnique() const override;
    // slot 31 MA 0x00041520: the vertex shader (the group's FVF when there is
    // no shader reference; the reference's shader set otherwise, false when
    // it refuses), the stream, and the indices when there are some.
    virtual bool bind(xgfx::Device* device);
    // slot 32: draws (pure).
    virtual bool draw(xgfx::Device* device) = 0;
    // slot 33: what the renderer passes to the material's passes (the
    // /OPT:ICF `return 0`, MA 0x00105c20).
    virtual std::int32_t passParams() const { return 0; }

    // The resource interface. slot 4 MA 0x00041ab0 mgMesh::LoadFile: the
    // file's directory pushed, the file read as an INI and ParseIni.
    bool loadResource(const char* name) override;
    // slot 5: the /OPT:ICF `return true` (MA 0x00011690)
    bool unload() override { return true; }
    // slot 6 MA 0x00041220: slot 1's copy as a resource.
    bool cloneResource(CachedResource** out) override;

    // MA 0x000411c0: the vertex group, index list and material set (slots
    // 4-6). True.
    bool init(VertexGroup* vertices, IndexList* indices, mgMaterialBase* material);
    // MA 0x00041880 mgMesh::ParseIni: [mesh] name (optional), vertices,
    // faces and material (each " \"%[^\"]"), the vertex data and index data
    // found through the manager (FindOrLoad) and the material through the
    // renderer (slot 14), the material's uniqueness passed on, then the
    // optional shader (renderer slot 72). False when a key or a part is
    // missing.
    bool parseIni(fmt::IniFile& ini);

    MeshManager* manager() const { return m_manager; }
    void setName(std::string name) { m_name = std::move(name); }
    VertexGroup* vertices() const { return m_vertices; }
    IndexList* indices() const { return m_indices; }
    mgMaterialBase* currentMaterial() const { return m_material; }
    VertexShaderRef* shader() const { return m_shader; }
    // OpenMA: the order the meshes were made in (1 for the first one of the
    // process): the render queue's "by mesh" sort orders the meshes by it
    // where the original compares their addresses (RenderQueue.h).
    std::uint64_t serial() const { return m_serial; }

protected:
    friend class MeshManager;

    static std::uint64_t nextSerial();

    std::int32_t m_type = 0;              // +0x18
    MeshManager* m_manager;               // +0x1c
    std::string m_name;                   // +0x20
    VertexGroup* m_vertices = nullptr;    // +0x2c
    IndexList* m_indices = nullptr;       // +0x30
    mgMaterialBase* m_material = nullptr; // +0x34
    std::int32_t m_firstVertex = 0;       // +0x38
    std::int32_t m_drawnVertices = 0;     // +0x3c
    std::int32_t m_firstIndex = 0;        // +0x40
    std::int32_t m_drawnIndices = 0;      // +0x44
    VertexShaderRef* m_shader = nullptr;  // +0x48
    std::list<mgMesh*>::iterator m_node;  // +0x4c (the manager's list node)
    std::uint64_t m_serial;               // OpenMA (serial())
};

// Type 0, vtable 0x2eb248: an indexed triangle list.
class IndexedTriangleListMesh : public mgMesh {
public:
    // MA 0x00041bf0
    explicit IndexedTriangleListMesh(MeshManager* manager);
    // slot 0: MA 0x00041df0 (deleting; the interface's thunk MA 0x00041de0),
    // MA 0x00041c20
    ~IndexedTriangleListMesh() override = default;

    // slot 14 MA 0x00041c90 (a body without a Ghidra function): a simulated
    // vertex cache over the triangles: out[0] = the hits of a 15-entry FIFO
    // (shifted with a 14-byte memmove, as the original) per triangle, out[1]
    // = 0. The 3-entry LRU it keeps alongside is not used for the result.
    void cacheStats(float* out) const override;
    // slots 25, 26 MA 0x00041c40, 0x00041c70: the index count / 3, the drawn
    // index count / 3 (0 without indices).
    std::int32_t primitiveCount() const override;
    std::int32_t drawnPrimitiveCount() const override;
    // slot 32 MA 0x00041e10: the shader's Apply, then DrawIndexedVertices
    // (triangle list) of the drawn range.
    bool draw(xgfx::Device* device) override;
};

// Type 1, vtable 0x2eb4e8: an indexed triangle strip.
class IndexedTriangleStripMesh : public mgMesh {
public:
    // MA 0x00042260
    explicit IndexedTriangleStripMesh(MeshManager* manager);
    // slot 0: MA 0x00042300 (deleting; thunk MA 0x000422f0), MA 0x00042290
    ~IndexedTriangleStripMesh() override = default;

    // slot 14: MA 0x000413f0 (no statistics)
    void cacheStats(float* out) const override { mgMesh::cacheStats(out); }
    // slots 25, 26 MA 0x000422b0, 0x000422d0: the index counts - 2.
    std::int32_t primitiveCount() const override;
    std::int32_t drawnPrimitiveCount() const override;
    // slot 32 MA 0x00042320: DrawIndexedVertices (triangle strip).
    bool draw(xgfx::Device* device) override;
};

// Type 2, vtable 0x2eb440: an indexed line list, or a line strip when it has
// no indices.
class LineMesh : public mgMesh {
public:
    // MA 0x00042140
    explicit LineMesh(MeshManager* manager);
    // slot 0: MA 0x000421e0 (deleting; thunk MA 0x000421d0), MA 0x00042170
    ~LineMesh() override = default;

    // slot 25 MA 0x00042190: the index count / 2 (0 without indices).
    std::int32_t primitiveCount() const override;
    // slot 26 MA 0x000421b0: the drawn index count / 2, or the drawn vertex
    // count - 1 without indices.
    std::int32_t drawnPrimitiveCount() const override;
    // slot 32 MA 0x00042200: DrawVertices (line strip) from the first
    // vertex, or DrawIndexedVertices (line list).
    bool draw(xgfx::Device* device) override;
};

// Type 3, vtable 0x2eb398: a point list.
class PointMesh : public mgMesh {
public:
    // MA 0x00042090
    explicit PointMesh(MeshManager* manager);
    // slot 0: MA 0x000420f0 (deleting; thunk MA 0x000420e0), MA 0x000420c0
    ~PointMesh() override = default;

    // slots 25, 26: the /OPT:ICF `return 0` (MA 0x00105c20).
    std::int32_t primitiveCount() const override { return 0; }
    std::int32_t drawnPrimitiveCount() const override { return 0; }
    // slot 32 MA 0x00042110: DrawVertices (point list) of the drawn range.
    bool draw(xgfx::Device* device) override;
};

// Type 4, vtable 0x2eb2f0 (0x54 bytes): point sprites drawn with the
// embedded program 0x345cb0 (declaration 0x345d54).
class PointSpriteMesh : public mgMesh {
public:
    // MA 0x00041e90: the parameter 1.0f; the shader reference made from the
    // declaration and program (renderer slot 71) held directly.
    explicit PointSpriteMesh(MeshManager* manager);
    // slot 0: MA 0x00041f10 (deleting; thunk MA 0x00041e80), MA 0x00041e50
    ~PointSpriteMesh() override = default;

    // slot 3 MA 0x00041e70: the value kept at +0x50 (nothing reads it). True.
    bool setParameter(const float* value) override;
    // slots 25, 26: the /OPT:ICF `return 0` (MA 0x00105c20).
    std::int32_t primitiveCount() const override { return 0; }
    std::int32_t drawnPrimitiveCount() const override { return 0; }
    // slot 31 MA 0x00041ff0: c0-c3 = transpose(D3DTS_WORLD * the active
    // camera's view-projection, renderer slot 70), c80 = (0.5, 1, 0, 0), then
    // mgMesh's bind and the stream set again.
    bool bind(xgfx::Device* device) override;
    // slot 32 MA 0x00041f30: lighting off, point sprites and point scaling
    // on, the shader's Apply, c4 = (display height, 0, 0, 1), DrawVertices
    // (point list) of the drawn range, the two point states off again.
    bool draw(xgfx::Device* device) override;
    // slot 33 MA 0x0003a170: 3.
    std::int32_t passParams() const override { return 3; }

    float parameter() const { return m_parameter; }

private:
    float m_parameter = 1.0f; // +0x50
};

} // namespace ma::engine
