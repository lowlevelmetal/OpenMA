#pragma once

// DETAIL_BLENDED (type 3; vtable 0x2eb7f8, 0xb8 bytes): the terrain's
// material (world map 2.10; no retail .mat uses it): a base and two detail
// textures combined in one pass by one of four register-combiner pixel
// shaders the game embeds (render map 7; read from the user's executable,
// xgfx/EmbeddedShaders.h), the blend level in constant 0. With the
// renderer's screen overlay present its render target is a fourth texture.
// Without pixel shaders the class asks for four passes (the pass program
// is the same).

#include "engine/render/materials/mgMaterial.h"

namespace ma::engine {

class DetailBlendedMaterial : public mgMaterial {
public:
    // Slot 15's block (0x14 bytes).
    struct Params {
        mgTexture* base = nullptr;    // +0x00
        mgTexture* detail1 = nullptr; // +0x04
        mgTexture* detail2 = nullptr; // +0x08
        float level = 0.5f;           // +0x0c
        bool option = false;          // +0x10 (Terrain::UpdateMaterial's modulate flag)
    };

    // MA 0x000448a0 DetailBlendedMaterial::DetailBlendedMaterial: no
    // textures, level 0.5; with pixel shaders (MA 0x000370a0) the default
    // shader (0x00345e68) and one pass, without them four passes.
    explicit DetailBlendedMaterial(MaterialManager* owner);
    // slot 0 MA 0x000449a0 (deleting; the +4 interface's MA 0x00044590), MA
    // 0x000444f0 DetailBlendedMaterial::~DetailBlendedMaterial: the textures
    // released, the pixel shader deleted.
    ~DetailBlendedMaterial() override;

    // slot 1 MA 0x0003a170
    std::int32_t type() const override { return 3; }
    // slot 3 MA 0x00044420: mgMaterial's, then false.
    bool copyFrom(const mgMaterialBase& other) override;
    // slot 10 MA 0x0003a170
    std::int32_t textureCount() const override { return 3; }
    // slot 11 MA 0x00044430
    bool texture(std::int32_t index, mgTexture** out) override;
    // slot 15 MA 0x000449c0: the textures (references moved), the option
    // and the level; the shader made again; the level as a TFACTOR.
    // Returns true.
    bool setParams(const void* params) override;
    // slot 17 MA 0x000446f0
    bool endPass(std::int32_t stage, xgfx::Device* device) override;
    // slot 21 MA 0x000445a0 DetailBlendedMaterial::ParseParams: "base",
    // "detail_1", "detail_2" (quoted, found through the renderer), then
    // detail_blend_level.
    bool parseParams(fmt::IniFile& ini) override;
    // slot 22 MA 0x000444a0: z writes on.
    void postLoad() override;
    // slot 25 MA 0x00044cd0 (a jump to MA 0x00044aa0)
    bool setupClassPass(std::int32_t pass, std::int32_t stage, xgfx::Device* device) override;

    // MA 0x00044820 DetailBlendedMaterial::CreatePixelShader(fourth): the
    // shader for the option and the fourth texture (0x00346048, 0x00345f58,
    // 0x00345d78 or 0x00345e68), the old one deleted.
    void createPixelShader(bool fourth);

    mgTexture* baseTexture() const { return m_base; }
    mgTexture* detail1() const { return m_detail1; }
    mgTexture* detail2() const { return m_detail2; }
    float level() const { return m_level; }
    std::uint32_t levelFactor() const { return m_levelFactor; }
    bool option() const { return m_option; }
    bool hasPixelShader() const { return m_hasPixelShader; }
    std::uint32_t pixelShader() const { return m_pixelShader; }

private:
    // MA 0x000444b0: the level as a TFACTOR, ftol(level * 255.0) in every
    // byte.
    void updateLevelFactor();

    mgTexture* m_base = nullptr;     // +0x98
    mgTexture* m_detail1 = nullptr;  // +0x9c
    mgTexture* m_detail2 = nullptr;  // +0xa0
    float m_level = 0.5f;            // +0xa4
    bool m_option = false;           // +0xa8
    std::uint32_t m_levelFactor = 0; // +0xac
    std::uint32_t m_pixelShader = 0; // +0xb0
    bool m_fourth = false;           // +0xb4
    bool m_hasPixelShader = false;   // +0xb5
};

// The level as a TFACTOR (MA 0x000444b0, 0x00044db0, 0x000449c0, 0x00045020):
// ftol(level * 255.0) in every byte.
std::uint32_t detailLevelFactor(float level);

} // namespace ma::engine
