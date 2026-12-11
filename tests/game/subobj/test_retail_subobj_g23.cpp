// Unit G23 on the retail data (docs/parity/G23-subobj-modifiers-a.md): every
// .mtb modifier tree of every archive of the disc loaded through the Moe
// runtime; the records of G23's ten classes are made as their classes (no
// stand-ins) with the fields their records hold, as the loaders read them.
// Skips without OPENMA_GAME_DATA.
#include "SubObjTestSupport.h"
#include "TestData.h"
#include "core/StringUtil.h"
#include "game/gui/ComponentColor.h"
#include "game/subobj/MAModSubObjRotSnap.h"
#include "game/subobj/MAModSubObjectCamShake.h"
#include "game/subobj/MAModSubObjectDecalStamp.h"
#include "game/subobj/MAModSubObjectLensFilter.h"
#include "game/subobj/MAModSubObjectMoeEFX.h"
#include "game/subobj/MAModSubObjectMoveFX.h"
#include "game/subobj/MAModSubObjectShield.h"
#include "game/subobj/MAModSubObjectShow.h"
#include "game/subobj/MAModSubObjectSpawn.h"
#include "game/subobj/MAModSubObjectUVAnimate.h"
#include "moe/ClassRegistry.h"
#include "moe/EntityStream.h"
#include "moe/PropertyBag.h"
#include "vfs/MgfArchive.h"
#include "vfs/Vfs.h"

#include <iostream>
#include <map>
#include <set>
#include <string>

using namespace ma;
using namespace ma::engine;
using namespace ma::game;
using moe::Variant;

namespace {

const std::set<std::string> kG23Classes = {
    "MAModSubObjectShield",     "MAModSubObjectUVAnimate", "MAModSubObjectDecalStamp", "MAModSubObjectMoveFX",
    "MAModSubObjectCamShake",   "MAModSubObjectSpawn",     "MAModSubObjectMoeEFX",     "MAModSubObjRotSnap",
    "MAModSubObjectLensFilter", "MAModSubObjectShow"};

std::string className(std::uint32_t id) {
    const moe::ClassInfo* info = moe::findClass(moe::ClassFamily::Moe, id);
    return info ? std::string(info->name) : std::string();
}

std::string cString(const std::string& s) {
    return s.substr(0, s.find('\0'));
}

std::vector<MoeEntity*> listOf(const MoeEntityLibrary& library) {
    std::vector<MoeEntity*> out;
    for (MoeEntity* e = library.head(); e; e = e->next())
        out.push_back(e);
    return out;
}

void expectVec3(const Vec3& a, const Vec3& b) {
    EXPECT_EQ(a.x, b.x);
    EXPECT_EQ(a.y, b.y);
    EXPECT_EQ(a.z, b.z);
}

// The fields a record gives a modifier of G23's classes, as its loader reads
// them (the defaults are the constructors').
void checkFields(const MoeEntity& e, const std::string& cls, const moe::PropertyBag& bag) {
    const auto f32 = [&](const char* key, float def) {
        return bag.get(key, Variant::makeFloat(def)).asFloat();
    };
    const auto u32 = [&](const char* key, std::uint32_t def) {
        return bag.get(key, Variant::makeUInt32(def)).asUInt32();
    };
    const auto i32 = [&](const char* key, std::int32_t def) {
        return bag.get(key, Variant::makeInt32(def)).asInt32();
    };
    const auto v3 = [&](const char* key, Vec3 def) { return bag.get(key, Variant::makeVec3(def)).asVec3(); };
    const auto str = [&](const char* key) {
        return cString(bag.get(key, Variant::makeString("")).asString());
    };
    if (cls == "MAModSubObjectShow") {
        const auto& m = static_cast<const MAModSubObjectShow&>(e);
        EXPECT_EQ(m.show(), i32("Enable", 1) != 0);
        EXPECT_EQ(m.enableTree(), i32("EnableTree", 1) != 0);
    } else if (cls == "MAModSubObjectSpawn") {
        EXPECT_EQ(static_cast<const MAModSubObjectSpawn&>(e).subObjHeading(), f32("SubObjHeading", 0.0f));
    } else if (cls == "MAModSubObjectCamShake") {
        EXPECT_EQ(static_cast<const MAModSubObjectCamShake&>(e).maxPositionOffset(),
                  f32("MaxPositionOffset", 1.0f));
    } else if (cls == "MAModSubObjRotSnap") {
        const auto& m = static_cast<const MAModSubObjRotSnap&>(e);
        expectVec3(m.snapTo(), v3("SnapTo", Vec3{}));
        EXPECT_EQ(m.snapSpeed(), f32("SnapSpeed", 4.0f));
    } else if (cls == "MAModSubObjectMoveFX") {
        EXPECT_EQ(static_cast<const MAModSubObjectMoveFX&>(e).effectFile(), str("EffectFile"));
    } else if (cls == "MAModSubObjectMoeEFX") {
        const auto& m = static_cast<const MAModSubObjectMoeEFX&>(e);
        EXPECT_EQ(m.effectId(), u32("MAEffectID", 0));
        expectVec3(m.minScale(), v3("MinScale", Vec3{1.0f, 1.0f, 1.0f}));
        expectVec3(m.maxScale(), v3("MaxScale", Vec3{1.0f, 1.0f, 1.0f}));
        expectVec3(m.scaleDelta(), v3("ScaleDelta", Vec3{}));
        expectVec3(m.offsetDelta(), v3("OffsetDelta", Vec3{}));
        EXPECT_EQ(m.orientation(), f32("Orientation", 0.0f));
    } else if (cls == "MAModSubObjectDecalStamp") {
        const auto& m = static_cast<const MAModSubObjectDecalStamp&>(e);
        EXPECT_EQ(m.materialName(), str("Material"));
        EXPECT_EQ(m.scaleStart(), f32("ScaleStart", 1.0f));
        EXPECT_EQ(m.scaleEnd(), f32("ScaleEnd", 50.0f));
        EXPECT_EQ(m.scaleDelta(), f32("ScaleDelta", 100.0f));
        EXPECT_EQ(m.blendStart(), f32("BlendStart", 1.0f));
        EXPECT_EQ(m.blendEnd(), f32("BlendEnd", 1.0f));
        EXPECT_EQ(m.blendDelta(), f32("BlendDelta", 100.0f));
        EXPECT_EQ(m.colorTransition(), f32("ColorTransition", 0.0f));
        const ColorF start = ColorF::fromPacked(u32("ColorStart", 0xffffffffu));
        for (int i = 0; i < 4; ++i)
            EXPECT_EQ(m.colorStart()[static_cast<std::size_t>(i)], start.v[i]);
        const ColorF finalColor = ColorF::fromPacked(u32("ColorFinal", 0xffff0000u));
        for (int i = 0; i < 4; ++i)
            EXPECT_EQ(m.colorFinal()[static_cast<std::size_t>(i)], finalColor.v[i]);
        EXPECT_EQ(m.translate(), i32("Translate", 0) != 0);
    } else if (cls == "MAModSubObjectShield") {
        const auto& m = static_cast<const MAModSubObjectShield&>(e);
        EXPECT_EQ(m.uSpeed(), f32("Uspeed", 1.0f));
        EXPECT_EQ(m.vSpeed(), f32("Vspeed", 1.0f));
        EXPECT_EQ(m.unlit(), bag.get("Unlit", Variant::makeUInt32(1)).asBool());
    } else if (cls == "MAModSubObjectUVAnimate") {
        const auto& m = static_cast<const MAModSubObjectUVAnimate&>(e);
        EXPECT_EQ(m.uSpeed(), f32("Uspeed", 1.0f));
        EXPECT_EQ(m.vSpeed(), f32("Vspeed", 1.0f));
        EXPECT_EQ(m.unlit(), bag.get("Unlit", Variant::makeUInt32(0)).asBool());
        EXPECT_EQ(m.shaderType(), u32("ShaderType", 0));
    } else if (cls == "MAModSubObjectLensFilter") {
        const auto& m = static_cast<const MAModSubObjectLensFilter&>(e);
        EXPECT_EQ(m.texture(), str("Texture"));
        const ColorF c = ColorF::fromPacked(u32("Color", 0xff000000u));
        for (int i = 0; i < 4; ++i)
            EXPECT_EQ(m.colour()[static_cast<std::size_t>(i)], c.v[i]);
        EXPECT_EQ(m.startAlpha(), f32("StartAlpha", 0.0f));
        EXPECT_EQ(m.endAlpha(), f32("EndAlpha", 0.0f));
        EXPECT_EQ(m.deltaAlpha(), f32("DeltaAlpha", 0.0f));
        EXPECT_EQ(m.curAlpha(), f32("CurAlpha", 0.0f));
    }
}

} // namespace

// Every .mtb file of every archive: the records of G23's classes become
// entities of those classes, loaded as their loaders read them.
TEST(RetailSubObjG23, EveryModifierTreeLoadsTheUnitsClasses) {
    MA_REQUIRE_GAME_DATA();
    game::test::registerUnits();
    const vfs::Vfs* disc = ma::test::gameData();
    ASSERT_TRUE(disc);
    std::map<std::string, int> perClass;
    int files = 0;
    for (const auto& entry : disc->listFiles()) {
        if (!str::iendsWith(entry.path, ".mgf"))
            continue;
        const std::string archiveName = entry.path.substr(entry.path.find_last_of("/\\") + 1);
        const auto archive = ma::test::gameArchive(archiveName);
        if (!archive)
            continue;
        for (std::size_t i = 0; i < archive->entries().size(); ++i) {
            const std::string path = archive->entryPath(i);
            if (!str::iendsWith(path, ".mtb"))
                continue;
            SCOPED_TRACE(archiveName + ":" + path);
            const auto file = archive->openEntry(archive->entries()[i]);
            ASSERT_TRUE(file);
            std::string error;
            const auto stream = moe::readEntityStream(file->readAll(), &error);
            ASSERT_TRUE(stream) << error;
            ++files;
            MoeEntityLibrary lib;
            ASSERT_TRUE(lib.instantiate(*stream));
            const auto entities = listOf(lib);
            ASSERT_EQ(entities.size(), stream->entities.size());
            for (std::size_t r = 0; r < entities.size(); ++r) {
                const std::string cls = className(stream->entities[r].classId);
                if (!kG23Classes.contains(cls))
                    continue;
                ++perClass[cls];
                const MoeEntity* e = entities[r];
                EXPECT_TRUE(e->isExactly(classId(cls))) << cls;
                EXPECT_EQ(e->standInFor(), 0u) << cls;
                checkFields(*e, cls, stream->entities[r].makeBag());
            }
        }
    }
    EXPECT_GT(files, 158);
    // The census of the shipped trees (units.json data_instances): every
    // class but MAModSubObjRotSnap is used.
    for (const std::string& cls : kG23Classes) {
        if (cls == "MAModSubObjRotSnap")
            EXPECT_EQ(perClass.count(cls), 0u);
        else
            EXPECT_GT(perClass[cls], 0) << cls;
    }
    for (const auto& [cls, n] : perClass)
        std::cout << "  " << cls << ": " << n << " in " << files << " .mtb files\n";
}
