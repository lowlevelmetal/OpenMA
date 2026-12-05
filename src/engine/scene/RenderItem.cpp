#include "engine/scene/RenderItem.h"

#include "engine/scene/SceneNode.h"

namespace ma::engine {

namespace {

// OpenMA (frame rate): the drawn frame's alpha.
float g_drawAlpha = 1.0f;

} // namespace

float RenderItem::drawAlpha() {
    return g_drawAlpha;
}

void RenderItem::setDrawAlpha(float alpha) {
    g_drawAlpha = alpha;
}

Mat44 RenderItem::drawnWorld(const SceneNode& node) {
    if (!(g_drawAlpha < 1.0f))
        return node.world();
    return node.drawWorld(g_drawAlpha);
}

} // namespace ma::engine
