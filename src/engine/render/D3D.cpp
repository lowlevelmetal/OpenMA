#include "engine/render/D3D.h"

namespace ma::engine {

namespace {
xgfx::Device* g_device = nullptr;
}

xgfx::Device* d3dDevice() {
    return g_device;
}

void setD3DDevice(xgfx::Device* device) {
    g_device = device;
}

} // namespace ma::engine
