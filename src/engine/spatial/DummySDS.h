#pragma once

// The list spatial database (vtable 0x31aa30, MA 0x00203240-0x002034e5): the
// front end's 3D widgets use it (SceneMgr::InitWithDummySDS). Every query
// returns every object; nothing is tested. The parity record is
// docs/parity/E18-spatial.md.

#include "engine/spatial/SDS.h"

#include <list>
#include <memory>
#include <string>
#include <vector>

namespace ma::engine {

class DummySDS final : public SDS {
public:
    // MA 0x002032e0 DummySDS::DummySDS: an empty list.
    DummySDS();
    // MA 0x00203330 DummySDS::~DummySDS, 0x002033b0 the scalar deleting
    // dtor: clears the list (MA 0x0004b900, an STLport list clear that the
    // analysis calls SceneMgr::ClearCameraList, and 0x00052960).
    ~DummySDS() override;

    // slot 1 MA 0x002033d0 DummySDS::Insert: appends the object and returns
    // a new handle {object, 0}.
    SdsHandle* insert(void* object, const Vec3& center, float radius, std::uint32_t flags) override;
    // slot 2 MA 0x00203290 DummySDS::Remove: unlinks the first entry holding
    // the handle's object and frees the handle; false (and the handle kept)
    // when the object is not in the list.
    bool remove(SdsHandle* handle) override;
    // slot 3 MA 0x00203230 (the shared "return true" stub)
    bool update(SdsHandle* handle, const Vec3& center, float radius) override;
    // slot 4 MA 0x00203240 DummySDS::QueryFrustum: QueryAll (through the
    // vtable).
    int queryFrustum(const Frustum& frustum, std::vector<void*>& out) const override;
    // slots 5 and 6 MA 0x00203250 DummySDS::QuerySphere: QueryAll (through
    // the vtable).
    int querySphere(const Vec3& center, float radius, std::vector<void*>& out) const override;
    int queryRay(const Ray& ray, float length, std::vector<void*>& out) const override;
    // slot 7 MA 0x00203490 DummySDS::QueryExcluding: every object but the
    // handle's.
    int queryHandle(const SdsHandle* handle, std::vector<void*>& out) const override;
    // slot 8 MA 0x002034b0 DummySDS::QueryAll: every non-null object.
    int queryAll(std::vector<void*>& out) const override;
    // slot 9 MA 0x00203260 DummySDS::GetMemoryUsage: 0xc per entry + 8.
    int memoryUsage() const override;
    // slot 10 MA 0x002034c0 DummySDS::GetStats: "Dummy SDS. No stats."
    std::string stats() const override;

    // MA 0x00203420 DummySDS::Collect: the list's objects in order, those
    // equal to `exclude` left out.
    int collect(std::vector<void*>& out, const void* exclude) const;

private:
    std::list<void*> m_objects; // +0x04
    // OpenMA: the handles Insert gives out, freed by Remove or with the
    // database (the original leaves those never removed allocated).
    std::vector<std::unique_ptr<SdsHandle>> m_handles;
};

} // namespace ma::engine
