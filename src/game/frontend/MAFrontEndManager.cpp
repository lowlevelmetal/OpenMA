#include "game/frontend/MAFrontEndManager.h"

#include "core/LaunchData.h"
#include "engine/bootstrap/Registry.h"
#include "engine/gogui/GoGuiDispatch.h"
#include "game/app/Launch.h"
#include "game/frontend/G32Pending.h"
#include "game/frontend/MASingleHUDScreen.h"

#include <cstring>

namespace ma::game {

namespace pending = g32_pending;

namespace {

bool g_startedOnce = false; // 0x00383855

// MA 0x0001d1c0 (moe): whether a RuntimeClass has the id.
bool isRuntimeClass(std::uint32_t id) {
    return engine::registry().find(moe::ClassFamily::Runtime, id) != nullptr;
}

} // namespace

bool MAFrontEndManager::startedOnce() {
    return g_startedOnce;
}

void MAFrontEndManager::setStartedOnce(bool on) {
    g_startedOnce = on;
}

// MA 0x000812e0 MAFrontEndManager::dtor, MA 0x000813d0 (deleting)
MAFrontEndManager::~MAFrontEndManager() {
    engine::GoGuiDispatch::destroyBackgroundForm(); // MA 0x00068dd0
}

// MA 0x000813f0
void MAFrontEndManager::start() {
    std::uint32_t first = engine::classId("MAMenuTitle"); // 0x00383b44
    if (g_startedOnce) {
        switchTo(engine::classId("MAMenuMain")); // 0x00383874
        return;
    }
    g_startedOnce = true;
    LaunchData& store = launch::store(); // MA 0x00022660 LaunchStore::Get
    if (pending::LaunchStore_launchType() == 2) {
        // Launched by another title: the first dword of its launch data
        // (0x00365378).
        const std::uint32_t named = pending::LaunchStore_titleMenu();
        if (isRuntimeClass(named)) {
            switchTo(named);
            return;
        }
    } else if (store.has("menu_start")) {
        const std::vector<std::byte>* data = store.get("menu_start");
        std::uint32_t named = 0;
        if (data != nullptr && data->size() >= 4)
            std::memcpy(&named, data->data(), 4);
        if (isRuntimeClass(named))
            first = named;
        store.remove("menu_start");
    }
    switchTo(first);
}

// MA 0x00081330 MAFrontEndManager::OpenHUD
bool MAFrontEndManager::openHud() {
    return switchTo(engine::classId("MASingleHUDScreen")); // 0x00383858
}

// MA 0x00081340 MenuClassList::Init
void MenuClassList::init(std::size_t capacity) {
    m_capacity = capacity;
    m_count = 0;
    m_data.assign(capacity + 1, 0);
    m_data[0] = 0;
}

// MA 0x00081380 MenuClassList::Free
void MenuClassList::free() {
    m_data.clear();
    m_data.shrink_to_fit();
    m_count = 0;
}

// MA 0x000813b0 MenuClassList::Push
bool MenuClassList::push(std::uint32_t classId) {
    if (m_count >= m_capacity || m_data.empty())
        return false; // OpenMA: the original writes past its storage
    m_data[1 + m_count] = classId;
    ++m_count;
    m_data[0] = static_cast<std::uint32_t>(m_count);
    return true;
}

std::vector<std::byte> MenuClassList::bytes() const {
    std::vector<std::byte> out;
    if (m_data.empty())
        return out;
    for (std::size_t i = 0; i <= m_count; ++i) {
        for (int b = 0; b < 4; ++b)
            out.push_back(static_cast<std::byte>((m_data[i] >> (8 * b)) & 0xff));
    }
    return out;
}

} // namespace ma::game
