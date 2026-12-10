// Unit G30 on the retail data (docs/parity/G30-chatterbox.md): the four
// sound databases (\Sound\SFX.cbx, Music.cbx, MusicB.cbx, MusicC.cbx) loaded
// into the ChatterBox's database as World::LoadGlobalLibraries does, the
// voice waves localized to English, the event map built; every event the
// executable names is found, and every wave's path resolves to an entry of
// the .d1Bank banks the game loads. Also checks the data facts the port
// relies on (no 3D Mix event; every memory wave played on a 2D voice belongs
// to a 2D event). Skips without OPENMA_GAME_DATA.
#include "TestData.h"
#include "audio/D1Bank.h"
#include "core/Crc32.h"
#include "game/audio/ChatterBox.h"
#include "game/audio/ChatterObjEvent.h"
#include "game/audio/ChatterObjWav.h"
#include "game/world/WorldTestSupport.h"
#include "vfs/FileManager.h"
#include "vfs/GameSource.h"

#include <gtest/gtest.h>

#include <functional>
#include <iostream>
#include <map>
#include <optional>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::game;
using engine::DBNode;

namespace {

std::unique_ptr<vfs::FileManager> bootFiles() {
    vfs::GameSource source = *ma::test::gameSource();
    std::string error;
    auto files = vfs::mountPackages(source, vfs::bootPackagePaths(), false, &error);
    EXPECT_TRUE(files) << error;
    return files;
}

void walk(DBNode* node, const std::function<void(DBNode*)>& visit) {
    visit(node);
    for (DBNode* c = node->child(); c != nullptr; c = c->sibling())
        walk(c, visit);
}

class RetailChatter : public ma::game::test::WorldTest {
protected:
    void TearDown() override {
        ChatterBox::destroyInstance();
        ma::game::test::WorldTest::TearDown();
    }
};

} // namespace

TEST_F(RetailChatter, LoadLocalizeAndResolveEveryWave) {
    MA_REQUIRE_GAME_DATA();
    auto files = bootFiles();
    ASSERT_TRUE(files);
    ASSERT_TRUE(ChatterBox::createInstance());
    ChatterBox* chatter = ChatterBox::get();
    ChatterBoxDB& db = chatter->database();
    EXPECT_EQ(db.streamType(), 0x45d754beu); // CRC("ChatterBox"), the .cbx streams' type

    // World::LoadGlobalLibraries' steps (MA 0x000c8100).
    db.destroyTree(false);
    auto* sfx = static_cast<DBNode*>(db.loadFile(files.get(), "\\Sound\\SFX.cbx"));
    ASSERT_NE(sfx, nullptr);
    db.setRoot(sfx);
    for (const char* path : {"\\Sound\\Music.cbx", "\\Sound\\MusicB.cbx", "\\Sound\\MusicC.cbx"}) {
        auto* music = static_cast<DBNode*>(db.loadFile(files.get(), path));
        ASSERT_NE(music, nullptr) << path;
        music->attachTo(db.root(), true);
    }
    ASSERT_TRUE(chatter->localizeWavPaths(1)); // English
    chatter->buildEventMap();

    // Every node is one of the Chatter classes and in the tree.
    std::map<std::string, int> classes;
    std::vector<ChatterObjWav*> waves;
    int nodes = 0;
    walk(db.root(), [&](DBNode* n) {
        ++nodes;
        ++classes[std::string(n->className())];
        if (n->isKindOf(ChatterObjWav::staticClassId()))
            waves.push_back(static_cast<ChatterObjWav*>(n));
    });
    int listed = 0;
    for (DBNode* n = db.firstNode(); n != nullptr; n = n->nextNode())
        ++listed;
    EXPECT_EQ(nodes, listed);
    for (const auto& [name, count] : classes)
        std::cout << "  " << name << ": " << count << "\n";
    EXPECT_EQ(classes["ChatterObject3DMixEvent"], 0); // the port's 3D Mix notes rely on it
    EXPECT_GT(classes["ChatterObjWav"], 600);
    EXPECT_GT(classes["ChatterObject2DEvent"], 200);
    EXPECT_GT(classes["ChatterObject3DEvent"], 150);
    EXPECT_GE(classes["ChatterObjectMusicEvent"], 9);
    EXPECT_GT(chatter->eventCount(), 400u);

    // The events the executable names.
    for (const char* name : {"VO-BB-HeatCritical",
                             "VO-BB-DamageCritical",
                             "FE_Activate",
                             "FE_Back",
                             "FE_Cycle",
                             "FE_MoveHighlight",
                             "Bld-GlassHits",
                             "Bld-ConcHits",
                             "Bld-Metal Hits",
                             "Env_Lightning",
                             "MPVO-youareit",
                             "GLevel1",
                             "GLevel2",
                             "GLevel3",
                             "ALevel1",
                             "ALevel2",
                             "ALevel3",
                             "WLevel1",
                             "WLevel2",
                             "WLevel3"}) {
        EXPECT_TRUE(chatter->hasEvent(name)) << name;
    }
    // The music events stream their 5.1 waves with the Music volume type.
    for (const char* name : {"GLevel1", "ALevel2", "WLevel3"}) {
        const ChatterObjEvent* e = chatter->findEvent(crc32::hashName(name, true));
        ASSERT_NE(e, nullptr) << name;
        EXPECT_EQ(e->classId(), ChatterObjectMusicEvent::staticClassId()) << name;
        for (const DBNode* c = e->child(); c != nullptr; c = c->sibling()) {
            if (!c->isKindOf(ChatterObjWav::staticClassId()))
                continue;
            const auto* w = static_cast<const ChatterObjWav*>(c);
            EXPECT_EQ(w->source(), ChatterObjWav::kStreamFromDisk) << w->path();
            EXPECT_EQ(w->volumeType(), 2) << w->path();
        }
    }

    // The banks World::LoadGlobalLibraries loads (English).
    std::vector<audio::D1Bank> banks;
    for (const char* name :
         {"SFX.d1Bank", "SFX_English.d1Bank", "Music.d1Bank", "MusicB.d1Bank", "MusicC.d1Bank"}) {
        auto file = ma::test::gameData()->open(std::string("Audio/") + name);
        ASSERT_TRUE(file) << name;
        std::string error;
        auto bank = audio::D1Bank::open(file, &error);
        ASSERT_TRUE(bank) << name << ": " << error;
        banks.push_back(std::move(*bank));
    }
    int unresolved = 0;
    int localized = 0;
    int delayed = 0;
    for (ChatterObjWav* w : waves) {
        // SoundMgr::PlaySample / CreateStream: the CRC of the lower-cased path.
        const std::uint32_t hash = crc32::hashName(w->path(), true);
        bool found = false;
        for (const audio::D1Bank& bank : banks)
            found = found || bank.find(hash) != nullptr;
        if (!found) {
            ++unresolved;
            std::cout << "  unresolved: " << w->path() << " (" << w->description() << ")\n";
        }
        if (w->localized()) {
            ++localized;
            EXPECT_NE(w->path().find("\\English\\"), std::string::npos) << w->path();
        }
        if (w->startTime() > 0.0f)
            ++delayed;
    }
    std::cout << "  waves: " << waves.size() << ", localized " << localized << ", with a start time "
              << delayed << ", unresolved " << unresolved << "\n";
    EXPECT_EQ(unresolved, 0);
    EXPECT_GT(localized, 0);

    // EventInstance::PlayWav takes the voice kind from the event the instance
    // plays and the speaker levels (GetMixLevels) from the wave's own event
    // (its parent, else the instance's). For every event played on 2D voices,
    // follow what it can start (nested events and the waves' own children)
    // and count the memory waves that would read the levels of an event that
    // is not a 2D event: the original reads the fields at +0x64..+0x74 of
    // that object (a 3D event's cones and factors; past the end of a smaller
    // one), the port reads a 3D event's fields the same way and gives any
    // other kind the 2D defaults.
    std::map<std::string, int> levelSources;
    for (DBNode* n = db.firstNode(); n != nullptr; n = n->nextNode()) {
        if (!n->isKindOf(ChatterObjEvent::staticClassId()) || ChatterBox::voiceTypeForEvent(n) != 1)
            continue;
        const DBNode* played = n;
        std::function<void(const DBNode*)> reach = [&](const DBNode* node) {
            for (const DBNode* c = node->child(); c != nullptr; c = c->sibling()) {
                if (c->isKindOf(ChatterObjWav::staticClassId())) {
                    const auto* w = static_cast<const ChatterObjWav*>(c);
                    if (w->source() == ChatterObjWav::kResidentInMemory && !w->lfe()) {
                        const DBNode* p = w->parent();
                        const DBNode* levels =
                            p != nullptr && p->isKindOf(ChatterObjEvent::staticClassId()) ? p : played;
                        if (!levels->isKindOf(ChatterObject2DEvent::staticClassId()))
                            ++levelSources[std::string(played->className()) + " > " +
                                           std::string(levels->className())];
                    }
                    reach(c);
                } else if (c->isKindOf(ChatterObjEvent::staticClassId())) {
                    reach(c);
                }
            }
        };
        reach(played);
    }
    for (const auto& [pair, count] : levelSources)
        std::cout << "  2D voice, levels of another kind: " << pair << ": " << count << "\n";
    // Only a 3D event's fields are defined memory; no other kind may occur.
    for (const auto& [pair, count] : levelSources)
        EXPECT_NE(pair.find("> ChatterObject3DEvent"), std::string::npos) << pair << ": " << count;
}
