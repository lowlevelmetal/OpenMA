#pragma once

// MAComponentColorOverlay (RuntimeClass, parent MAComponent; vtable
// 0x2f4ad8, 22 slots, 0xc0 bytes, descriptor 0x34b920; frontend map 8.2:
// "Color Overlay"): a rectangle of one colour over the viewport, blended
// normally or through a material of its own (additive and subtractive), and
// optionally a frame inset inside it. Its player and "display only when
// zoomed" settings are loaded but nothing in it reads them.
//
// The controller-removed form (ControllerMonitor) recolours the overlay with
// tab id 4 (GetOverlayColor, SetOverlayColor).

#include "game/gui/MAComponent.h"

#include <cstdint>
#include <memory>

namespace ma::engine {
class mgMaterialBase;
}

namespace ma::game {

class MAComponentColorOverlay : public MAComponent {
public:
    // MA 0x000a55b0 MAComponentColorOverlay::ctor: MAComponent's; player 0,
    // not zoomed only, overlay colour 0x80 0x80 0x80 0x80 with alpha 1, no
    // frame, inset 5, thickness 1, frame colour 0x00 0x80 0x80 0xff with
    // alpha 1, blending 1, no material; DBNode flags |= 0x11.
    MAComponentColorOverlay();
    // MA 0x000a5360 MAComponentColorOverlay::dtor, MA 0x000a5650 (deleting).
    ~MAComponentColorOverlay() override;

    // MA 0x000a57b0 MAComponentColorOverlay::Create (0xc0 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x00384208).
    static std::uint32_t staticClassId();
    // OpenMA: the component as this class (IsKindOf), null otherwise.
    static MAComponentColorOverlay* from(engine::GoGuiComponent* component);

    // slot 0 MA 0x000a5350 MAComponentColorOverlay::GetRuntimeClass (descriptor 0x34b920)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 (+0x10) MA 0x000a61e0 MAComponentColorOverlay::LoadProperties:
    // "OverlayColor", "OverlayAlpha", "OverlayBlending", "PlayerID",
    // "DisplayOnlyWhenZoomed", "EnableFrame" (a Variant bool by default),
    // "FrameInset", "FrameThickNess", "FrameColor", "FrameAlpha"; then
    // MAComponent's.
    bool loadProperties(const moe::DBPropertyBag& bag) override;
    // slot 5 (+0x14) MA 0x000a5ae0 MAComponentColorOverlay::WriteAttributes
    // ("EnableFrame" as an int32).
    bool saveProperties(moe::DBPropertyBag& bag) override;
    // slot 6 (+0x18) MA 0x000a5810 MAComponentColorOverlay::Initialize: the
    // base's; without a material, the renderer's new solid material (type 0)
    // with a render state of shading 1 (mask bits 0x01 and 0x20, the bits'
    // shading 1 and bits 1 and 9 clear); with one, its render state's blend
    // set to the blending; then the overlay colour's alpha byte is
    // ftol(alpha * 128) for blending 2, else 0x80.
    bool initialize() override;
    // slot 7 (+0x1c) MA 0x000a5380 MAComponentColorOverlay::Release: the
    // material released (its slot 14), then GoGuiComponent's.
    void release() override;
    // slot 8 (+0x20) MA 0x000a53b0 MAComponentColorOverlay::GetTypeName.
    const char* typeDescription() const override { return "Color Overlay"; }
    // slot 13 (+0x34) MA 0x000a5670 MAComponentColorOverlay::Render (drawn
    // frames): the viewport filled with the overlay colour, plainly for
    // blendings 1 and 2, through the material for 3 and 4, not at all for
    // others; with the frame on, the viewport inset by FrameInset on each
    // side outlined in the frame colour with ftol(frame alpha * 128) as its
    // alpha, one pixel wide for thickness 1, else that thick.
    bool render() override;
    // slot 14 (+0x38) MA 0x0008b690 (shared): GoGuiComponent's Update.
    bool update() override { return GoGuiComponent::update(); }
    // slot 15 (+0x3c) MA 0x000a53c0 MAComponentColorOverlay::GetHelpText.
    const char* helpText() const override {
        return "A rectangular area of a single color and specific blend mode.";
    }

    // MA 0x000c3a60 (named MAComponent::Helper_c3a60; OpenMA:
    // MAComponentColorOverlay::GetOverlayColor): the overlay colour.
    Rgba8 overlayColour() const { return m_overlayColour; }
    // MA 0x00084eb0 (named MAFrontEnd::Helper_84eb0 and listed in unit G32;
    // OpenMA: MAComponentColorOverlay::SetOverlayColor, its only caller is
    // ControllerMonitor's): the overlay colour, and its alpha byte times
    // 1/255 as the overlay alpha.
    void setOverlayColour(const Rgba8& colour);

    // The front end's direct writes of the fields (unit G32: the popups of
    // MA 0x000854c0 MAFrontEnd::CreatePopupForm): the overlay colour and
    // alpha (+0x99, +0xa0), the frame on or off (+0xa4), its inset,
    // thickness, colour and alpha (+0xa8..+0xb4), the blending (+0xb8).
    void setOverlay(const Rgba8& colour, float alpha) {
        m_overlayColour = colour;
        m_overlayAlpha = alpha;
    }
    void setFrameEnabled(bool on) { m_frameEnabled = on; }
    void setFrameStyle(std::int32_t inset, std::int32_t thickness, const Rgba8& colour, float alpha) {
        m_frameInset = inset;
        m_frameThickness = thickness;
        m_frameColour = colour;
        m_frameAlpha = alpha;
    }
    void setBlending(std::int32_t blending) { m_blending = blending; }

    std::uint32_t playerId() const { return m_playerId; }
    bool displayOnlyWhenZoomed() const { return m_onlyWhenZoomed; }
    float overlayAlpha() const { return m_overlayAlpha; }
    bool frameEnabled() const { return m_frameEnabled; }
    std::int32_t frameInset() const { return m_frameInset; }
    std::int32_t frameThickness() const { return m_frameThickness; }
    const Rgba8& frameColour() const { return m_frameColour; }
    float frameAlpha() const { return m_frameAlpha; }
    std::int32_t blending() const { return m_blending; }
    engine::mgMaterialBase* material() const { return m_material; }

private:
    std::uint32_t m_playerId = 0;                     // +0x94 "PlayerID"
    bool m_onlyWhenZoomed = false;                    // +0x98 "DisplayOnlyWhenZoomed"
    Rgba8 m_overlayColour = {0x80, 0x80, 0x80, 0x80}; // +0x99 "OverlayColor"
    float m_overlayAlpha = 1.0f;                      // +0xa0 "OverlayAlpha"
    bool m_frameEnabled = false;                      // +0xa4 "EnableFrame"
    std::int32_t m_frameInset = 5;                    // +0xa8 "FrameInset"
    std::int32_t m_frameThickness = 1;                // +0xac "FrameThickNess"
    Rgba8 m_frameColour = {0x00, 0x80, 0x80, 0xff};   // +0xb0 "FrameColor"
    float m_frameAlpha = 1.0f;                        // +0xb4 "FrameAlpha"
    std::int32_t m_blending = 1;                      // +0xb8 "OverlayBlending"
    engine::mgMaterialBase* m_material = nullptr;     // +0xbc
};

} // namespace ma::game
