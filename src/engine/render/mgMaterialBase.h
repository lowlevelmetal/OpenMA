#pragma once

// The abstract material (vtable 0x2ea8a8, 16 slots, all pure but the
// destructor; constructor MA 0x0003c370, deleting destructor MA 0x0003c380;
// vtables map 7.3). Unit E05's mgMaterial (vtable 0x2ea908, 26 slots) and its
// eight subclasses derive from it; the renderer, the meshes and the scene
// keep materials as pointers to it. The slot meanings come from mgMaterial's
// implementations (MA 0x0003c3f0 ... 0x0003c840) and the subclasses'.
//
// mgMaterial's own slots (16 SetupPass, 17 EndPass, 18-20 the per-instance
// render state, ...) are unit E05's (engine/render/materials/mgMaterial.h).

#include "engine/render/MaterialRenderState.h"

#include <cstdint>

namespace ma::engine {

class mgTexture;

// What slot 15 takes from a BASE material: a texture and a flag
// (BaseMaterial keeps the flag at +0x9d). MA 0x00033720 is its constructor:
// no texture, the flag set (Terrain::UpdateMaterial, MA 0x00063aa0, makes one
// so). The other classes take their own blocks (their Params).
struct MaterialTextureBinding {
    mgTexture* texture = nullptr; // +0
    bool flag = true;             // +4
};

class mgMaterialBase {
public:
    // MA 0x0003c370
    mgMaterialBase() = default;
    // slot 0: MA 0x0003c380 (deleting)
    virtual ~mgMaterialBase() = default;
    mgMaterialBase(const mgMaterialBase&) = delete;
    mgMaterialBase& operator=(const mgMaterialBase&) = delete;

    // slot 1: the material type (MaterialFactory's enum: 0 SOLID, 1 BASE, ...
    // 7 internal).
    virtual std::int32_t type() const = 0;
    // slot 2: a new material of the same type with this one's settings.
    virtual bool clone(mgMaterialBase** out) = 0;
    // slot 3
    virtual bool copyFrom(const mgMaterialBase& other) = 0;
    // slot 4: the material's own render state (flushes the renderer's
    // cached material first).
    virtual bool setRenderState(const MaterialRenderState& state) = 0;
    // slot 5
    virtual const MaterialRenderState* renderState() const = 0;
    // slots 6-9: the colours, as the bytes of a D3DCOLOR (blue, green, red,
    // alpha; MA 0x0003c5c0 reads byte 2 into red).
    virtual bool setDiffuse(const std::uint8_t* bgr) = 0;
    virtual bool setSelfIllumination(const std::uint8_t* bgr) = 0;
    virtual bool setSpecular(float power, float strength, const std::uint8_t* bgr) = 0;
    virtual void diffuse(std::uint8_t* bgra) const = 0;
    // slot 10: how many textures it has; slot 11: one of them, with a new
    // reference.
    virtual std::int32_t textureCount() const = 0;
    virtual bool texture(std::int32_t index, mgTexture** out) = 0;
    // slots 12-14: the reference count of its resource interface (+4).
    virtual int refCount() const = 0;
    virtual void addRef() = 0;
    virtual int release() = 0;
    // slot 15: the class's parameter block (its textures and settings; the
    // block's layout is the class's, as in the original, which passes a
    // pointer to a block the caller built for the material it knows).
    virtual bool setParams(const void* params) = 0;
    // A BASE material's texture (slot 15).
    bool setTexture(const MaterialTextureBinding& binding) { return setParams(&binding); }

    // OpenMA: slot 7 of the material's resource interface (+4, MA 0x00026910
    // CachedResource::IsUnique, the flag at +0x10), which unit E04's meshes
    // read (mgMaterial answers its own; a material without the interface,
    // a test's, is not unique). Not a slot of this vtable.
    virtual bool isUniqueResource() const { return false; }
};

} // namespace ma::engine
