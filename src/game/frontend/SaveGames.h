#pragma once

// The Xbox's save games and utility drive as the front end uses them
// (OpenMA, class O: XAPI is replaced, CLAUDE.md). The original keeps each
// profile in a save game on U: (XCreateSaveGame("U:\", name), a folder
// holding MASave.sav), enumerates them with XFindFirstSaveGame /
// XFindNextSaveGame, deletes them with XDeleteSaveGame and asks
// GetDiskFreeSpaceExA("U:\") for room; across its relaunches it keeps the
// profile names and a profile on the utility drive Z: (files map 8.3).
//
// Save games: a folder of the user's (setFolder; the app gives it one under
// the user data) holding one folder per save, named after the save's name
// hash, with SaveMeta.xbx (UTF-16 "Name=<name>\r\n", as the dashboard's) and
// the game's files. Without a folder (tests, or before the app sets it) the
// saves live in memory. Saves are listed in the order they were made; the
// saves found in the folder come first, by folder name (the Xbox lists
// them in the drive's directory order).
//
// The utility drive's files live in memory for the process (OpenMA's
// relaunch is in-process, files map 11).

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ma::game {

namespace savegames {

// The save drive (0x002f0a5c "U:\").
inline constexpr std::string_view kSaveRoot = "U:\\";

// XCreateSaveGame(root, name, disposition): with `openAlways` (4,
// OPEN_ALWAYS) the save is made when missing; without (3, OPEN_EXISTING) it
// must exist. False for an empty name or a failure.
bool create(std::u16string_view name, bool openAlways);
// Whether a save of that name exists.
bool exists(std::u16string_view name);
// XDeleteSaveGame(root, name).
bool remove(std::u16string_view name);
// XFindFirstSaveGame / XFindNextSaveGame: the saves' names in order.
std::vector<std::u16string> list();
// CreateFileA/ReadFile of a file in the save (the whole file).
std::optional<std::vector<std::byte>> readFile(std::u16string_view name, std::string_view file);
// CreateFileA(CREATE_ALWAYS)/WriteFile of a file in the save.
bool writeFile(std::u16string_view name, std::string_view file, std::span<const std::byte> data);
// GetDiskFreeSpaceExA("U:\"): the free bytes; nothing when the drive does
// not answer (memory saves: no answer).
std::optional<std::uint64_t> freeBytes();

// The host folder of the saves (none: memory). Setting it reads the saves
// it holds; the memory saves are dropped.
void setFolder(std::optional<std::filesystem::path> folder);
// Every save forgotten, no folder (tests).
void reset();

} // namespace savegames

namespace utilitydrive {

// StreamIO::Open(path, flags) on Z: for writing (CREATE_ALWAYS) and the
// writes; the file replaced.
void writeFile(std::string_view path, std::span<const std::byte> data);
// StreamIO::Open(path, 1): the file's bytes, nothing when missing.
std::optional<std::vector<std::byte>> readFile(std::string_view path);
// Every file forgotten (tests).
void reset();

} // namespace utilitydrive

} // namespace ma::game
