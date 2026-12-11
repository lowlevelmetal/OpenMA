#pragma once

// BASE (type 1; vtable 0x2eae78, 0xac bytes): one texture modulated with
// the lighting (render map 7), with base_tiling, base_mipmapping and
// base_mipmap_bias. The type almost every retail material is.

#include "engine/render/materials/mgMaterial.h"

namespace ma::engine {

class BaseMaterial : public mgMaterial {
public:
    // Slot 15's block: MaterialTextureBinding (mgMaterialBase.h).
    using Params = MaterialTextureBinding;

    // MA 0x0003fa60 BaseMaterial::BaseMaterial: no texture, mipmapped,
    // the flag set, wrap in both directions, no LOD bias.
    explicit BaseMaterial(MaterialManager* owner);
    // slot 0 MA 0x0003fd00 (deleting; the +4 interface's MA 0x0003fcf0), MA
    // 0x0003fab0: the texture released.
    ~BaseMaterial() override;

    // slot 1 MA 0x001fae00
    std::int32_t type() const override { return 1; }
    // slot 3 MA 0x0003fb10: mgMaterial's, then the texture (with a reference;
    // a texture this one had is not released), mipmapping, bias and tiling.
    bool copyFrom(const mgMaterialBase& other) override;
    // slot 10 MA 0x001fae00
    std::int32_t textureCount() const override { return 1; }
    // slot 11 MA 0x0003fb70: the texture with a new reference for an index
    // below the count.
    bool texture(std::int32_t index, mgTexture** out) override;
    // slot 15 MA 0x0003fba0: the binding's texture (references moved) and
    // flag. Returns true.
    bool setParams(const void* params) override;
    // slot 17 MA 0x0003ffe0 BaseMaterial::EndPass: the stage's addressing
    // back to wrap (clamp for a linear texture), its LOD bias 0, its texture
    // unset unless it is stage 0.
    bool endPass(std::int32_t stage, xgfx::Device* device) override;
    // slot 21 MA 0x00040070: "base" (quoted), the tiling, mipmapping and bias,
    // the texture found through the renderer.
    bool parseParams(fmt::IniFile& ini) override;
    // slot 22 MA 0x0003fd20: mgMaterial::switchToAlphaBlending when the
    // texture has more than one alpha bit and the blending is normal.
    void postLoad() override;
    // slot 25 MA 0x0003fd90: the texture in the stage, MODULATE2X with the
    // diffuse colour (or with TFACTOR, the base colour and alpha, for an
    // unlit correct_shading material), ALPHAOP MODULATE2X with the flag
    // (MODULATE without), the mip filter and bias, the addressing, YUV for
    // format 0x12, the next stage off and the stages after it unbound.
    bool setupClassPass(std::int32_t pass, std::int32_t stage, xgfx::Device* device) override;

    mgTexture* baseTexture() const { return m_texture; }
    bool mipmapping() const { return m_mipmapping; }
    bool flag() const { return m_flag; }
    float mipmapBias() const { return m_mipmapBias; }
    // MA 0x000e50f0 (an /OPT:ICF body storing +0xa0, which the plan files
    // under unit G15 by its address; GameOptions::SetTitleText is the same
    // body): the mip LOD bias the mip-level debug view sets.
    void setMipmapBias(float bias) { m_mipmapBias = bias; }
    std::uint32_t addressU() const { return m_addressU; }
    std::uint32_t addressV() const { return m_addressV; }

private:
    mgTexture* m_texture = nullptr; // +0x98
    bool m_mipmapping = true;       // +0x9c
    bool m_flag = true;             // +0x9d
    float m_mipmapBias = 0.0f;      // +0xa0
    std::uint32_t m_addressU = 1;   // +0xa4 (D3DTADDRESS)
    std::uint32_t m_addressV = 1;   // +0xa8
};

} // namespace ma::engine
