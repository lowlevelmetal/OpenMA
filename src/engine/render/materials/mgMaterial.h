#pragma once

// mgMaterial (vtable 0x2ea908, 26 slots, with the resource interface at +4;
// render map 7, vtables map 7.3): the common part of the eight material
// classes. It keeps the D3DMATERIAL8 it sets (+0x18), the base diffuse colour
// the lighting setup scales (+0x5c), its own render state (+0x6c) and the
// per-instance state a draw sets (+0x7c), and the pass count (+0x8c).
//
// A pass (slot 16, SetupPass): the first pass sets the lighting (slot 23:
// specular, the diffuse and ambient colours from the instance's brightness
// and opacity, then MaterialRenderState::Apply) and the D3D material (slot
// 24); every pass then runs the class's stage program (slot 25). The
// instance's bits 6:5 add a wireframe pass (3) or draw only the wireframe
// (2). EndPass (slot 17) undoes what the class's program set.
//
// Loading (MA 0x0003cf40 mgMaterial::Load) reads the common keys of
// [material], then the class's own (slot 21, ParseParams, which loads the
// textures through the renderer) and lets the class adjust (slot 22,
// PostLoad). Materials are made by their manager (MaterialManager), which
// is their resource cache: the resource interface's LoadFile reads a .mat
// file.

#include "engine/core/ResourceCache.h"
#include "engine/render/D3D.h"
#include "engine/render/MaterialRenderState.h"
#include "engine/render/mgMaterialBase.h"
#include "xgfx/XboxD3D.h"

#include <cstddef>
#include <cstdint>

namespace ma::fmt {
class IniFile;
}

namespace ma::xgfx {
class Device;
class Texture;
} // namespace ma::xgfx

namespace ma::engine {

class MaterialManager;

namespace mem {
struct Heap;
}

// The material types (MaterialFactory::CreateByType's numbers, slot 1).
enum class MaterialType : std::int32_t {
    Solid = 0,
    Base = 1,
    Detail = 2,
    DetailBlended = 3,
    Bump = 4,
    Env = 5,
    Animated = 6,
    Internal = 7,
};

// MA 0x0003a550 MaterialHeap::Alloc: the "GraphRend\Materials" heap (0x367900,
// made on first use with flag 0x1000), which every material is charged to.
mem::Heap* materialHeap();

class mgMaterial : public mgMaterialBase, public CachedResource {
public:
    // MA 0x0003cdb0 mgMaterial::mgMaterial(owner): the resource of the
    // manager that made it (it adds itself to the manager's list), one pass,
    // both render states at their defaults, a white material (diffuse and
    // ambient (1, 1, 1, 0.5), specular alpha 1), base diffuse (1, 1, 1, 0.5).
    explicit mgMaterial(MaterialManager* owner);
    // MA 0x0003c3a0 mgMaterial::~mgMaterial (the deleting destructors of the
    // primary and the +4 interface are MA 0x0003c700 and MA 0x0003c6f0).
    ~mgMaterial() override;

    // MA 0x0003a550 MaterialHeap::Alloc (the size each class's allocation
    // asks for: 0x98 to 0xf8 bytes).
    static void* operator new(std::size_t size);
    static void operator delete(void* p) noexcept;

    // --- mgMaterialBase's slots ---------------------------------------------------------
    // slot 2 MA 0x0003c3f0 mgMaterial::Clone: a material of the same type from
    // the owner, given this one's settings (slot 3); false (and null) when
    // either fails.
    bool clone(mgMaterialBase** out) override;
    // slot 3 MA 0x0003c440 mgMaterial::CopyFrom: the D3D material, the base
    // diffuse, both render states and the pass count (not correct_shading),
    // and the unique flag when the other has it. Returns true.
    bool copyFrom(const mgMaterialBase& other) override;
    // slot 4 MA 0x0003c720: the renderer's cached material flushed, the
    // state copied, slot 22 run again. Returns true.
    bool setRenderState(const MaterialRenderState& state) override;
    // slot 5 MA 0x0003c550
    const MaterialRenderState* renderState() const override { return &m_state; }
    // slot 6 MA 0x0003c5c0: the base diffuse colour from the bytes (blue,
    // green, red), each times 1/255.
    bool setDiffuse(const std::uint8_t* bgr) override;
    // slot 7 MA 0x0003c610: the emissive colour, each byte times 1/510.
    bool setSelfIllumination(const std::uint8_t* bgr) override;
    // slot 8 MA 0x0003c660: specular = byte * strength * 1/255, the power.
    bool setSpecular(float power, float strength, const std::uint8_t* bgr) override;
    // slot 9 MA 0x0003c840: the base diffuse as bytes (blue, green, red,
    // 0xff), each ftol(c * 255).
    void diffuse(std::uint8_t* bgra) const override;
    // slots 12-14 MA 0x0003c4e0, 0x0003c4f0, 0x0003c500: the resource
    // interface's count (forwarders to +4).
    int refCount() const override { return CachedResource::refCount(); }
    void addRef() override { CachedResource::addRef(); }
    int release() override { return CachedResource::release(); }
    bool isUniqueResource() const override { return CachedResource::isUnique(); }

    // --- mgMaterial's slots ---------------------------------------------------------------
    // slot 16 (+0x40) MA 0x0003cea0 mgMaterial::SetupPass(pass, stage,
    // device).
    virtual bool setupPass(std::int32_t pass, std::int32_t stage, xgfx::Device* device);
    // slot 17 (+0x44) MA 0x002134c0 (return true): undoes the class's pass.
    virtual bool endPass(std::int32_t stage, xgfx::Device* device);
    // slots 18-20 (+0x48 .. +0x50) MA 0x0003c560, 0x0003c590, 0x0003c5a0:
    // the per-instance state (set, read, reset to the material's own).
    virtual bool setInstanceState(const MaterialRenderState& state);
    virtual const MaterialRenderState* instanceState() const { return &m_instance; }
    virtual bool resetInstanceState();
    // slot 21 (+0x54) MA 0x00071750 (return true): the class's own keys.
    virtual bool parseParams(fmt::IniFile& ini);
    // slot 22 (+0x58) MA 0x000117e0 (nothing): the class's adjustments after
    // loading or a new render state.
    virtual void postLoad() {}
    // slot 23 (+0x5c) MA 0x0003c750 mgMaterial::SetupLighting(pass,
    // instance, device): SPECULARENABLE = power > 0; diffuse = the base
    // diffuse scaled by the instance's scale when it sets one other than 1,
    // its alpha the instance's alpha * 0.5 for the blended modes 2-4, else
    // 0.5; ambient = diffuse; then the instance's MaterialRenderState::Apply.
    virtual bool setupLighting(std::int32_t pass, const MaterialRenderState& instance, xgfx::Device* device);
    // slot 24 (+0x60) MA 0x0003c830: D3DDevice_SetMaterial. Returns true.
    virtual bool applyMaterial(std::int32_t pass, xgfx::Device* device);
    // slot 25 (+0x64): the class's stage program for a pass (pure).
    virtual bool setupClassPass(std::int32_t pass, std::int32_t stage, xgfx::Device* device) = 0;

    // --- The resource interface (+4) -------------------------------------------------------
    // slot 4 MA 0x0003d030 mgMaterial::LoadFile: the file's folder made
    // current while it is read (IniFile::Load) and loaded (Load).
    bool loadResource(const char* path) override;
    // slot 5 MA 0x00011690
    bool unload() override { return true; }
    // slot 6 MA 0x0003c510: Clone (primary slot 2) as a resource.
    bool cloneResource(CachedResource** out) override;

    // --- Not virtual ----------------------------------------------------------------------
    // MA 0x0003cf40 mgMaterial::Load: [fileinfo] (a file version of 0 fails;
    // `unique` marks the resource), [material]: ParseDiffuse, then from
    // version 2 ParseSpecular and ParseTwoSided, ParseShading, ParseBlending,
    // slot 21, slot 22.
    bool load(fmt::IniFile& ini);
    // MA 0x0003c6c0 mgMaterial::GetPassCount: the pass count, one more for
    // the instance's wireframe overlay (bits 6:5 = 3), one for wireframe only
    // (2).
    std::int32_t passCount() const;
    // MA 0x0003c8a0 mgMaterial::SetupWireframePass: a white D3D material,
    // stage 0 off, SRC ONE / DST ZERO, no lighting, wireframe fill, ZBIAS 2.
    // Returns true.
    bool setupWireframePass(xgfx::Device* device);
    // MA 0x0003c970, 0x0003ca30, 0x0003cb00, 0x0003cb60, 0x0003cc40: the
    // common keys (render map 7; docs/formats/mesh-material.md).
    bool parseDiffuse(fmt::IniFile& ini);
    bool parseSpecular(fmt::IniFile& ini);
    bool parseTwoSided(fmt::IniFile& ini);
    bool parseShading(fmt::IniFile& ini);
    bool parseBlending(fmt::IniFile& ini);

    // OpenMA: what the original reads from the members directly.
    MaterialType materialType() const { return static_cast<MaterialType>(type()); }
    const xgfx::D3DMATERIAL8& d3dMaterial() const { return m_d3dMaterial; }
    const xgfx::D3DCOLORVALUE& baseDiffuse() const { return m_baseDiffuse; }
    bool correctShading() const { return m_correctShading; }
    std::int32_t storedPassCount() const { return m_passCount; }
    MaterialManager* manager() const;

protected:
    // MA 0x0003fd20 (BASE, BUMP, DETAIL) and the ENV variant MA 0x00043640:
    // a texture with more than one alpha bit switches normal blending (or
    // none) to alpha blending with z writes kept and opacity 1.
    void switchToAlphaBlending();

    xgfx::D3DMATERIAL8 m_d3dMaterial;  // +0x18
    xgfx::D3DCOLORVALUE m_baseDiffuse; // +0x5c (alpha +0x68)
    MaterialRenderState m_state;       // +0x6c
    MaterialRenderState m_instance;    // +0x7c
    std::int32_t m_passCount = 1;      // +0x8c
    bool m_correctShading = false;     // +0x90
    // +0x94: the manager's list node (MaterialManager keeps the list).
};

// The parsing helper the classes share: MA 0x0003fbe0
// BaseMaterial::ParseTiling (and its copies MA 0x000433d0 for ENV and MA
// 0x00042370 for ANIMATED): base_tiling's value searched for U_WRAP,
// U_MIRROR, U_CLAMP, then V_WRAP, V_MIRROR, V_CLAMP, a later match winning.
// False without the key.
bool parseTiling(fmt::IniFile& ini, std::uint32_t* addressU, std::uint32_t* addressV);

// The textures' members the passes read (unit E04's mgD3DTexture).
xgfx::Texture* d3dTextureOf(mgTexture* texture);

// The renderer's fog colour as the FOGCOLOR word (what EndPass restores).
std::uint32_t rendererFogColor();

} // namespace ma::engine
