#pragma once

// MarkerInfo (MoeClassInfo 0x0034d97c, 0x80 bytes, primary vtable 0x00310478
// with 21 slots, property interface 0x00310470, message receiver 0x00310468;
// unit G27, local/re/maps/gameobj.md 4.6): the level's "Marker List", named
// positions the editor placed (m_pos%d, mname%d). Nothing in the game reads
// them back; the entity is kept for its data.
//
// Every slot but 1, 4 and 20 is MoeEntity's or a copy of it: 2 MA 0x00070e90
// (Validate), 3 MA 0x00070d30 ("true"), 7 MA 0x00127c00 (nothing), 9 MA
// 0x00070d10 (MoeEntity's Activate), 10 MA 0x00070d20 (nothing), 11 MA
// 0x001433e0 ("true"), 14 MA 0x0006e430 (MoeEntity's CopyFrom: the markers
// are not copied). Slots 16-18 (MA 0x0017c6a0, 0x00070d60, 0x00070d70) are
// the editor's.

#include "core/Math.h"
#include "engine/moe/MoeEntity.h"

#include <memory>
#include <string>
#include <vector>

namespace ma::game {

class MarkerInfo : public engine::MoeEntity {
public:
    // One marker (0x18 bytes).
    struct Marker {
        Vec3 position;    // +0x00 m_pos%d
        std::string name; // +0x0c mname%d
    };

    // MA 0x0017c880 (unnamed; the constructor, inlined in Create): no
    // markers; flag 0x80 cleared.
    MarkerInfo();
    // MA 0x0017cad0 MarkerInfo::Create (0x80 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 (+0x04) MA 0x0017cbb0 MarkerInfo::ScalarDeletingDtor, MA
    // 0x0017c8c0 (the destructor: the markers freed, MA 0x0017c740, then
    // MoeEntity's).
    ~MarkerInfo() override;
    // slot 4 (+0x10) MA 0x0017c690: "Markers".
    const char* typeName() const override;
    // slot 20 (+0x50) MA 0x0017c680 MarkerInfo::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // +0x20 slot 0 MA 0x0017cdb0 MarkerInfo::SaveProperties: NumMarkers
    // (uint32), then m_pos%d (vec3) and mname%d (string) for each; then
    // MoeEntity's default (MA 0x00071750, true).
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1 MA 0x0017d1b0 MarkerInfo::LoadProperties: the markers
    // erased (MA 0x0017d160), then NumMarkers markers appended, the name
    // empty by default. OpenMA: a missing m_pos%d gives zero (the original's
    // default is whatever its stack holds there).
    bool loadProperties(const moe::PropertyBag& bag) override;

    const std::vector<Marker>& markers() const { return m_markers; }
    std::vector<Marker>& markers() { return m_markers; }

protected:
    // +0x74: STLport's vector machinery for the 0x18-byte records (MA
    // 0x0017c6b0, 0x0017c700, 0x0017c710, 0x0017c810, 0x0017cbd0 the insert
    // with its unwind funclet 0x0017ccfb, 0x0017cd30 the copy, 0x0017d160 the
    // erase) is std::vector's.
    std::vector<Marker> m_markers;
};

} // namespace ma::game
