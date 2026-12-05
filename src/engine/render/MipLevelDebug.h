#pragma once

// The renderer's mip-level view (0x1c bytes at mgD3DRenderer +0x94; MA
// 0x000393f0-0x00039640), a development aid behind renderer slot 55: while
// on, every mesh is drawn with one BASE material whose 256x256 texture has
// each of its eight levels filled with a solid R5G6B5 colour (white, red,
// yellow, green, cyan, blue, black, black), its LOD bias set from the mesh's
// own texture size, so that the screen shows which mip level each pixel
// samples.

#include "core/X87.h"

#include <array>
#include <cstdint>

namespace ma::engine {

class MaterialManager;
class mgMaterialBase;
class mgMesh;
class mgTexture;

class MipLevelDebug {
public:
    // MA 0x00039450: off, no material, the level colours.
    MipLevelDebug() = default;

    // MA 0x00039640 (renderer slot 55, MA 0x00033870): on makes the BASE
    // material (the manager's CreateByType(1)) with the level texture and
    // the render state's mask | 1 and bits (bits & ~2) | 1; off releases it.
    // Nothing happens when the state does not change.
    void setEnabled(bool on, MaterialManager* materials);
    // MA 0x00039550 (DrawMeshPasses while on): the material, with a new
    // reference, given the mesh material's instance state (mask | 1, bits
    // (bits & ~2) | 1) and, when the mesh material has textures, the LOD
    // bias log2(256 / the smaller side of its first texture).
    mgMaterialBase* materialFor(mgMesh* mesh);
    // MA 0x00039490: a size x size R5G6B5 texture of `levels` levels, each
    // filled with its colour (the original writes each 16-bit texel as a
    // dword, the last one two bytes past the level; OpenMA writes 16 bits).
    mgTexture* createTexture(std::int32_t size, std::int32_t levels);
    // MA 0x000393f0: for powers of two a and b, the number of doublings from
    // the smaller to the larger, negative when a > b; 1 otherwise. Returned
    // in ST0 as an int converted to float.
    static X87 lodBias(std::uint32_t a, std::uint32_t b);

    bool enabled() const { return m_enabled; }
    mgMaterialBase* material() const { return m_material; }
    const std::array<std::uint16_t, 10>& colors() const { return m_colors; }

private:
    bool m_enabled = false;               // +0x00
    mgMaterialBase* m_material = nullptr; // +0x04
    std::array<std::uint16_t, 10> m_colors{0xffff, 0xf800, 0xffe0, 0x07e0, 0x07ff,
                                           0x001f, 0x0000, 0x0000, 0x0400, 0x0000}; // +0x08
};

} // namespace ma::engine
