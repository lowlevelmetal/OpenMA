#pragma once

// OpenMA's debug overlays ([Advanced] OverlayFrameTimes, OverlayRenderer,
// OverlayInput; switched on the Advanced page): small Dear ImGui windows
// over the game in its top left corner, drawn by the app inside its ImGui
// frame. None is in the original.

#include <vector>

namespace ma::ui {

struct SettingsContext;

class DebugOverlays {
public:
    // Per frame, inside the ImGui frame: the frame's time is kept for the
    // graph, then the overlays switched on are drawn.
    void draw(const SettingsContext& context);

private:
    std::vector<float> m_frameTimes; // the frame times overlay's history, milliseconds
};

} // namespace ma::ui
