// GoGuiManager (engine/gogui/GoGuiManager.h): the screens made once by class
// id, switching with Close/Open and the back stack, popping, the commands,
// the pending pop and the teardown. Test screens take the classes of three MA
// screens (GoGuiTestSupport.h).
#include "GoGuiTestSupport.h"
#include "engine/gogui/GoGuiDispatch.h"
#include "engine/gogui/GoGuiForm.h"
#include "engine/gogui/GoGuiManager.h"

#include <gtest/gtest.h>

#include <list>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::engine;
using namespace ma::engine::test;

namespace {

const std::uint32_t kTitle = classId("MAMenuTitle");
const std::uint32_t kMain = classId("MAMenuMain");
const std::uint32_t kOptions = classId("MAMenuOptions");

// A manager that refuses the switches the test asks it to.
struct GatedManager : GoGuiManager {
    std::uint32_t refuseTo = 0;
    bool canSwitch(GoGuiDispatch* from, GoGuiDispatch* to) override {
        events().push_back(std::string("canSwitch ") + (from ? from->className().data() : "-") + " " +
                           to->className().data());
        return to->classId() != refuseTo;
    }
};

} // namespace

// MA 0x00068400 ctor, MA 0x00068470 dtor: the process's instance.
TEST(GoGuiManager, Instance) {
    EXPECT_EQ(GoGuiManager::instance(), nullptr);
    {
        GoGuiManager m;
        EXPECT_EQ(GoGuiManager::instance(), &m);
        EXPECT_EQ(m.current(), nullptr);
        EXPECT_FALSE(m.popPending());
        EXPECT_TRUE(m.backStack().empty());
        EXPECT_EQ(m.dispatchCount(), 0u);
        m.start(); // the base does nothing
        EXPECT_TRUE(m.canSwitch(nullptr, nullptr));
    }
    EXPECT_EQ(GoGuiManager::instance(), nullptr);
}

// MA 0x00068530 FindOrCreateDispatch: made once through the registry, the
// manager set in it; nothing for an unknown class or one that is not a
// screen.
TEST(GoGuiManager, FindOrCreateDispatch) {
    registerTestScreens();
    GoGuiManager m;
    GoGuiDispatch* main = m.findOrCreateDispatch(kMain);
    ASSERT_TRUE(main);
    EXPECT_EQ(main->className(), "MAMenuMain");
    EXPECT_EQ(main->manager(), &m);
    EXPECT_EQ(m.findOrCreateDispatch(kMain), main);
    EXPECT_EQ(m.dispatchCount(), 1u);
    EXPECT_EQ(m.findOrCreateDispatch(kCommandCloseForm), nullptr);
    EXPECT_EQ(m.findOrCreateDispatch(classId("MAMenuCredits")), nullptr);        // no factory
    EXPECT_EQ(m.findOrCreateDispatch(GoGuiComponent::staticClassId()), nullptr); // not a screen
    GoGuiDispatch* base = m.findOrCreateDispatch(GoGuiDispatch::staticClassId());
    ASSERT_TRUE(base);
    EXPECT_EQ(m.dispatchCount(), 2u);
    EXPECT_EQ(m.dispatchAt(1), base);
    events().clear();
}

// MA 0x000685e0 SwitchTo (assembly read): Close the old screen, push it when
// it keeps a back stack entry, Open the new one.
TEST(GoGuiManager, SwitchTo) {
    registerTestScreens();
    GatedManager m;
    events().clear();
    EXPECT_TRUE(m.switchTo(kTitle));
    EXPECT_EQ(events(), (std::vector<std::string>{"canSwitch - MAMenuTitle", "open MAMenuTitle"}));
    EXPECT_TRUE(m.backStack().empty());
    events().clear();
    EXPECT_TRUE(m.switchTo(kTitle)); // the current one: nothing
    EXPECT_TRUE(events().empty());
    EXPECT_TRUE(m.switchTo(kMain));
    EXPECT_EQ(events(), (std::vector<std::string>{"canSwitch MAMenuTitle MAMenuMain", "close MAMenuTitle",
                                                  "open MAMenuMain"}));
    EXPECT_EQ(m.backStack(), (std::list<std::uint32_t>{kTitle}));
    EXPECT_TRUE(m.switchTo(kOptions));
    EXPECT_TRUE(m.switchTo(kTitle)); // MAMenuOptions keeps no entry
    EXPECT_EQ(m.backStack(), (std::list<std::uint32_t>{kTitle, kMain}));
    EXPECT_EQ(m.current()->classId(), kTitle);
    events().clear();
    m.refuseTo = kMain;
    EXPECT_FALSE(m.switchTo(kMain));
    EXPECT_EQ(events(), (std::vector<std::string>{"canSwitch MAMenuTitle MAMenuMain"}));
    EXPECT_EQ(m.current()->classId(), kTitle);
    EXPECT_FALSE(m.switchTo(0x12345678u));
    events().clear();
}

// MA 0x00068710 HandleCommand: 0-5 do nothing; 6 and class ids switch (6 is
// no class: false).
TEST(GoGuiManager, HandleCommand) {
    registerTestScreens();
    GoGuiManager m;
    for (std::uint32_t c = kCommandNone; c <= kCommandFrontEnd; ++c)
        EXPECT_TRUE(m.handleCommand(c));
    EXPECT_EQ(m.current(), nullptr);
    EXPECT_FALSE(m.handleCommand(kCommandCloseForm));
    EXPECT_TRUE(m.handleCommand(kMain));
    EXPECT_EQ(m.current()->classId(), kMain);
    events().clear();
}

// MA 0x00068690 PopBackStack, MA 0x00068660 RequestPop, MA 0x00068750
// ProcessPendingPop, MA 0x00068500 PushBackStack.
TEST(GoGuiManager, BackStack) {
    registerTestScreens();
    GatedManager m;
    EXPECT_FALSE(m.popBackStack());
    EXPECT_FALSE(m.requestPop());
    EXPECT_FALSE(m.popPending());
    m.switchTo(kTitle);
    m.switchTo(kMain);
    events().clear();
    // Popping closes the current screen without pushing it.
    EXPECT_TRUE(m.popBackStack());
    EXPECT_EQ(events(), (std::vector<std::string>{"canSwitch MAMenuMain MAMenuTitle", "close MAMenuMain",
                                                  "open MAMenuTitle"}));
    EXPECT_TRUE(m.backStack().empty());
    EXPECT_EQ(m.current()->classId(), kTitle);

    // The current screen on the stack is closed and opened again.
    m.pushBackStack(kTitle);
    events().clear();
    EXPECT_TRUE(m.popBackStack());
    EXPECT_EQ(events(), (std::vector<std::string>{"canSwitch MAMenuTitle MAMenuTitle", "close MAMenuTitle",
                                                  "open MAMenuTitle"}));

    // A refused pop leaves the stack.
    m.pushBackStack(kMain);
    m.refuseTo = kMain;
    EXPECT_FALSE(m.popBackStack());
    EXPECT_EQ(m.backStack().size(), 1u);
    m.refuseTo = 0;

    // A pending pop happens in ProcessPendingPop, once.
    EXPECT_TRUE(m.requestPop());
    EXPECT_TRUE(m.popPending());
    EXPECT_EQ(m.current()->classId(), kTitle);
    EXPECT_TRUE(m.processPendingPop());
    EXPECT_FALSE(m.popPending());
    EXPECT_EQ(m.current()->classId(), kMain);
    EXPECT_TRUE(m.backStack().empty());
    events().clear();
    EXPECT_TRUE(m.processPendingPop());
    EXPECT_TRUE(events().empty());

    // A top that makes no screen: no pop requested; popping clears the flag
    // and fails.
    m.pushBackStack(0x12345678u);
    EXPECT_FALSE(m.requestPop());
    EXPECT_FALSE(m.popBackStack());
    EXPECT_EQ(m.backStack().size(), 1u);
    events().clear();
}

// MA 0x00068210 DestroyAllDispatches: the screens destroyed in the order
// they were made, no current one, the background form destroyed, the back
// stack kept.
TEST(GoGuiManager, DestroyAllDispatches) {
    registerTestScreens();
    GoGuiManager m;
    m.switchTo(kOptions);
    m.switchTo(kMain);
    m.switchTo(kTitle);
    GoGuiDispatch::setBackgroundForm(new GoGuiForm);
    events().clear();
    m.destroyAllDispatches();
    EXPECT_EQ(events(),
              (std::vector<std::string>{"delete MAMenuOptions", "delete MAMenuMain", "delete MAMenuTitle"}));
    EXPECT_EQ(m.current(), nullptr);
    EXPECT_EQ(m.dispatchCount(), 0u);
    EXPECT_EQ(GoGuiDispatch::backgroundForm(), nullptr);
    EXPECT_EQ(m.backStack(), (std::list<std::uint32_t>{kMain}));
    // The destructor does it too.
    {
        GoGuiManager other;
        other.switchTo(kMain);
        events().clear();
    }
    EXPECT_EQ(events(), (std::vector<std::string>{"delete MAMenuMain"}));
    events().clear();
}
