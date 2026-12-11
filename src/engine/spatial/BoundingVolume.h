#pragma once

// The collision and culling volumes of the scene nodes (scene map section
// 3.3): the abstract BoundingVolume (vtable 0x2eba88, called "Sphere" in the
// analysis before), SphereVolume (0x31a638, 0x24 bytes), OBBVolume
// (0x31a650, 0x94 bytes) and CompoundVolume (0x31a620, 0x20 bytes). Each
// keeps a world bounding sphere at +0x04 that Transform refreshes; the
// local shape is what the .bv file gave. Code MA 0x001f8680-0x001fb720
// (CompoundVolume's members below 0x001f8a80 are listed under core in
// units.json, which left them to the volumes). The parity record is
// docs/parity/E18-spatial.md.

#include "core/Geometry.h"
#include "core/Matrix.h"
#include "core/Vector.h"
#include "engine/spatial/Sphere.h"

#include <cstddef>
#include <memory>
#include <vector>

namespace ma::engine {

class BoundingVolume;

// The volume kinds (slot 3).
enum class VolumeKind : int {
    Sphere = 0,
    Obb = 1,
    Compound = 2,
};

// One contact the volume test (slot 4) reports: a direction from the tested
// volume towards the other (or the box face normal) and the volume it names.
// 16 bytes in the original (three floats and a pointer).
struct VolumeContact {
    Vec3 direction;                         // +0x00
    const BoundingVolume* volume = nullptr; // +0x0c
};

class BoundingVolume {
public:
    // slot 0 (+0x00) MA 0x0004c7b0 BoundingVolume::`scalar deleting dtor'
    // (the base destructor's body is MA 0x001fb430, which only resets the
    // vtable).
    virtual ~BoundingVolume() = default;

    // MA 0x0004c750 Volume::operator new: every volume is allocated on the
    // "Math\Volume" heap, created on first use with the flag 0x1000
    // (engine/scene/VolumeHeap.h).
    static void* operator new(std::size_t size);
    static void operator delete(void* p) noexcept;

    // slot 1 (+0x04): a new volume of the same shape from the local shape.
    virtual std::unique_ptr<BoundingVolume> clone() const = 0;
    // slot 2 (+0x08): places the local shape with the node's world matrix
    // and refreshes the world bounding sphere.
    virtual void transform(const Mat44& world) = 0;
    // slot 3 (+0x0c)
    virtual VolumeKind kind() const = 0;
    // slot 4 (+0x10): tests this volume against `other`. `precise` 0 tests
    // the bounding spheres only. A volume of a simpler kind than `other`
    // hands the test to `other` with `flip` toggled, so the contacts always
    // read from the caller's side. Appends to `contacts` (when given) and
    // returns the number of hits (0 or 1, more for a compound).
    virtual int intersect(const BoundingVolume& other, int precise, std::vector<VolumeContact>* contacts,
                          bool flip) const = 0;
    // slot 5 (+0x14): a ray against the volume: 0 miss, 1 entering at *t, 2
    // starting inside (leaving at *t); *normal the surface normal there.
    virtual int intersectRay(const Ray& ray, float* t, Vec3* normal) const = 0;

    // MA 0x001fa7a0 (unnamed): merges other's world sphere into this one's
    // (Sphere::Merge). Returns true.
    bool mergeBounds(const BoundingVolume& other);

    // The world bounding sphere. The scene nodes write the one of the
    // SphereVolume they embed directly (SceneNode::UpdateBounds, MA
    // 0x0004d1f0).
    const Sphere& bounds() const { return m_bounds; }
    Sphere& bounds() { return m_bounds; }

protected:
    BoundingVolume() = default;
    BoundingVolume(const BoundingVolume&) = default;
    BoundingVolume& operator=(const BoundingVolume&) = default;

    Sphere m_bounds; // +0x04 world bounding sphere
};

// SphereVolume and OBBVolume share their scalar deleting destructor, MA
// 0x001fa810 (unnamed), which runs the base destructor 0x001fb430.
class SphereVolume final : public BoundingVolume {
public:
    // MA 0x001fa8d0 SphereVolume::SphereVolumeDefault: the local sphere at the
    // origin with radius 0.0002f, the world sphere a copy.
    SphereVolume();
    // MA 0x001fa7c0 SphereVolume::SphereVolume: local and world spheres both
    // `local`.
    explicit SphereVolume(const Sphere& local);

    // slot 1 MA 0x001fa830: a new SphereVolume of the local sphere.
    std::unique_ptr<BoundingVolume> clone() const override;
    // slot 2 MA 0x001fa740: world centre = local centre through the matrix
    // (Matrix4::TransformPoint), world radius = local radius (no scale).
    void transform(const Mat44& world) override;
    // slot 3 MA 0x00105c20 (the shared "return 0" stub)
    VolumeKind kind() const override { return VolumeKind::Sphere; }
    // slot 4 MA 0x001fab50: any other kind takes the test (flip toggled);
    // two spheres test their world spheres (MA 0x001f8eb0) whatever
    // `precise` says. A hit appends {other - this, other}, or {this - other,
    // this} when flipped.
    int intersect(const BoundingVolume& other, int precise, std::vector<VolumeContact>* contacts,
                  bool flip) const override;
    // slot 5 MA 0x001fa780: the ray against the world sphere (MA 0x001f8f00).
    int intersectRay(const Ray& ray, float* t, Vec3* normal) const override;

    const Sphere& local() const { return m_local; }
    // The local sphere alone (the world one is the next transform's): the
    // light nodes' glow bounds write +0x14 directly (MA 0x0005bc90, unit E10).
    void setLocal(const Sphere& local) { m_local = local; }

private:
    Sphere m_local; // +0x14 the sphere of the .bv file
};

class OBBVolume final : public BoundingVolume {
public:
    // MA 0x001fb320 OBBVolume::OBBVolume: world and local boxes both `box`,
    // the world sphere at its centre with radius float(Math::FastLength3 of
    // the half extents).
    explicit OBBVolume(const Obb& box);

    // slot 1 MA 0x001fb440: a new OBBVolume of the local box.
    std::unique_ptr<BoundingVolume> clone() const override;
    // slot 2 MA 0x001fb2d0: world box = local box through the matrix (MA
    // 0x001f75f0 OBB::Transform), then the world sphere as in the
    // constructor.
    void transform(const Mat44& world) override;
    // slot 3 MA 0x001fae00 (the shared "return 1" stub)
    VolumeKind kind() const override { return VolumeKind::Obb; }
    // slot 4 MA 0x001fb4f0: a compound takes the test (flip toggled).
    // precise < 1: world spheres (MA 0x001f8eb0); else against a sphere MA
    // 0x001f9380, against a box OBB::Intersects (MA 0x001f76c0). A hit
    // appends, when contacts are wanted: for the sphere tests {this - other,
    // other} or, flipped, {other - this, this}; for two boxes the face
    // normal of the other box towards this centre with the other box, or,
    // flipped, this box's face normal towards the other's centre with this
    // box (MA 0x001fae10).
    int intersect(const BoundingVolume& other, int precise, std::vector<VolumeContact>* contacts,
                  bool flip) const override;
    // slot 5 MA 0x001fb2b0: the ray against the world box (MA 0x001f9cf0).
    int intersectRay(const Ray& ray, float* t, Vec3* normal) const override;

    // MA 0x001fae10 (unnamed): the mean of the world box's face normals that
    // face `point` (for each axis +axis when the point is beyond the + face,
    // else -axis when beyond the - face); the offset point - centre when no
    // face does. The x sum stays on the x87 stack, y and z are spilled; the
    // mean multiplies by 1/count (x unrounded, y and z rounded).
    Vec3 faceNormalToward(const Vec3& point) const;

    const Obb& world() const { return m_world; }
    const Obb& local() const { return m_local; }
    // The local box written from outside (MAMech's hit box follows its torso,
    // MA 0x000f2fe0 through MA 0x000ef540, the box's copy).
    void setLocal(const Obb& box) { m_local = box; }

private:
    // The original's boxes carry a vtable (0x2eba0c) at +0x14 and +0x54.
    Obb m_world; // +0x18 (box +0x14)
    Obb m_local; // +0x58 (box +0x54)
};

class CompoundVolume final : public BoundingVolume {
public:
    // MA 0x001f8a80 CompoundVolume::CompoundVolume: no parts; the world
    // sphere from UpdateBounds (radius 0.0002f at the origin).
    CompoundVolume();
    // MA 0x001f8ad0 (unnamed) and the scalar deleting dtor MA 0x001f8bb0:
    // deletes each part in order.
    ~CompoundVolume() override;

    // MA 0x001f8bd0 CompoundVolume::Add: appends a part (owned) and merges its
    // world sphere into this one's.
    void add(std::unique_ptr<BoundingVolume> part);
    // MA 0x001f8830 (unnamed): part i, or null past the end.
    const BoundingVolume* part(int i) const;
    int partCount() const { return static_cast<int>(m_parts.size()); }

    // MA 0x001f8860 (unnamed): the world sphere from the parts': the first
    // part's merged with the others', or radius 0.0002f at the origin with
    // no parts.
    void updateBounds();

    // slot 1 MA 0x001f8c30: a new compound holding each part's clone, each
    // clone's sphere merged into the new compound's (which starts as the
    // empty compound's, so the clone's sphere also encloses that).
    std::unique_ptr<BoundingVolume> clone() const override;
    // slot 2 MA 0x001f8690: no parts: the 0.0002f sphere at the origin,
    // moved by the matrix; otherwise each part transformed, the first part's
    // sphere copied and the others merged.
    void transform(const Mat44& world) override;
    // slot 3 MA 0x001f8680
    VolumeKind kind() const override { return VolumeKind::Compound; }
    // slot 4 MA 0x001f8740: the sum of every part's test with the same
    // arguments.
    int intersect(const BoundingVolume& other, int precise, std::vector<VolumeContact>* contacts,
                  bool flip) const override;
    // slot 5 MA 0x001f8790: every part's ray test; a hit replaces the best
    // when there is none yet, when it starts inside (2) and the best does not
    // (1), or when it is of the same kind and nearer. *t starts at 1e38.
    int intersectRay(const Ray& ray, float* t, Vec3* normal) const override;

private:
    std::vector<std::unique_ptr<BoundingVolume>> m_parts; // +0x14 vector<BoundingVolume*>
};

} // namespace ma::engine
