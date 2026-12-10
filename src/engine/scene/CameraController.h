#pragma once

// A camera node's controller (vtable 0x2eca60, 6 slots, 0x40 bytes,
// constructor MA 0x0005b150; vtables.md 7.4): a reference-counted object a
// camera node keeps in its controller list, updated with every computation
// of the node's world matrix (slot 4, false removes it) and applied when
// the node's view ends (slot 5). The engine's own controller is a screen
// overlay (the functions the maps name ScreenOverlay::*): a colour, or a
// texture region in that colour, drawn over a part of the view through the
// 2D layer's sprite batch: a fade or a flash.
//
// The colour is four floats in [0, 1] stored alpha first (+0xc alpha, +0x10
// red, +0x14 green, +0x18 blue); the rectangles are fractions of the view
// (left, top, width, height) and of the texture (u0, v0, u1, v1).

#include "engine/core/RefCountedResource.h"
#include "engine/scene/SceneTypes.h"

#include <cstdint>

namespace ma::engine {

class mgCamera;
class mgTexture;

class CameraController : public RefCountedResource {
public:
    // MA 0x0005b150 (named CameraController::CameraController): enabled, the
    // colour (alpha 1, black), no texture, both rectangles (0, 0, 1, 1).
    CameraController();
    // MA 0x0005b040 (the destructor's body: the texture released, slot 10),
    // slot 0 MA 0x0005b1a0 (the scalar deleting destructor).
    ~CameraController() override;

    // slot 4 MA 0x00011690 (an /OPT:ICF "return true"): whether the
    // controller stays on its camera node after this update.
    virtual bool update() { return true; }
    // slot 5 MA 0x0005b1c0: the overlay drawn over the camera's viewport.
    // Nothing (false) when the alpha is 0; the texture's region when there
    // is a texture (MA 0x00048d00), else a plain rectangle (MA 0x00047a20).
    virtual bool apply(mgCamera* camera);

    // MA 0x0005b0a0 (named ScreenOverlay::SetColor): alpha, red, green, blue.
    bool setColor(const float* argb);
    // MA 0x0005b0d0: the texture, with a new reference (slot 9); the one it
    // had released (slot 10). The same texture changes nothing.
    bool setTexture(mgTexture* texture);
    // MA 0x0005b100 (named ScreenOverlay::SetRect): the view's region
    // (left, top, width, height as fractions).
    bool setRect(const float* rect);
    // OpenMA: the texture's region (u0, v0, u1, v1), which the original's
    // code sets in place (only the constructor writes +0x20..+0x2c).
    void setTextureRect(const float* rect);
    // MA 0x0005b130 (named ScreenOverlay::SetVisible): the flag, the old one
    // returned.
    bool setEnabled(bool enabled);
    // MA 0x0005b140
    bool enabled() const { return m_enabled; }

    const float* color() const { return m_color; }
    mgTexture* texture() const { return m_texture; }
    const float* textureRect() const { return m_textureRect; }
    const float* rect() const { return m_rect; }

private:
    bool m_enabled = true;                             // +0x08
    float m_color[4] = {1.0f, 0.0f, 0.0f, 0.0f};       // +0x0c alpha, red, green, blue
    mgTexture* m_texture = nullptr;                    // +0x1c
    float m_textureRect[4] = {0.0f, 0.0f, 1.0f, 1.0f}; // +0x20
    float m_rect[4] = {0.0f, 0.0f, 1.0f, 1.0f};        // +0x30
};

// MA 0x0005b1c0: the bytes B, G, R, A of a controller's colour (each
// component times 255, clamped to [0, 255] with a NaN at 255, truncated).
std::uint32_t overlayColor(const float* argb);

} // namespace ma::engine
