// Unit G37 against the retail data: every distinct GoGui form (.ggf) loads
// with the registry's factories, and every component of unit G37's classes
// is made as its own class, loads its attributes (the counts are the
// census's: units.json's data instances), saves what it loaded (a component
// made from what it saved saves the same), and initialises, updates and
// draws with the walks of its form. The HUD's form (MASingleHUDScreen's
// Menus\HUD\singlehud.ggf) holds the radar, the compass and the
// directicator linked to the radar, and renders. Gated on
// OPENMA_GAME_DATA.
#include "GuiTestSupport.h"
#include "TestData.h"
#include "core/StringUtil.h"
#include "engine/core/DBNode.h"
#include "engine/gogui/GoGuiComponent.h"
#include "engine/gogui/GoGuiForm.h"
#include "game/gui/MAComponent.h"
#include "game/gui/MAComponentCompass.h"
#include "game/gui/MAComponentDirecticator.h"
#include "game/gui/MAComponentLink.h"
#include "game/gui/MAComponentRadar.h"
#include "game/gui/MAComponentStatText.h"
#include "game/gui/MAComponentTargetingModeIndicator.h"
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

bool isLinkKey(std::uint32_t hash) {
    return hash == moe::DBPropertyBag::hashKey("CompParent") ||
           hash == moe::DBPropertyBag::hashKey("CompChild") ||
           hash == moe::DBPropertyBag::hashKey("CompSibling");
}

} // namespace

TEST(RetailHud, EveryG37ComponentLoadsAndRuns) {
    MA_REQUIRE_GAME_DATA();
    game::test::registerUnits();
    const std::vector<std::string> g37Classes = {
        "MAComponentWep",          "MAComponentTargetingModeIndicator",
        "MAComponentStatText",     "MAComponentCompass",
        "MAComponentDirecticator", "MAComponentRadar",
        "MAComponentHUDArrow",     "MAComponentDamage",
        "MAComponentLink"};
    std::map<std::uint32_t, std::string> names;
    for (const std::string& n : g37Classes)
        names[engine::classId(n)] = n;
    std::map<std::string, int> counts;
    std::map<std::string, int> menuCounts;
    std::size_t files = 0;
    bool sawHud = false;
    for (const StreamFile& f : distinctForms()) {
        SCOPED_TRACE(f.name);
        RetailForm form;
        engine::SerializeObj* first = form.read(f.data);
        ASSERT_TRUE(first);
        form.setRoot(static_cast<engine::DBNode*>(first));
        ++files;
        const bool hud = str::lower(f.name).ends_with("menus\\hud\\singlehud.ggf");
        int radars = 0, directicators = 0;
        for (engine::DBNode* n = form.firstNode(); n; n = n->nextNode()) {
            const auto it = names.find(n->classId());
            if (it == names.end())
                continue;
            ASSERT_EQ(form.dataClass[n], n->classId()) << "made as a stand-in";
            ++counts[it->second];
            if (str::lower(f.name).find("\\menus\\") != std::string::npos)
                ++menuCounts[it->second];
            GoGuiComponent* c = GoGuiComponent::fromNode(n);
            ASSERT_TRUE(c);
            EXPECT_TRUE(c->isKindOf(MAComponent::staticClassId()));
            radars += c->isKindOf(MAComponentRadar::staticClassId());
            directicators += c->isKindOf(MAComponentDirecticator::staticClassId());
            moe::DBPropertyBag saved;
            ASSERT_TRUE(c->saveProperties(saved));
            const engine::RuntimeFactory factory = engine::registry().runtimeFactory(n->classId());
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
                ASSERT_NE(other, nullptr) << it->second << " " << hash;
                EXPECT_EQ(*other, value) << it->second << " " << c->description() << " " << hash;
            }
            if (const auto* radar = MAComponentRadar::from(c)) {
                EXPECT_GT(radar->radarDistance(), 0.0f);
                EXPECT_GT(radar->refreshMs(), 0u);
            }
        }
        // Initialise (the answers ignored, as DBNode::initializeTree does),
        // update and draw the form, then release it.
        engine::DBNode::initializeTree(form.root());
        EXPECT_EQ(form.update(), 0u);
        form.render();
        if (hud) {
            sawHud = true;
            EXPECT_GE(radars, 1);
            // Each directicator's link names a radar of the form (the search
            // its Initialize makes after the compass's; here the compass's
            // material does not load without a renderer, so the test makes
            // the search itself).
            MAComponentLink::setLinkClassFilter(MAComponentRadar::staticClassId());
            for (engine::DBNode* n = form.firstNode(); n; n = n->nextNode()) {
                const GoGuiComponent* c = GoGuiComponent::fromNode(n);
                if (c != nullptr && c->isKindOf(MAComponentDirecticator::staticClassId())) {
                    const auto* d = static_cast<const MAComponentDirecticator*>(c);
                    EXPECT_NE(MAComponentRadar::from(MAComponentLink::findLinked(&form, d->linkedId())),
                              nullptr)
                        << d->description();
                }
            }
            MAComponentLink::setLinkClassFilter(0);
            RecordProperty("singlehud directicators", directicators);
        }
        engine::DBNode::releaseTree(form.root());
    }
    EXPECT_EQ(files, 107u);
    EXPECT_TRUE(sawHud);
    // The census of these classes in the menus (units.json's data
    // instances).
    EXPECT_EQ(menuCounts["MAComponentCompass"], 5);
    EXPECT_EQ(menuCounts["MAComponentDirecticator"], 6);
    EXPECT_EQ(menuCounts["MAComponentRadar"], 5);
    EXPECT_EQ(menuCounts["MAComponentStatText"], 5);
    EXPECT_EQ(menuCounts["MAComponentTargetingModeIndicator"], 1);
    for (const char* unused :
         {"MAComponentWep", "MAComponentHUDArrow", "MAComponentDamage", "MAComponentLink"})
        EXPECT_EQ(counts[unused], 0) << unused;
    for (const auto& [name, count] : counts)
        RecordProperty(name, count);
}
