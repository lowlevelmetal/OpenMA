#pragma once

// Unit E17's calls into functions it does not own and that are not ported yet
// (local/re/port/PLAN.md 4.7): one stub per target, named after it, each
// logging "pending: <address> <name>" once (core/Pending.h) and returning a
// neutral value its caller copes with. The unit that ports a target replaces
// the calls found by searching for "MA_PENDING(0x<address>" and deletes the
// stub.
//
// What the neutral values leave working: without the INI writer and
// IniFile::Load(path) (fmt) MoePathGraph::save and load(path) fail, and
// MoePathGraph::loadBytes is the way in.

#include <string_view>

namespace ma::fmt {
class IniFile;
}

namespace ma::engine {

namespace pendingE17 {

// --- fmt: the parts of mgCore's IniFile it has not ported ------------------
// MA 0x001ff510 IniFile::Load(path): reads the file through the file layer
// and parses it. Neutral: not loaded.
bool IniFile_Load(fmt::IniFile& ini, std::string_view path);
// MA 0x001ff340 IniFile::AddSection(name). Neutral: refused.
bool IniFile_AddSection(fmt::IniFile& ini, std::string_view name);
// MA 0x001ff420 IniFile::AddLine(key, comment, format, ...) with the value
// already formatted. Neutral: refused.
bool IniFile_AddLine(fmt::IniFile& ini, const char* key, const char* comment, std::string_view value);
// MA 0x001febe0 IniFile::Save(path). Neutral: not saved.
bool IniFile_Save(fmt::IniFile& ini, std::string_view path);

} // namespace pendingE17
} // namespace ma::engine
