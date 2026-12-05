#include "fmt/IniFile.h"

#include "core/Crc32.h"
#include "core/StringUtil.h"

#include <cstring>

namespace ma::fmt {
namespace {

constexpr std::size_t kNpos = static_cast<std::size_t>(-1);

bool isBlank(char c) {
    return c == ' ' || c == '\t';
}

// MA 0x1fe430 IniFile::ParseBool
bool parseBool(std::string_view s) {
    if (str::istartsWith(s, "true") || str::istartsWith(s, "yes"))
        return true;
    return !s.empty() && s[0] >= '0' && s[0] <= '9' && s[0] != '0';
}

} // namespace

IniFile::IniFile() {
    parse(std::string_view{});
}

// MA 0x1fe330 IniFile::HashKey
std::uint32_t IniFile::hashKey(std::string_view text) {
    // The original hashes a NUL-terminated copy (lower-cased with _strlwr).
    return crc32::hashStringNoCase(text.substr(0, text.find('\0')));
}

void IniFile::parse(std::string_view text) {
    parse(std::as_bytes(std::span(text.data(), text.size())));
}

// MA 0x1ff000 IniFile::Parse, with MA 0x1fe390 IniFile::SplitLine. The work is
// done in place on a copy of the file, as the original does on its buffer:
// line ends, the ends of keys and values and the start of comments become
// NULs, and the records point into the buffer.
void IniFile::parse(std::span<const std::byte> data) {
    m_buffer.resize(data.size());
    if (!data.empty())
        std::memcpy(m_buffer.data(), data.data(), data.size());
    m_lines.clear();
    m_sections.clear();
    std::vector<char>& buf = m_buffer;
    const std::size_t size = buf.size();

    // C-string helpers over the buffer. Every line handled below has had its
    // CR replaced by a NUL, so the scans stay inside the buffer.
    auto findChar = [&](std::size_t at, char c) {
        for (; buf[at] != '\0'; ++at)
            if (buf[at] == c)
                return at;
        return kNpos;
    };
    auto skipBlanks = [&](std::size_t at) {
        while (isBlank(buf[at]))
            ++at;
        return at;
    };
    auto endOf = [&](std::size_t at) {
        while (buf[at] != '\0')
            ++at;
        return at;
    };

    std::size_t lineStart = 0;
    for (std::size_t i = 0; i < size;) {
        if (buf[i] != '\r') {
            ++i;
            continue;
        }
        buf[i] = '\0';
        Record rec;

        // The comment: the first ';' outside double quotes.
        std::size_t comment = kNpos;
        bool inQuote = false;
        for (std::size_t p = lineStart; buf[p] != '\0'; ++p) {
            if (!inQuote && buf[p] == ';') {
                comment = p;
                break;
            }
            // (Before the very first byte the original reads outside its
            // buffer; that byte is taken as not a backslash.)
            if (buf[p] == '"' && !(p > 0 && buf[p - 1] == '\\'))
                inQuote = !inQuote;
        }

        // The key (or section header) starts at the first non-blank character
        // when an '=' follows it; without one the line is a section header if
        // that character is its first '[', and keyless otherwise. (A missing
        // pointer counts as below every real one, as in the original's
        // pointer comparisons.)
        const std::size_t lead = skipBlanks(lineStart);
        const std::size_t eq = findChar(lineStart, '=');
        const std::size_t bracket = findChar(lineStart, '[');
        std::size_t text = lead;
        if (eq == kNpos || eq <= lead)
            text = lead == bracket ? bracket : kNpos;

        if (comment == kNpos || text == kNpos || text < comment) {
            // The value is everything after the first '=', or the whole line.
            rec.value = static_cast<std::int32_t>(eq != kNpos ? eq + 1 : lineStart);
            rec.text = text == kNpos ? kNone : static_cast<std::int32_t>(text);

            // MA 0x1fe390 IniFile::SplitLine: ends the key at its last
            // non-blank character before '=', or a section header after its
            // ']', and hashes it.
            if (rec.text != kNone) {
                std::size_t t = static_cast<std::size_t>(rec.text);
                bool keep = true;
                if (buf[t] == '[') {
                    const std::size_t close = findChar(t, ']');
                    if (close == kNpos)
                        keep = false; // asserts "IniFile Section header must end with ']'"
                    else
                        buf[close + 1] = '\0';
                } else {
                    const std::size_t keyEq = findChar(t, '=');
                    if (keyEq == kNpos) {
                        keep = false;
                    } else {
                        std::size_t p = keyEq;
                        do {
                            --p;
                        } while (isBlank(buf[p]));
                        buf[p + 1] = '\0';
                    }
                }
                if (keep) {
                    t = skipBlanks(t);
                    rec.text = static_cast<std::int32_t>(t);
                    rec.hash = hashKey(std::string_view(&buf[t], endOf(t) - t));
                } else {
                    // OpenMA: the original clears the record and then crashes
                    // on it (strspn on a null pointer); the line is kept
                    // without a key or value instead.
                    rec.text = kNone;
                    rec.value = kNone;
                }
            }
            if (comment != kNpos) {
                buf[comment] = '\0';
                rec.comment = static_cast<std::int32_t>(comment + 1);
            }
            // The value loses its trailing blanks (leading ones stay).
            if (rec.value != kNone && buf[static_cast<std::size_t>(rec.value)] != '\0') {
                std::size_t end = endOf(static_cast<std::size_t>(rec.value));
                while (end > 0 && isBlank(buf[end - 1]))
                    --end;
                buf[end] = '\0';
            }
        } else {
            // The line starts with a comment: no key and no value.
            if (comment != kNpos) {
                buf[comment] = '\0';
                rec.comment = static_cast<std::int32_t>(comment + 1);
            }
        }

        const std::size_t index = m_lines.size();
        const bool isSection = rec.text != kNone && buf[static_cast<std::size_t>(rec.text)] == '[';
        if (isSection)
            rec.headerLine = static_cast<std::uint32_t>(index);
        m_lines.push_back(rec);
        if (isSection)
            m_sections.push_back(index);

        // The byte after the CR (normally the LF) is skipped.
        i += 2;
        lineStart = i;
    }
    // Whatever follows the last CR is never read. The list ends with the
    // "__EndOfFile__" sentinel, a section of its own (with a hash of 0).
    Record sentinel;
    sentinel.text = kEndOfFile;
    sentinel.headerLine = static_cast<std::uint32_t>(m_lines.size());
    m_sections.push_back(m_lines.size());
    m_lines.push_back(sentinel);

    m_curSection = 0;
    m_curLine = 0;
}

std::optional<std::string_view> IniFile::str(std::int32_t offset) const {
    if (offset == kEndOfFile)
        return std::string_view("__EndOfFile__");
    if (offset < 0)
        return std::nullopt;
    const char* s = m_buffer.data() + offset;
    return std::string_view(s, std::strlen(s));
}

bool IniFile::matches(std::size_t line, bool anyKey, std::uint32_t hash) const {
    // The lines' list head has no record (the original would read garbage).
    if (line >= linesHead())
        return false;
    const Record& rec = m_lines[line];
    return (anyKey || rec.hash == hash) && rec.value != kNone;
}

// MA 0x1feb80 IniFile::FindSection
bool IniFile::findSection(std::string_view name) {
    if (name.empty() || name[0] != '[')
        return false;
    const std::uint32_t hash = hashKey(name);
    for (std::size_t s = 0; s < m_sections.size(); ++s) {
        if (m_lines[m_sections[s]].hash == hash) {
            m_curSection = s;
            m_curLine = m_lines[m_sections[s]].headerLine;
            return true;
        }
    }
    m_curSection = 0;
    m_curLine = m_lines[m_sections[0]].headerLine;
    return false;
}

// MA 0x1fe810 IniFile::FindKey
std::optional<std::string_view> IniFile::findKey(std::string_view key) {
    const std::size_t start = nextLine(m_curLine);
    const std::size_t header = headerLineOf(m_curSection);
    const std::size_t nextHeader = headerLineOf(nextSectionIndex(m_curSection));
    const std::uint32_t hash = hashKey(key);

    // From the line after the cursor to the end of the section...
    std::size_t p = start;
    m_curLine = p;
    for (; p != nextHeader; p = nextLine(p)) {
        if (matches(p, false, hash)) {
            m_curLine = p;
            return str(m_lines[p].value);
        }
    }
    // ...then from the section's header back round to where it started.
    p = header;
    m_curLine = p;
    if (p != start) {
        do {
            if (matches(p, false, hash)) {
                m_curLine = p;
                return str(m_lines[p].value);
            }
            p = nextLine(p);
        } while (p != start);
    }
    // Not found: the cursor goes to the section's last line (the original
    // walks it there one line at a time).
    m_curLine = prevLine(nextHeader);
    return std::nullopt;
}

// MA 0x1fe8b0 IniFile::NextKey
std::optional<std::string_view> IniFile::nextKey(const std::optional<std::string_view>& key) {
    const std::size_t nextHeader = headerLineOf(nextSectionIndex(m_curSection));
    const bool anyKey = !key.has_value();
    const std::uint32_t hash = anyKey ? 0 : hashKey(*key);
    std::size_t p = nextLine(m_curLine);
    m_curLine = p;
    for (;;) {
        if (p == nextHeader) {
            m_curLine = prevLine(nextHeader);
            return std::nullopt;
        }
        if (matches(p, anyKey, hash)) {
            m_curLine = p;
            return str(m_lines[p].value);
        }
        p = nextLine(p);
    }
}

// MA 0x1fe9a0
std::optional<std::string_view> IniFile::nextSection() {
    if (m_curSection >= sectionsHead())
        return std::nullopt;
    const std::size_t s = m_curSection + 1;
    if (s >= sectionsHead())
        return std::nullopt;
    m_curSection = s;
    m_curLine = m_lines[m_sections[s]].headerLine;
    return str(m_lines[m_sections[s]].text);
}

// MA 0x1fe9d0
std::optional<std::string_view> IniFile::currentSection() const {
    if (m_curSection >= sectionsHead())
        return std::nullopt;
    return str(m_lines[m_sections[m_curSection]].text);
}

std::optional<std::string_view> IniFile::currentKey() const {
    if (m_curLine >= linesHead())
        return std::nullopt;
    return str(m_lines[m_curLine].text);
}

// MA 0x1fe790 (the value part; the original passes a null value to sscanf
// when the line has none, OpenMA reports no match).
std::optional<std::string_view> IniFile::currentValueIfKey(std::string_view key) const {
    if (m_curLine >= linesHead())
        return std::nullopt;
    const Record& rec = m_lines[m_curLine];
    if (rec.hash != hashKey(key) || rec.value == kNone)
        return std::nullopt;
    return str(rec.value);
}

// MA 0x50a20 IniFile::GetFileVersion
float IniFile::getFileVersion() {
    if (!findSection("[fileinfo]"))
        return 1.0f;
    float version = 0.0f;
    scan("file_version", " %f", &version);
    return version;
}

// MA 0x1fe9f0 IniFile::GetBool
bool IniFile::getBool(std::string_view key, bool& out) {
    std::string word;
    if (scan(key, " %s", &word) == 0)
        return false;
    out = parseBool(word);
    return true;
}

std::vector<IniFile::Line> IniFile::lines() const {
    std::vector<Line> out;
    out.reserve(m_lines.size());
    for (std::size_t i = 0; i + 1 < m_lines.size(); ++i) {
        const Record& rec = m_lines[i];
        Line line;
        line.key = str(rec.text);
        line.value = str(rec.value);
        line.comment = str(rec.comment);
        line.hash = rec.hash;
        line.isSection = line.key && !line.key->empty() && (*line.key)[0] == '[';
        out.push_back(line);
    }
    return out;
}

} // namespace ma::fmt
