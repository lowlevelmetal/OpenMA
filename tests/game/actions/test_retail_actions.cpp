// Unit G29 on the retail data (docs/parity/G29-actions.md): Mission01's
// level loaded through the Moe runtime with the global templates; every
// action record becomes an entity of its class (no stand-ins) with the
// fields its LoadProperties reads from the record, saves the same keys back,
// sits under a trigger or a group (MAAction::IsValidParent), and the camera
// actions collect their references on activation. Skips without
// OPENMA_GAME_DATA.
#include "ActionTestSupport.h"
#include "TestData.h"
#include "engine/moe/MoeSystem.h"
#include "game/mission/actions/MAAction.h"
#include "game/mission/actions/MAActionAI.h"
#include "game/mission/actions/MAActionAttribute.h"
#include "game/mission/actions/MAActionCamera.h"
#include "game/mission/actions/MAActionDropShip.h"
#include "game/mission/actions/MAActionGameCondition.h"
#include "game/mission/actions/MAActionMissionVariableSet.h"
#include "game/mission/actions/MAActionMoeEFX.h"
#include "game/mission/actions/MAActionPopupMenu.h"
#include "game/mission/actions/MAActionRemoveEntity.h"
#include "game/mission/actions/MAActionResponse.h"
#include "game/mission/actions/MAActionSound.h"
#include "moe/ClassRegistry.h"
#include "moe/EntityStream.h"
#include "moe/PropertyBag.h"
#include "vfs/FileManager.h"
#include "vfs/GameSource.h"
#include "vfs/StreamIO.h"

#include <iostream>
#include <map>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::engine;
using namespace ma::game;
using moe::Variant;

namespace {

std::string className(std::uint32_t id) {
    const moe::ClassInfo* info = moe::findClass(moe::ClassFamily::Moe, id);
    return info ? std::string(info->name) : std::string();
}

std::string cString(const std::string& s) {
    return s.substr(0, s.find('\0'));
}

// The class an entity is or stands in for.
std::uint32_t classOf(const MoeEntity& e) {
    return e.standInFor() != 0 ? e.standInFor() : e.classInfo()->id;
}

// The fields a record gives an action, as the loaders read them (the
// defaults are the constructors').
void checkFields(const MoeEntity& e, const std::string& cls, const moe::PropertyBag& bag) {
    const auto u32 = [&](const char* key, std::uint32_t def) {
        return bag.get(key, Variant::makeUInt32(def)).asUInt32();
    };
    const auto i32 = [&](const char* key, std::int32_t def) {
        return bag.get(key, Variant::makeInt32(def)).asInt32();
    };
    if (cls == "MAActionAI") {
        const auto& a = static_cast<const MAActionAI&>(e);
        EXPECT_EQ(a.setUid(), u32("AISet", 0));
        EXPECT_EQ(a.entityUid(), u32("ActionEntity", 0));
        EXPECT_EQ(a.enable(), i32("EnableAI", 0) != 0);
    } else if (cls == "MAActionRemoveEntity") {
        const auto& a = static_cast<const MAActionRemoveEntity&>(e);
        EXPECT_EQ(a.setUid(), u32("ActionSet", 0));
        EXPECT_EQ(a.entityUid(), u32("ActionEntity", 0));
        EXPECT_EQ(a.showKillEffect(), i32("ShowKillEffect", 1) != 0);
    } else if (cls == "MAActionSound") {
        const auto& a = static_cast<const MAActionSound&>(e);
        EXPECT_EQ(a.soundEvent(), cString(bag.get("SoundEvent", Variant::makeString("")).asString()));
        EXPECT_EQ(a.interruptible(), i32("InterruptableSound", 1) != 0);
        EXPECT_EQ(a.interrupts(), i32("InterruptsOtherSound", 1) != 0);
        EXPECT_EQ(a.stopsMusic(), i32("StopsMusic", 0) != 0);
    } else if (cls == "MAActionMissionVariableSet") {
        const auto& a = static_cast<const MAActionMissionVariableSet&>(e);
        EXPECT_EQ(a.variable(), i32("MissionVariableSet", 0));
        EXPECT_EQ(a.state(), i32("VariableState", 0) != 0);
    } else if (cls == "MAActionPopupMenu") {
        const auto& a = static_cast<const MAActionPopupMenu&>(e);
        EXPECT_EQ(a.captionTextId(), u32("CaptionTextID", 0));
        EXPECT_EQ(a.bodyTextId(), u32("BodyTextID", 0));
    } else if (cls == "MAActionCamera") {
        const auto& a = static_cast<const MAActionCamera&>(e);
        EXPECT_EQ(a.delay(), bag.get("Delay", Variant::makeFloat(0.0f)).asFloat());
    } else if (cls == "MAActionGameCondition") {
        EXPECT_EQ(static_cast<const MAActionGameCondition&>(e).condition(), i32("GameCondition", 0));
    } else if (cls == "MAActionResponse") {
        const auto& a = static_cast<const MAActionResponse&>(e);
        EXPECT_EQ(a.setUid(), u32("ResponseSet", 0));
        EXPECT_EQ(a.entityUid(), u32("ActionEntity", 0));
        EXPECT_EQ(a.activateResponse(), i32("ResponseActivate", 1) != 0);
    } else if (cls == "MAActionMoeEFX") {
        EXPECT_EQ(static_cast<const MAActionMoeEFX&>(e).effectId(), u32("Moe Effect ID", 0));
    } else if (cls == "MAActionDropShip") {
        const auto& a = static_cast<const MAActionDropShip&>(e);
        EXPECT_EQ(a.entityUid(), u32("ActionEntity", 0));
        EXPECT_EQ(a.takeOff(), i32("TakeOff", 0) != 0);
        EXPECT_EQ(a.land(), i32("Land", 0) != 0);
        EXPECT_EQ(a.crash(), i32("Crash", 0) != 0);
    } else if (cls == "MAActionAttribute") {
        const auto& a = static_cast<const MAActionAttribute&>(e);
        EXPECT_EQ(a.setUid(), u32("ActionSet", 0));
        EXPECT_EQ(a.entityUid(), u32("ActionEntity", 0));
        EXPECT_EQ(a.modifier(), u32("Modifier", 0));
        EXPECT_EQ(a.delta(), bag.get("ModifierDelta", Variant::makeFloat(0.0f)).asFloat());
    }
}

} // namespace

TEST(RetailActions, Mission01ActionsLoadAsTheirClasses) {
    MA_REQUIRE_GAME_DATA();
    game::test::g29::registerUnits();
    vfs::GameSource source = *ma::test::gameSource();
    std::string error;
    std::vector<std::string> packages = vfs::bootPackagePaths();
    packages.push_back("D:\\Mission01.mgf");
    const auto files = vfs::mountPackages(source, packages, false, &error);
    ASSERT_TRUE(files) << error;

    MoeSystem global;
    ASSERT_TRUE(global.createLibrary());
    global.setFileManager(files.get());
    ASSERT_TRUE(global.loadRoot("\\Templates\\GlobalEntities.wdf"));
    MoeSystem level;
    ASSERT_TRUE(level.createLibrary());
    level.setFileManager(files.get());
    MoeEntityLibrary& lib = *level.library();
    lib.setTemplateLibrary(global.library());
    ASSERT_TRUE(level.loadRoot("\\Missions\\Mission01.wdf"));

    // The level's records by stream UID.
    vfs::StreamIO s;
    ASSERT_TRUE(s.open(files.get(), "\\Missions\\Mission01.wdf", vfs::StreamIO::kRead));
    std::vector<std::byte> data(s.size());
    ASSERT_EQ(s.read(data), data.size());
    const auto stream = moe::readEntityStream(data, &error);
    ASSERT_TRUE(stream) << error;
    std::map<std::uint32_t, const moe::EntityRecord*> recordByFileUid;
    for (const auto& record : stream->entities)
        recordByFileUid[record.makeBag().get("UID", Variant::makeInt32(0)).asUInt32()] = &record;

    const std::uint32_t actionId = classId("MAAction");
    const std::uint32_t triggerId = classId("MATrigger");
    const std::uint32_t groupId = classId("MAGroup");
    std::map<std::string, int> perClass;
    std::vector<MAActionCamera*> cameras;
    for (MoeEntity* e = lib.head(); e; e = e->next()) {
        if (!moe::isKindOf(moe::ClassFamily::Moe, classOf(*e), actionId))
            continue;
        const std::string cls = className(classOf(*e));
        SCOPED_TRACE(cls);
        ++perClass[cls];
        EXPECT_EQ(e->standInFor(), 0u) << "made as its class";
        EXPECT_TRUE(e->isExactly(classId(cls)));
        EXPECT_TRUE(e->hasFlag(moe_flag::Group));
        // The parent: a trigger or a group (IsValidParent's rule; the parents'
        // classes are other units' and stand in, so their ids are compared).
        ASSERT_NE(e->parent(), nullptr);
        const std::uint32_t parent = classOf(*e->parent());
        EXPECT_TRUE(moe::isKindOf(moe::ClassFamily::Moe, parent, triggerId) ||
                    moe::isKindOf(moe::ClassFamily::Moe, parent, groupId))
            << className(parent);
        const auto it = recordByFileUid.find(e->fileUid());
        ASSERT_NE(it, recordByFileUid.end());
        const moe::PropertyBag bag = it->second->makeBag();
        checkFields(*e, cls, bag);
        // Saving writes back every key the loader read, with the same value.
        moe::PropertyBag saved;
        EXPECT_TRUE(e->saveProperties(saved));
        for (const auto& entry : saved.entries()) {
            const Variant* original = bag.find(entry.hash);
            if (original == nullptr)
                continue;
            EXPECT_EQ(entry.value.asString(), original->asString()) << moe::keyName(entry.hash).value_or("?");
        }
        if (cls == "MAActionCamera")
            cameras.push_back(static_cast<MAActionCamera*>(e));
    }

    // The census of Mission01 (objects.md Appendix A, units.json).
    EXPECT_EQ(perClass["MAActionAI"], 37);
    EXPECT_EQ(perClass["MAActionAttribute"], 1);
    EXPECT_EQ(perClass["MAActionCamera"], 2);
    EXPECT_EQ(perClass["MAActionDropShip"], 1);
    EXPECT_EQ(perClass["MAActionGameCondition"], 2);
    EXPECT_EQ(perClass["MAActionMissionVariableSet"], 5);
    EXPECT_EQ(perClass["MAActionMoeEFX"], 1);
    EXPECT_EQ(perClass["MAActionPopupMenu"], 4);
    EXPECT_EQ(perClass["MAActionRemoveEntity"], 11);
    EXPECT_EQ(perClass["MAActionResponse"], 2);
    EXPECT_EQ(perClass["MAActionSound"], 16);

    // MA 0x0016aa70 MAActionCamera::Activate: each camera action collects the
    // UIDs its references name; each names an entity of the level.
    for (MAActionCamera* camera : cameras) {
        EXPECT_TRUE(camera->activate());
        EXPECT_FALSE(camera->cameras().empty());
        for (std::uint32_t uid : camera->cameras())
            EXPECT_NE(lib.findByUid(uid, true), nullptr) << std::hex << uid;
    }
    for (const auto& [cls, n] : perClass)
        std::cout << "  " << cls << ": " << n << "\n";
}
