#pragma once

// GoGuiManager (vtable 0x2ed014, 3 slots, 0x1c bytes, constructor MA
// 0x00068400; frontend map 3.1 and 4.1, boot map 4): the menu stack. It
// makes each screen (GoGuiDispatch) once, by class id, through the
// RuntimeClass registry, keeps them until the front end is torn down, knows
// the current one and a back stack of class ids, and switches between them.
// MAFrontEndManager (unit G32, the same size) derives from it; the
// process-wide instance is the global 0x003684d8.
//
// The front end's loop (MechAssaultApp::RunFrontEndLoop MA 0x00014570, unit
// G01) asks the current screen for a command each game frame and hands it
// on: 2 (Reject) and 6 (Close Form) pop the back stack, 4 (Game) leaves the
// front end, any other goes to handleCommand, then processPendingPop.

#include "engine/bootstrap/Registry.h"
#include "moe/ClassTables.h"

#include <cstdint>
#include <list>
#include <memory>
#include <vector>

namespace ma::engine {

class GoGuiDispatch;

class GoGuiManager {
public:
    // MA 0x00068400 GoGuiManager::ctor: no current screen, no pop pending, no
    // screens, an empty back stack; becomes the process's instance.
    GoGuiManager();
    // slot 0: MA 0x000684e0 (deleting), MA 0x00068470 GoGuiManager::dtor:
    // destroyAllDispatches, no instance any more, the back stack and the
    // screen list freed.
    virtual ~GoGuiManager();
    GoGuiManager(const GoGuiManager&) = delete;
    GoGuiManager& operator=(const GoGuiManager&) = delete;

    // slot 1 (+0x04): Start, MA 0x000117e0 (a no-op; MAFrontEndManager's
    // opens the first menu).
    virtual void start() {}
    // slot 2 (+0x08): CanSwitch(from, to), MA 0x002134c0 `return true`.
    virtual bool canSwitch(GoGuiDispatch* /*from*/, GoGuiDispatch* /*to*/) { return true; }

    // The instance (0x003684d8): the last constructed, null after its
    // destruction.
    static GoGuiManager* instance();

    // OpenMA: a screen class of OpenMA's own (the settings screens it adds
    // to the game's Options and pause menus), which the original's class
    // registry does not have: its RuntimeClass record (parent a registered
    // dispatch class; it must live as long as the process) and factory.
    // findOrCreateDispatch makes it as it makes the original's screens, a
    // button's activatecommand switches to it by its class id, and
    // RuntimeObj::isKindOf knows its parents (moe::addExtensionClass). False
    // when the id is taken by another class.
    static bool registerOpenMADispatch(const moe::ClassInfo& info, RuntimeFactory factory);

    // MA 0x00068530 GoGuiManager::FindOrCreateDispatch: the screen of that
    // class, made through the RuntimeClass registry (MA 0x0001d230
    // ClassRegistry::CreateInstanceById; OpenMA: or registerOpenMADispatch's
    // factory) the first time and kept, with this manager set in it (+0x18);
    // null when no class makes one. The original
    // asks whether the object is a GoGuiDispatch and ignores the answer;
    // OpenMA refuses (and logs) another class.
    GoGuiDispatch* findOrCreateDispatch(std::uint32_t classId);
    // MA 0x00068500 GoGuiManager::PushBackStack (classified as STL: the
    // list's push_back): `classId` at the top of the back stack.
    void pushBackStack(std::uint32_t classId);
    // MA 0x000685e0 GoGuiManager::SwitchTo: to the screen of that class
    // (findOrCreateDispatch; false when none). To the current screen: true,
    // nothing else. Otherwise canSwitch (slot 2) must agree (false if not);
    // the current screen (when any) is closed (slot 14) and, when it says so
    // (keepOnBackStack, slot 17), its class id pushed on the back stack; the
    // new screen becomes current and is opened (slot 13). True.
    bool switchTo(std::uint32_t classId);
    // MA 0x00068660 GoGuiManager::RequestPop: when the back stack is not
    // empty and its top's screen can be made, a pop is pending: true; else
    // false.
    bool requestPop();
    // MA 0x00068690 GoGuiManager::PopBackStack: no pop pending any more; with
    // an empty back stack false. The top's screen (findOrCreateDispatch) and
    // canSwitch must agree (false otherwise, the stack unchanged); the
    // current screen (when any) is closed, not pushed, the top's screen
    // becomes current and is opened (even when it was current), and the top
    // is popped. True.
    bool popBackStack();
    // MA 0x00068710 GoGuiManager::HandleCommand: the system commands 0-5 do
    // nothing here (true); anything else, 6 included, is switchTo(command).
    bool handleCommand(std::uint32_t command);
    // MA 0x00068750 GoGuiManager::ProcessPendingPop: popBackStack when a pop
    // is pending. True.
    bool processPendingPop();
    // MA 0x00068210 GoGuiManager::DestroyAllDispatches: every screen
    // destroyed in list order and the list emptied, no current screen, then
    // the background form destroyed (GoGuiDispatch::destroyBackgroundForm).
    // The back stack stays.
    void destroyAllDispatches();

    GoGuiDispatch* current() const { return m_current; }
    bool popPending() const { return m_popPending; }
    const std::list<std::uint32_t>& backStack() const { return m_backStack; }
    // The back stack emptied: MA 0x00013700 (STLport's list::clear) on +0x18,
    // which App::GameSession (MA 0x00015420, unit G01) runs once the HUD is
    // open.
    void clearBackStack() { m_backStack.clear(); }
    std::size_t dispatchCount() const { return m_dispatches.size(); }
    GoGuiDispatch* dispatchAt(std::size_t i) const { return m_dispatches[i].get(); }

private:
    GoGuiDispatch* m_current = nullptr;                       // +0x04
    bool m_popPending = false;                                // +0x08
    std::vector<std::unique_ptr<GoGuiDispatch>> m_dispatches; // +0x0c..+0x14
    std::list<std::uint32_t> m_backStack;                     // +0x18, class ids, the top at the back
};

} // namespace ma::engine
