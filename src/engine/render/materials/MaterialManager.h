#pragma once

// The material manager (vtable 0x2ea2c0, 5 slots, 0xc bytes; render map 7,
// vtables map 7.5): the renderer's resource cache of materials (mgD3DRenderer
// +0x24). It makes materials by type (MaterialFactory::CreateByType) or from
// a .mat file (MaterialManager::LoadMaterialFile, MaterialFactory::
// CreateFromIni), finds them by name through the content cache (a file with
// the same content gives the same material, unless it is unique), and keeps
// every material it made in a list so that it can delete those left at its
// end.

#include "engine/core/ResourceCache.h"

#include <cstdint>
#include <list>

namespace ma::fmt {
class IniFile;
}

namespace ma::xgfx {
class Device;
}

namespace ma::engine {

class mgMaterial;
class mgMaterialBase;

class MaterialManager : public ResourceCache {
public:
    // MA 0x0003ac30 MaterialManager::MaterialManager(device): an empty list.
    explicit MaterialManager(xgfx::Device* device);
    // slot 0 MA 0x0003ad30 (deleting), MA 0x0003ac90: the device's textures
    // of stages 0-3 unset, every material still in the list deleted.
    ~MaterialManager() override;

    // slot 1 MA 0x0003aa70 MaterialManager::LoadMaterialFile: the file opened
    // (flags 9), its folder made current while CreateFromIni and the
    // material's Load read it; a material that does not load is deleted.
    // Null when the file does not open or nothing loads.
    CachedResource* load(const char* path, std::int32_t a2) override;
    // slot 3 MA 0x0003abf0: the root's Remove, then the material leaves the
    // list. Returns true.
    bool forget(CachedResource* resource) override;
    // slot 4 MA 0x00212410 (mgFX::ReturnZero): nothing; the manager loads in
    // slot 1 instead.
    CachedResource* createResource(const char* path, std::int32_t a2) override;

    // MA 0x0003a5b0 MaterialManager::Find: the material of the file, through
    // the content cache, with a new reference.
    bool find(const char* name, mgMaterialBase** out);
    // MA 0x0003a5f0 MaterialFactory::CreateByType: a new material of the type
    // (0-7) with one reference; false (and null) for another type.
    bool createByType(std::int32_t type, mgMaterialBase** out);
    // MA 0x0003a7f0 MaterialFactory::CreateFromIni: [material] type " %s"
    // compared exactly with BASE, SOLID, DETAIL, DETAIL_BLENDED, BUMP, ENV,
    // ANIMATED (in that order); a new material without a reference, or null.
    mgMaterial* createFromIni(fmt::IniFile& ini);
    // MA 0x0003abc0: every material in the list deleted. Returns true.
    bool deleteAll();
    // MA 0x0003ad50 (an STLport list push_back the map names
    // _STL::template_fn_3ad50): a new material joins the list.
    void link(CachedResource* material);

    xgfx::Device* device() const { return m_device; }
    std::size_t materialCount() const { return m_materials.size(); }

private:
    xgfx::Device* m_device = nullptr; // +0x04
    // +0x08: the materials (the original's nodes hold the material; each
    // material keeps its node at +0x94).
    std::list<CachedResource*> m_materials;
};

} // namespace ma::engine
