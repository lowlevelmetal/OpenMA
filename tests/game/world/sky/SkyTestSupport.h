#pragma once

// Shared set-up of unit G19's tests: a clean World and game state, the
// registry as at start, a library to make entities in, and optionally a
// headless renderer with a camera. The renderer is never initialised (no
// device), so no scene manager can be made on it (SceneMgr::Init needs the
// renderer's light manager): the paths that add nodes to a scene are
// checked by the retail tests, which make a real renderer.

#include "TestData.h"
#include "core/File.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/render/RenderStateCache.h"
#include "engine/render/mgD3DCamera.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/scene/SceneNodeFactory.h"
#include "game/bootstrap/RegisterAll.h"
#include "game/player/MAPlayer.h"
#include "game/world/Game.h"
#include "game/world/GameRandom.h"
#include "game/world/World.h"
#include "game/world/sky/SkyNode.h"
#include "vfs/FileManager.h"
#include "vfs/XdvdfsImage.h"

#include <gtest/gtest.h>

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ma::game::test {

// The engine's INI files end their lines with CR LF.
inline std::vector<std::byte> iniBytes(std::string_view lines) {
    std::string text;
    for (char c : lines) {
        if (c == '\n')
            text += '\r';
        text += c;
    }
    return ma::test::bytesOf(text);
}

// A sky model: one group node with a scale of its own (the base scale
// SkyNode::SetModel keeps).
inline const char* const kSkyNodeFile = R"([fileinfo]
file_version = 2

[SkyModel]
type = NODE
position = 0, 0, 0
rot_axis = 0, 1, 0
rot_angle = 0
scale = 1, 2, 1
num_children = 0
)";

class SkyFixture : public ::testing::Test {
protected:
    void SetUp() override {
        game::registerAll();
        World::destroy();
        game_state::reset();
        PlayerList::clear();
        GameRandom::destroy();
        engine::gameTimer().reset(0.0);
        engine::RenderStateCache::destroyInstance();
        engine::RenderStateCache::instance().reset(nullptr);
        SkyNode::skyRotation() = Mat44::identity();
        m_library = std::make_unique<engine::MoeEntityLibrary>();
    }
    void TearDown() override {
        // The entities leave as the library's destroy pass makes them
        // (OnRemove) before they are deleted.
        for (engine::MoeEntity* e : m_made)
            e->onRemove();
        m_made.clear();
        m_library.reset();
        World::destroy();
        World::setFileManager(nullptr);
        delete engine::mgD3DRenderer::current();
        engine::RenderStateCache::destroyInstance();
        PlayerList::clear();
        GameRandom::setSeedOverride(std::nullopt);
        GameRandom::destroy();
        SkyNode::skyRotation() = Mat44::identity();
    }

    // The World with the headless renderer and a camera made and active; the
    // files hold sky.node (kSkyNodeFile).
    void makeRenderer() {
        auto image = vfs::XdvdfsImage::openImage(
            std::make_shared<MemoryFile>(ma::test::makeXdvdfsImage(
                {{"test.mgf", ma::test::makeMgfArchive({{"\\sky.node", iniBytes(kSkyNodeFile)}})}})),
            "test");
        ASSERT_TRUE(image);
        m_files = std::make_unique<vfs::FileManager>();
        m_files->mapDrive('D', image);
        ASSERT_TRUE(m_files->addPackage("D:\\test.mgf"));
        World::setFileManager(m_files.get());
        engine::mgD3DRenderer* renderer = engine::mgD3DRenderer::instance();
        ASSERT_TRUE(World::get().initRenderLink(renderer));
        ASSERT_TRUE(renderer->createCamera(&m_camera));
        ASSERT_EQ(renderer->activeCamera(), m_camera);
    }

    // The synthetic sky model loaded by a node factory of its own (what the
    // scene manager's ResourceCache::InstantiateNode gives in the game).
    engine::SceneNode* loadSkyModel() {
        engine::SceneNodeFactory factory(nullptr, nullptr);
        factory.setFileManager(m_files.get());
        engine::SceneNode* model = nullptr;
        EXPECT_TRUE(factory.loadNodeFile("sky.node", &model));
        return model;
    }

    // An entity of the class from the registry's factories, with a new UID
    // in the UID map, under `parent` when given.
    engine::MoeEntity* make(const char* className, engine::MoeEntity* parent = nullptr) {
        engine::MoeEntity* e = m_library->createEntity(engine::classId(className));
        EXPECT_NE(e, nullptr) << className;
        if (e == nullptr)
            return nullptr;
        e->setUid(m_library->allocateUid());
        m_library->registerUid(*e);
        if (parent != nullptr)
            e->attachTo(parent, true);
        m_made.push_back(e);
        return e;
    }

    std::unique_ptr<engine::MoeEntityLibrary> m_library;
    std::unique_ptr<vfs::FileManager> m_files;
    engine::mgD3DCamera* m_camera = nullptr;
    std::vector<engine::MoeEntity*> m_made;
};

} // namespace ma::game::test
