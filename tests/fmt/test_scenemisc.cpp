// Meshes, movie descriptors, roads, path graphs, effects, the mission tables
// and the path helpers.
#include "fmt/ChunkIO.h"
#include "fmt/EffectFile.h"
#include "fmt/EnginePath.h"
#include "fmt/Mesh.h"
#include "fmt/MissionTables.h"
#include "fmt/MovieDesc.h"
#include "fmt/PathGraph.h"
#include "fmt/RoadFile.h"

#include <gtest/gtest.h>

#include <cstring>
#include <span>
#include <string>
#include <string_view>
#include <vector>

using namespace ma::fmt;

namespace {

std::span<const std::byte> bytesOf(std::string_view s) {
    return std::as_bytes(std::span(s.data(), s.size()));
}

} // namespace

TEST(EnginePath, SplitsLikeSplitpath) {
    const SplitPath p = splitPath("D:/Movie/NTSC/intro.v2.bik");
    EXPECT_EQ(p.drive, "D:");
    EXPECT_EQ(p.dir, "\\Movie\\NTSC\\");
    EXPECT_EQ(p.name, "intro.v2");
    EXPECT_EQ(p.ext, ".bik");
    EXPECT_EQ(splitPath("leaves").name, "leaves");
    EXPECT_EQ(splitPath("leaves").ext, "");
    EXPECT_EQ(directoryOf("Models\\X\\Y.node"), "Models\\X\\");
    // The C runtime's _splitpath alone keeps the separators as written.
    EXPECT_EQ(cSplitPath("D:/Movie\\NTSC/intro.bik").dir, "/Movie\\NTSC/");
    EXPECT_EQ(cSplitPath("D:/Movie\\NTSC/intro.bik").name, "intro");
}

TEST(EnginePath, JoinsRelativeNames) {
    EXPECT_EQ(joinPath("Models\\Tank\\Meshes\\", "../Materials/a.mat"), "Models\\Tank\\Materials\\a.mat");
    EXPECT_EQ(joinPath("Models\\Tank", "./Meshes/b.mesh"), "Models\\Tank\\Meshes\\b.mesh");
    EXPECT_EQ(joinPath("Models\\Tank\\", "\\Sprites\\x.tif"), "\\Sprites\\x.tif");
    EXPECT_EQ(joinPath("", "a/b"), "a\\b");
    EXPECT_EQ(joinPath("a\\", "../../b"), "..\\b");
}

// MA 0x41880 mgMesh::ParseIni
TEST(Mesh, ReadsTheNamedParts) {
    const std::string text =
        "[fileinfo]\r\nfile_version    = 2\r\n\r\n[mesh]\r\nname       = \"Plane01\"\r\n"
        "type       = INDEXEDLIST\r\nvertices   = \"Plane01.geomVert\"\r\n"
        "faces      = \"Plane01.geomFace\"\r\nmaterial   = \"../Materials/flash.mat\"\r\n";
    std::string error;
    const auto mesh = readMesh(bytesOf(text), &error);
    ASSERT_TRUE(mesh) << error;
    EXPECT_EQ(mesh->name, std::optional<std::string>("Plane01"));
    EXPECT_EQ(mesh->vertices, "Plane01.geomVert");
    EXPECT_EQ(mesh->faces, "Plane01.geomFace");
    EXPECT_EQ(mesh->material, "../Materials/flash.mat");
    EXPECT_FALSE(mesh->shader);
    // vertices, faces and material are required and quoted.
    for (const char* key : {"vertices", "faces", "material"}) {
        std::string bad = text;
        bad.replace(bad.find(key), 1, "_");
        EXPECT_FALSE(readMesh(bytesOf(bad))) << key;
    }
    std::string unquoted = text;
    unquoted.replace(unquoted.find("\"Plane01.geomFace\""), 18, "Plane01.geomFace");
    EXPECT_FALSE(readMesh(bytesOf(unquoted)));
    EXPECT_FALSE(readMesh(bytesOf("[mesh2]\r\nvertices = \"a\"\r\n")));
}

// MA 0x2078b0 BinkMovie::Load and MA 0x207160 BuildSourcePath
TEST(MovieDesc, BinkMoviesBuildTheirPath) {
    const std::string text =
        "[Movie]\r\nType\t  = MOVIE\r\nImageType = YUV2\r\nAudioType = 5.1\r\nregion\t  = true\r\n"
        "localized = true\r\nSrcPath\t  = \"D:\\Movie\"\r\nfile\t  = MAendCin.bik\r\n"
        "play\t  = true\r\nloop\t  = false\r\n";
    std::string error;
    const auto m = readMovieDesc(bytesOf(text), &error);
    ASSERT_TRUE(m) << error;
    EXPECT_FALSE(m->sprite);
    EXPECT_EQ(m->file, "MAendCin.bik");
    EXPECT_EQ(m->imageFormat, 18u);
    EXPECT_EQ(m->audio, MovieAudio::Surround51);
    EXPECT_TRUE(m->play);
    EXPECT_FALSE(m->loop);
    EXPECT_EQ(m->framePeriod, 0.0f);
    EXPECT_EQ(m->sourcePath(false, "English"), "D:\\Movie\\NTSC\\English\\MAendCin.bik");
    EXPECT_EQ(m->sourcePath(true, "French"), "D:\\Movie\\PAL\\French\\MAendCin.bik");
    // No file, no movie; unknown audio types stay stereo; "4.1" is exact.
    EXPECT_FALSE(readMovieDesc(bytesOf("[movie]\r\ntype = movie\r\n")));
    auto other = readMovieDesc(bytesOf("[movie]\r\ntype = movie\r\nfile = a\\b.bik\r\nAudioType = quad\r\n"
                                       "ImageType = r5g6b5\r\nRate = 40\r\n"));
    ASSERT_TRUE(other);
    EXPECT_EQ(other->audio, MovieAudio::Stereo);
    EXPECT_EQ(other->imageFormat, 9u);
    EXPECT_FLOAT_EQ(other->framePeriod, 0.04f);
    EXPECT_EQ(other->sourcePath(false, "English"), "a\\b.bik");
    // _splitpath on the value as written: the drive goes, '/' stays.
    other = readMovieDesc(bytesOf("[movie]\r\ntype = movie\r\nfile = D:a/b.bik\r\nregion = true\r\n"));
    ASSERT_TRUE(other);
    EXPECT_EQ(other->sourcePath(true, "English"), "a/PAL\\b.bik");
    EXPECT_FALSE(readMovieDesc(bytesOf("[movie]\r\ntype = flipbook\r\nfile = x\r\n")));
}

// MA 0x208250 SpriteMovie::Load: the frames are the file lines after the
// type line (counted), read from the first file line of the section.
TEST(MovieDesc, SpritesListTheirFrames) {
    const std::string text =
        "[movie]\r\ntype = sprite\r\nPlay = true\r\nLoop = true\r\nFrameRate = 10\r\n"
        "size = 64,16\r\nfile = \"DOWNstatic.tif\"\r\nfile = \"DOWNpressed.tif\",3,-4\r\n";
    std::string error;
    auto m = readMovieDesc(bytesOf(text), &error);
    ASSERT_TRUE(m) << error;
    EXPECT_TRUE(m->sprite);
    ASSERT_EQ(m->frames.size(), 2u);
    EXPECT_EQ(m->frames[0].file, "DOWNstatic.tif");
    EXPECT_EQ(m->frames[0].fields, 1);
    EXPECT_EQ(m->frames[1].dx, 3);
    EXPECT_EQ(m->frames[1].dy, -4);
    EXPECT_EQ(m->width, 64);
    EXPECT_FLOAT_EQ(m->framePeriod, 0.1f);
    EXPECT_TRUE(m->play);
    EXPECT_TRUE(m->loop);
    // Default period 1/15 s.
    m = readMovieDesc(bytesOf("[movie]\r\ntype = sprite\r\nfile = \"a.tif\"\r\n"));
    ASSERT_TRUE(m);
    EXPECT_FLOAT_EQ(m->framePeriod, 1.0f / 15.0f);
    // A file line before the type line shifts the count: two frames counted
    // after the type, read from the first file line.
    m = readMovieDesc(bytesOf("[movie]\r\nfile = \"a.tif\"\r\ntype = sprite\r\nfile = \"b.tif\"\r\n"
                              "file = \"c.tif\"\r\n"));
    ASSERT_TRUE(m);
    ASSERT_EQ(m->frames.size(), 2u);
    EXPECT_EQ(m->frames[0].file, "a.tif");
    EXPECT_EQ(m->frames[1].file, "b.tif");
    EXPECT_FALSE(readMovieDesc(bytesOf("[movie]\r\ntype = sprite\r\n")));
}

namespace {

const std::string kRoad =
    "\r\n[Comments About File]\r\nFileVersion = 1.020000\t\t; .road file version number\r\n\r\n"
    "[model]\r\nRWmodel\t  = Models\\Rural_End\\Rural_End.NODE\r\nmodel\t  = "
    "Models\\Rural_End\\Rural_End0_rw.node\r\n\r\n"
    "[attachments]\r\nnPoints\t  = 1\r\npoint\t  = 0.0, 1.0, 2.0\t; attachment point\r\n"
    "vector\t  = 0.000000, 0.000000, 1.000000\r\n\r\n"
    "[boundary]\r\npoint1\t  = 8.0, 0.0, 0.0\r\npoint2\t  = -8.0, 0.0, -5.0\r\n\r\n"
    "[Roads]\r\nnPoints\t  = 2\r\npoint\t  = -0.1, 0.0, -4.0\t; 0\r\ntype\t  = PATHNODE_CENTERLINE\r\n"
    "flags\t  = 0|PATHNODE_ENTRANCE|PATHNODE_EXIT\r\nnConnects = 1\r\nconnect\t  = 1\r\n"
    "point\t  = 5.5, 0.0, -4.0\r\ntype\t  = PATHNODE_ROAD\r\nflags\t  = 0|PATHNODE_EXIT\r\nnConnects = 0\r\n";

} // namespace

// MA 0x11ff30 RoadDef::Load
TEST(RoadFile, ReadsEverySection) {
    std::string error;
    const auto road = readRoadFile(bytesOf(kRoad), &error);
    ASSERT_TRUE(road) << error;
    EXPECT_FALSE(road->length);
    ASSERT_EQ(road->attachments.size(), 1u);
    EXPECT_EQ(road->attachments[0].point[2], 2.0f);
    EXPECT_EQ(road->attachments[0].vector[2], 1.0f);
    EXPECT_EQ(road->model, "Models\\Rural_End\\Rural_End0_rw.node");
    EXPECT_EQ(road->modelPath("roads\\rural\\end.road"),
              "roads\\rural\\Models\\Rural_End\\Rural_End0_rw.node");
    EXPECT_EQ(road->modelPath("roads\\rural\\end.road", true),
              "Rainy_roads\\rural\\Models\\Rural_End\\Rural_End0_rw.node");
    EXPECT_EQ(road->boundaryMin[0], 8.0f);
    EXPECT_EQ(road->boundaryMax[2], -5.0f);
    EXPECT_FALSE(road->roadsError) << road->roadsErrorText;
    ASSERT_EQ(road->nodes.size(), 2u);
    EXPECT_EQ(road->nodes[0].type, RoadNodeType::Centerline);
    EXPECT_EQ(road->nodes[0].flags, kRoadEntrance | kRoadExit);
    EXPECT_EQ(road->nodes[0].connects, (std::vector<std::int32_t>{1}));
    EXPECT_EQ(road->nodes[1].type, RoadNodeType::Road);
    EXPECT_EQ(road->nodes[1].flags, kRoadExit);
}

// MA 0x11faa0: the [Roads] lines are read in turn; an error drops every point.
TEST(RoadFile, AnErrorInRoadsDropsEveryPoint) {
    std::string bad = kRoad;
    bad.replace(bad.find("connect\t  = 1"), 13, "connect\t  = 2"); // out of range
    auto road = readRoadFile(bytesOf(bad));
    ASSERT_TRUE(road);
    EXPECT_TRUE(road->roadsError);
    EXPECT_TRUE(road->nodes.empty());
    bad = kRoad;
    bad.replace(bad.find("nConnects = 1"), 0, "\r\n"); // a blank line before nConnects
    road = readRoadFile(bytesOf(bad));
    ASSERT_TRUE(road);
    EXPECT_TRUE(road->roadsError);
    EXPECT_NE(road->roadsErrorText.find("nConnects"), std::string::npos);
    bad = kRoad;
    bad.replace(bad.find("\nmodel\t"), 6, "\nmodem");
    EXPECT_FALSE(readRoadFile(bytesOf(bad)));
}

// MA 0x11ff30: the original pushes nPoints rays whatever the file holds (the
// last ray repeats); OpenMA refuses a count above the file's line count.
// MA 0x11e890: a model value of blanks gives an empty path.
TEST(RoadFile, AttachmentCountsAndEmptyModels) {
    std::string text = kRoad;
    text.replace(text.find("nPoints\t  = 1"), 14, "nPoints\t  = 2");
    auto road = readRoadFile(bytesOf(text));
    ASSERT_TRUE(road);
    ASSERT_EQ(road->attachments.size(), 2u);
    EXPECT_EQ(road->attachments[1].point, road->attachments[0].point);
    text = kRoad;
    text.replace(text.find("nPoints\t  = 1"), 14, "nPoints\t  = 2000000000");
    std::string error;
    EXPECT_FALSE(readRoadFile(bytesOf(text), &error));
    EXPECT_NE(error.find("nPoints"), std::string::npos) << error;
    text = kRoad;
    text.replace(text.find("Models\\Rural_End\\Rural_End0_rw.node"), 35, " \t");
    road = readRoadFile(bytesOf(text));
    ASSERT_TRUE(road);
    EXPECT_EQ(road->model, "");
    EXPECT_EQ(road->modelPath("roads\\rural\\end.road", true), "");
}

namespace {

const std::string kMap =
    "\r\n[Params]\r\nNodes:\t  = 3\t\t; Number of nodes\r\nQuadrants: = 0\t; Number of quadrants\r\n\r\n"
    "[Nodes]\r\n = 88 4 0 15.000000 65.794113 2039.000000 0 0\r\n"
    " = 89 4 0 15.000000 2.000000 2059.000000 2 7\r\n = 90\r\n = 88\r\n"
    " = 90 1 3 1.5 2.5 3.5 1\r\n = 89\r\n\r\n[Quadrants]\r\n\r\n";

} // namespace

// MA 0x21ae50 MoePathGraph::Load
TEST(PathGraph, ReadsNodesAndNeighbours) {
    std::string error;
    const auto g = readPathGraph(bytesOf(kMap), &error);
    ASSERT_TRUE(g) << error;
    EXPECT_EQ(g->nodeCount, 3);
    EXPECT_EQ(g->quadrantCount, 0);
    ASSERT_EQ(g->nodes.size(), 3u);
    EXPECT_EQ(g->nodes[0].id, 88);
    EXPECT_EQ(g->nodes[0].type, 4);
    EXPECT_EQ(g->nodes[0].position[1], 65.794113f);
    EXPECT_EQ(g->nodes[1].group, 7);
    EXPECT_EQ(g->nodes[1].neighbours, (std::vector<std::int32_t>{90, 88}));
    EXPECT_EQ(g->nodes[2].flags, 3);
    EXPECT_EQ(g->nodes[2].fields, 7); // the group is optional
    EXPECT_EQ(g->nodes[2].group, 0);
}

TEST(PathGraph, NeedsSevenFieldsAndAQuadrantsSection) {
    std::string bad = kMap;
    bad.replace(bad.find(" = 90 1 3 1.5 2.5 3.5 1"), 23, " = 90 1 3 1.5 2.5 3.5  ");
    EXPECT_FALSE(readPathGraph(bytesOf(bad)));
    bad = kMap;
    bad.replace(bad.find("[Quadrants]"), 11, "[Quadrantz]");
    EXPECT_FALSE(readPathGraph(bytesOf(bad)));
    // An empty neighbour line scans as -1, not 0: the previous id repeats.
    bad = kMap;
    bad.replace(bad.find(" = 88\r\n = 90 1"), 5, " = ");
    const auto g = readPathGraph(bytesOf(bad));
    ASSERT_TRUE(g);
    EXPECT_EQ(g->nodes[1].neighbours, (std::vector<std::int32_t>{90, 90}));
}

TEST(PathGraph, QuadrantsReadTheirBoundsAndEntries) {
    std::string text = kMap;
    text.replace(text.find("Quadrants: = 0"), 14, "Quadrants: = 1");
    // (A blank line right after [Quadrants] would be read as the quadrant's
    // node line and fail it.)
    text.replace(text.find("[Quadrants]\r\n\r\n"), 15,
                 "[Quadrants]\r\n = 5 0 0 0 0 0 0\r\n = 0 0 0 100 10 100 2\r\n = 88\r\n = 89\r\n");
    const auto g = readPathGraph(bytesOf(text));
    ASSERT_TRUE(g);
    ASSERT_EQ(g->quadrants.size(), 1u);
    EXPECT_EQ(g->quadrants[0].node.id, 5);
    EXPECT_EQ(g->quadrants[0].boundsMax[1], 10.0f);
    EXPECT_EQ(g->quadrants[0].entries, (std::vector<std::int32_t>{88, 89}));
}

namespace {

struct CfxBuilder {
    std::vector<std::byte> out;
    void u32(std::uint32_t v) { raw(&v, 4); }
    void u16(std::uint16_t v) { raw(&v, 2); }
    void u8(std::uint8_t v) { raw(&v, 1); }
    void f32(float v) { raw(&v, 4); }
    void raw(const void* p, std::size_t n) {
        const auto* b = static_cast<const std::byte*>(p);
        out.insert(out.end(), b, b + n);
    }
    void chunk(std::uint32_t type, std::uint32_t size) {
        u32(type);
        u32(size);
    }
};

} // namespace

// MA 0x5fd70 mgFX::Sequencer::Load, MA 0x5f820 LoadChunk
TEST(Cfx, ReadsEveryChunkType) {
    CfxBuilder b;
    b.u32(0x101);
    b.chunk(2, 4);
    b.u16(1);
    b.u16(0);
    b.chunk(1, 8);
    b.u16(0);
    b.u16(1);
    b.u16(0);
    b.u16(2);
    b.chunk(3, 8);
    b.u32(100);
    b.u32(2);
    const char names[] = "a.mat\0b.node\0";
    b.chunk(0x45, sizeof(names) - 1);
    b.raw(names, sizeof(names) - 1);
    b.chunk(4, 16);
    b.u16(0x10);
    b.u8(1);
    b.u8(1);
    b.f32(0);
    b.u16(0x01);
    b.u8(2);
    b.u8(4);
    b.f32(0);
    b.chunk(5, 12);
    b.u32(0);
    b.u8(0);
    b.u8(0);
    b.u16(0);
    b.u32(0);
    std::string error;
    const auto cfx = readCfx(b.out, &error);
    ASSERT_TRUE(cfx) << error;
    EXPECT_FALSE(cfx->truncated);
    EXPECT_FALSE(cfx->unknownType);
    ASSERT_EQ(cfx->chunks.size(), 6u);
    ASSERT_EQ(cfx->emitters.size(), 1u);
    EXPECT_EQ(cfx->emitters[0].module, 1);
    ASSERT_EQ(cfx->controllers.size(), 2u);
    EXPECT_EQ(cfx->controllers[1].type, 2);
    ASSERT_EQ(cfx->timedEvents.size(), 1u);
    EXPECT_EQ(cfx->timedEvents[0].timeMs, 100u);
    EXPECT_EQ(cfx->strings, (std::vector<std::string>{"a.mat", "b.node"}));
    ASSERT_EQ(cfx->paramLists.size(), 1u);
    EXPECT_EQ(cfx->paramLists[0][0].kind, 1);
    EXPECT_EQ(cfx->slotCount, 5u); // a kind-2 entry with index 4
    ASSERT_EQ(cfx->tracks.size(), 1u);
    EXPECT_EQ(cfx->tracks[0].actions.size(), 1u);
}

TEST(Cfx, UnknownChunksStopAndBadVersionsLoadNothing) {
    CfxBuilder b;
    b.u32(0x101);
    b.chunk(9, 4);
    b.u32(0);
    b.chunk(1, 4);
    b.u32(0);
    auto cfx = readCfx(b.out);
    ASSERT_TRUE(cfx);
    EXPECT_EQ(cfx->unknownType, std::optional<std::uint32_t>(9));
    EXPECT_TRUE(cfx->controllers.empty());
    CfxBuilder v;
    v.u32(0x100);
    EXPECT_FALSE(readCfx(v.out));
    // A size that is not a whole number of records: the rest is read as the
    // next chunk's header, as the original's stream reads do.
    CfxBuilder m;
    m.u32(0x101);
    m.chunk(1, 6);
    m.u32(0);
    m.u16(1); // these two bytes start the next "header"
    m.u16(0);
    m.u32(0);
    cfx = readCfx(m.out);
    ASSERT_TRUE(cfx);
    EXPECT_EQ(cfx->controllers.size(), 1u);
    EXPECT_EQ(cfx->chunks.size(), 2u);
    EXPECT_EQ(cfx->chunks[1].type, 1u);
}

// MA 0x89b40 MACampaignManager::EvaluateState over a small campaign.
TEST(Missions, TheCampaignIsAChainOfSections) {
    const std::string text =
        "[fileinfo]\r\nfile_version    = 1\r\n\r\n[StartCampaign]\r\ntype \t\t= INIT\r\n"
        "next\t\t= BEGINMOVIE\r\n\r\n[BEGINMOVIE]\r\ntype\t\t= MOVIE\t\r\nfile\t\t= Open.mgv\r\n"
        "levelsetup\t= true\r\nnext\t\t= LEVEL01\r\n\r\n[LEVEL01]\r\ntype\t\t= LEVEL\r\n"
        "file\t\t= Mission01.wdf\r\nlevelsetup\t= true\r\nnext \t\t= LEVEL02\r\n\r\n"
        "[LEVEL02]\r\ntype = LEVEL\r\nfile = Mission02.wdf\r\nnext = Gone\r\n";
    Campaign campaign;
    campaign.parse(bytesOf(text));
    std::string current = "StartCampaign";
    auto s = campaign.evaluate(current, false); // INIT is stepped over
    EXPECT_EQ(current, "BEGINMOVIE");
    EXPECT_EQ(s.step, CampaignStep::Movie);
    EXPECT_EQ(s.file, std::optional<std::string>("Open.mgv"));
    s = campaign.evaluate(current, true);
    EXPECT_EQ(s.step, CampaignStep::LevelSetup);
    s = campaign.evaluate(current, true);
    EXPECT_EQ(s.step, CampaignStep::Level); // no levelsetup
    s = campaign.evaluate(current, true);
    EXPECT_EQ(s.step, CampaignStep::Error); // no [Gone]
    EXPECT_EQ(current, "Error");
    const auto chain = campaign.chain();
    ASSERT_EQ(chain.size(), 4u);
    EXPECT_EQ(chain.back().name, "Gone");
}

// MA 0x8abf0, 0xb7b40, 0xcb830
TEST(Missions, TheTablesTakeRowsWithEnoughFields) {
    const auto titles =
        readMissionTitles(bytesOf("[Missions]\r\nfile=Mission01.wdf 215 1\r\nfile=Bad.wdf 7\r\n"
                                  "file=Open.mgv 32148 50\r\n"));
    ASSERT_TRUE(titles);
    ASSERT_EQ(titles->size(), 2u);
    EXPECT_EQ((*titles)[1].titleId, 32148);
    EXPECT_EQ((*titles)[1].number, 50);
    const auto list =
        readMissionList(bytesOf("\r\n[Missions]\r\nfile = \"Mission01.wdf\"\r\nfile = Mission02.wdf\r\n"
                                "file = \"sub\\Mission03.WDF\"\r\n"));
    ASSERT_TRUE(list);
    EXPECT_EQ(*list, (std::vector<std::string>{"Mission01", "Mission03"}));
    const auto table =
        readMissionEntryTable(bytesOf("[Missions]\r\nfile=DES_Colosseum.wdf 10 674 675\r\n"
                                      "file=X.wdf 13 1\r\nfile=Y.wdf 6 2 3\r\nfile=Z.wdf 4\r\n"));
    ASSERT_TRUE(table);
    ASSERT_EQ(table->size(), 3u);
    EXPECT_EQ((*table)[0].gameType, 10);
    EXPECT_EQ((*table)[0].descriptionId, 675);
    EXPECT_EQ((*table)[1].gameType, 0); // outside 1..12
    EXPECT_EQ((*table)[1].descriptionId, 0);
    EXPECT_EQ((*table)[2].titleId, 2);
    EXPECT_FALSE(readMissionTitles(bytesOf("[Mission]\r\n")));
}
