#include "game/audio/BlobShadowHandler.h"

#include "core/Geometry.h"
#include "core/X87.h"
#include "engine/moe/MoeEntity.h"
#include "engine/render/MaterialRenderState.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgMaterialBase.h"
#include "engine/scene/SceneNode.h"
#include "game/ai/DecalBase.h"
#include "game/audio/G30Pending.h"
#include "game/entity/MACorporal.h"
#include "game/fx/Decal.h"
#include "game/fx/DecalMgr.h"

namespace ma::game {

namespace {

// The blob shadow's decal (MACorporal +0x184): a conforming decal of unit
// G09, whose base is the decals' DecalBase (vtable 0x0031185c, unit G11)
// at its start.
DecalBase* decalOf(void* decal) {
    return static_cast<DecalBase*>(decal);
}

} // namespace

namespace pending = pendingG30;

// MA 0x00116990 (OpenMA: BlobShadowHandler::BlobShadowHandler), with the
// base's MA 0x00116910
BlobShadowHandler::BlobShadowHandler() {
    if (engine::mgD3DRenderer* renderer =
            engine::mgD3DRenderer::get()) // MA 0x00033620 (the original assumes one)
        renderer->findMaterial("tmpdev/blob/blob.mat", &m_material); // slot 14 (+0x38)
}

// MA 0x00116940 (the destructor body), then the base's MA 0x00116920
BlobShadowHandler::~BlobShadowHandler() {
    if (m_material != nullptr) // OpenMA: the original releases it unchecked
        m_material->release(); // slot 14 (+0x38)
}

// MA 0x00116a20 (OpenMA: ShadowOrigin). x87: the height h = top * 0.8f stays
// on the stack; y is first stored as position.y + h, then the unrounded sum
// gets h * dir.y (stored as a float first); x gets h * dir.x unrounded; z
// gets h * dir.z stored as a float.
Vec3 BlobShadowHandler::shadowOrigin(const Vec3& position, float top, const Vec3& lightDir) {
    const X87 h = static_cast<X87>(top) * static_cast<X87>(0.8f); // 0x002fcba8
    const X87 raisedY = h + static_cast<X87>(position.y);
    const float dy = static_cast<float>(h * static_cast<X87>(lightDir.y));
    const float dz = static_cast<float>(h * static_cast<X87>(lightDir.z));
    Vec3 out;
    out.x = static_cast<float>(h * static_cast<X87>(lightDir.x) + static_cast<X87>(position.x));
    out.y = static_cast<float>(raisedY + static_cast<X87>(dy));
    out.z = static_cast<float>(static_cast<X87>(dz) + static_cast<X87>(position.z));
    return out;
}

// MA 0x00116a90 (OpenMA: StampDecal)
void* BlobShadowHandler::stampDecal(const Vec3& origin, float size) {
    Ray ray;
    ray.set(origin, Vec3{0.0f, -1.0f, 0.0f}); // MA 0x001f7d20
    // MA 0x000cc060 DecalMgr::Get, MA 0x00182c10 DecalMgr::StampConforming
    // (the angle 0).
    return DecalMgr::get()->stampConforming(ray, pending::TerrainEntity(), m_material, size, 0.0f);
}

// MA 0x00116af0 (OpenMA: HandleShadow)
bool BlobShadowHandler::handleShadow(engine::SceneNode* node, const Vec3& lightDir, std::int32_t technique) {
    auto* owner = static_cast<engine::MoeEntity*>(node->owner()); // +0x150
    if (owner == nullptr)
        return false;
    MACorporal* corporal = asCorporal(owner);
    if (technique != engine::SceneRenderer::kProjectedShadow) {
        // Another technique: the corporal's decal hidden.
        if (corporal != nullptr && corporal->shadowDecal() != nullptr)
            static_cast<Decal*>(corporal->shadowDecal())->setVisible(false); // MA 0x0018d870
        return false;
    }
    // The original asks whether the owner is an MACorporal and ignores the
    // answer: it reads the corporal's fields whatever the owner. OpenMA: an
    // owner that is no corporal gets no decal (the shadow still counts as
    // drawn).
    if (corporal == nullptr)
        return true;
    // The node's position (MA 0x0004c200: its own, not the world matrix's).
    const Vec3 origin = shadowOrigin(node->position(), corporal->modelTop(), lightDir); // +0xe0
    if (void* environment = pending::MAEnvironment_Get(); environment != nullptr) {     // MA 0x000d4ee0
        const float shadowAlpha = pending::MAEnvironment_ShadowAlpha(environment);      // +0x1ec
        if (shadowAlpha != m_alpha) {
            m_alpha = shadowAlpha;
            if (m_material != nullptr) { // OpenMA: the original assumes the material
                engine::MaterialRenderState state = *m_material->renderState(); // slot 5 (+0x14)
                state.setAlpha(m_alpha);                                        // MA 0x0003c330
                m_material->setRenderState(state);                              // slot 4 (+0x10)
            }
        }
    }
    void* decal = corporal->shadowDecal(); // +0x184
    if (decal == nullptr) {
        // The size: the model's radius (+0xe4) times 1.25f (0x002eba24), as a float.
        decal = stampDecal(
            origin, static_cast<float>(static_cast<X87>(corporal->modelRadius()) * static_cast<X87>(1.25f)));
        if (decal == nullptr)
            return true;
        corporal->setShadowDecal(decal);
    }
    auto* shadow = static_cast<Decal*>(decal);
    shadow->setVisible(true);    // MA 0x0018d870
    shadow->setPosition(origin); // slot 2 (+0x08; ConformingTerrainDecal's MA 0x00196610)
    shadow->draw();              // MA 0x0018d890
    shadow->setVisible(false);
    return true;
}

} // namespace ma::game
