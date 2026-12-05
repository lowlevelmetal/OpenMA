#include "moe/EntityStream.h"

#include "moe/ByteReader.h"

#include <format>
#include <unordered_set>

namespace ma::moe {
namespace {

bool fail(std::string* error, std::string message) {
    if (error)
        *error = std::move(message);
    return false;
}

// The payload size the original's reader demands for a type, or nullopt
// when any size is accepted (string, blob). Type 15 and codes above 16 are
// rejected (the reader's jump table sends them to the error exit).
enum class SizeRule { Fixed, Any, Invalid };

SizeRule sizeRule(std::uint32_t type, std::uint32_t& size) {
    switch (type) {
    case 0:
        size = 0;
        return SizeRule::Fixed;
    case 1:
    case 4:
    case 16:
        size = 1;
        return SizeRule::Fixed;
    case 2:
    case 5:
        size = 2;
        return SizeRule::Fixed;
    case 3:
    case 6:
    case 7:
    case 12:
        size = 4;
        return SizeRule::Fixed;
    case 8:
    case 10:
        size = 8;
        return SizeRule::Fixed;
    case 11:
    case 14:
        size = 12;
        return SizeRule::Fixed;
    case 9:
    case 13:
        return SizeRule::Any;
    default:
        return SizeRule::Invalid;
    }
}

} // namespace

PropertyBag EntityRecord::makeBag() const {
    PropertyBag bag;
    for (const auto& p : properties)
        if (p.inBag)
            bag.setByHash(p.keyHash, p.value);
    return bag;
}

bool isEntityStream(std::span<const std::byte> data) {
    return data.size() >= 4 && loadLE<std::uint32_t>(data.data()) == kEntityStreamMagic;
}

// MA 0x00070270 MoeEntityStream::Read, the part before any entity exists:
// header {magic, version <= 1, count, reserved, root UID}; per entity
// {magic, property count, class id}; per property {magic, type, key hash,
// size} and the payload, whose size must suit the type.
std::optional<EntityStream> readEntityStream(std::span<const std::byte> data, std::string* error,
                                             const EntityStreamOptions& options) {
    detail::ByteReader in(data);
    EntityStream out;
    std::uint32_t magic = 0;
    auto& h = out.header;
    if (!in.u32(magic) || !in.u32(h.version) || !in.u32(h.entityCount) || !in.u32(h.reserved) ||
        !in.u32(h.rootUid)) {
        fail(error, "entity stream: truncated header");
        return std::nullopt;
    }
    if (magic != kEntityStreamMagic) {
        fail(error, std::format("entity stream: bad magic {:#010x}", magic));
        return std::nullopt;
    }
    if (h.version > kEntityStreamMaxVersion) {
        fail(error, std::format("entity stream: version {} (at most {} is read)", h.version,
                                kEntityStreamMaxVersion));
        return std::nullopt;
    }

    // Not reserve(h.entityCount): the count comes from the file.
    for (std::uint32_t e = 0; e < h.entityCount; ++e) {
        const std::size_t entityOffset = in.offset();
        std::uint32_t propertyCount = 0;
        EntityRecord record;
        if (!in.u32(magic) || !in.u32(propertyCount) || !in.u32(record.classId)) {
            fail(error, std::format("entity stream: entity {} at {:#x}: truncated header", e, entityOffset));
            return std::nullopt;
        }
        if (magic != kEntityRecordMagic) {
            fail(error, std::format("entity stream: entity {} at {:#x}: bad magic {:#010x}", e, entityOffset,
                                    magic));
            return std::nullopt;
        }
        std::unordered_set<std::uint32_t> keys;
        for (std::uint32_t p = 0; p < propertyCount; ++p) {
            const std::size_t propOffset = in.offset();
            std::uint32_t type = 0, keyHash = 0, size = 0;
            if (!in.u32(magic) || !in.u32(type) || !in.u32(keyHash) || !in.u32(size)) {
                fail(error, std::format("entity stream: entity {} property {} at {:#x}: truncated header", e,
                                        p, propOffset));
                return std::nullopt;
            }
            if (magic != kEntityPropertyMagic) {
                fail(error, std::format("entity stream: entity {} property {} at {:#x}: bad magic {:#010x}",
                                        e, p, propOffset, magic));
                return std::nullopt;
            }
            std::uint32_t expected = 0;
            const SizeRule rule = sizeRule(type, expected);
            if (rule == SizeRule::Invalid) {
                fail(error, std::format("entity stream: entity {} property {} at {:#x}: type {} is not read",
                                        e, p, propOffset, type));
                return std::nullopt;
            }
            if (rule == SizeRule::Fixed && size != expected) {
                fail(error, std::format("entity stream: entity {} property {} at {:#x}: type {} with size {} "
                                        "(must be {})",
                                        e, p, propOffset, type, size, expected));
                return std::nullopt;
            }
            std::span<const std::byte> payload;
            if (!in.bytes(size, payload)) {
                fail(error, std::format("entity stream: entity {} property {} at {:#x}: payload of {} bytes "
                                        "runs past the end",
                                        e, p, propOffset, size));
                return std::nullopt;
            }
            // The original's string buffer is 516 bytes on the stack and
            // unchecked; the port takes any length (retail strings are short).
            StreamProperty prop;
            prop.keyHash = keyHash;
            prop.value = Variant::fromPayload(static_cast<VariantType>(type), payload);
            // Type 0 is checked and skipped without a SetByHash; equal keys
            // keep the first value (PropertyBag::Insert).
            prop.inBag = type != 0 && keys.insert(keyHash).second;
            record.properties.push_back(std::move(prop));
        }
        out.entities.push_back(std::move(record));
        // (The original then reads the bag's UID and Description for an
        // entity of an unregistered class and discards both: no effect.)
        if (options.firstEntityOnly)
            break;
    }
    out.bytesRead = in.offset();
    return out;
}

} // namespace ma::moe
