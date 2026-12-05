#include "core/CmdLine.h"

#include <cstdio>

namespace ma {

namespace {

constexpr std::size_t kMaxName = 32;

// _strnicmp (MA 0x001d100d) in the "C" locale, or strncmp (0x001d2260), over
// at most n characters; equal when both strings end together earlier.
bool prefixEquals(std::string_view token, std::string_view name, bool caseSensitive) {
    const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; };
    for (std::size_t i = 0; i < name.size(); ++i) {
        const char a = i < token.size() ? token[i] : '\0';
        const char b = name[i];
        if (caseSensitive ? a != b : lower(a) != lower(b))
            return false;
        if (a == '\0')
            return true;
    }
    return true;
}

// The option name: the pattern's text before the first '%', ':' or space.
// Nothing when it is longer than 32 characters.
std::optional<std::string_view> optionName(std::string_view fmt) {
    std::size_t n = 0;
    while (n < fmt.size() && fmt[n] != '%' && fmt[n] != ':' && fmt[n] != ' ') {
        ++n;
        if (n > kMaxName)
            return std::nullopt;
    }
    return fmt.substr(0, n);
}

// The command string as the original sees it: up to its first NUL.
std::string_view commandView(const std::string& cmd) {
    return std::string_view(cmd.c_str());
}

} // namespace

std::string CmdLine::join(std::span<const char* const> args) {
    std::string out;
    for (const char* arg : args) {
        if (!arg)
            continue;
        const std::string_view a(arg);
        if (!out.empty())
            out += ' ';
        if (a.find(' ') != std::string_view::npos) {
            out += '"';
            out += a;
            out += '"';
        } else {
            out += a;
        }
    }
    return out;
}

void CmdLine::setString(std::string cmd) {
    m_cmd = std::move(cmd);
    m_lastFmt = nullptr;
    m_lastPos = 0;
}

// MA 0x0001f490 CmdLine::NextToken
std::size_t CmdLine::nextToken(std::string_view from, std::string* token) {
    token->clear();
    const bool quoted = !from.empty() && from[0] == '"';
    std::size_t i = quoted ? 1 : 0;
    std::size_t used = i;
    while (i < from.size() && from[i] != '\0') {
        const char c = from[i];
        ++used;
        if (quoted ? c == '"' : c == ' ')
            break;
        token->push_back(c);
        ++i;
    }
    return used;
}

// MA 0x0001f4f0 CmdLine::Get
int CmdLine::get(bool resume, bool caseSensitive, const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    const int r = vget(resume, caseSensitive, fmt, args);
    va_end(args);
    return r;
}

int CmdLine::vget(bool resume, bool caseSensitive, const char* fmt, std::va_list args) {
    if (!fmt || *fmt == '\0')
        return 0;
    const std::string_view cmd = commandView(m_cmd);
    std::size_t pos = 0;
    if (resume && fmt == m_lastFmt) {
        pos = m_lastPos;
    } else {
        m_lastPos = 0;
    }
    m_lastFmt = fmt;
    const std::optional<std::string_view> name = optionName(fmt);
    if (!name)
        return 0;
    const char* rest = fmt + name->size();
    std::string token;
    while (pos < cmd.size()) {
        pos += nextToken(cmd.substr(pos), &token);
        m_lastPos = pos;
        if (token.empty() || (token[0] != '-' && token[0] != '/'))
            continue;
        if (!prefixEquals(std::string_view(token).substr(1), *name, caseSensitive))
            continue;
        if (*rest == '\0')
            return 1;
        const std::string remainder = token.substr(1 + name->size());
        return std::vsscanf(remainder.c_str(), rest, args) + 1;
    }
    return 0;
}

std::optional<std::string> CmdLine::find(std::string_view name, bool caseSensitive) const {
    if (name.empty() || name.size() > kMaxName)
        return std::nullopt;
    const std::string_view cmd = commandView(m_cmd);
    std::size_t pos = 0;
    std::string token;
    while (pos < cmd.size()) {
        pos += nextToken(cmd.substr(pos), &token);
        if (token.empty() || (token[0] != '-' && token[0] != '/'))
            continue;
        if (prefixEquals(std::string_view(token).substr(1), name, caseSensitive))
            return token.substr(1 + name.size());
    }
    return std::nullopt;
}

} // namespace ma
