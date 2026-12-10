#pragma once

// The terrain's wireframe-overlay vertex shader (vtable 0x2ecff4, 8 slots,
// 0x18 bytes; constructor MA 0x00068000). Only Terrain::CreateCellMesh (MA
// 0x000648d0) makes one, for the debug wireframe overlay (terrain flag
// 0x10000000, never set in retail): its constants colour the lines and push
// them towards the camera. The vtables map's slot names for it
// (GoGuiRenderNode, frontend.md) were a low-confidence guess; the only
// caller and the constructor's name settle it as the terrain's (PLAN 5 E13's
// note).

#include "engine/render/VertexShaderRef.h"

#include <cstdint>

namespace ma::engine {

class TerrainVertexShader : public VertexShaderRef {
public:
    // MA 0x00346420: the embedded vertex program (read from the user's
    // executable, engine/render/EmbeddedPrograms.h).
    static constexpr std::uint32_t kProgram = 0x00346420;

    // MA 0x00068000 TerrainVertexShader::TerrainVertexShader(fvf): when the
    // FVF differs from the one held (0), the program made for it through the
    // renderer (slot 59) and held, and the shader's slot 1 (AddRef) called,
    // so its creation reference is kept as well; then one reference of its
    // own (SerializeObj::AddRef, MA 0x0002d770).
    explicit TerrainVertexShader(std::uint32_t fvf);
    // slot 0 MA 0x00068080 (deleting), MA 0x00067ff0: VertexShaderRef's.
    ~TerrainVertexShader() override = default;

    // slot 7 MA 0x000680a0: the transform constants (VertexShaderRef's),
    // then c16 = the colour (red, green, blue, alpha) * (1 / 255), c17 =
    // the width four times, c10 = the active camera's position with w 1,
    // c19 = 0.004f four times.
    bool apply() override;

    // MA 0x000681d0 (named TerrainVertexShader::SetColor; reassigned from
    // unit E14): the D3DCOLOR's bytes at +0x10..+0x13, then the alpha byte
    // replaced by ftol(alpha * 0.25f).
    void setColor(std::uint32_t argb);
    // MA 0x00070b20 (an /OPT:ICF setter of +0x14).
    void setWidth(float width) { m_width = width; }

    const std::uint8_t* color() const { return m_color; }
    float width() const { return m_width; }

private:
    std::uint8_t m_color[4] = {}; // +0x10 blue, green, red, alpha
    float m_width = 0.0f;         // +0x14
};

} // namespace ma::engine
