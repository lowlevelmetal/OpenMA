#include "engine/render/MipLevelDebug.h"

#include "engine/render/E03Pending.h"
#include "engine/render/TextureManager.h"
#include "engine/render/materials/BaseMaterial.h"
#include "engine/render/materials/MaterialManager.h"
#include "engine/render/materials/mgMaterial.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgD3DTexture.h"
#include "engine/render/mgMaterialBase.h"
#include "engine/render/mgMesh.h"
#include "engine/render/mgTexture.h"

#include <cstring>

namespace ma::engine {

namespace {

// The override both functions give: shading bit 0 forced on, bit 1 off, and
// the mask's bit 0.
MaterialRenderState overridden(const MaterialRenderState* state) {
    MaterialRenderState s = state != nullptr ? *state : MaterialRenderState{};
    s.mask |= 0x1;
    s.bits = (s.bits & ~0x2u) | 0x1;
    return s;
}

} // namespace

// MA 0x000393f0
X87 MipLevelDebug::lodBias(std::uint32_t a, std::uint32_t b) {
    if ((b & (b - 1)) != 0 || (a & (a - 1)) != 0)
        return 1.0;
    const std::int32_t sa = static_cast<std::int32_t>(a);
    const std::int32_t sb = static_cast<std::int32_t>(b);
    std::int32_t low = sa;
    std::int32_t high = sa;
    if (sb < sa) {
        low = sb;
        high = sa;
    } else if (sb > sa) {
        low = sa;
        high = sb;
    }
    std::int32_t steps = 0;
    while (low < high) {
        low = static_cast<std::int32_t>(static_cast<std::uint32_t>(low) << 1);
        ++steps;
    }
    if (sa > sb)
        steps = -steps;
    return static_cast<X87>(steps);
}

// MA 0x00039490
mgTexture* MipLevelDebug::createTexture(std::int32_t size, std::int32_t levels) {
    mgD3DRenderer* renderer = mgD3DRenderer::instance();
    mgTexture* texture = nullptr;
    if (TextureManager* textures = renderer->textureManager())       // OpenMA: before Init
        textures->createTexture(size, size, levels, 3, 0, &texture); // MA 0x0003b300
    if (texture == nullptr) // OpenMA: the original fills it unchecked
        return nullptr;
    for (std::int32_t level = 0; level < levels; ++level) {
        std::int32_t levelBytes = 0, width = 0, height = 0;
        std::uint32_t format = 0;
        static_cast<mgD3DTexture*>(texture)->levelDesc(static_cast<std::uint32_t>(level), &levelBytes, &width,
                                                       &height, &format); // MA 0x0003ef10
        const auto bytes = static_cast<std::uint32_t>(levelBytes);
        void* bits = nullptr;
        std::int32_t pitch = 0;
        texture->lockRect(&bits, &pitch, static_cast<std::uint32_t>(level));
        const std::uint16_t color = m_colors[static_cast<std::size_t>(level)];
        auto* out = static_cast<std::byte*>(bits);
        for (std::uint32_t i = 0; bits != nullptr && i < bytes; i += 2)
            std::memcpy(out + i, &color, sizeof(color));
        texture->unlockRect(static_cast<std::uint32_t>(level));
    }
    return texture;
}

// MA 0x00039550
mgMaterialBase* MipLevelDebug::materialFor(mgMesh* mesh) {
    if (m_material != nullptr) // OpenMA: null before the renderer's Init
        m_material->addRef();
    mgMaterialBase* meshMaterial = nullptr;
    mesh->material(&meshMaterial); // slot 10
    // Slots 19 and 18. OpenMA: the mesh may have no material, and the view's
    // own is null before the manager exists.
    const MaterialRenderState state = overridden(
        meshMaterial != nullptr ? static_cast<mgMaterial*>(meshMaterial)->instanceState() : nullptr);
    const MaterialRenderState copy = state; // MA 0x0003d100
    if (m_material != nullptr)
        static_cast<mgMaterial*>(m_material)->setInstanceState(copy);
    if (meshMaterial != nullptr && meshMaterial->textureCount() > 0) {
        if (m_material != nullptr)
            m_material->type(); // the result is not used
        mgTexture* texture = nullptr;
        meshMaterial->texture(0, &texture);
        std::int32_t width = 0;
        std::int32_t height = 0;
        if (texture != nullptr) {
            texture->getSize(&width, &height);
            texture->release();
        }
        const std::int32_t side = width >= height ? height : width;
        const X87 bias = lodBias(0x100, static_cast<std::uint32_t>(side));
        // MA 0x000e50f0 (an /OPT:ICF store of +0xa0): the base material's mip bias.
        static_cast<BaseMaterial*>(m_material)->setMipmapBias(static_cast<float>(bias));
    }
    if (meshMaterial != nullptr)
        meshMaterial->release();
    return m_material;
}

// MA 0x00039640
void MipLevelDebug::setEnabled(bool on, MaterialManager* materials) {
    if (on == m_enabled)
        return;
    m_enabled = on;
    if (on) {
        // MA 0x0003a5f0. OpenMA: no manager before the renderer's Init.
        if (materials != nullptr)
            materials->createByType(1, &m_material);
        mgTexture* texture = createTexture(0x100, 8);
        if (m_material == nullptr) // OpenMA: see above
            return;
        m_material->setTexture({texture, true});
        m_material->setRenderState(overridden(m_material->renderState()));
        return;
    }
    if (m_material != nullptr)
        m_material->release();
    m_material = nullptr;
}

} // namespace ma::engine
