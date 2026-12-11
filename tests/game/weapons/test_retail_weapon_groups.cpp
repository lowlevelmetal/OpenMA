// Unit G43 on the retail data: the global library
// (\Templates\GlobalEntities.wdf, loaded through MoeSystem::LoadRoot as the
// game loads it) holds the weapon group and reference templates the
// loadouts are built from. Each is a real MAWpnGrp or MAWpnGrpRef whose
// fields are its record's values (MA 0x00113d90, 0x001283a0); with the
// library as its own template library every one validates (MA 0x00113bd0:
// the barrel and projectile templates exist with their classes; MA
// 0x00128230: the group template is an MAWpnGrp), except the groups without
// a projectile template (jump jets) and the references without a group (the
// 'Mech templates' empty bays), which fail with the original's texts. The
// reference is computed here from the same file's records.
#include "TestData.h"
#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/moe/MoeSystem.h"
#include "game/bootstrap/RegisterAll.h"
#include "game/weapons/MAWpnGrp.h"
#include "game/weapons/MAWpnGrpRef.h"
#include "moe/EntityStream.h"
#include "moe/PropertyBag.h"
#include "vfs/FileManager.h"
#include "vfs/GameSource.h"
#include "vfs/StreamIO.h"

#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::game;
using engine::classId;
using engine::MoeEntity;
using moe::Variant;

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

} // namespace

TEST(G43Retail, GlobalWeaponGroupTemplatesLoadTheirRecordsAndValidate) {
    MA_REQUIRE_GAME_DATA();
    game::registerAll();
    const auto files = bootFiles();
    ASSERT_TRUE(files);

    engine::MoeSystem global;
    ASSERT_TRUE(global.createLibrary());
    global.setFileManager(files.get());
    ASSERT_TRUE(global.loadRoot("\\Templates\\GlobalEntities.wdf"));
    engine::MoeEntityLibrary& lib = *global.library();
    lib.setTemplateLibrary(&lib);
    const moe::EntityStream stream = readStream(*files, "\\Templates\\GlobalEntities.wdf");

    std::vector<MoeEntity*> entities;
    for (MoeEntity* e = lib.head(); e; e = e->next())
        entities.push_back(e);
    ASSERT_EQ(entities.size(), stream.entities.size());

    int groups = 0;
    int references = 0;
    int groupsWithoutProjectile = 0;
    int emptyReferences = 0;
    for (std::size_t i = 0; i < entities.size(); ++i) {
        MoeEntity* e = entities[i];
        const moe::PropertyBag bag = stream.entities[i].makeBag();
        SCOPED_TRACE(e->description());
        if (e->isExactly(classId("MAWpnGrp"))) {
            ++groups;
            MAWpnGrp* g = asWpnGrp(e);
            ASSERT_NE(g, nullptr);
            EXPECT_EQ(g->barrelTemplate(), bag.get("BarrelTemplate", Variant::makeUInt32(0)).asUInt32());
            EXPECT_EQ(g->projectileTemplate(),
                      bag.get("ProjectileTemplate", Variant::makeUInt32(0)).asUInt32());
            EXPECT_EQ(g->fireClass(), bag.get("WeaponFireClass", Variant::makeInt32(0)).asInt32());
            EXPECT_EQ(g->upgradeLevel(), bag.get("WpnUpgradeLevel", Variant::makeInt32(0)).asInt32());
            std::string error;
            const bool valid = g->validate(nullptr, error);
            if (g->projectileTemplate() == 0) { // a few groups (jump jets) have none
                EXPECT_FALSE(valid);
                EXPECT_EQ(error, "Weapon Group is not associated with a valid projectile template");
                ++groupsWithoutProjectile;
            } else {
                EXPECT_TRUE(valid) << error;
            }
        } else if (e->isExactly(classId("MAWpnGrpRef"))) {
            ++references;
            MAWpnGrpRef* r = asWpnGrpRef(e);
            ASSERT_NE(r, nullptr);
            EXPECT_EQ(r->groupTemplate(), bag.get("WeaponGroupRef", Variant::makeUInt32(0)).asUInt32());
            EXPECT_EQ(r->weaponBay(), bag.get("WeaponBay", Variant::makeUInt32(0)).asUInt32());
            EXPECT_EQ(r->fireClass(), bag.get("WeaponFireClass", Variant::makeInt32(0)).asInt32());
            EXPECT_EQ(r->upgradeLevel(), bag.get("WeaponUpgradeLevel", Variant::makeInt32(0)).asInt32());
            std::string error;
            const bool valid = r->validate(nullptr, error);
            if (r->groupTemplate() == 0) { // the empty bays of the 'Mech templates
                EXPECT_FALSE(valid);
                EXPECT_EQ(error, "Weapon Group not found in template database");
                ++emptyReferences;
            } else {
                EXPECT_TRUE(valid) << error;
            }
        }
    }
    EXPECT_GT(groups, groupsWithoutProjectile);
    EXPECT_GT(references, emptyReferences);
    lib.setTemplateLibrary(nullptr);
}
