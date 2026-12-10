// Unit G32 against the retail forms: the screens' forms load through
// MAGoGuiDispatch::LoadForm's path rules, and the components the screens look
// for (by tab id, ref id and class) are where the code expects them. The
// component classes of units G34-G37 are not ported yet: a form here makes
// a plain GoGuiComponent for them and remembers the class each record asked
// for. Gated on OPENMA_GAME_DATA.
#include "FrontEndTestSupport.h"
#include "TestData.h"

#include "engine/bootstrap/Registry.h"
#include "engine/gogui/GoGuiComponent.h"
#include "engine/gogui/GoGuiForm.h"
#include "game/frontend/MAGoGuiDispatch.h"
#include "game/frontend/MAMenuMain.h"
#include "game/frontend/MAMenuTitle.h"
#include "moe/ClassRegistry.h"
#include "vfs/FileManager.h"
#include "vfs/GameSource.h"

#include <map>
#include <memory>
#include <set>
#include <string>

using namespace ma;
using namespace ma::game;
using namespace ma::game::test;
using engine::GoGuiComponent;

namespace {

std::unique_ptr<vfs::FileManager> bootFiles() {
    vfs::GameSource source = *ma::test::gameSource();
    std::string error;
    auto files = vfs::mountPackages(source, vfs::bootPackagePaths(), false, &error);
    EXPECT_TRUE(files) << error;
    return files;
}

// A form that stands a GoGuiComponent in for each class not ported yet and
// records the class every node asked for.
class RetailForm : public engine::GoGuiForm {
public:
    std::map<const engine::DBNode*, std::uint32_t> asked;

    std::unique_ptr<engine::RuntimeObj> instantiate(std::uint32_t classId) override {
        std::unique_ptr<engine::RuntimeObj> object = engine::GoGuiForm::instantiate(classId);
        if (!object)
            object = engine::GoGuiComponent::create();
        m_lastAsked = classId;
        return object;
    }
    engine::SerializeObj* createObject(std::uint32_t classId) override {
        engine::SerializeObj* object = engine::GoGuiForm::createObject(classId);
        if (object != nullptr)
            asked[static_cast<engine::DBNode*>(object)] = m_lastAsked;
        return object;
    }

    std::string classOf(const engine::DBNode* node) const {
        const auto it = asked.find(node);
        if (it == asked.end())
            return "?";
        if (const auto name = moe::className(moe::ClassFamily::Runtime, it->second))
            return std::string(*name);
        return "?";
    }
    // The components with a tab id, by class asked.
    std::multimap<std::uint32_t, std::string> byTab() const {
        std::multimap<std::uint32_t, std::string> out;
        for (engine::DBNode* n = firstNode(); n; n = n->nextNode())
            if (GoGuiComponent* c = GoGuiComponent::fromNode(n))
                out.emplace(c->tabId(), classOf(n));
        return out;
    }

private:
    std::uint32_t m_lastAsked = 0;
};

// Loads a form as MAGoGuiDispatch::LoadForm does (ObjectDB::LoadFile, the
// first object as the root).
bool load(RetailForm& form, vfs::FileManager* files, std::string_view path) {
    engine::SerializeObj* first = form.loadFile(files, path);
    if (first == nullptr)
        return false;
    form.setRoot(static_cast<engine::DBNode*>(first));
    return true;
}

bool hasTab(const std::multimap<std::uint32_t, std::string>& tabs, std::uint32_t tab, std::string_view cls) {
    const auto [b, e] = tabs.equal_range(tab);
    for (auto it = b; it != e; ++it)
        if (it->second == cls)
            return true;
    return false;
}

class RetailFrontEnd : public FrontEndTest {
protected:
    void TearDown() override {
        World::setFileManager(nullptr);
        FrontEndTest::TearDown();
    }
};

} // namespace

// Every form the unit's screens load is found by its path.
TEST_F(RetailFrontEnd, TheScreensFormsLoad) {
    MA_REQUIRE_GAME_DATA();
    auto files = bootFiles();
    ASSERT_TRUE(files);
    for (const char* path : {"menus\\main\\main.ggf", "Movie\\Title\\legalese.ggf",
                             "menus\\MissionBriefing\\MissionBriefing.ggf", "Menus\\MissionFailed\\failed.ggf",
                             "Menus\\MissionSuccessful\\success.ggf", "Menus\\HUD\\singlehud.ggf",
                             "Menus\\HUD\\multihud.ggf", "Menus\\Objectives\\Objectives.ggf",
                             "menus\\multi\\multi_wait.ggf", "menus\\pause\\p_ControllerRemoved.ggf",
                             "menus\\FEBackground\\FEBackground.ggf"}) {
        SCOPED_TRACE(path);
        RetailForm form;
        ASSERT_TRUE(load(form, files.get(), path));
        EXPECT_EQ(form.classOf(form.root()), "GoGuiRootComponent");
    }
}

// MAMenuTitle2 (MA 0x00087b30): the loading bar is tab 5, its label tab 4.
TEST_F(RetailFrontEnd, LegaleseHasTheLoadingBar) {
    MA_REQUIRE_GAME_DATA();
    auto files = bootFiles();
    RetailForm form;
    ASSERT_TRUE(load(form, files.get(), "Movie\\Title\\legalese.ggf"));
    const auto tabs = form.byTab();
    EXPECT_EQ(tabs.count(5), 1u);
    EXPECT_EQ(tabs.count(4), 1u);
    for (const auto& [tab, cls] : tabs)
        if (tab == 4 || tab == 5)
            RecordProperty("legalese tab " + std::to_string(tab), cls);
}

// MAMenuMissionBriefing (MA 0x000873e0): texts on tabs 1-6, the image on
// tab 7, one mission sound.
TEST_F(RetailFrontEnd, BriefingHasItsSlots) {
    MA_REQUIRE_GAME_DATA();
    auto files = bootFiles();
    RetailForm form;
    ASSERT_TRUE(load(form, files.get(), "menus\\MissionBriefing\\MissionBriefing.ggf"));
    const auto tabs = form.byTab();
    for (std::uint32_t tab = 1; tab <= 6; ++tab)
        EXPECT_TRUE(hasTab(tabs, tab, "MAComponentDebugText")) << "tab " << tab;
    EXPECT_TRUE(hasTab(tabs, 7, "MAComponentImage"));
    int sounds = 0;
    for (const auto& [tab, cls] : tabs)
        sounds += cls == "MAComponentMsnSound";
    EXPECT_EQ(sounds, 1);
}

// MAMenuMain (MA 0x00084c60): the campaign and profile buttons are tabs 1
// and 3; the multiplayer button's command is MAMenuMultiGames.
TEST_F(RetailFrontEnd, MainMenuButtons) {
    MA_REQUIRE_GAME_DATA();
    auto files = bootFiles();
    RetailForm form;
    ASSERT_TRUE(load(form, files.get(), "menus\\main\\main.ggf"));
    std::set<std::uint32_t> buttonTabs;
    std::set<std::uint32_t> commands;
    for (engine::DBNode* n = form.firstNode(); n; n = n->nextNode()) {
        GoGuiComponent* c = GoGuiComponent::fromNode(n);
        if (c != nullptr && c->isButton()) {
            buttonTabs.insert(c->tabId());
            commands.insert(c->activateCommand());
        }
    }
    EXPECT_TRUE(buttonTabs.contains(1));
    EXPECT_TRUE(buttonTabs.contains(3));
    EXPECT_TRUE(commands.contains(engine::classId("MAMenuMultiGames")));
}

// MASingleHUDScreen (MA 0x000839b0): the objectives form has a text among
// its root's children; the wait list is ref id 100.
TEST_F(RetailFrontEnd, HudForms) {
    MA_REQUIRE_GAME_DATA();
    auto files = bootFiles();
    RetailForm objectives;
    ASSERT_TRUE(load(objectives, files.get(), "Menus\\Objectives\\Objectives.ggf"));
    bool text = false;
    for (engine::DBNode* n = objectives.root()->child(); n; n = n->sibling())
        text = text || objectives.classOf(n) == "MAComponentDebugText";
    EXPECT_TRUE(text);
    RetailForm wait;
    ASSERT_TRUE(load(wait, files.get(), "menus\\multi\\multi_wait.ggf"));
    GoGuiComponent* list = wait.findComponentByRefId(100);
    ASSERT_NE(list, nullptr);
    EXPECT_EQ(wait.classOf(list), "MAComponentList");
}
