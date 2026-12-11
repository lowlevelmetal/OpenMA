// Unit G08 on the retail data. Every MABarrel template of the global library
// (\Templates\GlobalEntities.wdf, loaded through MoeSystem::LoadRoot as the
// game loads it) holds its record's values, or the constructor's where the
// record has no key (MA 0x0010bde0 MABarrel::MABarrel, 0x0010e500
// MABarrel::LoadProperties); every MAWeaponLoadout template is one. Then one
// barrel of each class name fires a fixed trigger sequence at the game's
// 33 ms frames (MA 0x0010b510 MABarrel::Fire): the expected shots come from
// the barrel's own data by the listing's rules (a plain gun fires when the
// time since its last shot is above its fire rate; a charge weapon fires on
// release at 50 percent or more; a fused one when its fuse reached the
// minimum). No retail value is written here.
#include "TestData.h"
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/moe/MoeSystem.h"
#include "game/bootstrap/RegisterAll.h"
#include "game/entity/MACorporal.h"
#include "game/weapons/MABarrel.h"
#include "game/weapons/MAWeaponLoadout.h"
#include "moe/EntityStream.h"
#include "moe/PropertyBag.h"
#include "vfs/FileManager.h"
#include "vfs/GameSource.h"
#include "vfs/StreamIO.h"

#include <gtest/gtest.h>

#include <cstdio>
#include <map>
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

struct Global {
    std::unique_ptr<vfs::FileManager> files;
    engine::MoeSystem system;
    moe::EntityStream stream;

    bool load() {
        registerAll(engine::registry());
        files = bootFiles();
        if (!files)
            return false;
        if (!system.createLibrary())
            return false;
        system.setFileManager(files.get());
        if (!system.loadRoot("\\Templates\\GlobalEntities.wdf"))
            return false;
        stream = readStream(*files, "\\Templates\\GlobalEntities.wdf");
        return true;
    }

    std::vector<MoeEntity*> entities() const {
        std::vector<MoeEntity*> v;
        for (MoeEntity* e = system.library()->head(); e; e = e->next())
            v.push_back(e);
        return v;
    }
};

bool flagOf(const moe::PropertyBag& bag, const char* key, bool fallback, bool asBool = false) {
    const Variant v = bag.get(key, Variant::makeInt32(fallback ? 1 : 0));
    return asBool ? v.asBool() : v.asInt32() != 0;
}

void setTimeMs(std::uint32_t ms) {
    // Half a millisecond on, so that ftol(seconds * 1000) gives exactly `ms`.
    engine::gameTimer().reset((static_cast<double>(ms) + 0.5) / 1000.0);
}

} // namespace

TEST(G08Retail, GlobalBarrelsAndLoadoutsLoadTheirRecords) {
    MA_REQUIRE_GAME_DATA();
    Global g;
    ASSERT_TRUE(g.load());
    const std::vector<MoeEntity*> entities = g.entities();
    ASSERT_EQ(entities.size(), g.stream.entities.size());

    const MABarrel d; // the constructor's values
    int barrels = 0;
    int loadouts = 0;
    for (std::size_t i = 0; i < entities.size(); ++i) {
        if (entities[i]->isExactly(classId("MAWeaponLoadout"))) {
            ++loadouts;
            const auto* l = asWeaponLoadout(entities[i]);
            ASSERT_NE(l, nullptr);
            for (std::int32_t c = 0; c < MAWeaponLoadout::kClassCount; ++c)
                EXPECT_EQ(l->level(c), 0);
            continue;
        }
        if (!entities[i]->isExactly(classId("MABarrel")))
            continue;
        ++barrels;
        const MABarrel& b = *asBarrel(entities[i]);
        const moe::PropertyBag bag = g.stream.entities[i].makeBag();
        SCOPED_TRACE(b.description());
        const auto u32 = [&](const char* k, std::uint32_t f) {
            return bag.get(k, Variant::makeUInt32(f)).asUInt32();
        };
        const auto i32 = [&](const char* k, std::int32_t f) {
            return bag.get(k, Variant::makeInt32(f)).asInt32();
        };
        const auto f32 = [&](const char* k, float f) { return bag.get(k, Variant::makeFloat(f)).asFloat(); };
        EXPECT_EQ(b.chargeable(), flagOf(bag, "BarrelCharge", false));
        EXPECT_EQ(b.damaged(), flagOf(bag, "BarrelDamaged", false));
        EXPECT_EQ(b.resetFireEffect(), flagOf(bag, "BarrelResetEffect", false));
        EXPECT_EQ(b.chargeRate(), u32("BarrelChargeRate", d.chargeRate()));
        EXPECT_EQ(b.range(), f32("BarrelRange", d.range()));
        const bool multi = flagOf(bag, "BarrelEngagesMultipleTargets", false, true);
        EXPECT_EQ(b.engagesMultipleTargets(), multi);
        float arc = f32("BarrelEngageArc", d.engageArc());
        float cylinder = f32("BarrelEngageCylinderRadius", d.engageCylinder());
        if (multi) {
            arc = f32("MultiEngageArc", arc);
            cylinder = f32("BarrelMultiEngageCylinderRadius", cylinder);
        }
        EXPECT_EQ(b.engageArc(), arc);
        EXPECT_EQ(b.engageCylinder(), cylinder);
        EXPECT_EQ(b.damage(), u32("BarrelDamage", d.damage()));
        EXPECT_EQ(b.splashDamage(), u32("BarrelSplashDamage", d.splashDamage()));
        EXPECT_EQ(b.fusedAmmo(), flagOf(bag, "BarrelFusedAmmo", false));
        EXPECT_EQ(b.fuseRate(), f32("BarrelFusedTimeUserRate", d.fuseRate()));
        EXPECT_EQ(b.fuseMinTime(), f32("BarrelFusedMinTime", d.fuseMinTime()));
        EXPECT_EQ(b.fuseMaxTime(), f32("BarrelFusedMaxTime", d.fuseMaxTime()));
        EXPECT_EQ(b.fuseTime(), f32("BarrelFusedCurTime", d.fuseTime()));
        EXPECT_EQ(b.fusedDirectDamage(), u32("BarrelFusedDirectDamage", d.fusedDirectDamage()));
        EXPECT_EQ(b.timeToLock(), f32("TimeToLock", d.timeToLock()));
        EXPECT_EQ(b.loseLockRate(), f32("PercentRateToLoseLock", d.loseLockRate()));
        EXPECT_EQ(b.fireRate(), u32("BarrelFireRate", d.fireRate()));
        EXPECT_EQ(b.burstShots(), u32("BarrelBurstShots", d.burstShots()));
        EXPECT_EQ(b.burstFireRate(), u32("BarrelBurstFireRate", d.burstFireRate()));
        EXPECT_EQ(b.maxAmmo(), i32("BarrelMaxAmmo", d.maxAmmo()));
        EXPECT_EQ(b.curAmmo(), i32("BarrelCurAmmo", d.curAmmo()));
        EXPECT_EQ(b.barrelClass(), i32("BarrelClass", d.barrelClass()));
        EXPECT_EQ(b.heatUnits(), f32("BarrelHeats2", d.heatUnits()));
        EXPECT_EQ(b.fireEffect(), u32("BarrelFireEffectID", 0));
        EXPECT_EQ(b.chargeEffect(), u32("BarrelChargeEffectID", 0));
        EXPECT_EQ(b.minChargeDamage(), u32("BarrelMinChargeDamage", d.minChargeDamage()));
        EXPECT_EQ(b.inaccuracyRadius(), f32("BarrelInaccuracyRadius", d.inaccuracyRadius()));
        EXPECT_EQ(b.minInaccuracyArc(), f32("BarrelMinInaccuracyRadiusArc", d.minInaccuracyArc()));
        EXPECT_EQ(b.maxInaccuracyArc(), f32("BarrelMaxInaccuracyRadiusArc", d.maxInaccuracyArc()));
        EXPECT_EQ(b.dropHeight(), f32("BarrelDropHeight", d.dropHeight()));
        const std::string sound = bag.get("BarrelFireSound", Variant::makeString("")).asString();
        EXPECT_EQ(b.fireSound(), sound.substr(0, sound.find('\0')));
        EXPECT_EQ(b.chargeHeatRate(), u32("BarrelChargeHeatRate", d.chargeHeatRate()));
        EXPECT_EQ(b.minChargeHeat(), u32("BarrelMinChargeHeat", d.minChargeHeat()));
        EXPECT_EQ(b.splashRadius(), f32("ProjectileSplashDamageRadius", d.splashRadius()));
        EXPECT_EQ(b.holeSize(), f32("ProjectileBuildingHoleSize", d.holeSize()));
        EXPECT_EQ(b.partialChargeProjectile(), u32("PartialChargeProjectile", 0));
        EXPECT_EQ(b.fizzleEffect(), u32("FizzleEffect", 0));
        EXPECT_EQ(b.partialChargeFire(), u32("PartialChargeFire", 0));
        EXPECT_EQ(b.antiMissile(), flagOf(bag, "AMS", false, true));
        EXPECT_EQ(b.amsDuration(), f32("AMSDuration", d.amsDuration()));
    }
    EXPECT_GT(barrels, 0);
    EXPECT_GT(loadouts, 0);
}

TEST(G08Retail, FireSequencePerBarrelClass) {
    MA_REQUIRE_GAME_DATA();
    Global g;
    ASSERT_TRUE(g.load());

    // The first template of each class name.
    std::map<std::int32_t, const MABarrel*> byName;
    for (MoeEntity* e : g.entities()) {
        if (const MABarrel* b = asBarrel(e); b != nullptr && e->isExactly(classId("MABarrel")))
            byName.emplace(b->barrelClassName(), b);
    }
    ASSERT_GE(byName.size(), 2u);
    int totalShots = 0;
    int chargeOrFuse = 0;

    constexpr std::uint32_t kFrameMs = 33;
    constexpr int kFrames = 90; // about three seconds
    for (const auto& [name, tpl] : byName) {
        SCOPED_TRACE(tpl->description());
        engine::MoeEntityLibrary library;
        library.setTemplateLibrary(g.system.library());
        MACorporal owner;
        owner.setLibrary(&library);
        owner.setUid(library.allocateUid());
        library.registerUid(owner);
        MoeEntity* group = library.createEntity(classId("MoeEntity"));
        group->attachTo(&owner, true);
        auto* barrel = asBarrel(library.cloneEntity(*tpl));
        ASSERT_NE(barrel, nullptr);
        barrel->attachTo(group, true);
        ASSERT_TRUE(barrel->activate());

        // The reference, from the barrel's data.
        const std::uint32_t start = 100000;
        int expectedShots = 0;
        if (!barrel->chargeable() && !barrel->fusedAmmo()) {
            std::uint32_t last = barrel->lastFireMs();
            std::int32_t ammo = barrel->curAmmo();
            for (int f = 0; f < kFrames - 1; ++f) {
                const std::uint32_t now = start + static_cast<std::uint32_t>(f) * kFrameMs;
                const bool loaded = barrel->maxAmmo() == 0 || ammo >= 1;
                if (loaded && now - last > barrel->fireRate()) {
                    ++expectedShots;
                    last = now;
                    ammo = ammo - 1 < 0 ? 0 : ammo - 1;
                }
            }
        } else {
            // The charge and the fuse as the last held frame left them.
            const X87 held = static_cast<X87>((kFrames - 2) * kFrameMs) * 0.001f;
            bool fires = true;
            if (barrel->chargeable()) {
                X87 charge = held * static_cast<X87>(barrel->chargeRate());
                if (100.0f < charge)
                    charge = 100.0f;
                const std::uint32_t percent = ftolU32(charge);
                std::uint32_t damage = ftolU32((static_cast<X87>(percent) * 0.01f) * barrel->damage());
                if (barrel->minChargeDamage() > damage)
                    damage = barrel->minChargeDamage();
                fires = percent >= 50 && damage != 0;
            }
            if (barrel->fusedAmmo()) {
                X87 fuse = held * barrel->fuseRate();
                if (fuse > barrel->fuseMaxTime())
                    fuse = barrel->fuseMaxTime();
                fires = fires && !(static_cast<float>(fuse) < barrel->fuseMinTime());
            }
            const bool loaded = barrel->maxAmmo() == 0 || barrel->curAmmo() >= 1;
            expectedShots = fires && loaded ? 1 : 0;
        }
        if (barrel->damaged())
            expectedShots = 0;

        // The port: press, hold, release; a shot shows as a new lastFire.
        int shots = 0;
        std::uint32_t last = barrel->lastFireMs();
        for (int f = 0; f < kFrames; ++f) {
            const std::uint32_t now = start + static_cast<std::uint32_t>(f) * kFrameMs;
            setTimeMs(now);
            const std::uint32_t trigger = f == 0             ? barrel_trigger::Pressed
                                          : f == kFrames - 1 ? barrel_trigger::Released
                                                             : barrel_trigger::Held;
            barrel->fire(1, nullptr, false, trigger, nullptr, nullptr, nullptr, 1.0f, false, false, 0.0f,
                         false);
            if (barrel->lastFireMs() != last) {
                ++shots;
                last = barrel->lastFireMs();
            }
        }
        EXPECT_EQ(shots, expectedShots) << "class name " << name;
        totalShots += shots;
        if (barrel->chargeable() || barrel->fusedAmmo())
            ++chargeOrFuse;
        library.destroyEntityTree(*group);
    }
    EXPECT_GT(totalShots, static_cast<int>(byName.size())); // the plain guns fire repeatedly
    std::printf("G08: %zu barrel class names, %d charge or fuse barrels, %d shots\n", byName.size(),
                chargeOrFuse, totalShots);
}
