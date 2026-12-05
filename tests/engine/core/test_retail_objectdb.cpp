// Every distinct DBNode stream of the retail data (.ggf GoGui forms, .cbx
// Chatter sound databases) loads through moe::readDBNodeStream into a
// DBNodeDB (engine/core/ObjectDB.h), one database per file as the game
// loads them, with every object a plain DBNode: the node counts match the
// census (local/re/maps/census.md 4.7: 2,003 and 1,277 objects), every
// node gets a run-time id, and the component links make one consistent
// tree per file, rooted at its first object.
#include "TestData.h"
#include "core/StringUtil.h"
#include "engine/core/ObjectDB.h"
#include "vfs/GameSource.h"
#include "vfs/MgfArchive.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <tuple>
#include <vector>

using namespace ma;
using namespace ma::engine;

namespace {

// A database that makes a plain DBNode for every class, the GoGui and
// Chatter classes not being ported yet (and one TacticalMap.ggf object having
// an unregistered class, which the original's loader would fault on).
struct PlainDB : DBNodeDB {
    explicit PlainDB(std::string_view type) { setStreamType(type); }
    std::unique_ptr<RuntimeObj> instantiate(std::uint32_t) override { return std::make_unique<DBNode>(); }
};

struct StreamFile {
    std::string ext;
    std::string name;
    std::vector<std::byte> data;
};

std::vector<StreamFile> distinctStreams() {
    std::vector<StreamFile> out;
    const vfs::GameSource* source = test::gameSource();
    if (!source || !source->files)
        return out;
    std::vector<std::string> archives;
    for (const std::string& p : vfs::packagePaths(*source->files))
        archives.push_back(p.substr(3));
    std::ranges::sort(
        archives, [](const std::string& a, const std::string& b) { return str::lower(a) < str::lower(b); });
    std::set<std::tuple<std::string, std::uint32_t, std::uint32_t>> seen;
    for (const std::string& name : archives) {
        const auto archive = test::gameArchive(name);
        if (!archive)
            continue;
        for (std::size_t i = 0; i < archive->entries().size(); ++i) {
            const auto& entry = archive->entries()[i];
            const std::string path = archive->entryPath(i);
            const auto dot = path.rfind('.');
            if (dot == std::string::npos)
                continue;
            const std::string ext = str::lower(std::string_view(path).substr(dot + 1));
            if (ext != "ggf" && ext != "cbx")
                continue;
            if (!seen.emplace(ext, entry.crc, entry.size).second)
                continue;
            const auto file = archive->openEntry(entry);
            if (!file)
                continue;
            out.push_back({ext, name + ":" + path, file->readAll()});
        }
    }
    return out;
}

} // namespace

TEST(RetailObjectDB, EveryDBNodeStreamLoadsIntoTrees) {
    MA_REQUIRE_GAME_DATA();
    std::map<std::string, std::size_t> files, nodes, linked;
    std::size_t fileIdsMissing = 0;
    for (const StreamFile& f : distinctStreams()) {
        SCOPED_TRACE(f.name);
        // ObjectDB::LoadFile's callers: GoGuiForm (type 0) and ChatterBoxDB.
        PlainDB db(f.ext == "cbx" ? "ChatterBox" : "");
        SerializeObj* first = db.read(f.data);
        ASSERT_TRUE(first);
        EXPECT_EQ(first, db.firstNode());
        ++files[f.ext];
        std::set<std::uint32_t> ids;
        std::size_t count = 0;
        std::vector<const DBNode*> roots;
        for (const DBNode* n = db.firstNode(); n; n = n->nextNode()) {
            ++count;
            EXPECT_EQ(n->flags() & DBNode::kLoading, 0u);
            EXPECT_TRUE(ids.insert(n->id()).second) << "id " << n->id() << " twice";
            EXPECT_NE(n->id(), 0u);
            EXPECT_EQ(db.findById(n->id()), n);
            fileIdsMissing += n->fileId() == 0;
            // The links are consistent: a child's parent is the node, the
            // siblings share it.
            for (const DBNode* c = n->child(); c; c = c->sibling()) {
                EXPECT_EQ(c->parent(), n) << n->description() << " / " << c->description();
                ++linked[f.ext];
            }
            if (!n->parent())
                roots.push_back(n);
        }
        ASSERT_EQ(roots.size(), 1u);
        EXPECT_EQ(roots[0], first);
        // A walk from the root meets every node once.
        std::size_t walked = 0;
        DBNode::traversePreOrder(
            static_cast<DBNode*>(first), reinterpret_cast<std::uintptr_t>(&walked),
            [](DBNode*, std::uintptr_t arg) {
                ++*reinterpret_cast<std::size_t*>(arg);
                return true;
            },
            nullptr);
        EXPECT_EQ(walked, db.records().size());
        EXPECT_EQ(count, db.records().size());
        EXPECT_EQ(db.idMapSize(), count);
        nodes[f.ext] += count;
    }
    EXPECT_EQ(files["ggf"], 107u);
    EXPECT_EQ(nodes["ggf"], 2003u);
    EXPECT_EQ(files["cbx"], 4u);
    EXPECT_EQ(nodes["cbx"], 1277u);
    EXPECT_EQ(fileIdsMissing, 0u);
    // Every node but the files' roots is some node's child.
    EXPECT_EQ(linked["ggf"] + files["ggf"], nodes["ggf"]);
    EXPECT_EQ(linked["cbx"] + files["cbx"], nodes["cbx"]);
}
