// Unit G13's roads on the retail data (docs/parity/G13-ai-roads.md): every
// .road file of every archive loaded as a road piece's definition (MA
// 0x0011ff30 RoadDef::Load, 0x00120270 RoadDef::GetCached) against the
// format reader; Mission01's road pieces placed (MA 0x0011d360) on the
// level's compiled road graph and joined (MA 0x0011d7d0). Reference values
// come from the files themselves. Skips without OPENMA_GAME_DATA.
#include "TestData.h"
#include "core/StringUtil.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "fmt/PathGraph.h"
#include "fmt/RoadFile.h"
#include "game/world/MAGame.h"
#include "game/world/WorldTestSupport.h"
#include "game/world/roads/MARoad.h"
#include "vfs/FileManager.h"
#include "vfs/GameSource.h"
#include "vfs/MgfArchive.h"
#include "vfs/StreamIO.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <iostream>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::game;
using engine::classId;
using engine::MoeEntity;

namespace {

std::unique_ptr<vfs::FileManager> mount(std::vector<std::string> packages) {
    vfs::GameSource source = *ma::test::gameSource();
    std::string error;
    auto files = vfs::mountPackages(source, packages, false, &error);
    EXPECT_TRUE(files) << error;
    return files;
}

std::vector<std::byte> readFile(vfs::FileManager& files, std::string_view path) {
    vfs::StreamIO s;
    if (!s.open(&files, path, vfs::StreamIO::kRead))
        return {};
    std::vector<std::byte> data(s.size());
    s.read(data);
    return data;
}

void forEachEntity(MoeEntity& e, const std::function<void(MoeEntity&)>& f) {
    f(e);
    for (MoeEntity* c = e.child(); c; c = c->sibling())
        forEachEntity(*c, f);
}

double length(const Vec3& v) {
    return std::sqrt(static_cast<double>(v.x) * v.x + static_cast<double>(v.y) * v.y +
                     static_cast<double>(v.z) * v.z);
}

class RetailRoads : public game::test::WorldTest {
protected:
    void SetUp() override {
        WorldTest::SetUp();
        MARoad::clearDefinitionCache();
    }
    void TearDown() override {
        MARoad::clearDefinitionCache();
        World::setFileManager(nullptr);
        WorldTest::TearDown();
    }
};

} // namespace
// MA 0x0011ff30 RoadDef::Load, 0x00120270 RoadDef::GetCached: every .road
// loads as a definition whose rays and nodes are the file's, the
// directions normalized, the rays this piece's and unlinked, the model
// beside the file.
TEST_F(RetailRoads, EveryRoadDefinitionLoads) {
    MA_REQUIRE_GAME_DATA();
    const vfs::GameSource* source = ma::test::gameSource();
    ASSERT_TRUE(source && source->files);
    std::size_t roads = 0;
    std::size_t pieces = 0;
    std::size_t models = 0;
    std::size_t zeroDirections = 0;
    std::size_t withNodes = 0;
    for (const std::string& package : vfs::packagePaths(*source->files)) {
        const auto archive = ma::test::gameArchive(package.substr(3));
        if (!archive)
            continue;
        std::vector<std::string> paths;
        for (std::size_t i = 0; i < archive->entries().size(); ++i) {
            const std::string path = archive->entryPath(i);
            if (str::iendsWith(path, ".road"))
                paths.push_back(path);
        }
        if (paths.empty())
            continue;
        std::vector<std::string> packages = vfs::bootPackagePaths();
        packages.push_back(package);
        auto files = mount(packages);
        ASSERT_TRUE(files);
        World::setFileManager(files.get());
        MARoad::clearDefinitionCache();
        for (const std::string& path : paths) {
            SCOPED_TRACE(package + ":" + path);
            // As the levels name them (RoadDefinition): relative to the root.
            const std::string definition = path.substr(1);
            const auto file = fmt::readRoadFile(readFile(*files, path));
            ASSERT_TRUE(file);
            MARoad road;
            RoadDef def;
            ASSERT_TRUE(road.getCachedDefinition(definition, def));
            ++roads;
            ASSERT_EQ(def.attachments.size(), file->attachments.size());
            for (std::size_t a = 0; a < def.attachments.size(); ++a) {
                const RoadRay& ray = def.attachments[a];
                EXPECT_EQ(ray.owner, &road);
                EXPECT_EQ(ray.link, nullptr);
                EXPECT_NEAR(ray.local.origin.x, file->attachments[a].point[0], 0.0);
                // Normalized; a zero vector in the file (the bridges'
                // .road files have some) stays zero.
                if (length(ray.local.dir) != 0.0)
                    EXPECT_NEAR(length(ray.local.dir), 1.0, 1e-6);
                else
                    ++zeroDirections;
                // At the origin, unrotated: placed where it is.
                EXPECT_EQ(ray.world.origin, ray.local.origin);
            }
            ASSERT_EQ(def.nodes.size(), file->nodes.size());
            if (!def.nodes.empty())
                ++withNodes;
            for (std::size_t n = 0; n < def.nodes.size(); ++n) {
                EXPECT_EQ(def.nodes[n].type, static_cast<std::int32_t>(file->nodes[n].type));
                EXPECT_EQ(def.nodes[n].connects, file->nodes[n].connects);
                EXPECT_EQ(def.nodes[n].ray.local.dir, Vec3(0.0f, 0.0f, 1.0f));
            }
            EXPECT_EQ(def.modelPath, file->modelPath(definition));
            // The road pieces' (under \roads\) models are beside them; the
            // corporals' .road files (MACorporal::LoadRoadNodes, the tools
            // build's) name models that need not be.
            if (str::istartsWith(path, "\\roads\\")) {
                ++pieces;
                // Mission02 and Mission04 hold only the rainy ones (the
                // environment test is pending, so the plain path is read).
                if (files->exists(def.modelPath) || files->exists(file->modelPath(definition, true)))
                    ++models;
                else
                    std::cout << "no model: " << package << ":" << path << " -> " << def.modelPath << "\n";
            }
            // A second piece takes the cached definition, made its own.
            MARoad other;
            RoadDef cached;
            ASSERT_TRUE(other.getCachedDefinition(definition, cached));
            EXPECT_EQ(cached.modelPath, def.modelPath);
            ASSERT_EQ(cached.attachments.size(), def.attachments.size());
            for (const RoadRay& ray : cached.attachments)
                EXPECT_EQ(ray.owner, &other);
        }
    }
    std::cout << "roads: " << roads << " definitions (" << pieces << " road pieces, " << models
              << " with their model), " << withNodes << " with AI nodes, " << zeroDirections
              << " zero attachment vectors\n";
    EXPECT_GT(roads, 100u);
    EXPECT_GT(pieces, 100u);
    EXPECT_EQ(models, pieces);
    EXPECT_GT(withNodes, 0u);
}

// Mission01's road pieces with their definitions and rays placed as
// CreateModel places them (GetCached, then MA 0x0011d360; the tests have no
// renderer, so no scene loads the models and the activation itself fails):
// each piece's AI nodes lie on the level's compiled road graph (world.md
// 9.3: every point of every piece, placed by its position and rotation, is
// a Traffic.map node), and LinkRoads joins the attachments symmetrically.
TEST_F(RetailRoads, Mission01RoadsLieOnTheRoadGraph) {
    MA_REQUIRE_GAME_DATA();
    std::vector<std::string> packages = vfs::bootPackagePaths();
    packages.push_back("D:\\Mission01.mgf");
    auto files = mount(packages);
    ASSERT_TRUE(files);
    World::setFileManager(files.get());
    World& world = World::get();
    ASSERT_TRUE(world.mountCoreArchives(files.get()));
    ASSERT_TRUE(world.loadGlobalLibraries());
    MAGame game;
    ASSERT_TRUE(game.loadLevelFile("\\Missions\\Mission01.wdf"));
    MoeEntity* root = game.library()->root();
    ASSERT_NE(root, nullptr);
    forEachEntity(*root, [&](MoeEntity& e) {
        if (MARoad* r = asRoad(&e)) {
            ASSERT_TRUE(r->getCachedDefinition(r->definitionPath(), r->definition())) << r->definitionPath();
            r->placeRays();
        }
    });
    linkRoads(root);

    const auto map = fmt::readPathGraph(readFile(*files, "\\Pathfinding\\Mission01_Traffic.map"));
    ASSERT_TRUE(map);
    std::vector<Vec3> graph;
    for (const fmt::PathNode& n : map->nodes)
        graph.push_back({n.position[0], n.position[1], n.position[2]});
    ASSERT_FALSE(graph.empty());

    std::vector<MARoad*> pieces;
    forEachEntity(*root, [&](MoeEntity& e) {
        if (MARoad* r = asRoad(&e))
            pieces.push_back(r);
    });
    ASSERT_FALSE(pieces.empty());
    std::size_t points = 0;
    std::size_t onGraph = 0;
    std::size_t links = 0;
    double worst = 0.0;
    for (MARoad* road : pieces) {
        SCOPED_TRACE(road->definitionPath());
        EXPECT_FALSE(road->definition().modelPath.empty());
        for (const RoadNode& node : road->definition().nodes) {
            ++points;
            double best = 1e30;
            for (const Vec3& g : graph) {
                const Vec3& p = node.ray.world.origin;
                const double d = length({p.x - g.x, p.y - g.y, p.z - g.z});
                best = std::min(best, d);
            }
            worst = std::max(worst, best);
            if (best < 0.01)
                ++onGraph;
        }
        for (const RoadRay& ray : road->definition().attachments) {
            EXPECT_EQ(ray.owner, road);
            if (ray.link == nullptr)
                continue;
            ++links;
            const auto& theirs = ray.link->definition().attachments;
            EXPECT_TRUE(std::ranges::any_of(theirs, [&](const RoadRay& r) { return r.link == road; }));
        }
    }
    std::cout << "Mission01: " << pieces.size() << " road pieces, " << points << " AI points (" << onGraph
              << " on the Traffic.map, worst " << worst << " m), " << links << " joined attachments\n";
    EXPECT_GT(points, 0u);
    EXPECT_EQ(onGraph, points);
    EXPECT_GT(links, 0u);
    EXPECT_TRUE(game.reset());
}
