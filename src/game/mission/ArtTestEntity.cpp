#include "game/mission/ArtTestEntity.h"

#include "engine/bootstrap/Registry.h"
#include "game/world/World.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;

// MA 0x000fd320 (the constructor)
ArtTestEntity::ArtTestEntity() = default;

// MA 0x000fd420 ArtTestEntity::Create
std::unique_ptr<MoeEntity> ArtTestEntity::create() {
    return std::make_unique<ArtTestEntity>();
}

// MA 0x000fd500 (scalar deleting), MA 0x000fd360
ArtTestEntity::~ArtTestEntity() = default;

std::vector<std::string>& ArtTestEntity::artList() {
    static std::vector<std::string> list; // 0x00388ab0
    return list;
}

std::uint32_t& ArtTestEntity::artIndex() {
    static std::uint32_t index = 0; // 0x00388aac
    return index;
}

// MA 0x000fd390
const char* ArtTestEntity::typeName() const {
    return "Test Art Marker";
}

// MA 0x000fd800 (unnamed)
bool ArtTestEntity::activate() {
    std::vector<std::string>& list = artList();
    if (list.empty() || artIndex() == list.size())
        return true;
    m_modelPath = list[artIndex()];
    ++artIndex();
    if (!MACorporal::activate()) // MA 0x000eeb20
        return false;
    loadMtb(false, false); // MA 0x000e9b20
    return true;
}

// MA 0x000fd3d0 (unnamed). The original asks IsKindOf(ArtTestEntity) of the
// source and ignores the answer. OpenMA: +0x188 is copied only from an
// ArtTestEntity.
void ArtTestEntity::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(classId("ArtTestEntity")))
        m_value188 = static_cast<const ArtTestEntity&>(src).m_value188;
    MACorporal::copyFrom(src, keepIdentity); // MA 0x000eab80
}

// MA 0x000fd310 ArtTestEntity::GetClassInfo
const moe::ClassInfo* ArtTestEntity::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("ArtTestEntity");
    return info;
}

// MA 0x000fda40 (unnamed)
std::int32_t ArtTestEntity::buildArtList() {
    artList().clear(); // MA 0x000fd9f0
    artIndex() = 0;
    World::get();
    // FileManager::GetRootNode (MA 0x0001f6a0) answers the directory tree's
    // root, which retail never builds (FileManager +0x134 stays 0): no folder
    // is visited and nothing is found.
    return 0;
}

} // namespace ma::game
