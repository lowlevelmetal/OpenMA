#include "moe/DBNodeStream.h"

#include "moe/ByteReader.h"

#include <format>
#include <unordered_map>

namespace ma::moe {
namespace {

void fail(std::string* error, std::string message) {
    if (error)
        *error = std::move(message);
}

} // namespace

DBPropertyBag DBNodeRecord::makeBag() const {
    DBPropertyBag bag;
    for (const auto& p : properties)
        if (p.inBag)
            bag.setByHash(p.keyHash, p.value);
    return bag;
}

bool isDBNodeStream(std::span<const std::byte> data) {
    return data.size() >= 4 && loadLE<std::uint32_t>(data.data()) == kDBNodeStreamMagic;
}

// MA 0x0002c1f0 DBNodeStream::Read, up to the per-object hooks: header
// {magic, count, stream type, reserved}; per object {magic, property count,
// RuntimeClass id}; per property {magic, key hash, size, type} (note the
// order) and the payload.
std::optional<DBNodeStream> readDBNodeStream(std::span<const std::byte> data,
                                             std::optional<std::uint32_t> expectedStreamType,
                                             std::string* error) {
    detail::ByteReader in(data);
    DBNodeStream out;
    std::uint32_t magic = 0;
    auto& h = out.header;
    if (!in.u32(magic) || !in.u32(h.objectCount) || !in.u32(h.streamType) || !in.u32(h.reserved)) {
        fail(error, "DBNode stream: truncated header");
        return std::nullopt;
    }
    // The original compares the stream type first, then the magic.
    if (expectedStreamType && h.streamType != *expectedStreamType) {
        fail(error, std::format("DBNode stream: stream type {:#010x}, expected {:#010x}", h.streamType,
                                *expectedStreamType));
        return std::nullopt;
    }
    if (magic != kDBNodeStreamMagic) {
        fail(error, std::format("DBNode stream: bad magic {:#010x}", magic));
        return std::nullopt;
    }

    for (std::uint32_t o = 0; o < h.objectCount; ++o) {
        const std::size_t objectOffset = in.offset();
        std::uint32_t propertyCount = 0;
        DBNodeRecord record;
        if (!in.u32(magic) || !in.u32(propertyCount) || !in.u32(record.classId)) {
            fail(error, std::format("DBNode stream: object {} at {:#x}: truncated header", o, objectOffset));
            return std::nullopt;
        }
        if (magic != kDBNodeRecordMagic) {
            fail(error, std::format("DBNode stream: object {} at {:#x}: bad magic {:#010x}", o, objectOffset,
                                    magic));
            return std::nullopt;
        }
        // The last of equal keys wins (DBPropertyBag::SetByHash replaces).
        std::unordered_map<std::uint32_t, std::size_t> lastOfKey;
        for (std::uint32_t p = 0; p < propertyCount; ++p) {
            const std::size_t propOffset = in.offset();
            std::uint32_t keyHash = 0, size = 0, type = 0;
            if (!in.u32(magic) || !in.u32(keyHash) || !in.u32(size) || !in.u32(type)) {
                fail(error, std::format("DBNode stream: object {} property {} at {:#x}: truncated header", o,
                                        p, propOffset));
                return std::nullopt;
            }
            if (magic != kDBNodePropertyMagic) {
                fail(error, std::format("DBNode stream: object {} property {} at {:#x}: bad magic {:#010x}",
                                        o, p, propOffset, magic));
                return std::nullopt;
            }
            StreamProperty prop;
            prop.keyHash = keyHash;
            std::span<const std::byte> payload;
            if (type == static_cast<std::uint32_t>(VariantType::String)) {
                // A zeroed buffer of size + 1, so the string ends at the first
                // NUL or at the end of the payload.
                if (!in.bytes(size, payload)) {
                    fail(error, std::format("DBNode stream: object {} property {} at {:#x}: string of {} "
                                            "bytes runs past the end",
                                            o, p, propOffset, size));
                    return std::nullopt;
                }
            } else if (type == static_cast<std::uint32_t>(VariantType::Rotation)) {
                // Read as three words into the scratch value, which is never
                // stored: the original jumps to the next property without its
                // SetByHash.
                if (size != 12 || !in.bytes(12, payload)) {
                    fail(error,
                         std::format("DBNode stream: object {} property {} at {:#x}: rotation of size {}", o,
                                     p, propOffset, size));
                    return std::nullopt;
                }
                prop.inBag = false;
            } else {
                if (!isValidVariantType(type)) {
                    // The original indexes SizeOfType's table without a bound.
                    fail(error, std::format("DBNode stream: object {} property {} at {:#x}: unknown type {}",
                                            o, p, propOffset, type));
                    return std::nullopt;
                }
                // SizeOfType of the scratch value: for a blob that is the
                // scratch's blob size, which this reader never sets, so blobs
                // must be empty.
                const std::uint32_t expected =
                    type == static_cast<std::uint32_t>(VariantType::Blob)
                        ? 0u
                        : Variant::fromPayload(static_cast<VariantType>(type), {}).sizeOfType();
                if (size != expected) {
                    fail(error,
                         std::format("DBNode stream: object {} property {} at {:#x}: type {} with size {} "
                                     "(must be {})",
                                     o, p, propOffset, type, size, expected));
                    return std::nullopt;
                }
                if (!in.bytes(size, payload)) {
                    fail(error,
                         std::format("DBNode stream: object {} property {} at {:#x}: payload of {} bytes "
                                     "runs past the end",
                                     o, p, propOffset, size));
                    return std::nullopt;
                }
            }
            prop.value = Variant::fromPayload(static_cast<VariantType>(type), payload);
            if (prop.inBag) {
                const auto [it, inserted] = lastOfKey.try_emplace(keyHash, record.properties.size());
                if (!inserted) {
                    // A None value does not replace (Variant::Assign has no case for it).
                    if (prop.value.type() == VariantType::None)
                        prop.inBag = false;
                    else {
                        record.properties[it->second].inBag = false;
                        it->second = record.properties.size();
                    }
                }
            }
            record.properties.push_back(std::move(prop));
        }
        out.objects.push_back(std::move(record));
    }
    out.bytesRead = in.offset();
    return out;
}

} // namespace ma::moe
