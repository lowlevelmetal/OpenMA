#pragma once

// The loading screen (vtable 0x002e867c, 1 slot, 0x78 bytes; boot.md 4.3):
// a .ggf form (menus\load\load.ggf for App::LoadLevel,
// menus\transition\transition.ggf for MAGame's level transitions) drawn from inside the level
// load. Its constructor installs the activation pass's two hooks (MoeSystem
// 0x003685dc before and 0x003685d8 after each entity), so the load, which
// runs in one piece, draws the screen as it goes: the progress bar (an
// MAComponentHealth of kind 7) shows the entities activated out of a total,
// the background shows the mission's picture, and the objectives' lines
// (MAComponentDebugText, tab ids 2-5) appear one by one, 4 s apart, while
// the mission's archive is still being copied.
//
// One at a time: the screen being shown is the global 0x003524e8, which the
// hooks and the progress functions use.
//
// OpenMA: a picture presented here is outside the application's drawn frames
// (AppHost::pictureOutsideDrawFrame).

#include "core/Timer.h"

#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace ma::engine {
class DBNode;
class GoGuiComponent;
class GoGuiForm;
class MoeEntity;
class MoeEntityLibrary;
} // namespace ma::engine

namespace ma::game {

class LoadingScreen {
public:
    // MA 0x00015ea0 LoadingScreen::LoadingScreen(path, flag): no total, no
    // progress (-1 percent), a step of 1; the hooks installed, no forced load
    // failure (0x003524ec), the current screen (0x003524e8); a GoGuiForm made
    // and the file loaded into it. Without a file the form is deleted;
    // otherwise its tree is initialised (MA 0x00022c10), the progress bar
    // found and the backgrounds set (from the root's first child), the reveal
    // off, the next draw at 0, the reveal from the first image at 3 s, the
    // stopwatch reset.
    LoadingScreen(std::string_view path, bool flag);
    // slot 0 MA 0x00015cd0 (deleting), MA 0x00015c10 (the destructor): the
    // hooks removed, no current screen, the form deleted.
    virtual ~LoadingScreen();
    LoadingScreen(const LoadingScreen&) = delete;
    LoadingScreen& operator=(const LoadingScreen&) = delete;

    // 0x003524e8: the screen being shown.
    static LoadingScreen* current();
    // 0x003524ec: set, App::LoadLevel fails (nothing in retail sets it).
    static bool forceLoadFailure();
    static void setForceLoadFailure(bool on);

    // MA 0x000156f0 LoadingScreen::ProgressCallback (the hook after each
    // entity): an entity that did not activate (no flag 0x800) is recorded
    // in the load log (MissionTextFile::Get); then the current screen's done
    // count moves on by the step, clamped to [0, total], and its percentage
    // is done * 100 / total (-1 without a total). True.
    static bool progressCallback(engine::MoeEntity& entity, int phase);
    // MA 0x000159d0 (with its tail MA 0x00015a10; the hook before each
    // entity): the stopwatch started when it is not running; once it reaches
    // the next draw time (an ordered compare: not before it): the total, when
    // there is none, from the entity's library (see countLibraryTree), the
    // network pumped in a network game, the screen drawn, the next draw time
    // 0.1 s later (float). True.
    static bool drawHook(engine::MoeEntity& entity, int phase);
    // MA 0x000158c0 (named LoadingScreen::Render): the current screen: the
    // stopwatch started when not running, the images revealed, Clear(0x17),
    // BeginScene; with a form the progress bar given the total and done count
    // (+0xb0, +0xb4), the form updated (slot 9) and drawn (slot 10);
    // EndScene, the sprites flushed, Present.
    static void render();
    // MA 0x000159b0 (named LoadingScreen::SetProgress): the current screen's
    // done count, then render.
    static void setProgress(std::int32_t done);
    // MA 0x000156d0 (unnamed): the current screen's total.
    static void setTotal(std::int32_t total);
    // MA 0x000156e0 (unnamed): the current screen's reveal on or off.
    static void setStaggered(bool on);

    // MA 0x00015800 (unnamed; OpenMA: RevealImages): with the reveal on,
    // once the stopwatch passes the reveal time, the next image is shown (its
    // flag 2) and the time moves 4 s on (float), until the objectives' count
    // (GameOptions+0x98) is reached (then -1); with it off, every image up to
    // that count is shown.
    void revealImages();
    // MA 0x00015790 (unnamed; OpenMA: FindProgressBar) with its callback MA
    // 0x00015760: the first MAComponentHealth of kind 7, post-order over the
    // root's children's subtrees, then the root.
    void findProgressBar();
    // MA 0x00015cf0 LoadingScreen::LoadBackground(component): tab id 7 on an
    // MAComponentImage: the mission's loading picture
    // (\Sprites\Load\LoadingM%.2d.tif of GameOptions+0x94, or in a network
    // game \Sprites\Title\mp_load.tif). Tab ids 1-6 on an
    // MAComponentDebugText: hidden in a network game; otherwise 1 the text
    // GameOptions+0xa0, 6 that + 1, 2-5 hidden and, while within the
    // objectives' count, listed as images (MA 0x00015c90) with the text
    // +0xa0 - 2 + 2 * tab.
    void loadBackground(engine::GoGuiComponent* component);
    // MA 0x00015e70 (unnamed; OpenMA: LoadBackgrounds): loadBackground on
    // the node, the same on its next sibling's chain, then on to its first
    // child.
    void loadBackgrounds(engine::DBNode* node);

    // The original passes the entity's library (+0x68) to MoeEntity::CountTree
    // (MA 0x0006bbe0), which takes it as an entity: what it counts is the
    // library's newest entity (+0x10, read as a first child) with its
    // subtree, that entity's later siblings with theirs, plus one. Also App's
    // WaitForMissionArchive (on the level library) and Game's
    // InitProgressPreHook (MA 0x000cc840). Kept as the executable computes it.
    static std::int32_t countLibraryTree(const engine::MoeEntityLibrary* library);

    std::int32_t total() const { return m_total; }
    std::int32_t done() const { return m_done; }
    std::int32_t percent() const { return m_percent; }
    bool flag() const { return m_flag; }
    engine::GoGuiForm* form() const { return m_form.get(); }
    engine::GoGuiComponent* progressBar() const { return m_bar; }
    const std::vector<engine::GoGuiComponent*>& images() const { return m_images; }
    bool staggered() const { return m_staggered; }
    std::int32_t revealIndex() const { return m_revealIndex; }
    float revealTime() const { return m_revealTime; }
    float nextDraw() const { return m_nextDraw; }
    Stopwatch& stopwatch() { return m_stopwatch; }

private:
    std::int32_t m_total = 0;                      // +0x08
    std::int32_t m_done = 0;                       // +0x0c
    std::int32_t m_percent = -1;                   // +0x10
    std::int32_t m_step = 1;                       // +0x14
    bool m_flag = false;                           // +0x18 (the constructor's second argument; not read)
    std::unique_ptr<engine::GoGuiForm> m_form;     // +0x1c
    engine::GoGuiComponent* m_bar = nullptr;       // +0x20
    Stopwatch m_stopwatch;                         // +0x28 (0x30 bytes)
    float m_nextDraw = 0.0f;                       // +0x58
    bool m_staggered = false;                      // +0x5c
    std::vector<engine::GoGuiComponent*> m_images; // +0x60
    std::int32_t m_revealIndex = 0;                // +0x6c
    float m_revealTime = 3.0f;                     // +0x70 (0x40400000)
};

} // namespace ma::game
