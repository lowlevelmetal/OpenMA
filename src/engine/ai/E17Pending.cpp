// Unit E17's pending stubs (E17Pending.h).
#include "engine/ai/E17Pending.h"

#include "core/Pending.h"

namespace ma::engine::pendingE17 {

bool IniFile_Load(fmt::IniFile&, std::string_view) {
    MA_PENDING(0x001ff510, "IniFile::Load");
    return false;
}

bool IniFile_AddSection(fmt::IniFile&, std::string_view) {
    MA_PENDING(0x001ff340, "IniFile::AddSection");
    return false;
}

bool IniFile_AddLine(fmt::IniFile&, const char*, const char*, std::string_view) {
    MA_PENDING(0x001ff420, "IniFile::AddLine");
    return false;
}

bool IniFile_Save(fmt::IniFile&, std::string_view) {
    MA_PENDING(0x001febe0, "IniFile::Save");
    return false;
}

} // namespace ma::engine::pendingE17
