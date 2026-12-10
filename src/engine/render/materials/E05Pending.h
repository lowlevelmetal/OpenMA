#pragma once

// Unit E05's calls into original functions other units port
// (local/re/port/PLAN.md 4.7): the texture's own members (unit E04) and the
// 2D sprite batch (units G01 and E06). Each stub is named after its target,
// logs "pending: <address> <name>" once per call site (core/Pending.h) and
// returns a neutral value; none dereferences what it is given. The unit that
// ports a target replaces the stubs' calls with the real ones and deletes
// them; search for "MA_PENDING(0x<address>".

#include <cstdint>

namespace ma::xgfx {
class Texture;
}

namespace ma::engine {

class mgTexture;

namespace e05pending {

// --- E04: mgD3DTexture's members ----------------------------------------------------------
// The D3D texture of an mgD3DTexture (its +0x20, made by MA 0x0003e8a0
// mgD3DTexture::Create); null while pending.
xgfx::Texture* textureD3D(mgTexture* texture);
// The texture's alpha depth (its +0x28, MA 0x0003efa0 of its format: 1 for
// A1R5G5B5 and DXT1, 4, 8, else 0); 0 while pending.
std::int32_t textureAlphaBits(mgTexture* texture);

// --- G01 and E06: the sprite batch --------------------------------------------------------
// MA 0x000111d0 SpriteBatch::Get (G01); null while pending.
void* spriteBatchGet();
// A rectangle as the batch takes it (left, top, right, bottom).
struct SpriteRect {
    std::int32_t left = 0;
    std::int32_t top = 0;
    std::int32_t right = 0;
    std::int32_t bottom = 0;
};
// MA 0x00048d00 (E06): the texture drawn from `source` into `target` in the
// colour, with the flag.
bool spriteBatchDraw(void* batch, mgTexture* texture, const SpriteRect& source, const SpriteRect& target,
                     std::uint32_t color, bool flag);

} // namespace e05pending
} // namespace ma::engine
