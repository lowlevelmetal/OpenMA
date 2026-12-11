#pragma once

// MAComponentCompass (RuntimeClass, parent MAComponent; vtable 0x2f89f0, 23
// slots, 0xc8 bytes, descriptor 0x34bbc4; frontend map 8.2: "HUD: Compass"):
// a material (.mat, "TextureName") whose texture's source rectangle is drawn
// into the viewport turned by the local player's heading: -pi/2 minus the
// vehicle's heading, minus the torso's twist for an MAMech whose torso turns
// apart from its legs. Slot 22 (HeadingAngle) gives the angle; the
// directicator overrides it to point at the current objective.
//
// Frame rate (PLAN 4.11): the original's Render calls slot 22, which reads
// the player's vehicle and, for the directicator, the objective's distance
// and whether to draw, which the directicator's Update reads. OpenMA calls
// it at the end of update (game frames) for a component the form draws
// (MAComponent::isDrawnByForm) and keeps the angle; Render only draws.
//
// The secondary interfaces' thunks (+0xc the editor's attributes, MA 0x000be4f0;
// +0x10 destructor only, MA 0x000be500) are not ported (PLAN 4.6).

#include "core/X87.h"
#include "game/gui/MAComponent.h"

#include <bit>
#include <cstdint>
#include <memory>
#include <string>

namespace ma::engine {
class MoeEntity;
class mgMaterialBase;
} // namespace ma::engine

namespace ma::game {

class MAComponentCompass : public MAComponent {
public:
    // -pi/2 (0x002f89d8, the float 0xbfc90fdb) and degrees to radians
    // (0x002ea128, 0.017453292f).
    static constexpr float kMinusHalfPi = std::bit_cast<float>(0xbfc90fdbu);
    static constexpr float kDegToRad = std::bit_cast<float>(0x3c8efa35u);

    // MA 0x000be530 MAComponentCompass::ctor: MAComponent's; player 0, no
    // vehicle, no material, an empty material path, no source rectangle,
    // colour 0x80 0x80 0x80 0xff with alpha 0x80, drawn; DBNode flags |=
    // 0x11.
    MAComponentCompass();
    // MA 0x000be480 MAComponentCompass::dtor, MA 0x000be510 (deleting).
    ~MAComponentCompass() override;

    // MA 0x000be5f0 MAComponentCompass::Create (0xc8 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x00384920).
    static std::uint32_t staticClassId();

    // slot 0 MA 0x000bdfa0 MAComponentCompass::GetRuntimeClass (descriptor 0x34bbc4)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 (+0x10) MA 0x000beb00 MAComponentCompass::LoadProperties:
    // "PlayerID" (uint32), "TextureName" (the material's path),
    // "SourceRect" (rect), "TextureColor", "TextureAlpha" (int32); then
    // MAComponent's.
    bool loadProperties(const moe::DBPropertyBag& bag) override;
    // slot 5 (+0x14) MA 0x000bedb0 MAComponentCompass::WriteAttributes.
    bool saveProperties(moe::DBPropertyBag& bag) override;
    // slot 6 (+0x18) MA 0x000be130 MAComponentCompass::Initialize: the
    // base's; the vehicle refreshed; with a path, the renderer's material
    // (slot 14) and its answer.
    bool initialize() override;
    // slot 7 (+0x1c) MA 0x000bdfb0 MAComponentCompass::Release (shared with
    // the directicator): the vehicle forgotten, the material released (slot
    // 14), then GoGuiComponent's.
    void release() override;
    // slot 8 (+0x20) MA 0x000bdfe0 MAComponentCompass::GetTypeName.
    const char* typeDescription() const override { return "HUD: Compass"; }
    // slot 13 (+0x34) MA 0x000be1c0 MAComponentCompass::Render (shared with
    // the directicator; drawn frames): with a material and drawing on (or
    // the form's +0x3c set), the material's texture 0's source rectangle
    // (clamped as an image's) as texture coordinates (texels for a linear
    // texture, else divided by the size), the viewport turned by the angle,
    // the colour with the alpha's low byte. False when the material has no
    // texture.
    bool render() override;
    // slot 14 (+0x38): MA 0x0008b690 (shared, GoGuiComponent's as a bool).
    // OpenMA: then the frame-rate split of Render (prepareDraw).
    bool update() override;
    // slot 15 (+0x3c) MA 0x000bdff0 MAComponentCompass::GetHelpText.
    const char* helpText() const override { return "Player 'Mech Compass."; }
    // slot 22 (+0x58) MA 0x000be3c0 (named MAComponentCompass::Slot22;
    // OpenMA: HeadingAngle): the vehicle refreshed (no class test); without
    // one -pi/2; else float(-pi/2 - heading * k) with the body's heading
    // (degrees), minus the torso's twist times k (unrounded) for an MAMech
    // with legs (+0x4b0).
    virtual X87 headingAngle();

    std::uint32_t playerId() const { return m_playerId; }
    engine::MoeEntity* vehicle() const { return m_vehicle; }
    engine::mgMaterialBase* material() const { return m_material; }
    const std::string& materialPath() const { return m_materialPath; }
    const engine::GoGuiRect& sourceRect() const { return m_source; }
    const Rgba8& colour() const { return m_colour; }
    std::int32_t textureAlpha() const { return m_textureAlpha; }
    bool drawn() const { return m_draw; }
    // OpenMA: the angle the last game frame computed for drawing.
    float drawAngle() const { return m_drawAngle; }

protected:
    // OpenMA: what MA 0x000be1c0 Render computes before drawing, run at the
    // end of update for a component the form draws: with a material, the
    // angle (slot 22) rounded to float.
    void prepareDraw();

    std::uint32_t m_playerId = 0;                 // +0x94 "PlayerID"
    engine::MoeEntity* m_vehicle = nullptr;       // +0x98
    engine::mgMaterialBase* m_material = nullptr; // +0x9c
    std::string m_materialPath;                   // +0xa0 "TextureName"
    engine::GoGuiRect m_source{0, 0, 0, 0};       // +0xac "SourceRect"
    Rgba8 m_colour = {0x80, 0x80, 0x80, 0xff};    // +0xbc "TextureColor"
    std::int32_t m_textureAlpha = 0x80;           // +0xc0 "TextureAlpha"
    bool m_draw = true;                           // +0xc4 (the directicator clears it)
    float m_drawAngle = 0.0f;                     // OpenMA: Render's local
};

} // namespace ma::game
