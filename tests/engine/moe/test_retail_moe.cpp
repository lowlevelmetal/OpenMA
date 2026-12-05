// The Moe runtime on the retail streams: the global library
// (\Templates\GlobalEntities.wdf), \Templates\LocalEntities.wdf and the first
// mission (\Missions\Mission01.wdf), loaded through the file manager as
// MoeSystem::LoadRoot loads them (MA 0x0006b970, 0x0006bbf0, 0x00070a00,
// 0x00070270), with the classes not ported yet standing in as MoeEntity.
//
// The reference is computed here from the same file's records: each entity's
// stream UID, description and tree links (file UIDs, the later of two equal
// UIDs owning it), and the UIDs the original's reallocation rule gives.
#include "MoeTestSupport.h"
#include "TestData.h"
#include "engine/moe/MoeEntitySet.h"
#include "engine/moe/MoeSystem.h"
#include "moe/ClassRegistry.h"
#include "moe/PropertyBag.h"
#include "vfs/FileManager.h"
#include "vfs/GameSource.h"
#include "vfs/StreamIO.h"

#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::engine;

namespace {

std::unique_ptr<vfs::FileManager> bootFiles() {
    vfs::GameSource source = *ma::test::gameSource();
    std::string error;
    auto files = vfs::mountPackages(source, vfs::bootPackagePaths(), false, &error);
    EXPECT_TRUE(files) << error;
    return files;
}

moe::EntityStream readStream(vfs::FileManager& files, const char* path) {
    vfs::StreamIO s;
    EXPECT_TRUE(s.open(&files, path, vfs::StreamIO::kRead)) << path;
    std::vector<std::byte> data(s.size());
    EXPECT_EQ(s.read(data), data.size());
    std::string error;
    auto stream = moe::readEntityStream(data, &error);
    EXPECT_TRUE(stream) << path << ": " << error;
    return stream ? std::move(*stream) : moe::EntityStream{};
}

std::uint32_t u32(const moe::PropertyBag& bag, const char* key) {
    return bag.get(key, moe::Variant::makeInt32(0)).asUInt32();
}

// Checks a library that loaded `stream` into an empty list: entity i is
// record i, with the record's class (or a stand-in for it), description,
// stream UID, the UID the reallocation rule gives, and the links the records
// name. Returns the number of records of unregistered classes.
int checkAgainstStream(const MoeEntityLibrary& lib, const moe::EntityStream& stream) {
    const auto entities = engine::test::listOf(lib);
    EXPECT_EQ(entities.size(), stream.entities.size());
    if (entities.size() != stream.entities.size())
        return -1;

    std::vector<moe::PropertyBag> bags;
    for (const auto& r : stream.entities)
        bags.push_back(r.makeBag());

    // The UIDs: kept unless below 0x100 or taken by an earlier entity;
    // otherwise the counter's next free value (from 0x100, never 0).
    std::set<std::uint32_t> taken;
    std::uint32_t counter = MoeEntityLibrary::kFirstUidCounter;
    std::map<std::uint32_t, std::size_t> byFileUid; // the later duplicate wins
    int unknown = 0;
    for (std::size_t i = 0; i < entities.size(); ++i) {
        const MoeEntity* e = entities[i];
        const auto& bag = bags[i];
        const std::uint32_t fileUid = u32(bag, "UID");
        std::uint32_t uid = fileUid;
        if (taken.contains(uid) || uid < MoeEntityLibrary::kFirstUidCounter) {
            do
                uid = ++counter;
            while (uid == 0 || taken.contains(uid));
        }
        taken.insert(uid);
        byFileUid[fileUid] = i;
        EXPECT_EQ(e->fileUid(), fileUid) << i;
        EXPECT_EQ(e->uid(), uid) << i;
        EXPECT_EQ(e->description(), bag.get("Description", moe::Variant::makeString("")).asString()) << i;
        EXPECT_FALSE(e->hasFlag(moe_flag::Loading));
        const std::uint32_t cls = stream.entities[i].classId;
        if (!moe::findClass(moe::ClassFamily::Moe, cls)) {
            ++unknown;
            EXPECT_TRUE(e->isExactly(classId("MoeEntity"))) << i;
        } else if (e->standInFor() != 0) {
            EXPECT_EQ(e->standInFor(), cls) << i;
        } else {
            EXPECT_TRUE(e->isExactly(cls)) << i;
        }
    }
    const auto entityOf = [&](std::uint32_t fileUid) -> const MoeEntity* {
        const auto it = byFileUid.find(fileUid);
        return it == byFileUid.end() ? nullptr : entities[it->second];
    };
    for (std::size_t i = 0; i < entities.size(); ++i) {
        const MoeEntity* e = entities[i];
        EXPECT_EQ(e->parent(), entityOf(u32(bags[i], "parent"))) << i;
        EXPECT_EQ(e->child(), entityOf(u32(bags[i], "child"))) << i;
        EXPECT_EQ(e->sibling(), entityOf(u32(bags[i], "sibling"))) << i;
    }
    EXPECT_EQ(lib.root(), entityOf(stream.header.rootUid));
    return unknown;
}

TEST(MoeRetail, LoadsTheGlobalLibraryLocalEntitiesAndMission01) {
    MA_REQUIRE_GAME_DATA();
    engine::test::registerMoeRuntime();
    const auto files = bootFiles();
    ASSERT_TRUE(files);

    MoeSystem global;
    ASSERT_TRUE(global.createLibrary());
    global.setFileManager(files.get());
    ASSERT_TRUE(global.loadRoot("\\Templates\\GlobalEntities.wdf"));
    const auto globalStream = readStream(*files, "\\Templates\\GlobalEntities.wdf");
    EXPECT_EQ(checkAgainstStream(*global.library(), globalStream), 0);
    MoeEntity* globalRoot = global.library()->root();
    ASSERT_TRUE(globalRoot);
    EXPECT_EQ(globalRoot->description(), "Global Entities");
    EXPECT_EQ(globalRoot->standInFor(), classId("MARoot"));
    EXPECT_EQ(globalRoot->uid(), 0x100u) << "0x100 itself is kept";
    EXPECT_EQ(globalRoot->countTree(), 2182);
    EXPECT_TRUE(global.library()->uidMapLookups()) << "LoadRoot turns the map lookups on afterwards";

    MoeSystem local;
    ASSERT_TRUE(local.createLibrary());
    local.setFileManager(files.get());
    ASSERT_TRUE(local.loadRoot("\\Templates\\LocalEntities.wdf"));
    EXPECT_EQ(local.library()->root()->description(), "Local Entities");
    EXPECT_EQ(local.library()->root()->uid(), 0x101u) << "file UID 1 is reallocated";

    MoeSystem level;
    ASSERT_TRUE(level.createLibrary());
    level.setFileManager(files.get());
    MoeEntityLibrary& lib = *level.library();
    lib.setTemplateLibrary(global.library());
    ASSERT_TRUE(level.loadRoot("\\Missions\\Mission01.wdf"));
    const auto levelStream = readStream(*files, "\\Missions\\Mission01.wdf");
    const int unknown = checkAgainstStream(lib, levelStream);
    EXPECT_GE(unknown, 0);
    MoeEntity* root = lib.root();
    ASSERT_TRUE(root);
    EXPECT_EQ(root->description(), "Root Node");
    EXPECT_EQ(root->standInFor(), classId("MARoot"));
    EXPECT_EQ(root->countTree(), 1182) << "every entity of the level is in the root's tree";

    // Validate (slot 2) fails exactly for the level's entities whose template
    // the global library lacks (the data has some: trees and a vehicle of
    // Mission01 name templates GlobalEntities.wdf does not hold); every
    // template found has the entity's class.
    std::set<std::uint32_t> globalUids;
    for (MoeEntity* e = global.library()->head(); e; e = e->next())
        globalUids.insert(e->uid());
    int missing = 0;
    for (const auto& record : levelStream.entities) {
        const std::uint32_t tpl = u32(record.makeBag(), "TemplateID");
        if (tpl != 0 && !globalUids.contains(tpl))
            ++missing;
    }
    int invalid = 0;
    int missingReported = 0;
    std::string error;
    for (MoeEntity* e = lib.head(); e; e = e->next()) {
        if (!e->validate(nullptr, error)) {
            ++invalid;
            missingReported += error == "Entity has a missing template (check global library)" ? 1 : 0;
        }
    }
    EXPECT_EQ(invalid, missing);
    EXPECT_EQ(missingReported, missing);

    // The activation pass of Game::InitLevel (gameobj.md 4.4): pre-order with
    // InitEntityCB in phase 1, descending only below activated entities.
    traversePreOrder(*root, [](MoeEntity& e) { return MoeSystem::initEntityCB(e, 1); },
                     &MoeSystem::executeEnabledFilter);
    int active = 0;
    for (MoeEntity* e = lib.head(); e; e = e->next())
        active += e->hasFlag(moe_flag::ExecuteEnabled) ? 1 : 0;
    EXPECT_EQ(active, 1182);
    // The sets now list the entities that name them.
    std::size_t memberships = 0;
    std::size_t listed = 0;
    for (MoeEntity* e = lib.head(); e; e = e->next()) {
        memberships += e->setMemberships().size();
        if (const MoeEntitySet* set = MoeEntitySet::fromEntity(e))
            listed += set->members().size();
    }
    EXPECT_GT(memberships, 0u);
    EXPECT_GE(listed, memberships);

    // The mission header read: the reader stops after the root and clears the
    // flag (MA 0x000ce2c0 Game::LoadMissionHeader sets it).
    MoeSystem header;
    ASSERT_TRUE(header.createLibrary());
    header.setFileManager(files.get());
    MoeEntityLibrary::setLoadFirstEntityOnly(true);
    ASSERT_TRUE(header.loadRoot("\\Missions\\Mission01.wdf"));
    EXPECT_FALSE(MoeEntityLibrary::loadFirstEntityOnly());
    EXPECT_EQ(engine::test::listOf(*header.library()).size(), 1u);
    EXPECT_EQ(header.library()->root()->description(), "Root Node");

    // A file that is not there loads nothing.
    EXPECT_FALSE(header.loadRoot("\\Missions\\NoSuchMission.wdf"));
}

} // namespace
