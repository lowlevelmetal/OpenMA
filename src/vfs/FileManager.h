#pragma once

// The engine's file manager (mgCore\FileManager, MA 0x0001f650-0x00021160):
// the packages (.mgf archives) mounted for the game, and the lookup every
// file open goes through. Ported rules (docs/parity/files.md):
//   * a file is found only by the CRC-32 of its lower-cased absolute path
//     (Path::MakeAbsolute), never by comparing names;
//   * when two packages hold the same hash, the later one replaces the
//     earlier only if its mtime is strictly newer;
//   * drive paths ("D:\...") are never looked up in the packages, and a
//     relative path the packages lack is not found (no fallback to the disc).
//
// What the original got from the Xbox (XAPI and the kernel: the DVD drive
// D:, the cache and save drives) is OpenMA's drive table: D: is the game
// source, other letters are mapped by the app.

#include "vfs/FileSystem.h"
#include "vfs/Path.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace ma::vfs {

class MgfArchive;

class FileManager {
public:
    // A file the packages hold: the original's 28-byte record.
    struct Record {
        std::uint32_t package = 0; // index into packages() (the original keeps the archive's stream)
        std::uint32_t mtime = 0;   // Unix seconds
        std::uint32_t crc = 0;     // content CRC-32 (engine form)
        std::uint32_t hash = 0;    // CRC-32 of the lower-cased absolute path
        std::uint32_t size = 0;
        std::uint32_t offset = 0; // in the package
        std::string path;         // OpenMA: the stored path, only with setKeepPaths(true)
    };
    // A mounted package.
    struct Package {
        std::string name; // the path it was mounted by, slashes fixed ("D:\Movies.mgf")
        std::shared_ptr<const MgfArchive> archive;
    };

    // MA 0x000267a0 FileManager::Create, 0x00021040 FileManager::FileManager
    // and 0x000204a0 FileManager::InitPools(false, "\"): packages enabled, the
    // current directory "\" pushed.
    FileManager();
    ~FileManager();
    FileManager(const FileManager&) = delete;
    FileManager& operator=(const FileManager&) = delete;

    // --- OpenMA: the drives (what XAPI and the Xbox kernel served) ---------
    // A read-only drive: D: is the game source's root.
    void mapDrive(char letter, std::shared_ptr<const FileSystem> fs);
    // A drive backed by a host folder, readable and writable (later the
    // save, title and cache drives U:, T:, Z:). The folder must exist.
    void mapHostDrive(char letter, std::filesystem::path folder);
    void unmapDrive(char letter);

    // Opens a file on a drive for reading ("D:\Common.mgf"); nullptr when
    // the path has no mapped drive or the file is missing.
    std::shared_ptr<RandomAccessFile> openDriveFile(std::string_view path) const;
    // A file or folder on a drive (the original's FindFirstFile).
    std::optional<EntryInfo> statDriveFile(std::string_view path) const;
    // The host path to write a drive file to, on a host drive whose folders
    // exist (names matched without regard to case); std::nullopt otherwise.
    std::optional<std::filesystem::path> hostPathForWrite(std::string_view path) const;

    // --- The original's API ------------------------------------------------
    // MA 0x00020f10 FileManager::AddPackage: opens `path` raw (no package
    // lookup, MA 0x00025f00 StreamIO::Open flags 0x11) and registers every
    // file of the archive (MA 0x00020970 FileManager::LoadMgfDirectory).
    // OpenMA: a packed .mgf is read as the archive it holds (the original
    // mounted its inflated copy on the cache drive, see FileCache).
    bool addPackage(std::string_view path, std::string* error = nullptr);

    // OpenMA: forgets every package and file, for OpenMA's relaunch between
    // levels (the original rebooted the console instead and never unmounted;
    // MA 0x000205e0 FileManager::RemoveAllPackages runs only at shutdown).
    void unmountAll();

    // MA 0x00020190 FileManager::FindFile: the record whose hash is the
    // lower-cased CRC-32 of `absolutePath` as given (callers pass
    // Path::MakeAbsolute's result), or nullptr.
    const Record* findFile(std::string_view absolutePath) const;
    // MA 0x0001fa00 FileManager::FindFileByHash
    const Record* findFileByHash(std::uint32_t hash) const;
    Record* findFileByHash(std::uint32_t hash);

    // MA 0x0001f680 FileManager::ArePackagesEnabled
    bool packagesEnabled() const { return m_packagesEnabled; }
    // MA 0x0001f900 FileManager::SetPackagesEnabled: disabling pushes the
    // root directory as the current one (so relative paths name the drive's
    // root while the packages are off); enabling pops it.
    void setPackagesEnabled(bool enabled);

    // MA 0x00024920 File::Exists: with the packages on, a path without a
    // drive is looked up there; anything else asks the drive.
    bool exists(std::string_view path) const;
    // MA 0x00024320 File::GetTime: the record's mtime while the packages are
    // on (also for drive paths, which then give 0), else the drive file's
    // last write time; 0 when not found.
    std::uint32_t getTime(std::string_view path) const;

    // The engine's current directory (MA 0x0033d9a8 and its stack).
    CurrentDirectory& currentDirectory() { return m_cwd; }
    const CurrentDirectory& currentDirectory() const { return m_cwd; }

    const std::vector<Package>& packages() const { return m_packages; }
    std::size_t fileCount() const { return m_records.size(); }
    // The records in registration order.
    const std::vector<Record>& records() const { return m_records; }
    // FileManager+0x114: the sum of the packages' sharedCount.
    std::uint32_t sharedCount() const { return m_sharedCount; }

    // A record's content.
    std::shared_ptr<RandomAccessFile> openRecord(const Record& record) const;

    // OpenMA, for tools: also read each package's directory tree and keep
    // the records' paths (like the original's directory-tree mode,
    // InitPools(true, ...), which retail never turns on). Off by default.
    void setKeepPaths(bool keep) { m_keepPaths = keep; }
    bool keepPaths() const { return m_keepPaths; }

private:
    struct HostDrive {
        std::filesystem::path folder;
    };
    struct Drive {
        std::shared_ptr<const FileSystem> fs;
        std::optional<HostDrive> host;
    };
    const Drive* driveFor(std::string_view path, std::string_view* rest) const;

    std::array<Drive, 26> m_drives;
    CurrentDirectory m_cwd;
    std::string m_rootDir; // FileManager+6: the current directory at construction
    bool m_packagesEnabled = true;
    bool m_keepPaths = false;
    std::uint32_t m_sharedCount = 0;
    std::vector<Package> m_packages;
    std::vector<Record> m_records;
    std::unordered_map<std::uint32_t, std::size_t> m_byHash;
};

} // namespace ma::vfs
