#include "game/world/terrain/MATerrainInfo.h"

#include "core/StringUtil.h"
#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "game/mission/ResourceCache.h"
#include "game/world/World.h"
#include "moe/PropertyBag.h"
#include "moe/Variant.h"

#include <cstddef>
#include <format>

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using moe::Variant;

namespace {

// MA 0x00388e80: the MATerrainInfo that activated last.
MATerrainInfo* g_terrainInfo = nullptr;

// MA 0x00306eb8 and 0x00306ef0: the splash effect of channels 3 and 5, and
// the default effect Activate sets.
constexpr const char* kSplashEffect = "\\SpecialEffects\\ENV_Splash1_Mech\\Env_Splash1_Mech.cfx";
constexpr const char* kFootstepDust = "\\SpecialEffects\\env_footstep_dust_mech\\env_footstep_dust_mech.cfx";

// MA 0x00306f9c: the layer the channels are looked up in, then the nine
// channels' bitfield names (MA 0x00306f88, 0x00306f6c, 0x00306f48,
// 0x002fab20, 0x002faad8, 0x002faa90, 0x002faa50, 0x002faa08, 0x00306f34).
constexpr const char* kImpassableLayer = "Impassable";
constexpr std::array<const char*, MATerrainInfo::kChannelCount> kChannelNames = {
    "Impassable - All",
    "Impassable - Ground Movers",
    "Impassable - Non-Mech Ground Movers",
    "Shallow Water",
    "Deep Water",
    "Waterway",
    "Lava",
    "Deep Lava",
    "Impassable - Player",
};

// MA 0x0034ccf0: the zone table, six records of {kind, channel, template
// UID} (12 bytes each). EffectTemplate looks a record up by channel and
// kind; PreActivate preloads every template.
struct ZoneTemplate {
    std::int32_t kind;
    std::int32_t channel;
    std::uint32_t templateUid;
};
constexpr std::array<ZoneTemplate, 6> kZoneTemplates = {{
    {0, -1, 0x68db},
    {1, -1, 0x68dc},
    {0, 3, 0x68dd},
    {1, 3, 0x68de},
    {0, 5, 0x68dd},
    {1, 5, 0x68de},
}};

// A string key as the loaders assign it: Variant::AsString's characters up to
// the first NUL.
std::string cString(const Variant& value) {
    std::string s = value.asString();
    const std::size_t nul = s.find('\0');
    if (nul != std::string::npos)
        s.resize(nul);
    return s;
}

} // namespace

// MA 0x0013c1e0 MATerrainInfo::MATerrainInfo (assembly read)
MATerrainInfo::MATerrainInfo() {
    m_effects[ShallowWater] = kSplashEffect; // +0xf0
    m_effects[Waterway] = kSplashEffect;     // +0x108
}

// MA 0x0013c4b0 MATerrainInfo::Create
std::unique_ptr<MoeEntity> MATerrainInfo::create() {
    return std::make_unique<MATerrainInfo>();
}

// MA 0x0013c020 MATerrainInfo::ScalarDeletingDtor, MA 0x0013be60
MATerrainInfo::~MATerrainInfo() {
    if (g_terrainInfo == this)
        g_terrainInfo = nullptr;
    m_layers.clear(); // each MA 0x00191670, then operator delete
}

// MA 0x0013b9e0
const char* MATerrainInfo::typeName() const {
    return "MATerrainInfo";
}

// MA 0x0013c370 MATerrainInfo::Activate (assembly read)
bool MATerrainInfo::activate() {
    g_terrainInfo = this;
    if (!MAEntity::activate()) // MA 0x00103500
        return false;
    m_impassable = nullptr;
    m_channels.fill(nullptr);
    m_impassable = findLayer(kImpassableLayer);
    if (m_impassable != nullptr) {
        for (std::size_t i = 0; i < m_channels.size(); ++i)
            m_channels[i] = m_impassable->findBitfield(kChannelNames[i]); // MA 0x00191240
    }
    m_defaultEffect = kFootstepDust;
    return true;
}

// MA 0x0013bb30 (named maybe_MATerrainInfo::OnRemove; the PreActivate slot,
// assembly read)
bool MATerrainInfo::preActivate() {
    bool ok = true;
    World& world = World::get(); // MA 0x000cb000
    (void)world.renderer();      // MA 0x000c6eb0, the answer not used
    // World +0x58 (the original asks World::Get again for each effect).
    ResourceCache* cache = world.resourceCache();
    for (const std::string& effect : m_effects) {
        // OpenMA: nothing is preloaded without a resource cache.
        if (!effect.empty() && cache != nullptr)
            cache->preloadEffect(effect); // MA 0x000fcc10
    }
    if (!m_defaultEffect.empty() && cache != nullptr)
        cache->preloadEffect(m_defaultEffect);
    for (const ZoneTemplate& zone : kZoneTemplates) {
        // OpenMA: nothing is spawned without a library.
        if (zone.templateUid == 0 || m_library == nullptr)
            continue;
        // MA 0x000cb450 World::SpawnTemplate(library, uid, scene nodes, no
        // loadouts, not activated)
        MoeEntity* spawned = world.spawnTemplate(m_library, zone.templateUid, true, false, false);
        if (spawned == nullptr || !spawned->isKindOf(classId("MACorporal")))
            continue;
        ok = m_library->preActivateTree(*spawned) && ok; // MA 0x0006be30
        m_library->destroyEntityTree(*spawned);          // MA 0x0006c840
    }
    // MA 0x00011690 (MoeEntity's PreActivate, "true"), and-ed after.
    const bool base = MAEntity::preActivate();
    return base && ok;
}

// MA 0x0013c040 MATerrainInfo::CopyFrom
void MATerrainInfo::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MATerrainInfo"))) { // OpenMA: see the header
        const auto& from = static_cast<const MATerrainInfo&>(src);
        for (const auto& layer : from.m_layers)
            m_layers.push_back(std::make_unique<TerrainLayer>(*layer, !keepIdentity)); // MA 0x00191fd0
    }
    MAEntity::copyFrom(src, keepIdentity); // MA 0x00103380
}

// MA 0x0013b9d0 MATerrainInfo::GetClassInfo
const moe::ClassInfo* MATerrainInfo::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MATerrainInfo");
    return info;
}

// MA 0x0013c810 MATerrainInfo::SaveProperties
bool MATerrainInfo::saveProperties(moe::PropertyBag& bag) {
    bag.set("nTextures", Variant::makeInt32(static_cast<std::int32_t>(m_layers.size())));
    for (std::size_t i = 0; i < m_layers.size(); ++i) {
        bag.set(std::format("TextureName{}", i), Variant::makeString(m_layers[i]->name()));
        m_layers[i]->saveProperties(bag); // MA 0x001916e0
    }
    return MAEntity::saveProperties(bag); // MA 0x00103ae0
}

// MA 0x0013c560 MATerrainInfo::LoadProperties
bool MATerrainInfo::loadProperties(const moe::PropertyBag& bag) {
    const std::uint32_t count = bag.get("nTextures", Variant::makeInt32(0)).asUInt32();
    for (std::uint32_t i = 0; i < count; ++i) {
        const std::string name = cString(bag.get(std::format("TextureName{}", i), Variant::makeString("")));
        auto layer = std::make_unique<TerrainLayer>(name); // MA 0x00192570
        layer->loadProperties(bag);                        // MA 0x00192180
        m_layers.push_back(std::move(layer));
    }
    return MAEntity::loadProperties(bag); // MA 0x00103ff0
}

// MA 0x0013b9f0 MATerrainInfo::Get
MATerrainInfo* MATerrainInfo::get() {
    return g_terrainInfo;
}

// MA 0x0013ba00
const std::string& MATerrainInfo::effectPath(std::int32_t channel) const {
    if (channel < 0 || channel > 8)
        return m_defaultEffect;
    return m_effects[static_cast<std::size_t>(channel)];
}

// MA 0x0013ba30
std::int32_t MATerrainInfo::effectTemplate(std::int32_t channel, std::int32_t kind) {
    for (const ZoneTemplate& zone : kZoneTemplates)
        if (zone.channel == channel && zone.kind == kind)
            return static_cast<std::int32_t>(zone.templateUid);
    return -1;
}

// MA 0x0013ba70
const TerrainBitfield* MATerrainInfo::channel(std::int32_t layer, std::int32_t channel) const {
    if (layer < 1 && channel < kChannelCount) {
        const std::int32_t index = channel + layer * kChannelCount;
        if (index >= 0) // OpenMA
            return m_channels[static_cast<std::size_t>(index)];
    }
    return nullptr;
}

// MA 0x0013baa0 MATerrainInfo::IsInZone
std::uint32_t MATerrainInfo::isInZone(std::int32_t layer, std::int32_t channel, float x, float z) const {
    // The layer pointers start at +0xa4, the impassable layer; layers above 0
    // have none. OpenMA: none below 0 either.
    const TerrainLayer* zoneLayer = layer == 0 ? m_impassable : nullptr;
    const TerrainBitfield* bitfield = this->channel(layer, channel);
    if (zoneLayer == nullptr || bitfield == nullptr)
        return 0;
    return zoneLayer->sampleWorld(bitfield, x, z); // MA 0x00191180
}

// MA 0x0013bb00
std::uint32_t MATerrainInfo::zoneBitsAt(float x, float z) const {
    if (m_impassable == nullptr)
        return 0;
    return m_impassable->sampleWorld(nullptr, x, z);
}

// MA 0x0013bc00 MATerrainInfo::FindLayer
TerrainLayer* MATerrainInfo::findLayer(std::string_view name) const {
    for (const auto& layer : m_layers)
        if (str::iequals(name, layer->name())) // _stricmp
            return layer.get();
    return nullptr;
}

} // namespace ma::game
