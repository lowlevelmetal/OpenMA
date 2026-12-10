#include "engine/text/TextTable.h"

#include "core/Log.h"
#include "engine/core/Memory.h"
#include "vfs/StreamIO.h"

#include <vector>

namespace ma::engine {

namespace {
mem::Heap* g_textResourceHeap = nullptr; // 0x00525eac
}

// MA 0x0021d290
TextTable::TextTable(ResourceCache* owner) : CachedResource(owner) {
    mem::createHeapOnce(g_textResourceHeap, 0x7fffffff, "Text\\TextResource");
}

// MA 0x0021d170 (and MA 0x0021d270, the deleting destructor)
TextTable::~TextTable() = default;

// MA 0x0021cf80 TextTable::Load
bool TextTable::loadResource(const char* name) {
    const std::string_view path = name != nullptr ? name : "";
    if (m_table.loaded())
        return false;
    // ChunkIO::Open(path, read, 0x20): the engine's stream, read whole for
    // fmt's reader.
    vfs::StreamIO stream;
    if (!stream.open(fileManager(), path, vfs::StreamIO::kRead) || stream.file() == nullptr)
        return false;
    const std::vector<std::byte> data = stream.file()->readAll();
    std::string error;
    fmt::TextTable table;
    if (!table.load(data, &error)) {
        log::warn("text: {}: {}", path, error);
        return false;
    }
    m_table = std::move(table);
    m_name.assign(path.substr(0, std::min<std::size_t>(path.size(), 0x100)));
    return true;
}

// MA 0x0021d150
bool TextTable::unload() {
    m_table = fmt::TextTable{};
    return true;
}

// MA 0x0021ccf0 TextTable::Find
const char16_t* TextTable::find(std::uint32_t id) const {
    const std::optional<std::u16string_view> text = m_table.find(id);
    return text ? text->data() : nullptr;
}

// MA 0x0021cc50
bool TextTable::forEach(Visitor visit, void* context) const {
    if (visit == nullptr)
        return false;
    for (const fmt::TextTable::Entry& entry : m_table.entries()) {
        if (!visit(entry.id, entry.text, context))
            break;
    }
    return true;
}

} // namespace ma::engine
