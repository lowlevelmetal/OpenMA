#pragma once

// Unit E03's calls into original functions other units port
// (local/re/port/PLAN.md 4.7): a few helpers. (Units E04's and E05's
// texture, texture manager, mesh, material and light stubs were replaced by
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

namespace ma::engine {

class mgMaterialBase;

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

} // namespace e03pending
} // namespace ma::engine
