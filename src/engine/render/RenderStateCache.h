#pragma once

// The render-state cache (0xc0 bytes, singleton 0x367628; MA
// 0x0003bb70-0x0003c0c0, render map 3.3): every render state, texture stage
// state and texture the game sets goes through it to the Direct3D device.
//
// Each state has a slot of two words, the flags and the value last written.
// A write reaches the device when the value differs from the slot's or the
// slot is dirty (flag 2), and never while the slot is locked (flag 1; the
// renderer's SetAlphaTest locks the alpha test so that materials cannot
// change it). Reset marks every slot dirty and unlocks it, so the next write
// of each state goes through whatever the device holds. Textures are not
// filtered: SetTexture always writes.

#include <array>
#include <cstdint>
#include <vector>

namespace ma::xgfx {
class Device;
class Texture;
} // namespace ma::xgfx

namespace ma::engine {

class RenderStateCache {
public:
    static constexpr std::uint32_t kLocked = 0x1;
    static constexpr std::uint32_t kDirty = 0x2;
    // The counts Reset gives (render.md 3.3): D3DRS_MAX render states, 32
    // states for each of 8 texture stages, 8 texture slots (the device has 4
    // stages; SetTexture takes stages 0-3).
    static constexpr int kRenderStateCount = 0xa6;
    static constexpr int kStageStateCount = 0x20;
    static constexpr int kStageCount = 8;
    static constexpr int kTextureSlots = 8;

    struct Slot {
        std::uint32_t flags = 0; // +0
        std::uint32_t value = 0; // +4
    };
    struct TextureSlot {
        std::uint32_t flags = 0;          // +0
        xgfx::Texture* texture = nullptr; // +4
    };

    // MA 0x0003c0c0 RenderStateCache::RenderStateCache: empty vectors (the
    // eight stage vectors made by MA 0x0003bea0); becomes the singleton.
    RenderStateCache();
    // MA 0x0003beb0: clears the vectors and the singleton pointer.
    ~RenderStateCache();
    RenderStateCache(const RenderStateCache&) = delete;
    RenderStateCache& operator=(const RenderStateCache&) = delete;

    // MA 0x00034130 RenderStateCache::GetInstance: made (operator new 0xc0)
    // on first use.
    static RenderStateCache& instance();
    // OpenMA: the singleton when it exists (the original reads 0x367628).
    static RenderStateCache* current();
    // What mgD3DRenderer::Shutdown (MA 0x00034f20) does after GetInstance:
    // destroys the singleton (MA 0x0003beb0) and frees it.
    static void destroyInstance();

    // MA 0x0003bdd0 RenderStateCache::Reset(device): keeps the device, gives
    // the render states 0xa6 slots and each stage 0x20 (MA 0x0003bd10
    // reserves; the values already there stay), marks every slot dirty
    // (unlocked) and the eight texture slots too, clears +0xb8/+0xbc, then
    // unbinds the textures of stages 0-3, the stream (SetStreamSource(0,
    // null, 0x20)) and sets the vertex shader to FVF 0x12 (XYZ | NORMAL).
    void reset(xgfx::Device* device);

    // MA 0x0003bb70 RenderStateCache::SetTexture: stages 0-3 only; always
    // written, the slot's dirty flag cleared. Returns 0.
    int setTexture(std::uint32_t stage, xgfx::Texture* texture);
    // MA 0x0003bba0 RenderStateCache::SetTextureStageState. Returns 0.
    int setTextureStageState(std::uint32_t stage, std::uint32_t type, std::uint32_t value);
    // MA 0x0003bbf0 RenderStateCache::SetRenderState. Returns 0.
    int setRenderState(std::uint32_t state, std::uint32_t value);
    // MA 0x0003bc30 RenderStateCache::LockRenderState: sets or clears the
    // lock flag.
    void lockRenderState(std::uint32_t state, bool lock);

    // OpenMA: the slots (tests and diagnostics).
    const Slot& renderState(std::uint32_t state) const { return m_renderStates.at(state); }
    const Slot& stageState(std::uint32_t stage, std::uint32_t type) const {
        return m_stageStates.at(stage).at(type);
    }
    const TextureSlot& texture(std::uint32_t stage) const { return m_textures.at(stage); }
    xgfx::Device* device() const { return m_device; }
    // OpenMA: how many writes went through to the device (tests).
    std::uint64_t deviceWrites() const { return m_deviceWrites; }

private:
    xgfx::Device* m_device = nullptr;                         // +0x00
    std::int32_t m_renderStateCount = 0;                      // +0x04
    std::int32_t m_stageStateCount = 0;                       // +0x08
    std::vector<Slot> m_renderStates;                         // +0x0c
    std::array<std::vector<Slot>, kStageCount> m_stageStates; // +0x18, 0xc bytes each
    std::array<TextureSlot, kTextureSlots> m_textures;        // +0x78
    std::uint32_t m_unknownB8 = 0;                            // +0xb8 (only cleared)
    std::uint32_t m_unknownBC = 0;                            // +0xbc (only cleared)
    std::uint64_t m_deviceWrites = 0;                         // OpenMA
};

} // namespace ma::engine
