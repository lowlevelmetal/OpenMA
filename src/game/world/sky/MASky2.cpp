#include "game/world/sky/MASky2.h"

#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/moe/MoeEntityModifier.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/scene/SceneMgr.h"
#include "game/world/World.h"
#include "game/world/sky/SkyNode.h"
#include "moe/ClassTables.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using moe::Variant;
namespace cf = corporal_flag;

namespace {
// MACorporal's flag 0x4000, cleared with ForceLandHeight by the sky's
// constructor (meaning not known).
constexpr std::uint32_t kCorporalFlag4000 = 0x4000;
} // namespace

// MA 0x0011ae10 MASky2::MASky2
MASky2::MASky2() {
    m_indestructible = true; // +0x94
    m_flags |= engine::moe_flag::Group;
    MoeEntity::setCollidable(false); // MA 0x0006d820, called directly
    if (m_node != nullptr)
        m_node->setCollidable(false, 1);
    m_corporalFlags &= ~cf::CastShadows;
    if (m_node != nullptr)
        m_node->setCastShadow(false);
    m_corporalFlags &= ~(cf::ForceLandHeight | kCorporalFlag4000);
    if (m_body != nullptr)
        m_body->setTerrainFollow(false);
}

// MA 0x0011b6e0 MASky2::Create
std::unique_ptr<MoeEntity> MASky2::create() {
    return std::make_unique<MASky2>();
}

// MA 0x0011af70 (scalar deleting), MA 0x0011ab90
MASky2::~MASky2() = default;

SkyNode* MASky2::skyNode() const {
    return m_node != nullptr && m_node == m_skyNode ? m_skyNode : nullptr;
}

// MA 0x0011be80 MASky2::Validate
bool MASky2::validate(void* context, std::string& error) {
    if (!MACorporal::validate(context, error)) // MA 0x000ea350
        return false;
    // MA 0x0006cca0 MoeEntityLibrary::CountOfClassName with the class info's
    // name (slot 20, +0x18).
    const int count = m_library != nullptr ? m_library->countOfClassName(classInfo()->name) : 0;
    if (count > 1) {
        error = "Only one MASky2 can exist in the database";
        return false;
    }
    return true;
}

// MA 0x0011abc0
const char* MASky2::typeName() const {
    return "Sky Object";
}

// MA 0x0011adb0 MASky2::Update
void MASky2::update(std::uint32_t dtMs) {
    if (SkyNode* sky = skyNode())                           // +0xa8
        sky->setFrameDtMs(static_cast<std::int32_t>(dtMs)); // MA 0x0018e4b0
    MAEntity::update(dtMs);                                 // MA 0x00103310
}

// MA 0x0011af90 MASky2::Activate
bool MASky2::activate() {
    if (!MACorporal::activate()) // MA 0x000eeb20
        return false;
    if (m_node != nullptr) {
        m_nodeScale = m_node->scale();                        // MA 0x0004c240
        m_node->setRenderState(SkyNode::unlitState(*m_node)); // slot 15
    }
    return true;
}

// MA 0x0011b250 MASky2::CopyFrom. The original asks IsKindOf(MASky2) of the
// source and ignores the answer. OpenMA: copied only from an MASky2.
void MASky2::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MASky2"))) {
        const auto& s = static_cast<const MASky2&>(src);
        m_scale = s.m_scale;
        m_offset = s.m_offset;
        m_fogColour = s.m_fogColour;
        m_fogOn = s.m_fogOn;
        m_fogStart = s.m_fogStart;
        m_fogEnd = s.m_fogEnd;
        m_motionSpeed = s.m_motionSpeed;
        m_windDirection = s.m_windDirection;
        m_windSpeed = s.m_windSpeed;
    }
    MACorporal::copyFrom(src, keepIdentity); // MA 0x000eab80
}

// MA 0x0011ab80 MASky2::GetClassInfo
const moe::ClassInfo* MASky2::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MASky2");
    return info;
}

// MA 0x0011b030 MASky2::CreateSkyNode
bool MASky2::loadModel() {
    if (m_modelPath.empty())
        return true;
    engine::mgD3DRenderer* renderer = World::get().renderer(); // MA 0x000c6eb0
    engine::SceneMgr* scene = World::get().sceneMgr();         // MA 0x0002fba0
    if (m_node != nullptr)
        return false;
    // 0x1e0 bytes from the "SceneMgr\SceneNode" heap.
    auto* sky = new SkyNode(scene, renderer); // MA 0x0018ebd0
    m_node = sky;
    m_skyNode = sky;
    // MA 0x0004b670 SceneMgr::AddToScene(node, 0, static). OpenMA: no scene
    // (tests) fails.
    bool ok = scene != nullptr && scene->addToScene(sky, 0, false);
    ok = sky->setModel(m_modelPath) && ok; // MA 0x0018e670
    if (!ok) {
        m_node->destroyTree(); // slot 4
        m_node = nullptr;
        m_skyNode = nullptr;
        return false;
    }
    ok = sky->setSkyScale(m_scale) && ok;                               // MA 0x0018e430
    ok = sky->setOffset(m_offset) && ok;                                // MA 0x0018e450
    ok = sky->setFog(m_fogOn, m_fogStart, m_fogEnd, m_fogColour) && ok; // MA 0x0018e740
    m_windDirection.normalize();                                        // MA 0x00037c50
    ok = sky->setMotionSpeed(m_motionSpeed) && ok;                      // MA 0x0018e470
    ok = sky->setWind(m_windDirection, m_windSpeed) && ok;              // MA 0x0018e480
    m_node->attachObserver(this);                    // the Subject's slot 1 with the observer (+0x98)
    m_node->setOwner(static_cast<MoeEntity*>(this)); // MA 0x0004c160
    m_modelNode = m_node;
    m_corporalFlags = (m_corporalFlags & ~cf::NotStaticModel) | cf::StaticModel;
    if (m_modifierTree != nullptr &&
        engine::MoeEntitySubModifier::countRespond(*m_modifierTree, 1) != 0) // MA 0x00214510
        m_corporalFlags |= cf::HasRespondStates;
    initLights(); // MA 0x000e65e0
    return ok;
}

// MA 0x0011b790 MASky2::SaveProperties
bool MASky2::saveProperties(moe::PropertyBag& bag) {
    bag.set("SkyTerrainSkyScale", Variant::makeVec3(m_scale));
    bag.set("SkyTerrainSkyOffset", Variant::makeVec3(m_offset));
    bag.set("SkyFogColorRed", Variant::makeUInt8(m_fogColour[2]));
    bag.set("SkyFogColorGreen", Variant::makeUInt8(m_fogColour[1]));
    bag.set("SkyFogColorBlue", Variant::makeUInt8(m_fogColour[0]));
    bag.set("SkyFogOn", Variant::makeInt32(m_fogOn ? 1 : 0));
    bag.set("SkyFogStart", Variant::makeFloat(m_fogStart));
    bag.set("SkyFogEnd", Variant::makeFloat(m_fogEnd));
    bag.set("SkyMotionSpeed", Variant::makeFloat(m_motionSpeed));
    bag.set("SkyWindDirection", Variant::makeVec3(m_windDirection));
    bag.set("SkyWindSpeed", Variant::makeFloat(m_windSpeed));
    return MACorporal::saveProperties(bag); // MA 0x000eb690
}

// MA 0x0011bf50 MASky2::LoadProperties: AsFloat's x87 results stored as
// floats.
bool MASky2::loadProperties(const moe::PropertyBag& bag) {
    m_scale = bag.get("SkyTerrainSkyScale", Variant::makeVec3(m_scale)).asVec3();
    m_offset = bag.get("SkyTerrainSkyOffset", Variant::makeVec3(m_offset)).asVec3();
    m_fogStart = bag.get("SkyFogStart", Variant::makeFloat(m_fogStart)).asFloat();
    m_fogEnd = bag.get("SkyFogEnd", Variant::makeFloat(m_fogEnd)).asFloat();
    m_fogColour[2] = bag.get("SkyFogColorRed", Variant::makeUInt8(m_fogColour[2])).asUInt8();
    m_fogColour[1] = bag.get("SkyFogColorGreen", Variant::makeUInt8(m_fogColour[1])).asUInt8();
    m_fogColour[0] = bag.get("SkyFogColorBlue", Variant::makeUInt8(m_fogColour[0])).asUInt8();
    m_fogOn = bag.get("SkyFogOn", Variant::makeInt32(m_fogOn ? 1 : 0)).asInt32() != 0;
    m_motionSpeed = bag.get("SkyMotionSpeed", Variant::makeFloat(m_motionSpeed)).asFloat();
    m_windDirection = bag.get("SkyWindDirection", Variant::makeVec3(m_windDirection)).asVec3();
    m_windSpeed = bag.get("SkyWindSpeed", Variant::makeFloat(m_windSpeed)).asFloat();
    return MACorporal::loadProperties(bag); // MA 0x000ecee0
}

// MA 0x0011ade0 (unnamed)
void MASky2::updateSkyTransform() {
    if (m_node != nullptr)               // OpenMA: checked
        m_node->updateTransforms(false); // slot 29
}

} // namespace ma::game
