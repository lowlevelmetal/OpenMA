#pragma once

// MAComponentMaskedImage (RuntimeClass, parent MAComponent; vtable 0x2f99c8,
// 22 slots, 0xc8 bytes, descriptor 0x34bcb8; frontend map 8.2: "Masked
// Image"): an image shown only where a mask texture passes an alpha test:
// the mask is drawn first into the stencil (alpha reference +0xc0, clamped
// to [0, 0.99999]), then the image where the stencil allows. Each texture
// gets a material of its own (type 1). MAComponentSlider (unit G35) derives
// from it and drives the reference ("fill") to show a part of the image.
//
// Frame rate (PLAN 4.11): Render only draws; the reference is the game's
// (set in game frames by the subclasses).

#include "game/gui/MAComponent.h"

#include <cstdint>
#include <memory>
#include <string>

namespace ma::engine {
class mgMaterialBase;
}

namespace ma::game {

class MAComponentMaskedImage : public MAComponent {
public:
    // The largest alpha reference Render uses (the float 0x3f7ff972 at
    // 0x002f99b0, 0.99999).
    static const float kMaxReference;

    // MA 0x000c4580 MAComponentMaskedImage::ctor: MAComponent's; no texture
    // name and material, alpha 0x80, colour 0x80 0x80 0x80 0xff, blending 2,
    // no mask name and material, reference 0, any parent state. Unlike the
    // other MA components it leaves the DBNode flags as they are.
    MAComponentMaskedImage();
    // MA 0x000c44c0 MAComponentMaskedImage::dtor, MA 0x000c4560 (deleting).
    ~MAComponentMaskedImage() override;

    // MA 0x000c4650 MAComponentMaskedImage::Create (0xc8 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x00384960).
    static std::uint32_t staticClassId();

    // slot 0 MA 0x000c3d80 MAComponentMaskedImage::GetRuntimeClass (descriptor 0x34bcb8)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 (+0x10) MA 0x000c4a40 MAComponentMaskedImage::LoadProperties:
    // "TextureName", "TextureColor", "TextureAlpha", "TextureBlending",
    // "MaskTextureName", "ParentStateRequiredToShow"; then MAComponent's.
    bool loadProperties(const moe::DBPropertyBag& bag) override;
    // slot 5 (+0x14) MA 0x000c4d40 MAComponentMaskedImage::WriteAttributes.
    bool saveProperties(moe::DBPropertyBag& bag) override;
    // slot 6 (+0x18) MA 0x000c3f70 MAComponentMaskedImage::Initialize: the
    // base's; without a texture name true. The renderer's texture of the
    // name (false when not found): a new material (type 1, the old one
    // released) gets it (flag 1). With a mask name and its texture found,
    // a new mask material gets it (flag 0) and its render state gains mask
    // bit 0x10 and bit 0x100. The renderer's references to the textures are
    // released. True.
    bool initialize() override;
    // slot 7 (+0x1c) MA 0x000c3d90 MAComponentMaskedImage::Release: the mask
    // material, then the material, released (their slot 14), then
    // GoGuiComponent's.
    void release() override;
    // slot 8 (+0x20) MA 0x000c3dd0 MAComponentMaskedImage::GetTypeName.
    const char* typeDescription() const override { return "Masked Image"; }
    // slot 13 (+0x34) MA 0x000c42a0 MAComponentMaskedImage::Render (drawn
    // frames): true without drawing when the parent's state hides it or
    // either material is missing. The alpha test at the clamped reference;
    // the mask drawn into the stencil (the renderer's slots 24-28 in the
    // original's sequence) in 0x80 0x80 0x80 0xff; the stencil and alpha
    // states switched; the image's render state applied
    // (applyRenderState) and the image drawn where the stencil passes,
    // with the colour and the alpha's low byte; the states restored.
    bool render() override;
    // slot 15 (+0x3c) MA 0x000c3de0 MAComponentMaskedImage::GetHelpText.
    const char* helpText() const override {
        return "Displays the area of an image specified by an image mask.";
    }

    // MA 0x000c40f0: "Visible Only When Parent Component State" allows
    // drawing (MAComponent::parentStateAllows with +0xc4).
    bool parentStateShows() const;
    // MA 0x000c4170: the material's render state for the image. Blendings
    // 1 and 2 turn point filtering on and z writes off (bits |= 0x100,
    // bits &= ~0x400, mask |= 0x110), and blending 2 becomes 1 when the
    // alpha is 0xff; SetBlend(blending); point filtering again (bits 0x100,
    // mask 0x10); the alpha / 255 as the opacity when the unrounded value
    // lies in [0, 1] (mask 0x40; 0xff gives just over 1, so an opaque image
    // sets none); shading 1 (bits 1:0 = 1, mask 1). Set back into the
    // material. Nothing without a material.
    void applyRenderState();

    const std::string& textureName() const { return m_textureName; }
    engine::mgMaterialBase* material() const { return m_material; }
    std::int32_t alpha() const { return m_alpha; }
    const Rgba8& colour() const { return m_colour; }
    std::int32_t blending() const { return m_blending; }
    const std::string& maskTextureName() const { return m_maskTextureName; }
    engine::mgMaterialBase* maskMaterial() const { return m_maskMaterial; }
    float reference() const { return m_reference; }
    // +0xc0, the alpha reference (MAComponentSlider's fill).
    void setReference(float reference) { m_reference = reference; }
    std::int32_t parentStateRequired() const { return m_parentStateRequired; }

protected:
    std::string m_textureName;                        // +0x94 "TextureName"
    engine::mgMaterialBase* m_material = nullptr;     // +0xa0
    std::int32_t m_alpha = 0x80;                      // +0xa4 "TextureAlpha"
    Rgba8 m_colour = {0x80, 0x80, 0x80, 0xff};        // +0xa8 "TextureColor"
    std::int32_t m_blending = 2;                      // +0xac "TextureBlending"
    std::string m_maskTextureName;                    // +0xb0 "MaskTextureName"
    engine::mgMaterialBase* m_maskMaterial = nullptr; // +0xbc
    float m_reference = 0.0f;                         // +0xc0
    std::int32_t m_parentStateRequired = 0;           // +0xc4 "ParentStateRequiredToShow"
};

} // namespace ma::game
