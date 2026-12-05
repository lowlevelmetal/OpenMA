#include "engine/core/FrameHashTable.h"

#include <memory>

namespace ma::engine {

namespace {

std::unique_ptr<FrameHashTable>& table() {
    static std::unique_ptr<FrameHashTable> instance; // 0x0036476c
    return instance;
}

} // namespace

// MA 0x00021f40 (named FrameHashTable::Get)
FrameHashTable* FrameHashTable::get() {
    if (!table())
        create();
    return table().get();
}

// MA 0x00021eb0 (named FrameHashTable::Create)
bool FrameHashTable::create() {
    table().reset();
    table() = std::make_unique<FrameHashTable>();
    return table() != nullptr;
}

// MA 0x00021e20
void FrameHashTable::destroy() {
    table().reset();
}

} // namespace ma::engine
