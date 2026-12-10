#include "engine/render/materials/MaterialManager.h"

#include "engine/core/FrameHashTable.h"
#include "engine/render/materials/AnimatedMaterial.h"
#include "engine/render/materials/BaseMaterial.h"
#include "engine/render/materials/BumpMaterial.h"
#include "engine/render/materials/DetailBlendedMaterial.h"
#include "engine/render/materials/DetailMaterial.h"
#include "engine/render/materials/EnvMaterial.h"
#include "engine/render/materials/InternalMaterial.h"
#include "engine/render/materials/SolidMaterial.h"
#include "engine/render/materials/mgMaterial.h"
#include "fmt/IniFile.h"
#include "vfs/FileManager.h"
#include "vfs/Path.h"
#include "vfs/StreamIO.h"
#include "xgfx/Device.h"

#include <string>
#include <vector>

namespace ma::engine {

// MA 0x0003ac30 MaterialManager::MaterialManager (the root's constructor MA
// 0x001ff5d0)
MaterialManager::MaterialManager(xgfx::Device* device) : m_device(device) {}

// MA 0x0003ac90 (the root's destructor MA 0x001ff5e0)
MaterialManager::~MaterialManager() {
    if (m_device != nullptr) {
        for (std::uint32_t stage = 0; stage < 4; ++stage)
            m_device->SetTexture(stage, nullptr);
    }
    if (!m_materials.empty())
        deleteAll();
    m_materials.clear();
}

// MA 0x0003ad50
void MaterialManager::link(CachedResource* material) {
    m_materials.push_back(material);
}

// MA 0x0003abc0
bool MaterialManager::deleteAll() {
    // Deleting a material removes it from the list (slot 3).
    while (!m_materials.empty())
        delete m_materials.front();
    return true;
}

// MA 0x0003abf0
bool MaterialManager::forget(CachedResource* resource) {
    ResourceCache::forget(resource); // MA 0x001ff630
    // The original unlinks the node the material keeps at +0x94.
    for (auto it = m_materials.begin(); it != m_materials.end(); ++it) {
        if (*it == resource) {
            m_materials.erase(it);
            break;
        }
    }
    return true;
}

// MA 0x00212410
CachedResource* MaterialManager::createResource(const char* path, std::int32_t a2) {
    (void)path;
    (void)a2;
    return nullptr;
}

// MA 0x0003a5b0 MaterialManager::Find
bool MaterialManager::find(const char* name, mgMaterialBase** out) {
    FrameHashTable::get();
    bool cached = false;
    CachedResource* resource = findOrLoad(name, &cached, 0); // slot 2
    if (resource != nullptr)
        *out = static_cast<mgMaterial*>(resource);
    FrameHashTable::get();
    return resource != nullptr;
}

// MA 0x0003a5f0 MaterialFactory::CreateByType (each class's block from
// MaterialHeap::Alloc, MA 0x0003a550)
bool MaterialManager::createByType(std::int32_t type, mgMaterialBase** out) {
    *out = nullptr;
    mgMaterial* material = nullptr;
    switch (type) {
    case 0:
        material = new SolidMaterial(this);
        break;
    case 1:
        material = new BaseMaterial(this);
        break;
    case 2:
        material = new DetailMaterial(this);
        break;
    case 3:
        material = new DetailBlendedMaterial(this);
        break;
    case 4:
        material = new BumpMaterial(this);
        break;
    case 5:
        material = new EnvMaterial(this);
        break;
    case 6:
        material = new AnimatedMaterial(this);
        break;
    case 7:
        material = new InternalMaterial(this);
        break;
    default:
        return false;
    }
    *out = material;
    material->addRef(); // slot 13
    return true;
}

// MA 0x0003a7f0 MaterialFactory::CreateFromIni
mgMaterial* MaterialManager::createFromIni(fmt::IniFile& ini) {
    std::string type;
    if (!ini.findSection("[material]") || ini.scan("type", " %s", &type) == 0)
        return nullptr;
    if (type == "BASE")
        return new BaseMaterial(this);
    if (type == "SOLID")
        return new SolidMaterial(this);
    if (type == "DETAIL")
        return new DetailMaterial(this);
    if (type == "DETAIL_BLENDED")
        return new DetailBlendedMaterial(this);
    if (type == "BUMP")
        return new BumpMaterial(this);
    if (type == "ENV")
        return new EnvMaterial(this);
    if (type == "ANIMATED")
        return new AnimatedMaterial(this);
    return nullptr;
}

// MA 0x0003aa70 MaterialManager::LoadMaterialFile
CachedResource* MaterialManager::load(const char* path, std::int32_t a2) {
    (void)a2;
    const std::string_view name = path != nullptr ? path : "";
    vfs::FileManager* files = fileManager();
    FrameHashTable::get();
    vfs::StreamIO stream;
    const bool opened = stream.open(files, name, vfs::StreamIO::kRead | vfs::StreamIO::kWholeFile);
    FrameHashTable::get();
    if (!opened)
        return nullptr;
    std::string folder;
    if (auto parts = vfs::path::split(name))
        folder = std::move(parts->dir);
    vfs::CurrentDirectory* cwd = files != nullptr ? &files->currentDirectory() : nullptr;
    if (cwd != nullptr)
        cwd->push(folder);
    mgMaterial* material = nullptr;
    FrameHashTable::get();
    fmt::IniFile ini;
    // MA 0x001ff000 IniFile::Parse(StreamIO): the whole stream (it cannot
    // fail).
    std::vector<std::byte> bytes(stream.size());
    if (!bytes.empty())
        stream.read(bytes);
    ini.parse(bytes);
    FrameHashTable::get();
    material = createFromIni(ini);
    if (material != nullptr && !material->load(ini)) {
        delete material; // slot 0
        material = nullptr;
    }
    if (cwd != nullptr)
        cwd->pop();
    return material;
}

} // namespace ma::engine
