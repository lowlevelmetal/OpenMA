#include "game/frontend/MAMenuTitle.h"

#include "core/Timer.h"
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/gogui/GoGuiComponent.h"
#include "engine/gogui/GoGuiForm.h"
#include "engine/gogui/GoGuiRootComponent.h"
#include "engine/movie/Movie.h"
#include "engine/movie/MovieManager.h"
#include "game/frontend/MAGoGuiDispatch.h"
#include "game/frontend/MenuInput.h"
#include "game/gui/MAComponentHealth.h"
#include "game/world/World.h"
#include "vfs/FileCache.h"

namespace ma::game {

using engine::GoGuiComponent;

namespace {

// MA 0x0001c480 Input::AnyPressedA(0).
bool anyButtonPressed() {
    const input::ChannelTable* table = menu_input::channels();
    return table != nullptr && table->anyButtonPressed(0);
}

vfs::FileCache* worldFileCache() {
    return World::get().fileCache(); // World::Get and the +0x20 getter (MA 0x0002fbb0)
}

// MA 0x00021800 FileCache::GetProgress times 10.0f, then _ftol2.
std::int32_t progressOf(vfs::FileCache* cache) {
    const X87 percent = cache != nullptr ? cache->getProgress(kCommonArchive) : 0.0;
    return ftol32(percent * MAMenuTitle2::kProgressScale);
}

void setVisible(GoGuiComponent* c, bool on) {
    const std::uint32_t flags = c->componentFlags();
    c->setComponentFlags(on ? (flags | GoGuiComponent::kVisible) : (flags & ~GoGuiComponent::kVisible));
}

} // namespace

// --- MAMenuTitle ----------------------------------------------------------------------------------

// MA 0x0008ffe0 MAMenuTitle::ctor
MAMenuTitle::MAMenuTitle() {
    m_keepOnBackStack = false; // +0x1d
}

// MA 0x000901a0 MAMenuTitle::dtor, MA 0x00090210 MAMenuTitle::ScalarDeletingDtor
MAMenuTitle::~MAMenuTitle() {
    if (m_movie != nullptr) {
        m_movie->unload(); // slot 2
        delete m_movie;    // slot 0
        m_movie = nullptr;
    }
}

// MA 0x00090130 MAMenuTitle::Create
std::unique_ptr<engine::RuntimeObj> MAMenuTitle::create() {
    return std::make_unique<MAMenuTitle>();
}

std::uint32_t MAMenuTitle::staticClassId() {
    static const std::uint32_t id = engine::classId("MAMenuTitle");
    return id;
}

// MA 0x0008ffd0 MAMenuTitle::GetRuntimeClass
const moe::ClassInfo& MAMenuTitle::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAMenuTitle");
    return info;
}

// MA 0x00090010 MAMenuTitle::Open
void MAMenuTitle::open() {
    // MA 0x00206640 MovieManager::Get(0), MA 0x002066b0 MovieDesc::Load.
    const bool loaded =
        engine::MovieManager::get(nullptr)->loadDescriptor("Movie\\MAIntro\\MAIntro.mgv", &m_movie);
    if (loaded)
        m_movie->play(false); // slot 3
    vfs::FileCache* cache = worldFileCache();
    if (cache != nullptr) {
        cache->request(kCommonArchive, true, false); // MA 0x00021bc0
        m_commonCached = cache->isCached(kCommonArchive);
    } else {
        m_commonCached = false; // OpenMA: no cache, nothing cached
    }
    if (!loaded)
        return;
    MAGoGuiDispatch::open();
}

// MA 0x00090080 MAMenuTitle::Close
void MAMenuTitle::close() {
    if (m_movie != nullptr) {
        m_movie->unload(); // slot 2
        delete m_movie;    // slot 0
        m_movie = nullptr;
    }
    MAGoGuiDispatch::close();
}

// MA 0x000900b0 MAMenuTitle::Update
std::uint32_t MAMenuTitle::update() {
    const std::uint32_t next = MAMenuTitle2::staticClassId(); // 0x00383918
    if (m_movie == nullptr)
        return next;
    m_movie->update();                                                    // slot 20
    if ((!m_commonCached || !anyButtonPressed()) && m_movie->isPlaying()) // slot 11
        return GoGuiDispatch::update();
    m_movie->stop(); // slot 6
    return next;
}

// MA 0x00090100 MAMenuTitle::RenderUnderlay
void MAMenuTitle::renderUnderlay() {
    if (m_movie == nullptr)
        return;
    m_movie->setRect(0, 0, 0x280, 0x1e0); // slot 12
    m_movie->draw();                      // slot 22
}

// --- MAMenuTitle2 ---------------------------------------------------------------------------------

// MA 0x000879b0 MAMenuTitle2::ctor
MAMenuTitle2::MAMenuTitle2() {
    m_inputLocked = true;      // +0x20
    m_attractEnabled = false;  // +0x21
    m_keepOnBackStack = false; // +0x1d
    m_fileCache = worldFileCache();
    m_commonCached = m_fileCache != nullptr && m_fileCache->isCached(kCommonArchive); // MA 0x000217b0
}

// MA 0x00087a50 MAMenuTitle2::dtor, MA 0x00087b10 MAMenuTitle2::ScalarDeletingDtor
MAMenuTitle2::~MAMenuTitle2() {
    delete m_form;
    m_form = nullptr;
}

// MA 0x00087ab0 MAMenuTitle2::Create
std::unique_ptr<engine::RuntimeObj> MAMenuTitle2::create() {
    return std::make_unique<MAMenuTitle2>();
}

std::uint32_t MAMenuTitle2::staticClassId() {
    static const std::uint32_t id = engine::classId("MAMenuTitle2");
    return id;
}

// MA 0x000879a0 MAMenuTitle2::GetRuntimeClass
const moe::ClassInfo& MAMenuTitle2::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAMenuTitle2");
    return info;
}

// MA 0x00087b30 MAMenuTitle2::Open
void MAMenuTitle2::open() {
    if (m_form == nullptr)
        m_form = loadForm("Movie\\Title\\legalese.ggf");
    if (m_form != nullptr) { // OpenMA: the original reads the missing form's list
        for (engine::DBNode* node = m_form->firstNode(); node != nullptr; node = node->nextNode()) {
            if (node->isKindOf(engine::GoGuiRootComponent::staticClassId()))
                continue;
            GoGuiComponent* c = GoGuiComponent::fromNode(node);
            if (c == nullptr)
                continue;
            if (c->tabId() == 5)
                m_progressBar = c;
            else if (c->tabId() == 4)
                m_loadingLabel = c;
        }
    }
    if (m_progressBar != nullptr && m_loadingLabel != nullptr) {
        if (!m_commonCached) {
            setVisible(m_progressBar, true);
            setVisible(m_loadingLabel, true);
            // OpenMA: a bar that is no MAComponentHealth (the data's is one)
            // takes nothing.
            if (MAComponentHealth* bar = MAComponentHealth::from(m_progressBar)) {
                bar->setCustomMax(static_cast<std::uint32_t>(kProgressMax)); // +0xb0
                bar->setCustomValue(progressOf(m_fileCache));                // +0xb4
            }
        } else {
            setVisible(m_progressBar, false);
            setVisible(m_loadingLabel, false);
        }
    }
    MAGoGuiDispatch::open();
    m_startTime = static_cast<float>(realClockSeconds()); // MA 0x0001f070 Clock::Seconds, FSTP float
    focusFirstComponent();
}

// MA 0x00087c10 MAMenuTitle2::Update
std::uint32_t MAMenuTitle2::update() {
    const float now = static_cast<float>(realClockSeconds()); // FSTP float
    if (!m_commonCached) {
        if (m_fileCache == nullptr || !m_fileCache->isCached(kCommonArchive)) {
            m_startTime = now;
            const std::int32_t progress = progressOf(m_fileCache);
            if (MAComponentHealth* bar = MAComponentHealth::from(m_progressBar))
                bar->setCustomValue(progress); // +0xb4
        } else {
            if (m_progressBar != nullptr)
                setVisible(m_progressBar, false);
            if (m_loadingLabel != nullptr)
                setVisible(m_loadingLabel, false);
            m_commonCached = true;
            m_startTime = 0.0f;
        }
    } else if (anyButtonPressed()) {
        return kCommandEnterFrontEnd;
    }
    // FLD now, FSUB start, FCOMP timeout, `test ah, 0x41 / jz`: ordered
    // greater.
    if (static_cast<X87>(now) - m_startTime > m_timeout)
        return kCommandEnterFrontEnd;
    return MAGoGuiDispatch::update();
}

} // namespace ma::game
