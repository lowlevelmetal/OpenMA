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
// MA 0x000de1e0 (unnamed; OpenMA: LoadLog::Record)
void LoadLog::record(const engine::MoeEntity& entity) {
    EntityInitError e;
    e.className = entity.typeName();     // slot 4 (+0x10)
    e.message = entity.description();    // MA 0x0006d9a0
    e.templateUid = entity.templateId(); // MA 0x0006d530
    e.uid = entity.uid();                // +0x28
    m_records.push_back(std::move(e));   // MA 0x000dda70 when full
}

bool LoadLog::close() {
    if (!m_open)
        return false;
    m_records.clear();
    m_open = false;
    return true;
}

} // namespace ma::game
