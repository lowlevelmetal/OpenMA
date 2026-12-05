#pragma once

// The engine's command line (MA 0x0001f440-0x0001f650, local/re/maps/boot.md
// section 5). The original reads the "cmd" string of the launch-data store
// (a debugger's command line, or what a relaunch carried); OpenMA fills it
// from the process's own arguments (CmdLine::join).
//
// Options are tokens starting with '-' or '/', separated by spaces (a token
// that starts with a double quote runs to the next double quote instead).
// CmdLine::get takes a scanf-style pattern whose text before the first '%',
// ':' or space is the option name: get(false, false, "timelimit:%f", &t)
// finds "-timelimit:90" and scans ":90" with ":%f".

#include <cstdarg>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace ma {

class CmdLine {
public:
    CmdLine() = default;
    explicit CmdLine(std::string cmd) : m_cmd(std::move(cmd)) {}

    // OpenMA: the command string from argv[first..]: the arguments joined by
    // single spaces, one holding a space wrapped in double quotes.
    static std::string join(std::span<const char* const> args);

    void setString(std::string cmd);
    const std::string& string() const { return m_cmd; }

    // MA 0x0001f4f0 CmdLine::Get(fmt, resume, caseSensitive, ...): scans the
    // tokens for the first option whose text after the '-' or '/' starts with
    // the name (compared over the name's length, case-insensitively unless
    // caseSensitive). Returns 0 when none matches (or the name is longer than
    // 32 characters); 1 for a match when the pattern has nothing after the
    // name; otherwise 1 + sscanf(rest of the token, rest of the pattern, ...)
    // (so 0 when sscanf returns EOF). With resume and the same pattern pointer
    // as the previous call, the search continues after the previous match.
    // The original's parameter order is (fmt, resume, caseSensitive, ...);
    // C++ needs the pattern last before the variadic arguments.
    int get(bool resume, bool caseSensitive, const char* fmt, ...);
    int vget(bool resume, bool caseSensitive, const char* fmt, std::va_list args);

    // OpenMA: the text after the name in the first matching option ("" for a
    // bare flag), or nothing; the same matching rules as get().
    std::optional<std::string> find(std::string_view name, bool caseSensitive = false) const;

    // MA 0x0001f490 CmdLine::NextToken: copies the token at `from` into
    // `token` and returns how many characters it used up (the opening quote
    // and the closing space or quote included).
    static std::size_t nextToken(std::string_view from, std::string* token);

private:
    std::string m_cmd;
    const char* m_lastFmt = nullptr; // 0x36473c
    std::size_t m_lastPos = 0;       // 0x364738, an offset into m_cmd
};

} // namespace ma
