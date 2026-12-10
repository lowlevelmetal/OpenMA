#pragma once

// SOLID (type 0; vtable 0x2eb970, 0x98 bytes): no texture; stage 0 passes
// the diffuse colour (render map 7).

#include "engine/render/materials/mgMaterial.h"

namespace ma::engine {

class SolidMaterial : public mgMaterial {
public:
    // MA 0x000458d0 SolidMaterial::SolidMaterial
    explicit SolidMaterial(MaterialManager* owner);
    // slot 0 MA 0x00045940 (deleting; the +4 interface's MA 0x00045930), MA
    // 0x000458f0.
    ~SolidMaterial() override;

    // slot 1 MA 0x00105c20
    std::int32_t type() const override { return 0; }
    // slot 10 MA 0x00105c20
    std::int32_t textureCount() const override { return 0; }
    // slot 11 MA 0x00045920: none (null, false).
    bool texture(std::int32_t index, mgTexture** out) override;
    // slot 15 MA 0x00045910: the block's first three bytes as the diffuse
    // colour (slot 6). Returns false.
    bool setParams(const void* params) override;
    // slot 25 MA 0x00045960: TFACTOR white, stage 0 MODULATE2X of the diffuse
    // colour with TFACTOR (colour and alpha), no mip filter, no texture,
    // stage 1 off. Returns true.
    bool setupClassPass(std::int32_t pass, std::int32_t stage, xgfx::Device* device) override;
};

} // namespace ma::engine
