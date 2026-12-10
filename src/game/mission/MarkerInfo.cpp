#include "game/mission/MarkerInfo.h"

#include "engine/bootstrap/Registry.h"
#include "game/mission/PropertyHelpers.h"
#include "moe/PropertyBag.h"

#include <format>

namespace ma::game {

using engine::MoeEntity;
using mission_detail::cString;
using moe::Variant;

// MA 0x0017c880 (the constructor)
MarkerInfo::MarkerInfo() {
    m_flags &= ~engine::moe_flag::Templated;
}

// MA 0x0017cad0 MarkerInfo::Create
std::unique_ptr<MoeEntity> MarkerInfo::create() {
    return std::make_unique<MarkerInfo>();
}

// MA 0x0017cbb0 MarkerInfo::ScalarDeletingDtor, MA 0x0017c8c0
MarkerInfo::~MarkerInfo() = default;

// MA 0x0017c690
const char* MarkerInfo::typeName() const {
    return "Markers";
}

// MA 0x0017c680 MarkerInfo::GetClassInfo
const moe::ClassInfo* MarkerInfo::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MarkerInfo");
    return info;
}

// MA 0x0017cdb0 MarkerInfo::SaveProperties
bool MarkerInfo::saveProperties(moe::PropertyBag& bag) {
    bag.set("NumMarkers", Variant::makeUInt32(static_cast<std::uint32_t>(m_markers.size())));
    for (std::size_t i = 0; i < m_markers.size(); ++i) {
        bag.set(std::format("m_pos{}", i), Variant::makeVec3(m_markers[i].position));
        bag.set(std::format("mname{}", i), Variant::makeString(m_markers[i].name)); // MA 0x0002a8d0
    }
    return MoeEntity::saveProperties(bag); // MA 0x00071750
}

// MA 0x0017d1b0 MarkerInfo::LoadProperties
bool MarkerInfo::loadProperties(const moe::PropertyBag& bag) {
    m_markers.clear(); // MA 0x0017d160
    const std::uint32_t count = bag.get("NumMarkers", Variant::makeUInt32(0)).asUInt32();
    for (std::uint32_t i = 0; i < count; ++i) {
        Marker marker;
        marker.position = bag.get(std::format("m_pos{}", i), Variant::makeVec3(Vec3{})).asVec3();
        marker.name = cString(bag.get(std::format("mname{}", i), Variant::makeString("")));
        m_markers.push_back(std::move(marker)); // MA 0x0017cbd0 when full
    }
    return MoeEntity::loadProperties(bag); // MA 0x00071750
}

} // namespace ma::game
