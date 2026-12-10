#pragma once

// The internal material (type 7; vtable 0x2ea1d0, 27 slots, 0xa4 bytes;
// render map 7): never read from a file. The renderer's screen overlay
// (mgD3DRenderer slots 44-47) gives it a texture; it then owns a square
// render target of the texture's width, draws the texture into it through
// the sprite batch, and blends the target over the frame (DESTCOLOR x
// SRCCOLOR, a 2x modulation).

#include "engine/render/materials/mgMaterial.h"

namespace ma::engine {

class InternalMaterial : public mgMaterial {
public:
    // MA 0x0003a090 InternalMaterial::InternalMaterial: no textures; counts
    // the internal materials made (0x3678f8).
    explicit InternalMaterial(MaterialManager* owner);
    // slot 0 MA 0x0003a220 (deleting; the +4 interface's MA 0x0003a1f0), MA
    // 0x0003a0d0: the source texture released, the render target released
    // (its count read first), the counter cleared.
    ~InternalMaterial() override;

    // slot 1 MA 0x0003a160
    std::int32_t type() const override { return 7; }
    // slot 3 MA 0x0021cca0: nothing copied. Returns false.
    bool copyFrom(const mgMaterialBase& other) override;
    // slot 10 MA 0x0003a170
    std::int32_t textureCount() const override { return 3; }
    // slot 11 MA 0x0003a180: 0 the source, 1 (+0x9c, never set), 2 the
    // render target, each with a new reference. Returns true for any index.
    bool texture(std::int32_t index, mgTexture** out) override;
    // slot 15 MA 0x00071750: nothing. Returns true.
    bool setParams(const void* params) override;
    // slot 17 MA 0x0003a460: stage 0 off, stage 1 unbound and its texture
    // coordinates its own, the fog colour restored.
    bool endPass(std::int32_t stage, xgfx::Device* device) override;
    // slot 25 MA 0x0003a300: the render target in stage 0 (SELECTARG1 of the
    // texture, clamped, mip filter linear), blending DESTCOLOR x SRCCOLOR,
    // grey fog colour, stage 1 off and stages 1-3 unbound. False without a
    // render target.
    bool setupClassPass(std::int32_t pass, std::int32_t stage, xgfx::Device* device) override;
    // slot 26 MA 0x001fae00: 1 (no caller found).
    virtual std::int32_t slot26() const { return 1; }

    // MA 0x0003a4e0 InternalMaterial::SetTexture: the source texture (its
    // isLinear asked and not used), and a render target of its size
    // (renderer slot 61 with the width, and the height as the alpha flag).
    // Returns true.
    bool setSourceTexture(mgTexture* texture);
    // MA 0x0003a240: the source drawn into the render target (pushed and
    // popped) by the sprite batch in grey (0xff808080) over a square of the
    // texture's width. False without a source.
    bool renderSourceToTarget();

    // MA 0x003678f8: the internal materials made since the last one was
    // destroyed.
    static std::int32_t count();

private:
    mgTexture* m_source = nullptr; // +0x98
    mgTexture* m_unused = nullptr; // +0x9c
    mgTexture* m_target = nullptr; // +0xa0
};

} // namespace ma::engine
