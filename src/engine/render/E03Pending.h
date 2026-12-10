#pragma once

// Unit E03's calls into original functions other units port
// (local/re/port/PLAN.md 4.7): the texture manager's functions in unit
// E05's range and a few helpers. (Units
// E04's and E05's texture, mesh, material and light stubs were replaced by
// the real calls when they landed.)
// Each stub is named after its target, logs "pending: <address> <name>"
// once per call site (core/Pending.h) and returns a neutral value (false,
// null, 0, the input unchanged); none dereferences the object it is given.
// The unit that ports a target replaces the stub's callers' calls with the
// real ones and deletes it; search for "MA_PENDING(0x<address>".
//
// Virtual calls on other units' classes are stubbed the same way, cited with
// the implementation the game uses and the slot.

#include <cstdint>

namespace ma::xgfx {
class Device;
class Texture;
} // namespace ma::xgfx

namespace ma::engine {

class TextureManager;
class mgMaterialBase;
class mgTexture;

namespace e03pending {

// --- G15 ---------------------------------------------------------------------------------
// MA 0x000e50f0 (an /OPT:ICF setter of +0xa0, owned by unit G15): the
// material's mip LOD bias.
void materialSetFloatA0(mgMaterialBase* material, float value);


// --- F:fmt (missing from the foundation module) ----------------------------------------------
// MA 0x001fe2a0 (mgBitmap MA 0x001fb900 allocated with MA 0x001fcf90, then
// WinBMP::SaveBMP to a new file): a 32-bit image saved as a BMP. The fmt
// module has no BMP writer yet.
bool saveBitmapBmp(const char* path, std::int32_t width, std::int32_t height, const void* bits,
                   std::int32_t pitch);

// --- E05: the texture manager's functions in E05's range ---------------------------------------
// MA 0x0003b0e0 TextureManager::Find(name, out): by name, and with .mgp and
// .tif swapped when missing.
bool textureManagerFind(TextureManager* textures, const char* name, mgTexture** out);
// MA 0x0003b300 TextureManager::CreateTexture(width, height, levels, format,
// usage, out).
bool textureManagerCreateTexture(TextureManager* textures, std::int32_t width, std::int32_t height,
                                 std::int32_t levels, std::int32_t format, std::int32_t usage,
                                 mgTexture** out);
// MA 0x0003b3b0 TextureManager::CreateRenderTarget(size, alpha, a3, out).
bool textureManagerCreateRenderTarget(TextureManager* textures, std::int32_t size, bool alpha,
                                      std::int32_t a3, mgTexture** out);
// MA 0x0003b210 (each texture's slot +0x2c before the device is reset).
bool textureManagerBeforeReset(TextureManager* textures);

} // namespace e03pending
} // namespace ma::engine
