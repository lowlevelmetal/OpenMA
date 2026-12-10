#pragma once

// Shared set-up of unit G34's tests: the process registry with every unit's
// factories, a property bag helper and a material that records the render
// states it is given.

#include "engine/bootstrap/Registry.h"
#include "engine/render/MaterialRenderState.h"
#include "engine/render/mgMaterialBase.h"
#include "game/bootstrap/RegisterAll.h"
#include "moe/PropertyBag.h"

#include <vector>

namespace ma::game::test {

// The process registry with every unit's factories, once.
inline void registerUnits() {
    static const bool registered = [] {
        registerAll(engine::registry());
        return true;
    }();
    (void)registered;
}

// A material that keeps its render state and records what it was given.
struct RecordingMaterial : engine::mgMaterialBase {
    engine::MaterialRenderState state;
    std::vector<engine::MaterialRenderState> set;
    std::vector<engine::MaterialTextureBinding> textures;
    int released = 0;

    std::int32_t type() const override { return 1; }
    bool clone(mgMaterialBase** out) override {
        *out = nullptr;
        return false;
    }
    bool copyFrom(const mgMaterialBase&) override { return false; }
    bool setRenderState(const engine::MaterialRenderState& s) override {
        state = s;
        set.push_back(s);
        return true;
    }
    const engine::MaterialRenderState* renderState() const override { return &state; }
    bool setDiffuse(const std::uint8_t*) override { return true; }
    bool setSelfIllumination(const std::uint8_t*) override { return true; }
    bool setSpecular(float, float, const std::uint8_t*) override { return true; }
    void diffuse(std::uint8_t*) const override {}
    std::int32_t textureCount() const override { return 0; }
    bool texture(std::int32_t, engine::mgTexture** out) override {
        *out = nullptr;
        return false;
    }
    int refCount() const override { return 1; }
    void addRef() override {}
    int release() override { return ++released; }
    // Slot 15: the BASE material's block is the texture binding.
    bool setParams(const void* params) override {
        textures.push_back(*static_cast<const engine::MaterialTextureBinding*>(params));
        return true;
    }
};

} // namespace ma::game::test
