#pragma once

// Vertex data (render map 8.1; census map 4.3): the abstract vertex group
// (vtable 0x2eaf54, 10 slots, all pure but the destructor) the renderer and
// the meshes hold, and its one implementation, VertexData (vtable 0x2eaf9c
// with the cached-resource interface at +0x04, vtable 0x2eaf7c; 0x50
// bytes), which keeps the vertices in a buffer of the vertex buffer pool
// (the static object 0x367918, VertexBufferPool.h) and loads the .geomVert files
// (ChunkIO 'VERS', or the text form [vertex info]).
//
// Vertex groups belong to the mesh manager (MeshManager, MA 0x00039e30),
// whose list at +0x0c they join when made and leave when deleted.

#include "core/Vector.h"
#include "engine/core/ResourceCache.h"
#include "engine/render/VertexBufferPool.h"

#include <cstddef>
#include <cstdint>
#include <list>
#include <span>

namespace ma::fmt {
class ChunkReader;
class IniFile;
} // namespace ma::fmt

namespace ma::xgfx {
class Device;
class VertexBuffer;
} // namespace ma::xgfx

namespace ma::engine {

class MeshManager;

namespace mem {
struct Heap;
}

// The "GraphRend\Geometry\Vertices\VertexGroup" heap (0x367914, made on
// first use with the flag 0x1000): vertex groups are charged to it.
mem::Heap* vertexGroupHeap();

class VertexGroup {
public:
    // MA 0x00040150 (and the unwinding's)
    VertexGroup() = default;
    // slot 0: MA 0x00040160 (deleting)
    virtual ~VertexGroup() = default;
    VertexGroup(const VertexGroup&) = delete;
    VertexGroup& operator=(const VertexGroup&) = delete;

    // slot 1: the vertices copied from `data` (count * stride bytes).
    virtual bool setData(const void* data) = 0;
    // slot 2: the vertex memory (null when locked already); flags 1 read,
    // 2 write.
    virtual void* lock(std::uint32_t flags) = 0;
    // slot 3
    virtual bool unlock() = 0;
    // slot 4: the engine's FVF flags (engine/render/mgVertexShader.h fvf::).
    virtual std::uint32_t fvf() const = 0;
    // slot 5: the number of vertices.
    virtual std::int32_t count() const = 0;
    // slot 6: the bytes of a vertex.
    virtual std::int32_t stride() const = 0;
    // slots 7-9: the reference count of its resource interface (+4).
    virtual int refCount() const = 0;
    virtual void addRef() = 0;
    virtual int release() = 0;
};

class VertexData : public VertexGroup, public CachedResource {
public:
    // MA 0x000406e0: empty, in the manager's list.
    explicit VertexData(MeshManager* owner);
    // slot 0: MA 0x00040770 (deleting; the interface's thunk MA 0x00040480),
    // MA 0x000403e0: out of the manager's list, the buffer unlocked and given
    // back to the pool.
    ~VertexData() override;

    // The memory comes from the C++ allocator; the instance is charged to
    // vertexGroupHeap() (MA 0x00039750, 0x000398f0 allocate it there).
    static void* operator new(std::size_t size);
    static void operator delete(void* p) noexcept;

    // slot 1 MA 0x00040300
    bool setData(const void* data) override;
    // slot 2 MA 0x000402a0: the pool's Lock of the buffer (MA 0x00045ac0).
    void* lock(std::uint32_t flags) override;
    // slot 3 MA 0x000402d0
    bool unlock() override;
    // slot 4: the /OPT:ICF getter of +0x20 (MA 0x0002fbb0)
    std::uint32_t fvf() const override { return m_flags; }
    // slot 5: the /OPT:ICF getter of +0x28 (MA 0x000c6eb0)
    std::int32_t count() const override { return m_count; }
    // slot 6: the /OPT:ICF getter of +0x2c (MA 0x0006d530)
    std::int32_t stride() const override { return m_stride; }
    // slots 7-9: MA 0x0003c4e0, 0x0003c4f0, 0x0003c500 (and the interface's
    // MA 0x0003a200, 0x0003a210, 0x00040490)
    int refCount() const override { return RefCountedResource::refCount(); }
    void addRef() override { RefCountedResource::addRef(); }
    int release() override { return RefCountedResource::release(); }

    // The resource interface. slot 4 MA 0x00040a80 VertexData::LoadFile:
    // the file opened (flags 9); a ChunkIO file goes to LoadBinary, anything
    // else is read again from the start as the text form (Load).
    bool loadResource(const char* name) override;
    // slot 5: the /OPT:ICF `return true` (MA 0x00011690)
    bool unload() override { return true; }
    // slot 6: the /OPT:ICF `return false` (MA 0x0021cca0): no copies.
    bool cloneResource(CachedResource** out) override {
        (void)out;
        return false;
    }

    // MA 0x00040790 VertexData::Create(flags, count, data, device): once;
    // the flags, their D3D FVF (FVFFlagsToD3DFVF), the stride and count, a
    // buffer of count * stride bytes from the pool, the data copied in when
    // given (slot 1). False when made already.
    bool create(std::uint32_t flags, std::int32_t count, const void* data, xgfx::Device* device);
    // MA 0x00040180 VertexData::BuildBuffer: the bounding box of the
    // positions (each vertex's first three floats), read through a lock (1).
    // False before create.
    bool buildBuffer();
    // MA 0x00040340: the bounding box (min, max). True.
    bool bounds(Vec3* min, Vec3* max) const;
    // MA 0x000404a0: the buffer as stream 0 (D3DDevice_SetStreamSource with
    // the stride). True.
    bool setStream(xgfx::Device* device);
    // MA 0x00040380 VertexData::GetStride: the stride of the flags (12
    // position, 12 normal, 4 diffuse, 4 specular, 4 rhw, 8, 16, 24 and 32 for
    // the UV flags 0x1000-0x8000, 4 point size).
    static std::int32_t strideOf(std::uint32_t flags);

    // MA 0x00040800 VertexData::LoadBinary: 'VERS', 'info' (version 3, the
    // count, the flags and the bounding box), then 'data' read into the
    // locked buffer. The original copies the whole payload; OpenMA stops at
    // the buffer's size.
    bool loadBinary(fmt::ChunkReader& reader, xgfx::Device* device);
    // MA 0x000408e0 VertexData::Load: the text form, [vertex info] num_verts
    // and flags, then [points], [normals], [uv1], [uv2] into the buffer, and
    // BuildBuffer. Returns true whatever happened, as the original does.
    bool loadText(std::span<const std::byte> file, xgfx::Device* device);
    // MA 0x000404c0 VertexData::ParseFlags: the "flags" key as FVF flag names.
    static bool parseFlags(fmt::IniFile& ini, std::uint32_t* flags);
    // MA 0x00040500 VertexData::ParsePoints, MA 0x000405a0
    // VertexData::ParseNormals: the section's lines as " %f, %f, %f" into
    // `count` vertices `stride` bytes apart. False at the first bad line.
    static bool parsePoints(fmt::IniFile& ini, std::int32_t count, std::byte* out, std::int32_t stride);
    static bool parseNormals(fmt::IniFile& ini, std::int32_t count, std::byte* out, std::int32_t stride);
    // MA 0x00040640 VertexData::ParseUVs: "[uv<set>]" lines as " %f, %f".
    static bool parseUvs(fmt::IniFile& ini, std::int32_t set, std::int32_t count, std::byte* out,
                         std::int32_t stride);

    bool created() const { return m_created; }
    bool locked() const { return m_locked; }
    std::uint32_t d3dFvf() const { return m_d3dFvf; }
    VertexBufferPool::Buffer* buffer() const { return m_buffer; }
    MeshManager* manager() const;

private:
    friend class MeshManager;

    bool m_created = false;                       // +0x1c
    bool m_locked = false;                        // +0x1d
    std::uint32_t m_flags = 0;                    // +0x20
    std::uint32_t m_d3dFvf = 0;                   // +0x24
    std::int32_t m_count = 0;                     // +0x28
    std::int32_t m_stride = 0;                    // +0x2c
    Vec3 m_min;                                   // +0x30
    Vec3 m_max;                                   // +0x3c
    VertexBufferPool::Buffer* m_buffer = nullptr; // +0x48 (the pool's D3DVertexBuffer)
    std::list<VertexData*>::iterator m_node;      // +0x4c (the manager's list node)
};

} // namespace ma::engine
