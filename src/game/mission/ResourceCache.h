#pragma once

// The game's resource cache (World +0x58, 0x28 bytes; unit G27): scene node
// trees and effects loaded once and cloned for every entity that shows them,
// and the modifier trees of the .mtb files, each loaded once into a library
// of its own and cloned into the level's library for every corporal that
// names it. Both caches are keyed by the file's content CRC (File::GetCrc).
//
// The original's two STLport hash maps become std::unordered_map: the order
// in which Clear destroys the cached trees is not observable.

#include <cstdint>
#include <memory>
#include <string_view>
#include <unordered_map>

namespace ma::engine {
class MoeEntity;
class MoeEntityLibrary;
class SceneNode;
} // namespace ma::engine

namespace ma::game {

class MAEntityLibrary;

class ResourceCache {
public:
    // MA 0x000fcef0 (the constructor: the two maps; the plan's index files it
    // under STL and in no unit, it is ported here with its class).
    ResourceCache();
    // MA 0x000fce50 (unnamed; the destructor): Clear, then the maps.
    ~ResourceCache();
    ResourceCache(const ResourceCache&) = delete;
    ResourceCache& operator=(const ResourceCache&) = delete;

    // MA 0x000fcb10 ResourceCache::Clear: every cached scene node tree
    // destroyed (SceneNode slot 4), both maps emptied. OpenMA: the cached .mtb
    // libraries are freed with their entities (the original drops the
    // pointers and leaks them).
    void clear();

    // --- scene nodes ---------------------------------------------------------------
    // MA 0x000fc7e0 ResourceCache::InstantiateNode(path): a clone of the
    // cached tree; without one, the scene manager loads the file (flags 1)
    // and the result is returned uncached. Null when the CRC is 0. OpenMA:
    // null without a scene manager that has its node factory.
    engine::SceneNode* instantiateNode(std::string_view path);
    // MA 0x000fced0 ResourceCache::PreloadNodeByPath: PreloadNode with the
    // path's CRC (a CRC of 0 is not checked).
    bool preloadNodeByPath(std::string_view path);
    // MA 0x000fcb90 ResourceCache::PreloadNode(path, crc, cache): true when
    // cached; otherwise the scene manager loads the file (flags 0) and the
    // node is cached under `crc`.
    static bool preloadNode(std::string_view path, std::uint32_t crc, ResourceCache& cache);
    // MA 0x000fc630 ResourceCache::FindAndClone(cache, crc): a clone (slot 7,
    // CloneTree) of the cached tree, null when there is none.
    engine::SceneNode* findAndClone(std::uint32_t crc) const;

    // --- effects ----------------------------------------------------------------------
    // MA 0x000fc680 ResourceCache::InstantiateEffect(path): a clone of the
    // cached effect; without one a new mgFX scene node loads the file and is
    // returned uncached (deleted when the load fails). Null when the CRC is 0.
    engine::SceneNode* instantiateEffect(std::string_view path);
    // MA 0x000fcc10 ResourceCache::PreloadEffect(path): true when cached;
    // otherwise a new mgFX scene node loads the file and is cached. False
    // when the CRC is 0 or the load fails.
    bool preloadEffect(std::string_view path);

    // --- modifier trees (.mtb) --------------------------------------------------------
    // MA 0x000fd190 ResourceCache::LoadMTB(path): true when cached; otherwise
    // a new MAEntityLibrary receives the flattened tree (LoadAndFlatten, no
    // content cache) as its root and is cached. False when the CRC is 0 or
    // the file does not load.
    bool loadMtb(std::string_view path);
    // MA 0x000fd290 ResourceCache::InstantiateMTB(path, library): a clone of
    // the cached tree into `library` (MoeEntityLibrary::CloneTree); without
    // one, the file is loaded and flattened straight into `library` (content
    // cache on) and not cached. Null when the CRC is 0.
    engine::MoeEntity* instantiateMtb(std::string_view path, engine::MoeEntityLibrary* library);

    // MA 0x000fc9b0 ResourceCache::LoadFile(path, contentCache, library): the
    // library's template library becomes the World's global one and the
    // file's entity stream is loaded into it (MoeEntityLibrary::Load);
    // returns the root.
    static engine::MoeEntity* loadFile(std::string_view path, bool contentCache,
                                       engine::MoeEntityLibrary* library);
    // MA 0x000fd0e0 ResourceCache::LoadAndFlatten(path, contentCache,
    // library): the tree loaded and preloaded (PreActivate on each entity,
    // MA 0x000fc5e0), then a new MoeEntityReference receives one MoeSubObject
    // per node name with the modifiers bound to that name (FlattenCallback);
    // the loaded tree is destroyed and the reference returned.
    static engine::MoeEntity* loadAndFlatten(std::string_view path, bool contentCache,
                                             engine::MoeEntityLibrary* library);
    // MA 0x000fcf60 ResourceCache::FindOrCreateSubObject(reference, name):
    // the first MoeSubObject below the reference (pre-order) whose name
    // equals `name` without case; else a new one in the reference's library,
    // with a new UID, appended to the reference, its description and name
    // `name`. Null without a reference.
    static engine::MoeEntity* findOrCreateSubObject(engine::MoeEntity* reference, std::string_view name);

    std::size_t cachedNodeCount() const { return m_nodes.size(); }
    std::size_t cachedMtbCount() const { return m_mtbs.size(); }

private:
    // MA 0x000fca50 (unnamed): the node map's operator[] (STLport's
    // hash_map::operator[], here the std::unordered_map's).
    std::unordered_map<std::uint32_t, engine::SceneNode*> m_nodes;              // +0x00
    std::unordered_map<std::uint32_t, std::unique_ptr<MAEntityLibrary>> m_mtbs; // +0x14
};

} // namespace ma::game
