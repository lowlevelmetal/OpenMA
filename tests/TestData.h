// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#pragma once

#include "vfs/GameSource.h"
#include "vfs/Vfs.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ma::vfs {
class MgfArchive;
}

namespace ma::test {

// The retail disc from $OPENMA_GAME_DATA (the disc image, or a folder holding
// the disc's files), its root mounted, or nullptr when the variable is unset
// or names no usable source (logged once). Checked (vfs::checkGameSource)
// and mounted once, and shared by the executable's tests.
const vfs::Vfs* gameData();

// The source gameData() mounted (its kind, path and identity), or nullptr.
const vfs::GameSource* gameSource();

// An archive of the retail disc by name ("Common.mgf", "text.mgf"), opened
// once with its directory tree, or nullptr without game data.
std::shared_ptr<const vfs::MgfArchive> gameArchive(std::string_view name);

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

// --- Synthetic game data, made by the tests (docs/formats/) ---------------

std::vector<std::byte> bytesOf(std::string_view text);
void writeFile(const std::filesystem::path& path, std::span<const std::byte> data);

// A file of a synthetic archive: the path as the archive stores it
// ("\Text\English\Credits.mgText").
struct MgfFile {
    std::string path;
    std::vector<std::byte> data;
    std::uint32_t mtime = 0x3D6DD9DC;
};
// A plain "mgf " archive of `files` with its directory tree. Files with the
// same content share one copy (counted in sharedCount), as the disc's do.
std::vector<std::byte> makeMgfArchive(const std::vector<MgfFile>& files, std::uint32_t dataAlign = 16);

// Makes one zlib stream (RFC 1950) of a block.
using ZlibCompressor = std::function<std::vector<std::byte>(std::span<const std::byte>)>;
// A zlib stream of stored (uncompressed) deflate blocks.
std::vector<std::byte> zlibStored(std::span<const std::byte> data);
// The packed form of `archive`: blocks of `blockSize` bytes, each its own
// zlib stream (stored blocks unless `compress` is given), padded to 0x800.
std::vector<std::byte> makePackedMgf(std::span<const std::byte> archive, std::uint32_t blockSize = 0x20000,
                                     const ZlibCompressor& compress = {});

// The image header of an Xbox executable whose certificate names the title,
// with one section (".data", kXbeDataSize zero bytes at kXbeDataAddress, the
// file's from kXbeDataOffset).
inline constexpr std::uint32_t kXbeDataAddress = 0x00011000;
inline constexpr std::uint32_t kXbeDataOffset = 0x800;
inline constexpr std::uint32_t kXbeDataSize = 0x100;
std::vector<std::byte> makeXbe(std::uint32_t titleId, std::string_view titleName);

// A file of a synthetic disc: a '/'-separated path from the disc's root.
struct DiscFile {
    std::string path;
    std::vector<std::byte> data;
};
// An XDVDFS image (game partition only, at byte 0) holding `files`: each
// folder's table a balanced search tree ordered without regard to case, as
// the disc's are.
std::vector<std::byte> makeXdvdfsImage(const std::vector<DiscFile>& files);
// The files a source needs to be taken for MechAssault's disc: default.xbe,
// Common.mgf (packed), text.mgf, movies.mgf and Audio/SFX.d1Bank. text.mgf
// holds \Text\English\Credits.mgText, Common.mgf \Missions\campaign.ini.
std::vector<DiscFile> minimalDiscFiles();
// minimalDiscFiles() written to a folder.
void writeMinimalDisc(const std::filesystem::path& dir);

} // namespace ma::test

// Skips the current test when retail game data is not available.
#define MA_REQUIRE_GAME_DATA()                                                                               \
    do {                                                                                                     \
        if (!::ma::test::gameData())                                                                         \
            GTEST_SKIP() << "set OPENMA_GAME_DATA to a MechAssault disc image or a folder of its files";     \
    } while (0)
