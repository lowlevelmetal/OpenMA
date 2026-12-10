#include "engine/scene/LightNode.h"

#include "core/X87.h"
#include "engine/render/materials/D3DLight.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/scene/E07Pending.h"
#include "engine/scene/LightGlow.h"
#include "engine/spatial/BoundingVolume.h"
#include "fmt/IniFile.h"

namespace ma::engine {

using namespace node_flags;

namespace {

// MA 0x0034634c: draws the glows; initialised to 1 and never written.
constexpr bool kDrawGlows = true;

// MA 0x002e9e64, 0x002eb7c4: without light_lightmap, the stamp's colours
// are the glow's halved (the near end) and that times 0.75 (the far end).
constexpr float kLightmapNearColor = 0.5f;
constexpr float kLightmapFarColor = 0.75f;

// The byte of ftol(c * factor) (MA 0x001d0a50 _ftol2, the low byte stored).
std::uint8_t scaleByte(std::uint8_t c, float factor) {
    return static_cast<std::uint8_t>(ftol32(static_cast<X87>(c) * factor));
}

// The light's slots by its class (unit E05). OpenMA: a light node made
// without a renderer (tests) has no light; the original has one here.
mgD3DPointLight* pointLight(D3DLight* light) {
    return static_cast<mgD3DPointLight*>(light);
}

mgD3DSpotLight* spotLight(D3DLight* light) {
    return static_cast<mgD3DSpotLight*>(light);
}

} // namespace

// --- LightNode ----------------------------------------------------------------------------

// MA 0x0005b9e0 LightNode::LightNode
LightNode::LightNode(mgD3DRenderer* renderer) : m_renderer(renderer) {
    m_type = static_cast<std::int32_t>(SceneNodeType::Light);
    m_flags &= ~kCollidable;
    setBoundingVolume(std::make_unique<SphereVolume>(), false); // MA 0x001fa8d0 in "Math\Volume"
}

// MA 0x0005b570
LightNode::~LightNode() {
    deleteGlow();
}

void LightNode::deleteGlow() {
    delete m_glow;
    m_glow = nullptr;
}

// MA 0x0005bb20 LightNode::CopyFrom. Called only with light nodes (Clone).
// The glow this node had is not freed (a clone has none).
bool LightNode::copyFrom(const SceneNode& other) {
    SceneNode::copyFrom(other);
    createLight(); // slot 49
    const auto& light = static_cast<const LightNode&>(other);
    m_renderer = light.m_renderer;
    m_glow = light.m_glow != nullptr ? new LightGlow(*light.m_glow) : nullptr; // MA 0x0005c6e0
    if (light.m_light != nullptr) {
        std::uint32_t color = 0;
        light.m_light->getColor(reinterpret_cast<std::uint8_t*>(&color)); // the other light's slot 5
        setColor(&color);                                                 // slot 50
    }
    m_castsLightmap = light.m_castsLightmap;
    m_lightmapMinHeight = light.m_lightmapMinHeight;
    m_lightmapMaxHeight = light.m_lightmapMaxHeight;
    m_lightmapMinRadius = light.m_lightmapMinRadius;
    m_lightmapMaxRadius = light.m_lightmapMaxRadius;
    m_lightmapMinColor[2] = light.m_lightmapMinColor[2];
    m_lightmapMinColor[1] = light.m_lightmapMinColor[1];
    m_lightmapMinColor[0] = light.m_lightmapMinColor[0];
    m_lightmapMinColor[3] = light.m_lightmapMinColor[3];
    m_lightmapMaxColor[2] = light.m_lightmapMaxColor[2];
    m_lightmapMaxColor[1] = light.m_lightmapMaxColor[1];
    m_lightmapMaxColor[0] = light.m_lightmapMaxColor[0];
    m_lightmapMaxColor[3] = light.m_lightmapMaxColor[3];
    return true;
}

// MA 0x0005b490 LightNode::GetInterface
bool LightNode::getInterface(std::int32_t id, void** out) {
    if (id == 1) {
        *out = static_cast<RenderItem*>(this);
        return true;
    }
    if (id == 2) {
        *out = static_cast<LightItem*>(this);
        return true;
    }
    return false;
}

// MA 0x0005b4f0 LightNode::ComputeWorldMatrix
bool LightNode::computeWorldMatrix() {
    SceneNode::computeWorldMatrix();
    return applyTransform(); // slot 52
}

// MA 0x0005bd40 LightNode::LoadExtra. The original's report of a missing key
// (MA 0x00011a10) is compiled out.
bool LightNode::loadExtra(fmt::IniFile& ini, float version) {
    bool on = false;
    if (ini.getBool("light_on", on)) {
        setOn(on); // slot 48
        int red = 0;
        int green = 0;
        int blue = 0;
        if (ini.scan("light_color", " %i, %i, %i", &red, &green, &blue) == 3) {
            // B, G, R; the alpha byte is an uninitialised stack byte in the
            // original (OpenMA: 0).
            const std::uint32_t color = static_cast<std::uint32_t>(static_cast<std::uint8_t>(blue)) |
                                        (static_cast<std::uint32_t>(static_cast<std::uint8_t>(green)) << 8) |
                                        (static_cast<std::uint32_t>(static_cast<std::uint8_t>(red)) << 16);
            setColor(&color); // slot 50
            bool glow = false;
            if (!ini.getBool("light_glow", glow) || !glow) {
                loadLightmapParams(ini);
                return true;
            }
            m_glow = new LightGlow(); // MA 0x0005c080 in a 0x20-byte block
            if (m_glow->load(ini, version, m_renderer)) {
                loadLightmapParams(ini);
                return true;
            }
            deleteGlow();
            return false;
        }
    }
    deleteGlow();
    return false;
}

// MA 0x0005bea0 LightNode::SetOn
void LightNode::setOn(bool on) {
    setVisible(on, 1);
    updateGlowBounds(on);
}

// MA 0x0005b540 LightNode::SetColor (a jump to the light's slot 4)
bool LightNode::setColor(const std::uint32_t* color) {
    if (m_light != nullptr)                                              // OpenMA: see pointLight
        m_light->setColor(reinterpret_cast<const std::uint8_t*>(color)); // the light's slot 4
    return true;
}

// MA 0x0005b550 LightNode::GetColor
std::uint32_t* LightNode::color(std::uint32_t* out) {
    if (m_light != nullptr)                                      // OpenMA: see pointLight
        m_light->getColor(reinterpret_cast<std::uint8_t*>(out)); // the light's slot 5
    return out;
}

// MA 0x0005b510 LightNode::ApplyEnable
bool LightNode::applyTransform() {
    if (m_light != nullptr)
        m_light->enable((m_flags & kVisible) != 0); // the light's slot 2
    return true;
}

// MA 0x0005b640 LightNode::RenderGlow
bool LightNode::render() {
    if (m_glow != nullptr && kDrawGlows) {
        // OpenMA (frame rate): the blended world matrix (the current one at
        // alpha 1).
        const Mat44 world = RenderItem::drawnWorld(*this);
        m_glow->render(world.row(3), world, m_renderer);
    }
    return true;
}

// MA 0x0005b680 LightNode::LoadLightmapParams
bool LightNode::loadLightmapParams(fmt::IniFile& ini) {
    bool lightmap = false;
    if (ini.getBool("light_lightmap", lightmap)) {
        if (!lightmap)
            return true;
        // The six keys with their defaults (5.0, the colours 0x80 grey with
        // the alpha 0xff); a colour that is given keeps the alpha it had.
        m_castsLightmap = true;
        constexpr float kDefault = 5.0f; // 0x40a00000
        float value = 0.0f;
        m_lightmapMinRadius = ini.scan("light_lightmap_min_radius", " %f", &value) != 0 ? value : kDefault;
        m_lightmapMaxRadius = ini.scan("light_lightmap_max_radius", " %f", &value) != 0 ? value : kDefault;
        m_lightmapMinHeight = ini.scan("light_lightmap_min_height", " %f", &value) != 0 ? value : kDefault;
        m_lightmapMaxHeight = ini.scan("light_lightmap_max_height", " %f", &value) != 0 ? value : kDefault;
        const auto readColor = [&ini](std::string_view key, std::uint8_t* bgra) {
            int red = 0;
            int green = 0;
            int blue = 0;
            if (ini.scan(key, " %i, %i, %i", &red, &green, &blue) == 3) {
                bgra[2] = static_cast<std::uint8_t>(red);
                bgra[1] = static_cast<std::uint8_t>(green);
                bgra[0] = static_cast<std::uint8_t>(blue);
            } else {
                bgra[2] = 0x80;
                bgra[1] = 0x80;
                bgra[0] = 0x80;
                bgra[3] = 0xff;
            }
        };
        readColor("light_lightmap_min_color", m_lightmapMinColor);
        readColor("light_lightmap_max_color", m_lightmapMaxColor);
        return true;
    }
    // Without the key: a light that is on (or has an enabled glow) stamps
    // between 2 and 30 units of height and 8 and 48 of radius, in its glow's
    // colour halved near and times 0.375 far.
    m_castsLightmap = (m_flags & kVisible) != 0 || (m_glow != nullptr && m_glow->enabled());
    m_lightmapMinHeight = 2.0f;  // 0x40000000
    m_lightmapMaxHeight = 30.0f; // 0x41f00000
    m_lightmapMinRadius = 8.0f;  // 0x41000000
    m_lightmapMaxRadius = 48.0f; // 0x42400000
    std::uint8_t glow[4] = {};
    if (m_glow != nullptr) {
        m_glow->color(glow);
    } else {
        // The original leaves the high byte of its IniFile argument's address
        // as the alpha (OpenMA: 0).
        glow[3] = 0;
    }
    m_lightmapMinColor[1] = glow[1];
    m_lightmapMinColor[2] = glow[2];
    m_lightmapMinColor[0] = glow[0];
    m_lightmapMinColor[3] = glow[3];
    m_lightmapMinColor[2] = scaleByte(m_lightmapMinColor[2], kLightmapNearColor);
    m_lightmapMinColor[1] = scaleByte(m_lightmapMinColor[1], kLightmapNearColor);
    m_lightmapMinColor[0] = scaleByte(m_lightmapMinColor[0], kLightmapNearColor);
    m_lightmapMaxColor[2] = m_lightmapMinColor[2];
    m_lightmapMaxColor[1] = m_lightmapMinColor[1];
    m_lightmapMaxColor[0] = m_lightmapMinColor[0];
    m_lightmapMaxColor[3] = m_lightmapMinColor[3];
    m_lightmapMaxColor[2] = scaleByte(m_lightmapMaxColor[2], kLightmapFarColor);
    m_lightmapMaxColor[1] = scaleByte(m_lightmapMaxColor[1], kLightmapFarColor);
    m_lightmapMaxColor[0] = scaleByte(m_lightmapMaxColor[0], kLightmapFarColor);
    return true;
}

// MA 0x0005bc90 (named LightNode::UpdateGlowBounds)
bool LightNode::updateGlowBounds(bool on) {
    if (m_glow == nullptr)
        return true;
    float radius = 0.0002f; // 0x3951b717
    if (on)
        radius = static_cast<float>(m_glow->maxRadius()); // MA 0x0005bf10
    Sphere sphere;
    sphere.set(Vec3{0.0f, 0.0f, 0.0f}, radius); // MA 0x001fac70
    // The volume's slot 3 (its kind) is called and not used; the volume is
    // the constructor's SphereVolume.
    if (auto* volume = static_cast<SphereVolume*>(m_volume.get()))
        volume->setLocal(sphere);
    m_glow->setEnabled(on); // MA 0x0001f690
    return true;
}

// --- DirectionalLightNode ------------------------------------------------------------------

// MA 0x00056f80 DirectionalLightNode::DirectionalLightNode
DirectionalLightNode::DirectionalLightNode(mgD3DRenderer* renderer) : LightNode(renderer) {
    m_name = "Directional light";
}

// MA 0x00056e50 (named CameraNode::Helper_56e50)
DirectionalLightNode::~DirectionalLightNode() {
    if (m_renderer != nullptr)             // OpenMA: a light without a renderer (tests)
        m_renderer->destroyLight(m_light); // slot 43
}

// MA 0x00057010 DirectionalLightNode::Clone (CopyFrom's answer is not
// checked).
SceneNode* DirectionalLightNode::clone() {
    auto* node = new DirectionalLightNode(m_renderer);
    node->copyFrom(*this);
    return node;
}

// MA 0x00056ed0 DirectionalLightNode::CreateLight
bool DirectionalLightNode::createLight() {
    if (m_light != nullptr || m_renderer == nullptr) // OpenMA: the renderer check (tests)
        return false;
    D3DLight* light = nullptr;
    const bool made = m_renderer->createDirectionalLight(&light); // slot 39
    if (made)
        m_light = light;
    return made;
}

// MA 0x00056f10 DirectionalLightNode::ApplyTransform
bool DirectionalLightNode::applyTransform() {
    LightNode::applyTransform();
    if (m_light != nullptr) // OpenMA: the original has a light here
        static_cast<mgD3DDirectionalLight*>(m_light)->setTransform(m_rotation); // the light's slot 9
    return true;
}

// --- PointLightNode ------------------------------------------------------------------------

// MA 0x000572b0 PointLightNode::PointLightNode
PointLightNode::PointLightNode(mgD3DRenderer* renderer) : LightNode(renderer) {
    m_name = "Point light";
}

// MA 0x000570c0 (named DirectionalLightNode::Helper_570c0)
PointLightNode::~PointLightNode() {
    if (m_renderer != nullptr)
        m_renderer->destroyLight(m_light);
    m_light = nullptr;
}

// MA 0x00057340 PointLightNode::Clone
SceneNode* PointLightNode::clone() {
    auto* node = new PointLightNode(m_renderer);
    node->copyFrom(*this);
    return node;
}

// MA 0x00057210 PointLightNode::CopyFrom (the range passed as a float)
bool PointLightNode::copyFrom(const SceneNode& other) {
    LightNode::copyFrom(other);
    const auto& light = static_cast<const PointLightNode&>(other);
    if (m_light != nullptr && light.m_light != nullptr)                    // OpenMA: see pointLight
        pointLight(m_light)->setRange(pointLight(light.m_light)->range()); // slots 9, 12
    return true;
}

// MA 0x00057250 PointLightNode::LoadExtra
bool PointLightNode::loadExtra(fmt::IniFile& ini, float version) {
    if (!LightNode::loadExtra(ini, version))
        return false;
    float radius = 0.0f;
    if (ini.scan("light_radius", " %f", &radius) == 0)
        return false;                          // reported (MA 0x00011a10, compiled out)
    if (m_light != nullptr)                    // OpenMA: see pointLight
        pointLight(m_light)->setRange(radius); // the light's slot 9
    return true;
}

// MA 0x00057150 PointLightNode::CreateLight
bool PointLightNode::createLight() {
    if (m_light != nullptr || m_renderer == nullptr)
        return false;
    D3DLight* light = nullptr;
    const bool made = m_renderer->createPointLight(&light); // slot 40
    if (made)
        m_light = light;
    return made;
}

// MA 0x00057190 PointLightNode::ApplyTransform
bool PointLightNode::applyTransform() {
    LightNode::applyTransform();
    if (m_light != nullptr)
        pointLight(m_light)->setPosition(worldPosition()); // the light's slot 7
    return true;
}

// MA 0x000571b0
void PointLightNode::setRange(float range) {
    if (m_light != nullptr)                   // OpenMA: see pointLight
        pointLight(m_light)->setRange(range); // slot 9
}

// --- SpotLightNode ------------------------------------------------------------------------

// MA 0x00057690 SpotLightNode::SpotLightNode
SpotLightNode::SpotLightNode(mgD3DRenderer* renderer) : LightNode(renderer) {
    m_name = "Spot light";
}

// MA 0x000573f0
SpotLightNode::~SpotLightNode() {
    if (m_renderer != nullptr)
        m_renderer->destroyLight(m_light);
}

// MA 0x00057720 SpotLightNode::Clone
SceneNode* SpotLightNode::clone() {
    auto* node = new SpotLightNode(m_renderer);
    node->copyFrom(*this);
    return node;
}

// MA 0x00057550 SpotLightNode::CopyFrom
bool SpotLightNode::copyFrom(const SceneNode& other) {
    LightNode::copyFrom(other);
    D3DLight* source = static_cast<const SpotLightNode&>(other).m_light;
    if (m_light == nullptr || source == nullptr) // OpenMA: see pointLight
        return true;
    spotLight(m_light)->setRange(spotLight(source)->range()); // slots 13, 14
    spotLight(m_light)->setTheta(spotLight(source)->theta()); // slots 15, 16 (the inner angle)
    spotLight(m_light)->setPhi(spotLight(source)->phi());     // slots 17, 18 (the outer angle)
    return true;
}

// MA 0x000575c0 SpotLightNode::LoadExtra
bool SpotLightNode::loadExtra(fmt::IniFile& ini, float version) {
    if (!LightNode::loadExtra(ini, version))
        return false;
    float value = 0.0f;
    if (ini.scan("light_radius", " %f", &value) == 0)
        return false;
    if (m_light != nullptr)                  // OpenMA: see pointLight
        spotLight(m_light)->setRange(value); // the light's slot 13
    if (ini.scan("light_innerangle", " %f", &value) == 0)
        return false;
    if (m_light != nullptr)
        spotLight(m_light)->setTheta(
            static_cast<float>(static_cast<X87>(value) * kDegreesToRadians)); // slot 15
    if (ini.scan("light_outerangle", " %f", &value) == 0)
        return false;
    if (m_light != nullptr)
        spotLight(m_light)->setPhi(
            static_cast<float>(static_cast<X87>(value) * kDegreesToRadians)); // slot 17
    return true;
}

// MA 0x00057470 SpotLightNode::CreateLight
bool SpotLightNode::createLight() {
    if (m_light != nullptr || m_renderer == nullptr)
        return false;
    D3DLight* light = nullptr;
    const bool made = m_renderer->createSpotLight(&light); // slot 41
    if (made)
        m_light = light;
    return made;
}

// MA 0x000574b0 SpotLightNode::ApplyTransform: the direction is a
// matrix-form Transform of the world matrix (MA 0x001f5560).
bool SpotLightNode::applyTransform() {
    LightNode::applyTransform();
    if (m_light != nullptr) {
        spotLight(m_light)->setPosition(worldPosition()); // slot 7
        Transform direction;
        direction.setMatrix(m_world);
        spotLight(m_light)->setTransform(direction); // slot 9
    }
    return true;
}

// --- FakeLightNode ------------------------------------------------------------------------

// MA 0x00057880 FakeLightNode::FakeLightNode
FakeLightNode::FakeLightNode(mgD3DRenderer* renderer) : LightNode(renderer) {
    m_name = "Fake light";
}

// MA 0x000577d0
FakeLightNode::~FakeLightNode() = default;

// MA 0x00057910 FakeLightNode::Clone
SceneNode* FakeLightNode::clone() {
    auto* node = new FakeLightNode(m_renderer);
    node->copyFrom(*this);
    return node;
}

// MA 0x00057800 FakeLightNode::CreateLight
bool FakeLightNode::createLight() {
    m_light = nullptr;
    return true;
}

// MA 0x00057860 FakeLightNode::GetColor: B, G, R 0; the alpha is the high
// byte of the argument's own address in the original (OpenMA: 0).
std::uint32_t* FakeLightNode::color(std::uint32_t* out) {
    *out = 0;
    return out;
}

} // namespace ma::engine
