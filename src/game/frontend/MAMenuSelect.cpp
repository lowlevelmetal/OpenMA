#include "game/frontend/MAMenuSelect.h"

#include "engine/bootstrap/Registry.h"
#include "engine/gogui/GoGuiComponent.h"
#include "engine/gogui/GoGuiForm.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "game/audio/ChatterBox.h"
#include "game/frontend/G33Pending.h"
#include "game/frontend/MACampaignManager.h"
#include "game/frontend/MenuInput.h"
#include "game/gui/MAComponentCycle.h"
#include "game/mech/MAMech.h"
#include "game/player/GameOptions.h"
#include "game/world/Game.h"
#include "game/world/World.h"

#include <cstdio>

namespace ma::game {

namespace pending = g33_pending;
using engine::GoGuiComponent;

namespace {

std::string g_mechStatsForm; // 0x00383da0

bool componentIsA(const GoGuiComponent* c, std::string_view className) {
    return c != nullptr && c->isKindOf(engine::classId(className));
}

} // namespace

// --- MAMenuMechSelect --------------------------------------------------------------------------

// MA 0x000a3c80 MAMenuMechSelect::ctor
MAMenuMechSelect::MAMenuMechSelect() {
    m_showBackground = true; // +0x1c
}

// MA 0x000a3c10 MAMenuMechSelect::dtor, MA 0x000a3cb0 MAMenuMechSelect::ScalarDeletingDtor
MAMenuMechSelect::~MAMenuMechSelect() {
    delete m_form;
    m_form = nullptr;
}

// MA 0x000a3d30 MAMenuMechSelect::Create
std::unique_ptr<engine::RuntimeObj> MAMenuMechSelect::create() {
    return std::make_unique<MAMenuMechSelect>();
}

std::uint32_t MAMenuMechSelect::staticClassId() {
    static const std::uint32_t id = engine::classId("MAMenuMechSelect"); // 0x003841f0
    return id;
}

// MA 0x000a3c00 MAMenuMechSelect::GetRuntimeClass
const moe::ClassInfo& MAMenuMechSelect::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAMenuMechSelect");
    return info;
}

// MA 0x000a3cd0 MAMenuMechSelect::Open
void MAMenuMechSelect::open() {
    if (m_form == nullptr)
        m_form = loadForm("Menus\\MechSelect\\MechSelect.ggf");
    m_yPressed = false;
    MAGoGuiDispatch::open();
    focusFirstComponent();
    m_barrel = nullptr;
    if (m_focus != nullptr && componentIsA(m_focus, "MAComponentCycleMechs")) { // 0x003845dc
        m_barrel = m_focus;
        static_cast<MAComponentCycle*>(m_barrel)->selectFirst();
    }
}

// MA 0x000a3db0 MAMenuMechSelect::OnAccept
void MAMenuMechSelect::onAccept(GoGuiComponent* component) {
    if (component == nullptr || !componentIsA(component, "MAComponentCycleMechs"))
        return;
    m_barrel = component;
    GameOptions::get().setPlayerMechUid(0, static_cast<std::uint32_t>(static_cast<std::int32_t>(
                                               static_cast<MAComponentCycle*>(component)->selectedId())));
}

// MA 0x000a3e00 MAMenuMechSelect::Update
std::uint32_t MAMenuMechSelect::update() {
    const std::uint32_t command = MAGoGuiDispatch::update();
    const input::ChannelState* y = menu_input::bind(input::kChY, 0); // Input::GetButtonState(0xb, 0)
    if (!m_yPressed) {
        if (menu_input::pressed(y)) {
            ChatterBox::get()->playEvent("FE_Activate", nullptr, false);
            m_yPressed = true;
        }
    } else if (menu_input::released(y) && m_barrel != nullptr) {
        GameOptions::get().setPlayerMechUid(0, static_cast<std::uint32_t>(static_cast<std::int32_t>(
                                                   static_cast<MAComponentCycle*>(m_barrel)->selectedId())));
        return MAMenuMechStats::staticClassId(); // 0x00383d98
    }
    return command;
}

// --- MAMenuMechStats ---------------------------------------------------------------------------

const std::string& MAMenuMechStats::formPath() {
    return g_mechStatsForm;
}
void MAMenuMechStats::resetProcessState() {
    g_mechStatsForm.clear();
}

// MA 0x00096c30 MAMenuMechStats::ctor
MAMenuMechStats::MAMenuMechStats() {
    m_showBackground = true; // +0x1c
}

// MA 0x00096b90 MAMenuMechStats::dtor, MA 0x00096c50 MAMenuMechStats::ScalarDeletingDtor
MAMenuMechStats::~MAMenuMechStats() {
    delete m_form;
    m_form = nullptr;
}

// MA 0x00096cf0 MAMenuMechStats::Create
std::unique_ptr<engine::RuntimeObj> MAMenuMechStats::create() {
    return std::make_unique<MAMenuMechStats>();
}

std::uint32_t MAMenuMechStats::staticClassId() {
    static const std::uint32_t id = engine::classId("MAMenuMechStats"); // 0x00383d98
    return id;
}

// MA 0x00096b80 MAMenuMechStats::GetRuntimeClass
const moe::ClassInfo& MAMenuMechStats::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAMenuMechStats");
    return info;
}

// MA 0x00096c70 MAMenuMechStats::Open (assembly read)
void MAMenuMechStats::open() {
    if (m_form == nullptr) {
        const std::uint32_t uid = GameOptions::get().playerMechUid(0);                        // MA 0x000e57e0
        engine::MoeEntityLibrary* global = World::get().globalLibrary();                      // World +0x04
        engine::MoeEntity* mech = global != nullptr ? global->findByUid(uid, true) : nullptr; // MA 0x0006bf50
        // MoeEntity::IsKindOf(MAMech), its answer unused; +0x4bc read
        // regardless (OpenMA: a missing 'Mech gives type 0).
        const std::int32_t type =
            mech != nullptr ? (asMech(mech) != nullptr ? asMech(mech)->mechType() : 0) : 0;
        char path[64];
        std::snprintf(path, sizeof path, "menus\\MechStat\\MechStat%.2d.ggf", type);
        g_mechStatsForm = path;
        m_form = loadForm(g_mechStatsForm);
    }
    MAGoGuiDispatch::open();
    focusFirstComponent();
}

// MA 0x00096c00 MAMenuMechStats::Close
void MAMenuMechStats::close() {
    MAGoGuiDispatch::close();
    removeForm(m_form);
    delete m_form;
    m_form = nullptr;
    removeAllForms();
}

// --- MAMenuNewMission --------------------------------------------------------------------------

// MA 0x000a3f40 MAMenuNewMission::ctor
MAMenuNewMission::MAMenuNewMission() {
    m_showBackground = true; // +0x1c
}

// MA 0x000a3ea0 MAMenuNewMission::dtor, MA 0x000a3f60 MAMenuNewMission::ScalarDeletingDtor
MAMenuNewMission::~MAMenuNewMission() {
    delete m_form;
    m_form = nullptr;
}

// MA 0x000a3f80 MAMenuNewMission::Create
std::unique_ptr<engine::RuntimeObj> MAMenuNewMission::create() {
    return std::make_unique<MAMenuNewMission>();
}

std::uint32_t MAMenuNewMission::staticClassId() {
    static const std::uint32_t id = engine::classId("MAMenuNewMission"); // 0x003841f8
    return id;
}

// MA 0x000a3e90 MAMenuNewMission::GetRuntimeClass
const moe::ClassInfo& MAMenuNewMission::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAMenuNewMission");
    return info;
}

// MA 0x000a3f10 MAMenuNewMission::Open
void MAMenuNewMission::open() {
    if (m_form == nullptr) {
        m_form = loadForm("menus\\mission\\mission.ggf");
        campaign::setActive(false); // 0x00383a74
    }
    MAGoGuiDispatch::open();
    focusFirstComponent();
}

// MA 0x000a3ff0 MAMenuNewMission::OnAccept (assembly read)
void MAMenuNewMission::onAccept(GoGuiComponent* component) {
    if (component == nullptr || !componentIsA(component, "MAComponentCycleMission")) // 0x003845f0
        return;
    GameOptions& options = GameOptions::get();
    char path[260];
    std::snprintf(path, sizeof path, "\\Missions\\%s.wdf",
                  static_cast<MAComponentCycle*>(component)->selectedTextA().c_str());
    options.setString00(path); // +0x00
    if (Game* game = options.game())
        game->loadMissionHeader(path); // MA 0x000ce2c0
}

} // namespace ma::game
