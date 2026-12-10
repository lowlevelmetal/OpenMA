#pragma once

// BUMP (type 4; vtable 0x2eb750, 0xa0 bytes; no retail .mat uses it): two
// passes (render map 7). The first draws the base modulated with the
// lighting under a halved fog colour; the second adds DOT3 lighting: the
// normal map dotted with the scene's directional light, packed into TFACTOR
// in object space (the light direction through the transposed world
// matrix), times the base.

#include "core/Vector.h"
#include "engine/render/materials/mgMaterial.h"

namespace ma::engine {

class BumpMaterial : public mgMaterial {
public:
    // Slot 15's block.
    struct Params {
        mgTexture* base = nullptr; // +0x0
        mgTexture* bump = nullptr; // +0x4
    };

    // MA 0x00043ba0 BumpMaterial::BumpMaterial: no textures, two passes.
    explicit BumpMaterial(MaterialManager* owner);
    // slot 0 MA 0x00043d60 (deleting; the +4 interface's MA 0x00043d30), MA
    // 0x00043be0: both textures released.
    ~BumpMaterial() override;

    // slot 1 MA 0x0003ded0
    std::int32_t type() const override { return 4; }
    // slot 3 MA 0x00043c50: mgMaterial's, then both textures referenced.
    bool copyFrom(const mgMaterialBase& other) override;
    // slot 10 MA 0x001f8680
    std::int32_t textureCount() const override { return 2; }
    // slot 11 MA 0x00043c90: 0 the base, any other index below the count the
    // bump map.
    bool texture(std::int32_t index, mgTexture** out) override;
    // slot 15 MA 0x00043ce0: both textures replaced. Returns false.
    bool setParams(const void* params) override;
    // slot 17 MA 0x00043e50
    bool endPass(std::int32_t stage, xgfx::Device* device) override;
    // slot 21 MA 0x00043d80: "base" and "bump" (quoted), found through the
    // renderer.
    bool parseParams(fmt::IniFile& ini) override;
    // slot 22 MA 0x0003fd20 (BASE's)
    void postLoad() override;
    // slot 25 MA 0x00043ee0 BumpMaterial::SetupPass
    bool setupClassPass(std::int32_t pass, std::int32_t stage, xgfx::Device* device) override;

    mgTexture* baseTexture() const { return m_base; }
    mgTexture* bumpTexture() const { return m_bump; }

    // OpenMA: the TFACTOR of the second pass for a light (its direction in
    // object space, its colour and the ambient colour as bytes blue, green,
    // red), as MA 0x00043ee0 packs it.
    static std::uint32_t lightFactor(const Vec3& objectDirection, const std::uint8_t* lightColor,
                                     const std::uint8_t* ambientColor);

private:
    mgTexture* m_base = nullptr; // +0x98
    mgTexture* m_bump = nullptr; // +0x9c
};

} // namespace ma::engine
