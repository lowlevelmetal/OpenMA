// Unit G35 against the retail data: every component of unit G35's classes in
// the GoGui forms (.ggf) is made as its own class, loads its attributes (the
// counts are the census's: units.json's data instances), saves what it
// loaded, and initialises, updates, draws and releases with its form; the
// options and 'Mech selection screens' barrels and sliders load and cycle
// with the pad, and the components that follow a barrel name a barrel of
// their form by its tab id.
#include "../frontend/FrontEndTestSupport.h"
#include "GuiTestSupport.h"
#include "TestData.h"
#include "core/StringUtil.h"
#include "engine/core/DBNode.h"
#include "engine/core/GameTimer.h"
#include "engine/gogui/GoGuiComponent.h"
#include "engine/gogui/GoGuiForm.h"
#include "game/gui/MAComponentCheck.h"
#include "game/gui/MAComponentCycle.h"
#include "game/gui/MAComponentCycleArrow.h"
#include "game/gui/MAComponentCycleMechs.h"
#include "game/gui/MAComponentCycleSelection.h"
#include "game/gui/MAComponentList.h"
#include "game/gui/MAComponentSlider.h"
#include "input/Channels.h"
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

// Every distinct .ggf of the game's archives (as the G34 retail test).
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

const StreamFile* findForm(const std::vector<StreamFile>& forms, std::string_view suffix) {
    for (const StreamFile& f : forms)
        if (str::lower(f.name).ends_with(str::lower(suffix)))
            return &f;
    return nullptr;
}

bool isLinkKey(std::uint32_t hash) {
    return hash == moe::DBPropertyBag::hashKey("CompParent") ||
           hash == moe::DBPropertyBag::hashKey("CompChild") ||
           hash == moe::DBPropertyBag::hashKey("CompSibling");
}

const std::vector<const char*>& g35Classes() {
    static const std::vector<const char*> names = {"MAComponentCycle",
                                                   "MAComponentCycleMechs",
                                                   "MAComponentCycleMission",
                                                   "MAComponentCycleArrow",
                                                   "MAComponentCycleSelectionText",
                                                   "MAComponentCycleSelectionMovie",
                                                   "MAComponentCycleSelectionSprite",
                                                   "MAComponentMechSelectionProfile",
                                                   "MAComponentSlider",
                                                   "MAComponentSliderArrow",
                                                   "MAComponentList",
                                                   "MAComponentCheck"};
    return names;
}

// The components of a loaded form of a class (exactly).
template <class T>
std::vector<T*> componentsOf(engine::GoGuiForm& form, std::uint32_t classId) {
    std::vector<T*> out;
    for (engine::DBNode* n = form.firstNode(); n; n = n->nextNode())
        if (n->classId() == classId)
            out.push_back(static_cast<T*>(GoGuiComponent::fromNode(n)));
    return out;
}

} // namespace

TEST(RetailG35, EveryComponentLoadsAndRuns) {
    MA_REQUIRE_GAME_DATA();
    game::test::registerUnits();
    std::map<std::string, int> menuCounts;
    std::map<std::string, int> counts;
    std::size_t files = 0;
    for (const StreamFile& f : distinctForms()) {
        SCOPED_TRACE(f.name);
        RetailForm form;
        engine::SerializeObj* first = form.read(f.data);
        ASSERT_TRUE(first);
        form.setRoot(static_cast<engine::DBNode*>(first));
        ++files;
        for (engine::DBNode* n = form.firstNode(); n; n = n->nextNode()) {
            const std::uint32_t id = n->classId();
            const auto it =
                std::ranges::find_if(g35Classes(), [&](const char* c) { return engine::classId(c) == id; });
            if (it == g35Classes().end())
                continue;
            EXPECT_EQ(form.dataClass[n], id); // made as its own class
            ++counts[*it];
            if (str::lower(f.name).find("\\menus\\") != std::string::npos)
                ++menuCounts[*it];
            GoGuiComponent* c = GoGuiComponent::fromNode(n);
            ASSERT_TRUE(c);
            moe::DBPropertyBag saved;
            ASSERT_TRUE(c->saveProperties(saved));
            const std::unique_ptr<engine::RuntimeObj> made = engine::registry().runtimeFactory(id)();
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
            if (id == MAComponentCycle::staticClassId()) {
                const auto* b = static_cast<const MAComponentCycle*>(c);
                for (int t = 0; t < MAComponentCycle::kTypes; ++t) {
                    if (!b->spritePath(t).empty()) {
                        EXPECT_TRUE(str::lower(b->spritePath(t)).ends_with(".mgv")) << b->spritePath(t);
                    }
                }
                EXPECT_GE(b->scrollTime(), 0.0f);
            } else if (id == MAComponentSlider::staticClassId()) {
                const auto* s = static_cast<const MAComponentSlider*>(c);
                EXPECT_GE(s->sliderType(), MAComponentSlider::kHorizontal);
                EXPECT_LE(s->sliderType(), MAComponentSlider::kWeaponGroupValue);
            }
        }
        // Initialise (the answers ignored, as DBNode::initializeTree does),
        // update and draw the form, then release it.
        engine::DBNode::initializeTree(form.root());
        EXPECT_EQ(form.update(), 0u);
        form.render();
        engine::DBNode::releaseTree(form.root());
    }
    EXPECT_EQ(files, 107u);
    // The census of these classes' components in the menus (units.json's
    // data instances).
    EXPECT_EQ(menuCounts["MAComponentCycle"], 29);
    EXPECT_EQ(menuCounts["MAComponentCycleArrow"], 62);
    EXPECT_EQ(menuCounts["MAComponentCycleMechs"], 1);
    EXPECT_EQ(menuCounts["MAComponentCycleMission"], 1);
    EXPECT_EQ(menuCounts["MAComponentCycleSelectionMovie"], 1);
    EXPECT_EQ(menuCounts["MAComponentCycleSelectionText"], 1);
    EXPECT_EQ(menuCounts["MAComponentList"], 8);
    EXPECT_EQ(menuCounts["MAComponentSlider"], 41);
    EXPECT_EQ(menuCounts["MAComponentSliderArrow"], 12);
    // No form holds a check box, a selection sprite or a 'Mech profile.
    EXPECT_EQ(counts["MAComponentCheck"], 0);
    EXPECT_EQ(counts["MAComponentCycleSelectionSprite"], 0);
    EXPECT_EQ(counts["MAComponentMechSelectionProfile"], 0);
}

// The components that follow a barrel or a slider name one of their form's
// by its tab id (MAComponentLink's search, MA 0x000c3380, compares +0x68).
TEST(RetailG35, LinkedIdsNameTabIds) {
    MA_REQUIRE_GAME_DATA();
    game::test::registerUnits();
    std::size_t links = 0;
    for (const StreamFile& f : distinctForms()) {
        SCOPED_TRACE(f.name);
        RetailForm form;
        engine::SerializeObj* first = form.read(f.data);
        ASSERT_TRUE(first);
        form.setRoot(static_cast<engine::DBNode*>(first));
        const auto hasTab = [&form](std::uint32_t barrelOrSlider, std::uint32_t tab) {
            for (engine::DBNode* n = form.firstNode(); n; n = n->nextNode()) {
                const GoGuiComponent* c = GoGuiComponent::fromNode(n);
                if (c != nullptr && n->isKindOf(barrelOrSlider) && c->tabId() == tab)
                    return true;
            }
            return false;
        };
        for (auto* a : componentsOf<MAComponentCycleArrow>(form, MAComponentCycleArrow::staticClassId())) {
            EXPECT_TRUE(hasTab(MAComponentCycle::staticClassId(), a->linkedId())) << a->description();
            ++links;
        }
        for (auto* a : componentsOf<MAComponentSliderArrow>(form, MAComponentSliderArrow::staticClassId())) {
            EXPECT_TRUE(hasTab(MAComponentSlider::staticClassId(), a->linkedId())) << a->description();
            ++links;
        }
        for (auto* t : componentsOf<MAComponentCycleSelectionText>(
                 form, MAComponentCycleSelectionText::staticClassId())) {
            EXPECT_TRUE(hasTab(MAComponentCycle::staticClassId(), t->linkedId())) << t->description();
            ++links;
        }
        for (auto* m : componentsOf<MAComponentCycleSelectionMovie>(
                 form, MAComponentCycleSelectionMovie::staticClassId())) {
            EXPECT_TRUE(hasTab(MAComponentCycle::staticClassId(), m->linkedId())) << m->description();
            ++links;
        }
    }
    EXPECT_EQ(links, 62u + 12u + 1u + 1u);
}

// The options screens: the controller options' barrels and the volume
// menu's sliders load, take the focus and cycle with the pad (MA 0x000b8ee0,
// MA 0x000a8d60).
TEST(RetailG35, OptionsScreensCycle) {
    MA_REQUIRE_GAME_DATA();
    game::test::registerGame();
    const std::vector<StreamFile> forms = distinctForms();
    {
        const StreamFile* f = findForm(forms, "\\menus\\ControllerOptions\\ControllerOptions.ggf");
        ASSERT_NE(f, nullptr);
        RetailForm form;
        engine::SerializeObj* first = form.read(f->data);
        ASSERT_TRUE(first);
        form.setRoot(static_cast<engine::DBNode*>(first));
        std::vector<MAComponentCycle*> barrels =
            componentsOf<MAComponentCycle>(form, MAComponentCycle::staticClassId());
        ASSERT_EQ(barrels.size(), 2u); // vibration and invert Y (frontend map 5)
        engine::DBNode::initializeTree(form.root());
        game::test::PadRig pad;
        engine::gameTimer().reset(0.0);
        engine::gameTimer().step(1.0 / 30.0, 0.0);
        for (MAComponentCycle* barrel : barrels) {
            SCOPED_TRACE(barrel->description());
            // MAMenuControllerOptions fills them with On and Off.
            barrel->addItem(u"On", 1, 0, true);
            barrel->addItem(u"Off", 0, 1, true);
            ASSERT_TRUE(barrel->setSelected(1, false));
            barrel->setState(GoGuiComponent::kStateFocused);
            const bool vertical = barrel->vertical();
            const int next = vertical ? input::kChDpadDown : input::kChDpadRight;
            const int previous = vertical ? input::kChDpadUp : input::kChDpadLeft;
            pad.frame({{next, 1.0f}});
            EXPECT_TRUE(barrel->update());
            EXPECT_EQ(barrel->selectedId(), 0u); // On -> Off
            pad.frame({{next, 0.0f}});
            // A vertical barrel scrolls first (no input meanwhile).
            for (int i = 0; i < 60 && (barrel->scrollingForward() || barrel->scrollingBack()); ++i) {
                pad.frame({});
                EXPECT_TRUE(barrel->update());
            }
            pad.frame({{previous, 1.0f}});
            EXPECT_TRUE(barrel->update());
            EXPECT_EQ(barrel->selectedId(), 1u); // back to On
            pad.frame({{previous, 0.0f}});
            for (int i = 0; i < 60 && (barrel->scrollingForward() || barrel->scrollingBack()); ++i) {
                pad.frame({});
                EXPECT_TRUE(barrel->update());
            }
            pad.frame({});
            barrel->setState(GoGuiComponent::kStateNormal);
        }
        form.render();
        engine::DBNode::releaseTree(form.root());
    }
    {
        const StreamFile* f = findForm(forms, "\\menus\\Volume\\Volume.ggf");
        ASSERT_NE(f, nullptr);
        RetailForm form;
        engine::SerializeObj* first = form.read(f->data);
        ASSERT_TRUE(first);
        form.setRoot(static_cast<engine::DBNode*>(first));
        std::vector<MAComponentSlider*> sliders =
            componentsOf<MAComponentSlider>(form, MAComponentSlider::staticClassId());
        ASSERT_EQ(sliders.size(), 3u); // SFX, music, speech
        engine::DBNode::initializeTree(form.root());
        game::test::PadRig pad;
        for (MAComponentSlider* slider : sliders) {
            SCOPED_TRACE(slider->description());
            EXPECT_EQ(slider->numValues(), 22); // core/GameSettings.h
            EXPECT_EQ(slider->sliderType(), MAComponentSlider::kHorizontal);
            slider->setValueSnapped(static_cast<float>(0xcf3c) / 65535.0f);
            EXPECT_EQ(slider->position(), 17);
            slider->setState(GoGuiComponent::kStateFocused);
            pad.frame({{input::kChDpadRight, 1.0f}});
            EXPECT_TRUE(slider->update());
            EXPECT_EQ(slider->position(), 18);
            pad.frame({{input::kChDpadRight, 0.0f}});
            pad.frame({{input::kChDpadLeft, 1.0f}});
            EXPECT_TRUE(slider->update());
            EXPECT_EQ(slider->position(), 17);
            pad.frame({{input::kChDpadLeft, 0.0f}});
            slider->setState(GoGuiComponent::kStateNormal);
        }
        form.render();
        engine::DBNode::releaseTree(form.root());
    }
}

// The 'Mech selection screen: its barrel is an MAComponentCycleMechs whose
// item sprites split their frames among the 23 'Mechs, and it cycles.
TEST(RetailG35, MechSelectBarrelCycles) {
    MA_REQUIRE_GAME_DATA();
    game::test::registerGame();
    const std::vector<StreamFile> forms = distinctForms();
    const StreamFile* f = findForm(forms, "\\Menus\\MechSelect\\MechSelect.ggf");
    ASSERT_NE(f, nullptr);
    RetailForm form;
    engine::SerializeObj* first = form.read(f->data);
    ASSERT_TRUE(first);
    form.setRoot(static_cast<engine::DBNode*>(first));
    std::vector<MAComponentCycleMechs*> barrels =
        componentsOf<MAComponentCycleMechs>(form, MAComponentCycleMechs::staticClassId());
    ASSERT_EQ(barrels.size(), 1u);
    MAComponentCycleMechs* barrel = barrels.front();
    engine::DBNode::initializeTree(form.root());
    // Without a game the barrel has no 'Mechs; the screen's three choices
    // stand in for the allowed ones.
    EXPECT_EQ(barrel->itemCount(), 0);
    for (int i = 0; i < MAComponentCycle::kTypes; ++i)
        EXPECT_GE(barrel->framesPerItem(i), 1);
    barrel->addItem(u"Madcat", 10, 0, true);
    barrel->addItem(u"Uller", 11, 1, true);
    barrel->addItem(u"Atlas", 12, 2, true);
    engine::gameTimer().reset(0.0);
    engine::gameTimer().step(1.0 / 30.0, 0.0);
    game::test::PadRig pad;
    barrel->setState(GoGuiComponent::kStateFocused);
    const int next = barrel->vertical() ? input::kChDpadDown : input::kChDpadRight;
    pad.frame({{next, 1.0f}});
    EXPECT_TRUE(barrel->update());
    EXPECT_EQ(barrel->selectedId(), 11u);
    pad.frame({{next, 0.0f}});
    // Let a vertical barrel's scroll end.
    for (int i = 0; i < 60 && (barrel->scrollingForward() || barrel->scrollingBack()); ++i) {
        pad.frame({});
        EXPECT_TRUE(barrel->update());
    }
    EXPECT_FALSE(barrel->scrollingForward());
    pad.frame({{next, 1.0f}});
    EXPECT_TRUE(barrel->update());
    EXPECT_EQ(barrel->selectedId(), 12u);
    form.render();
    engine::DBNode::releaseTree(form.root());
}
