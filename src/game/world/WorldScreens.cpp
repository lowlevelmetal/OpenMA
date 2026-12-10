// The World's screen and menu helpers: the entity-initialisation error
// screen after a level load and the multiplayer lobby's allowed-mech lists.
#include "core/Timer.h"
#include "engine/core/GameTimer.h"
#include "engine/render/mgD3DRenderer.h"
#include "game/player/GameOptions.h"
#include "game/world/G02Pending.h"
#include "game/world/Game.h"
#include "game/world/World.h"
#include "input/InputLayer.h"

#include <cstdio>
#include <string>
#include <vector>

namespace ma::game {

namespace pending = g02_pending;

namespace {

// GameOptions +0x124 (the current game) and its +0x78 (the mission header's
// root). OpenMA: none without a game (the original reads through it).
engine::MoeEntity* gameHeaderRoot() {
    const Game* game = GameOptions::get().game();
    return game != nullptr ? game->headerRoot() : nullptr;
}

// The error screen's texts (0x2fb8e0, 0x2fb8a8, 0x2fb87c, 0x2fb818,
// 0x2fb7b0, 0x2fb760, 0x2fb720, 0x2fb708, 0x2fb6c0).
constexpr const char* kTitle = "ERROR - Failed to initialize the following entities:";
constexpr const char* kSeeFile = "See file %s for details.";
constexpr const char* kOptions = "     Your Options:";
constexpr const char* kEnterGame = "          Press 'Start' to continue (enter game)";
constexpr const char* kNextPage = "          Press 'Start' to continue (for next page)";
constexpr const char* kPreviousPage = "          Press 'A' for previous page";
constexpr const char* kAbort = "          Press 'Back' to abort";

// The colour tables (four floats each, E06's data).
constexpr std::uint32_t kColourNormal = 0x00350050;
constexpr std::uint32_t kColourMessage = 0x0034fff0;
constexpr std::uint32_t kColourClass = 0x0034ffe0;

constexpr int kLeft = 0x30;
constexpr int kTop = 0x24;
constexpr int kBottom = 0x186;
constexpr float kOptionsGap = -1.5f; // 0x2fb8a4 (0xbfc00000)
constexpr float kHalf = 0.5f;        // 0x2e9e64

// The mechs the profile must unlock (MA 0x000c8440, 0x000c8560).
constexpr std::uint32_t kLockedMechA = 0x6e2e;
constexpr std::uint32_t kLockedMechB = 0x7b92;

// MA 0x0007ae00 (E06's char-to-wide conversion), for the ASCII texts.
std::u16string widen(const std::string& text) {
    return {text.begin(), text.end()};
}

bool pressed(const input::InputLayer& input, int channel) {
    const input::ChannelState* state = input.channels().get(channel, 0);
    return state != nullptr && state->pressStamp > input.channels().previousStamp();
}

// The allowed mechs of the mission header, filtered as the profile wants.
std::vector<std::uint32_t> allowedMechs(int profile, bool& unfiltered) {
    const pending::MissionHeader header = pending::MARoot_Header(gameHeaderRoot());
    unfiltered = profile >= 0 && pending::Profile_ExtraMechsUnlocked(profile);
    if (unfiltered)
        return header.allowedMechs;
    std::vector<std::uint32_t> out;
    for (std::uint32_t mech : header.allowedMechs) {
        if (mech != kLockedMechA && mech != kLockedMechB)
            out.push_back(mech);
    }
    return out;
}

// MA 0x000c7d30: the entry after (or before) `current`; 0 at either end or
// when it is not there.
std::uint32_t adjacent(const std::vector<std::uint32_t>& list, std::uint32_t current, bool forward) {
    for (std::size_t i = 0; i < list.size(); ++i) {
        if (list[i] != current)
            continue;
        if (!forward)
            return i == 0 ? 0 : list[i - 1];
        return i + 1 == list.size() ? 0 : list[i + 1];
    }
    return 0;
}

} // namespace

// MA 0x000c8440
std::uint32_t World::firstAllowedMech(int profile) {
    if (gameHeaderRoot() == nullptr)
        return 0;
    bool unfiltered = false;
    const std::vector<std::uint32_t> list = allowedMechs(profile, unfiltered);
    // OpenMA: an empty list gives 0 (the original reads its first entry).
    return list.empty() ? 0 : list.front();
}

// MA 0x000c8560
std::uint32_t World::adjacentAllowedMech(std::uint32_t current, bool forward, int profile) {
    if (current == 0)
        return 0;
    bool unfiltered = false;
    const std::vector<std::uint32_t> list = allowedMechs(profile, unfiltered);
    return adjacent(list, current, forward);
}

// MA 0x000ddca0 (assembly read). The page stack holds the number of records
// of each page shown before the current one.
bool World::showEntityInitErrors(const std::vector<EntityInitError>& errors, std::string_view logFile) {
    if (errors.empty())
        return true;
    input::InputLayer* input = inputLayer();
    if (input == nullptr)
        return true; // OpenMA: no pads to answer the screen
    World& world = get();
    engine::mgFont* font = nullptr;
    if (!pending::FontManager_LoadFont("\\fonts\\ArialReg20.mgfont", &font, 0) || font == nullptr)
        return true;
    engine::TextWriter* writer = pending::TextWriter_Create();
    pending::TextWriter_SetFont(writer, font);
    pending::TextWriter_SetColorTable(writer, kColourNormal);
    pending::TextWriter_Set7b490(writer, 1);
    const float scale[4] = {1.0f, 0.0f, 0.0f, 0.1f}; // 0x3f800000, 0, 0, 0x3dcccccd
    pending::TextWriter_Set7b420(writer, scale);
    pending::TextWriter_Set7b450(writer, 1, 2);
    const int lineHeight = pending::Font_LineHeight(font);
    pending::Font_Release(font);
    (void)world;

    std::vector<std::size_t> pages;
    std::size_t pageStart = 0;
    bool startPressed = false;
    bool lastPageShown = false;
    char line[512];
    for (;;) {
        engine::gameTimer().tick(false);
        input->update(false);
        if (pressed(*input, 4))
            startPressed = true;
        if (pressed(*input, 5)) {
            pending::LoadLog_Close();
            pending::TextWriter_Destroy(writer);
            return false; // the original: exit(2)
        }
        if (pressed(*input, 8) && !pages.empty()) {
            pageStart -= pages.back();
            pages.pop_back();
        }
        engine::mgD3DRenderer* renderer = nullptr;
        engine::mgD3DRenderer::getChecked(&renderer); // MA 0x00033670
        renderer->clear(0x17, 0x600000, 1.0f, 0);     // slot 21
        renderer->beginScene();                       // slot 19
        pending::TextWriter_Draw(writer, kLeft, kTop, scale, widen(kTitle));
        std::snprintf(line, sizeof line, kSeeFile, std::string(logFile).c_str());
        pending::TextWriter_DrawFormatted(writer, kLeft, lineHeight + kTop, scale, widen(line));
        const float lineHeightF = static_cast<float>(lineHeight);
        int y = lineHeight - ftol32(static_cast<X87>(lineHeightF) * kOptionsGap);
        pending::TextWriter_Draw(writer, kLeft, y + kTop, scale, widen(kOptions));
        y += lineHeight;
        pending::TextWriter_Draw(writer, kLeft, y + kTop, scale,
                                 widen(lastPageShown ? kEnterGame : kNextPage));
        if (!pages.empty()) {
            y += lineHeight;
            pending::TextWriter_Draw(writer, kLeft, y + kTop, scale, widen(kPreviousPage));
        }
        y += lineHeight;
        pending::TextWriter_Draw(writer, kLeft, y + kTop, scale, widen(kAbort));
        y += ftol32(static_cast<X87>(lineHeightF) * kHalf);
        std::size_t it = pageStart;
        int textY = y + kTop;
        for (; it != errors.size(); ++it) {
            if (y >= kBottom)
                break;
            y += lineHeight;
            textY += lineHeight;
            const EntityInitError& record = errors[it];
            if (!record.message.empty()) {
                pending::TextWriter_SetColorTable(writer, kColourMessage);
                std::snprintf(line, sizeof line, "UID:%04d %s", static_cast<int>(record.uid),
                              record.message.c_str());
            } else {
                pending::TextWriter_SetColorTable(writer, kColourClass);
                std::snprintf(line, sizeof line, "UID:%04d Template UID:%04d Class:%s",
                              static_cast<int>(record.uid), static_cast<int>(record.templateUid),
                              record.className.c_str());
            }
            pending::TextWriter_DrawFormatted(writer, kLeft, textY, scale, widen(line));
            pending::TextWriter_SetColorTable(writer, kColourNormal);
        }
        if (it == errors.size())
            lastPageShown = true;
        if (startPressed && it != errors.size()) {
            startPressed = false;
            pages.push_back(it - pageStart);
            pageStart = it;
        }
        engine::mgD3DRenderer::getChecked(&renderer);
        renderer->endScene(); // slot 20
        pending::Sprite2D_FlushAll();
        engine::mgD3DRenderer::getChecked(&renderer);
        renderer->present(); // slot 22
        if (startPressed)
            break;
    }
    pending::TextWriter_Destroy(writer);
    return true;
}

} // namespace ma::game
