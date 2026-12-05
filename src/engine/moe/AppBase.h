#pragma once

// AppBase, the engine's application base (vtable 0x002ed634, 5 slots;
// local/re/maps/boot.md 3): the game's App (unit G01) derives from it. Its
// constructor publishes the application (0x00368618).

#include <cstdint>

namespace ma::engine {

class AppBase {
public:
    // MA 0x0006bb90 AppBase::AppBase: the application pointer 0x368618 = this.
    AppBase();
    AppBase(const AppBase&) = delete;
    AppBase& operator=(const AppBase&) = delete;

    // slot 0 (+0x00) MA 0x0006bbc0 (scalar deleting), MA 0x0006bba0 (the
    // destructor, which only restores the vtable; the application pointer is
    // left as it is).
    virtual ~AppBase();
    // slot 1 (+0x04) Init: MA 0x00011690 (true).
    virtual bool init();
    // slot 2 (+0x08) MA 0x0006bbb0 AppBase::Shutdown: FileManager::Destroy; true.
    virtual bool shutdown();
    // slot 3 (+0x0c) Run: _purecall (App::Run 0x00015690).
    virtual std::uint32_t run() = 0;
    // slot 4 (+0x10) HandleMessage(message, a, b): _purecall (App::HandleMessage
    // 0x00015140).
    virtual std::uint32_t handleMessage(int message, std::uintptr_t a, std::uintptr_t b) = 0;

    // 0x00368618: the application constructed last.
    static AppBase* instance();
};

} // namespace ma::engine
