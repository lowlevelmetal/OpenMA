#pragma once

// The Direct3D device the ported renderer draws through.
//
// The Xbox's Direct3D keeps one device in a global (the XDK's g_pDevice):
// the D3DDevice_* functions the game calls take no device argument. The
// port's equivalent is the xgfx::Device that mgD3DDevice::create makes
// (MA 0x00037280 calls Direct3D_CreateDevice) and mgD3DDevice::release
// destroys (MA 0x00037350): code that called a D3DDevice_* function calls
// the same method of d3dDevice(). While no device exists (unit tests without
// a GPU, the renderer not initialised) d3dDevice() is null and the calls are
// skipped, which is OpenMA's: the original never ran without its device.

namespace ma::xgfx {
class Device;
}

namespace ma::engine {

// OpenMA: the device made by mgD3DDevice::create, or null.
xgfx::Device* d3dDevice();
// OpenMA: what mgD3DDevice::create and release set.
void setD3DDevice(xgfx::Device* device);

} // namespace ma::engine
