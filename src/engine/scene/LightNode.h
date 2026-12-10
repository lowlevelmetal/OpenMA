#pragma once

// The light nodes (LIGHT, type 6; local/re/maps/scene.md 4.5, 4.8;
// vtables.md 7.1). LightNode (vtable 0x2ecab0, 53 slots, 0x190 bytes,
// constructor MA 0x0005b9e0) is the abstract base of four kinds:
//
//   DirectionalLightNode (kind 2, vtable 0x2ec220): a renderer directional
//                        light along the node's local rotation;
//   PointLightNode       (kind 3, vtable 0x2ec338): a point light at the
//                        node's world position with a radius;
//   SpotLightNode        (kind 4, vtable 0x2ec458): a spot light at the world
//                        position along the world matrix, with a radius and
//                        inner and outer angles;
//   FakeLightNode        (kind 5, vtable 0x2ec590): no renderer light, only a
//                        glow and the terrain's lightmap stamp.
//
// Every kind may have a glow (LightGlow, drawn through the render item at
// +0x164, which reports itself transparent) and the lightmap stamp settings
// the terrain reads (light_lightmap_*: whether the light stamps the ground,
// the heights and radii it does so between, the colours at both ends).
// Turning a light on or off sets the node's visible bits (0 and 1); a
// light's renderer light follows the visible bit in every world-matrix
// update (ApplyEnable), and the glow's bounding sphere follows the glow.
//
// The renderer's light objects are unit E05's; calls into them go through
// engine/scene/E07Pending.h and E10Pending.h until it lands.

#include "engine/scene/RenderItem.h"
#include "engine/scene/SceneNode.h"

#include <cstdint>
#include <memory>

namespace ma::fmt {
class IniFile;
}

namespace ma::engine {

class LightGlow;

// vtable 0x2eca78 (1 slot): the light interface (id 2) of the light nodes,
// at +0x160. It has only its destructor (slot 0 MA 0x0005b470; the
// constructor MA 0x0005b460 only sets the vtable).
class LightItem {
public:
    LightItem() = default;
    LightItem(const LightItem&) = default;
    LightItem& operator=(const LightItem&) = default;
    virtual ~LightItem() = default;
};

class LightNode : public SceneNode, public LightItem, public RenderItem {
public:
    // The kinds (slot 47).
    static constexpr std::int32_t kDirectional = 2;
    static constexpr std::int32_t kPoint = 3;
    static constexpr std::int32_t kSpot = 4;
    static constexpr std::int32_t kFake = 5;

    // MA 0x0005b9e0 LightNode::LightNode: type 6, not collidable (bit 2
    // cleared), no light, no glow, no lightmap stamp; the bounding volume a
    // default SphereVolume (the "Math\Volume" heap), set with the children's
    // bounds kept.
    explicit LightNode(mgD3DRenderer* renderer);
    // MA 0x0005b570 (the destructor's body: the glow deleted), slot 0 MA
    // 0x0005bb00 (the scalar deleting destructor; the Subject's, the light
    // interface's and the render item's thunks MA 0x0005b610, 0x0005b620,
    // 0x0005b630).
    ~LightNode() override;

    // --- SceneNode slots ---------------------------------------------------------------------
    // slot 9 MA 0x0005bb20 LightNode::CopyFrom: SceneNode's; a light of its
    // own (slot 49); the renderer; a copy of the other's glow (or none); the
    // other light's colour (slot 50); the lightmap stamp settings.
    bool copyFrom(const SceneNode& other) override;
    // slot 10 MA 0x0005b490 LightNode::GetInterface: 1 the render item
    // (+0x164), 2 the light interface (+0x160).
    bool getInterface(std::int32_t id, void** out) override;
    // slot 35 MA 0x0005b4f0 LightNode::ComputeWorldMatrix: SceneNode's, then
    // slot 52 (whose answer it returns).
    bool computeWorldMatrix() override;
    // slot 39 MA 0x0005bd40 LightNode::LoadExtra: light_on (required, then
    // SetOn), light_color "r, g, b" (required, then SetColor), the glow when
    // light_glow is true (it must load), then LoadLightmapParams. A failure
    // deletes the glow.
    bool loadExtra(fmt::IniFile& ini, float version) override;

    // --- LightNode slots ------------------------------------------------------------------
    // slot 47 (pure in the base): the kind.
    virtual std::int32_t kind() const = 0;
    // slot 48 MA 0x0005bea0 LightNode::SetOn: SetVisible(on, both bits),
    // then the glow's bounds (UpdateGlowBounds).
    virtual void setOn(bool on);
    // slot 49 (pure in the base): the renderer light made.
    virtual bool createLight() = 0;
    // slot 50 MA 0x0005b540 LightNode::SetColor: the renderer light's (its
    // slot 4). The colour is four bytes B, G, R, A.
    virtual bool setColor(const std::uint32_t* color);
    // slot 51 MA 0x0005b550 LightNode::GetColor: the renderer light's (its
    // slot 5) into `out`, which it returns.
    virtual std::uint32_t* color(std::uint32_t* out);
    // slot 52 MA 0x0005b510 LightNode::ApplyEnable: the renderer light
    // enabled as the node is visible (bit 0). Returns true.
    virtual bool applyTransform();

    // --- render item slots (vtable 0x2eca7c) -----------------------------------------------
    // slot 1 MA 0x0005b640 LightNode::RenderGlow: the glow at the world
    // position with the world matrix (MA 0x0034634c, the switch of all glows,
    // is initialised to 1 and never written).
    bool render() override;
    // slot 2 MA 0x002134c0 (an /OPT:ICF "return true")
    bool prepare(const Frustum& frustum, const Vec3& eye) override {
        (void)frustum;
        (void)eye;
        return true;
    }
    // slot 3 MA 0x00203230 (the base's "return true")
    // slot 4 MA 0x00071750 (an /OPT:ICF "return true")
    bool renderProjectedShadow(const Mat44& projection) override {
        (void)projection;
        return true;
    }
    // slot 5 MA 0x00011690 (the base's "return true")
    // slot 6 MA 0x00011690 (an /OPT:ICF "return true"): glows are drawn back
    // to front with the transparent items.
    bool isTransparent() override { return true; }

    // --- non-virtual ------------------------------------------------------------------------
    // MA 0x0005b680 LightNode::LoadLightmapParams
    bool loadLightmapParams(fmt::IniFile& ini);
    // MA 0x0005bc90 (named LightNode::UpdateGlowBounds): with a glow, the
    // node's sphere volume becomes the glow's reach about the node (its
    // radius, times the largest scale when dynamic) while on, 0.0002f while
    // off, and the glow is enabled as `on`.
    bool updateGlowBounds(bool on);

    mgD3DRenderer* renderer() const { return m_renderer; }
    D3DLight* light() const { return m_light; }
    LightGlow* glow() const { return m_glow; }
    bool castsLightmap() const { return m_castsLightmap; }
    float lightmapMinHeight() const { return m_lightmapMinHeight; }
    float lightmapMaxHeight() const { return m_lightmapMaxHeight; }
    float lightmapMinRadius() const { return m_lightmapMinRadius; }
    float lightmapMaxRadius() const { return m_lightmapMaxRadius; }
    // B, G, R, A.
    const std::uint8_t* lightmapMinColor() const { return m_lightmapMinColor; }
    const std::uint8_t* lightmapMaxColor() const { return m_lightmapMaxColor; }

protected:
    // Deletes the glow (MA 0x0005bec0 LightGlow::~LightGlow, then the
    // 0x20-byte block freed).
    void deleteGlow();

    mgD3DRenderer* m_renderer = nullptr;     // +0x168
    D3DLight* m_light = nullptr;             // +0x16c
    LightGlow* m_glow = nullptr;             // +0x170
    bool m_castsLightmap = false;            // +0x174
    float m_lightmapMinHeight = 0.0f;        // +0x178 (not set by the constructor)
    float m_lightmapMaxHeight = 0.0f;        // +0x17c
    float m_lightmapMinRadius = 0.0f;        // +0x180
    float m_lightmapMaxRadius = 0.0f;        // +0x184
    std::uint8_t m_lightmapMinColor[4] = {}; // +0x188 B, G, R, A
    std::uint8_t m_lightmapMaxColor[4] = {}; // +0x18c
};

class DirectionalLightNode : public LightNode {
public:
    // MA 0x00056f80 DirectionalLightNode::DirectionalLightNode: LightNode's,
    // the name "Directional light".
    explicit DirectionalLightNode(mgD3DRenderer* renderer);
    // MA 0x00056e50 (the body: the renderer light freed, renderer slot 43),
    // slot 0 MA 0x00056f60 (thunks MA 0x00056f30, 0x00056f40, 0x00056f50).
    ~DirectionalLightNode() override;

    // slot 8 MA 0x00057010 DirectionalLightNode::Clone
    SceneNode* clone() override;
    // slot 47 MA 0x001f8680 (an /OPT:ICF "return 2")
    std::int32_t kind() const override { return kDirectional; }
    // slot 49 MA 0x00056ed0 DirectionalLightNode::CreateLight: a renderer
    // directional light (slot 39) unless it has one; false when it has.
    bool createLight() override;
    // slot 52 MA 0x00056f10 DirectionalLightNode::ApplyTransform: ApplyEnable,
    // then the light's direction from the node's local rotation.
    bool applyTransform() override;
};

class PointLightNode : public LightNode {
public:
    // MA 0x000572b0 PointLightNode::PointLightNode: the name "Point light".
    explicit PointLightNode(mgD3DRenderer* renderer);
    // MA 0x000570c0 (the body: the renderer light freed and forgotten),
    // slot 0 MA 0x000571f0 (thunks MA 0x000571c0, 0x000571d0, 0x000571e0).
    ~PointLightNode() override;

    // slot 8 MA 0x00057340 PointLightNode::Clone
    SceneNode* clone() override;
    // slot 9 MA 0x00057210 PointLightNode::CopyFrom: LightNode's, then the
    // other light's range.
    bool copyFrom(const SceneNode& other) override;
    // slot 39 MA 0x00057250 PointLightNode::LoadExtra: LightNode's, then
    // light_radius (required).
    bool loadExtra(fmt::IniFile& ini, float version) override;
    // slot 47 MA 0x0003a170 (an /OPT:ICF "return 3")
    std::int32_t kind() const override { return kPoint; }
    // slot 49 MA 0x00057150 PointLightNode::CreateLight (renderer slot 40)
    bool createLight() override;
    // slot 52 MA 0x00057190 PointLightNode::ApplyTransform: ApplyEnable, then
    // the light at the world position.
    bool applyTransform() override;

    // MA 0x000571b0: the light's range (its slot 9).
    void setRange(float range);
};

class SpotLightNode : public LightNode {
public:
    // MA 0x002ea128: degrees to radians.
    static constexpr float kDegreesToRadians = 0.017453292f;

    // MA 0x00057690 SpotLightNode::SpotLightNode: the name "Spot light".
    explicit SpotLightNode(mgD3DRenderer* renderer);
    // MA 0x000573f0 (the body: the renderer light freed), slot 0 MA
    // 0x00057530 (thunks MA 0x00057500, 0x00057510, 0x00057520).
    ~SpotLightNode() override;

    // slot 8 MA 0x00057720 SpotLightNode::Clone
    SceneNode* clone() override;
    // slot 9 MA 0x00057550 SpotLightNode::CopyFrom: LightNode's, then the
    // other light's range and angles.
    bool copyFrom(const SceneNode& other) override;
    // slot 39 MA 0x000575c0 SpotLightNode::LoadExtra: LightNode's, then
    // light_radius, light_innerangle and light_outerangle (degrees), each
    // required and set as it is read.
    bool loadExtra(fmt::IniFile& ini, float version) override;
    // slot 47 MA 0x0003ded0 (an /OPT:ICF "return 4")
    std::int32_t kind() const override { return kSpot; }
    // slot 49 MA 0x00057470 SpotLightNode::CreateLight (renderer slot 41)
    bool createLight() override;
    // slot 52 MA 0x000574b0 SpotLightNode::ApplyTransform: ApplyEnable, the
    // light at the world position, along the world matrix.
    bool applyTransform() override;
};

class FakeLightNode : public LightNode {
public:
    // MA 0x00057880 FakeLightNode::FakeLightNode: the name "Fake light".
    explicit FakeLightNode(mgD3DRenderer* renderer);
    // MA 0x000577d0 (the body), slot 0 MA 0x00057840 (thunks MA 0x00057810,
    // 0x00057820, 0x00057830).
    ~FakeLightNode() override;

    // slot 8 MA 0x00057910 FakeLightNode::Clone
    SceneNode* clone() override;
    // slot 47 MA 0x001a9c50 (an /OPT:ICF "return 5")
    std::int32_t kind() const override { return kFake; }
    // slot 49 MA 0x00057800 FakeLightNode::CreateLight: no renderer light.
    bool createLight() override;
    // slot 50 MA 0x00071750 (an /OPT:ICF "return true"): the colour is not
    // kept.
    bool setColor(const std::uint32_t* color) override {
        (void)color;
        return true;
    }
    // slot 51 MA 0x00057860 FakeLightNode::GetColor: black.
    std::uint32_t* color(std::uint32_t* out) override;
};

} // namespace ma::engine
