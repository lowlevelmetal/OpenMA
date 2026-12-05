#pragma once

// The spatial database interface (vtable 0x31aa04, 11 slots; scene map
// section 8): the scene files its nodes' culling spheres in it and asks it
// which nodes a frustum, a sphere, a ray or another node may touch. The
// world uses the loose quadtree (LQTSDS), the front end's 3D widgets the
// list (DummySDS). Objects are opaque pointers (scene nodes, path-graph
// entries); the results come back as those pointers in a vector, in the
// order the database walks them, which is the order the scene submits its
// nodes for drawing. The parity record is docs/parity/E18-spatial.md.

#include "core/Geometry.h"
#include "core/Vector.h"
#include "engine/spatial/QuadHeap.h"

#include <cstdint>
#include <string>
#include <vector>

namespace ma::engine {

struct Frustum;

// What Insert returns and the other calls take back: the filed object first.
struct SdsHandle {
    void* object = nullptr; // +0x00
};

// LQTSDS's handle, 0x1c bytes (a MemPool of 256 per block on
// "SDS\SDSLQTHandle" in the original).
struct LQTHandle : SdsHandle {
    QuadHeapRef cell;    // +0x04 heap, +0x08 index, +0x0c level
    float x = 0.0f;      // +0x10
    float z = 0.0f;      // +0x14
    float radius = 0.0f; // +0x18
};

// Insert's flags.
inline constexpr std::uint32_t kSdsStatic = 0x2; // file at the root, whatever the size

class SDS {
public:
    // slot 0 (+0x00) MA 0x00203210 (unnamed): the interface's destructor.
    virtual ~SDS() = default;
    // slot 1 (+0x04): files `object` with its sphere; the handle stays valid
    // until Remove (or the database's destruction).
    virtual SdsHandle* insert(void* object, const Vec3& center, float radius, std::uint32_t flags) = 0;
    // slot 2 (+0x08): unfiles and frees the handle.
    virtual bool remove(SdsHandle* handle) = 0;
    // slot 3 (+0x0c): the object moved or changed size.
    virtual bool update(SdsHandle* handle, const Vec3& center, float radius) = 0;
    // slot 4 (+0x10)
    virtual int queryFrustum(const Frustum& frustum, std::vector<void*>& out) const = 0;
    // slot 5 (+0x14)
    virtual int querySphere(const Vec3& center, float radius, std::vector<void*>& out) const = 0;
    // slot 6 (+0x18)
    virtual int queryRay(const Ray& ray, float length, std::vector<void*>& out) const = 0;
    // slot 7 (+0x1c): the objects near a filed one, not counting it.
    virtual int queryHandle(const SdsHandle* handle, std::vector<void*>& out) const = 0;
    // slot 8 (+0x20)
    virtual int queryAll(std::vector<void*>& out) const = 0;
    // slot 9 (+0x24): the original's size in bytes.
    virtual int memoryUsage() const = 0;
    // slot 10 (+0x28): a statistics text.
    virtual std::string stats() const = 0;
};

} // namespace ma::engine
