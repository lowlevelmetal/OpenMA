#pragma once

// SerializeObj (RuntimeClass, parent RuntimeObj; vtable 0x2e9a7c, 6 slots,
// 0xc bytes; vtables map 6.1 and 8.1): an object a DBNode stream can hold.
// It carries two ids: the one it has at run time and the one the stream gave
// it ("SerializeObj::ID"), which links between objects of one stream use.
// The ObjectDB that loads it sets both (ObjectDB.h).

#include "engine/core/RuntimeObj.h"

#include <cstdint>
#include <memory>

namespace ma::moe {
class DBPropertyBag;
}

namespace ma::engine {

class SerializeObj : public RuntimeObj {
public:
    // MA 0x0002d700: both ids 0.
    SerializeObj() = default;
    // MA 0x0002d6f0 (the destructor body) and MA 0x0002d720 (deleting).
    ~SerializeObj() override = default;

    // MA 0x0002d740 SerializeObj::Create (the class's factory).
    static std::unique_ptr<RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x003674e8).
    static std::uint32_t staticClassId();

    // slot 0 MA 0x0002d6e0 SerializeObj::GetRuntimeClass (descriptor 0x33dadc)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 (+0x10): LoadProperties(bag), MA 0x00071750 `return true`.
    virtual bool loadProperties(const moe::DBPropertyBag& /*bag*/) { return true; }
    // slot 5 (+0x14): SaveProperties(bag), MA 0x00071750 `return true`.
    virtual bool saveProperties(moe::DBPropertyBag& /*bag*/) { return true; }

    std::uint32_t id() const { return m_id; }
    void setId(std::uint32_t id) { m_id = id; }
    std::uint32_t fileId() const { return m_fileId; }
    void setFileId(std::uint32_t id) { m_fileId = id; }

private:
    std::uint32_t m_id = 0;     // +0x04, the id at run time
    std::uint32_t m_fileId = 0; // +0x08, the id the stream gave
};

} // namespace ma::engine
