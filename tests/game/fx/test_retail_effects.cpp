// Unit G21 on the retail data: every effect, wreck and pickup record of the
// global templates, the first mission and a multiplayer level becomes its
// own class (none is a stand-in) with its record's values, or the
// constructor's where the record has no key (MA 0x001309f0, 0x00131740,
// 0x00123ae0, 0x00124270, 0x00130180, 0x001306b0, 0x0012faa0, 0x0012ffd0,
// 0x0017aca0, 0x0017b4e0, 0x000cfa50, 0x000d0890, 0x00188db0, 0x00189020,
// 0x00179d90, 0x0017a260); and every effect template the data names (a
// corporal's DestroyedEffect and HitEffect, a cluster's EffectUID), every
// wreck template (CorporalDestroyed of a corporal that is no building) and
// every power-up template of a drop instantiates (World::SpawnTemplate) as
// an entity of the class the code expects of it: MAEffect (MACorporal's
// SpawnEffect, MA 0x000e77f0), MACorporalDestroyed (MACorporal::Preload, MA
// 0x000e9c20) and MAPowerUp (MAPowerupDrop::SpawnPowerups, MA 0x00188ae0).
// The reference values are computed here from the same files' records.
#include "TestData.h"
#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/moe/MoeSystem.h"
#include "game/bootstrap/RegisterAll.h"
#include "game/entity/MACorporal.h"
#include "game/fx/MACorporalDestroyed.h"
#include "game/fx/MAEffect.h"
#include "game/fx/MAEffectCluster.h"
#include "game/fx/MAEffectShield.h"
#include "game/fx/MARubble.h"
#include "game/pickups/MACrateGenerator.h"
#include "game/pickups/MAPowerUp.h"
#include "game/pickups/MAPowerupDrop.h"
#include "game/world/World.h"
#include "moe/EntityStream.h"
#include "moe/PropertyBag.h"
#include "vfs/FileManager.h"
#include "vfs/GameSource.h"
#include "vfs/StreamIO.h"

#include <gtest/gtest.h>

#include <array>
#include <cstdio>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <vector>

using namespace ma;
using namespace ma::game;
using engine::classId;
using engine::MoeEntity;
using moe::Variant;

namespace {

constexpr std::array<std::string_view, 8> kClasses = {
    "MAEffect",  "MAEffectCluster", "MAEffectShield",  "MARubble", "MACorporalDestroyed",
    "MAPowerUp", "MAPowerupDrop",   "MACrateGenerator"};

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

std::string stringOf(const moe::PropertyBag& bag, const char* key) {
    std::string s = bag.get(key, Variant::makeString("")).asString();
    const std::size_t nul = s.find('\0');
    if (nul != std::string::npos)
        s.resize(nul);
    return s;
}

// The fields every record of the unit's classes loads, against its record.
void checkEffectFields(const MAEffect& e, const moe::PropertyBag& bag) {
    EXPECT_EQ(e.blastDamage(), bag.get("EffectBlastDamage", Variant::makeUInt32(0)).asUInt32());
    EXPECT_EQ(e.blastRadius(), bag.get("EffectBlastRadius", Variant::makeFloat(0.0f)).asFloat());
    EXPECT_EQ(e.blastDelay(), bag.get("EffectBlastDelay", Variant::makeFloat(0.0f)).asFloat());
    EXPECT_EQ(e.blastDone(), bag.get("EffectBlastDamageDone", Variant::makeInt32(0)).asInt32() != 0);
    EXPECT_EQ(e.playerIndex(), -1);
    // MAEntity's LoadProperties sets Indestructible from the record (0 by
    // default) over the constructor's 1.
    EXPECT_EQ(e.indestructible(), bag.get("Indestructible", Variant::makeInt32(0)).asInt32() != 0);
}

void checkFields(const MoeEntity& entity, std::string_view name, const moe::PropertyBag& bag) {
    if (name == "MAEffect" || name == "MAEffectCluster" || name == "MAEffectShield" || name == "MARubble")
        checkEffectFields(static_cast<const MAEffect&>(entity), bag);
    if (name == "MAEffectCluster") {
        const auto& c = static_cast<const MAEffectCluster&>(entity);
        EXPECT_EQ(c.effectUid(), bag.get("EffectUID", Variant::makeUInt32(0)).asUInt32());
        EXPECT_EQ(c.linearSpacing(), bag.get("LinearSpacing", Variant::makeFloat(0.0f)).asFloat());
        EXPECT_EQ(c.numberOfEffects(), bag.get("NumberOfEffects", Variant::makeUInt32(0)).asUInt32());
        EXPECT_EQ(c.spacingTime(), bag.get("SpacingTime", Variant::makeFloat(0.0f)).asFloat());
        EXPECT_EQ(c.initialDelay(), bag.get("InitalDelay", Variant::makeFloat(3.0f)).asFloat());
    } else if (name == "MAEffectShield") {
        const auto& s = static_cast<const MAEffectShield&>(entity);
        EXPECT_EQ(s.radius(), bag.get("Radius", Variant::makeFloat(1.0f)).asFloat());
        EXPECT_EQ(s.strength(), 0.5f);
    } else if (name == "MARubble") {
        const auto& r = static_cast<const MARubble&>(entity);
        EXPECT_EQ(r.damage(), bag.get("Damage", Variant::makeUInt32(0)).asUInt32());
        EXPECT_EQ(r.accumulationTime(), bag.get("AccumulationTime", Variant::makeUInt32(0)).asUInt32());
    } else if (name == "MACorporalDestroyed") {
        const auto& d = static_cast<const MACorporalDestroyed&>(entity);
        EXPECT_EQ(d.damageTimer(), bag.get("DamageTimer", Variant::makeFloat(0.0f)).asFloat());
        EXPECT_EQ(d.damageAmount(), bag.get("DamageAmount", Variant::makeFloat(0.0f)).asFloat());
        EXPECT_FALSE(d.registered());
    } else if (name == "MAPowerUp") {
        const auto& p = static_cast<const MAPowerUp&>(entity);
        EXPECT_EQ(p.armor(), bag.get("PowerupArmor", Variant::makeInt32(0)).asInt32());
        EXPECT_EQ(p.refillAmmo(), bag.get("RefillAllAmmo", Variant::makeInt32(0)).asInt32() != 0);
        static const char* const kOld[3] = {"PowerupPrimary", "PowerupSecondary", "PowerupTactical"};
        for (int i = 0; i < MAPowerUp::kWeaponClasses; ++i) {
            std::int32_t expect = i < 3 ? bag.get(kOld[i], Variant::makeInt32(0)).asInt32() : 0;
            char key[40];
            std::snprintf(key, sizeof key, "PowerupWeaponFireClass%d", i);
            expect = bag.get(key, Variant::makeInt32(expect)).asInt32();
            EXPECT_EQ(p.weaponUpgrade(i), expect) << key;
        }
        EXPECT_EQ(p.sound(), stringOf(bag, "PowerupSound"));
        EXPECT_EQ(p.hudIcon(), stringOf(bag, "HUDIconImage"));
        EXPECT_EQ(p.cloaking(), bag.get("EnableCloaking", Variant::makeInt32(0)).asInt32() != 0);
        EXPECT_EQ(p.cloakingDuration(), bag.get("CloakingDuration", Variant::makeFloat(0.0f)).asFloat());
        EXPECT_FALSE(p.collected());
        EXPECT_EQ(p.hudIconIndex(), -1);
    } else if (name == "MAPowerupDrop") {
        const auto& d = static_cast<const MAPowerupDrop&>(entity);
        EXPECT_EQ(d.powerupTemplate(), bag.get("PowerupDrop", Variant::makeUInt32(0)).asUInt32());
        EXPECT_EQ(d.numPowerups(), bag.get("NumPowerups", Variant::makeUInt32(1)).asUInt32());
    } else if (name == "MACrateGenerator") {
        const auto& g = static_cast<const MACrateGenerator&>(entity);
        EXPECT_EQ(g.respawnTime(), bag.get("RespawnTime", Variant::makeFloat(120.0f)).asFloat());
    }
}

// Every record of the unit's classes in `stream` against the library's
// entity in the same place; the counts per class go into `counts`.
void checkLibrary(engine::MoeEntityLibrary& library, const moe::EntityStream& stream,
                  std::map<std::string_view, int>& counts) {
    std::vector<MoeEntity*> entities;
    for (MoeEntity* e = library.head(); e; e = e->next())
        entities.push_back(e);
    ASSERT_EQ(entities.size(), stream.entities.size());
    for (std::size_t i = 0; i < entities.size(); ++i) {
        for (std::string_view name : kClasses) {
            if (stream.entities[i].classId != classId(name))
                continue;
            SCOPED_TRACE(std::string(name) + " " + entities[i]->description());
            ++counts[name];
            ASSERT_TRUE(entities[i]->isExactly(classId(name))) << "a stand-in";
            checkFields(*entities[i], name, stream.entities[i].makeBag());
        }
    }
}

// The template `uid` instantiated without scene nodes, loadouts or
// activation answers whether it is of `className` (kind of, or exactly);
// the instance is destroyed again.
bool templateIs(engine::MoeEntityLibrary& library, std::uint32_t uid, std::string_view className,
                bool exactly) {
    MoeEntity* e = World::get().spawnTemplate(&library, uid, false, false, false); // MA 0x000cb450
    if (!e)
        return false;
    const bool ok = exactly ? e->isExactly(classId(className)) : e->isKindOf(classId(className));
    library.destroyEntityTree(*e);
    return ok;
}

} // namespace

TEST(G21Retail, EffectsWrecksAndPickupsLoadTheirRecords) {
    MA_REQUIRE_GAME_DATA();
    game::registerAll();
    const auto files = bootFiles();
    ASSERT_TRUE(files);

    engine::MoeSystem global;
    ASSERT_TRUE(global.createLibrary());
    global.setFileManager(files.get());
    ASSERT_TRUE(global.loadRoot("\\Templates\\GlobalEntities.wdf"));
    std::map<std::string_view, int> counts;
    {
        SCOPED_TRACE("GlobalEntities");
        checkLibrary(*global.library(), readStream(*files, "\\Templates\\GlobalEntities.wdf"), counts);
    }

    for (const char* level : {"\\Missions\\Mission01.wdf", "\\Multiplay\\DES_Colosseum.wdf"}) {
        SCOPED_TRACE(level);
        engine::MoeSystem system;
        ASSERT_TRUE(system.createLibrary());
        system.setFileManager(files.get());
        engine::MoeEntityLibrary& lib = *system.library();
        lib.setTemplateLibrary(global.library());
        ASSERT_TRUE(system.loadRoot(level));
        checkLibrary(lib, readStream(*files, level), counts);

        // The templates the level's entities name instantiate as the classes
        // the code expects.
        std::set<std::uint32_t> effects;
        std::set<std::uint32_t> wrecks;
        std::set<std::uint32_t> powerUps;
        for (MoeEntity* e = lib.head(); e; e = e->next()) {
            if (MACorporal* c = asCorporal(e)) {
                if (c->destroyedEffect() != 0)
                    effects.insert(c->destroyedEffect());
                if (c->hitEffect() != 0)
                    effects.insert(c->hitEffect());
                if (c->destroyedTemplate() != 0 && !c->isKindOf(classId("MABuilding")))
                    wrecks.insert(c->destroyedTemplate());
            }
            if (e->isExactly(classId("MAEffectCluster")))
                effects.insert(static_cast<MAEffectCluster*>(e)->effectUid());
            if (MAPowerupDrop* d = asPowerupDrop(e))
                powerUps.insert(d->powerupTemplate());
        }
        EXPECT_FALSE(effects.empty());
        for (std::uint32_t uid : effects)
            EXPECT_TRUE(templateIs(lib, uid, "MAEffect", false)) << "effect template " << uid;
        for (std::uint32_t uid : wrecks)
            EXPECT_TRUE(templateIs(lib, uid, "MACorporalDestroyed", true)) << "wreck template " << uid;
        EXPECT_FALSE(powerUps.empty());
        for (std::uint32_t uid : powerUps)
            EXPECT_TRUE(templateIs(lib, uid, "MAPowerUp", true)) << "power-up template " << uid;
    }
    // The classes the plan counts in these files (units.json data
    // instances) are all here.
    EXPECT_GT(counts["MAEffect"], 0);
    EXPECT_GT(counts["MACorporalDestroyed"], 0);
    EXPECT_GT(counts["MAPowerUp"], 0);
    EXPECT_GT(counts["MAPowerupDrop"], 0);
    EXPECT_GT(counts["MACrateGenerator"], 0);
}
