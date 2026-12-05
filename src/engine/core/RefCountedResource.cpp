#include "engine/core/RefCountedResource.h"

namespace ma::engine {

// MA 0x0002d770 RefCountedResource::AddRef
void RefCountedResource::addRef() {
    ++m_refCount;
}

// MA 0x0002d780 RefCountedResource::Release
int RefCountedResource::release() {
    const int count = --m_refCount;
    if (count < 1)
        delete this;
    return count;
}

} // namespace ma::engine
