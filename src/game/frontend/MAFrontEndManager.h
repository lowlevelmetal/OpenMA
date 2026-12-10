#pragma once

// MAFrontEndManager (vtable 0x2f06b0, 3 slots, 0x1c bytes, constructor MA
// 0x000812c0; frontend map 3.1 and 4.1): the game's menu stack, the engine's
// GoGuiManager with the front end's first screen: the title the first time,
// MAMenuMain afterwards, or the screen the launch data names after a
// relaunch. MenuClassList is the "menu_queued" blob the App builds when it
// relaunches into the menus (MA 0x000122e0).

#include "engine/gogui/GoGuiManager.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace ma::game {

class MAFrontEndManager : public engine::GoGuiManager {
public:
    // MA 0x000812c0 MAFrontEndManager::ctor: the GoGuiManager.
    MAFrontEndManager() = default;
    // slot 0: MA 0x000813d0 (named MenuClassList::Helper_813d0; the
    // deleting destructor), MA 0x000812e0 MAFrontEndManager::dtor: the
    // background form destroyed (MA 0x00068dd0), then the GoGuiManager's.
    ~MAFrontEndManager() override;

    // slot 1 (+0x04) MA 0x000813f0 (unnamed; OpenMA: MAFrontEndManager::Start):
    // the first time, the screen the launch data names (a title launch's
    // class id, else "menu_start", which is removed) when a class has that
    // id, else MAMenuTitle; afterwards MAMenuMain.
    void start() override;

    // MA 0x00081330 MAFrontEndManager::OpenHUD: switchTo(MASingleHUDScreen).
    bool openHud();

    // 0x00383855: whether the front end has started once (the next start
    // opens MAMenuMain).
    static bool startedOnce();
    static void setStartedOnce(bool on);
};

// The "menu_queued" blob: a count, then that many class ids (u32 each).
class MenuClassList {
public:
    // MA 0x00081340 MenuClassList::Init(capacity): empty, room for
    // `capacity` ids (the original allocates capacity + 1 dwords).
    void init(std::size_t capacity);
    // MA 0x00081380 MenuClassList::Free: the storage freed, empty.
    void free();
    // MA 0x000813b0 MenuClassList::Push: appended and counted (OpenMA: false
    // past the capacity, where the original writes on).
    bool push(std::uint32_t classId);

    std::size_t size() const { return m_count; }
    std::size_t capacity() const { return m_capacity; }
    // The blob: the count, then the ids, as stored under "menu_queued".
    std::vector<std::byte> bytes() const;

private:
    std::size_t m_count = 0;           // +0x00
    std::size_t m_capacity = 0;        // +0x04
    std::vector<std::uint32_t> m_data; // +0x08: [0] the count, then the ids
};

} // namespace ma::game
