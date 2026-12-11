#pragma once

// MAModSubObjectLensFilter (MoeClassInfo 0x0034cfc4, 0x130 bytes, vtables
// 0x00309150, 0x00309148 at +0x20, 0x00309140 at +0x24, the node listener
// 0x00309138 at +0xc4; local/re/maps/fx.md 9.6, 11): "A filter to display
// when this sub-object comes into view". At Reset every camera whose view is
// enabled gets a screen overlay (a CameraController with the colour and the
// texture, off); every game frame a camera whose frustum holds the bound
// node shows its overlay, the alpha dropping by DeltaAlpha per second (with
// no bound: the original's), the others hide it.
//
// In the editor (MoeEntityLibrary::editorMode(), never set in retail) one
// overlay is shared by the scene's camera nodes.

#include "game/subobj/MAModSubObject.h"

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace ma::engine {
class CameraController;
}

namespace ma::game {

class MAModSubObjectLensFilter : public MAModSubObject {
public:
    // MA 0x0014d280 MAModSubObjectLensFilter::MAModSubObjectLensFilter:
    // MAModSubObject's; the colour (1, 0, 0, 0) (a, r, g, b; 0x0034ffd0), no
    // overlay, the alphas 0, no texture, the overlays to be made.
    MAModSubObjectLensFilter();
    // MA 0x0014d410 MAModSubObjectLensFilter::Create (0x130 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x0014d4c0 (scalar deleting), MA 0x0014d380 (the destructor:
    // the lists and the texture name freed); the listener's slot 0 MA
    // 0x0014d370.
    ~MAModSubObjectLensFilter() override;
    // slot 2: MA 0x001647d0 MAModSubObject::ResolveTemplate (inherited).
    // slot 4: MA 0x00122450 ("MAModSubObject", inherited).
    // slot 9 (+0x24) MA 0x0014d9e0 (named maybe_MAModSubObjectLensFilter::
    // Start): the parent's, then the overlays made (MA 0x0014d590).
    bool activate() override;
    // slot 10 (+0x28) MA 0x0014ce20 MAModSubObjectLensFilter::OnRemove: the
    // parent's; outside the editor each overlay is taken out of its camera
    // (found by its UID) and the list emptied; in the editor the shared
    // overlay is taken out of the scene's camera nodes and released.
    void onRemove() override;
    // slot 11: MA 0x00011690 (true, inherited).
    // slot 14 (+0x38) MA 0x0014db10 (unnamed): unless keepIdentity, the
    // texture name, the colour and the four alphas; then the parent's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x0014cc60 MAModSubObjectLensFilter::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x0014cd40 (unnamed): "Lens Filter".
    const char* targetLabel() const override;
    // slot 22 (+0x58) MA 0x0014d360 (unnamed): "A filter to display when
    // this sub-object comes into view.".
    const char* helpText() const override;
    // slot 23 (+0x5c) MA 0x0014d820 MAModSubObjectLensFilter::Update: with a
    // node, inside the time window: the overlays made when pending; then for
    // each overlay whose camera still exists, when the node is in the
    // camera's frustum (slot 19) the alpha drops by frameDt * DeltaAlpha and
    // the overlay takes (alpha, r, g, b) and shows, otherwise it hides. True.
    bool isActiveNow() override;
    // +0x24 slot 0: MA 0x0015f970 (inherited).

    // +0x20 slot 0: MA 0x0014dbc0 MAModSubObjectLensFilter::SaveProperties
    // (Texture; Color packed ARGB uint32; StartAlpha, EndAlpha, DeltaAlpha,
    // CurAlpha float), then the parent's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x0014dfc0 MAModSubObjectLensFilter::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;

    // MA 0x0014d590 MAModSubObjectLensFilter::CreateOverlays: no longer
    // pending; the alpha back at StartAlpha; outside the editor each camera
    // whose view is enabled gets a new overlay (off, coloured (StartAlpha,
    // r, g, b), with the texture the renderer finds by name), inserted first
    // among its node's controllers and listed with the camera's UID; in the
    // editor the shared overlay goes to the scene's camera nodes (MA
    // 0x0014d4e0).
    void createOverlays();
    // MA 0x0014d4e0 (unnamed; OpenMA: CollectCameraNodes): a node that is a
    // camera (slot 10, interface 3) is listed; then its children (mode 1),
    // recursively. (Its vector growth MA 0x0014cf60 is the container's.)
    void collectCameraNodes(engine::SceneNode* node);

    const std::array<float, 4>& colour() const { return m_colour; }
    const std::string& texture() const { return m_texture; }
    float startAlpha() const { return m_startAlpha; }
    float endAlpha() const { return m_endAlpha; }
    float deltaAlpha() const { return m_deltaAlpha; }
    float curAlpha() const { return m_curAlpha; }
    bool overlaysPending() const { return m_overlaysPending; }
    const std::vector<std::pair<std::uint32_t, engine::CameraController*>>& overlays() const {
        return m_overlays;
    }

protected:
    std::array<float, 4> m_colour{1.0f, 0.0f, 0.0f, 0.0f}; // +0xe0 (a, r, g, b; key Color; a unused)
    engine::CameraController* m_editorOverlay = nullptr;   // +0xf0 (the editor's, a reference)
    float m_startAlpha = 0.0f;                             // +0xf8 (key StartAlpha)
    float m_endAlpha = 0.0f;                               // +0xfc (key EndAlpha; never read)
    float m_deltaAlpha = 0.0f;                             // +0x100 (per second, key DeltaAlpha)
    float m_curAlpha = 0.0f;                               // +0x104 (key CurAlpha)
    bool m_overlaysPending = true;                         // +0x108
    std::string m_texture;                                 // +0x10c (key Texture)
    std::vector<engine::SceneNode*> m_editorCameras;       // +0x118 (the editor's camera nodes)
    // +0x124: each camera's UID and its overlay (MA 0x0014d0f0 its growth,
    // MA 0x0014d25f its unwind handler).
    std::vector<std::pair<std::uint32_t, engine::CameraController*>> m_overlays;
};

} // namespace ma::game
