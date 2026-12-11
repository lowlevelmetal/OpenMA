#pragma once

// MAComponentImage (RuntimeClass, parent MAComponent; vtable 0x2f1ff0, 22
// slots, 0xc4 bytes, descriptor 0x34af0c; frontend map 8.2: the editor's
// "Image Component"): a texture (the renderer's, by name) drawn into the
// viewport, the whole texture or a source rectangle of it clamped to the
// texture's size, tinted by a colour with an alpha (0-255, of which the
// low byte is drawn) and a blending mode (1 normal, 2 alpha, 3 additive, 4
// subtractive), optionally only while its parent component is in a given
// state. MAComponentConditionalImage derives from it.

#include "game/gui/MAComponent.h"

#include <cstdint>
#include <memory>
#include <string>

namespace ma::engine {
class mgTexture;
}

namespace ma::game {

class MAComponentImage : public MAComponent {
public:
    // MA 0x0008f1a0 MAComponentImage::ctor: MAComponent's; no texture name,
    // alpha 0x80, no texture, the whole texture, colour 0x80 0x80 0x80 0xff,
    // blending 2, any parent state; DBNode flags |= 0x11.
    MAComponentImage();
    // MA 0x0008f290 MAComponentImage::dtor, MA 0x0008f360 (deleting). The
    // texture is released by Release, not here (as the original).
    ~MAComponentImage() override;

    // MA 0x0008f300 MAComponentImage::Create (0xc4 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x00383a88).
    static std::uint32_t staticClassId();
    // OpenMA: the component as this class (IsKindOf), null otherwise.
    static MAComponentImage* from(engine::GoGuiComponent* component);

    // slot 0 MA 0x0008ed60 MAComponentImage::GetRuntimeClass (descriptor 0x34af0c)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 (+0x10) MA 0x0008f990 MAComponentImage::LoadProperties:
    // "TextureName", "Source Rect", "TextureColor", "TextureAlpha",
    // "AdditiveBlend" (0 by default; non-zero makes the blending 3 before
    // "TextureBlending" is read with it as the default),
    // "ParentStateRequiredToShow"; then MAComponent's.
    bool loadProperties(const moe::DBPropertyBag& bag) override;
    // slot 5 (+0x14) MA 0x0008fd30 MAComponentImage::WriteAttributes (no
    // "AdditiveBlend").
    bool saveProperties(moe::DBPropertyBag& bag) override;
    // slot 6 (+0x18) MA 0x0008efa0 MAComponentImage::Initialize: the base's;
    // with a texture name, the renderer's texture of that name (slot 16),
    // its answer returned.
    bool initialize() override;
    // slot 7 (+0x1c) MA 0x0008ed70 MAComponentImage::Release: the texture
    // released (its slot 10), then GoGuiComponent's.
    void release() override;
    // slot 8 (+0x20) MA 0x0008eda0 MAComponentImage::GetTypeName.
    const char* typeDescription() const override { return "Image Component"; }
    // slot 13 (+0x34) MA 0x0008f070 MAComponentImage::Render (drawn
    // frames): true without drawing when the parent's state hides it;
    // with a texture, its source rectangle (see sourceRect) drawn into the
    // viewport with the colour, the alpha's low byte as the colour's alpha,
    // and the blending.
    bool render() override;
    // slot 14 (+0x38) MA 0x0008b690 (named MAComponentHealth::Update, shared
    // by the MA classes): GoGuiComponent's Update, as a bool.
    bool update() override { return GoGuiComponent::update(); }
    // slot 15 (+0x3c) MA 0x0008edb0 MAComponentImage::GetHelpText.
    const char* helpText() const override {
        return "A static image (such as an mgTiff).  Includes colorizing, alpha, and blending mode "
               "properties.";
    }

    // MA 0x0008f380 MAComponentImage::SetTexture: the texture name (unless
    // it is the component's own string), the texture released and the
    // renderer's of that name found (the answer is not checked).
    void setTexture(const std::string& name);
    // MA 0x0008eff0: "Visible Only When Parent Component State" allows
    // drawing (MAComponent::parentStateAllows with +0xc0).
    bool parentStateShows() const;
    // The part of the texture drawn (from Render): the whole texture
    // (0, 0, its size) when the source rectangle has no width or no height;
    // else the source rectangle, its width and height each the smaller of
    // its own and the texture's, or 0 when that is not positive.
    static engine::GoGuiRect sourceRect(const engine::GoGuiRect& source, std::int32_t textureWidth,
                                        std::int32_t textureHeight);

    const std::string& textureName() const { return m_textureName; }
    // "TextureName" (+0x94) written directly (MA 0x00085280
    // MAFrontEnd::CreateButtonLegend, unit G32).
    void setTextureName(std::string_view name) { m_textureName = name; }
    std::int32_t alpha() const { return m_alpha; }
    engine::mgTexture* texture() const { return m_texture; }
    engine::GoGuiRect source() const { return m_source; }
    const Rgba8& colour() const { return m_colour; }
    std::int32_t blending() const { return m_blending; }
    std::int32_t parentStateRequired() const { return m_parentStateRequired; }

protected:
    std::string m_textureName;                 // +0x94 "TextureName"
    std::int32_t m_alpha = 0x80;               // +0xa0 "TextureAlpha"
    engine::mgTexture* m_texture = nullptr;    // +0xa4
    engine::GoGuiRect m_source;                // +0xa8 "Source Rect" (x, y, width, height)
    Rgba8 m_colour = {0x80, 0x80, 0x80, 0xff}; // +0xb8 "TextureColor"
    std::int32_t m_blending = 2;               // +0xbc "TextureBlending"
    std::int32_t m_parentStateRequired = 0;    // +0xc0 "ParentStateRequiredToShow"
};

} // namespace ma::game
