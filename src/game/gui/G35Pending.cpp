// Unit G35's pending stubs (game/gui/G35Pending.h). Field reads cite the
// constructor of the class that owns the field.
#include "game/gui/G35Pending.h"

#include "core/Pending.h"

namespace ma::game::pendingG35 {

// --- G37 ----------------------------------------------------------------------------------------

// --- G05 ----------------------------------------------------------------------------------------

// --- G08 ----------------------------------------------------------------------------------------

// --- XAPI ---------------------------------------------------------------------------------------

std::vector<DriveEntry> Drive_FindFiles(const std::string& /*pattern*/) {
    MA_PENDING(0x0001b50a, "FindFirstFileA (a drive folder's listing)");
    return {};
}

} // namespace ma::game::pendingG35
