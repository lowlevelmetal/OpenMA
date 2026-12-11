#include "game/frontend/MASingleHUDScreen.h"

#include "core/Timer.h"
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/DBNode.h"
#include "engine/core/GameTimer.h"
#include "engine/gogui/GoGuiComponent.h"
#include "engine/gogui/GoGuiForm.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgTexture.h"
#include "engine/sprite/Sprite2DMgr.h"
#include "game/audio/ChatterBox.h"
#include "game/entity/Nation.h"
#include "game/frontend/FrontEnd.h"
#include "game/frontend/G32Pending.h"
#include "game/frontend/MAGoGuiDispatch.h"
#include "game/frontend/MenuInput.h"
#include "game/frontend/WideText.h"
#include "game/gui/MAComponentDebugText.h"
#include "game/gui/MAComponentList.h"
#include "game/mission/MPGameType.h"
#include "game/mission/MissionState.h"
#include "game/mission/MissionStats.h"
#include "game/net/CD1Net.h"
#include "game/player/GameOptions.h"
#include "game/player/MAPlayer.h"
#include "game/player/PlayerAccess.h"

#include <algorithm>
#include <bit>

namespace ma::game {

namespace pending = g32_pending;
using engine::GoGuiComponent;
using engine::GoGuiForm;
using engine::MoeEntity;

namespace {

int g_pausingPort = 0;  // 0x003841a4
int g_pauseRequest = 0; // 0x0038385c
// The objectives text's hold time (0x00383864, made 5 s at its first use:
// the guard bit 0x00383868).
float g_objectiveHold = 0.0f;
bool g_objectiveHoldSet = false;

constexpr float kObjectiveHold = 5.0f;                         // 0x002f080c
constexpr float kHoldScaleLong = 0.1f;                         // 0x002e8678 (more than 25 queued)
constexpr float kHoldScaleMedium = 0.25f;                      // 0x002eba2c (more than 10)
constexpr float kHoldScaleShort = 0.5f;                        // 0x002e9e64 (more than 5)
constexpr float kFadeRateLong = 4.0f;                          // 0x002e8674
constexpr float kFadeRateMedium = 1.0f;                        // 0x002e8dc0
constexpr float kFadeRateShort = 0.5f;                         // 0x002e9e64
constexpr float kFadeRate = std::bit_cast<float>(0x3ea8f5c3u); // 0.33f
constexpr float kFiveMinutes = 301.0f;                         // 0x002f08ec
constexpr float kOneMinute = 61.0f;                            // 0x002f08d8
constexpr float kThirtySeconds = 31.0f;                        // 0x002f08c4

// The HUD's texts are MAComponentDebugTexts (unit G34) the screen writes.
// OpenMA: a missing text, which the original calls through, does nothing and
// counts as typed.
// MA 0x0008ced0 MAComponentDebugText::SetTextW
void setTextW(GoGuiComponent* c, std::u16string_view text) {
    if (MAComponentDebugText* t = MAComponentDebugText::from(c))
        t->setTextW(text);
}
// The six state alphas (+0xf8..+0x10c), written directly.
void setAllAlphas(GoGuiComponent* c, float alpha) {
    if (MAComponentDebugText* t = MAComponentDebugText::from(c))
        t->setAllAlphas(alpha);
}
// The typing done byte (+0xc0), written directly.
void setTypingDone(GoGuiComponent* c, bool on) {
    if (MAComponentDebugText* t = MAComponentDebugText::from(c))
        t->setTypingDone(on);
}
// MA 0x0008c840
bool typingDone(GoGuiComponent* c) {
    const MAComponentDebugText* t = MAComponentDebugText::from(c);
    return t == nullptr || t->isTypingDone();
}

// An objective's record (0x00388690 + 0x68 * index). OpenMA: null outside
// the ten records (the original reads past them).
const MissionObjective* objectiveRecord(int index) {
    if (index < 0 || index >= MissionState::kObjectiveCount)
        return nullptr;
    return &MissionState::get().objective(index);
}

// GetTickCount (MA 0x00016876, the kernel's; replaced): milliseconds of the
// real clock.
std::uint32_t tickCount() {
    return static_cast<std::uint32_t>(static_cast<std::uint64_t>(realClockSeconds() * 1000.0));
}

void setFlag(GoGuiComponent* c, std::uint32_t flag, bool on) {
    const std::uint32_t flags = c->componentFlags();
    c->setComponentFlags(on ? (flags | flag) : (flags & ~flag));
}

std::u16string decimal(std::int32_t value) {
    const wide::Arg args[] = {value};
    return wide::format(u"%d", args); // 0x002f08ac
}

// One row of the scoreboard: a player, or a team's row (no player) in a team
// game (8 bytes in the original's table of 12).
struct ScoreRow {
    MoeEntity* player = nullptr;
    std::int32_t team = 0;
};

// MA 0x00082ed0 (named maybe_MASingleHUDScreen::Helper_82ed0): a player's
// row, after its team's row (added once) in a team game. True.
bool addScoreRow(MoeEntity* player, std::vector<ScoreRow>& rows) {
    const int type = CD1Net::get().gameType(); // CD1Net::Get +0x350
    if (player == nullptr)
        return true;
    const std::int32_t team = player_access::nation(player); // +0x90
    if (mp_game_type::isTeamGame(type)) {
        const bool listed = std::ranges::any_of(rows, [&](const ScoreRow& r) { return r.team == team; });
        if (!listed)
            rows.push_back({nullptr, team});
    }
    rows.push_back({player, team});
    return true;
}

// (x < y) * 2 - 1: 1 puts the first after the second.
int order(std::int32_t x, std::int32_t y) {
    return x < y ? 1 : -1;
}

// MA 0x00083df0 (unnamed; OpenMA: CompareScoreRows; assembly read): the
// qsort comparator. Territories compare teams by statistic 0x18, then by
// nation. Otherwise teams and players compare by the game type's first
// statistic (0x12 score limited, 0x13 grinder, else 4), then 4 (score
// limited or grinder), then 5 reversed; teams then by index, players by
// name (wcscmp). In a team, the team's row comes first.
int compareTeams(std::int32_t a, std::int32_t b) {
    const std::int32_t na = nation::fromTeamIndex(a);
    const std::int32_t nb = nation::fromTeamIndex(b);
    std::int32_t sa = MANationStats::get(0x18, na);
    std::int32_t sb = MANationStats::get(0x18, nb);
    if (sa == sb) {
        sa = na;
        sb = nb;
    }
    return order(sa, sb);
}

int compareRows(const ScoreRow& a, const ScoreRow& b) {
    const int type = CD1Net::get().gameType();
    const bool scoreLimited = mp_game_type::isScoreLimited(type);
    const bool grinder = mp_game_type::isGrinder(type);
    const bool teamGame = mp_game_type::isTeamGame(type);
    const int first = scoreLimited ? 0x12 : grinder ? 0x13 : 4;
    if (teamGame) {
        if (a.team != b.team) {
            std::int32_t x = MANationStats::get(first, a.team);
            std::int32_t y = MANationStats::get(first, b.team);
            if (x != y)
                return order(x, y);
            if (scoreLimited || grinder) {
                x = MANationStats::get(4, a.team);
                y = MANationStats::get(4, b.team);
                if (x != y)
                    return order(x, y);
            }
            x = MANationStats::get(5, a.team);
            y = MANationStats::get(5, b.team);
            if (x != y)
                return order(y, x);
            return order(a.team, b.team);
        }
        if (a.player == nullptr || b.player == nullptr)
            return a.player != nullptr ? 1 : -1;
    }
    std::int32_t x = player_access::stat(a.player, first);
    std::int32_t y = player_access::stat(b.player, first);
    if (x != y)
        return order(x, y);
    if (scoreLimited || grinder) {
        x = player_access::stat(a.player, 4);
        y = player_access::stat(b.player, 4);
        if (x != y)
            return order(x, y);
    }
    x = player_access::stat(a.player, 5);
    y = player_access::stat(b.player, 5);
    if (x != y)
        return order(y, x);
    // MA 0x00083920 (the wide strings' construction) and wcscmp.
    const std::u16string nameA = player_access::name(a.player);
    const std::u16string nameB = player_access::name(b.player);
    const int c = nameA.compare(nameB);
    return c < 0 ? -1 : (c > 0 ? 1 : 0);
}

// MA 0x00082f60 MASingleHUDScreen::AddWaitingPlayer (CD1Net's player
// iteration's callback, the list its context): a player of another console
// (+0x2c and +0x26 clear) whose MAPlayer, found by its network key (MA
// 0x001adbe0), has +0xc3 set gets a row of the wait list. True (go on).
bool addWaitingPlayer(NetPlayerRecord& record, void* list) {
    if (!record.field2c && !record.local) {
        const auto key =
            static_cast<std::uint16_t>((static_cast<std::uint32_t>(record.globalId) & 0xff) << 8 |
                                       (static_cast<std::uint32_t>(record.port + 1) & 0xff));
        engine::MoeEntity* player = CD1Net::findPlayerByNetKey(key);
        if (player != nullptr && player_access::canBeIt(player)) {
            // OpenMA: nothing for a component that is no list.
            if (MAComponentList* l = MAComponentList::from(static_cast<GoGuiComponent*>(list)))
                l->addRow(record.name != nullptr ? std::u16string(record.name) : std::u16string(), nullptr,
                          0); // MA 0x000ac500
        }
    }
    return true;
}

} // namespace

int MASingleHUDScreen::pausingPort() {
    return g_pausingPort;
}
int MASingleHUDScreen::pauseRequest() {
    return g_pauseRequest;
}
void MASingleHUDScreen::setPauseRequest(int request) {
    g_pauseRequest = request;
}

// MA 0x00083290 MASingleHUDScreen::ctor
MASingleHUDScreen::MASingleHUDScreen()
    : m_startAny(menu_input::bind(input::kChStart, 0)), m_aAny(menu_input::bind(input::kChA, 0)) {
    m_inputLocked = true;      // +0x20
    m_watchControllers = true; // +0x23
}

// MA 0x000833e0 MASingleHUDScreen::dtor, MA 0x00083840, MA 0x000833d0
MASingleHUDScreen::~MASingleHUDScreen() {
    MAGoGuiDispatch::close();
    if (m_liveIcon != nullptr) {
        m_liveIcon->release(); // slot 10
        m_liveIcon = nullptr;
    }
    delete m_hudForm;
    m_hudForm = nullptr;
    delete m_messageForm;
    m_messageForm = nullptr;
    delete m_objectivesForm;
    m_objectivesForm = nullptr;
    delete m_scorePopup;
    m_scorePopup = nullptr;
    delete m_waitForm;
    m_waitForm = nullptr;
    delete m_statusPopup;
    m_statusPopup = nullptr;
    m_statusText = nullptr;
    m_messages.clear();
    if (World* world = World::instance(); world != nullptr && world->hudHook() == this)
        world->setHudHook(nullptr); // OpenMA: the World keeps no dangling hook
}

// MA 0x000837e0 MASingleHUDScreen::Create
std::unique_ptr<engine::RuntimeObj> MASingleHUDScreen::create() {
    return std::make_unique<MASingleHUDScreen>();
}

std::uint32_t MASingleHUDScreen::staticClassId() {
    static const std::uint32_t id = engine::classId("MASingleHUDScreen");
    return id;
}

// MA 0x00082c20 MASingleHUDScreen::GetRuntimeClass
const moe::ClassInfo& MASingleHUDScreen::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MASingleHUDScreen");
    return info;
}

// MA 0x00082d90
void MASingleHUDScreen::setVisible(bool visible) {
    if (m_hudForm != nullptr)
        m_hudForm->setVisible(visible); // MA 0x00068c00
}

// MA 0x00083010
bool MASingleHUDScreen::isVisible() const {
    return m_hudForm != nullptr && m_hudForm->isVisible();
}

// MA 0x00082e20
bool MASingleHUDScreen::holdsPause() const {
    return m_messageModal || controllerRemovedShown();
}

// MA 0x00082da0 MASingleHUDScreen::SetTimerText
void MASingleHUDScreen::setTimerText(float seconds) {
    if (m_clockText == nullptr)
        return;
    // FCOMP 0.0f, `test ah, 5 / jp`: below 0 (ordered) clears the clock.
    if (seconds < 0.0f) {
        setTextW(m_clockText, u""); // the empty string 0x0052ab14
        return;
    }
    const std::int32_t total = ftol32(seconds); // MA 0x001d0a50 _ftol2
    const wide::Arg args[] = {total / 60, total % 60};
    setTextW(m_clockText, wide::format(u"%02d:%02d", args)); // 0x002f0754
}

// MA 0x00083860
void MASingleHUDScreen::queueMessage(std::u16string_view message) {
    m_messages.emplace_back(message);
}

// MA 0x00083140 (named MASingleHUDScreen::Slot27)
void MASingleHUDScreen::setMessageForm(GoGuiForm* form, bool modal) {
    if (form == nullptr)
        return;
    delete m_messageForm;
    m_messageForm = form;
    m_messageModal = modal;
    m_messageAPressed = false;
    m_messageStartPressed = false;
}

// MA 0x000831d0 MASingleHUDScreen::Close
void MASingleHUDScreen::close() {
    World::get().setHudHook(nullptr); // +0x4c
    m_messages.clear();
}

// MA 0x000839b0 MASingleHUDScreen::Open
void MASingleHUDScreen::open() {
    engine::mgD3DRenderer* renderer = nullptr;
    engine::mgD3DRenderer::getChecked(&renderer); // MA 0x00033670
    if (m_liveIcon == nullptr && renderer != nullptr)
        renderer->findTexture("\\Sprites\\Controls\\LiveIcons\\xlive05.tif", &m_liveIcon); // slot 16
    if (m_hudForm == nullptr) {
        const char* path =
            PlayerList::countLocal() < 2 ? "Menus\\HUD\\singlehud.ggf" : "Menus\\HUD\\multihud.ggf";
        m_hudForm = loadForm(path);
        if (m_hudForm != nullptr) {
            const ColourBytes white{0xff, 0xff, 0xff, 0x80}; // 0x80ffffff
            m_clockText = frontend::createTextForm(m_hudForm, u"", white, nullptr);
            if (m_clockText != nullptr) {
                if (MAComponentDebugText* clock = MAComponentDebugText::from(m_clockText))
                    clock->setJustification(1, 0); // +0xd4, +0xd8
                m_clockText->setViewport({0, 0x28, 0x280, 400});
            }
            MAGoGuiDispatch::open();
        }
    }
    if (m_objectivesForm == nullptr) {
        m_objectivesForm = loadForm("Menus\\Objectives\\Objectives.ggf");
        if (m_objectivesForm != nullptr) {
            engine::DBNode* root = m_objectivesForm->root();
            engine::DBNode::initializeTree(root); // MA 0x00022c10
            m_objectivesForm->setFormFlags(m_objectivesForm->formFlags() | GoGuiForm::kEnabled);
            m_objectivesForm->setVisible(true); // MA 0x00068c00
            for (engine::DBNode* n = root != nullptr ? root->child() : nullptr; n != nullptr;
                 n = n->sibling()) {
                if (n->classId() == engine::classId("MAComponentDebugText")) { // RuntimeObj::IsClass
                    m_objectiveText = GoGuiComponent::fromNode(n);
                    break;
                }
            }
        }
    }
    if (m_objectiveText != nullptr)
        setFlag(m_objectiveText, GoGuiComponent::kVisible, false);
    if (m_scorePopup == nullptr && GameOptions::get().isMultiplayer()) {
        PopupStyle style;
        style.panelColour = {0, 0, 0, 200};
        style.height = 400;
        m_scorePopup = frontend::createPopupForm(std::nullopt, mp_game_type::name(CD1Net::get().gameType()),
                                                 0, &style, false);
        if (engine::DBNode* node =
                m_scorePopup->createNode(engine::classId("MAComponentList"))) { // 0x0038455c
            m_scoreboard = GoGuiComponent::fromNode(node);
            const int type = CD1Net::get().gameType();
            node->setId(m_scorePopup->nextFreeId());
            node->attachTo(m_scorePopup->root(), true);                   // MA 0x00022a30
            MAComponentList* board = MAComponentList::from(m_scoreboard); // made as one just above
            board->setFontPath(frontend::listFontPath());                 // +0x124
            m_scoreboard->setViewport(frontend::popupRect(3));
            board->setRowHeight(frontend::listFontHeight()); // +0x13c
            board->setSelectedInRowColour(false);            // +0x142
            buildScoreboard(m_scoreboard, type);
        }
        engine::DBNode::initializeTree(m_scorePopup->root());
        m_waitForm = new GoGuiForm();
        engine::SerializeObj* first = m_waitForm->loadFile(World::defaultFileManager(),
                                                           "menus\\multi\\multi_wait.ggf"); // MA 0x00022750
        m_waitForm->setRoot(static_cast<engine::DBNode*>(first));
        m_waitList = m_waitForm->findComponentByRefId(100); // MA 0x00068c70
        // OpenMA: the original faults without one (or writes another
        // component's fields).
        if (MAComponentList* wait = MAComponentList::from(m_waitList)) {
            wait->setSelectedInRowColour(false);            // +0x142
            wait->setFontPath(frontend::listFontPath());    // +0x124
            wait->setRowHeight(frontend::listFontHeight()); // +0x13c
            wait->setColumnWidth(0, 200);                   // MA 0x000aab40
        }
        engine::DBNode::initializeTree(m_waitForm->root());
    }
    if (m_statusPopup == nullptr) {
        PopupStyle style;
        style.width = 0x140;
        style.height = 0x78;
        style.panelColour = {0, 0, 0, 200};
        m_statusPopup = frontend::createPopupForm(std::u16string(), std::nullopt, 0, &style, false);
        engine::DBNode::initializeTree(m_statusPopup->root());
        m_statusText = frontend::popupBody(); // MA 0x00084e30
    }
    m_messages.clear();
    World::get().setHudHook(this); // +0x4c = this + 0x50
    if (GameOptions::get().isMultiplayer() && CD1Net::get().mode() != 2)
        g_pauseRequest = 1; // the start wait
    else
        g_pauseRequest = 0;
}

// MA 0x000834e0 (named maybe_MASingleHUDScreen::Helper_834e0)
void MASingleHUDScreen::updateObjectiveText() {
    GoGuiComponent* text = m_objectiveText;
    if (text == nullptr)
        return;
    if (!text->isVisible()) {
        if (!m_messages.empty()) {
            setFlag(text, GoGuiComponent::kVisible, true);
            m_objectiveAlpha = 1.0f;
            setAllAlphas(text, 1.0f);
            setTextW(text, m_messages.front());
            m_messages.pop_front();
            return;
        }
        if (GameOptions::get().isMultiplayer())
            return;
        // MissionObjectives (unit G27): the current one (0x00387ec8) and its
        // record's enabled (+0x0c), complete (+0x58) and description text
        // (+0x14).
        const MissionState& objectives = MissionState::get();
        const int current = objectives.currentObjective();
        const MissionObjective* record = objectiveRecord(current);
        if (m_objectiveShown == current || record == nullptr || !record->enabled || record->complete)
            return;
        m_objectiveShown = current;
        setFlag(text, GoGuiComponent::kVisible, true);
        m_objectiveAlpha = 1.0f;
        setAllAlphas(text, 1.0f);
        if (MAComponentDebugText* t = MAComponentDebugText::from(text))
            t->setText(objectiveRecord(m_objectiveShown)->descId); // slot 22
        return;
    }
    if (m_objectiveShown != MissionState::get().currentObjective() || !m_messages.empty())
        setTypingDone(text, true); // +0xc0
    if (!g_objectiveHoldSet) {
        g_objectiveHoldSet = true;
        g_objectiveHold = kObjectiveHold;
    }
    const std::size_t queued = m_messages.size(); // MA 0x000831b0
    if (!typingDone(text)) {                      // MA 0x0008c840
        // Still typing: the hold starts again, shorter with a long queue.
        g_objectiveHold = kObjectiveHold;
        if (queued > 25)
            g_objectiveHold = static_cast<float>(static_cast<X87>(kObjectiveHold) * kHoldScaleLong);
        else if (queued > 10)
            g_objectiveHold = static_cast<float>(static_cast<X87>(kObjectiveHold) * kHoldScaleMedium);
        else if (queued > 5)
            g_objectiveHold = static_cast<float>(static_cast<X87>(kObjectiveHold) * kHoldScaleShort);
        return;
    }
    const X87 dt = engine::gameTimer().frameDt(); // the double 0x00364600
    // FCOMP 0.0f, `test ah, 0x41 / jnz`: held while above 0 (ordered).
    if (g_objectiveHold > 0.0f) {
        g_objectiveHold = static_cast<float>(static_cast<X87>(g_objectiveHold) - dt);
        return;
    }
    float rate = kFadeRate;
    if (queued > 25)
        rate = kFadeRateLong;
    else if (queued > 10)
        rate = kFadeRateMedium;
    else if (queued > 5)
        rate = kFadeRateShort;
    // FMUL double dt, FSUBR float alpha, FST float.
    m_objectiveAlpha = static_cast<float>(static_cast<X87>(m_objectiveAlpha) - rate * dt);
    setAllAlphas(text, m_objectiveAlpha);
    // `test ah, 0x41 / jp`: hidden at or below 0 (ordered).
    if (m_objectiveAlpha <= 0.0f)
        setFlag(text, GoGuiComponent::kVisible, false);
}

// MA 0x00084510 MASingleHUDScreen::Update
std::uint32_t MASingleHUDScreen::update() {
    using menu_input::pressed;
    using menu_input::released;
    const bool multiplayer = GameOptions::get().isMultiplayer();
    if (multiplayer) {
        updateScoreboard(m_scoreboard, CD1Net::get().gameType());
        if (g_pauseRequest == 1)
            updateWaitList(m_waitList);
    }
    if (m_messageForm != nullptr)
        m_messageForm->update(); // the form's slot 9
    if (m_statusShown && m_statusHideTick < tickCount())
        m_statusShown = false;
    if (m_clockText != nullptr) {
        const bool objectiveShowing = m_objectiveText != nullptr && m_objectiveText->isVisible();
        setFlag(m_clockText, GoGuiComponent::kVisible, !objectiveShowing);
        if (!multiplayer) {
            setTimerText(kNoClock);                                          // 0x0034c3e4
        } else if (CD1Net::get().hasTimeLimit()) {                           // MA 0x001a9ce0
            const float left = static_cast<float>(CD1Net::get().timeLeft()); // FSTP float
            setTimerText(left);
            // `test ah, 5 / jp`: below each mark (ordered), once.
            if (left < kFiveMinutes && !m_said5Minutes) {
                m_said5Minutes = true;
                ChatterBox::get()->playEvent(("MPVO-5minutes"), nullptr, false);
            }
            if (left < kOneMinute && !m_said1Minute) {
                m_said1Minute = true;
                ChatterBox::get()->playEvent(("MPVO-1minute"), nullptr, false);
            }
            if (left < kThirtySeconds && !m_said30Seconds) {
                m_said30Seconds = true;
                ChatterBox::get()->playEvent(("MPVO-30Seconds"), nullptr, false);
            }
        }
    }
    std::uint32_t command = MAGoGuiDispatch::update();
    updateObjectiveText();
    if (m_messageForm != nullptr && m_messageModal) {
        bool dismissed = false;
        if (!m_messageAPressed)
            m_messageAPressed = pressed(m_aAny);
        else
            dismissed = released(m_aAny);
        if (!m_messageStartPressed)
            m_messageStartPressed = pressed(m_startAny);
        else
            dismissed = dismissed || released(m_startAny);
        if (dismissed) {
            delete m_messageForm;
            m_messageForm = nullptr;
            m_messageModal = false;
        }
        return command;
    }
    if (!released(m_startAny) || g_pauseRequest == 1)
        return command;
    // The port that let go of START.
    int port = 1;
    for (; port <= 4; ++port) {
        if (released(menu_input::bind(input::kChStart, port))) {
            g_pausingPort = port - 1;
            break;
        }
    }
    if (port >= 5)
        return command;
    const int locals = PlayerList::countLocal();
    for (int i = 0; i < locals; ++i) {
        MoeEntity* player = static_cast<engine::MoeEntity*>(PlayerList::local(i));
        if (player == nullptr || player_access::port(player) + 1 != port)
            continue;
        command = engine::classId("MAMenuPause"); // 0x003841a0
        if (m_objectiveText != nullptr && !multiplayer) {
            setFlag(m_objectiveText, GoGuiComponent::kVisible, true);
            m_objectiveAlpha = 1.0f;
            setAllAlphas(m_objectiveText, 1.0f);
            setTypingDone(m_objectiveText, true); // +0xc0
        }
        break;
    }
    return command;
}

// MA 0x00083020 MASingleHUDScreen::RenderUnderlay
void MASingleHUDScreen::renderUnderlay() {
    GoGuiDispatch::renderUnderlay();
    if (m_scorePopup != nullptr && World::get().frameByte41() && GameOptions::get().isMultiplayer())
        m_scorePopup->render(); // the form's slot 10
    if (m_statusShown && m_statusPopup != nullptr)
        m_statusPopup->render();
    if (m_messageForm != nullptr)
        m_messageForm->render();
    if (g_pauseRequest == 1 && m_waitForm != nullptr)
        m_waitForm->render();
    if (m_liveIcon != nullptr && pending::CD1Net_ShowLiveIcon()) {
        std::int32_t w = 0;
        std::int32_t h = 0;
        m_liveIcon->getSize(&w, &h); // slot 3
        const engine::GoGuiRect source{0, 0, w, h};
        const engine::GoGuiRect destination{0x250 - w, 0x24, w, h};
        const std::int32_t from[4] = {source.x, source.y, source.width, source.height};
        const std::int32_t to[4] = {destination.x, destination.y, destination.width, destination.height};
        engine::Sprite2DMgr::get()->drawTexture(m_liveIcon, from, to,
                                                engine::packColor({0, 0x80, 0x80, 0xff}),
                                                2); // MA 0x000111d0, MA 0x00048d00
    }
}

// MA 0x00082c30 MASingleHUDScreen::BuildScoreboard
void MASingleHUDScreen::buildScoreboard(GoGuiComponent* component, int gameType) {
    // OpenMA: nothing for a component that is no list.
    MAComponentList* list = MAComponentList::from(component);
    if (list == nullptr)
        return;
    const bool scoreLimited = mp_game_type::isScoreLimited(gameType);
    const bool grinder = mp_game_type::isGrinder(gameType);
    const auto header = [&](int column, std::uint32_t textId) {
        list->setHeaderText(column, World::get().getText(textId)); // MA 0x000cb1e0, MA 0x000aba90
    };
    if (mp_game_type::isTerritories(gameType)) {
        list->setColumnWidth(0, 0xb4); // MA 0x000aab40
        list->setColumnWidth(1, 0x50);
        header(0, 0x7d1c);
        header(1, 0x7d93);
        return;
    }
    list->setColumnWidth(0, 0xeb);
    list->setColumnWidth(1, 0x46);
    list->setColumnWidth(2, 0x67);
    if (scoreLimited || grinder)
        list->setColumnWidth(3, 0x67);
    std::uint32_t second = 0x7d44;
    std::uint32_t third = 0x7d45;
    if (scoreLimited) {
        second = 0x7d93;
        third = 0x7d44;
    } else if (grinder) {
        second = 0x7d44 + 0x4e;
        third = 0x7d44;
    }
    header(0, 0x7d19);
    header(1, second);
    header(2, third);
    if (scoreLimited || grinder)
        header(3, 0x7d45);
    if (gameType == 6)
        list->setHeaderText(1, u" "); // 0x002f0750
}

// MA 0x000840e0 MASingleHUDScreen::UpdateScoreboard
void MASingleHUDScreen::updateScoreboard(GoGuiComponent* component, int gameType) {
    if (!GameOptions::get().isMultiplayer())
        return;
    // OpenMA: nothing for a component that is no list.
    MAComponentList* list = MAComponentList::from(component);
    if (list == nullptr)
        return;
    std::vector<ScoreRow> rows;
    std::vector<std::int32_t> teams;
    const bool territories = mp_game_type::isTerritories(gameType);
    if (!territories) {
        for (int i = 0; i < static_cast<int>(PlayerList::players().size()); ++i)
            addScoreRow(PlayerList::getPlayer(i, nullptr), rows);
        // CRT qsort with MA 0x00083df0; OpenMA sorts stably (rows that
        // compare equal keep their order).
        std::ranges::stable_sort(rows,
                                 [](const ScoreRow& a, const ScoreRow& b) { return compareRows(a, b) < 0; });
    } else {
        for (int i = 0; i < static_cast<int>(PlayerList::players().size()); ++i) {
            MoeEntity* player = PlayerList::getPlayer(i, nullptr);
            if (player == nullptr)
                continue;
            const std::int32_t team = nation::toTeamIndex(player_access::nation(player));
            if (std::ranges::find(teams, team) == teams.end())
                teams.push_back(team);
        }
        std::ranges::stable_sort(teams,
                                 [](std::int32_t a, std::int32_t b) { return compareTeams(a, b) < 0; });
    }
    list->clearRows(); // MA 0x000ac5e0
    if (territories) {
        for (const std::int32_t team : teams) {
            const std::int32_t row =
                list->addRow(mp_game_type::teamName(team, gameType), nullptr, 0); // MA 0x000ac500
            const std::int32_t held = MANationStats::get(0x18, (nation::fromTeamIndex(team)));
            list->setCellText(row, 1, decimal(held)); // MA 0x000abad0
            list->setRowData(row, 0xffffffffu);       // MA 0x000aa960
        }
        return;
    }
    const bool scoreLimited = mp_game_type::isScoreLimited(gameType);
    const bool grinder = mp_game_type::isGrinder(gameType);
    (void)mp_game_type::isTeamGame(gameType); // asked, the answer unused
    int first = 4;
    int second = 5;
    if (scoreLimited) {
        first = 0x12;
        second = 4;
    } else if (grinder) {
        first = 0x13;
        second = 4;
    }
    const auto stat = [](const ScoreRow& r, int which) {
        return r.player == nullptr ? MANationStats::get(which, r.team) : player_access::stat(r.player, which);
    };
    for (const ScoreRow& r : rows) {
        std::u16string name = r.player != nullptr ? u"  " : u"";
        const std::u16string label = r.player == nullptr ? nation::teamName(nation::toTeamIndex(r.team))
                                                         : player_access::name(r.player);
        name += label.substr(0, 0x14);                           // wcsncat, 20 characters
        const std::int32_t row = list->addRow(name, nullptr, 0); // MA 0x000ac500
        list->setRowData(
            row, static_cast<std::uint32_t>(r.player == nullptr ? -1 : player_access::index(r.player)));
        const std::u16string firstText = decimal(stat(r, first));
        list->setCellText(row, 1, gameType == 6 ? std::u16string(u" ") : firstText);
        list->setCellText(row, 2, decimal(stat(r, second)));
        if (scoreLimited || grinder)
            list->setCellText(row, 3, decimal(stat(r, 5)));
    }
}

// MA 0x00082fb0 (named maybe_MASingleHUDScreen::UpdateWaitList)
void MASingleHUDScreen::updateWaitList(GoGuiComponent* list) {
    if (!GameOptions::get().isMultiplayer())
        return;
    // OpenMA: a component that is no list counts as an empty one.
    MAComponentList* waiting = MAComponentList::from(list);
    if (waiting != nullptr)
        waiting->clearRows();                                // MA 0x000ac5e0
    CD1Net::get().forEachPlayer(&addWaitingPlayer, list, 2); // MA 0x001ab570
    if (waiting == nullptr || waiting->rowCount() == 0)
        g_pauseRequest = 2; // everyone is in: the start wait ends
}

} // namespace ma::game
