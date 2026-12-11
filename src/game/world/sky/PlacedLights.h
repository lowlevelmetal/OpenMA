#pragma once

// The lights a level places as entities (unit G19): MAPointLight and
// MASpotLight (MADummyObj subclasses with a colour, a radius and an on
// switch) and MADirectionalLight (an MAEntity with a colour, a direction and
// an on switch). Each active one owns a light node of the scene (unit E10)
// that it adds to the scene and refreshes from its fields every frame (slot
// 21, which MAEntity::Update calls). The spot light never makes its node:
// its Activate is MAEntity's alone. No shipped level places a point or a spot
// light; Mission01 has one directional light.
//
// Frame rate (PLAN 4.11): the light nodes are scene nodes; what they light
// with is the game frame's.

#include "core/Math.h"
#include "core/Transform.h"
#include "game/entity/MADummyObj.h"
#include "game/entity/MAEntity.h"

#include <array>
#include <cstdint>
#include <memory>

namespace ma::engine {
class LightNode;
} // namespace ma::engine

namespace ma::game {

// A light's colour: four bytes in memory order B, G, R, A (the light node's
// SetColor takes them as one 32-bit colour).
using LightColour = std::array<std::uint8_t, 4>;

// MAPointLight (MoeClassInfo 0x0034cb40, 0xb4 bytes, primary vtable
// 0x00305f10 with 26 slots, property interface 0x00305f04 at +0x20, message
// receiver 0x00305efc at +0x24). Slots it keeps from MADummyObj: 0, 5, 6, 8,
// 11-13, 15, 19, 22-25; slot 2 MA 0x00179cc0 (a forward to MAEntity's
// Validate), 3 MA 0x00131af0 ("true"), 7 MA 0x00131b10 (MAEntity's Update,
// written by unit G04), the receiver's slot 0 MA 0x00131b00 (MoeEntity's
// HandleMessage). Slots 16-18 (MA 0x00132210 DeclareAttributes, 0x00132390
// SetAttribute, 0x00131bb0 GetAttribute) are the editor's.
class MAPointLight : public MADummyObj {
public:
    // MA 0x00131b30 MAPointLight::MAPointLight: MADummyObj's; flag 0x8; radius
    // 20, on, no node, colour B 0x96, G 0xaa, R 0xaf, A 0xff.
    MAPointLight();
    // MA 0x00131cc0 MAPointLight::Create (0xb4 bytes).
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 (+0x04) MA 0x00131b90 (scalar deleting), MA 0x00131a40 (the
    // vtables reset, then MADummyObj's destructor MA 0x0017c130).
    ~MAPointLight() override;
    // slot 4 (+0x10) MA 0x00131b20: "Point Light".
    const char* typeName() const override;
    // slot 9 (+0x24) MA 0x00131a60 (unnamed; OpenMA:
    // MAPointLight::Activate): MAEntity's (MA 0x00122280); a point light node
    // made by the scene manager, given the colour, the switch, the radius and
    // the position, added to the scene (dynamic) and owned by this entity.
    // True.
    bool activate() override;
    // slot 10 (+0x28) MA 0x001321d0 (unnamed, MASpotLight's too; OpenMA:
    // OnRemove): MADummyObj's (MA 0x00124670, a no-op), then the light
    // node's tree destroyed and forgotten.
    void onRemove() override;
    // slot 14 (+0x38) MA 0x00131c40 (unnamed; OpenMA: CopyFrom): the switch,
    // the colour and the radius (keepIdentity is not read), then
    // MADummyObj's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00131a30 MAPointLight::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x001322a0 (unnamed, MASpotLight's too; OpenMA:
    // SyncLight): with a node, the radius, colour, switch and position
    // given to it again. True.
    bool syncModelToBody(std::uint32_t dtMs) override;

    // +0x20 slot 0 MA 0x00131d70 MAPointLight::SaveProperties: LightOn
    // (uint32), LightColor (colour), LightRadius (float), then MADummyObj's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1 MA 0x00131f60 MAPointLight::LoadProperties: the same keys
    // with the current values as defaults, then MADummyObj's.
    bool loadProperties(const moe::PropertyBag& bag) override;

    engine::LightNode* lightNode() const { return m_light; }
    const LightColour& colour() const { return m_colour; }
    float radius() const { return m_radius; }
    bool on() const { return m_on; }

protected:
    LightColour m_colour{0x96, 0xaa, 0xaf, 0xff}; // +0xa4 LightColor
    float m_radius = 20.0f;                       // +0xa8 LightRadius
    bool m_on = true;                             // +0xac LightOn
    engine::LightNode* m_light = nullptr;         // +0xb0 (in the scene)
};

// MASpotLight (MoeClassInfo 0x0034cb68, 0xb4 bytes, primary vtable 0x00305ff0
// with 26 slots, property interface 0x00305fe4, message receiver 0x00305fdc):
// the same fields and slots as MAPointLight but for its Activate (slot 9 MA
// 0x001321c0: MAEntity's, so it never makes a node), its type name, its
// class info and its property slots (the same keys). Slots 16-18 are
// MAPointLight's editor slots.
class MASpotLight : public MADummyObj {
public:
    // MA 0x00132310 MASpotLight::MASpotLight: as MAPointLight's.
    MASpotLight();
    // MA 0x001324c0 MASpotLight::Create (0xb4 bytes).
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x00132370 (scalar deleting), MA 0x001321a0
    ~MASpotLight() override;
    // slot 4 MA 0x00132300: "Spot Light".
    const char* typeName() const override;
    // slot 9 MA 0x001321c0 (unnamed): MAEntity's (MA 0x00122280) alone.
    bool activate() override;
    // slot 10 MA 0x001321d0 (MAPointLight's): the node destroyed.
    void onRemove() override;
    // slot 14 MA 0x00132440 (unnamed): as MAPointLight's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 MA 0x00132190 MASpotLight::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 MA 0x001322a0 (MAPointLight's)
    bool syncModelToBody(std::uint32_t dtMs) override;

    // +0x20 slot 0 MA 0x00132570 MASpotLight::SaveProperties, slot 1 MA
    // 0x00132760 MASpotLight::LoadProperties: MAPointLight's keys.
    bool saveProperties(moe::PropertyBag& bag) override;
    bool loadProperties(const moe::PropertyBag& bag) override;

    engine::LightNode* lightNode() const { return m_light; }
    const LightColour& colour() const { return m_colour; }
    float radius() const { return m_radius; }
    bool on() const { return m_on; }

protected:
    LightColour m_colour{0x96, 0xaa, 0xaf, 0xff}; // +0xa4 LightColor
    float m_radius = 20.0f;                       // +0xa8 LightRadius
    bool m_on = true;                             // +0xac LightOn
    engine::LightNode* m_light = nullptr;         // +0xb0 (never made)
};

// MADirectionalLight (MoeClassInfo 0x0034cbb8, 0x110 bytes, primary vtable
// 0x00306168 with 24 slots, property interface 0x00306160, message receiver
// 0x00306158). Slots it keeps from MAEntity: 0, 5, 6, 8, 11-13, 15, 19, 22,
// 23; slot 2 MA 0x00133f70 (a forward to MAEntity's Validate), 7 MA
// 0x00124720 (MAEntity's Update), the receiver's slot 0 MA 0x00120500
// (MoeEntity's HandleMessage, then a dropped parent read). Slots 16-18 (MA
// 0x00133410 DeclareAttributes, 0x00133650 SetAttribute, 0x00133840
// GetAttribute) are the editor's.
class MADirectionalLight : public MAEntity {
public:
    // MA 0x00133560 MADirectionalLight::MADirectionalLight: MAEntity's; the
    // direction (1, -1, 1) with up (0, 1, 0) (Transform::SetPosDir, the twin
    // MA 0x001f56e0); flag 0x8; on, no node, colour B 0x96, G 0xaa, R 0xaf,
    // A 0xff.
    MADirectionalLight();
    // MA 0x00133a00 MADirectionalLight::Create (0x110 bytes).
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x00133630 (scalar deleting), MA 0x001332e0 (the vtables
    // reset, then MAEntity's destructor MA 0x00103280).
    ~MADirectionalLight() override;
    // slot 3 MA 0x001333c0 (unnamed; OpenMA: IsValidParent): an MATerrain
    // or an MAGroup, then MAEntity's (MA 0x00070d30, true); no parent: false.
    bool isValidParent(engine::MoeEntity* parent) override;
    // slot 4 MA 0x00133550: "Directional Light".
    const char* typeName() const override;
    // slot 9 MA 0x00133300 (unnamed; OpenMA: Activate): MAEntity's; a
    // directional light node made by the scene manager, given the direction,
    // the colour and the switch, added to the scene (dynamic) and owned by
    // this entity. True.
    bool activate() override;
    // slot 10 MA 0x00133380 (unnamed; OpenMA: OnRemove): MAEntity's (MA
    // 0x00070d20, a no-op), then the node's tree destroyed and forgotten.
    void onRemove() override;
    // slot 14 MA 0x00133960 (unnamed; OpenMA: CopyFrom): the switch, the
    // colour and the direction (keepIdentity is not read), then MAEntity's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 MA 0x001332d0 MADirectionalLight::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 MA 0x00133500 (unnamed; OpenMA: SyncLight): with a node, the
    // direction, colour and switch given to it again. True.
    bool syncModelToBody(std::uint32_t dtMs) override;

    // +0x20 slot 0 MA 0x00133ab0 MADirectionalLight::SaveProperties: LightOn
    // (uint32), LightColor (colour), LightDirection (vec3, the direction's
    // forward vector, Transform::GetPosDir), then MAEntity's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1 MA 0x00133cc0 MADirectionalLight::LoadProperties: LightOn
    // and LightColor with the current values as defaults; LightDirection with
    // (1, -1, 1) as its default, set with up (0, 1, 0)
    // (Transform::SetPosDir); then MAEntity's.
    bool loadProperties(const moe::PropertyBag& bag) override;

    engine::LightNode* lightNode() const { return m_light; }
    const LightColour& colour() const { return m_colour; }
    Transform& direction() { return m_direction; }
    bool on() const { return m_on; }

protected:
    LightColour m_colour{0x96, 0xaa, 0xaf, 0xff}; // +0x98 LightColor
    Transform m_direction;                        // +0xa0 LightDirection (its matrix at +0xc0)
    bool m_on = true;                             // +0x100 LightOn
    engine::LightNode* m_light = nullptr;         // +0x104 (in the scene)
};

} // namespace ma::game
