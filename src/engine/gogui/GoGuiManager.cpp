#include "engine/gogui/GoGuiManager.h"

#include "core/Log.h"
#include "engine/bootstrap/Registry.h"
#include "engine/gogui/GoGuiDispatch.h"
#include "moe/ClassRegistry.h"

#include <unordered_map>

namespace ma::engine {

namespace {

// OpenMA's own screen classes, by class id (registerOpenMADispatch).
std::unordered_map<std::uint32_t, RuntimeFactory>& openmaFactories() {
    static std::unordered_map<std::uint32_t, RuntimeFactory> factories;
    return factories;
}

// The instance (0x003684d8).
GoGuiManager*& instanceSlot() {
    static GoGuiManager* manager = nullptr;
    return manager;
}

} // namespace

// MA 0x00068400 GoGuiManager::ctor
GoGuiManager::GoGuiManager() {
    instanceSlot() = this;
}

// MA 0x00068470 GoGuiManager::dtor, MA 0x000684e0 (deleting)
GoGuiManager::~GoGuiManager() {
    destroyAllDispatches();
    instanceSlot() = nullptr;
}

GoGuiManager* GoGuiManager::instance() {
    return instanceSlot();
}

bool GoGuiManager::registerOpenMADispatch(const moe::ClassInfo& info, RuntimeFactory factory) {
    if (!moe::addExtensionClass(info)) {
        log::error("gogui: {} ({:#010x}) cannot be registered: its id is taken", info.name, info.id);
        return false;
    }
    openmaFactories()[info.id] = factory;
    return true;
}

// MA 0x00068530 GoGuiManager::FindOrCreateDispatch
GoGuiDispatch* GoGuiManager::findOrCreateDispatch(std::uint32_t classId) {
    for (std::size_t i = 0; i < m_dispatches.size(); ++i) {
        if (m_dispatches[i]->classId() == classId) // slot 2
            return m_dispatches[i].get();
    }
    // MA 0x0001d230 ClassRegistry::CreateInstanceById (OpenMA: or one of OpenMA's own screens)
    RuntimeFactory factory = registry().runtimeFactory(classId);
    if (factory == nullptr)
        if (const auto it = openmaFactories().find(classId); it != openmaFactories().end())
            factory = it->second;
    std::unique_ptr<RuntimeObj> object = factory ? factory() : nullptr;
    if (!object)
        return nullptr;
    if (!object->isKindOf(GoGuiDispatch::staticClassId())) {
        log::error("gogui: class {:#010x} ({}) is not a GoGuiDispatch", classId, object->className());
        return nullptr;
    }
    auto* dispatch = static_cast<GoGuiDispatch*>(object.release());
    dispatch->setManager(this);
    m_dispatches.emplace_back(dispatch);
    return dispatch;
}

// MA 0x00068500 GoGuiManager::PushBackStack
void GoGuiManager::pushBackStack(std::uint32_t classId) {
    m_backStack.push_back(classId);
}

// MA 0x000685e0 GoGuiManager::SwitchTo (assembly read)
bool GoGuiManager::switchTo(std::uint32_t classId) {
    GoGuiDispatch* next = findOrCreateDispatch(classId);
    if (!next)
        return false;
    if (next == m_current)
        return true;
    if (!canSwitch(m_current, next))
        return false;
    if (m_current) {
        m_current->close();
        // MA 0x0002ed20 (the list's push_back, shared by /OPT:ICF).
        if (m_current->keepOnBackStack())
            m_backStack.push_back(m_current->classId());
    }
    m_current = next;
    next->open();
    return true;
}

// MA 0x00068660 GoGuiManager::RequestPop
bool GoGuiManager::requestPop() {
    if (!m_backStack.empty() && findOrCreateDispatch(m_backStack.back())) {
        m_popPending = true;
        return true;
    }
    return false;
}

// MA 0x00068690 GoGuiManager::PopBackStack
bool GoGuiManager::popBackStack() {
    m_popPending = false;
    if (m_backStack.empty())
        return false;
    GoGuiDispatch* previous = findOrCreateDispatch(m_backStack.back());
    if (!previous || !canSwitch(m_current, previous))
        return false;
    if (m_current)
        m_current->close();
    m_current = previous;
    previous->open();
    m_backStack.pop_back();
    return true;
}

// MA 0x00068710 GoGuiManager::HandleCommand
bool GoGuiManager::handleCommand(std::uint32_t command) {
    switch (command) {
    case kCommandNone:
    case kCommandAccept:
    case kCommandReject:
    case kCommandSelect:
    case kCommandGame:
    case kCommandFrontEnd:
        return true;
    default:
        return switchTo(command);
    }
}

// MA 0x00068750 GoGuiManager::ProcessPendingPop
bool GoGuiManager::processPendingPop() {
    if (m_popPending)
        popBackStack();
    return true;
}

// MA 0x00068210 GoGuiManager::DestroyAllDispatches (assembly read)
void GoGuiManager::destroyAllDispatches() {
    // Each screen's deleting destructor (slot 3) in list order, then the
    // list emptied.
    for (std::unique_ptr<GoGuiDispatch>& dispatch : m_dispatches)
        dispatch.reset();
    m_dispatches.clear();
    m_current = nullptr;
    GoGuiDispatch::destroyBackgroundForm(); // MA 0x00068dd0 (a tail jump)
}

} // namespace ma::engine
