#pragma once

// Index data (render map 8.1; census map 4.4): the abstract index list
// (vtable 0x2eb020, 8 slots, all pure but the destructor) the renderer and
// the meshes hold, and its one implementation, IndexData (vtable 0x2eb090
// with the cached-resource interface at +0x04, vtable 0x2eb070; 0x2c bytes):
// 16-bit indices in a D3D index buffer, loaded from the .geomFace files
// (ChunkIO 'INDX', or the text form [face info]).
//
// Index lists belong to the mesh manager, whose list at +0x10 they join
// when made and leave when deleted.

#include "engine/render/ResourceCache.h"

#include <cstddef>
#include <cstdint>
#include <list>
#include <memory>
#include <span>

namespace ma::fmt {
class ChunkReader;
class IniFile;
} // namespace ma::fmt

namespace ma::xgfx {
class Device;
class IndexBuffer;
} // namespace ma::xgfx

namespace ma::engine {

class MeshManager;

namespace mem {
struct Heap;
}

// The "GraphRend\Geometry\Indices\IndexList" heap (0x3679b4, made on first
// use with the flag 0x1000): index lists are charged to it.
mem::Heap* indexListHeap();
// The "GraphRend\Geometry\Indices\IndexData" heap (0x3679b8, made by the
// constructor): the index buffers' bytes are charged to it.
mem::Heap* indexDataHeap();

class IndexList {
public:
    // MA 0x00040ba0 (and the unwinding's)
    IndexList() = default;
    // slot 0: MA 0x00040bb0 (deleting)
    virtual ~IndexList() = default;
    IndexList(const IndexList&) = delete;
    IndexList& operator=(const IndexList&) = delete;

    // slot 1: the number of indices.
    virtual std::int32_t count() const = 0;
    // slot 2: the indices copied from `indices`.
    virtual bool setData(const std::uint16_t* indices) = 0;
    // slot 3: the indices (null when locked already).
    virtual std::uint16_t* lock() = 0;
    // slot 4
    virtual bool unlock() = 0;
    // slots 5-7: the reference count of its resource interface (+4).
    virtual int refCount() const = 0;
    virtual void addRef() = 0;
    virtual int release() = 0;
};

class IndexData : public IndexList, public CachedResource {
public:
    // MA 0x00040e30 IndexData::IndexData: empty, in the manager's list
    // (the IndexData heap made first).
    explicit IndexData(MeshManager* owner);
    // slot 0: MA 0x00041060 (deleting; the interface's thunk MA 0x00040ed0),
    // MA 0x00040ee0: out of the manager's list, the buffer released and its
    // bytes taken off the IndexData heap.
    ~IndexData() override;

    // The memory comes from the C++ allocator; the instance is charged to
    // indexListHeap() (MA 0x00039750, 0x00039a20 allocate it there).
    static void* operator new(std::size_t size);
    static void operator delete(void* p) noexcept;

    // slot 1: the /OPT:ICF getter of +0x1c (MA 0x0002fbd0)
    std::int32_t count() const override { return m_count; }
    // slot 2 MA 0x00040c30: count * 2 bytes into the buffer (not locked).
    bool setData(const std::uint16_t* indices) override;
    // slot 3 MA 0x00040c60
    std::uint16_t* lock() override;
    // slot 4 MA 0x00040c80
    bool unlock() override;
    // slots 5-7: MA 0x0003c4e0, 0x0003c4f0, 0x0003c500
    int refCount() const override { return RefCountedResource::refCount(); }
    void addRef() override { RefCountedResource::addRef(); }
    int release() override { return RefCountedResource::release(); }

    // The resource interface. slot 4 MA 0x00041080 IndexData::LoadFile: the
    // file opened (flags 9); a ChunkIO file goes to LoadBinary, anything
    // else to the text form (Load, which opens the file again by name).
    bool loadResource(const char* name) override;
    // slot 5: the /OPT:ICF `return true` (MA 0x00011690)
    bool unload() override { return true; }
    // slot 6: the /OPT:ICF `return false` (MA 0x0021cca0)
    bool cloneResource(CachedResource** out) override {
        (void)out;
        return false;
    }

    // MA 0x00040bd0 IndexData::Create(count, indices, device): once; a D3D
    // index buffer of count * 2 bytes, the indices copied in when given
    // (slot 2), the bytes charged to the IndexData heap. False when made
    // already or when the device cannot make the buffer.
    bool create(std::int32_t count, const std::uint16_t* indices, xgfx::Device* device);
    // MA 0x00040ca0: the buffer as the device's indices (base vertex 0). True.
    bool setIndices(xgfx::Device* device);

    // MA 0x00040cb0 IndexData::LoadBinary: 'INDX', 'vidx' (u8 version 1),
    // 'nidx' (the count), 'data' read into the locked buffer (the original
    // copies the whole payload; OpenMA stops at the buffer's size).
    bool loadBinary(fmt::ChunkReader& reader, xgfx::Device* device);
    // MA 0x00040f80 IndexData::Load: the text form, [face info] num_faces
    // (count = faces * 3), then [faces] (ParseFaces, whose result is not
    // looked at). True once the count was read.
    bool loadText(std::span<const std::byte> file, xgfx::Device* device);
    // MA 0x00040d80 IndexData::ParseFaces: count / 3 lines " %i, %i, %i"
    // after [faces] into `out` (each value cut to 16 bits). False at the
    // first bad line or without the section.
    static bool parseFaces(fmt::IniFile& ini, std::int32_t count, std::uint16_t* out);

    bool created() const { return m_created; }
    bool locked() const { return m_locked; }
    xgfx::IndexBuffer* buffer() const { return m_buffer.get(); }
    // The indices (what DrawIndexedVertices reads after SetIndices).
    const std::uint16_t* indices() const;
    MeshManager* manager() const;
    std::uint32_t unknown20() const { return m_unknown20; }

private:
    bool m_created = false;                      // +0x18
    bool m_locked = false;                       // +0x19
    std::int32_t m_count = 0;                    // +0x1c
    std::uint32_t m_unknown20 = 0;               // +0x20 (set to 0 by the constructor, not read)
    std::unique_ptr<xgfx::IndexBuffer> m_buffer; // +0x24 (D3DIndexBuffer*)
    std::list<IndexData*>::iterator m_node;      // +0x28 (the manager's list node)
};

} // namespace ma::engine
