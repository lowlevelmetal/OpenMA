#include "engine/render/D3DLightMgr.h"

#include "engine/core/Memory.h"
#include "engine/render/materials/D3DLight.h"

namespace ma::engine {

namespace {
mem::Heap* g_lightHeap = nullptr; // 0x36763c
}

mem::Heap* lightHeap() {
    mem::createHeapOnce(g_lightHeap, 0x7fffffff, "GraphRend\\D3DLightMgr");
    return g_lightHeap;
}

// MA 0x00036130 D3DLightMgr::D3DLightMgr
D3DLightMgr::D3DLightMgr(xgfx::Device* device) : m_device(device) {
    lightHeap();
    for (std::int32_t index = 0; index < kLightIndices; ++index)
        m_freeIndices.push_back(index);
}

// MA 0x00035c80
D3DLightMgr::~D3DLightMgr() {
    if (!m_lights.empty())
        deleteAll();
}

// MA 0x00035dc0 D3DLightMgr::AllocIndex (MA 0x000b3990 is the deque's
// pop_back)
bool D3DLightMgr::allocIndex(std::int32_t* out) {
    if (m_freeIndices.empty())
        return false;
    *out = m_freeIndices.back();
    m_freeIndices.pop_back();
    return true;
}

// MA 0x00035d00 (the light comes from the "GraphRend\D3DLightMgr" heap)
bool D3DLightMgr::createAmbientLight(D3DLight** out) {
    D3DLight* light = new mgD3DAmbientLight(m_device); // MA 0x0003d7c0
    *out = light;
    m_lights.push_back(light);
    return true;
}

// MA 0x00035e20
bool D3DLightMgr::createDirectionalLight(D3DLight** out) {
    std::int32_t index = 0;
    if (!allocIndex(&index))
        return false;
    D3DLight* light = new mgD3DDirectionalLight(m_device, index); // MA 0x0003dab0
    *out = light;
    m_lights.push_back(light);
    return true;
}

// MA 0x00035ee0
bool D3DLightMgr::createPointLight(D3DLight** out) {
    std::int32_t index = 0;
    if (!allocIndex(&index))
        return false;
    D3DLight* light = new mgD3DPointLight(m_device, index); // MA 0x0003dd70
    *out = light;
    m_lights.push_back(light);
    return true;
}

// MA 0x00035fa0
bool D3DLightMgr::createSpotLight(D3DLight** out) {
    std::int32_t index = 0;
    if (!allocIndex(&index))
        return false;
    D3DLight* light = new mgD3DSpotLight(m_device, index); // MA 0x0003e110
    *out = light;
    m_lights.push_back(light);
    return true;
}

// MA 0x00035d90
bool D3DLightMgr::addLight(D3DLight* light) {
    m_lights.push_back(light);
    return true;
}

// MA 0x00036060 D3DLightMgr::FreeLight (MA 0x00182400 is the deque's
// push_back)
bool D3DLightMgr::freeLight(D3DLight* light) {
    auto it = m_lights.begin();
    for (; it != m_lights.end(); ++it) {
        if (*it == light)
            break;
    }
    if (it == m_lights.end())
        return false;
    m_lights.erase(it);
    const std::int32_t type = light->type(); // slot 1
    if (type == 2)
        m_freeIndices.push_back(static_cast<mgD3DDirectionalLight*>(light)->index()); // MA 0x0003d900
    else if (type == 3)
        m_freeIndices.push_back(static_cast<mgD3DPointLight*>(light)->index()); // MA 0x0002fbc0
    else if (type == 4)
        m_freeIndices.push_back(static_cast<mgD3DSpotLight*>(light)->index()); // MA 0x0003df10
    delete light;                                                              // slot 0
    return true;
}

// MA 0x00035a80
bool D3DLightMgr::deleteAll() {
    for (D3DLight* light : m_lights) {
        delete light; // slot 0 (null skipped)
    }
    m_lights.clear();
    return true;
}

D3DLight* D3DLightMgr::findEnabled(std::int32_t type) const {
    for (D3DLight* light : m_lights) {
        if (light->type() == type && light->isEnabled()) // slots 1, 3
            return light;
    }
    return nullptr;
}

// MA 0x00035a00
D3DLight* D3DLightMgr::findEnabledDirectional() const {
    return findEnabled(2);
}

// MA 0x00035a40
D3DLight* D3DLightMgr::findEnabledAmbient() const {
    return findEnabled(1);
}

} // namespace ma::engine
