#pragma once

// The DBNode stream (mgCore's SerializeObj database: GoGui .ggf forms, the
// Chatter .cbx sound databases, and the MAVariantDB blob inside a level):
// framing, validation and the records it holds. Format notes:
// docs/formats/dbnode-stream.md. Creating the DBNode objects is the job of
// the GoGui and Chatter ports.

#include "moe/EntityStream.h"
#include "moe/PropertyBag.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace ma::moe {

inline constexpr std::uint32_t kDBNodeStreamMagic = 0xF8002E00u;
inline constexpr std::uint32_t kDBNodeRecordMagic = 0xF8012E01u;
inline constexpr std::uint32_t kDBNodePropertyMagic = 0xF8022E02u;

struct DBNodeRecord {
    std::uint32_t classId = 0;              // RuntimeClass id
    std::vector<StreamProperty> properties; // in stream order

    // The bag the original's reader builds for this object.
    DBPropertyBag makeBag() const;
};

struct DBNodeStreamHeader {
    std::uint32_t objectCount = 0;
    std::uint32_t streamType = 0; // 0 (.ggf), CRC("ChatterBox") (.cbx), CRC("MAVariantDB")
    std::uint32_t reserved = 0;
};

struct DBNodeStream {
    DBNodeStreamHeader header;
    std::vector<DBNodeRecord> objects;
    std::size_t bytesRead = 0;
};

// The framing half of MA 0x0002c1f0 DBNodeStream::Read. The original's
// reader object carries the stream type it accepts (reader+0x14, set by the
// loader); pass it as `expectedStreamType`, or nullopt to accept any. Never
// throws.
std::optional<DBNodeStream> readDBNodeStream(std::span<const std::byte> data,
                                             std::optional<std::uint32_t> expectedStreamType,
                                             std::string* error = nullptr);

bool isDBNodeStream(std::span<const std::byte> data);

} // namespace ma::moe
