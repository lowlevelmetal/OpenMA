#include "game/world/sky/MASky.h"

#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/scene/SceneMgr.h"
#include "game/gui/ComponentColor.h"
#include "game/mission/PropertyHelpers.h"
#include "game/world/World.h"
#include "game/world/sky/SkyNode.h"
#include "moe/ClassTables.h"
#include "moe/PropertyBag.h"

#include <bit>

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using moe::Variant;

namespace {

// MA 0x002e97f4: 1/255 (the float 0x3b808081).
constexpr float kInv255 = std::bit_cast<float>(0x3b808081u);

// The four bytes of a packed ARGB value in memory order (byte 0 the low
// byte), as the node's fog takes them.
std::array<std::uint8_t, 4> packedBytes(std::uint32_t packed) {
    return {static_cast<std::uint8_t>(packed), static_cast<std::uint8_t>(packed >> 8),
            static_cast<std::uint8_t>(packed >> 16), static_cast<std::uint8_t>(packed >> 24)};
}

// ColorF::ToPackedARGB (MA 0x000d4ef0) of the four floats, which the
// functions below call or inline.
std::uint32_t packColour(const std::array<float, 4>& colour) {
    ColorF c;
    for (std::size_t i = 0; i < 4; ++i)
        c.v[i] = colour[i];
    return c.toPacked();
}

// ftol(c * 255) (MA 0x002e8518, 255.0f), the byte the colour keys default to.
std::uint8_t colourByte(float c) {
    return static_cast<std::uint8_t>(ftol32(static_cast<X87>(c) * 255.0f));
}

} // namespace

// MA 0x0012e3c0 MASky::MASky
MASky::MASky() {
    m_flags |= 0xa8u;
    m_byte80 = 1;
}

// MA 0x0012e530 MASky::Create
std::unique_ptr<MoeEntity> MASky::create() {
    return std::make_unique<MASky>();
}

// MA 0x0012e5e0 (scalar deleting), MA 0x0012e4c0 MASky::~MASky
MASky::~MASky() = default;

// MA 0x0012e600 MASky::Validate
bool MASky::validate(void* context, std::string& error) {
    if (!MAEntity::validate(context, error)) // MA 0x00103f50
        return false;
    MoeEntity* root = m_library != nullptr ? m_library->root() : nullptr; // MA 0x00071640; OpenMA: checked
    if (parent() != root) {
        error = "MASky parent must be the root node";
        return false;
    }
    // MA 0x0006cca0 MoeEntityLibrary::CountOfClassName with the class info's
    // name (slot 20, +0x18).
    const int count = m_library != nullptr ? m_library->countOfClassName(classInfo()->name) : 0;
    if (count > 1) {
        error = "Only one MASky can exist in the database";
        return false;
    }
    return true;
}

// MA 0x0012dd80
const char* MASky::typeName() const {
    return "Sky";
}

// MA 0x0012db60 MASky::Update
void MASky::update(std::uint32_t dtMs) {
    if (m_node != nullptr)
        m_node->setFrameDtMs(static_cast<std::int32_t>(dtMs)); // MA 0x0018e4b0
}

// MA 0x0012ddf0 MASky::Activate
bool MASky::activate() {
    if (!MAEntity::activate()) // MA 0x00103500
        return false;
    bool ok = true;
    engine::mgD3DRenderer* renderer = World::get().renderer(); // MA 0x000c6eb0
    engine::SceneMgr* scene = World::get().sceneMgr();         // MA 0x0002fba0
    if (m_node == nullptr) {
        // 0x1e0 bytes from the "SceneMgr\SceneNode" heap.
        m_node = new SkyNode(scene, renderer); // MA 0x0018ebd0
        // MA 0x0004b670 SceneMgr::AddToScene(node, 0, static). OpenMA: no
        // scene (tests) fails.
        ok = scene != nullptr && scene->addToScene(m_node, 0, false);
    }
    if (m_node == nullptr)
        return false;
    ok = m_node->setModel(m_modelPath) && ok; // MA 0x0018e670
    if (!ok)
        return false;
    const std::array<std::uint8_t, 4> colour = packedBytes(packColour(m_fogColour)); // MA 0x000d4ef0
    ok = m_node->setSkyScale(m_scale) && ok;                                         // MA 0x0018e430
    ok = m_node->setOffset(m_offset) && ok;                                          // MA 0x0018e450
    ok = m_node->setFog(m_fogOn, m_fogStart, m_fogEnd, colour) && ok;                // MA 0x0018e740
    m_windDirection.normalize();                                                     // MA 0x00037c50
    ok = m_node->setMotionSpeed(m_motionSpeed) && ok;                                // MA 0x0018e470
    ok = m_node->setWind(m_windDirection, m_windSpeed) && ok;                        // MA 0x0018e480
    return ok;
}

// MA 0x0012db20 MASky::Deactivate
void MASky::onRemove() {
    MAEntity::onRemove(); // MA 0x00070d20 (no-op)
    if (m_node != nullptr) {
        // The World's scene is fetched (MA 0x0002fba0) and not used.
        m_node->destroyTree(); // slot 4
        m_node = nullptr;
    }
}

// MA 0x0012e950 MASky::CopyFrom. The original asks IsKindOf(MASky) of the
// source and ignores the answer. OpenMA: copied only from an MASky.
void MASky::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MASky"))) {
        const auto& s = static_cast<const MASky&>(src);
        if (&s != this)
            m_modelPath = s.m_modelPath;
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
    MAEntity::copyFrom(src, keepIdentity); // MA 0x00103380
}

// MA 0x0012db00 MASky::GetClassInfo
const moe::ClassInfo* MASky::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MASky");
    return info;
}

// MA 0x0012ea50 MASky::SaveProperties
bool MASky::saveProperties(moe::PropertyBag& bag) {
    bag.set("TerrainSky", Variant::makeString(m_modelPath)); // MA 0x0002c950
    bag.set("TerrainSkyScale", Variant::makeVec3(m_scale));
    bag.set("TerrainSkyOffset", Variant::makeVec3(m_offset));
    bag.set("FogColorRed", Variant::makeUInt8(colourByte(m_fogColour[1])));
    bag.set("FogColorGreen", Variant::makeUInt8(colourByte(m_fogColour[2])));
    bag.set("FogColorBlue", Variant::makeUInt8(colourByte(m_fogColour[3])));
    bag.set("FogOn", Variant::makeInt32(m_fogOn ? 1 : 0));
    bag.set("FogStart", Variant::makeFloat(m_fogStart));
    bag.set("FogEnd", Variant::makeFloat(m_fogEnd));
    bag.set("MotionSpeed", Variant::makeFloat(m_motionSpeed));
    bag.set("WindDirection", Variant::makeVec3(m_windDirection));
    bag.set("WindSpeed", Variant::makeFloat(m_windSpeed));
    return true;
}

// MA 0x0012f1c0 MASky::LoadProperties. The floats are AsFloat's x87 results
// stored as floats; the colour bytes become floats as FILD(byte) * 1/255
// (0x002e97f4), each rounded once.
bool MASky::loadProperties(const moe::PropertyBag& bag) {
    m_modelPath = mission_detail::cString(bag.get("TerrainSky", Variant::makeString(m_modelPath)));
    m_scale = bag.get("TerrainSkyScale", Variant::makeVec3(m_scale)).asVec3();
    m_offset = bag.get("TerrainSkyOffset", Variant::makeVec3(m_offset)).asVec3();
    m_fogStart = bag.get("FogStart", Variant::makeFloat(m_fogStart)).asFloat();
    m_fogEnd = bag.get("FogEnd", Variant::makeFloat(m_fogEnd)).asFloat();
    const std::uint8_t red = bag.get("FogColorRed", Variant::makeUInt8(colourByte(m_fogColour[1]))).asUInt8();
    const std::uint8_t green =
        bag.get("FogColorGreen", Variant::makeUInt8(colourByte(m_fogColour[2]))).asUInt8();
    const std::uint8_t blue =
        bag.get("FogColorBlue", Variant::makeUInt8(colourByte(m_fogColour[3]))).asUInt8();
    m_fogColour[1] = static_cast<float>(static_cast<X87>(red) * kInv255);
    m_fogColour[2] = static_cast<float>(static_cast<X87>(green) * kInv255);
    m_fogColour[3] = static_cast<float>(static_cast<X87>(blue) * kInv255);
    m_fogOn = bag.get("FogOn", Variant::makeInt32(m_fogOn ? 1 : 0)).asInt32() != 0;
    m_motionSpeed = bag.get("MotionSpeed", Variant::makeFloat(m_motionSpeed)).asFloat();
    m_windDirection = bag.get("WindDirection", Variant::makeVec3(m_windDirection)).asVec3();
    m_windSpeed = bag.get("WindSpeed", Variant::makeFloat(m_windSpeed)).asFloat();
    return true;
}

// MA 0x0012dd90 (unnamed)
void MASky::updateSkyTransform() {
    if (m_node != nullptr)               // OpenMA: checked
        m_node->updateTransforms(false); // slot 29
}

// MA 0x0012dda0 MASky::GetFog
void MASky::getFog(bool* on, float* colour, float* start, float* end) const {
    *on = m_fogOn;
    *start = m_fogStart;
    *end = m_fogEnd;
    for (std::size_t i = 0; i < 4; ++i)
        colour[i] = m_fogColour[i];
}

// MA 0x0012e200 MASky::GetFogColorPacked
std::array<std::uint8_t, 4> MASky::fogColorPacked() const {
    return packedBytes(packColour(m_fogColour));
}

// MA 0x0012e290 MASky::SetFogColorPacked
void MASky::setFogColorPacked(std::uint32_t packed) {
    const ColorF c = ColorF::fromPacked(packed); // MA 0x0008c8c0
    for (std::size_t i = 0; i < 4; ++i)
        m_fogColour[i] = c.v[i];
    if (m_node != nullptr)                                                  // OpenMA: checked
        m_node->setFog(m_fogOn, m_fogStart, m_fogEnd, packedBytes(packed)); // MA 0x0018e740
}

// MA 0x0012e2f0 MASky::SetFog
void MASky::setFog(bool on, const std::array<float, 4>& colour, float start, float end) {
    m_fogOn = on;
    m_fogStart = start;
    m_fogEnd = end;
    m_fogColour = colour;
    const std::array<std::uint8_t, 4> bytes = packedBytes(packColour(m_fogColour));
    if (m_node != nullptr)                     // OpenMA: checked
        m_node->setFog(on, start, end, bytes); // MA 0x0018e740
}

} // namespace ma::game
