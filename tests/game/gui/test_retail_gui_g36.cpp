// Unit G36 against the retail data: every component of unit G36's classes
// in the distinct GoGui forms (.ggf) is made as its own class, loads its
// attributes (the counts are the census's: units.json's data instances),
// saves what it loaded (a component made from what it saved saves the
// same), initialises, updates and draws with its form's walks, and
// releases. The button sounds listen to their parents; the briefing form's
// voice is the one MAComponentMsnSound.
#include "GuiTestSupport.h"
#include "TestData.h"
#include "core/StringUtil.h"
#include "engine/core/DBNode.h"
#include "engine/gogui/GoGuiComponent.h"
#include "engine/gogui/GoGuiForm.h"
#include "game/gui/MAComponentMsnImage.h"
#include "game/gui/MAComponentMsnSound.h"
#include "game/gui/MAComponentSound.h"
#include "game/gui/MAComponentSpriteStat.h"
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
using namespace ma::game;
using engine::GoGuiComponent;

namespace {

struct RetailForm : engine::GoGuiForm {
    std::unique_ptr<engine::RuntimeObj> instantiate(std::uint32_t classId) override {
        std::unique_ptr<engine::RuntimeObj> made = GoGuiForm::instantiate(classId);
        if (!made)
            made = std::make_unique<GoGuiComponent>();
        dataClass[made.get()] = classId;
        return made;
    }
    // The class each object was made for (the stream's class id).
    std::map<const engine::RuntimeObj*, std::uint32_t> dataClass;
};

struct StreamFile {
    std::string name;
    std::vector<std::byte> data;
};

std::vector<StreamFile> distinctForms() {
    std::vector<StreamFile> out;
    const vfs::GameSource* source = ma::test::gameSource();
    if (!source || !source->files)
        return out;
    std::vector<std::string> archives;
    for (const std::string& p : vfs::packagePaths(*source->files))
        archives.push_back(p.substr(3));
    std::ranges::sort(
        archives, [](const std::string& a, const std::string& b) { return str::lower(a) < str::lower(b); });
    std::set<std::tuple<std::uint32_t, std::uint32_t>> seen;
    for (const std::string& name : archives) {
        const auto archive = ma::test::gameArchive(name);
        if (!archive)
            continue;
        for (std::size_t i = 0; i < archive->entries().size(); ++i) {
            const auto& entry = archive->entries()[i];
            const std::string path = archive->entryPath(i);
            if (!str::lower(path).ends_with(".ggf"))
                continue;
            if (!seen.emplace(entry.crc, entry.size).second)
                continue;
            const auto file = archive->openEntry(entry);
            if (!file)
                continue;
            out.push_back({name + ":" + path, file->readAll()});
        }
    }
    return out;
}

// The keys a component saves but cannot give back without its database.
bool isLinkKey(std::uint32_t hash) {
    return hash == moe::DBPropertyBag::hashKey("CompParent") ||
           hash == moe::DBPropertyBag::hashKey("CompChild") ||
           hash == moe::DBPropertyBag::hashKey("CompSibling");
}

} // namespace

TEST(RetailGuiG36, EveryG36ComponentLoadsAndRuns) {
    MA_REQUIRE_GAME_DATA();
    game::test::registerUnits();
    const std::vector<std::uint32_t> g36Classes = {
        MAComponentMsnSound::staticClassId(),   engine::classId("MAComponentMsnMovie"),
        engine::classId("MAComponentMsnImage"), engine::classId("MAComponentStatSwipe"),
        MAComponentSpriteStat::staticClassId(), engine::classId("MAComponentRHUD"),
        engine::classId("MAComponent3D"),       engine::classId("MAComponentFrameRateGraph"),
        MAComponentSound::staticClassId()};
    std::map<std::uint32_t, int> counts;
    std::map<std::uint32_t, int> menuCounts; // the forms under \Menus
    std::set<std::int32_t> playStates;
    std::set<std::int32_t> statTypes;
    int soundsWithEvent = 0;
    int briefingVoices = 0;
    for (const StreamFile& f : distinctForms()) {
        SCOPED_TRACE(f.name);
        RetailForm form;
        engine::SerializeObj* first = form.read(f.data);
        ASSERT_TRUE(first);
        form.setRoot(static_cast<engine::DBNode*>(first));
        std::vector<MAComponentSound*> sounds;
        for (engine::DBNode* n = form.firstNode(); n; n = n->nextNode()) {
            const std::uint32_t id = n->classId();
            if (std::ranges::find(g36Classes, id) == g36Classes.end())
                continue;
            ASSERT_EQ(form.dataClass[n], id); // made as its own class, not a stand-in
            ++counts[id];
            if (str::lower(f.name).find("\\menus\\") != std::string::npos)
                ++menuCounts[id];
            GoGuiComponent* c = GoGuiComponent::fromNode(n);
            ASSERT_TRUE(c);
            EXPECT_EQ(c->form(), &form);
            // Saved and loaded again, it saves the same attributes.
            moe::DBPropertyBag saved;
            ASSERT_TRUE(c->saveProperties(saved));
            const engine::RuntimeFactory factory = engine::registry().runtimeFactory(id);
            ASSERT_NE(factory, nullptr);
            std::unique_ptr<engine::RuntimeObj> made = factory();
            auto* copy = static_cast<GoGuiComponent*>(made.get());
            ASSERT_TRUE(copy->loadProperties(saved));
            moe::DBPropertyBag again;
            ASSERT_TRUE(copy->saveProperties(again));
            for (const auto& [hash, value] : saved.entries()) {
                if (isLinkKey(hash))
                    continue;
                const moe::Variant* other = again.find(hash);
                ASSERT_NE(other, nullptr) << c->className() << " " << hash;
                EXPECT_EQ(*other, value) << c->className() << " " << c->description() << " " << hash;
            }
            if (MAComponentSound* sound = MAComponentSound::from(c)) {
                sounds.push_back(sound);
                playStates.insert(sound->playState());
                soundsWithEvent += sound->soundEvent().empty() ? 0 : 1;
                EXPECT_NE(c->parent(), nullptr);
            } else if (id == MAComponentSpriteStat::staticClassId()) {
                const auto* stat = static_cast<const MAComponentSpriteStat*>(c);
                statTypes.insert(stat->statType());
                EXPECT_FALSE(stat->spriteFile().empty());
            } else if (id == MAComponentMsnSound::staticClassId()) {
                ++briefingVoices;
                EXPECT_NE(str::lower(f.name).find("missionbriefing.ggf"), std::string::npos);
            }
        }
        // Initialise (the results are ignored, as DBNode::initializeTree
        // does), update and draw the form, then release it.
        engine::DBNode::initializeTree(form.root());
        for (MAComponentSound* sound : sounds) {
            const auto* parent = GoGuiComponent::fromNode(sound->parent());
            ASSERT_NE(parent, nullptr);
            EXPECT_NE(std::ranges::find(parent->listeners(), sound), parent->listeners().end());
        }
        EXPECT_EQ(form.update(), 0u);
        form.render();
        engine::DBNode::releaseTree(form.root());
        for (MAComponentSound* sound : sounds) {
            const auto* parent = GoGuiComponent::fromNode(sound->parent());
            EXPECT_EQ(std::ranges::find(parent->listeners(), sound), parent->listeners().end());
        }
    }
    // The census of these classes' components in the menus (units.json's
    // data instances).
    EXPECT_EQ(menuCounts[MAComponentSound::staticClassId()], 105);
    EXPECT_EQ(menuCounts[MAComponentSpriteStat::staticClassId()], 16);
    EXPECT_EQ(menuCounts[MAComponentMsnSound::staticClassId()], 1);
    EXPECT_EQ(menuCounts[engine::classId("MAComponentMsnImage")], 1);
    for (const char* unused : {"MAComponentMsnMovie", "MAComponentStatSwipe", "MAComponentRHUD",
                               "MAComponent3D", "MAComponentFrameRateGraph"})
        EXPECT_EQ(counts[engine::classId(unused)], 0) << unused;
    EXPECT_EQ(briefingVoices, 1);
    EXPECT_GT(soundsWithEvent, 0);
    EXPECT_FALSE(playStates.empty());
    EXPECT_FALSE(statTypes.empty());
    for (std::int32_t state : playStates)
        RecordProperty("play state " + std::to_string(state), "present");
    for (std::int32_t type : statTypes)
        RecordProperty("stat type " + std::to_string(type), "present");
}
