#include "engine/scene/SceneNodeFactory.h"

#include "core/StringUtil.h"
#include "engine/core/FrameHashTable.h"
#include "engine/scene/AnimNode.h"
#include "engine/scene/CameraNode.h"
#include "engine/scene/E07Pending.h"
#include "engine/scene/FacingNode.h"
#include "engine/scene/LightNode.h"
#include "engine/scene/Object3D.h"
#include "engine/scene/SceneNode.h"
#include "engine/scene/SwitchNode.h"
#include "fmt/IniFile.h"
#include "vfs/FileManager.h"
#include "vfs/Path.h"
#include "vfs/StreamIO.h"

#include <cstddef>
#include <string>
#include <vector>

namespace ma::engine {

namespace {

// MA 0x001ff000 IniFile::Parse(StreamIO): the whole stream (GetSize, then
// one Read whose result is not checked), split into lines.
void parseStream(fmt::IniFile& ini, vfs::StreamIO& stream) {
    std::vector<std::byte> bytes(stream.size());
    if (!bytes.empty())
        stream.read(bytes);
    ini.parse(bytes);
}

// A light node with its renderer light made (LightNode slot 49), as each of
// the factory's light functions does after the constructor.
SceneNode* lightWithLight(LightNode* node) {
    node->createLight();
    return node;
}

} // namespace

// MA 0x00050240 SceneNodeFactory::SceneNodeFactory
SceneNodeFactory::SceneNodeFactory(mgD3DRenderer* renderer, AnimationMgr* animationMgr)
    : m_renderer(renderer), m_animationMgr(animationMgr) {}

// An Object3D (MA 0x00054eb0 in a 0x180-byte "SceneMgr\SceneNode" block).
// OpenMA: it gets the file manager its LoadMeshes looks for the shadow
// meshes with.
Object3D* SceneNodeFactory::newObject3D() {
    auto* object = new Object3D(m_renderer);
    object->setFileManager(m_files);
    return object;
}

// MA 0x00050260 SceneNodeFactory::CreateObject3D
bool SceneNodeFactory::createObject3D(SceneNode** out, void* mesh) {
    Object3D* object = newObject3D();
    *out = object;
    if (mesh == nullptr || object->addMesh(static_cast<mgMesh*>(mesh), true)) // MA 0x00055450
        return true;
    (*out)->destroyTree();
    // OpenMA: the original leaves the destroyed node in *out.
    *out = nullptr;
    return false;
}

// MA 0x00050340 SceneNodeFactory::CreateCamera
bool SceneNodeFactory::createCamera(SceneNode** out) {
    *out = new CameraNode(m_renderer); // MA 0x00056c90
    return *out != nullptr;
}

// MA 0x000503f0 SceneNodeFactory::CreateDirectionalLight
void SceneNodeFactory::createDirectionalLight(SceneNode** out) {
    *out = lightWithLight(new DirectionalLightNode(m_renderer)); // MA 0x00056f80
}

// MA 0x000504a0 SceneNodeFactory::CreatePointLight
void SceneNodeFactory::createPointLight(SceneNode** out) {
    *out = lightWithLight(new PointLightNode(m_renderer)); // MA 0x000572b0
}

// MA 0x00050550 SceneNodeFactory::CreateSpotLight
void SceneNodeFactory::createSpotLight(SceneNode** out) {
    *out = lightWithLight(new SpotLightNode(m_renderer)); // MA 0x00057690
}

// MA 0x00050600 SceneNodeFactory::CreateFakeLight
void SceneNodeFactory::createFakeLight(SceneNode** out) {
    *out = lightWithLight(new FakeLightNode(m_renderer)); // MA 0x00057880
}

// MA 0x000506b0 SceneNodeFactory::CreateByTypeName (the type names compared
// with _stricmp). The original's error report (MA 0x00011a10) is compiled
// out.
SceneNode* SceneNodeFactory::createByTypeName(fmt::IniFile& ini, float version) {
    (void)version;
    if (!ini.nextSection())
        return nullptr;
    std::string type;
    if (ini.scan("type", " %s", &type) == 0)
        type = "3DOBJECT";
    if (str::iequals(type, "NODE"))
        return new SceneNode();
    if (str::iequals(type, "3DOBJECT"))
        return newObject3D();
    if (str::iequals(type, "ANIMNODE"))
        return new AnimNode(m_animationMgr); // MA 0x00053150
    if (str::iequals(type, "FACING")) {
        auto* facing = new FacingNode(m_renderer); // MA 0x000582e0
        facing->setFileManager(m_files);
        return facing;
    }
    if (str::iequals(type, "SWITCHBASIC"))
        return new SwitchNode(); // MA 0x000581b0
    // SWITCH and SWITCHLOD make the same LOD switch.
    if (str::iequals(type, "SWITCH") || str::iequals(type, "SWITCHLOD"))
        return new SwitchLODNode(); // MA 0x00057de0
    if (str::iequals(type, "LIGHT")) {
        std::string lightType;
        if (ini.scan("light_type", " %s", &lightType) == 0)
            return nullptr;
        SceneNode* node = nullptr;
        if (str::iequals(lightType, "point")) {
            createPointLight(&node);
            return node;
        }
        if (str::iequals(lightType, "spot")) {
            createSpotLight(&node);
            return node;
        }
        if (str::iequals(lightType, "fake")) {
            createFakeLight(&node);
            return node;
        }
    }
    return nullptr;
}

// MA 0x00050a80 SceneNodeFactory::CreateAndLoad
bool SceneNodeFactory::createAndLoad(fmt::IniFile& ini, float version, fmt::IniFile* bv, SceneNode** out) {
    *out = createByTypeName(ini, version);
    if (*out == nullptr)
        return false;
    const bool loaded = (*out)->load(ini, version, bv, this);
    if (!loaded) {
        (*out)->destroyTree();
        *out = nullptr;
    }
    return loaded;
}

// MA 0x00050ae0 SceneNodeFactory::LoadNodeFile
bool SceneNodeFactory::loadNodeFile(std::string_view path, SceneNode** out) {
    *out = nullptr;
    bool loaded = false;
    // Path::Split: the folder, the name and the extension (_splitpath: the
    // extension from the name's last '.').
    std::string folder;
    std::string file;
    if (auto parts = vfs::path::split(path)) {
        folder = std::move(parts->dir);
        file = std::move(parts->file);
    }
    const auto dot = file.rfind('.');
    const std::string name = dot == std::string::npos ? file : file.substr(0, dot);
    const std::string extension = dot == std::string::npos ? std::string{} : file.substr(dot);
    vfs::CurrentDirectory* cwd = m_files != nullptr ? &m_files->currentDirectory() : nullptr;
    if (cwd != nullptr)
        cwd->push(folder);

    fmt::IniFile ini;
    FrameHashTable::get();
    const std::uint32_t openFlags = m_fileFlags == 1 ? 0x89u : 0x09u;
    vfs::StreamIO stream;
    const bool opened = stream.open(m_files, name + extension, openFlags);
    FrameHashTable::get();
    if (opened) {
        parseStream(ini, stream);
        const float version = ini.getFileVersion();
        // Refused only below 2 (ordered): a NaN version loads, as in the
        // original's comparison.
        if (!(version < 2.0f)) {
            const std::string bvName = name + ".bv";
            if (m_files == nullptr || !m_files->exists(bvName)) {
                loaded = createAndLoad(ini, version, nullptr, out);
            } else {
                fmt::IniFile bv;
                FrameHashTable::get();
                vfs::StreamIO bvStream;
                const bool bvOpened = bvStream.open(m_files, bvName, 0x89);
                FrameHashTable::get();
                if (bvOpened) {
                    FrameHashTable::get();
                    parseStream(bv, bvStream);
                    FrameHashTable::get();
                    loaded = createAndLoad(ini, version, &bv, out);
                }
            }
        }
    }
    if (cwd != nullptr)
        cwd->pop();
    return loaded;
}

// MA 0x00050da0 SceneNodeFactory::LoadNodeFileWithFlags
bool SceneNodeFactory::loadNodeFileWithFlags(std::string_view path, SceneNode** out, std::uint32_t flags) {
    m_fileFlags = flags;
    FrameHashTable::get();
    const bool loaded = loadNodeFile(path, out);
    FrameHashTable::get();
    return loaded;
}

} // namespace ma::engine
