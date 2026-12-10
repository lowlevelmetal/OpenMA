#pragma once

// The scene renderer's shadow handler the World installs (vtable 0x3025ac,
// 2 slots, 0xc bytes; World::installSceneRendererHelper, MA 0x000c6d10):
// asked first for every shadow caster the scene renderer draws a shadow for
// (engine::SceneShadowHandler, unit E08). For a corporal whose shadow would
// be projected it stamps a dark "blob" decal conforming to the ground under
// it instead (material tmpdev/blob/blob.mat), keeps the decal on the
// corporal (+0x184) and moves it with it; for any other technique it hides
// the corporal's decal. The decal's alpha follows the weather's shadow
// alpha (MAEnvironment +0x1ec).
//
// Its code sits among the Chatter classes' (MA 0x00116910-0x00116c2f), which
// is why unit G30 ports it. The class has no name in the original; OpenMA
// calls it BlobShadowHandler. Its base, vtable 0x3025a4 (constructor
// MA 0x00116910, deleting destructor MA 0x00116920, slot 1 pure), is unit
// E08's engine::SceneShadowHandler.
//
// Drawing only (PLAN 4.11): the scene renderer calls it in drawn frames;
// the decal it moves is drawn state, and nothing here feeds back into a
// game frame.

#include "core/Vector.h"
#include "engine/scene/SceneRenderer.h"

#include <cstdint>

namespace ma::engine {
class mgMaterialBase;
class SceneNode;
} // namespace ma::engine

namespace ma::game {

class BlobShadowHandler : public engine::SceneShadowHandler {
public:
    // MA 0x00116990 (unnamed; OpenMA: BlobShadowHandler::BlobShadowHandler):
    // no material, alpha 0.3 (0x3e99999a); the renderer's FindMaterial (its
    // slot 14) of "tmpdev/blob/blob.mat" into the material.
    BlobShadowHandler();
    // slot 0: MA 0x00116a00 (deleting), MA 0x00116940 (the body): the
    // material released (its slot 14), then the base's.
    ~BlobShadowHandler() override;

    // slot 1 MA 0x00116af0 (unnamed; OpenMA: HandleShadow): see above. True
    // when it drew the shadow itself (technique 2, a node with an owner).
    bool handleShadow(engine::SceneNode* node, const Vec3& lightDir, std::int32_t technique) override;

    // MA 0x00116a20 (unnamed; OpenMA: ShadowOrigin): where the decal's ray
    // starts: the position raised by 0.8 * top (0x002fcba8) and moved by
    // that much along the light direction.
    static Vec3 shadowOrigin(const Vec3& position, float top, const Vec3& lightDir);
    // MA 0x00116a90 (unnamed; OpenMA: StampDecal): a ray from `origin`
    // straight down (Ray::Set, MA 0x001f7d20) given to the decal manager's
    // StampConforming with the terrain (0x00387d34), the material and the
    // size; the decal it made.
    void* stampDecal(const Vec3& origin, float size);

    engine::mgMaterialBase* material() const { return m_material; }
    float alpha() const { return m_alpha; }

private:
    engine::mgMaterialBase* m_material = nullptr; // +0x04
    float m_alpha = 0.3f;                         // +0x08 the last MAEnvironment shadow alpha applied
};

} // namespace ma::game
