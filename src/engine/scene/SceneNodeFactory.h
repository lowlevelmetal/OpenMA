#pragma once

// The scene manager's node factory (0xc bytes, constructor MA 0x00050240):
// the node classes by type name, and the .node loader
// (local/re/maps/scene.md 3; docs/formats/scene-node.md).
//
// A .node file is an engine INI file ([fileinfo] file_version 2 or more),
// one section per node, depth first; a <name>.bv beside it gives the nodes'
// bounding volumes. LoadNodeFile opens both, makes the first section's node
// by its type and loads it, which loads its children (from `child` files or
// the next sections) in turn.

#include "engine/scene/SceneTypes.h"

#include <cstdint>
#include <string_view>

namespace ma::fmt {
class IniFile;
}
namespace ma::vfs {
class FileManager;
}

namespace ma::engine {

class Object3D;
class SceneNode;

class SceneNodeFactory {
public:
    // MA 0x00050240 SceneNodeFactory::SceneNodeFactory
    SceneNodeFactory(mgD3DRenderer* renderer, AnimationMgr* animationMgr);

    // OpenMA: the file manager the loader opens files with (the original's
    // FileManager singleton).
    void setFileManager(vfs::FileManager* files) { m_files = files; }
    vfs::FileManager* fileManager() const { return m_files; }

    // MA 0x00050260 SceneNodeFactory::CreateObject3D: an Object3D, with
    // `mesh` added when given.
    bool createObject3D(SceneNode** out, void* mesh);
    // MA 0x00050340 SceneNodeFactory::CreateCamera
    bool createCamera(SceneNode** out);
    // MA 0x000503f0, 0x000504a0, 0x00050550, 0x00050600: a light node of
    // each kind, its light made (LightNode slot 49).
    void createDirectionalLight(SceneNode** out);
    void createPointLight(SceneNode** out);
    void createSpotLight(SceneNode** out);
    void createFakeLight(SceneNode** out);
    // MA 0x000506b0 SceneNodeFactory::CreateByTypeName: moves to the next
    // section and makes the node its `type` names (3DOBJECT when missing;
    // LIGHT by its `light_type`); nullptr for an unknown type.
    SceneNode* createByTypeName(fmt::IniFile& ini, float version);
    // MA 0x00050a80 SceneNodeFactory::CreateAndLoad: createByTypeName, then
    // the node's Load; a node that does not load is destroyed.
    bool createAndLoad(fmt::IniFile& ini, float version, fmt::IniFile* bv, SceneNode** out);
    // MA 0x00050ae0 SceneNodeFactory::LoadNodeFile: the file's folder is the
    // current directory while it loads (child files are relative to it).
    bool loadNodeFile(std::string_view path, SceneNode** out);
    // MA 0x00050da0 SceneNodeFactory::LoadNodeFileWithFlags: flag 1 opens
    // the files through the content cache (StreamIO flag 0x80).
    bool loadNodeFileWithFlags(std::string_view path, SceneNode** out, std::uint32_t flags);

    mgD3DRenderer* renderer() const { return m_renderer; }
    AnimationMgr* animationMgr() const { return m_animationMgr; }
    std::uint32_t fileFlags() const { return m_fileFlags; }

private:
    // OpenMA: a new Object3D with the file manager given.
    Object3D* newObject3D();

    mgD3DRenderer* m_renderer = nullptr;    // +0x0
    AnimationMgr* m_animationMgr = nullptr; // +0x4
    std::uint32_t m_fileFlags = 0;          // +0x8
    vfs::FileManager* m_files = nullptr;    // OpenMA
};

} // namespace ma::engine
