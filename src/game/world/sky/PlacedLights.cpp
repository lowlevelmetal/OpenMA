#include "game/world/sky/PlacedLights.h"

#include "engine/bootstrap/Registry.h"
#include "engine/scene/LightNode.h"
#include "engine/scene/SceneMgr.h"
#include "game/gui/ComponentColor.h"
#include "game/world/World.h"
#include "moe/PropertyBag.h"

#include <cstring>

namespace ma::game {

using engine::classId;
using engine::LightNode;
using engine::MoeEntity;
using moe::Variant;

namespace {

// The colour as the 32-bit value whose bytes the light node's SetColor (slot
// 50) reads in memory order.
std::uint32_t colourWord(const LightColour& colour) {
    std::uint32_t word = 0;
    std::memcpy(&word, colour.data(), sizeof word);
    return word;
}

// MA 0x001322a0 (MAPointLight's and MASpotLight's slot 21): with a node, its
// radius (MA 0x000571b0 PointLightNode::SetRange), colour (slot 50), switch
// (slot 48) and position (slot 12).
bool syncPointLight(LightNode* light, const LightColour& colour, bool on, float radius,
                    const Vec3& position) {
    if (light == nullptr)
        return true;
    static_cast<engine::PointLightNode*>(light)->setRange(radius);
    const std::uint32_t word = colourWord(colour);
    light->setColor(&word);
    light->setOn(on);
    light->setPosition(position);
    return true;
}

// MA 0x001321d0 (MAPointLight's and MASpotLight's slot 10) and MA
// 0x00133380 (MADirectionalLight's) after their base's no-op: the World's
// scene is fetched (MA 0x0002fba0) and not used; the node's tree destroyed
// (slot 4) and forgotten.
void removeLight(LightNode*& light) {
    if (light == nullptr)
        return;
    light->destroyTree();
    light = nullptr;
}

} // namespace

// --- MAPointLight -----------------------------------------------------------------------

// MA 0x00131b30 MAPointLight::MAPointLight
MAPointLight::MAPointLight() {
    m_flags |= engine::moe_flag::Group;
}

// MA 0x00131cc0 MAPointLight::Create
std::unique_ptr<MoeEntity> MAPointLight::create() {
    return std::make_unique<MAPointLight>();
}

// MA 0x00131b90 (scalar deleting), MA 0x00131a40
MAPointLight::~MAPointLight() = default;

// MA 0x00131b20
const char* MAPointLight::typeName() const {
    return "Point Light";
}

// MA 0x00131a60 (unnamed)
bool MAPointLight::activate() {
    if (!MADummyObj::activate()) // MA 0x00122280 (MAEntity's)
        return false;
    engine::SceneMgr* scene = World::get().sceneMgr(); // MA 0x0002fba0
    if (scene == nullptr)                              // OpenMA: no scene (tests)
        return true;
    engine::SceneNode* node = nullptr;
    scene->createPointLight(&node); // MA 0x0004b660
    m_light = static_cast<LightNode*>(node);
    if (m_light == nullptr) // OpenMA: the original goes on with the node
        return true;
    const std::uint32_t word = colourWord(m_colour);
    m_light->setColor(&word);                                          // slot 50
    m_light->setOn(m_on);                                              // slot 48
    static_cast<engine::PointLightNode*>(m_light)->setRange(m_radius); // MA 0x000571b0
    m_light->setPosition(m_position);                                  // slot 12
    scene->addToScene(m_light, 1, true);                               // MA 0x0004b670
    m_light->setOwner(static_cast<MoeEntity*>(this));                  // MA 0x0004c160
    return true;
}

// MA 0x001321d0 (unnamed)
void MAPointLight::onRemove() {
    MADummyObj::onRemove(); // MA 0x00124670 (no-op)
    removeLight(m_light);
}

// MA 0x00131c40 (unnamed). The original asks IsKindOf(MAPointLight) of the
// source and ignores the answer. OpenMA: copied only from an MAPointLight.
void MAPointLight::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MAPointLight"))) {
        const auto& s = static_cast<const MAPointLight&>(src);
        m_on = s.m_on;
        m_colour = s.m_colour;
        m_radius = s.m_radius;
    }
    MADummyObj::copyFrom(src, keepIdentity); // MA 0x0017c1f0
}

// MA 0x00131a30 MAPointLight::GetClassInfo
const moe::ClassInfo* MAPointLight::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAPointLight");
    return info;
}

// MA 0x001322a0 (unnamed)
bool MAPointLight::syncModelToBody(std::uint32_t /*dtMs*/) {
    return syncPointLight(m_light, m_colour, m_on, m_radius, m_position);
}

// MA 0x00131d70 MAPointLight::SaveProperties
bool MAPointLight::saveProperties(moe::PropertyBag& bag) {
    bag.set("LightOn", Variant::makeUInt32(m_on ? 1u : 0u));
    bag.set("LightColor", colourVariant(m_colour)); // MA 0x00087fd0
    bag.set("LightRadius", Variant::makeFloat(m_radius));
    return MADummyObj::saveProperties(bag); // MA 0x0017c4a0
}

// MA 0x00131f60 MAPointLight::LoadProperties
bool MAPointLight::loadProperties(const moe::PropertyBag& bag) {
    m_on = bag.get("LightOn", Variant::makeUInt32(m_on ? 1u : 0u)).asUInt32() != 0;
    m_colour = variantColour(bag.get("LightColor", colourVariant(m_colour))); // MA 0x00088460
    m_radius = bag.get("LightRadius", Variant::makeFloat(m_radius)).asFloat();
    return MADummyObj::loadProperties(bag); // MA 0x0017c580
}

// --- MASpotLight ------------------------------------------------------------------------

// MA 0x00132310 MASpotLight::MASpotLight
MASpotLight::MASpotLight() {
    m_flags |= engine::moe_flag::Group;
}

// MA 0x001324c0 MASpotLight::Create
std::unique_ptr<MoeEntity> MASpotLight::create() {
    return std::make_unique<MASpotLight>();
}

// MA 0x00132370 (scalar deleting), MA 0x001321a0
MASpotLight::~MASpotLight() = default;

// MA 0x00132300
const char* MASpotLight::typeName() const {
    return "Spot Light";
}

// MA 0x001321c0 (unnamed)
bool MASpotLight::activate() {
    return MADummyObj::activate(); // MA 0x00122280 (MAEntity's)
}

// MA 0x001321d0 (MAPointLight's)
void MASpotLight::onRemove() {
    MADummyObj::onRemove(); // MA 0x00124670 (no-op)
    removeLight(m_light);
}

// MA 0x00132440 (unnamed). OpenMA: copied only from an MASpotLight (the
// original's IsKindOf answer is ignored).
void MASpotLight::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MASpotLight"))) {
        const auto& s = static_cast<const MASpotLight&>(src);
        m_on = s.m_on;
        m_colour = s.m_colour;
        m_radius = s.m_radius;
    }
    MADummyObj::copyFrom(src, keepIdentity); // MA 0x0017c1f0
}

// MA 0x00132190 MASpotLight::GetClassInfo
const moe::ClassInfo* MASpotLight::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MASpotLight");
    return info;
}

// MA 0x001322a0 (MAPointLight's)
bool MASpotLight::syncModelToBody(std::uint32_t /*dtMs*/) {
    return syncPointLight(m_light, m_colour, m_on, m_radius, m_position);
}

// MA 0x00132570 MASpotLight::SaveProperties
bool MASpotLight::saveProperties(moe::PropertyBag& bag) {
    bag.set("LightOn", Variant::makeUInt32(m_on ? 1u : 0u));
    bag.set("LightColor", colourVariant(m_colour));
    bag.set("LightRadius", Variant::makeFloat(m_radius));
    return MADummyObj::saveProperties(bag); // MA 0x0017c4a0
}

// MA 0x00132760 MASpotLight::LoadProperties
bool MASpotLight::loadProperties(const moe::PropertyBag& bag) {
    m_on = bag.get("LightOn", Variant::makeUInt32(m_on ? 1u : 0u)).asUInt32() != 0;
    m_colour = variantColour(bag.get("LightColor", colourVariant(m_colour)));
    m_radius = bag.get("LightRadius", Variant::makeFloat(m_radius)).asFloat();
    return MADummyObj::loadProperties(bag); // MA 0x0017c580
}

// --- MADirectionalLight -------------------------------------------------------------------

// MA 0x00133560 MADirectionalLight::MADirectionalLight
MADirectionalLight::MADirectionalLight() {
    m_direction.setDirectionUp(Vec3{1.0f, -1.0f, 1.0f}, Vec3{0.0f, 1.0f, 0.0f}); // MA 0x001f56e0
    m_flags |= engine::moe_flag::Group;
}

// MA 0x00133a00 MADirectionalLight::Create
std::unique_ptr<MoeEntity> MADirectionalLight::create() {
    return std::make_unique<MADirectionalLight>();
}

// MA 0x00133630 (scalar deleting), MA 0x001332e0
MADirectionalLight::~MADirectionalLight() = default;

// MA 0x001333c0 (unnamed)
bool MADirectionalLight::isValidParent(MoeEntity* parent) {
    if (parent == nullptr)
        return false;
    if (!parent->isKindOf(classId("MATerrain")) && !parent->isKindOf(classId("MAGroup")))
        return false;
    return MAEntity::isValidParent(parent); // MA 0x00070d30
}

// MA 0x00133550
const char* MADirectionalLight::typeName() const {
    return "Directional Light";
}

// MA 0x00133300 (unnamed)
bool MADirectionalLight::activate() {
    if (!MAEntity::activate()) // MA 0x00103500
        return false;
    engine::SceneMgr* scene = World::get().sceneMgr(); // MA 0x0002fba0
    if (scene == nullptr)                              // OpenMA: no scene (tests)
        return true;
    engine::SceneNode* node = nullptr;
    scene->createDirectionalLight(&node); // MA 0x0004b650
    m_light = static_cast<LightNode*>(node);
    if (m_light == nullptr) // OpenMA: the original goes on with the node
        return true;
    m_light->setRotation(m_direction); // slot 13
    const std::uint32_t word = colourWord(m_colour);
    m_light->setColor(&word);                         // slot 50
    m_light->setOn(m_on);                             // slot 48
    scene->addToScene(m_light, 1, true);              // MA 0x0004b670
    m_light->setOwner(static_cast<MoeEntity*>(this)); // MA 0x0004c160
    return true;
}

// MA 0x00133380 (unnamed)
void MADirectionalLight::onRemove() {
    MAEntity::onRemove(); // MA 0x00070d20 (no-op)
    removeLight(m_light);
}

// MA 0x00133960 (unnamed). The original asks IsKindOf(MADirectionalLight) of
// the source and ignores the answer; the direction is copied as Transform's
// copy does it (the matrix only when the source's is current, which the
// next use rebuilds anyway). OpenMA: copied only from an MADirectionalLight.
void MADirectionalLight::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MADirectionalLight"))) {
        const auto& s = static_cast<const MADirectionalLight&>(src);
        m_on = s.m_on;
        m_colour = s.m_colour;
        m_direction = s.m_direction;
    }
    MAEntity::copyFrom(src, keepIdentity); // MA 0x00103380
}

// MA 0x001332d0 MADirectionalLight::GetClassInfo
const moe::ClassInfo* MADirectionalLight::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MADirectionalLight");
    return info;
}

// MA 0x00133500 (unnamed)
bool MADirectionalLight::syncModelToBody(std::uint32_t /*dtMs*/) {
    if (m_light == nullptr)
        return true;
    m_light->setRotation(m_direction); // slot 13
    const std::uint32_t word = colourWord(m_colour);
    m_light->setColor(&word); // slot 50
    m_light->setOn(m_on);     // slot 48
    return true;
}

// MA 0x00133ab0 MADirectionalLight::SaveProperties
bool MADirectionalLight::saveProperties(moe::PropertyBag& bag) {
    bag.set("LightOn", Variant::makeUInt32(m_on ? 1u : 0u));
    bag.set("LightColor", colourVariant(m_colour));
    Vec3 dir;
    Vec3 up;
    m_direction.getDirectionUp(&dir, &up); // MA 0x001f57d0
    bag.set("LightDirection", Variant::makeVec3(dir));
    return MAEntity::saveProperties(bag); // MA 0x00103ae0
}

// MA 0x00133cc0 MADirectionalLight::LoadProperties
bool MADirectionalLight::loadProperties(const moe::PropertyBag& bag) {
    m_on = bag.get("LightOn", Variant::makeUInt32(m_on ? 1u : 0u)).asUInt32() != 0;
    m_colour = variantColour(bag.get("LightColor", colourVariant(m_colour)));
    const Vec3 dir = bag.get("LightDirection", Variant::makeVec3(Vec3{1.0f, -1.0f, 1.0f})).asVec3();
    m_direction.setDirectionUp(dir, Vec3{0.0f, 1.0f, 0.0f}); // MA 0x001f55a0
    return MAEntity::loadProperties(bag);                    // MA 0x00103ff0
}

} // namespace ma::game
