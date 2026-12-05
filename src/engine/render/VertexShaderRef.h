#pragma once

// A reference to a vertex shader that meshes and effects keep (vtable
// 0x2e9fa8, 8 slots, 0x10 bytes; vtables map 7.4), the base of the game's
// shader classes (the light map pass, the shadow volumes, the light glow,
// the modifiers' shaders, the particles', ...), and the renderer's own
// overlay quad shader (vtable 0x2ea888, 0x28 bytes).
//
// Slot 7, Apply, sets the shader's constants before a draw; the base sets
// the transform constants, subclasses add their own.

#include "core/Vector.h"
#include "engine/core/RefCountedResource.h"

#include <cstddef>
#include <cstdint>

namespace ma::engine {

namespace mem {
struct Heap;
}

class mgVertexShader;

// The "GraphRend\VertexShaders" heap (0x367638), made on first use with
// the flag 0x1000; the shader references and the game's shader classes are
// charged to it.
mem::Heap* vertexShaderHeap();

class VertexShaderRef : public RefCountedResource {
public:
    // MA 0x000357f0 VertexShaderRef::VertexShaderRef: no shader, +0xc 0.
    VertexShaderRef() = default;
    // slot 0 MA 0x000359e0 (deleting), MA 0x00035810
    // VertexShaderRef::~VertexShaderRef: the shader's reference released.
    ~VertexShaderRef() override;

    // MA 0x00033730 VertexShaderHeap::Alloc: operator new from
    // vertexShaderHeap() (or the heap given).
    static void* operator new(std::size_t size);
    static void operator delete(void* p) noexcept;

    // slot 4 MA 0x00035870 VertexShaderRef::Create (Clone): a new plain
    // VertexShaderRef that copies this one (slot 5); null when the copy
    // fails. Returns true.
    virtual bool clone(VertexShaderRef** out);
    // slot 5 MA 0x00035950: the other's shader (one more reference to it; the
    // one held is not released, as in the original) and its +0xc.
    virtual bool copyFrom(const VertexShaderRef& other);
    // slot 6: the /OPT:ICF `return false` (MA 0x001a9fa0).
    virtual bool slot6() { return false; }
    // slot 7 MA 0x00035980: the shader's SetTransformConstants.
    virtual bool apply();

    // MA 0x00035990: the shader held from now on (the old one released, the
    // new one referenced).
    bool setShader(mgVertexShader* shader);
    // MA 0x000359c0: the shader, with a new reference (out unchanged when
    // there is none). Returns true.
    bool getShader(mgVertexShader** out) const;

    mgVertexShader* shader() const { return m_shader; }
    std::uint32_t fvf() const { return m_fvf; }

protected:
    mgVertexShader* m_shader = nullptr; // +0x08
    std::uint32_t m_fvf = 0;            // +0x0c
};

// The shader of the renderer's full-screen quad (vtable 0x2ea888, 0x28
// bytes): the embedded program 0x345bf0 with the FVF flags 0x1001 (point,
// one UV set), whose constants place, scale and colour the quad.
class OverlayQuadShader : public VertexShaderRef {
public:
    static constexpr std::uint32_t kFvf = 0x1001;
    static constexpr std::uint32_t kProgram = 0x00345bf0;

    // MA 0x0003c170: the program from the renderer (slot 59,
    // CreateVertexShaderFromFVF), held, its creation reference dropped.
    OverlayQuadShader();
    // slot 0 MA 0x0003c1f0 (deleting), MA 0x0003c120
    ~OverlayQuadShader() override = default;

    // slot 5: the /OPT:ICF `return false` (MA 0x0021cca0) in place of
    // VertexShaderRef's CopyFrom: the overlay quad shader copies nothing.
    bool copyFrom(const VertexShaderRef& other) override {
        (void)other;
        return false;
    }

    // slot 7 MA 0x0003c210: c0 = (offset x, offset y, 0, 0), c1 = (scale x,
    // scale y, 1, 1), c16 = the colour's (r, g, b, a) * (1 / 255.0f), through
    // the renderer's SetVertexShaderConstant (slot 60). Returns true.
    bool apply() override;

    // MA 0x0003c130
    void setScale(float x, float y) {
        m_scaleX = x;
        m_scaleY = y;
    }
    // MA 0x0003c150
    void setOffset(float x, float y, float z) { m_offset = {x, y, z}; }
    // MA 0x0003c310: the colour's bytes from a D3DCOLOR (blue first).
    void setColor(std::uint32_t argb);

    const Vec3& offset() const { return m_offset; }
    float scaleX() const { return m_scaleX; }
    float scaleY() const { return m_scaleY; }
    std::uint32_t color() const;

private:
    Vec3 m_offset;                // +0x10
    std::uint8_t m_color[4] = {}; // +0x1c: blue, green, red, alpha
    float m_scaleX = 0.0f;        // +0x20
    float m_scaleY = 0.0f;        // +0x24
};

} // namespace ma::engine
