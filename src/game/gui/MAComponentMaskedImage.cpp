#include "game/gui/MAComponentMaskedImage.h"

#include "engine/bootstrap/Registry.h"
#include "engine/render/MaterialRenderState.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgMaterialBase.h"
#include "engine/render/mgTexture.h"
#include "engine/sprite/Sprite2DMgr.h"
#include "moe/PropertyBag.h"

#include <bit>

namespace ma::game {

namespace {
// 1/255 as the executable stores it (the float 0x3b808081 at 0x002e97f4).
constexpr float kInv255 = std::bit_cast<float>(0x3b808081u);
} // namespace

const float MAComponentMaskedImage::kMaxReference = std::bit_cast<float>(0x3f7ff972u);

// MA 0x000c4580 MAComponentMaskedImage::ctor
MAComponentMaskedImage::MAComponentMaskedImage() = default;

// MA 0x000c44c0 MAComponentMaskedImage::dtor, MA 0x000c4560 MAComponentMaskedImage::ScalarDeletingDtor
MAComponentMaskedImage::~MAComponentMaskedImage() = default;

// MA 0x000c4650 MAComponentMaskedImage::Create
std::unique_ptr<engine::RuntimeObj> MAComponentMaskedImage::create() {
    return std::make_unique<MAComponentMaskedImage>();
}

std::uint32_t MAComponentMaskedImage::staticClassId() {
    static const std::uint32_t id = engine::classId("MAComponentMaskedImage");
    return id;
}

// MA 0x000c3d80 MAComponentMaskedImage::GetRuntimeClass
const moe::ClassInfo& MAComponentMaskedImage::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAComponentMaskedImage");
    return info;
}

// MA 0x000c4a40 MAComponentMaskedImage::LoadProperties
bool MAComponentMaskedImage::loadProperties(const moe::DBPropertyBag& bag) {
    using moe::Variant;
    m_textureName = bag.get("TextureName", Variant::makeString(m_textureName)).asString();
    m_colour = variantColour(bag.get("TextureColor", colourVariant(m_colour)));
    m_alpha = bag.get("TextureAlpha", Variant::makeInt32(m_alpha)).asInt32();
    m_blending = bag.get("TextureBlending", Variant::makeInt32(m_blending)).asInt32();
    m_maskTextureName = bag.get("MaskTextureName", Variant::makeString(m_maskTextureName)).asString();
    m_parentStateRequired =
        bag.get("ParentStateRequiredToShow", Variant::makeInt32(m_parentStateRequired)).asInt32();
    return MAComponent::loadProperties(bag);
}

// MA 0x000c4d40 MAComponentMaskedImage::WriteAttributes
bool MAComponentMaskedImage::saveProperties(moe::DBPropertyBag& bag) {
    using moe::Variant;
    bag.set("TextureName", Variant::makeString(m_textureName));
    bag.set("TextureColor", colourVariant(m_colour));
    bag.set("TextureAlpha", Variant::makeInt32(m_alpha));
    bag.set("TextureBlending", Variant::makeInt32(m_blending));
    bag.set("MaskTextureName", Variant::makeString(m_maskTextureName));
    bag.set("ParentStateRequiredToShow", Variant::makeInt32(m_parentStateRequired));
    return MAComponent::saveProperties(bag);
}

// MA 0x000c3f70 MAComponentMaskedImage::Initialize
bool MAComponentMaskedImage::initialize() {
    if (!GoGuiComponent::initialize())
        return false;
    if (m_textureName.empty())
        return true;
    engine::mgD3DRenderer* renderer = nullptr;
    engine::mgD3DRenderer::getChecked(&renderer);
    if (renderer == nullptr) // OpenMA: the original calls through it
        return false;
    engine::mgTexture* texture = nullptr;
    if (!renderer->findTexture(m_textureName.c_str(), &texture)) // slot 16
        return false;
    if (texture != nullptr) {
        if (m_material != nullptr) {
            m_material->release(); // slot 14
            m_material = nullptr;
        }
        renderer->createMaterial(1, &m_material); // slot 13
        // OpenMA: a renderer that made no material (a test's) leaves it null.
        if (m_material != nullptr)
            m_material->setTexture(engine::MaterialTextureBinding{texture, true}); // slot 15
        texture->release();                                                        // slot 10
    }
    if (!m_maskTextureName.empty()) {
        engine::mgTexture* mask = nullptr;
        if (renderer->findTexture(m_maskTextureName.c_str(), &mask) && mask != nullptr) {
            if (m_maskMaterial != nullptr) {
                m_maskMaterial->release();
                m_maskMaterial = nullptr;
            }
            renderer->createMaterial(1, &m_maskMaterial);
            if (m_maskMaterial != nullptr) { // OpenMA, as above
                m_maskMaterial->setTexture(engine::MaterialTextureBinding{mask, false});
                engine::MaterialRenderState state = *m_maskMaterial->renderState(); // slot 5
                state.mask |= 0x10;
                state.bits |= 0x100;
                m_maskMaterial->setRenderState(state); // slot 4
            }
            mask->release();
        }
    }
    return true;
}

// MA 0x000c3d90 MAComponentMaskedImage::Release
void MAComponentMaskedImage::release() {
    if (m_maskMaterial != nullptr) {
        m_maskMaterial->release(); // slot 14
        m_maskMaterial = nullptr;
    }
    if (m_material != nullptr) {
        m_material->release();
        m_material = nullptr;
    }
    GoGuiComponent::release();
}

// MA 0x000c42a0 MAComponentMaskedImage::Render
bool MAComponentMaskedImage::render() {
    if (!parentStateShows())
        return true;
    if (!MAComponent::render())
        return false;
    if (m_material == nullptr || m_maskMaterial == nullptr)
        return true;
    engine::mgD3DRenderer* renderer = nullptr;
    engine::mgD3DRenderer::getChecked(&renderer);
    engine::Sprite2DMgr* sprites = engine::Sprite2DMgr::get(); // MA 0x000111d0 SpriteBatch::Get
    // The reference: 0 below 0, the maximum above it (ordered: NaN is kept).
    float reference = 0.0f;
    if (m_reference < 0.0f)
        reference = 0.0f;
    else if (m_reference > kMaxReference)
        reference = kMaxReference;
    else
        reference = m_reference;
    if (renderer == nullptr) // OpenMA: the original calls through it
        return true;
    // The mask into the stencil, where it passes the alpha test.
    renderer->setAlphaTest(true, reference); // slot 28
    renderer->setRenderMode(3, true);        // slot 24
    renderer->setRenderMode(1, false);
    renderer->setRenderMode(2, false);
    renderer->enableTest(3, true);    // slot 25
    renderer->setStencilOps(2, 2, 0); // slot 27
    renderer->setCompareFunc(3, 0);   // slot 26
    renderer->setCompareFunc(1, 2);
    sprites->drawImage(m_maskMaterial, 0.0f, 0.0f, 1.0f, 1.0f, rectInts(viewport()).data(),
                       0xff808080u); // MA 0x00048c40
    // The image where the stencil was written.
    renderer->enableTest(3, true);
    renderer->setRenderMode(1, true);
    renderer->setCompareFunc(3, 2);
    renderer->setStencilOps(0, 0, 0);
    renderer->setCompareFunc(1, 4);
    renderer->setAlphaTest(false, 0.0f);
    const Rgba8 colour = {m_colour[0], m_colour[1], m_colour[2], static_cast<std::uint8_t>(m_alpha)};
    applyRenderState();
    sprites->drawImage(m_material, 0.0f, 0.0f, 1.0f, 1.0f, rectInts(viewport()).data(), packColour(colour));
    renderer->enableTest(3, false);
    renderer->setRenderMode(2, true);
    return true;
}

// MA 0x000c40f0
bool MAComponentMaskedImage::parentStateShows() const {
    return parentStateAllows(m_parentStateRequired);
}

// MA 0x000c4170
void MAComponentMaskedImage::applyRenderState() {
    if (m_material == nullptr)
        return;
    engine::MaterialRenderState state = *m_material->renderState(); // slot 5
    switch (m_blending) {
    case 1:
        state.bits = (state.bits | 0x100) & ~0x400u;
        state.mask |= 0x10 | 0x100;
        break;
    case 2:
        state.bits = (state.bits | 0x100) & ~0x400u;
        state.mask |= 0x10 | 0x100;
        m_blending = (m_alpha == 0xff) ? 1 : 2;
        break;
    default:
        break;
    }
    state.setBlend(m_blending);
    state.bits |= 0x100;
    state.mask |= 0x10;
    // The opacity, compared unrounded with the doubles 0.0 and 1.0 (`test ah,
    // 5 / jnp` and `test ah, 0x41 / jz`: NaN passes both) and stored as a
    // float; MaterialRenderState::setAlpha would compare the rounded value.
    const X87 opacity = static_cast<X87>(m_alpha) * kInv255;
    if (!(opacity < 0.0) && !(opacity > 1.0)) {
        state.alpha = static_cast<float>(opacity);
        state.mask |= engine::MaterialRenderState::kAlphaSet;
    }
    state.bits = (state.bits & ~0x2u) | 0x1;
    state.mask |= 0x1;
    m_material->setRenderState(state); // slot 4
}

} // namespace ma::game
