#pragma once

// The root of the engine's reference-counted resources (vtable 0x2e9a94, 4
// slots; vtables map 7.4 and 8.1): fonts and text tables, meshes, vertex
// shader references, the camera controller, and (as a secondary interface
// at +4) textures and vertex and index data. Its constructors sit in
// SerializeObj's translation unit, which is why the map once gave AddRef and
// Release to SerializeObj; no RuntimeClass vtable holds them.
//
// A resource starts with no reference; Release deletes it when the count
// drops below one, so a resource must be allocated with new.

namespace ma::engine {

class RefCountedResource {
public:
    // MA 0x0002d760: the count 0.
    RefCountedResource() = default;
    RefCountedResource(const RefCountedResource&) = delete;
    RefCountedResource& operator=(const RefCountedResource&) = delete;

    // slot 0: the scalar deleting destructor, MA 0x0002d7b0 (body
    // MA 0x0002d7a0).
    virtual ~RefCountedResource() = default;
    // slot 1 (+0x04) MA 0x0006b910: the count (an identical-code folded
    // `mov eax, [ecx+4]` the map names MoeSystem::GetLibrary).
    virtual int refCount() const { return m_refCount; }
    // slot 2 (+0x08) MA 0x0002d770 (named SerializeObj::AddRef).
    virtual void addRef();
    // slot 3 (+0x0c) MA 0x0002d780 (named SerializeObj::Release): one
    // reference fewer; below one the object deletes itself. Returns the new
    // count.
    virtual int release();

private:
    int m_refCount = 0; // +0x04
};

} // namespace ma::engine
