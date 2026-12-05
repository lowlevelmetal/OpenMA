#pragma once

// The engine's INI reader (mgCore\IniFile.cpp, MA 0x1fe1e0-0x1ff5d0), used for
// every text asset: .mesh, .mat, .node, .bv, .mgFont, .mgv, .road, .map and the
// game's .ini/.txt files. It is not OpenMA's own settings file (core/Ini.h).
// Format notes: docs/formats/engine-ini.md.
//
// The rules that matter for the data:
// * the file is split on CR only; the byte after each CR (the LF) is skipped,
//   and text after the last CR is never read: a final line without a line
//   end is dropped (12 retail .mat files lose a key this way);
// * ';' outside double quotes starts a comment (\" does not toggle quotes);
// * a line whose first non-blank character is '[' is a section header; its
//   name keeps the brackets ("[mgFont]");
// * otherwise "key = value": the key loses trailing blanks, the value starts
//   right after the first '=' (keeping its leading blanks) and loses trailing
//   ones; a line without '=' (blank and comment lines included) has no key
//   and its text up to any comment as its value, while a comment line with
//   an '=' in the comment has neither;
// * sections and keys are found by the CRC-32 of their lower-cased text
//   (core/Crc32.h), so case-insensitively; keys may repeat.
//
// Lookups move a cursor, as in the original: findSection() puts it on a
// section header, findKey() searches the current section circularly from the
// line after the cursor and leaves the cursor on the hit, nextKey() searches
// forward to the end of the section. A failed findSection() leaves the first
// section current, and later findKey() calls search it.

#include "fmt/Scan.h"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ma::fmt {

class IniFile {
public:
    IniFile();

    // MA 0x1ff000 IniFile::Parse over the whole file. Never fails: malformed
    // lines become records without a key, as in the original.
    void parse(std::span<const std::byte> data);
    void parse(std::string_view text);

    // MA 0x1feb80 IniFile::FindSection. `name` includes the brackets; a name
    // not starting with '[' fails without moving the cursor.
    bool findSection(std::string_view name);

    // MA 0x1fe810 IniFile::FindKey: the key's value in the current section.
    std::optional<std::string_view> findKey(std::string_view key);

    // MA 0x1fe8b0 IniFile::NextKey: the next line with a value after the
    // cursor whose key is `key` (any line with a value when `key` is null),
    // up to the end of the current section. Lines without '=' have the whole
    // line as their value, which is how .map files list their nodes.
    std::optional<std::string_view> nextKey(const std::optional<std::string_view>& key);

    // MA 0x1fe9a0: moves to the next section (the end-of-file sentinel
    // "__EndOfFile__" is the last one) and returns its header text.
    std::optional<std::string_view> nextSection();
    // MA 0x1fe9d0: the current section's header text.
    std::optional<std::string_view> currentSection() const;
    // The cursor line's key text (MA 0x1fe780 gives the record).
    std::optional<std::string_view> currentKey() const;

    // MA 0x1fe930 IniFile::Scan: findKey(), then scanf on its value. 0 when
    // the key is missing; otherwise the scanf result (-1 for an empty value).
    template <class... T>
    int scan(std::string_view key, std::string_view format, T*... targets) {
        const auto value = findKey(key);
        if (!value)
            return 0;
        return fmt::scan(*value, format, targets...);
    }

    // MA 0x1fe790: scanf on the cursor line's value when its key is `key`,
    // without searching.
    template <class... T>
    int scanCurrent(std::string_view key, std::string_view format, T*... targets) {
        const auto value = currentValueIfKey(key);
        if (!value)
            return 0;
        return fmt::scan(*value, format, targets...);
    }

    // MA 0x1fe9f0 IniFile::GetBool: Scan(key, " %s") then MA 0x1fe430: true
    // when the value starts with "true" or "yes" (any case) or with a digit
    // other than '0'. False, and `out` untouched, only when the key is
    // missing. (An empty value scans as -1 and the original then tests an
    // uninitialised buffer; OpenMA tests the empty string, giving false.)
    bool getBool(std::string_view key, bool& out);

    // MA 0x50a20 IniFile::GetFileVersion: [fileinfo] file_version; 1.0
    // without [fileinfo], 0 when the section has no file_version.
    float getFileVersion();

    // Typed conveniences over scan() with the formats the original's callers
    // use; each returns the scan() result.
    int getInt(std::string_view key, int& out) { return scan(key, "%d", &out); }
    int getHex(std::string_view key, unsigned& out) { return scan(key, "%x", &out); }
    int getFloat(std::string_view key, float& out) { return scan(key, " %f", &out); }
    int getString(std::string_view key, std::string& out) { return scan(key, "%s", &out); }
    int getQuoted(std::string_view key, std::string& out) { return scan(key, " \"%[^\"]", &out); }
    int getVector3(std::string_view key, float (&out)[3]) {
        return scan(key, " %f, %f, %f", &out[0], &out[1], &out[2]);
    }

    // MA 0x1fe330 IniFile::HashKey: the engine CRC-32 of the lower-cased text.
    static std::uint32_t hashKey(std::string_view text);

    // OpenMA: the parsed lines, for tools and tests.
    struct Line {
        std::optional<std::string_view> key; // or a section header, brackets included
        std::optional<std::string_view> value;
        std::optional<std::string_view> comment;
        std::uint32_t hash = 0;
        bool isSection = false;
    };
    std::vector<Line> lines() const;
    std::size_t sectionCount() const { return m_sections.size() - 1; } // without the sentinel
    // OpenMA: the number of records (lines and the sentinel), which bounds
    // what a well-formed file can list (readers check counts against it).
    std::size_t lineCount() const { return m_lines.size(); }

private:
    static constexpr std::int32_t kNone = -1;
    static constexpr std::int32_t kEndOfFile = -2; // the sentinel's "__EndOfFile__"

    // One line (IniFile record, 0x14 bytes): offsets into m_buffer.
    struct Record {
        std::uint32_t headerLine = 0; // for section records: their own line
        std::int32_t text = kNone;
        std::int32_t value = kNone;
        std::int32_t comment = kNone;
        std::uint32_t hash = 0;
    };

    std::optional<std::string_view> str(std::int32_t offset) const;
    std::optional<std::string_view> currentValueIfKey(std::string_view key) const;

    // The original keeps the lines and the section headers in two circular
    // std::lists; positions here are indices, and the list head (where the
    // list wraps) is the index one past the last element.
    std::size_t linesHead() const { return m_lines.size(); }
    std::size_t sectionsHead() const { return m_sections.size(); }
    std::size_t nextLine(std::size_t i) const { return i >= linesHead() ? 0 : i + 1; }
    std::size_t prevLine(std::size_t i) const { return i == 0 ? linesHead() : i - 1; }
    std::size_t nextSectionIndex(std::size_t s) const { return s >= sectionsHead() ? 0 : s + 1; }
    // The header line of section `s` (record[0]); the sections' list head has
    // none in the original (it reads garbage there): the lines' head stands in.
    std::size_t headerLineOf(std::size_t s) const {
        return s >= sectionsHead() ? linesHead() : m_lines[m_sections[s]].headerLine;
    }
    bool matches(std::size_t line, bool anyKey, std::uint32_t hash) const;

    std::vector<char> m_buffer;
    std::vector<Record> m_lines;
    std::vector<std::size_t> m_sections; // line index of each section header, then the sentinel's
    std::size_t m_curSection = 0;        // IniFile+0x1c
    std::size_t m_curLine = 0;           // IniFile+0x24
};

} // namespace ma::fmt
