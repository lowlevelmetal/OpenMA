#pragma once

// DETAIL (type 2; vtable 0x2eb8b0, 0xac bytes): a base texture and a detail
// texture on the second texture coordinates, combined by detail_blend
// (render map 7): modulate (MA 0x00045470), alphablend (MA 0x00045640, the
// default) or colorblend (MA 0x000450c0); a two-pass variant of modulate
// (MA 0x00045240) when the pass count is 2.

#include "engine/render/materials/mgMaterial.h"

namespace ma::engine {

class DetailMaterial : public mgMaterial {
public:
    // Slot 15's block (0x14 bytes).
    struct Params {
        std::int32_t unused = 0;     // +0x00 (not read)
        std::int32_t blend = 1;      // +0x04: 0 modulate, 1 alphablend, 2 colorblend
        mgTexture* base = nullptr;   // +0x08
        mgTexture* detail = nullptr; // +0x0c
        float level = 0.5f;          // +0x10
    };

    // MA 0x00044e00 DetailMaterial::DetailMaterial: no textures, level 0.5
    // (TFACTOR 0x7f7f7f7f), alphablend, one pass.
    explicit DetailMaterial(MaterialManager* owner);
    // slot 0 MA 0x00044e60 (deleting; the +4 interface's MA 0x00044df0), MA
    // 0x00044ce0: both textures released.
    ~DetailMaterial() override;

    // slot 1 MA 0x001f8680
    std::int32_t type() const override { return 2; }
    // slot 3 MA 0x00044d50: mgMaterial's, both textures referenced, the level
    // and its TFACTOR (not the blend mode).
    bool copyFrom(const mgMaterialBase& other) override;
    // slot 10 MA 0x001f8680
    std::int32_t textureCount() const override { return 2; }
    // slot 11 MA 0x00043c90 (BumpMaterial's code)
    bool texture(std::int32_t index, mgTexture** out) override;
    // slot 15 MA 0x00045020. Returns true.
    bool setParams(const void* params) override;
    // slot 17 MA 0x000457e0
    bool endPass(std::int32_t stage, xgfx::Device* device) override;
    // slot 21 MA 0x00044e80: "base" and "detail" (quoted, found through the
    // renderer), detail_blend (exact names), detail_blend_level.
    bool parseParams(fmt::IniFile& ini) override;
    // slot 22 MA 0x0003fd20 (BASE's)
    void postLoad() override;
    // slot 25 MA 0x00045890: false without both textures, else the blend's
    // program.
    bool setupClassPass(std::int32_t pass, std::int32_t stage, xgfx::Device* device) override;

    mgTexture* baseTexture() const { return m_base; }
    mgTexture* detailTexture() const { return m_detail; }
    float level() const { return m_level; }
    std::uint32_t levelFactor() const { return m_levelFactor; }
    std::int32_t blendMode() const { return m_blend; }

private:
    // MA 0x000450c0 DetailMaterial::SetupPassA (colorblend)
    bool setupColorBlend();
    // MA 0x00045240 DetailMaterial::SetupPassB (modulate in two passes)
    bool setupModulateTwoPass(std::int32_t pass);
    // MA 0x00045470 DetailMaterial::SetupPassC (modulate)
    bool setupModulate(std::int32_t pass);
    // MA 0x00045640 DetailMaterial::SetupPassD (alphablend)
    bool setupAlphaBlend();

    mgTexture* m_base = nullptr;              // +0x98
    mgTexture* m_detail = nullptr;            // +0x9c
    float m_level = 0.5f;                     // +0xa0
    std::uint32_t m_levelFactor = 0x7f7f7f7f; // +0xa4
    std::int32_t m_blend = 1;                 // +0xa8
};

} // namespace ma::engine
