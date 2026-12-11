#pragma once

// MAComponentMsnImage (RuntimeClass, parent MAComponent; vtable 0x2f6428, 22
// slots, 0xa8 bytes, descriptor 0x34ba40; frontend map 8.2: "Mission
// Specific Image"): a still of the mission being briefed, whose path the
// mission loader keeps in GameOptions: the mission image (+0x24) or, for the
// image type 1, the map image (+0x30). Drawn over the whole viewport with
// the colour, the alpha and the blending 1; without a texture, a grey
// rectangle when "GrayRectForNullTexture" is set. One retail form holds it.
//
// Frame rate (PLAN 4.11): the texture is found in Initialize and only drawn
// in Render (drawn frames); there is no update of its own.

#include "game/gui/MAComponent.h"

#include <cstdint>
#include <memory>

namespace ma::engine {
class mgTexture;
}

namespace ma::game {

class MAComponentMsnImage : public MAComponent {
public:
    // The image types ("MAMAImageType", +0xa4; the editor's choices).
    static constexpr std::int32_t kBriefingImage = 0; // GameOptions' mission image (+0x24)
    static constexpr std::int32_t kMapImage = 1;      // GameOptions' map image (+0x30)
    // The rectangle drawn without a texture: grey 0x40, alpha 0x80.
    static constexpr Rgba8 kNullTextureColour = {0x40, 0x40, 0x40, 0x80};
    // The blending the image is drawn with.
    static constexpr std::int32_t kBlending = 1;

    // MA 0x000ae1f0 MAComponentMsnImage::ctor: MAComponent's; no texture,
    // colour 0x80 0x80 0x80 0xff, alpha 0x80, DBNode flags |= 0x11, the grey
    // rectangle on, the briefing image.
    MAComponentMsnImage();
    // MA 0x000ae090 MAComponentMsnImage::dtor, MA 0x000ae250 (deleting). The
    // texture is released by Release only.
    ~MAComponentMsnImage() override;

    // MA 0x000ae350 MAComponentMsnImage::Create (0xa8 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x00384584).
    static std::uint32_t staticClassId();

    // slot 0 MA 0x000ae080 MAComponentMsnImage::GetRuntimeClass (descriptor 0x34ba40)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 (+0x10) MA 0x000ae820 MAComponentMsnImage::LoadProperties:
    // "TextureColor" (colour), "TextureAlpha" (int32), "MAMAImageType"
    // (int32), "GrayRectForNullTexture" (its default a Variant bool, read as
    // an int32: the conversion gives 0, so a form without the key loses the
    // grey rectangle); then MAComponent's.
    bool loadProperties(const moe::DBPropertyBag& bag) override;
    // slot 5 (+0x14) MA 0x000ae510 MAComponentMsnImage::WriteAttributes: the
    // same keys ("GrayRectForNullTexture" as an int32).
    bool saveProperties(moe::DBPropertyBag& bag) override;
    // slot 6 (+0x18) MA 0x000ae3b0 MAComponentMsnImage::Initialize: the base's;
    // the renderer's findTexture (slot 16) of the map image for type 1, else
    // of the mission image, when that path is not empty (its answer is not
    // used). True.
    bool initialize() override;
    // slot 7 (+0x1c) MA 0x000ae0b0 MAComponentMsnImage::Release: the texture
    // released (slot 10), then GoGuiComponent's.
    void release() override;
    // slot 8 (+0x20) MA 0x000ae0e0 MAComponentMsnImage::GetTypeName.
    const char* typeDescription() const override { return "Mission Specific Image"; }
    // slot 13 (+0x34) MA 0x000ae270 MAComponentMsnImage::Render (drawn
    // frames): MAComponent's; a texture is drawn whole (getSize, slot 3) over
    // the viewport with the colour and the alpha's low byte, blending 1;
    // without one, the grey rectangle when enabled.
    bool render() override;
    // slot 14: MA 0x0008b690 (shared): GoGuiComponent's.
    // slot 15 (+0x3c) MA 0x000ae0f0 MAComponentMsnImage::GetHelpText.
    const char* helpText() const override {
        return "Still image associated with current mission (file path is specified through mission wdf "
               "file).";
    }

    engine::mgTexture* texture() const { return m_texture; }
    const Rgba8& colour() const { return m_colour; }
    std::int32_t alpha() const { return m_alpha; }
    bool grayRectForNullTexture() const { return m_grayRect; }
    std::int32_t imageType() const { return m_imageType; }

private:
    engine::mgTexture* m_texture = nullptr;    // +0x94
    Rgba8 m_colour = {0x80, 0x80, 0x80, 0xff}; // +0x98 "TextureColor"
    std::int32_t m_alpha = 0x80;               // +0x9c "TextureAlpha"
    bool m_grayRect = true;                    // +0xa0 "GrayRectForNullTexture"
    std::int32_t m_imageType = kBriefingImage; // +0xa4 "MAMAImageType"
};

} // namespace ma::game
