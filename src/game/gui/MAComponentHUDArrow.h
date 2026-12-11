#pragma once

// MAComponentHUDArrow (RuntimeClass, parent MAComponent; vtable 0x2f95c0, 22
// slots, 0xac bytes, descriptor 0x34bbf4; frontend map 8.2: "HUD: Objective
// Arrow"): meant as a 3-D arrow towards the objective. Initialize keeps the
// local player's 'Mech and instantiates the "ArrowModel" scene node from the
// game's resource cache; nothing updates, places or draws it (Render is
// MAComponent's), so the arrow never shows. No retail form holds one.
//
// The secondary interfaces' thunks (+0xc the editor's attributes, MA 0x000c2670;
// +0x10 destructor only, MA 0x000c2680) are not ported (PLAN 4.6).

#include "game/gui/MAComponent.h"

#include <cstdint>
#include <memory>
#include <string>

namespace ma::engine {
class MoeEntity;
class SceneNode;
} // namespace ma::engine

namespace ma::game {

class MAComponentHUDArrow : public MAComponent {
public:
    // MA 0x000c25f0 MAComponentHUDArrow::ctor: MAComponent's; player 0, no
    // 'Mech, no model, no node; DBNode flags |= 0x10 (not 0x1).
    MAComponentHUDArrow();
    // MA 0x000c2690 MAComponentHUDArrow::dtor, MA 0x000c2760 (deleting).
    ~MAComponentHUDArrow() override;

    // MA 0x000c2700 MAComponentHUDArrow::Create (0xac bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x0038493c).
    static std::uint32_t staticClassId();

    // slot 0 MA 0x000c2480 MAComponentHUDArrow::GetRuntimeClass (descriptor 0x34bbf4)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 (+0x10) MA 0x000c2940 MAComponentHUDArrow::LoadProperties:
    // "PlayerID" (uint32), "ArrowModel" (string), then MAComponent's.
    bool loadProperties(const moe::DBPropertyBag& bag) override;
    // slot 5 (+0x14) MA 0x000c2a70 MAComponentHUDArrow::WriteAttributes.
    bool saveProperties(moe::DBPropertyBag& bag) override;
    // slot 6 (+0x18) MA 0x000c2560 MAComponentHUDArrow::Initialize: the
    // base's; in a game the local player's vehicle when it is an MAMech;
    // with a model, its node instantiated from the World's resource cache
    // (false when there is none).
    bool initialize() override;
    // slot 7 (+0x1c) MA 0x000c2490 MAComponentHUDArrow::Release: the node's
    // tree destroyed (SceneNode slot 4), the 'Mech forgotten, then
    // GoGuiComponent's.
    void release() override;
    // slot 8 (+0x20) MA 0x000c24d0 MAComponentHUDArrow::GetTypeName.
    const char* typeDescription() const override { return "HUD: Objective Arrow"; }
    // slot 13 (+0x34) MA 0x000c24c0 MAComponentHUDArrow::Render (shared with
    // MAComponentSound): MAComponent's answer.
    bool render() override { return MAComponent::render(); }
    // slot 14 (+0x38): MA 0x0008b690 (shared); slot 15: GoGuiComponent's.

    std::uint32_t playerId() const { return m_playerId; }
    engine::MoeEntity* mech() const { return m_mech; }
    const std::string& arrowModel() const { return m_arrowModel; }
    engine::SceneNode* node() const { return m_node; }

private:
    std::uint32_t m_playerId = 0;        // +0x94 "PlayerID"
    engine::MoeEntity* m_mech = nullptr; // +0x98
    std::string m_arrowModel;            // +0x9c "ArrowModel" (.node)
    engine::SceneNode* m_node = nullptr; // +0xa8
};

} // namespace ma::game
