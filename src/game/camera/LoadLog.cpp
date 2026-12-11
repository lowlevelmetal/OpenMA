#include "game/camera/LoadLog.h"

namespace ma::game {

// MA 0x000ddc10 (unnamed), MA 0x000dd930 (its unwinding action)
LoadLog::LoadLog() = default;

// MA 0x000dd910 (unnamed)
bool LoadLog::open(std::string_view /*path*/) {
    if (!m_open)
        m_open = true;
    return true;
}

// MA 0x000dd9f0 (unnamed)
bool LoadLog::close() {
    if (!m_open)
        return false;
    m_records.clear();
    m_open = false;
    return true;
}

} // namespace ma::game
