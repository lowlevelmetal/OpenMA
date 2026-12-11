// Unit G11 on the retail data (docs/parity/G11-ai-brains.md): every level
// of Common.mgf holds at most one MAPathDB, whose "Mech Map" and "Road Map"
// load through MAPathDB::Activate (MA 0x00132a80) from the level's archive
// into graphs with the node counts fmt's reader sees in the same files.
// Skips without OPENMA_GAME_DATA.
#include "TestData.h"
#include "core/StringUtil.h"
#include "engine/ai/MoePathGraph.h"
#include "fmt/PathGraph.h"
#include "game/ai/MAPathDB.h"
#include "game/world/Game.h"
#include "game/world/World.h"
#include "game/world/WorldTestSupport.h"
#include "moe/EntityStream.h"
#include "moe/PropertyBag.h"
#include "vfs/FileManager.h"
#include "vfs/GameSource.h"
#include "vfs/MgfArchive.h"
#include "vfs/StreamIO.h"

#include <gtest/gtest.h>

#include <iostream>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::game;
using engine::classId;

namespace {

class RetailPathDB : public game::test::WorldTest {
protected:
    void TearDown() override {
        World::setFileManager(nullptr);
        game_state::setCurrentPathDb(nullptr);
        WorldTest::TearDown();
    }
};

// The number of nodes fmt reads from the file, -1 when it cannot be read.
int nodeCount(vfs::FileManager& files, const std::string& path) {
    vfs::StreamIO s;
    if (!s.open(&files, path, vfs::StreamIO::kRead))
        return -1;
    std::vector<std::byte> data(s.size());
    if (s.read(data) != data.size())
        return -1;
    const auto graph = fmt::readPathGraph(data);
    return graph ? static_cast<int>(graph->nodes.size()) : -1;
}

} // namespace

TEST_F(RetailPathDB, LevelsLoadTheirPathGraphs) {
    MA_REQUIRE_GAME_DATA();
    const auto archive = ma::test::gameArchive("Common.mgf");
    ASSERT_TRUE(archive);
    int databases = 0;
    int loaded = 0;
    for (std::size_t i = 0; i < archive->entries().size(); ++i) {
        const std::string path = archive->entryPath(i);
        if (!str::iendsWith(path, ".wdf") || !str::istartsWith(path, "\\Missions\\"))
            continue;
        SCOPED_TRACE(path);
        const auto data = archive->openEntry(archive->entries()[i])->readAll();
        std::string error;
        const auto stream = moe::readEntityStream(data, &error);
        ASSERT_TRUE(stream) << error;
        const moe::EntityRecord* record = nullptr;
        int count = 0;
        for (const moe::EntityRecord& r : stream->entities) {
            if (r.classId == classId("MAPathDB")) {
                record = &r;
                ++count;
            }
        }
        EXPECT_LE(count, 1) << "MA 0x00132eb0: one per database";
        if (record == nullptr)
            continue;
        ++databases;
        MAPathDB db;
        ASSERT_TRUE(db.loadProperties(record->makeBag()));
        if (db.mechMap().empty() && db.roadMap().empty())
            continue;

        // The level's archive is named after the .wdf (D:\<level>.mgf).
        std::string level = path.substr(std::string("\\Missions\\").size());
        level.resize(level.size() - 4);
        vfs::GameSource source = *ma::test::gameSource();
        std::vector<std::string> packages = vfs::bootPackagePaths();
        packages.push_back("D:\\" + level + ".mgf");
        auto files = vfs::mountPackages(source, packages, false, &error);
        if (!files)
            continue; // a level whose archive has another name (the variants)
        World::setFileManager(files.get());
        const int mechNodes = db.mechMap().empty() ? 0 : nodeCount(*files, db.mechMap());
        const int roadNodes = db.roadMap().empty() ? 0 : nodeCount(*files, db.roadMap());
        if (mechNodes < 0 || roadNodes < 0) {
            World::setFileManager(nullptr);
            continue;
        }
        ASSERT_TRUE(db.activate());
        EXPECT_EQ(MAPathDB::current(), &db);
        ASSERT_NE(db.graph(MAPathDB::kMechMap), nullptr);
        ASSERT_NE(db.graph(MAPathDB::kRoadMap), nullptr);
        EXPECT_EQ(static_cast<int>(db.graph(MAPathDB::kMechMap)->allNodes().size()), mechNodes);
        EXPECT_EQ(static_cast<int>(db.graph(MAPathDB::kRoadMap)->allNodes().size()), roadNodes);
        if (str::iequals(path, "\\Missions\\Mission01.wdf"))
            std::cout << "  " << path << ": " << db.mechMap() << " " << mechNodes << " nodes, "
                      << db.roadMap() << " " << roadNodes << " nodes\n";
        ++loaded;
        db.onRemove();
        World::setFileManager(nullptr);
    }
    EXPECT_GT(databases, 10);
    EXPECT_GT(loaded, 5);
}
