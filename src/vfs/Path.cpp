#include "vfs/Path.h"

#include <algorithm>

namespace ma::vfs {
namespace path {
namespace {

// The C runtime's limit for each part _splitpath returns (_MAX_DIR,
// _MAX_FNAME and _MAX_EXT are 256 with the terminator).
constexpr std::size_t kMaxPart = 255;

bool isLetter(char c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

std::string_view cut(std::string_view s) {
    return s.substr(0, std::min(s.size(), kMaxPart));
}

} // namespace

std::string fixSlashes(std::string_view path) {
    std::string out(path);
    std::ranges::replace(out, '/', '\\');
    return out;
}

bool hasDrive(std::string_view path) {
    return path.size() >= 2 && isLetter(path[0]) && path[1] == ':';
}

std::optional<Split> split(std::string_view input) {
    if (input.empty())
        return std::nullopt;
    const std::string fixed = fixSlashes(input);
    std::string_view rest = fixed;

    // _splitpath: a drive is any character followed by ':'.
    std::string_view drive;
    if (rest.size() >= 2 && rest[1] == ':') {
        drive = rest.substr(0, 2);
        rest.remove_prefix(2);
    }
    // The folders run up to the last separator; the extension starts at the
    // last '.' when that lies in the name.
    const std::size_t lastSlash = rest.find_last_of("/\\");
    const std::size_t nameStart = lastSlash == std::string_view::npos ? 0 : lastSlash + 1;
    const std::string_view dir = rest.substr(0, nameStart);
    const std::string_view name = rest.substr(nameStart);
    const std::size_t dot = name.rfind('.');
    const std::string_view fname = dot == std::string_view::npos ? name : name.substr(0, dot);
    const std::string_view ext = dot == std::string_view::npos ? std::string_view() : name.substr(dot);

    // _makepath(drive, dir) and _makepath(name, ext).
    Split out;
    if (!drive.empty()) {
        out.dir += drive[0];
        out.dir += ':';
    }
    const std::string_view d = cut(dir);
    out.dir += d;
    if (!d.empty() && d.back() != '/' && d.back() != '\\')
        out.dir += '\\';
    out.file = cut(fname);
    const std::string_view e = cut(ext);
    if (!e.empty() && e.front() != '.')
        out.file += '.';
    out.file += e;
    return out;
}

std::string parentDir(std::string_view dir) {
    if (dir.empty())
        return "\\";
    std::string out(dir);
    if (out.back() == '\\')
        out.pop_back();
    if (const auto pos = out.rfind('\\'); pos != std::string::npos)
        out.resize(pos + 1);
    return out;
}

std::string makeAbsolute(std::string_view input, std::string_view cwd) {
    const auto parts = split(input);
    if (!parts)
        return std::string(cwd);
    std::string dir = parts->dir;
    const std::string& file = parts->file;

    // Rooted or on a drive: kept as it is.
    if ((!dir.empty() && dir[0] == '\\') || hasDrive(dir))
        return dir + file;
    // One level up from the current directory. Without one, the ".." is
    // dropped and the rest is taken as rooted.
    if (dir.starts_with("..\\")) {
        if (!cwd.empty())
            return parentDir(cwd) + dir.substr(3) + file;
        return dir.substr(2) + file;
    }
    if (dir.starts_with(".\\"))
        dir.erase(0, 2);
    if (!dir.empty()) {
        // With no current directory the folders are dropped (as the original does).
        if (!cwd.empty())
            return std::string(cwd) + dir + file;
        return "\\" + file;
    }
    if (!cwd.empty())
        return std::string(cwd) + file;
    return "\\" + file;
}

} // namespace path

void CurrentDirectory::set(std::string_view dir) {
    const std::string fixed = path::fixSlashes(dir);
    const bool rooted = !fixed.empty() && fixed[0] == '\\';
    if (rooted || path::hasDrive(fixed)) {
        m_dir = fixed;
    } else if (fixed.starts_with("..\\")) {
        m_dir = path::parentDir(m_dir) + fixed.substr(3);
    } else if (fixed.starts_with(".\\") && !m_dir.empty()) {
        m_dir += fixed.substr(2);
    } else {
        m_dir += fixed;
    }
    // OpenMA: an empty directory gets its '\' too (the original tests the
    // byte in front of its buffer there).
    if (m_dir.empty() || m_dir.back() != '\\')
        m_dir += '\\';
}

void CurrentDirectory::push(std::string_view dir) {
    std::string saved = m_dir;
    if (!dir.empty())
        set(dir);
    m_stack.push_back(std::move(saved));
}

bool CurrentDirectory::pop() {
    if (m_stack.empty())
        return false;
    set(m_stack.back());
    m_stack.pop_back();
    return true;
}

} // namespace ma::vfs
