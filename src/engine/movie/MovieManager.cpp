#include "engine/movie/MovieManager.h"

#include "core/Log.h"
#include "engine/core/Memory.h"
#include "engine/movie/Movie.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/sound/SoundMgr.h"
#include "fmt/IniFile.h"
#include "fmt/MovieDesc.h"
#include "vfs/FileManager.h"
#include "vfs/Path.h"
#include "vfs/StreamIO.h"

#include <algorithm>
#include <optional>
#include <vector>

namespace ma::engine {

namespace {
MovieManager* g_instance = nullptr; // 0x00517bf4
mem::Heap* g_managerHeap = nullptr; // 0x00517bec
mem::Heap* g_binkHeap = nullptr;    // 0x00517bf0
} // namespace

// MA 0x00206550 MovieManager::MovieManager
MovieManager::MovieManager(SoundMgr* sound) : m_sound(sound) {
    if (g_managerHeap == nullptr) {
        mem::createHeap(0x7fffffff, "Movie\\Manager", &g_managerHeap);
        mem::createHeap(0x7fffffff, "Movie\\Bink", &g_binkHeap);
    }
    mgD3DRenderer* renderer = nullptr;
    mgD3DRenderer::getChecked(&renderer);
    DisplaySettings settings;
    if (renderer != nullptr)
        renderer->getDisplaySettings(&settings);
    m_refreshRate = settings.refreshRate;
    // With a DirectSound device: BinkSetSoundSystem(BinkOpenDirectSound,
    // the device) and BinkSetMemory(MA 0x002063f0, 0x00206410), which
    // OpenMA's player has no use for.
}

// OpenMA: the movies still listed leave it (the original's manager is never
// destroyed).
MovieManager::~MovieManager() {
    if (g_instance == this)
        g_instance = nullptr;
}

// MA 0x00206640 MovieManager::Get
MovieManager* MovieManager::get(SoundMgr* sound) {
    if (g_instance == nullptr)
        g_instance = new MovieManager(sound);
    return g_instance;
}

MovieManager* MovieManager::current() {
    return g_instance;
}

void MovieManager::destroy() {
    delete g_instance;
    g_instance = nullptr;
}

// MA 0x00206420 MovieManager::CreateBinkMovie
Movie* MovieManager::createBinkMovie() {
    return new BinkMovie(this);
}

// MA 0x00206490 MovieManager::CreateSpriteMovie
Movie* MovieManager::createSpriteMovie() {
    return new SpriteMovie(this);
}

// MA 0x00206500 MovieManager::Unregister
bool MovieManager::unregister(Movie* movie) {
    const auto it = std::find(m_movies.begin(), m_movies.end(), movie);
    if (it == m_movies.end())
        return false;
    m_movies.erase(it);
    return true;
}

// MA 0x002066b0 (MovieDesc::Load)
bool MovieManager::loadDescriptor(std::string_view path, Movie** out) {
    vfs::StreamIO stream;
    if (!stream.open(m_files, path, vfs::StreamIO::kRead) || stream.file() == nullptr)
        return false;
    // IniFile::Load (MA 0x001ff510) of the descriptor.
    fmt::IniFile ini;
    ini.parse(stream.file()->readAll());
    const std::optional<vfs::path::Split> parts = vfs::path::split(path);
    vfs::CurrentDirectory* cwd = m_files != nullptr ? &m_files->currentDirectory() : nullptr;
    if (cwd != nullptr)
        cwd->push(parts ? parts->dir : std::string());
    bool loaded = false;
    std::string error;
    if (const std::optional<fmt::MovieDesc> desc = fmt::readMovieDesc(ini, &error)) {
        Movie* movie = desc->sprite ? createSpriteMovie() : createBinkMovie();
        if (movie != nullptr) {
            if (movie->load(*desc)) {
                add(movie);
                *out = movie;
                loaded = true;
            } else {
                delete movie; // OpenMA (the original leaks it)
            }
        }
    } else {
        log::warn("movie: {}: {}", path, error);
    }
    if (cwd != nullptr)
        cwd->pop();
    return loaded;
}

} // namespace ma::engine
