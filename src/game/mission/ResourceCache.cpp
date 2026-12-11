#include "game/mission/ResourceCache.h"

#include "core/StringUtil.h"
#include "engine/core/FrameHashTable.h"
#include "engine/core/ResourceCache.h"
#include "engine/fx/FxSceneNode.h"
#include "engine/moe/MoeEntity.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/physics/MoeSubObject.h"
#include "engine/scene/SceneMgr.h"
#include "engine/scene/SceneNode.h"
#include "game/world/Game.h"
#include "game/world/GameClassIds.h"
#include "game/world/MAEntityLibrary.h"
#include "game/world/World.h"

#include <cstdio>
#include <string>

namespace ma::game {

using engine::MoeEntity;
using engine::MoeEntityLibrary;
using engine::SceneNode;

namespace {

// The cached tree under `crc`, null when there is none.
template <class Map>
auto findCached(const Map& map, std::uint32_t crc) -> typename Map::mapped_type const* {
    const auto it = map.find(crc);
    return it == map.end() ? nullptr : &it->second;
}

// MA 0x0020ea10 mgFX::SceneNode::SceneNode (0x1a0 bytes from the
// "mgFX\SceneNode" heap) with the World's renderer (+0x28, MA 0x000c6eb0),
// scene (+0x14, MA 0x0002fba0) and effects manager (+0x1c, MA 0x0002fbd0),
// as InstantiateEffect and PreloadEffect make it.
engine::mgfx::SceneNode* newEffectNode() {
    const World& world = World::get();
    return new engine::mgfx::SceneNode(world.renderer(), world.sceneMgr(), world.fxManager());
}

// MA 0x000fc5e0 (named maybe_ResourceCache::PreloadCallback): PreActivate
// (slot 11) on the entity; the walk always goes on.
bool preloadCallback(MoeEntity& entity) {
    entity.preActivate();
    return true;
}

// MA 0x000fc5f0 ResourceCache::FindSubObjectCallback(entity, name): a
// MoeSubObject named `name` (no case) is the find (0x00388aa0) and stops the
// walk.
bool findSubObjectCallback(MoeEntity& entity, std::string_view name, MoeEntity*& found) {
    if (!entity.isExactly(class_ids::MoeSubObject()))
        return true;
    if (!str::iequals(name, static_cast<engine::MoeSubObject&>(entity).name()))
        return true;
    found = &entity;
    return false;
}

// MA 0x000fd080 ResourceCache::FlattenCallback(entity, reference): a
// modifier moves (appended) under the reference's sub-object named after its
// parent, the MoeSubObject it sat under. OpenMA: a modifier whose parent is
// no MoeSubObject stays where it is (the original reads the parent's +0x74
// as the name whatever the parent is; the shipped .mtb files have no such
// modifier, see the G27 parity record).
bool flattenCallback(MoeEntity& entity, MoeEntity* reference) {
    if (!entity.isKindOf(class_ids::MoeEntityModifier()))
        return true;
    MoeEntity* parent = entity.parent();
    if (parent == nullptr || !parent->isExactly(class_ids::MoeSubObject()))
        return true;
    const std::string name = static_cast<engine::MoeSubObject*>(parent)->name();
    MoeEntity* subObject = ResourceCache::findOrCreateSubObject(reference, name);
    entity.unlink();
    entity.attachTo(subObject, true);
    return true;
}

// The World's scene manager for a node load (World +0x14). OpenMA: none
// without a scene manager, or one whose Init has not made its node factory
// (it cannot while the animation manager, unit E10, is pending); the
// original's always has one by the time entities load.
engine::SceneMgr* sceneForLoads() {
    engine::SceneMgr* scene = World::get().sceneMgr();
    return scene != nullptr && scene->factory() != nullptr ? scene : nullptr;
}

// FrameHashTable::Get around the loads while the activation pass runs (a
// profiler's table; nothing is recorded).
void frameHashIfActivating() {
    if (game_state::activating()) // 0x00387aed
        engine::FrameHashTable::get();
}

} // namespace

// MA 0x000fcef0
ResourceCache::ResourceCache() = default;

// MA 0x000fce50
ResourceCache::~ResourceCache() {
    clear();
}

// MA 0x000fcb10 ResourceCache::Clear
void ResourceCache::clear() {
    for (auto& [crc, node] : m_nodes) {
        if (node != nullptr)
            node->destroyTree(); // slot 4
    }
    m_nodes.clear();
    m_mtbs.clear();
}

// MA 0x000fc630 ResourceCache::FindAndClone
SceneNode* ResourceCache::findAndClone(std::uint32_t crc) const {
    SceneNode* const* node = findCached(m_nodes, crc);
    if (node == nullptr)
        return nullptr;
    return (*node)->cloneTree(); // slot 7
}

// MA 0x000fc7e0 ResourceCache::InstantiateNode
SceneNode* ResourceCache::instantiateNode(std::string_view path) {
    const std::uint32_t crc = engine::fileContentCrc(World::defaultFileManager(), path); // MA 0x00026640
    if (crc == 0)
        return nullptr;
    SceneNode* node = findAndClone(crc);
    if (node != nullptr)
        return node;
    engine::SceneMgr* scene = sceneForLoads();
    if (scene == nullptr)
        return nullptr;
    scene->loadNodeFile(path, &node, 1);
    return node;
}

// MA 0x000fced0 ResourceCache::PreloadNodeByPath
bool ResourceCache::preloadNodeByPath(std::string_view path) {
    return preloadNode(path, engine::fileContentCrc(World::defaultFileManager(), path), *this);
}

// MA 0x000fcb90 ResourceCache::PreloadNode
bool ResourceCache::preloadNode(std::string_view path, std::uint32_t crc, ResourceCache& cache) {
    if (findCached(cache.m_nodes, crc) != nullptr)
        return true;
    engine::SceneMgr* scene = sceneForLoads();
    SceneNode* node = nullptr;
    if (scene == nullptr || !scene->loadNodeFile(path, &node, 0))
        return false;
    cache.m_nodes[crc] = node; // MA 0x000fca50
    return true;
}

// MA 0x000fc680 ResourceCache::InstantiateEffect
SceneNode* ResourceCache::instantiateEffect(std::string_view path) {
    const std::uint32_t crc = engine::fileContentCrc(World::defaultFileManager(), path);
    if (crc == 0)
        return nullptr;
    if (SceneNode* clone = findAndClone(crc))
        return clone;
    engine::mgfx::SceneNode* node = newEffectNode();
    if (node->loadEffect(std::string(path).c_str(), false)) // MA 0x0020e660
        return node;
    delete node; // slot 0, the deleting destructor
    return nullptr;
}

// MA 0x000fcc10 ResourceCache::PreloadEffect
bool ResourceCache::preloadEffect(std::string_view path) {
    const std::uint32_t crc = engine::fileContentCrc(World::defaultFileManager(), path);
    if (crc == 0)
        return false;
    if (findCached(m_nodes, crc) != nullptr)
        return true;
    engine::mgfx::SceneNode* node = newEffectNode();
    if (!node->loadEffect(std::string(path).c_str(), false)) { // MA 0x0020e660
        delete node;
        return false;
    }
    m_nodes[crc] = node; // MA 0x000fca50
    return true;
}

// MA 0x000fd190 ResourceCache::LoadMTB
bool ResourceCache::loadMtb(std::string_view path) {
    const std::uint32_t crc = engine::fileContentCrc(World::defaultFileManager(), path);
    if (crc == 0)
        return false;
    if (findCached(m_mtbs, crc) != nullptr)
        return true;
    auto library = std::make_unique<MAEntityLibrary>(); // operator new 0x74, MA 0x001818d0
    MoeEntity* root = loadAndFlatten(path, false, library.get());
    if (root == nullptr)
        return false;       // the library destroyed (slot 3)
    library->setRoot(root); // MA 0x00071650
    m_mtbs[crc] = std::move(library);
    return true;
}

// MA 0x000fd290 ResourceCache::InstantiateMTB
MoeEntity* ResourceCache::instantiateMtb(std::string_view path, MoeEntityLibrary* library) {
    const std::uint32_t crc = engine::fileContentCrc(World::defaultFileManager(), path);
    if (crc == 0)
        return nullptr;
    if (const auto* cached = findCached(m_mtbs, crc)) {
        MoeEntity* root = (*cached)->root(); // MA 0x00071640
        if (root == nullptr || library == nullptr)
            return nullptr;                        // OpenMA: the original clones a null root
        return library->cloneTree(*root, nullptr); // MA 0x0006cd10
    }
    return loadAndFlatten(path, true, library);
}

// MA 0x000fc9b0 ResourceCache::LoadFile
MoeEntity* ResourceCache::loadFile(std::string_view path, bool contentCache, MoeEntityLibrary* library) {
    library->setTemplateLibrary(World::get().globalLibrary()); // World +4
    frameHashIfActivating();
    MoeEntity* root = library->load(World::defaultFileManager(), path, contentCache); // MA 0x0006bbf0
    frameHashIfActivating();
    return root;
}

// MA 0x000fd0e0 ResourceCache::LoadAndFlatten
MoeEntity* ResourceCache::loadAndFlatten(std::string_view path, bool contentCache,
                                         MoeEntityLibrary* library) {
    frameHashIfActivating();
    MoeEntity* root = loadFile(path, contentCache, library);
    frameHashIfActivating();
    if (root == nullptr)
        return nullptr;
    engine::traversePreOrder(*root, preloadCallback);
    engine::FrameHashTable::get();
    MoeEntity* reference = library->createEntity(class_ids::MoeEntityReference()); // MA 0x0006c790
    reference->setUid(library->allocateUid());
    library->registerUid(*reference);
    engine::traversePreOrder(*root, [reference](MoeEntity& e) { return flattenCallback(e, reference); });
    library->destroyEntityTree(*root);
    engine::FrameHashTable::get();
    return reference;
}

// MA 0x000fcf60 ResourceCache::FindOrCreateSubObject
MoeEntity* ResourceCache::findOrCreateSubObject(MoeEntity* reference, std::string_view name) {
    if (reference == nullptr)
        return nullptr;
    MoeEntity* found = nullptr; // 0x00388aa0
    engine::traversePreOrder(*reference,
                             [name, &found](MoeEntity& e) { return findSubObjectCallback(e, name, found); });
    if (found != nullptr)
        return found;
    MoeEntity* subObject = reference->library()->createEntity(class_ids::MoeSubObject());
    subObject->setUid(subObject->library()->allocateUid());
    subObject->attachTo(reference, true);
    subObject->library()->registerUid(*subObject);
    subObject->setDescription(std::string(name));
    if (subObject->isExactly(class_ids::MoeSubObject())) // OpenMA: a stand-in has no name
        static_cast<engine::MoeSubObject*>(subObject)->setName(std::string(name));
    return subObject;
}

} // namespace ma::game
