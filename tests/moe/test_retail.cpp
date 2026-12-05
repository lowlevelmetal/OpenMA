// Every distinct entity stream (.wdf, .sdf, .mtb) and DBNode stream (.ggf,
// .cbx) of the retail data parses, every class id resolves except the known
// unregistered ones, and the totals match the census of the data
// (local/re/maps/census.md 4.6/4.7).
//
// The files come from the extracted archives: $OPENMA_EXTRACT_DIR, or
// work/extract beside the OPENMA_GAME_DATA folder (local/disc and
// local/work/extract in the maintainer's tree), one folder per archive with
// its _manifest.tsv. TODO(vfs): read the archives of the mounted game data
// instead once the vfs module can.
#include "TestData.h"
#include "core/File.h"
#include "core/StringUtil.h"
#include "moe/ClassRegistry.h"
#include "moe/DBNodeStream.h"
#include "moe/EntityLibrary.h"
#include "moe/EntityStream.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <fstream>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <vector>

using namespace ma;
using namespace ma::moe;

namespace {

namespace fs = std::filesystem;

const fs::path* extractDir() {
    static const std::optional<fs::path> dir = []() -> std::optional<fs::path> {
        std::error_code ec;
        if (const char* env = std::getenv("OPENMA_EXTRACT_DIR"); env && *env)
            if (fs::is_directory(str::toPath(env), ec))
                return str::toPath(env);
        if (const auto* data = test::gameData(); data && !data->isImage) {
            const fs::path p = data->path.parent_path() / "work" / "extract";
            if (fs::is_directory(p, ec))
                return p;
        }
        return std::nullopt;
    }();
    return dir ? &*dir : nullptr;
}

struct RetailFile {
    std::string ext;  // lower case, without the dot
    std::string name; // "<archive>:<path>"
    fs::path path;
};

// The first copy of every distinct content (by the manifests' content CRC and
// size) of the five stream extensions, over every archive.
const std::vector<RetailFile>& retailFiles() {
    static const std::vector<RetailFile> files = [] {
        std::vector<RetailFile> out;
        std::set<std::tuple<std::string, std::string, std::string>> seen; // ext, crc, size
        std::vector<fs::path> archives;
        std::error_code ec;
        for (const auto& e : fs::directory_iterator(*extractDir(), ec))
            if (e.is_directory(ec) && str::iendsWith(str::fromPath(e.path().filename()), ".mgf"))
                archives.push_back(e.path());
        std::sort(archives.begin(), archives.end());
        for (const auto& archive : archives) {
            std::ifstream manifest(archive / "_manifest.tsv");
            std::string line;
            std::getline(manifest, line); // header: index path size offset crc ...
            while (std::getline(manifest, line)) {
                const auto cols = str::split(line, '\t');
                if (cols.size() < 5)
                    continue;
                const std::string_view path = cols[1];
                const auto dot = path.rfind('.');
                if (dot == std::string_view::npos)
                    continue;
                const std::string ext = str::lower(path.substr(dot + 1));
                if (ext != "wdf" && ext != "sdf" && ext != "mtb" && ext != "ggf" && ext != "cbx")
                    continue;
                if (!seen.emplace(ext, std::string(cols[4]), std::string(cols[2])).second)
                    continue;
                std::string rel(path);
                for (char& c : rel)
                    if (c == '\\')
                        c = '/';
                while (!rel.empty() && rel.front() == '/')
                    rel.erase(rel.begin());
                out.push_back({ext, str::fromPath(archive.filename()) + ":" + std::string(path),
                               archive / str::toPath(rel)});
            }
        }
        return out;
    }();
    return files;
}

#define MA_REQUIRE_EXTRACTED_DATA()                                                                          \
    do {                                                                                                     \
        MA_REQUIRE_GAME_DATA();                                                                              \
        if (!extractDir())                                                                                   \
            GTEST_SKIP() << "no extracted archives: set OPENMA_EXTRACT_DIR, or keep them in work/extract "   \
                            "beside the OPENMA_GAME_DATA folder";                                            \
    } while (0)

struct Tally {
    std::size_t files = 0;
    std::size_t records = 0;
    std::map<std::uint32_t, std::size_t> types;
    std::map<std::string, std::size_t> classes;
};

} // namespace

TEST(RetailMoe, EveryEntityStreamParsesAndLoads) {
    MA_REQUIRE_EXTRACTED_DATA();
    std::map<std::string, Tally> tally;
    std::size_t maxString = 0, duplicateKeys = 0, nestedDB = 0, nestedObjects = 0;
    std::set<std::uint32_t> nestedClasses, unresolvedKeys, unresolvedNestedKeys;
    for (const auto& f : retailFiles()) {
        if (f.ext != "wdf" && f.ext != "sdf" && f.ext != "mtb")
            continue;
        SCOPED_TRACE(f.name);
        const auto data = file::readBinary(f.path);
        ASSERT_TRUE(data);
        std::string error;
        const auto s = readEntityStream(*data, &error);
        ASSERT_TRUE(s) << error;
        EXPECT_EQ(s->bytesRead, data->size()); // every stream ends exactly at its end
        EXPECT_EQ(s->header.version, 1u);
        EXPECT_EQ(s->entities.size(), s->header.entityCount);
        auto& t = tally[f.ext];
        ++t.files;
        t.records += s->entities.size();
        for (const auto& e : s->entities) {
            const auto name = className(ClassFamily::Moe, e.classId);
            ASSERT_TRUE(name) << std::format("class {:#010x}", e.classId);
            if (!findClass(ClassFamily::Moe, e.classId)) {
                EXPECT_TRUE(*name == "CSubObjectNode" || *name == "MAVariantTable") << *name;
            }
            ++t.classes[std::string(*name)];
            for (const auto& p : e.properties) {
                ++t.types[static_cast<std::uint32_t>(p.value.type())];
                if (!keyName(p.keyHash))
                    unresolvedKeys.insert(p.keyHash);
                duplicateKeys += p.value.type() != VariantType::None && !p.inBag;
                if (p.value.type() == VariantType::String)
                    maxString = std::max(maxString, p.value.string().size());
                if (p.value.type() == VariantType::Blob && isDBNodeStream(p.value.blob())) {
                    // The MAVariantTable blob: a DBNode stream of type MAVariantDB.
                    const auto db = readDBNodeStream(p.value.blob(), 0x914dc5d0u, &error);
                    ASSERT_TRUE(db) << error;
                    EXPECT_EQ(db->bytesRead, p.value.blob().size());
                    ++nestedDB;
                    nestedObjects += db->objects.size();
                    for (const auto& o : db->objects) {
                        if (!findClass(ClassFamily::Runtime, o.classId))
                            nestedClasses.insert(o.classId);
                        for (const auto& q : o.properties)
                            if (!keyName(q.keyHash))
                                unresolvedNestedKeys.insert(q.keyHash);
                    }
                }
            }
        }
        // The load: a root for every stream, nothing left loading.
        EntityLibrary lib;
        const auto loaded = lib.instantiate(*s);
        EXPECT_NE(loaded.root, nullptr);
        for (const Entity* e : loaded.entities)
            EXPECT_FALSE(e->hasFlag(entity_flag::Loading));
    }

    // census.md 4.6: 52 .wdf (30,842 entities), 5 .sdf (19), 562 .mtb (16,545).
    EXPECT_EQ(tally["wdf"].files, 52u);
    EXPECT_EQ(tally["wdf"].records, 30842u);
    EXPECT_EQ(tally["sdf"].files, 5u);
    EXPECT_EQ(tally["sdf"].records, 19u);
    EXPECT_EQ(tally["mtb"].files, 562u);
    EXPECT_EQ(tally["mtb"].records, 16545u);
    EXPECT_EQ(tally["wdf"].types, (std::map<std::uint32_t, std::size_t>{{1, 30842},
                                                                        {3, 514896},
                                                                        {4, 345},
                                                                        {6, 273549},
                                                                        {7, 231524},
                                                                        {9, 101447},
                                                                        {11, 23286},
                                                                        {12, 1059},
                                                                        {13, 105},
                                                                        {14, 2754},
                                                                        {16, 1364}}));
    EXPECT_EQ(tally["mtb"].types, (std::map<std::uint32_t, std::size_t>{{1, 16545},
                                                                        {3, 108463},
                                                                        {4, 180},
                                                                        {6, 133848},
                                                                        {7, 22044},
                                                                        {9, 34991},
                                                                        {11, 7201},
                                                                        {14, 20},
                                                                        {16, 375}}));
    EXPECT_EQ(tally["sdf"].types, (std::map<std::uint32_t, std::size_t>{
                                      {1, 19}, {3, 370}, {6, 165}, {7, 4}, {9, 149}, {16, 20}}));
    EXPECT_EQ(tally["wdf"].classes["MACorporal"], 9524u);
    EXPECT_EQ(tally["wdf"].classes["MAVariantTable"], 5u);
    EXPECT_EQ(tally["mtb"].classes["CSubObjectNode"], 9715u);
    EXPECT_EQ(tally["wdf"].classes.size(), 76u);
    EXPECT_EQ(tally["mtb"].classes.size(), 28u);
    EXPECT_EQ(tally["sdf"].classes.size(), 6u);
    // The original's string buffer holds 515 characters and a NUL.
    EXPECT_LT(maxString, 516u);
    EXPECT_EQ(duplicateKeys, 0u);
    // The 5 Frosty levels' MAVariantTable blobs. Their objects are of classes
    // the retail executable does not register (an editor's).
    EXPECT_EQ(nestedDB, 5u);
    EXPECT_EQ(nestedObjects, 3130u);
    EXPECT_EQ(nestedClasses.size(), 5u);
    // Every key the data stores has a name in the dictionary but three whose
    // string is not known: the MAVariantTable blob key, one key of MARoot
    // and one shared by MASky2, MACloud, MACorporal and MABuilding. Of the
    // editor classes inside MAVariantDB, all keys but six are named.
    EXPECT_EQ(unresolvedKeys, (std::set<std::uint32_t>{0x5cf26922u, 0x4e24e4c5u, 0x6f055678u}));
    EXPECT_EQ(unresolvedNestedKeys, (std::set<std::uint32_t>{0x5f583d9bu, 0xb2bcb421u, 0x07f51149u,
                                                             0xe7a5c8f1u, 0x52b531acu, 0xa7f75a2du}));
}

TEST(RetailMoe, EveryDBNodeStreamParses) {
    MA_REQUIRE_EXTRACTED_DATA();
    std::map<std::string, Tally> tally;
    std::size_t notStored = 0;
    std::set<std::uint32_t> unresolvedKeys;
    for (const auto& f : retailFiles()) {
        if (f.ext != "ggf" && f.ext != "cbx")
            continue;
        SCOPED_TRACE(f.name);
        const auto data = file::readBinary(f.path);
        ASSERT_TRUE(data);
        std::string error;
        // ObjectDB::LoadFile passes the type its caller wants: 0 for GoGui
        // forms, CRC("ChatterBox") for the sound databases.
        const std::uint32_t streamType = f.ext == "cbx" ? 0x45d754beu : 0u;
        const auto s = readDBNodeStream(*data, streamType, &error);
        ASSERT_TRUE(s) << error;
        EXPECT_EQ(s->bytesRead, data->size());
        auto& t = tally[f.ext];
        ++t.files;
        t.records += s->objects.size();
        for (const auto& o : s->objects) {
            const auto name = className(ClassFamily::Runtime, o.classId);
            // One object of TacticalMap.ggf ("RADAR_camera") has an unregistered id.
            if (!name) {
                EXPECT_EQ(o.classId, 0x94204817u);
            }
            ++t.classes[name ? std::string(*name) : std::format("{:#010x}", o.classId)];
            for (const auto& p : o.properties) {
                ++t.types[static_cast<std::uint32_t>(p.value.type())];
                notStored += !p.inBag;
                if (!keyName(p.keyHash))
                    unresolvedKeys.insert(p.keyHash);
                if (p.value.type() == VariantType::String) {
                    EXPECT_EQ(p.value.string().find('\0'), std::string::npos);
                }
            }
        }
    }
    // census.md 4.7: 107 .ggf (2,003 objects), 4 .cbx (1,277 objects).
    EXPECT_EQ(tally["ggf"].files, 107u);
    EXPECT_EQ(tally["ggf"].records, 2003u);
    EXPECT_EQ(tally["cbx"].files, 4u);
    EXPECT_EQ(tally["cbx"].records, 1277u);
    EXPECT_EQ(tally["ggf"].types,
              (std::map<std::uint32_t, std::size_t>{
                  {3, 21029}, {4, 5}, {6, 15186}, {7, 7936}, {9, 4872}, {11, 2003}, {12, 6391}, {15, 430}}));
    EXPECT_EQ(tally["cbx"].types,
              (std::map<std::uint32_t, std::size_t>{{3, 3835}, {6, 5108}, {7, 6170}, {9, 1997}, {16, 1456}}));
    EXPECT_EQ(tally["ggf"].classes["MAComponentDebugText"], 848u);
    EXPECT_EQ(tally["ggf"].classes["0x94204817"], 1u);
    EXPECT_EQ(tally["cbx"].classes["ChatterObjWav"], 720u);
    EXPECT_EQ(notStored, 0u); // no rotations, no duplicate keys
    EXPECT_TRUE(unresolvedKeys.empty()) << unresolvedKeys.size() << " keys without a name";
}
