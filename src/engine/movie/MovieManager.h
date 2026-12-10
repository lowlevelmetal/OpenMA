#pragma once

// The movie manager (gameobj map 13.1; 0xc bytes, the singleton 0x00517bf4):
// it keeps the open movies in a list, the sound manager their volumes come
// from and the display's refresh rate (50 selects a descriptor's PAL
// folder). MovieManager::Get makes it on first use; MovieDesc::Load (named
// so in the plan; a manager method) turns a .mgv descriptor into a movie.
//
// With a DirectSound device the original hands Bink its sound system and
// memory callbacks (BinkSetSoundSystem, BinkSetMemory with MA 0x002063f0 /
// 0x00206410 on the "Movie\Bink" heap); OpenMA's player needs neither.

#include <cstdint>
#include <list>
#include <string>
#include <string_view>

namespace ma::vfs {
class FileManager;
}

namespace ma::engine {

class Movie;
class SoundMgr;

class MovieManager {
public:
    // MA 0x00206550 MovieManager::MovieManager: the empty list, the sound
    // manager, the "Movie\Manager" and "Movie\Bink" heaps made if missing,
    // the refresh rate from the renderer's display settings (slot 3).
    explicit MovieManager(SoundMgr* sound);
    ~MovieManager();
    MovieManager(const MovieManager&) = delete;
    MovieManager& operator=(const MovieManager&) = delete;

    // MA 0x00206640 MovieManager::Get(sound): the singleton, made on first
    // use (the sound manager of the first call is kept).
    static MovieManager* get(SoundMgr* sound);
    // The singleton as it is (null before get).
    static MovieManager* current();
    // OpenMA: forgets (deletes) the singleton, for tests and the relaunch.
    static void destroy();

    // MA 0x002066b0 (named MovieDesc::Load): the descriptor read (IniFile
    // load; its folder pushed as the current directory), its [movie]
    // section's type made (movie: BinkMovie, sprite: SpriteMovie) and loaded
    // (slot 1); on success the movie joins the list and is `*out`. False
    // otherwise (OpenMA: the movie that failed to load is deleted; the
    // original leaks it).
    bool loadDescriptor(std::string_view path, Movie** out);
    // MA 0x00206420 MovieManager::CreateBinkMovie, MA 0x00206490
    // CreateSpriteMovie (from the "Movie\Manager" heap).
    Movie* createBinkMovie();
    Movie* createSpriteMovie();
    // MA 0x00206500 MovieManager::Unregister: the movie off the list; true
    // when it was on it.
    bool unregister(Movie* movie);
    // OpenMA: the list's append (MA 0x0002ed20, an /OPT:ICF list push_back
    // the plan names SoundMgr::AddActiveVoice).
    void add(Movie* movie) { m_movies.push_back(movie); }

    SoundMgr* soundMgr() const { return m_sound; }
    // +0x08: the display's refresh rate (DisplaySettings +0x14).
    std::int32_t refreshRate() const { return m_refreshRate; }
    const std::list<Movie*>& movies() const { return m_movies; }

    // OpenMA: what the original took from its singletons: the file manager
    // the descriptors and movies load through, and the console language a
    // localized movie's folder is named after (GetLanguageName(0)).
    void setFileManager(vfs::FileManager* files) { m_files = files; }
    vfs::FileManager* fileManager() const { return m_files; }
    void setLanguageName(std::string name) { m_language = std::move(name); }
    const std::string& languageName() const { return m_language; }
    void setRefreshRate(std::int32_t hz) { m_refreshRate = hz; }

private:
    std::list<Movie*> m_movies;          // +0x00
    SoundMgr* m_sound;                   // +0x04
    std::int32_t m_refreshRate = 0;      // +0x08
    vfs::FileManager* m_files = nullptr; // OpenMA
    std::string m_language = "English";  // OpenMA
};

} // namespace ma::engine
