#include "game/frontend/MAMenuEndMission.h"

#include "engine/bootstrap/Registry.h"
#include "engine/gogui/GoGuiComponent.h"
#include "engine/gogui/GoGuiForm.h"
#include "game/entity/Nation.h"
#include "game/frontend/FrontEnd.h"
#include "game/frontend/G32Pending.h"
#include "game/frontend/MAGoGuiDispatch.h"
#include "game/frontend/MASingleHUDScreen.h"
#include "game/frontend/WideText.h"
#include "game/gui/MAComponentDebugText.h"
#include "game/gui/MAComponentList.h"
#include "game/mission/MPGameType.h"
#include "game/mission/actions/MAActionNationWin.h"
#include "game/net/CD1Net.h"
#include "game/player/GameOptions.h"
#include "game/player/MAPlayer.h"
#include "game/player/PlayerAccess.h"
#include "game/world/World.h"

namespace ma::game {

namespace pending = g32_pending;
using engine::GoGuiComponent;

// MA 0x00086c50 MAMenuEndMission::ctor
MAMenuEndMission::MAMenuEndMission() {
    m_watchControllers = true; // +0x23
}

// MA 0x00086c90 MAMenuEndMission::dtor, MA 0x00086d90 MAMenuEndMission::ScalarDeletingDtor
MAMenuEndMission::~MAMenuEndMission() {
    delete m_form;
    m_form = nullptr;
    // The original then destroys the result text and the list (their slot
    // 3) although the form's tree has destroyed them already; OpenMA only
    // forgets them.
    m_resultText = nullptr;
    m_scoreboard = nullptr;
}

// MA 0x00086d10 MAMenuEndMission::Create
std::unique_ptr<engine::RuntimeObj> MAMenuEndMission::create() {
    return std::make_unique<MAMenuEndMission>();
}

std::uint32_t MAMenuEndMission::staticClassId() {
    static const std::uint32_t id = engine::classId("MAMenuEndMission");
    return id;
}

// MA 0x00086c40 MAMenuEndMission::GetRuntimeClass
const moe::ClassInfo& MAMenuEndMission::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAMenuEndMission");
    return info;
}

// MA 0x00086db0 MAMenuEndMission::OnAccept
void MAMenuEndMission::onAccept(GoGuiComponent* /*component*/) {
    GameOptions::get().setByte86(true); // +0x86
}

// MA 0x00086dc0 MAMenuEndMission::BuildResultText
void MAMenuEndMission::buildResultText() {
    const int type = CD1Net::get().gameType();
    const std::int32_t winner = MAActionNationWin::winningNation(); // 0x00388b18
    const std::int32_t winningTeam = nation::toTeamIndex(winner);
    const bool teamGame = mp_game_type::isTeamGame(type); // MA 0x000fe180
    std::u16string line = u" ";
    const auto said = [](std::uint32_t textId, std::u16string_view arg) {
        const std::u16string fmt = World::get().getText(textId);
        const wide::Arg args[] = {arg};
        return wide::format(fmt, args);
    };
    if (type != 6) {
        if (!teamGame) {
            bool found = false;
            if (winner != 0) {
                for (int i = 0; i < static_cast<int>(PlayerList::players().size()); ++i) {
                    engine::MoeEntity* player = PlayerList::getPlayer(i, nullptr);
                    if (player != nullptr && player_access::nation(player) == winner) { // +0x90
                        line = said(0x7db7, player_access::name(player));               // MA 0x000d25d0
                        found = true;
                        break;
                    }
                }
            }
            // OpenMA: no scoreboard list reads as an empty one (the original
            // reads its rows unchecked).
            if (const MAComponentList* board = MAComponentList::from(m_scoreboard);
                !found && board != nullptr) {
                bool tie = false;
                if (board->rowCount() > 1) {
                    const std::int32_t first = wide::toInt(board->cellText(0, 1));  // MA 0x000aaa00
                    const std::int32_t second = wide::toInt(board->cellText(1, 1)); // MA 0x000aaa00
                    tie = first == second;
                }
                if (!tie) {
                    line = said(0x7db7, board->cellText(0, 0));
                    (void)board->rowData(0); // MA 0x000aaa70, the answer unused
                }
            }
        } else if (winningTeam >= 0) {
            line = said(0x7dc0, nation::name(winner)); // MA 0x00103490
        }
    }
    // OpenMA: the original faults without a text.
    if (MAComponentDebugText* text = MAComponentDebugText::from(m_resultText))
        text->setTextW(line); // MA 0x0008ced0
}

// MA 0x00086f60 (named maybe_MAMenuEndMission::Helper_86f60)
void MAMenuEndMission::buildScoreboard() {
    if (m_form == nullptr || !GameOptions::get().isMultiplayer())
        return;
    const int rowHeight = frontend::listFontHeight();
    engine::DBNode* node = m_form->createNode(engine::classId("MAComponentList")); // 0x0038455c
    if (node == nullptr)
        return; // OpenMA: the original faults
    m_scoreboard = GoGuiComponent::fromNode(node);
    const engine::GoGuiRect body = frontend::popupRect(3);
    node->setId(m_form->nextFreeId());
    node->attachTo(m_form->root(), true);                         // MA 0x00022a30
    MAComponentList* board = MAComponentList::from(m_scoreboard); // made as one just above
    board->setFontPath(frontend::listFontPath());                 // +0x124
    m_scoreboard->setViewport({body.x, body.y + rowHeight, body.width, body.height - rowHeight});
    board->setRowHeight(frontend::listFontHeight()); // +0x13c
    board->setSelectedInRowColour(false);            // +0x142
    const int type = CD1Net::get().gameType();
    MASingleHUDScreen::buildScoreboard(m_scoreboard, type);
    const engine::GoGuiRect top = frontend::popupRect(3);
    if (type == 2 && nation::toTeamIndex(MAActionNationWin::winningNation()) < 0) // 0x00388b18
        MAActionNationWin::setWinningNation(1);
    const ColourBytes grey{0x80, 0x80, 0x80, 0xff}; // 0xff808080
    m_resultText = frontend::createTextForm(m_form, u" ", grey, nullptr);
    if (m_resultText == nullptr)
        return;
    m_resultText->setViewport({top.x, top.y, top.width, rowHeight});
    m_resultText->setComponentFlags(m_resultText->componentFlags() | GoGuiComponent::kButton);
    m_resultText->setActivateCommand(engine::kCommandReject);
}

// MA 0x00087100 (named maybe_MAMenuEndMission::Helper_87100)
void MAMenuEndMission::buildNetworkPopup() {
    PopupStyle style;
    style.height = 400;
    const std::optional<std::u16string> heading = World::get().getText(0x7d84);
    m_form = frontend::createPopupForm(std::nullopt, heading, kPopupOk, &style, false);
    buildScoreboard();
    addForm(m_form); // MA 0x00069330
}

// MA 0x00087160 MAMenuEndMission::Open
void MAMenuEndMission::open() {
    if (m_form == nullptr) {
        if (GameOptions::get().isMultiplayer() && CD1Net::get().mode() == 1)
            pending::CD1Net_EndLiveSession(); // MA 0x001b1450
        // The original destroys leftover components here; with no form there
        // are none (they live in the form).
        m_scoreboard = nullptr;
        m_resultText = nullptr;
        const std::int32_t reason = GameOptions::get().missionEndRequest(); // +0x11c
        if (reason == 1)
            m_form = loadForm("Menus\\MissionFailed\\failed.ggf");
        else if (reason == 2)
            m_form = loadForm("Menus\\MissionSuccessful\\success.ggf");
        else if (reason == 3)
            buildNetworkPopup();
    }
    MAGoGuiDispatch::open();
    MASingleHUDScreen::updateScoreboard(m_scoreboard, CD1Net::get().gameType());
    if (GameOptions::get().missionEndRequest() == 3) // +0x11c
        buildResultText();
    focusFirstComponent();
    GameOptions::get().setByte86(false); // +0x86
}

} // namespace ma::game
