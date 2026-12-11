#include "game/world/roads/MARoad.h"

#include "core/Crc32.h"
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/moe/MoeMsg.h"
#include "engine/scene/SceneMgr.h"
#include "engine/scene/SceneNode.h"
#include "fmt/IniFile.h"
#include "fmt/RoadFile.h"
#include "game/ai/G13Pending.h"
#include "game/mission/PropertyHelpers.h"
#include "game/mission/ResourceCache.h"
#include "game/world/World.h"
#include "game/world/roads/TransformVariant.h"
#include "moe/PropertyBag.h"
#include "moe/Variant.h"

#include <unordered_map>
#include <vector>

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using moe::Variant;

namespace {

// The damage message's type (MADamageMsg, unit G07), which the receiver
// hands to slot 24.
constexpr std::int32_t kDamageMsgType = 0x65;

// RoadOrientation's default, a Double Variant (type 8), and the double
// constant 0x00303350 the loaded value is compared with: no orientation
// given.
constexpr double kNoOrientation = -1000000.0;

// MA 0x002356f0 StaticInit_Object_388c20 with MA 0x00120240 (and MA
// 0x0011e200, the 100-bucket hash table's constructor; 0x0011fee0 its
// destructor at exit, through 0x0011f9f0 which empties it): the
// definitions by the CRC-32 without case of their .road path. Lookups
// only; the original's buckets (MA 0x0011fa50 insert, 0x0011fdb0
// find-or-insert, 0x0011f740 node) are not observable.
std::unordered_map<std::uint32_t, RoadDef>& definitionCache() {
    static std::unordered_map<std::uint32_t, RoadDef> cache;
    return cache;
}

} // namespace

// MA 0x0011ee30 MARoad::MARoad
MARoad::MARoad() {
    m_rotation.setEuler(0.0f, 0.0f, 0.0f); // MA 0x001f56c0
    m_flags &= ~engine::moe_flag::Templated;
    m_def.length = 0.0f;
    m_def.width = 0.0f;
    m_byte80 = 1;
    m_shadowReceiverType = 1;
}

// MA 0x0011f110 MARoad::Create
std::unique_ptr<MoeEntity> MARoad::create() {
    return std::make_unique<MARoad>();
}

// MA 0x0011f920 MARoad::ScalarDeletingDtor, MA 0x0011f1c0
MARoad::~MARoad() {
    MARoad::onRemove(); // MA 0x0011ef10, called directly
}

// MA 0x0011ea60 (named maybe_MARoad::PostLoad)
bool MARoad::validate(void* context, std::string& error) {
    if (!MAEntity::validate(context, error)) // MA 0x00103f50
        return false;
    if (parent() != nullptr && parent()->isKindOf(classId("MARoadGroup")))
        return true;
    error = "MARoad requires a 'MARoadGroup' parent";
    return false;
}

// MA 0x0021cca0
bool MARoad::isValidParent(MoeEntity* /*parent*/) {
    return false;
}

// MA 0x0011d1d0
const char* MARoad::typeName() const {
    return "Road Piece";
}

// MA 0x001203f0 (named maybe_MARoad::Activate)
bool MARoad::activate() {
    if (!MAEntity::activate()) // MA 0x00103500
        return false;
    if (!engine::MoeEntityLibrary::editorMode())
        m_environmentUid = findEnvironmentUid(); // MA 0x0011d320
    if (createModel(m_definitionPath)) {
        if (!engine::MoeEntityLibrary::editorMode() && m_node != nullptr)
            m_node->setCollidable(false, 1); // MA 0x0004c1c0
        return true;
    }
    onRemove(); // slot 10
    return false;
}

// MA 0x0011ef10 (named maybe_MARoad::Deactivate)
void MARoad::onRemove() {
    MAEntity::onRemove(); // MA 0x00070d20 (nothing)
    m_def.attachments.clear();
    for (RoadNode& node : m_def.nodes)
        node.connects.clear();
    m_def.nodes.clear();
    if (m_node != nullptr) {
        m_node->destroyTree(); // slot 4 (+0x10)
        m_node = nullptr;
    }
}

// MA 0x0011eb30 MARoad::CopyFrom. OpenMA: the fields are read only from
// another MARoad; the original's kind test is an unused assertion and it
// reads the source's offsets whatever its class.
void MARoad::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MARoad"))) {
        const auto& r = static_cast<const MARoad&>(src);
        m_definitionPath = r.m_definitionPath;
        m_position = r.m_position;
        m_rotation = r.m_rotation; // MA 0x0011d5f0, the copy
        if (!keepIdentity) {
            m_def.length = r.m_def.length;
            m_def.width = r.m_def.width;
        }
    }
    MAEntity::copyFrom(src, keepIdentity); // MA 0x00103380
}

// MA 0x0011d0f0 MARoad::GetClassInfo
const moe::ClassInfo* MARoad::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MARoad");
    return info;
}

// MA 0x0011f240 MARoad::SaveProperties
bool MARoad::saveProperties(moe::PropertyBag& bag) {
    bag.set("RoadDefinition", Variant::makeString(m_definitionPath));
    bag.set("RoadPosition", Variant::makeVec3(m_position));
    bag.set("RoadRotation", variantFromTransform(m_rotation)); // MA 0x0011d640
    return MAEntity::saveProperties(bag);                      // MA 0x00103ae0
}

// MA 0x0011f400 MARoad::LoadProperties: AsFloat's x87 result stored as a
// float, reloaded and compared (FCOMP, equal ordered) with the double
// -1000000.
bool MARoad::loadProperties(const moe::PropertyBag& bag) {
    m_definitionPath = mission_detail::cString(bag.get("RoadDefinition", Variant::makeString("")));
    const float orientation = bag.get("RoadOrientation", Variant::makeDouble(kNoOrientation)).asFloat();
    if (static_cast<X87>(orientation) == kNoOrientation) {
        const Variant fallback = variantFromTransform(m_rotation);          // MA 0x0011d640
        m_rotation = variantAsTransform(bag.get("RoadRotation", fallback)); // MA 0x0011eff0, 0x0011d5f0
    } else {
        m_rotation.setEuler(orientation, 0.0f, 0.0f); // MA 0x001f5580
    }
    m_position = bag.get("RoadPosition", Variant::makeVec3(m_position)).asVec3();
    return MAEntity::loadProperties(bag); // MA 0x00103ff0
}

// MA 0x0011d190 (unnamed)
void MARoad::handleMessage(engine::MoeMsg& msg) {
    MAEntity::handleMessage(msg); // MA 0x0006d990
    if (msg.type() == kDamageMsgType)
        onDamageMessage(msg); // slot 24
}

// MA 0x00120330 MARoad::CreateModel
bool MARoad::createModel(const std::string& path) {
    if (path.empty())
        return true;
    if (!getCachedDefinition(path, m_def))
        return false;
    m_firstAttachment = m_def.attachments.empty() ? nullptr : m_def.attachments.data();
    m_node = World::get().resourceCache()->instantiateNode(m_def.modelPath); // MA 0x000fc7e0
    if (m_node == nullptr)
        return false;
    if (engine::SceneMgr* scene = World::get().sceneMgr()) // OpenMA: a World without a scene adds nothing
        scene->addToScene(m_node, 1, true);                // MA 0x0004b670
    m_node->setOwner(static_cast<MoeEntity*>(this));       // MA 0x0004c160
    m_node->setPosition(m_position);                       // slot 12 (+0x30)
    m_node->setRotation(m_rotation);                       // slot 13 (+0x34)
    m_node->setCastShadow(false);                          // MA 0x0004c390
    placeRays();                                           // MA 0x0011d360
    return true;
}

// MA 0x00120270 RoadDef::GetCached
bool MARoad::getCachedDefinition(const std::string& path, RoadDef& def) {
    const std::uint32_t key = crc32::hashStringNoCase(path); // MA 0x0001c280
    auto& cache = definitionCache();
    if (const auto it = cache.find(key); it != cache.end()) {
        def = it->second; // MA 0x0011e810
        for (RoadRay& ray : def.attachments) {
            ray.owner = this;
            ray.link = nullptr;
        }
        return true;
    }
    if (!loadDefinition(path, def))
        return false;
    cache[key] = def; // MA 0x0011fdb0, 0x0011e810
    return true;
}

// MA 0x0011ff30 RoadDef::Load
bool MARoad::loadDefinition(const std::string& path, RoadDef& def) {
    fmt::IniFile ini;
    if (!loadIniFile(ini, path)) // MA 0x001ff510
        return false;
    // OpenMA: a file the format refuses (no model key, where the original
    // reads through a null pointer; an attachment count beyond the file's
    // lines) does not load.
    const std::optional<fmt::RoadFile> file = fmt::readRoadFile(ini);
    if (!file)
        return false;
    if (file->length)
        def.length = *file->length;
    if (file->width)
        def.width = *file->width;
    for (const fmt::RoadAttachment& a : file->attachments) {
        Ray scanned;
        scanned.set({a.point[0], a.point[1], a.point[2]},
                    {a.vector[0], a.vector[1], a.vector[2]}); // MA 0x001f7d20
        RoadRay ray;
        ray.local.set(scanned.origin, scanned.dir); // MA 0x001f7d20, again
        ray.owner = this;
        ray.link = nullptr;
        ray.placeByOwner(); // MA 0x0011d6a0
        def.attachments.push_back(ray);
    }
    def.modelPath = file->modelPath(path, rainy()); // MA 0x0011e890
    def.boundaryMin = {file->boundaryMin[0], file->boundaryMin[1], file->boundaryMin[2]};
    def.boundaryMax = {file->boundaryMax[0], file->boundaryMax[1], file->boundaryMax[2]};
    // MA 0x0011faa0 RoadDef::ParseRoadsSection with the owner 0 (the format
    // part already ran in readRoadFile: a failed section left no points).
    def.nodes.clear();
    for (const fmt::RoadNode& p : file->nodes)
        def.nodes.push_back(makeRoadNode(p, 0));
    return true;
}

// MA 0x0011e890 RoadDef::ReadModelPath (the environment test)
bool MARoad::rainy() const {
    if (m_environmentUid == 0 || m_library == nullptr)
        return false;
    MoeEntity* environment = m_library->findByUid(m_environmentUid, true); // MA 0x0006bf50
    if (environment == nullptr)
        return false;
    return pendingG13::MAEnvironment_getPrecipEffectId(environment) != 0 &&
           pendingG13::MAEnvironment_rainEffect();
}

// MA 0x0011d360 (unnamed)
void MARoad::placeRays() {
    for (RoadRay& ray : m_def.attachments)
        ray.transform(m_position, m_rotation); // MA 0x0011d280
    for (RoadNode& node : m_def.nodes)
        node.ray.transform(m_position, m_rotation); // MA 0x0011d280
}

void MARoad::clearDefinitionCache() {
    definitionCache().clear();
}

std::size_t MARoad::cachedDefinitionCount() {
    return definitionCache().size();
}

MARoad* asRoad(MoeEntity* entity) {
    return entity && entity->isKindOf(classId("MARoad")) ? static_cast<MARoad*>(entity) : nullptr;
}

} // namespace ma::game
