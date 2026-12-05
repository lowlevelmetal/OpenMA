#pragma once

// The renderer's light manager (0x30 bytes at mgD3DRenderer +0x20; MA
// 0x00035a00-0x00036130): the lights the renderer made (unit E05's classes)
// and the 64 Direct3D light indices, handed out last-freed first.
//
// Light types (each light's slot +0x04): 1 the ambient light (no index), 2
// directional, 3 point, 4 spot.

#include <cstdint>
#include <list>
#include <vector>

namespace ma::xgfx {
class Device;
}

namespace ma::engine {

class D3DLight;

namespace mem {
struct Heap;
}

// The "GraphRend\D3DLightMgr" heap (0x36763c) the lights are charged to.
mem::Heap* lightHeap();

class D3DLightMgr {
public:
    static constexpr std::int32_t kLightIndices = 0x40;

    // MA 0x00036130 D3DLightMgr::D3DLightMgr(device): the indices 0..63 in
    // that order (MA 0x00035b60 and 0x00035ae0 make the deque; MA 0x00035c42
    // is the catch block of 0x00035b60 that frees its nodes and rethrows,
    // which std::vector needs no counterpart of).
    explicit D3DLightMgr(xgfx::Device* device);
    // MA 0x00035c80: deleteAll when there are lights, then the deque (MA
    // 0x00035c70) and the list.
    ~D3DLightMgr();
    D3DLightMgr(const D3DLightMgr&) = delete;
    D3DLightMgr& operator=(const D3DLightMgr&) = delete;

    // MA 0x00035dc0 D3DLightMgr::AllocIndex: the last free index; false when
    // none is left.
    bool allocIndex(std::int32_t* out);
    // MA 0x00035d00 (renderer slot 38): an ambient light (no index).
    bool createAmbientLight(D3DLight** out);
    // MA 0x00035e20, 0x00035ee0, 0x00035fa0 (renderer slots 39-41): a
    // directional, point or spot light with a free index; false when none
    // is left.
    bool createDirectionalLight(D3DLight** out);
    bool createPointLight(D3DLight** out);
    bool createSpotLight(D3DLight** out);
    // MA 0x00035d90 (renderer slot 42; an /OPT:ICF body shared with
    // Subject::Attach and the other list owners): the light appended.
    bool addLight(D3DLight* light);
    // MA 0x00036060 D3DLightMgr::FreeLight (renderer slot 43): the light
    // taken off the list, its index (directional, point, spot) given back,
    // the light deleted; false when it is not in the list.
    bool freeLight(D3DLight* light);
    // MA 0x00035a80: every light deleted, the list emptied (the indices stay
    // taken). Returns true.
    bool deleteAll();
    // MA 0x00035a00 and MA 0x00035a40: the first enabled light of type 2
    // (directional) or 1 (ambient) in the list; null if none (BumpMaterial's
    // light, MA 0x00043ee0).
    D3DLight* findEnabledDirectional() const;
    D3DLight* findEnabledAmbient() const;

    const std::list<D3DLight*>& lights() const { return m_lights; }
    std::size_t freeIndices() const { return m_freeIndices.size(); }

private:
    D3DLight* findEnabled(std::int32_t type) const;

    xgfx::Device* m_device = nullptr;        // +0x00
    std::list<D3DLight*> m_lights;           // +0x04
    std::vector<std::int32_t> m_freeIndices; // +0x08 (an STLport deque used at its back only)
};

} // namespace ma::engine
