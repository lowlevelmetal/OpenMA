#pragma once

// The engine's path rules (mgCore, MA 0x28380-0x29050). Every file the game
// opens goes through Path::MakeAbsolute, and the result's CRC-32 (lower-cased)
// is the key the packages are searched by, so these must match the original
// character for character: docs/parity/files.md.

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ma::vfs {

namespace path {

// MA 0x000283b0 Path::FixSlashes: every '/' becomes '\'.
std::string fixSlashes(std::string_view path);

// A letter followed by ':' (the engine's test for a drive path, "D:\...").
bool hasDrive(std::string_view path);

// MA 0x000285f0 Path::Split, which the C runtime's _splitpath and _makepath
// do for it: `dir` is the drive and folders ("D:\Movie\", "..\x\", "" when
// there are none), `file` the name and extension. Each part the runtime keeps
// is cut to 255 characters. std::nullopt for an empty path (the original
// returns false and leaves its outputs as they were).
struct Split {
    std::string dir;
    std::string file;
};
std::optional<Split> split(std::string_view path);

// MA 0x000283e0 Path::GetParentDir: the folder above `dir` with its trailing
// '\' ("\a\b\" -> "\a\"), "\" for an empty one, "" for "\".
std::string parentDir(std::string_view dir);

// MA 0x00028720 Path::MakeAbsolute with `cwd` as the current directory.
// Rooted ("\x") and drive ("D:x") paths are kept; one leading "..\" or ".\"
// of the folder part is resolved against `cwd`; nothing else is (an inner
// "a\..\b" stays as written, and so hashes as written). An empty path gives
// `cwd` (OpenMA: the original reads uninitialised memory there).
std::string makeAbsolute(std::string_view path, std::string_view cwd);

} // namespace path

// The engine's current directory (the global at MA 0x0033d9a8, "\" at start,
// always ending in '\') and its push/pop stack.
class CurrentDirectory {
public:
    // MA 0x00028380 Path::GetCurrentDir
    const std::string& get() const { return m_dir; }

    // MA 0x00028460 Path::SetCurrentDir: a rooted or drive path replaces the
    // directory, "..\x" goes up one level first, ".\x" and other relative
    // paths are appended; a '\' is added when missing.
    void set(std::string_view dir);

    // MA 0x00028f70 Path::PushDir: saves the directory, then sets `dir` when
    // it is not empty.
    void push(std::string_view dir);

    // MA 0x00028e00 Path::PopDir: restores the last saved directory; false
    // when nothing was saved.
    bool pop();

    std::size_t depth() const { return m_stack.size(); }

    // MA 0x00028720 Path::MakeAbsolute against this directory.
    std::string makeAbsolute(std::string_view path) const { return path::makeAbsolute(path, m_dir); }

private:
    std::string m_dir = "\\";
    std::vector<std::string> m_stack;
};

} // namespace ma::vfs
