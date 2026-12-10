#pragma once

// The abstract texture (vtable 0x2eab90, 11 slots, all pure but the
// destructor; constructor MA 0x0003e760, deleting destructor MA 0x0003e770).
// Its one implementation is unit E04's mgD3DTexture (vtable 0x2eadb8), whose
// slots name these (MA 0x0003ea00 ... 0x0003eec0); the render-target stack,
// the camera and the renderer's debug writer use textures through it.

#include <cstdint>

namespace ma::xgfx {
class Texture;
}

namespace ma::engine {

class mgTexture {
public:
    // MA 0x0003e760
    mgTexture() = default;
    // slot 0: MA 0x0003e770 (deleting)
    virtual ~mgTexture() = default;
    mgTexture(const mgTexture&) = delete;
    mgTexture& operator=(const mgTexture&) = delete;

    // slot 1: the memory of a level (D3DTexture_LockRect).
    virtual bool lockRect(void** bits, std::int32_t* pitch, std::uint32_t level) = 0;
    // slot 2: the level unlocked.
    virtual bool unlockRect(std::uint32_t level) = 0;
    // slot 3: the size of level 0.
    virtual bool getSize(std::int32_t* width, std::int32_t* height) = 0;
    // slot 4: a linear (not swizzled) format.
    virtual bool isLinear() const = 0;
    // slot 5: the engine's format index (render map 6.2: 0 A8R8G8B8, 1
    // X8R8G8B8, 6 LIN_A8R8G8B8, 7 LIN_X8R8G8B8, 12-16 DXT, ...).
    virtual std::int32_t format() const = 0;
    // slot 6: the file name it was loaded from.
    virtual const char* name() const = 0;
    // slot 7: the bytes of all its levels.
    virtual std::int32_t dataSize() const = 0;
    // slots 8-10: the reference count of its resource interface (+4).
    virtual int refCount() const = 0;
    virtual void addRef() = 0;
    virtual int release() = 0;

    // OpenMA (not slots of this vtable): what the materials (unit E05) read
    // of an mgD3DTexture (unit E04) directly: the D3D texture (+0x20, made by
    // MA 0x0003e8a0) and the alpha class (+0x28, MA 0x0003efa0). A texture
    // that is not an mgD3DTexture (a test's) has neither.
    virtual xgfx::Texture* d3dTexture() const { return nullptr; }
    virtual std::int32_t compressionClass() const { return 0; }
};

// MA 0x0003e7e0: for a power-of-two size, the mip levels whose sides are
// all at least 4 (log2 of the smaller side minus one: a DXT chain down to
// 4x4); 0 when the width is below 4; 1 when a side is not a power of two.
// TIFFLoad (MA 0x0003f590, unit E04) calls it.
std::int32_t levelsDownTo4x4(std::uint32_t width, std::uint32_t height);

} // namespace ma::engine
