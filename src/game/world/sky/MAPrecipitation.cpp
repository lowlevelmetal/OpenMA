#include "game/world/sky/MAPrecipitation.h"

#include "engine/bootstrap/Registry.h"
#include "engine/scene/SceneNode.h"

namespace ma::game {

using engine::MoeEntity;
namespace cf = corporal_flag;

namespace {
// MACorporal's flag 0x4000, cleared with CastShadows (meaning not known).
constexpr std::uint32_t kCorporalFlag4000 = 0x4000;
} // namespace

// MA 0x00126be0 (the constructor)
MAPrecipitation::MAPrecipitation() = default;

// MA 0x00126d30 MAPrecipitation::Create (the constructor inlined)
std::unique_ptr<MoeEntity> MAPrecipitation::create() {
    return std::make_unique<MAPrecipitation>();
}

// MA 0x00126e10 (scalar deleting), MA 0x00126c10
MAPrecipitation::~MAPrecipitation() = default;

// MA 0x00126d00
const char* MAPrecipitation::typeName() const {
    return "Precipitation";
}

// MA 0x00126c40 MAPrecipitation::Activate
bool MAPrecipitation::activate() {
    if (!MACorporal::activate()) // MA 0x000eeb20
        return false;
    m_corporalFlags &= ~cf::ForceLandHeight;
    m_indestructible = true; // +0x94
    setCollidable(false);    // slot 5
    m_corporalFlags &= ~(cf::CastShadows | kCorporalFlag4000);
    if (m_node != nullptr)
        m_node->setCastShadow(false); // MA 0x0004c390
    m_corporalFlags |= cf::StaticModel;
    return true;
}

// MA 0x00126bd0 MAPrecipitation::GetClassInfo
const moe::ClassInfo* MAPrecipitation::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAPrecipitation");
    return info;
}

} // namespace ma::game
