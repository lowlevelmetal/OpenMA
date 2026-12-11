#include "game/frontend/MAMenuMissionBriefing.h"

#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/gogui/GoGuiComponent.h"
#include "engine/gogui/GoGuiForm.h"
#include "engine/gogui/GoGuiManager.h"
#include "game/app/Launch.h"
#include "game/audio/ChatterBox.h"
#include "game/frontend/G32Pending.h"
#include "game/frontend/MACampaignManager.h"
#include "game/frontend/MAGoGuiDispatch.h"
#include "game/frontend/MAPlayerProfileSelect.h"
#include "game/frontend/MenuInput.h"
#include "game/gui/MAComponentDebugText.h"
#include "game/gui/MAComponentImage.h"
#include "game/gui/MAComponentMsnSound.h"
#include "game/player/GameOptions.h"

#include <cstdio>
#include <span>

namespace ma::game {

namespace pending = g32_pending;
using engine::GoGuiComponent;

namespace {

std::uint32_t g_voice = 0; // 0x00383910, the briefing voice's event handle

void setFlag(GoGuiComponent* c, std::uint32_t flag, bool on) {
    const std::uint32_t flags = c->componentFlags();
    c->setComponentFlags(on ? (flags | flag) : (flags & ~flag));
}

void stopVoiceEvent() {
    if (g_voice != 0) {
        ChatterBox::get()->stopEvent(g_voice); // MA 0x000d2220, MA 0x000d1290
        g_voice = 0;
    }
}

// The briefing's texts are MAComponentDebugTexts (classify keeps only
// those). OpenMA: a missing text, which the original calls through, does
// nothing and counts as typed but not skipped.
// MA 0x0008d2b0 MAComponentDebugText::SetText (slot 22)
void setText(GoGuiComponent* c, std::uint32_t id) {
    if (MAComponentDebugText* t = MAComponentDebugText::from(c))
        t->setText(id);
}
// MA 0x0008c840
bool typingDone(GoGuiComponent* c) {
    const MAComponentDebugText* t = MAComponentDebugText::from(c);
    return t == nullptr || t->isTypingDone();
}
// MA 0x0008c860
bool typingSkippedAndDone(GoGuiComponent* c) {
    const MAComponentDebugText* t = MAComponentDebugText::from(c);
    return t != nullptr && t->isTypingSkippedAndDone();
}
// MA 0x0008ce60
void restartTyping(GoGuiComponent* c) {
    if (MAComponentDebugText* t = MAComponentDebugText::from(c))
        t->restartTyping();
}
// The bytes +0xc0 (typing done) and +0xc1 (typing skipped), written directly.
void setTypingDone(GoGuiComponent* c, bool on) {
    if (MAComponentDebugText* t = MAComponentDebugText::from(c))
        t->setTypingDone(on);
}
void setTypingSkipped(GoGuiComponent* c, bool on) {
    if (MAComponentDebugText* t = MAComponentDebugText::from(c))
        t->setTypingSkipped(on);
}

} // namespace

// MA 0x000872f0 MAMenuMissionBriefing::ctor
MAMenuMissionBriefing::MAMenuMissionBriefing() {
    m_showBackground = true; // +0x1c
}

// MA 0x00087250 MAMenuMissionBriefing::dtor, MA 0x00087350 MAMenuMissionBriefing::ScalarDeletingDtor
MAMenuMissionBriefing::~MAMenuMissionBriefing() {
    delete m_form;
    m_form = nullptr;
}

// MA 0x000874d0 MAMenuMissionBriefing::Create
std::unique_ptr<engine::RuntimeObj> MAMenuMissionBriefing::create() {
    return std::make_unique<MAMenuMissionBriefing>();
}

std::uint32_t MAMenuMissionBriefing::staticClassId() {
    static const std::uint32_t id = engine::classId("MAMenuMissionBriefing");
    return id;
}

// MA 0x00087240 MAMenuMissionBriefing::GetRuntimeClass
const moe::ClassInfo& MAMenuMissionBriefing::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAMenuMissionBriefing");
    return info;
}

// MA 0x000872c0 (named maybe_MAMenuMissionBriefing::OnGameStart)
void MAMenuMissionBriefing::onGameStart() {
    stopVoiceEvent();
}

// MA 0x00087370
void MAMenuMissionBriefing::setTexts() {
    const auto base = static_cast<std::int32_t>(GameOptions::get().titleText()); // +0xa0
    if (text(1) != nullptr)
        setText(text(1), static_cast<std::uint32_t>(base)); // slot 22
    std::int32_t id = base;
    for (int tab = 2; tab <= 5; ++tab) {
        id += 2;
        if (GoGuiComponent* t = text(tab)) {
            setFlag(t, GoGuiComponent::kVisible, false);
            setText(t, static_cast<std::uint32_t>(id));
        }
    }
    if (text(6) != nullptr)
        setText(text(6), static_cast<std::uint32_t>(base + 1));
}

// MA 0x000873e0
void MAMenuMissionBriefing::classify(GoGuiComponent* c) {
    const std::uint32_t tab = c->tabId();
    if (tab == 7) {
        if (c->classId() == engine::classId("MAComponentImage")) { // RuntimeObj::IsClass, 0x00383a88
            m_image = c;
            return;
        }
    } else if (0 < static_cast<std::int32_t>(tab) && tab < 7) {
        if (c->classId() == engine::classId("MAComponentDebugText")) { // 0x00383a80
            m_texts[tab] = c;
            return;
        }
    }
    if (c->classId() == engine::classId("MAComponentMsnSound")) // 0x00384574
        m_voice = c;
}

// MA 0x00087530
void MAMenuMissionBriefing::classifyTree(engine::DBNode* node) {
    while (node != nullptr) {
        if (GoGuiComponent* c = GoGuiComponent::fromNode(node))
            classify(c);
        classifyTree(node->sibling()); // +0x18
        node = node->child();          // +0x1c
    }
}

// MA 0x00087450 (named maybe_MAMenuMissionBriefing::IsVoiceDone)
bool MAMenuMissionBriefing::objectiveDone() {
    GoGuiComponent* typing = text(m_current + 1); // +0x58 + current * 4
    GoGuiComponent* description = text(6);
    bool counting = false;
    if (typingDone(typing)) {                     // MA 0x0008c840
        if (typingSkippedAndDone(description)) {  // MA 0x0008c860
            setTypingSkipped(description, false); // +0xc1
            restartTyping(description);           // MA 0x0008ce60
            setFlag(description, GoGuiComponent::kVisible, true);
        } else if (typingDone(description)) {
            // FLD double frameDt, FSUBR float hold, FSTP float.
            m_hold = static_cast<float>(static_cast<X87>(m_hold) - engine::gameTimer().frameDt());
            counting = true;
        }
    }
    if (!counting)
        m_hold = kDescriptionHold; // 0x002f0dac
    // FCOMP 0.0f, `test ah, 0x41 / jp`: done when ordered at or below 0.
    return m_hold <= 0.0f;
}

// MA 0x00087560 MAMenuMissionBriefing::Close
void MAMenuMissionBriefing::close() {
    if (!m_accepted) {
        if (MAComponentMsnSound* voice = MAComponentMsnSound::from(m_voice))
            voice->stop(); // slot 25
        stopVoiceEvent();
    }
    MAGoGuiDispatch::close();
}

// MA 0x000875a0
void MAMenuMissionBriefing::playVoice() {
    MAComponentMsnSound* voice = MAComponentMsnSound::from(m_voice);
    if (voice == nullptr)
        return;
    voice->stop(); // slot 25
    stopVoiceEvent();
    g_voice = voice->play(); // slot 24
    m_voicePlayed = true;
}

// MA 0x000875f0 MAMenuMissionBriefing::ShowObjective
void MAMenuMissionBriefing::showObjective(int index) {
    if (m_image == nullptr)
        return;
    const std::uint32_t mission = GameOptions::get().missionNumber(); // +0x94
    char path[64];
    if (index == 0)
        std::snprintf(path, sizeof path, "\\Sprites\\mission\\SelectMission%.2d.tif",
                      static_cast<int>(mission));
    else
        std::snprintf(path, sizeof path, "\\Sprites\\MissionBriefing\\M%.2d_OBJ%.2d.tif",
                      static_cast<int>(mission), index);
    // OpenMA: classify keeps only an MAComponentImage here.
    if (MAComponentImage* image = MAComponentImage::from(m_image))
        image->setTexture(path); // MA 0x0008f380
}

// MA 0x000876a0
void MAMenuMissionBriefing::showCurrent() {
    if (GoGuiComponent* typing = text(m_current + 1)) {
        setFlag(typing, GoGuiComponent::kVisible, true);
        restartTyping(typing);
    }
    if (GoGuiComponent* description = text(6)) {
        const auto base = static_cast<std::int32_t>(GameOptions::get().titleText()); // +0xa0
        setText(description, static_cast<std::uint32_t>(base + 1 + m_current * 2));
        showObjective(m_current);
        setTypingSkipped(description, true); // +0xc1
        setTypingDone(description, true);    // +0xc0
        setFlag(description, GoGuiComponent::kVisible, false);
    }
}

// MA 0x00087710 MAMenuMissionBriefing::Open
void MAMenuMissionBriefing::open() {
    m_voicePlayed = false;
    m_count = static_cast<std::int32_t>(GameOptions::get().feObjectiveCount()); // +0x98
    if (m_form == nullptr) {
        m_form = loadForm("menus\\MissionBriefing\\MissionBriefing.ggf");
        if (m_form != nullptr && m_form->root() != nullptr) // OpenMA: the original reads it regardless
            classifyTree(m_form->root()->child());
    }
    MAGoGuiDispatch::open();
    if (!m_accepted) {
        m_current = 0;
        m_selected = 0;
        showCurrent();
        if (MAComponentMsnSound* voice = MAComponentMsnSound::from(m_voice)) {
            voice->setIndex(0); // slot 22
            playVoice();
        }
        if (text(1) != nullptr)
            setFlag(text(1), GoGuiComponent::kButton, true);
        setTexts();
    }
    focusFirstComponent();
    m_accepted = false;
    m_backPressed = false;
}

// MA 0x000877b0 (named maybe_MAMenuMissionBriefing::Finish)
void MAMenuMissionBriefing::finishCurrent() {
    if (GoGuiComponent* typing = text(m_current + 1)) {
        setTypingDone(typing, true);    // +0xc0
        setTypingSkipped(typing, true); // +0xc1
        setTypingDone(typing, true);
    }
    if (GoGuiComponent* description = text(6)) {
        setTypingDone(description, true);
        setTypingSkipped(description, true);
        setTypingDone(description, true);
        setFlag(description, GoGuiComponent::kVisible, false);
    }
    ++m_current;
    if (m_current < m_count + 1) {
        showCurrent();
        return;
    }
    if (text(1) != nullptr)
        setFlag(text(1), GoGuiComponent::kButton, false);
    if (text(6) != nullptr)
        setFlag(text(6), GoGuiComponent::kVisible, true);
    focusFirstComponent();
}

// MA 0x00087830 MAMenuMissionBriefing::OnAccept
void MAMenuMissionBriefing::onAccept(GoGuiComponent* /*component*/) {
    if (m_count < m_current) {
        m_accepted = true;
        return;
    }
    do {
        finishCurrent();
    } while (m_current <= m_count);
}

// MA 0x00087860 MAMenuMissionBriefing::Update
std::uint32_t MAMenuMissionBriefing::update() {
    using menu_input::pressed;
    using menu_input::released;
    if (!m_backPressed)
        m_backPressed = pressed(m_b) || pressed(m_back);
    if (m_current <= m_count) {
        if (text(m_current + 1) == nullptr || text(6) == nullptr || objectiveDone())
            finishCurrent();
    } else {
        // Every objective typed: the focused objective's title picks the
        // picture and the description.
        for (int i = 1; i <= m_count; ++i) {
            if (m_focus != text(i + 1))
                continue;
            if (i != m_selected) {
                m_selected = i;
                if (GoGuiComponent* description = text(6)) {
                    const auto base = static_cast<std::int32_t>(GameOptions::get().titleText()); // +0xa0
                    setText(description, static_cast<std::uint32_t>(base + i * 2 + 1));
                }
                showObjective(i);
            }
            break;
        }
    }
    if (campaign::active() && m_backPressed && (released(m_b) || released(m_back))) {
        notifyCommand(engine::kCommandReject, nullptr); // slot 9
        if (m_manager == nullptr || !m_manager->requestPop())
            return engine::kCommandNone;
        MAPlayerProfileCampaignSelect::setReturnToCampaign(true); // 0x00383c88
        const std::byte on{1};
        launch::store().set("mission_sel", std::span<const std::byte>(&on, 1));
        return engine::kCommandReject;
    }
    return MAGoGuiDispatch::update();
}

} // namespace ma::game
