// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#pragma once

#include <filesystem>
#include <string_view>

namespace ma::test {

// Where the retail game data is: $OPENMA_GAME_DATA, the disc image (a
// regular file) or a folder holding the disc's files (default.xbe,
// Common.mgf, ...). Read once per test executable.
struct GameDataLocation {
    std::filesystem::path path;
    bool isImage = false; // a disc image file rather than a folder
};

// The location from $OPENMA_GAME_DATA, or nullptr when it is unset or names
// nothing usable (logged once).
//
// TODO(vfs): once the vfs module can open disc images and mount the game
// source, give tests the mounted file system as OpenMM2's TestData did
// (`const vfs::Vfs* gameData()`, the source mounted once and shared by the
// executable's tests), keeping MA_REQUIRE_GAME_DATA's meaning.
const GameDataLocation* gameData();

// A folder of the running test's own under the system's temporary folder:
// "openma_<tag>_<suite>_<test>_<process id>", as ctest runs the tests side
// by side (and another build's run may be going at the same time). Made
// empty, and removed with all it holds when the object goes, so a failed
// ASSERT's early return leaves nothing behind.
class TempDir {
public:
    explicit TempDir(std::string_view tag);
    ~TempDir();
    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;

    const std::filesystem::path& path() const { return m_path; }

private:
    std::filesystem::path m_path;
};

} // namespace ma::test

// Skips the current test when retail game data is not available.
#define MA_REQUIRE_GAME_DATA()                                                                               \
    do {                                                                                                     \
        if (!::ma::test::gameData())                                                                         \
            GTEST_SKIP() << "set OPENMA_GAME_DATA to a MechAssault disc image or a folder of its files";     \
    } while (0)
