// The scene readers over every distinct retail file of their formats (see
// RetailFiles.h for where the files come from). The expected counts are the
// census of the retail disc (local/re/maps/census.md, sections 2.3, 4.3-4.10).
#include "RetailFiles.h"
#include "core/StringUtil.h"
#include "fmt/EffectFile.h"
#include "fmt/EnginePath.h"
#include "fmt/Geometry.h"
#include "fmt/IniFile.h"
#include "fmt/Material.h"
#include "fmt/Mesh.h"
#include "fmt/MissionTables.h"
#include "fmt/MovieDesc.h"
#include "fmt/PathGraph.h"
#include "fmt/RoadFile.h"
#include "fmt/SceneFile.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <format>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <utility>
#include <vector>

using namespace ma;
using namespace ma::fmt;

namespace {

std::string where(const test::RetailFile& f) {
    return f.archive + ":" + f.path;
}

// The file beside `f` in its own archive (Path::PushDir semantics), or in
// Common.mgf, which every level mounts first.
const test::RetailFile* findRelated(const test::RetailFile& f, const std::string& relative) {
    const std::string path = joinPath(directoryOf(f.path), relative);
    if (const auto* own = test::archiveIndex(f.archive))
        if (const auto* hit = own->find(path))
            return hit;
    if (const auto* common = test::archiveIndex("Common.mgf"))
        return common->find(path);
    return nullptr;
}

} // namespace

TEST(RetailGeometry, EveryDistinctVertexFileReads) {
    MA_REQUIRE_EXTRACT_DIR();
    const auto files = test::distinctRetailFiles({".geomvert"});
    EXPECT_EQ(files.size(), 7494u);
    std::map<std::string, int> flags;
    for (const auto& f : files) {
        SCOPED_TRACE(where(f));
        std::string error;
        const auto v = readGeomVert(test::readRetailFile(f), &error);
        ASSERT_TRUE(v) << error;
        ++flags[fvfFlagsName(v->flags)];
        // The bounding box is the positions' (census.md 4.3).
        const VertexLayout layout = v->layout();
        ASSERT_EQ(layout.stride, v->stride);
        ASSERT_GE(layout.position, 0);
        std::array<float, 3> lo{INFINITY, INFINITY, INFINITY};
        std::array<float, 3> hi{-INFINITY, -INFINITY, -INFINITY};
        for (std::uint32_t i = 0; i < v->count; ++i) {
            for (int k = 0; k < 3; ++k) {
                const float p = v->floatAt(i, layout.position + 4 * k);
                lo[static_cast<std::size_t>(k)] = std::min(lo[static_cast<std::size_t>(k)], p);
                hi[static_cast<std::size_t>(k)] = std::max(hi[static_cast<std::size_t>(k)], p);
            }
        }
        if (v->count == 0)
            continue;
        for (std::size_t k = 0; k < 3; ++k) {
            EXPECT_NEAR(lo[k], v->boundsMin[k], 1e-3f * std::max(1.0f, std::fabs(v->boundsMin[k])));
            EXPECT_NEAR(hi[k], v->boundsMax[k], 1e-3f * std::max(1.0f, std::fabs(v->boundsMax[k])));
        }
    }
    // census.md 4.3: 0x1003 5,170, 0x2003 2,048, 0x0003 276.
    EXPECT_EQ(flags["FVF_POINT | FVF_NORMAL | FVF_UV1"], 5170);
    EXPECT_EQ(flags["FVF_POINT | FVF_NORMAL | FVF_UV2"], 2048);
    EXPECT_EQ(flags["FVF_POINT | FVF_NORMAL"], 276);
    EXPECT_EQ(flags.size(), 3u);
}

TEST(RetailGeometry, EveryDistinctIndexFileReadsAsTriangles) {
    MA_REQUIRE_EXTRACT_DIR();
    const auto files = test::distinctRetailFiles({".geomface"});
    EXPECT_EQ(files.size(), 4093u);
    for (const auto& f : files) {
        SCOPED_TRACE(where(f));
        std::string error;
        const auto d = readGeomFace(test::readRetailFile(f), &error);
        ASSERT_TRUE(d) << error;
        EXPECT_EQ(d->version, 1);
        EXPECT_EQ(d->count % 3, 0u);
        EXPECT_EQ(d->indices.size(), d->count);
    }
}

// Every mesh entry of every archive whose geometry resolves (in its archive or
// Common.mgf): the faces index only vertices that exist (census.md 4.4).
TEST(RetailGeometry, EveryMeshIndexesItsOwnVertices) {
    MA_REQUIRE_EXTRACT_DIR();
    std::map<std::pair<std::uint32_t, std::uint64_t>, std::optional<MeshDesc>> meshes; // by content
    std::set<std::pair<const test::RetailFile*, const test::RetailFile*>> pairs;
    int entries = 0, resolved = 0, unresolved = 0;
    for (const auto& archive : test::archiveIndexes()) {
        for (const auto& f : archive.members) {
            if (!str::iendsWith(f.path, ".mesh"))
                continue;
            ++entries;
            auto [it, fresh] = meshes.try_emplace({f.crc, f.size});
            if (fresh) {
                std::string error;
                it->second = readMesh(test::readRetailFile(f), &error);
                EXPECT_TRUE(it->second) << where(f) << ": " << error;
            }
            if (!it->second)
                continue;
            const auto* v = findRelated(f, it->second->vertices);
            const auto* d = findRelated(f, it->second->faces);
            if (!v || !d) {
                ++unresolved;
                continue;
            }
            ++resolved;
            pairs.emplace(v, d);
        }
    }
    EXPECT_EQ(meshes.size(), 17155u);
    EXPECT_EQ(entries, 403086);
    EXPECT_EQ(resolved, 276919);
    // census.md 5.3: the MP skins' shadow meshes and 3,431 more name geometry
    // that is in neither their archive nor Common.mgf.
    EXPECT_EQ(unresolved, entries - 276919);
    std::map<std::pair<std::uint32_t, std::uint64_t>, std::uint32_t> vertexCounts;
    std::map<std::pair<std::uint32_t, std::uint64_t>, int> maxIndex;
    for (const auto& [v, d] : pairs) {
        auto [vit, vfresh] = vertexCounts.try_emplace({v->crc, v->size}, 0);
        if (vfresh) {
            const auto data = readGeomVert(test::readRetailFile(*v));
            ASSERT_TRUE(data) << where(*v);
            vit->second = data->count;
        }
        auto [dit, dfresh] = maxIndex.try_emplace({d->crc, d->size}, -1);
        if (dfresh) {
            const auto data = readGeomFace(test::readRetailFile(*d));
            ASSERT_TRUE(data) << where(*d);
            for (const auto i : data->indices)
                dit->second = std::max(dit->second, static_cast<int>(i));
        }
        EXPECT_LT(dit->second, static_cast<int>(vit->second)) << where(*v) << " / " << where(*d);
    }
    EXPECT_FALSE(pairs.empty());
}

TEST(RetailMesh, EveryDistinctMeshNamesItsParts) {
    MA_REQUIRE_EXTRACT_DIR();
    const auto files = test::distinctRetailFiles({".mesh"});
    EXPECT_EQ(files.size(), 17155u);
    int named = 0, shaders = 0;
    for (const auto& f : files) {
        SCOPED_TRACE(where(f));
        std::string error;
        const auto mesh = readMesh(test::readRetailFile(f), &error);
        ASSERT_TRUE(mesh) << error;
        EXPECT_TRUE(str::iendsWith(mesh->vertices, ".geomVert")) << mesh->vertices;
        EXPECT_TRUE(str::iendsWith(mesh->faces, ".geomFace")) << mesh->faces;
        EXPECT_TRUE(str::iendsWith(mesh->material, ".mat")) << mesh->material;
        named += mesh->name ? 1 : 0;
        shaders += mesh->shader ? 1 : 0;
    }
    EXPECT_EQ(shaders, 0);   // census.md 4.12: no retail mesh names a shader
    EXPECT_EQ(named, 17153); // two meshes have no name key
}

TEST(RetailMaterial, EveryDistinctMaterialLoadsAsTheOriginalWould) {
    MA_REQUIRE_EXTRACT_DIR();
    const auto files = test::distinctRetailFiles({".mat"});
    EXPECT_EQ(files.size(), 5252u);
    std::map<std::string, int> types, blends;
    int version1 = 0, unique = 0, twoSided = 0, noMipmaps = 0, tiled = 0;
    for (const auto& f : files) {
        SCOPED_TRACE(where(f));
        std::string error;
        const auto m = readMaterial(test::readRetailFile(f), &error);
        // Every retail material passes the loader's reads (its textures
        // aside, which are the renderer's).
        ASSERT_TRUE(m) << error;
        ++types[std::string(materialTypeName(m->type))];
        ++blends[m->blending == "Alpha" ? "alpha" : m->blending];
        version1 += m->fileVersion < 2.0f ? 1 : 0;
        unique += m->unique ? 1 : 0;
        twoSided += m->state.twoSided() ? 1 : 0;
        noMipmaps += m->mipmapping ? 0 : 1;
        tiled += m->hasTiling ? 1 : 0;
        if (m->type == MaterialType::Animated) {
            EXPECT_EQ(m->animFrames().size(), static_cast<std::size_t>(std::max(0, m->animMaxFrameNum)));
        }
        if (m->type != MaterialType::Solid) {
            EXPECT_FALSE(m->base.empty());
        }
    }
    // census.md 4.10: the types and blend modes of the distinct files.
    EXPECT_EQ(types["BASE"], 4200);
    EXPECT_EQ(types["ENV"], 476);
    EXPECT_EQ(types["DETAIL"], 467);
    EXPECT_EQ(types["SOLID"], 75);
    EXPECT_EQ(types["ANIMATED"], 34);
    EXPECT_EQ(types.size(), 5u);
    EXPECT_EQ(blends["normal"], 3322);
    EXPECT_EQ(blends["additive"], 1537);
    EXPECT_EQ(blends["alpha"], 391);
    EXPECT_EQ(blends["subtractive"], 2);
    // 46 have no [fileinfo] (version 1: no specular, no two_sided); 18 are unique.
    EXPECT_EQ(version1, 46);
    EXPECT_EQ(unique, 18);
    EXPECT_EQ(twoSided, 1454);
    EXPECT_EQ(noMipmaps, 4);
    EXPECT_EQ(tiled, 4665);
}

TEST(RetailNode, EveryDistinctNodeFileReads) {
    MA_REQUIRE_EXTRACT_DIR();
    const auto files = test::distinctRetailFiles({".node"});
    EXPECT_EQ(files.size(), 1485u);
    std::map<std::string, int> types;
    int withBv = 0, pending = 0, volumes = 0, boundsSections = 0, unread = 0;
    for (const auto& f : files) {
        SCOPED_TRACE(where(f));
        const SplitPath parts = splitPath(f.path);
        const auto* bvFile = findRelated(f, parts.name + ".bv");
        std::vector<std::byte> bvBytes;
        if (bvFile && bvFile->archive == f.archive) {
            bvBytes = test::readRetailFile(*bvFile);
            ++withBv;
        }
        const auto bytes = test::readRetailFile(f);
        std::string error;
        const auto file = readNodeFile(
            bytes, bvBytes.empty() ? std::nullopt : std::optional<std::span<const std::byte>>(bvBytes),
            &error);
        ASSERT_TRUE(file) << error;
        EXPECT_EQ(file->fileVersion, 2.0f);
        std::set<std::string> visited;
        forEachNode(file->root, [&](const NodeDesc& node, int) {
            if (node.pending) {
                ++pending;
                return;
            }
            visited.insert(node.section);
            ++types[node.typeKey.empty() ? "(none)" : str::upper(node.typeKey)];
            if (node.hasBoundsSection)
                ++boundsSections;
            if (node.bounds) {
                EXPECT_FALSE(node.bounds->volumeError);
                volumes += static_cast<int>(node.bounds->volumes.size());
            }
            if (node.type != NodeType::Object3D && node.type != NodeType::Facing) {
                EXPECT_TRUE(node.meshes.empty());
            }
            EXPECT_EQ(static_cast<std::int32_t>(node.children.size()), node.numChildren);
        });
        // The sections no node reads: after a tree that ends early.
        IniFile ini;
        ini.parse(bytes);
        for (const auto& line : ini.lines())
            if (line.isSection && !visited.contains(std::string(*line.key)) && *line.key != "[fileinfo]" &&
                !line.key->starts_with("[animation"))
                ++unread;
    }
    // census.md 4.10 counts the type lines of the distinct files: 3DOBJECT
    // 14,647, NODE 14,201, LIGHT 1,114, ANIMNODE 317, FACING 192, SWITCH 4.
    // 46 sections are never read (39 3DOBJECT, 7 NODE): two bounding-volume
    // models whose root has num_children = 0 before its parts.
    EXPECT_EQ(types["3DOBJECT"], 14647 - 39);
    EXPECT_EQ(types["NODE"], 14201 - 7);
    EXPECT_EQ(types["LIGHT"], 1114);
    EXPECT_EQ(types["ANIMNODE"], 317);
    EXPECT_EQ(types["FACING"], 192);
    EXPECT_EQ(types["SWITCH"], 4);
    EXPECT_EQ(types.size(), 6u);
    EXPECT_EQ(unread, 46);
    EXPECT_EQ(pending, 331);
    EXPECT_EQ(withBv, 493);
    EXPECT_EQ(boundsSections, 1709);
    EXPECT_EQ(volumes, 3036);
}

TEST(RetailBounds, EveryDistinctBoundsFileParses) {
    MA_REQUIRE_EXTRACT_DIR();
    const auto files = test::distinctRetailFiles({".bv"});
    EXPECT_EQ(files.size(), 242u);
    int sections = 0, spheres = 0, obbs = 0, compound = 0, collidable = 0, covers = 0;
    for (const auto& f : files) {
        SCOPED_TRACE(where(f));
        IniFile ini;
        ini.parse(test::readRetailFile(f));
        float version = 0.0f;
        ASSERT_TRUE(ini.findSection("[fileinfo]"));
        EXPECT_EQ(ini.scan("file_version", " %f", &version), 1);
        EXPECT_EQ(version, 1.0f);
        for (const auto& line : ini.lines()) {
            if (!line.isSection || str::iequals(*line.key, "[fileinfo]"))
                continue;
            const std::string_view section = *line.key;
            const auto bounds = readNodeBounds(ini, section.substr(1, section.size() - 2));
            ASSERT_TRUE(bounds) << section;
            EXPECT_FALSE(bounds->volumeError) << section;
            ++sections;
            for (const auto& v : bounds->volumes)
                (v.kind == BoundingVolumeDesc::Kind::Sphere ? spheres : obbs)++;
            compound += bounds->volumes.size() > 1 ? 1 : 0;
            collidable += bounds->collidable.value_or(false) ? 1 : 0;
            covers += bounds->volumeCoversChildren.value_or(false) ? 1 : 0;
        }
    }
    // Every retail volume line parses; collidable is only ever "no".
    EXPECT_EQ(sections, 520);
    EXPECT_EQ(spheres, 238);
    EXPECT_EQ(obbs, 1352);
    EXPECT_EQ(compound, 186);
    EXPECT_EQ(collidable, 0);
    EXPECT_EQ(covers, 217);
}

TEST(RetailEffect, EveryDistinctEffectReadsToItsEnd) {
    MA_REQUIRE_EXTRACT_DIR();
    const auto files = test::distinctRetailFiles({".cfx"});
    EXPECT_EQ(files.size(), 223u);
    std::map<std::string, int> objects, strings;
    std::size_t paramLists = 0, tracks = 0;
    int noList = 0;
    for (const auto& f : files) {
        SCOPED_TRACE(where(f));
        std::string error;
        const auto cfx = readCfx(test::readRetailFile(f), &error);
        ASSERT_TRUE(cfx) << error;
        EXPECT_FALSE(cfx->truncated);
        EXPECT_FALSE(cfx->unknownType);
        // census.md 4.9: always 2, 1, 3, 0x45, then the lists and the tracks.
        ASSERT_GE(cfx->chunks.size(), 4u);
        EXPECT_EQ(cfx->chunks[0].type, cfx::kEmitters);
        EXPECT_EQ(cfx->chunks[1].type, cfx::kControllers);
        EXPECT_EQ(cfx->chunks[2].type, cfx::kTimedEvents);
        EXPECT_EQ(cfx->chunks[3].type, cfx::kStrings);
        bool tracksStarted = false;
        for (std::size_t i = 4; i < cfx->chunks.size(); ++i) {
            if (cfx->chunks[i].type == cfx::kTrack)
                tracksStarted = true;
            else
                EXPECT_FALSE(tracksStarted) << "a parameter list after a track";
        }
        for (const auto& e : cfx->emitters)
            ++objects[std::format("emitter {}/{}", e.module, e.type)];
        for (const auto& c : cfx->controllers)
            ++objects[std::format("controller {}/{}", c.module, c.type)];
        for (const auto& name : cfx->strings)
            ++strings[str::lower(splitPath(name).ext)];
        paramLists += cfx->paramLists.size();
        tracks += cfx->tracks.size();
        // Every apply action names a list that exists, or 0xffff, which
        // ApplyParamList (MA 0x5e060) ignores as out of range.
        for (const auto& t : cfx->tracks) {
            for (const auto& a : t.actions) {
                EXPECT_LE(a.action, 1);
                if (a.action == 0 && a.paramList >= cfx->paramLists.size()) {
                    EXPECT_EQ(a.paramList, 0xffff);
                    ++noList;
                }
            }
        }
    }
    // fx.md section 2: emitters (1,0) x317, (1,1) x89, (1,2) x2; controllers
    // Linear x683, Exp x590, Sine x56; 309 .node and 89 .mat names.
    EXPECT_EQ(objects["emitter 1/0"], 317);
    EXPECT_EQ(objects["emitter 1/1"], 89);
    EXPECT_EQ(objects["emitter 1/2"], 2);
    EXPECT_EQ(objects["controller 0/1"], 683);
    EXPECT_EQ(objects["controller 0/2"], 590);
    EXPECT_EQ(objects["controller 0/0"], 56);
    EXPECT_EQ(objects.size(), 6u);
    EXPECT_EQ(strings[".node"], 309);
    EXPECT_EQ(strings[".mat"], 89);
    EXPECT_EQ(strings.size(), 2u);
    // census.md 4.9: 2,224 parameter lists and 701 tracks.
    EXPECT_EQ(paramLists, 2224u);
    EXPECT_EQ(tracks, 701u);
    EXPECT_EQ(noList, 7);
}

TEST(RetailRoad, EveryDistinctRoadReads) {
    MA_REQUIRE_EXTRACT_DIR();
    const auto files = test::distinctRetailFiles({".road"});
    EXPECT_EQ(files.size(), 45u);
    for (const auto& f : files) {
        SCOPED_TRACE(where(f));
        std::string error;
        const auto road = readRoadFile(test::readRetailFile(f), &error);
        ASSERT_TRUE(road) << error;
        EXPECT_FALSE(road->roadsError) << road->roadsErrorText;
    }
}

TEST(RetailMap, EveryDistinctPathGraphReads) {
    MA_REQUIRE_EXTRACT_DIR();
    const auto files = test::distinctRetailFiles({".map"});
    EXPECT_EQ(files.size(), 39u);
    std::size_t nodes = 0, links = 0;
    for (const auto& f : files) {
        SCOPED_TRACE(where(f));
        std::string error;
        const auto graph = readPathGraph(test::readRetailFile(f), &error);
        ASSERT_TRUE(graph) << error;
        EXPECT_EQ(graph->quadrantCount, 0);
        EXPECT_EQ(graph->nodes.size(), static_cast<std::size_t>(graph->nodeCount));
        nodes += graph->nodes.size();
        for (const auto& n : graph->nodes)
            links += n.neighbours.size();
    }
    EXPECT_EQ(nodes, 65701u);
    EXPECT_EQ(links, 244348u);
}

TEST(RetailMovie, EveryDistinctDescriptorReads) {
    MA_REQUIRE_EXTRACT_DIR();
    const auto files = test::distinctRetailFiles({".mgv"});
    EXPECT_EQ(files.size(), 57u);
    int sprites = 0, movies = 0, frames = 0;
    std::map<std::string, int> keys;
    for (const auto& f : files) {
        SCOPED_TRACE(where(f));
        std::string error;
        const auto movie = readMovieDesc(test::readRetailFile(f), &error);
        ASSERT_TRUE(movie) << error;
        if (movie->sprite) {
            ++sprites;
            frames += static_cast<int>(movie->frames.size());
            EXPECT_GT(movie->framePeriod, 0.0f);
        } else {
            ++movies;
            ++keys["image " + movie->imageTypeKey];
            ++keys["audio " + movie->audioTypeKey];
            EXPECT_TRUE(str::iendsWith(movie->file, ".bik")) << movie->file;
        }
    }
    // census.md 4.10 says YUV2 and 5.1 in all: only the 8 cinematics on the
    // disc are; the 17 clips inside movies.mgf are X8R8G8B8 without sound.
    EXPECT_EQ(keys["image YUV2"], 8);
    EXPECT_EQ(keys["audio 5.1"], 8);
    EXPECT_EQ(keys["image X8R8G8B8"], 17);
    EXPECT_EQ(keys["audio none"], 17);
    EXPECT_EQ(keys.size(), 4u);
    EXPECT_EQ(movies, 25);
    EXPECT_EQ(sprites, 32);
    EXPECT_EQ(frames, 167);
}

TEST(RetailNode, EveryDistinctNodeTreeLoadsWithItsChildFiles) {
    MA_REQUIRE_EXTRACT_DIR();
    const auto files = test::distinctRetailFiles({".node"});
    std::map<std::string, int> failures;
    int trees = 0, nodes = 0, fromFiles = 0, shadows = 0;
    for (const auto& f : files) {
        const auto* own = test::archiveIndex(f.archive);
        const auto* common = test::archiveIndex("Common.mgf");
        const auto lookup = [&](const std::string& path) -> const test::RetailFile* {
            if (const auto* hit = own->find(path))
                return hit;
            return common ? common->find(path) : nullptr;
        };
        NodeSource source;
        source.read = [&](const std::string& path) -> std::optional<std::vector<std::byte>> {
            const auto* hit = lookup(path);
            if (!hit)
                return std::nullopt;
            return test::readRetailFile(*hit);
        };
        source.exists = [&](const std::string& path) { return lookup(path) != nullptr; };
        std::string error;
        const auto root = loadNodeTree(f.path, source, &error);
        if (!root) {
            ++failures[error.substr(error.rfind(": ") + 2)];
            continue;
        }
        ++trees;
        forEachNode(*root, [&](const NodeDesc& node, int) {
            ++nodes;
            EXPECT_FALSE(node.pending);
            fromFiles += node.childFile.empty() ? 0 : 1;
            shadows += node.shadowMesh ? 1 : 0;
        });
    }
    // Every tree loads with its child files from its own archive or Common.mgf.
    EXPECT_TRUE(failures.empty()) << failures.begin()->first;
    EXPECT_EQ(trees, 1485);
    EXPECT_EQ(nodes, 54606);
    EXPECT_EQ(fromFiles, 343);
    EXPECT_EQ(shadows, 10510);
}

// _critic.md 4: the campaign is one chain from StartCampaign to
// EndCampaign; levelsetup is off for 06b, 07b, 09, 15b and 20b.
TEST(RetailMissions, TheCampaignChainRunsFromStartToEnd) {
    MA_REQUIRE_EXTRACT_DIR();
    const auto* common = test::archiveIndex("Common.mgf");
    ASSERT_NE(common, nullptr);
    const auto* ini = common->find("Missions\\campaign.ini");
    ASSERT_NE(ini, nullptr);
    Campaign campaign;
    campaign.parse(test::readRetailFile(*ini));
    const auto chain = campaign.chain();
    std::vector<std::string> files;
    std::vector<std::string> noSetup;
    for (const auto& s : chain) {
        files.push_back(s.file.value_or("-"));
        if (s.step == CampaignStep::Level)
            noSetup.push_back(s.file.value_or("?"));
    }
    const std::vector<std::string> expected = {"OpeningCinema.mgv",   "Dropship_Crash.mgv",
                                               "Mission01.wdf",       "Grassland_Ambush.mgv",
                                               "Mission02.wdf",       "Mission03.wdf",
                                               "Mission04.wdf",       "Mission05.wdf",
                                               "Wasteland_Tease.mgv", "Mission06a.wdf",
                                               "Mission06b.wdf",      "Mission07a.wdf",
                                               "Mission07b.wdf",      "Mission09.wdf",
                                               "Mission10.wdf",       "Mission12.wdf",
                                               "Mission13.wdf",       "Mission15a.wdf",
                                               "Mission15b.wdf",      "Mission17.wdf",
                                               "Mission18.wdf",       "Mission19.wdf",
                                               "Mission20a.wdf",      "Mission20b.wdf",
                                               "ClosingCinema.mgv",   "-"};
    EXPECT_EQ(files, expected);
    EXPECT_EQ(chain.back().name, "EndCampaign");
    EXPECT_EQ(chain.back().step, CampaignStep::End);
    EXPECT_EQ(noSetup, (std::vector<std::string>{"Mission06b.wdf", "Mission07b.wdf", "Mission09.wdf",
                                                 "Mission15b.wdf", "Mission20b.wdf"}));
}

TEST(RetailMissions, TheMissionTablesRead) {
    MA_REQUIRE_EXTRACT_DIR();
    const auto* common = test::archiveIndex("Common.mgf");
    ASSERT_NE(common, nullptr);
    // MissionTitles: 20 missions and 5 movies numbered 50-54.
    const auto titles = readMissionTitles(test::readRetailFile(*common->find("Missions\\Missiontitles.txt")));
    ASSERT_TRUE(titles);
    ASSERT_EQ(titles->size(), 25u);
    EXPECT_EQ(titles->front().file, "Mission01.wdf");
    EXPECT_EQ(titles->front().titleId, 215);
    EXPECT_EQ(titles->back().number, 54);
    // MissionList: the 20 campaign missions.
    const auto list = readMissionList(test::readRetailFile(*common->find("Missions\\MissionList.ini")));
    ASSERT_TRUE(list);
    ASSERT_EQ(list->size(), 20u);
    EXPECT_EQ(list->back(), "Mission20B");
    // MissionEntryTable: one row per multiplayer .wdf (30; _critic.md 4
    // says 29), game types 1, 3, 4, 6, 9 and 10, title ids 672-683.
    const auto table =
        readMissionEntryTable(test::readRetailFile(*common->find("Multiplay\\MissionEntryTable.ini")));
    ASSERT_TRUE(table);
    EXPECT_EQ(table->size(), 30u);
    std::map<std::int32_t, int> types;
    for (const auto& e : *table) {
        ++types[e.gameType];
        EXPECT_GE(e.titleId, 672);
        EXPECT_LE(e.titleId, 683);
        EXPECT_EQ(e.descriptionId, e.titleId + 1);
        EXPECT_NE(common->find("Multiplay\\" + e.file), nullptr) << e.file;
    }
    EXPECT_EQ(types, (std::map<std::int32_t, int>{{1, 5}, {3, 5}, {4, 6}, {6, 2}, {9, 6}, {10, 6}}));
}
