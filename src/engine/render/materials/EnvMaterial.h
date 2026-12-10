#pragma once

// ENV (type 5; vtable 0x2eb688, 0xb0 bytes): a base texture with a cube
// environment map reflected over it (render map 7): stage 1 reads the cube
// map (the material's, else the renderer's, mgD3DRenderer +0x14) by the
// camera-space reflection vector, through a texture transform of the
// transposed view rotation. EnvMapType: uniform (blend by TFACTOR alpha =
// reflectivity), masked (by the base's alpha, then a second pass that draws
// the base again where its alpha passes the test), modulated (the
// reflection modulated by the base, which is drawn with TFACTOR alpha).

#include "engine/render/materials/mgMaterial.h"

namespace ma::engine {

class EnvMaterial : public mgMaterial {
public:
    // Slot 15's block.
    struct Params {
        mgTexture* base = nullptr;        // +0x0 (kept when null)
        mgTexture* environment = nullptr; // +0x4 (kept when null)
        float reflectivity = 0.125f;      // +0x8
    };

    // MA 0x000432b0 EnvMaterial::EnvMaterial: no textures, wrap, reflectivity
    // 0.125, uniform, one pass.
    explicit EnvMaterial(MaterialManager* owner);
    // slot 0 MA 0x000434f0 (deleting; the +4 interface's MA 0x000434e0), MA
    // 0x00043310: the base released (the environment map is not).
    ~EnvMaterial() override;

    // slot 1 MA 0x001a9c50
    std::int32_t type() const override { return 5; }
    // slot 3 MA 0x00044420: mgMaterial's, then false (the clone is dropped).
    bool copyFrom(const mgMaterialBase& other) override;
    // slot 10 MA 0x001fae00
    std::int32_t textureCount() const override { return 1; }
    // slot 11 MA 0x0003fb70 (BaseMaterial's code at this class's +0x98)
    bool texture(std::int32_t index, mgTexture** out) override;
    // slot 15 MA 0x00043370: the textures given (references moved), the
    // reflectivity. Returns false.
    bool setParams(const void* params) override;
    // slot 17 MA 0x000436b0
    bool endPass(std::int32_t stage, xgfx::Device* device) override;
    // slot 21 MA 0x00043510: "base" (quoted, found through the renderer), the
    // tiling, reflectivity, EnvMapType (masked: two passes).
    bool parseParams(fmt::IniFile& ini) override;
    // slot 22 MA 0x00043640: BASE's switch to alpha blending, except for a
    // modulated map.
    void postLoad() override;
    // slot 25 MA 0x00043750 EnvMaterial::SetupPass
    bool setupClassPass(std::int32_t pass, std::int32_t stage, xgfx::Device* device) override;

    mgTexture* baseTexture() const { return m_base; }
    std::uint32_t addressU() const { return m_addressU; }
    std::uint32_t addressV() const { return m_addressV; }
    float reflectivity() const { return m_reflectivity; }
    std::int32_t envMapType() const { return m_envMapType; }

private:
    mgTexture* m_base = nullptr;        // +0x98
    mgTexture* m_environment = nullptr; // +0x9c
    std::uint32_t m_addressU = 1;       // +0xa0
    std::uint32_t m_addressV = 1;       // +0xa4
    float m_reflectivity = 0.125f;      // +0xa8
    std::int32_t m_envMapType = 0;      // +0xac: 0 uniform, 1 masked, 2 modulated
};

} // namespace ma::engine
