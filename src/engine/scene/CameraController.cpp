#include "engine/scene/CameraController.h"

#include "core/X87.h"
#include "engine/render/mgD3DCamera.h"
#include "engine/render/mgTexture.h"
#include "engine/sprite/Sprite2DMgr.h"
#include "engine/scene/E07Pending.h"
#include "engine/scene/E08Pending.h"

namespace ma::engine {

namespace {

// MA 0x002e8518
constexpr float kByteScale = 255.0f;

// One component: times 255, clamped to [0, 255] (a NaN becomes 255), then
// _ftol2's low byte.
std::uint8_t colorByte(float component) {
    X87 v = static_cast<X87>(component) * kByteScale;
    if (v < kByteScale) {
        if (!(0.0 <= v))
            v = 0.0;
    } else {
        v = kByteScale;
    }
    return static_cast<std::uint8_t>(ftol32(v));
}

} // namespace

std::uint32_t overlayColor(const float* argb) {
    const std::uint32_t blue = colorByte(argb[3]);
    const std::uint32_t green = colorByte(argb[2]);
    const std::uint32_t red = colorByte(argb[1]);
    const std::uint32_t alpha = colorByte(argb[0]);
    return blue | (green << 8) | (red << 16) | (alpha << 24);
}

// MA 0x0005b150
CameraController::CameraController() = default;

// MA 0x0005b040, MA 0x0005b1a0 (slot 0)
CameraController::~CameraController() {
    if (m_texture != nullptr)
        m_texture->release(); // slot 10
}

// MA 0x0005b0a0 (named ScreenOverlay::SetColor)
bool CameraController::setColor(const float* argb) {
    for (int i = 0; i < 4; ++i)
        m_color[i] = argb[i];
    return true;
}

// MA 0x0005b0d0
bool CameraController::setTexture(mgTexture* texture) {
    if (texture == m_texture)
        return true;
    if (m_texture != nullptr)
        m_texture->release(); // slot 10
    m_texture = texture;
    if (texture != nullptr) // OpenMA: the original references it unchecked
        texture->addRef();  // slot 9
    return true;
}

// MA 0x0005b100 (named ScreenOverlay::SetRect)
bool CameraController::setRect(const float* rect) {
    for (int i = 0; i < 4; ++i)
        m_rect[i] = rect[i];
    return true;
}

void CameraController::setTextureRect(const float* rect) {
    for (int i = 0; i < 4; ++i)
        m_textureRect[i] = rect[i];
}

// MA 0x0005b130 (named ScreenOverlay::SetVisible)
bool CameraController::setEnabled(bool enabled) {
    const bool old = m_enabled;
    m_enabled = enabled;
    return old;
}

// MA 0x0005b1c0. The view's region in pixels: left and top offset by the
// viewport's corner, width and height as they are (each through _ftol2 of
// the viewport size, as an integer, times the fraction).
bool CameraController::apply(mgCamera* camera) {
    Sprite2DMgr* batch = pending::spriteBatchGet(); // MA 0x000111d0 SpriteBatch::Get
    ViewportRect viewport;
    camera->viewport(&viewport); // camera slot 10
    const X87 width = viewport.width;
    const float height = static_cast<float>(viewport.height);
    const std::int32_t rect[4] = {ftol32(width * m_rect[0] + viewport.x),
                                  ftol32(static_cast<X87>(height) * m_rect[1] + viewport.y),
                                  ftol32(width * m_rect[2]), ftol32(static_cast<X87>(height) * m_rect[3])};
    const std::uint32_t color = overlayColor(m_color);
    const ColorBytes bgra = {static_cast<std::uint8_t>(color), static_cast<std::uint8_t>(color >> 8),
                             static_cast<std::uint8_t>(color >> 16), static_cast<std::uint8_t>(color >> 24)};
    // The alpha compared with 0 (equal only when ordered: a NaN draws).
    const bool visible = !(m_color[0] == 0.0f);
    if (m_texture != nullptr && visible) {
        std::int32_t textureWidth = 0;
        std::int32_t textureHeight = 0;
        m_texture->getSize(&textureWidth, &textureHeight); // slot 3
        const X87 tw = textureWidth;
        const float th = static_cast<float>(textureHeight);
        const std::int32_t source[4] = {
            ftol32(tw * m_textureRect[0]), ftol32(static_cast<X87>(th) * m_textureRect[1]),
            ftol32(tw * m_textureRect[2]), ftol32(static_cast<X87>(th) * m_textureRect[3])};
        // MA 0x00048d00. OpenMA: no batch while SpriteBatch::Get is pending.
        return batch != nullptr && batch->drawTexture(m_texture, source, rect, color, 1);
    }
    if (!visible)
        return false;
    if (batch != nullptr)                    // OpenMA: see above
        batch->drawRect(rect, bgra, nullptr); // MA 0x00047a20
    return true;
}

} // namespace ma::engine
