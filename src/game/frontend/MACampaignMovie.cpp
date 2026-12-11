#include "game/frontend/MACampaignMovie.h"

#include "engine/bootstrap/Registry.h"
#include "engine/movie/Movie.h"
#include "engine/movie/MovieManager.h"
#include "engine/sound/SoundStream.h"
#include "fmt/EnginePath.h"
#include "game/app/App.h"
#include "game/app/Launch.h"
#include "game/frontend/MACampaignManager.h"
#include "game/frontend/MenuInput.h"
#include "game/frontend/PlayerProfile.h"

namespace ma::game {

namespace {

std::string g_movieFile; // 0x00383ed8

// Input::GetButtonState(channel, 0): let go this frame on any pad.
bool releasedOnAnyPad(int channel) {
    return menu_input::released(menu_input::bind(channel, 0));
}

} // namespace

const std::string& MACampaignMovie::movieFile() {
    return g_movieFile;
}

void MACampaignMovie::setMovieFile(std::string_view file) {
    g_movieFile = file;
}

std::string MACampaignMovie::moviePath(std::string_view file) {
    const fmt::SplitPath parts = fmt::cSplitPath(file); // _splitpath(file, 0, 0, name, ext)
    std::string path = "Movie\\";
    path += parts.name;
    path += "\\";
    path += file;
    return path;
}

// MA 0x00097880 MACampaignMovie::ctor
MACampaignMovie::MACampaignMovie() {
    m_keepOnBackStack = false; // +0x1d
}

// MA 0x00097960 MACampaignMovie::dtor, MA 0x00097af0 MACampaignMovie::ScalarDeletingDtor
MACampaignMovie::~MACampaignMovie() {
    releaseMovie();
}

void MACampaignMovie::releaseMovie() {
    if (m_movie != nullptr) {
        m_movie->unload(); // slot 2
        delete m_movie;    // slot 0
        m_movie = nullptr;
    }
}

// MA 0x000978f0 MACampaignMovie::Create
std::unique_ptr<engine::RuntimeObj> MACampaignMovie::create() {
    return std::make_unique<MACampaignMovie>();
}

std::uint32_t MACampaignMovie::staticClassId() {
    static const std::uint32_t id = engine::classId("MACampaignMovie"); // 0x00383ed0
    return id;
}

// MA 0x00097870 MACampaignMovie::GetRuntimeClass
const moe::ClassInfo& MACampaignMovie::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MACampaignMovie");
    return info;
}

// MA 0x000979d0 MACampaignMovie::Open
void MACampaignMovie::open() {
    MAGoGuiDispatch::open();
    if (engine::SoundStream* music = app_state::frontEndMusic();
        music != nullptr && music->isPlaying())                        // slot 17
        music->pause(true);                                            // slot 15
    engine::MovieManager* movies = engine::MovieManager::get(nullptr); // MA 0x00206640 MovieManager::Get(0)
    if (movies != nullptr)
        movies->loadDescriptor(moviePath(g_movieFile), &m_movie); // MA 0x002066b0
    if (m_movie != nullptr)
        m_movie->play(false); // slot 3
}

// MA 0x000978b0 MACampaignMovie::Close
void MACampaignMovie::close() {
    MAGoGuiDispatch::close();
    releaseMovie();
}

// MA 0x00097b10 MACampaignMovie::Update
std::uint32_t MACampaignMovie::update() {
    if (m_movie != nullptr) {
        m_movie->setRect(0, 0, 0x280, 0x1e0); // slot 12
        m_movie->update();                    // slot 20
    }
    // Input::GetButtonState(8 A, 5 Back, 9 B, 4 Start; any pad), in that order.
    if (!releasedOnAnyPad(input::kChA) && !releasedOnAnyPad(input::kChBack) &&
        !releasedOnAnyPad(input::kChB) && !releasedOnAnyPad(input::kChStart) && m_movie != nullptr &&
        m_movie->isPlaying()) // slot 11
        return MAGoGuiDispatch::update();
    if (!campaign::replay()) {
        campaign::setMissionSelect(false);
        launch::store().remove("mission_sel");
        PlayerProfile& profile = profiles::slot(0);
        profile.setMissionsEnded(profile.missionsEnded() + 1); // +0x98
        MACampaignManager::onMissionEnd(false);
    }
    if (engine::SoundStream* music = app_state::frontEndMusic();
        music != nullptr && music->isPaused()) // slot 16
        music->pause(false);                   // slot 15
    return MACampaignManager::staticClassId(); // 0x003839e8
}

// MA 0x000978e0 MACampaignMovie::RenderUnderlay
void MACampaignMovie::renderUnderlay() {
    if (m_movie != nullptr)
        m_movie->draw(); // slot 22
}

} // namespace ma::game
