#include "game/app/LoadingScreen.h"

#include "core/StringUtil.h"
#include "engine/bootstrap/Registry.h"
#include "engine/bootstrap/StaticObjects.h"
#include "engine/core/DBNode.h"
#include "engine/gogui/GoGuiComponent.h"
#include "engine/gogui/GoGuiForm.h"
#include "engine/moe/MoeEntity.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/moe/MoeSystem.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/sprite/Sprite2DMgr.h"
#include "game/app/App.h"
#include "game/app/AppSingletons.h"
#include "game/app/G01Pending.h"
#include "game/camera/LoadLog.h"
#include "game/gui/MAComponentDebugText.h"
#include "game/gui/MAComponentHealth.h"
#include "game/gui/MAComponentImage.h"
#include "game/net/CD1Net.h"
#include "game/player/GameOptions.h"
#include "game/world/World.h"

#include <format>
#include <string>

namespace ma::game {

namespace pending = g01_pending;

namespace {

LoadingScreen* g_current = nullptr; // 0x003524e8
bool g_forceLoadFailure = false;    // 0x003524ec

// The reveal's step (MA 0x002e8674, 4.0f) and the draws' interval (MA
// 0x002e8678, 0.1f).
constexpr float kRevealStep = 4.0f;
constexpr float kDrawInterval = 0.1f;

std::uint32_t classOf(const char* name) {
    return engine::classId(name);
}

// MA 0x0001cfd0 RuntimeObj::IsClass: exactly that class.
bool isClass(const engine::GoGuiComponent* c, const char* name) {
    return c != nullptr && c->classId() == classOf(name);
}

// MA 0x00015760 (unnamed; the callback of FindProgressBar): the first
// MAComponentHealth of kind 7 becomes the bar (+0x20); false stops the walk.
bool findProgressBarCB(engine::DBNode* node, std::uintptr_t screen) {
    engine::GoGuiComponent* c = engine::GoGuiComponent::fromNode(node);
    if (c == nullptr || !c->isKindOf(classOf("MAComponentHealth")) ||
        static_cast<MAComponentHealth*>(c)->indicator() != 7)
        return true;
    *reinterpret_cast<engine::GoGuiComponent**>(screen) = c;
    return false;
}

} // namespace

// MA 0x00015ea0 LoadingScreen::LoadingScreen
LoadingScreen::LoadingScreen(std::string_view path, bool flag)
    : m_flag(flag), m_stopwatch(false, engine::statics::stopwatchTicks()) {
    engine::MoeSystem::setInitHooks(&LoadingScreen::drawHook, &LoadingScreen::progressCallback);
    g_forceLoadFailure = false;
    g_current = this;
    m_form = std::make_unique<engine::GoGuiForm>();
    World& world = World::get();
    vfs::FileManager* files =
        world.fileManager() != nullptr ? world.fileManager() : World::defaultFileManager();
    engine::SerializeObj* root = m_form->loadFile(files, path); // MA 0x00022750 ObjectDB::LoadFile
    if (root == nullptr) {
        m_form.reset();
        return;
    }
    auto* node = static_cast<engine::DBNode*>(root); // DBNodeDB makes only DBNodes
    m_form->setRoot(node);
    engine::DBNode::initializeTree(node); // MA 0x00022c10
    findProgressBar();
    loadBackgrounds(m_form->root()->child());
    m_staggered = false;
    m_nextDraw = 0.0f;
    m_revealIndex = 0;
    m_revealTime = 3.0f;
    m_stopwatch.reset();
}

// MA 0x00015c10 (unnamed; the destructor), MA 0x00015cd0 (deleting)
LoadingScreen::~LoadingScreen() {
    engine::MoeSystem::setInitHooks(nullptr, nullptr);
    if (g_current == this) // OpenMA: the original clears it unconditionally
        g_current = nullptr;
    m_form.reset();
}

LoadingScreen* LoadingScreen::current() {
    return g_current;
}

bool LoadingScreen::forceLoadFailure() {
    return g_forceLoadFailure;
}

void LoadingScreen::setForceLoadFailure(bool on) {
    g_forceLoadFailure = on;
}

// MA 0x000156f0 LoadingScreen::ProgressCallback
bool LoadingScreen::progressCallback(engine::MoeEntity& entity, int /*phase*/) {
    if (!entity.isExecuteEnabled()) {
        if (LoadLog* log = missionTextFile())
            log->record(entity); // MA 0x000de1e0
    }
    LoadingScreen* s = g_current;
    if (s == nullptr) // OpenMA: the hooks only run while a screen is shown
        return true;
    const std::int32_t next = s->m_done + s->m_step;
    const std::int32_t total = s->m_total;
    const std::int32_t lower = next <= total ? next : total;
    std::int32_t done = next;
    if (lower < 1)
        done = 0;
    else if (total < next)
        done = total;
    s->m_done = done;
    if (total == 0) {
        s->m_percent = -1;
        return true;
    }
    s->m_percent = done * 100 / total;
    return true;
}

// MA 0x000159d0 and its tail MA 0x00015a10
bool LoadingScreen::drawHook(engine::MoeEntity& entity, int /*phase*/) {
    LoadingScreen* s = g_current;
    if (s == nullptr)
        return true;
    if (!s->m_stopwatch.isRunning())
        s->m_stopwatch.start(false);
    const X87 elapsed = s->m_stopwatch.elapsedSeconds();
    const float elapsedF = static_cast<float>(elapsed); // FST float [esp]
    if (elapsed < static_cast<X87>(s->m_nextDraw))      // test ah,5 / jnp: an ordered "below"
        return true;
    if (s->m_total == 0)
        s->m_total = countLibraryTree(entity.library());
    if (GameOptions::get().isMultiplayer()) {
        CD1Net::get();
        pending::CD1Net_Update();
        pending::CD1Net_PollStatus();
    }
    render();
    s->m_nextDraw = static_cast<float>(static_cast<X87>(elapsedF) + static_cast<X87>(kDrawInterval));
    return true;
}

// MA 0x000158c0 (named LoadingScreen::Render)
void LoadingScreen::render() {
    LoadingScreen* s = g_current;
    if (s == nullptr)
        return;
    if (!s->m_stopwatch.isRunning())
        s->m_stopwatch.start(false);
    s->revealImages();
    engine::mgD3DRenderer* renderer = nullptr;
    engine::mgD3DRenderer::getChecked(&renderer);
    renderer->clear(0x17, 0, 1.0f, 0); // slot 21
    renderer->beginScene();            // slot 19
    if (s->m_form != nullptr) {
        if (s->m_bar != nullptr) {
            // The original asks MAComponentHealth's IsKindOf and ignores the answer.
            static_cast<MAComponentHealth*>(s->m_bar)->setCustom(
                s->m_done, static_cast<std::uint32_t>(s->m_total)); // +0xb4, +0xb0
        }
        s->m_form->update(); // slot 9
        s->m_form->render(); // slot 10
    }
    engine::mgD3DRenderer::getChecked(&renderer);
    renderer->endScene();                   // slot 20
    engine::Sprite2DMgr::get()->flushAll(); // MA 0x00048960
    renderer->present();                    // slot 22
    if (AppHost* host = App::host())
        host->pictureOutsideDrawFrame();
}

// MA 0x000159b0 (named LoadingScreen::SetProgress)
void LoadingScreen::setProgress(std::int32_t done) {
    if (g_current != nullptr)
        g_current->m_done = done;
    render();
}

// MA 0x000156d0 (unnamed)
void LoadingScreen::setTotal(std::int32_t total) {
    if (g_current != nullptr)
        g_current->m_total = total;
}

// MA 0x000156e0 (unnamed)
void LoadingScreen::setStaggered(bool on) {
    if (g_current != nullptr)
        g_current->m_staggered = on;
}

// MA 0x00015800 (unnamed; OpenMA: RevealImages)
void LoadingScreen::revealImages() {
    const std::int32_t count = static_cast<std::int32_t>(GameOptions::get().feObjectiveCount());
    if (m_staggered) {
        const X87 elapsed = m_stopwatch.elapsedSeconds();
        if (m_revealIndex < 0)
            return;
        // FCOMP [+0x70] / test ah,0x41: on only when elapsed is above the time.
        if (!(elapsed > static_cast<X87>(m_revealTime)))
            return;
        // OpenMA: the index is checked against the list (the original reads
        // past it when the objectives outnumber the lines).
        if (m_form != nullptr && static_cast<std::size_t>(m_revealIndex) < m_images.size()) {
            if (engine::GoGuiComponent* image = m_images[static_cast<std::size_t>(m_revealIndex)])
                image->setComponentFlags(image->componentFlags() | engine::GoGuiComponent::kVisible);
        }
        ++m_revealIndex;
        m_revealTime = static_cast<float>(static_cast<X87>(m_revealTime) + static_cast<X87>(kRevealStep));
        if (m_revealIndex >= count)
            m_revealIndex = -1;
        return;
    }
    for (std::int32_t i = 0; i < count; ++i) {
        if (m_form != nullptr && static_cast<std::size_t>(i) < m_images.size()) {
            if (engine::GoGuiComponent* image = m_images[static_cast<std::size_t>(i)])
                image->setComponentFlags(image->componentFlags() | engine::GoGuiComponent::kVisible);
        }
    }
}

// MA 0x00015790 (unnamed; OpenMA: FindProgressBar)
void LoadingScreen::findProgressBar() {
    if (m_form == nullptr || m_form->root() == nullptr)
        return;
    engine::DBNode* root = m_form->root();
    for (engine::DBNode* c = root->child(); c != nullptr;) {
        engine::DBNode* next = c->sibling();
        if (!engine::DBNode::traversePostOrder(c, reinterpret_cast<std::uintptr_t>(&m_bar),
                                               &findProgressBarCB, nullptr))
            return;
        c = next;
    }
    findProgressBarCB(root, reinterpret_cast<std::uintptr_t>(&m_bar));
}

// MA 0x00015cf0 LoadingScreen::LoadBackground
void LoadingScreen::loadBackground(engine::GoGuiComponent* component) {
    if (component == nullptr)
        return;
    const auto tab = static_cast<std::int32_t>(component->tabId());
    if (tab == 7) {
        if (!isClass(component, "MAComponentImage"))
            return;
        std::string path;
        if (!GameOptions::get().isMultiplayer())
            path = std::format("\\Sprites\\Load\\LoadingM{:02d}.tif", GameOptions::get().missionNumber());
        else
            path = "\\Sprites\\Title\\mp_load.tif";
        static_cast<MAComponentImage*>(component)->setTexture(path); // MA 0x0008f380
        return;
    }
    if (tab <= 0 || tab >= 7 || !isClass(component, "MAComponentDebugText"))
        return;
    if (GameOptions::get().isMultiplayer()) {
        component->setComponentFlags(component->componentFlags() & ~engine::GoGuiComponent::kVisible);
        return;
    }
    const std::int32_t base = static_cast<std::int32_t>(GameOptions::get().titleText());
    if (tab == 1) {
        static_cast<MAComponentDebugText*>(component)->setText(static_cast<std::uint32_t>(base)); // slot 22
        return;
    }
    if (tab == 6) {
        static_cast<MAComponentDebugText*>(component)->setText(
            static_cast<std::uint32_t>(base + 1)); // slot 22
        return;
    }
    component->setComponentFlags(component->componentFlags() & ~engine::GoGuiComponent::kVisible);
    if (static_cast<std::int32_t>(GameOptions::get().feObjectiveCount()) < tab - 1)
        return;
    m_images.push_back(component); // MA 0x00015c90
    static_cast<MAComponentDebugText*>(component)->setText(
        static_cast<std::uint32_t>(base - 2 + tab * 2)); // slot 22
}

// MA 0x00015e70 (unnamed; OpenMA: LoadBackgrounds)
void LoadingScreen::loadBackgrounds(engine::DBNode* node) {
    while (node != nullptr) {
        loadBackground(engine::GoGuiComponent::fromNode(node));
        loadBackgrounds(node->sibling());
        node = node->child();
    }
}

std::int32_t LoadingScreen::countLibraryTree(const engine::MoeEntityLibrary* library) {
    std::int32_t count = 0;
    if (library != nullptr) {
        for (engine::MoeEntity* c = library->tail(); c != nullptr;) {
            engine::MoeEntity* next = c->sibling();
            count += c->countTree();
            c = next;
        }
    }
    return count + 1;
}

} // namespace ma::game
