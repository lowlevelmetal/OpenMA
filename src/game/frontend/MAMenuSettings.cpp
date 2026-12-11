#include "game/frontend/MAMenuSettings.h"

#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/gogui/GoGuiComponent.h"
#include "engine/gogui/GoGuiForm.h"
#include "engine/sound/SoundMgr.h"
#include "game/frontend/G33Pending.h"
#include "game/frontend/PlayerProfile.h"
#include "game/gui/MAComponentCycle.h"
#include "game/gui/MAComponentSlider.h"
#include "game/player/MAPlayer.h"
#include "game/world/GlobalSettings.h"
#include "game/world/World.h"

namespace ma::game {

namespace pending = g33_pending;
using engine::GoGuiComponent;

namespace {

// The root's first child (form +0x2c, root +0x1c).
GoGuiComponent* firstComponent(engine::GoGuiForm* form) {
    engine::DBNode* root = form != nullptr ? form->root() : nullptr;
    return root != nullptr ? GoGuiComponent::fromNode(root->child()) : nullptr;
}

// The SoundMgr volume types of the three sliders.
constexpr std::array<std::int32_t, 3> kVolumeTypes = {0, 2, 1};

void deleteForm(engine::GoGuiForm*& form) {
    delete form; // slot 0 with 1
    form = nullptr;
}

} // namespace

// === MAMenuVolume ===============================================================================

// MA 0x000a2fc0 MAMenuVolume::ctor
MAMenuVolume::MAMenuVolume() {
    m_showBackground = true; // +0x1c
}

// MA 0x000a2e40 MAMenuVolume::dtor, MA 0x000a3000 MAMenuVolume::ScalarDeletingDtor
MAMenuVolume::~MAMenuVolume() {
    deleteForm(m_form);
}

// MA 0x000a3080 MAMenuVolume::Create
std::unique_ptr<engine::RuntimeObj> MAMenuVolume::create() {
    return std::make_unique<MAMenuVolume>();
}

std::uint32_t MAMenuVolume::staticClassId() {
    static const std::uint32_t id = engine::classId("MAMenuVolume"); // 0x003841d0
    return id;
}

// MA 0x000a2e30 MAMenuVolume::GetRuntimeClass
const moe::ClassInfo& MAMenuVolume::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAMenuVolume");
    return info;
}

// MA 0x000a3020 (named maybe_MAMenuVolume::Helper_a3020) (assembly read)
void MAMenuVolume::bindSlider(GoGuiComponent* c) {
    const std::uint32_t tab = c->tabId();
    if (c->classId() != engine::classId("MAComponentSlider")) // RuntimeObj::IsClass, 0x00384554
        return;
    if (tab < 1 || tab > 3)
        return;
    const std::size_t i = tab - 1;
    m_sliders[i] = c;
    // FILD the volume, FMUL the float 1/65535, FSTP the float argument.
    const X87 position = static_cast<X87>(m_volumes[i]) * static_cast<X87>(kInverseScale);
    static_cast<MAComponentSlider*>(c)->setValueSnapped(static_cast<float>(position)); // MA 0x000a8990
}

// MA 0x000a3110 (named maybe_MAMenuVolume::BindSliders)
void MAMenuVolume::bindSliders(GoGuiComponent* first) {
    for (GoGuiComponent* c = first; c != nullptr; c = GoGuiComponent::fromNode(c->child())) {
        bindSlider(c);
        bindSliders(GoGuiComponent::fromNode(c->sibling()));
    }
}

// MA 0x000a3140 MAMenuVolume::InitSliders
void MAMenuVolume::initSliders() {
    for (std::size_t i = 0; i < kVolumeTypes.size(); ++i) {
        const std::int32_t volume =
            m_sound != nullptr ? m_sound->masterVolume(kVolumeTypes[i]) : 0; // MA 0x0002e6e0
        m_volumes[i] = volume;
        m_kept[i] = volume;
    }
    bindSliders(firstComponent(m_form));
}

// MA 0x000a3190 MAMenuVolume::Open
void MAMenuVolume::open() {
    m_sound = World::get().soundMgr(); // World::Get, the +0x10 getter
    bool slidersSet = true;
    if (m_form == nullptr) {
        m_form = loadForm(m_inGame ? "menus\\pause\\p_volume.ggf" : "menus\\Volume\\Volume.ggf");
        slidersSet = m_form != nullptr;
    }
    if (slidersSet)
        initSliders();
    MAGoGuiDispatch::open();
    focusFirstComponent();
}

// MA 0x000a2eb0 MAMenuVolume::Close
void MAMenuVolume::close() {
    for (std::size_t i = 0; i < kVolumeTypes.size(); ++i)
        if (m_sound != nullptr) // OpenMA: the original calls it on the manager unchecked
            m_sound->setMasterVolume(kVolumeTypes[i], m_kept[i]); // MA 0x0002f730
    MAGoGuiDispatch::close();
}

// MA 0x000a2ef0 MAMenuVolume::OnAccept
void MAMenuVolume::onAccept(GoGuiComponent* /*component*/) {
    m_kept = m_volumes;
    GlobalVolumes volumes;
    GlobalSettings::getVolumes(volumes); // MA 0x000cbf60, its answer overwritten
    volumes.sfx = static_cast<std::uint32_t>(m_volumes[0]);
    volumes.music = static_cast<std::uint32_t>(m_volumes[1]);
    volumes.speech = static_cast<std::uint32_t>(m_volumes[2]);
    GlobalSettings::setVolumes(volumes); // MA 0x000cbfb0
}

// MA 0x000a2f40 MAMenuVolume::Update (assembly read)
std::uint32_t MAMenuVolume::update() {
    for (std::size_t i = 0; i < kVolumeTypes.size(); ++i) {
        // The slider's float (ST0, MA 0x000a8980) times 65535.0f, then
        // _ftol2. OpenMA: a missing slider changes nothing (the original
        // reads it unchecked).
        if (m_sliders[i] == nullptr)
            continue;
        const float position = static_cast<MAComponentSlider*>(m_sliders[i])->value();
        const std::int32_t volume = ftol32(static_cast<X87>(position) * static_cast<X87>(kVolumeScale));
        if (volume != m_volumes[i]) {
            m_volumes[i] = volume;
            if (m_sound != nullptr)
                m_sound->setMasterVolume(kVolumeTypes[i], volume); // MA 0x0002f730
        }
    }
    return MAGoGuiDispatch::update();
}

// === MAMenuInGameVolume =========================================================================

// MA 0x00097230 MAMenuInGameVolume::ctor
MAMenuInGameVolume::MAMenuInGameVolume() {
    m_resetDeviceOnOpen = false; // +0x24
    m_showBackground = false;    // +0x1c
    m_watchControllers = true;   // +0x23
    m_inGame = true;             // +0x7c
}

// MA 0x00097210 MAMenuInGameVolume::dtor, MA 0x00097260 MAMenuInGameVolume::ScalarDeletingDtor
MAMenuInGameVolume::~MAMenuInGameVolume() = default;

// MA 0x00097280 MAMenuInGameVolume::Create
std::unique_ptr<engine::RuntimeObj> MAMenuInGameVolume::create() {
    return std::make_unique<MAMenuInGameVolume>();
}

std::uint32_t MAMenuInGameVolume::staticClassId() {
    static const std::uint32_t id = engine::classId("MAMenuInGameVolume"); // 0x00383ebc
    return id;
}

// MA 0x00097200 MAMenuInGameVolume::GetRuntimeClass
const moe::ClassInfo& MAMenuInGameVolume::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAMenuInGameVolume");
    return info;
}

// === MAMenuControllerConfig =====================================================================

// MA 0x000a32d0 MAMenuControllerConfig::ctor
MAMenuControllerConfig::MAMenuControllerConfig() {
    m_keepOnBackStack = false; // +0x1d
    m_showBackground = true;   // +0x1c
}

// MA 0x000a31f0 MAMenuControllerConfig::dtor, MA 0x000a3310 MAMenuControllerConfig::ScalarDeletingDtor
MAMenuControllerConfig::~MAMenuControllerConfig() {
    deleteForm(m_form);
    for (engine::GoGuiForm*& form : m_thumbstickDiagrams)
        deleteForm(form);
    for (engine::GoGuiForm*& form : m_buttonDiagrams)
        deleteForm(form);
}

// MA 0x000a34e0 MAMenuControllerConfig::Create
std::unique_ptr<engine::RuntimeObj> MAMenuControllerConfig::create() {
    return std::make_unique<MAMenuControllerConfig>();
}

std::uint32_t MAMenuControllerConfig::staticClassId() {
    static const std::uint32_t id = engine::classId("MAMenuControllerConfig"); // 0x003841d8
    return id;
}

// MA 0x000a31e0 MAMenuControllerConfig::GetRuntimeClass
const moe::ClassInfo& MAMenuControllerConfig::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAMenuControllerConfig");
    return info;
}

// MA 0x000a32b0 MAMenuControllerConfig::Apply
void MAMenuControllerConfig::onAccept(GoGuiComponent* /*component*/) {
    profiles::slot(0).setThumbstickLayout(static_cast<std::uint32_t>(m_thumbsticks)); // 0x00386380
    profiles::slot(0).setButtonLayout(static_cast<std::uint32_t>(m_buttons));         // 0x00386384
}

// MA 0x000a3330 MAMenuControllerConfig::InitWidget
void MAMenuControllerConfig::initWidget(GoGuiComponent* c) {
    const std::uint32_t tab = c->tabId();
    if (c->classId() != engine::classId("MAComponentCycle")) // RuntimeObj::IsClass, 0x003845f8
        return;
    World& world = World::get();
    if (tab == 1) {
        m_thumbstickBarrel = c;
        static_cast<MAComponentCycle*>(c)->clear();
        static_cast<MAComponentCycle*>(c)->addItem(world.getText(0x65), 0, -1, true); // Normal
        static_cast<MAComponentCycle*>(c)->addItem(world.getText(0x66), 1, -1, true); // Southpaw
        m_thumbsticks = static_cast<std::int32_t>(profiles::slot(0).thumbstickLayout());
        (void)static_cast<MAComponentCycle*>(c)->setSelected(m_thumbsticks, true);
    } else if (tab == 2) {
        m_buttonBarrel = c;
        static_cast<MAComponentCycle*>(c)->clear();
        static_cast<MAComponentCycle*>(c)->addItem(world.getText(0x72), 0, -1, true); // Normal
        static_cast<MAComponentCycle*>(c)->addItem(world.getText(0x73), 1, -1, true); // Alternate
        static_cast<MAComponentCycle*>(c)->addItem(world.getText(0x74), 2, -1, true); // Wacky
        m_buttons = static_cast<std::int32_t>(profiles::slot(0).buttonLayout());
        (void)static_cast<MAComponentCycle*>(c)->setSelected(m_buttons, true);
    }
}

// MA 0x000a3570 (named maybe_MAMenuControllerConfig::BindBarrels)
void MAMenuControllerConfig::bindBarrels(GoGuiComponent* first) {
    for (GoGuiComponent* c = first; c != nullptr; c = GoGuiComponent::fromNode(c->child())) {
        initWidget(c);
        bindBarrels(GoGuiComponent::fromNode(c->sibling()));
    }
}

// MA 0x000a3430 MAMenuControllerConfig::UpdateDiagram
void MAMenuControllerConfig::updateDiagram() {
    for (std::size_t i = 0; i < m_thumbstickDiagrams.size(); ++i)
        if (m_thumbstickDiagrams[i] != nullptr)
            m_thumbstickDiagrams[i]->setVisible(m_focus == m_thumbstickBarrel &&
                                                static_cast<std::int32_t>(i) ==
                                                    m_thumbsticks); // MA 0x00068c00
    for (std::size_t i = 0; i < m_buttonDiagrams.size(); ++i)
        if (m_buttonDiagrams[i] != nullptr)
            m_buttonDiagrams[i]->setVisible(m_focus == m_buttonBarrel &&
                                            static_cast<std::int32_t>(i) == m_buttons);
}

// MA 0x000a34b0 MAMenuControllerConfig::Update
std::uint32_t MAMenuControllerConfig::update() {
    if (m_thumbstickBarrel != nullptr)
        m_thumbsticks =
            static_cast<std::int32_t>(static_cast<MAComponentCycle*>(m_thumbstickBarrel)->selectedId());
    if (m_buttonBarrel != nullptr)
        m_buttons = static_cast<std::int32_t>(static_cast<MAComponentCycle*>(m_buttonBarrel)->selectedId());
    updateDiagram();
    return MAGoGuiDispatch::update();
}

// MA 0x000a35a0 MAMenuControllerConfig::Open
void MAMenuControllerConfig::open() {
    if (m_form == nullptr)
        m_form = loadForm("menus\\ControllerOptions\\ControllerConfig.ggf");
    if (m_form != nullptr)
        bindBarrels(firstComponent(m_form));
    if (m_thumbstickDiagrams[0] == nullptr)
        m_thumbstickDiagrams[0] = loadForm("menus\\ControllerOptions\\ThumbstickA_Default.ggf");
    if (m_thumbstickDiagrams[1] == nullptr)
        m_thumbstickDiagrams[1] = loadForm("menus\\ControllerOptions\\ThumbstickB_Southpaw.ggf");
    if (m_buttonDiagrams[0] == nullptr)
        m_buttonDiagrams[0] = loadForm("menus\\ControllerOptions\\ButtonsA_Default.ggf");
    if (m_buttonDiagrams[1] == nullptr)
        m_buttonDiagrams[1] = loadForm("menus\\ControllerOptions\\ButtonsB_Alternate.ggf");
    if (m_buttonDiagrams[2] == nullptr)
        m_buttonDiagrams[2] = loadForm("menus\\ControllerOptions\\ButtonsC_whacky.ggf");
    MAGoGuiDispatch::open();
    focusFirstComponent();
    updateDiagram();
}

// === MAMenuControllerOptions ====================================================================

// MA 0x000a37d0 MAMenuControllerOptions::ctor
MAMenuControllerOptions::MAMenuControllerOptions() {
    m_keepOnBackStack = false; // +0x1d
    m_showBackground = true;   // +0x1c
}

// MA 0x000a3660 MAMenuControllerOptions::dtor, MA 0x000a3810 MAMenuControllerOptions::ScalarDeletingDtor
MAMenuControllerOptions::~MAMenuControllerOptions() {
    deleteForm(m_form);
}

// MA 0x000a3920 MAMenuControllerOptions::Create
std::unique_ptr<engine::RuntimeObj> MAMenuControllerOptions::create() {
    return std::make_unique<MAMenuControllerOptions>();
}

std::uint32_t MAMenuControllerOptions::staticClassId() {
    static const std::uint32_t id = engine::classId("MAMenuControllerOptions"); // 0x003841e0
    return id;
}

// MA 0x000a3650 MAMenuControllerOptions::GetRuntimeClass
const moe::ClassInfo& MAMenuControllerOptions::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAMenuControllerOptions");
    return info;
}

// MA 0x000a36d0 (named maybe_MAMenuControllerOptions::IsSecondPlayer)
bool MAMenuControllerOptions::isSecondPlayer() const {
    if (!m_inGame)
        return false;
    const std::int32_t count = PlayerList::countLocal(); // MA 0x000d2ec0
    if (count <= 0)
        return false;
    std::int32_t i = 0;
    for (; i < count; ++i) {
        const MAPlayer* player = PlayerList::local(i);               // MA 0x000d2e70
        if (player != nullptr && player->port() + 1 == menuDevice()) // MA 0x000d2390, 0x003838f8
            break;
    }
    return i == 1;
}

// MA 0x000a3830 MAMenuControllerOptions::InitWidget
void MAMenuControllerOptions::initWidget(GoGuiComponent* c) {
    const std::uint32_t tab = c->tabId();
    if (c->classId() != engine::classId("MAComponentCycle")) // RuntimeObj::IsClass, 0x003845f8
        return;
    World& world = World::get();
    if (tab == 1) {
        m_invertBarrel = c;
        static_cast<MAComponentCycle*>(c)->clear();
        static_cast<MAComponentCycle*>(c)->addItem(world.getText(0xba), 0, -1, true); // NO
        static_cast<MAComponentCycle*>(c)->addItem(world.getText(0xb9), 1, -1, true); // YES
        (void)static_cast<MAComponentCycle*>(c)->setSelected(m_invertY ? 1 : 0, true);
    } else if (tab == 2) {
        m_vibrationBarrel = c;
        static_cast<MAComponentCycle*>(c)->clear();
        static_cast<MAComponentCycle*>(c)->addItem(world.getText(0xba), 0, -1, true);
        static_cast<MAComponentCycle*>(c)->addItem(world.getText(0xb9), 1, -1, true);
        (void)static_cast<MAComponentCycle*>(c)->setSelected(m_vibration ? 1 : 0, true);
    }
}

// MA 0x000a39b0 (named maybe_MAMenuControllerOptions::BindBarrels)
void MAMenuControllerOptions::bindBarrels(GoGuiComponent* first) {
    for (GoGuiComponent* c = first; c != nullptr; c = GoGuiComponent::fromNode(c->child())) {
        initWidget(c);
        bindBarrels(GoGuiComponent::fromNode(c->sibling()));
    }
}

// MA 0x000a3730 MAMenuControllerOptions::Update
std::uint32_t MAMenuControllerOptions::update() {
    if (m_invertBarrel != nullptr)
        m_invertY =
            static_cast<std::int32_t>(static_cast<MAComponentCycle*>(m_invertBarrel)->selectedId()) != 0;
    if (m_vibrationBarrel != nullptr) {
        m_vibration =
            static_cast<std::int32_t>(static_cast<MAComponentCycle*>(m_vibrationBarrel)->selectedId()) != 0;
        m_footVibration =
            static_cast<std::int32_t>(static_cast<MAComponentCycle*>(m_vibrationBarrel)->selectedId()) != 0;
    }
    return MAGoGuiDispatch::update();
}

// MA 0x000a3780 MAMenuControllerOptions::OnAccept
void MAMenuControllerOptions::onAccept(GoGuiComponent* component) {
    PlayerProfile& profile = profiles::slot(m_secondPlayer ? 1 : 0); // 0x003849f0 or 0x00386260
    profile.setInvertY(m_invertY);                                   // +0x11c
    profile.setVibration(m_vibration);                               // +0x11d
    profile.setFootVibration(m_footVibration);                       // +0x128
    MAGoGuiDispatch::onAccept(component);                            // MA 0x00011b30
}

// MA 0x000a39e0 MAMenuControllerOptions::Open
void MAMenuControllerOptions::open() {
    m_secondPlayer = isSecondPlayer();
    const PlayerProfile& profile = profiles::slot(m_secondPlayer ? 1 : 0);
    m_invertY = profile.invertY();
    m_vibration = profile.vibration();
    m_footVibration = profile.footVibration();
    if (m_form == nullptr)
        m_form = loadForm(m_inGame ? "menus\\pause\\p_controller.ggf"
                                   : "menus\\ControllerOptions\\ControllerOptions.ggf");
    if (m_form != nullptr)
        bindBarrels(firstComponent(m_form));
    MAGoGuiDispatch::open();
    focusFirstComponent();
}

// === MAMenuInGameControllerOptions ==============================================================

// MA 0x00097130 MAMenuInGameControllerOptions::ctor
MAMenuInGameControllerOptions::MAMenuInGameControllerOptions() {
    m_resetDeviceOnOpen = false; // +0x24
    m_showBackground = false;    // +0x1c
    m_watchControllers = true;   // +0x23
    m_inGame = true;             // +0x5c
}

// MA 0x000970b0 MAMenuInGameControllerOptions::dtor, MA 0x00097160
// MAMenuInGameControllerOptions::ScalarDeletingDtor
MAMenuInGameControllerOptions::~MAMenuInGameControllerOptions() = default;

// MA 0x00097180 MAMenuInGameControllerOptions::Create
std::unique_ptr<engine::RuntimeObj> MAMenuInGameControllerOptions::create() {
    return std::make_unique<MAMenuInGameControllerOptions>();
}

std::uint32_t MAMenuInGameControllerOptions::staticClassId() {
    static const std::uint32_t id = engine::classId("MAMenuInGameControllerOptions"); // 0x00383eb4
    return id;
}

// MA 0x000970a0 MAMenuInGameControllerOptions::GetRuntimeClass
const moe::ClassInfo& MAMenuInGameControllerOptions::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAMenuInGameControllerOptions");
    return info;
}

// MA 0x000970d0 MAMenuInGameControllerOptions::OnAccept
void MAMenuInGameControllerOptions::onAccept(GoGuiComponent* component) {
    MAPlayer* player = PlayerList::local(0);
    if (PlayerList::countLocal() > 1 && PlayerList::localInputDevice(0) != menuDevice()) // MA 0x000d34e0
        player = PlayerList::local(1);
    if (player != nullptr)
        player->setControllerInvertY(m_invertY); // MA 0x000d2540
    MAMenuControllerOptions::onAccept(component);
}

} // namespace ma::game
