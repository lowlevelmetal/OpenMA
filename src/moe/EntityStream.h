#pragma once

// The Moe entity stream (.wdf levels and the global library, .sdf template
// tables, .MTB modifier trees): framing, validation and the records it holds.
// Format notes: docs/formats/moe-stream.md. Instantiating entities from the
// records is EntityLibrary's job.

#include "moe/PropertyBag.h"
#include "moe/Variant.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace ma::moe {

inline constexpr std::uint32_t kEntityStreamMagic = 0xFF002F00u;
inline constexpr std::uint32_t kEntityRecordMagic = 0xFF012F01u;
inline constexpr std::uint32_t kEntityPropertyMagic = 0xFF022F02u;
inline constexpr std::uint32_t kEntityStreamMaxVersion = 1;

// One property as the stream holds it.
struct StreamProperty {
    std::uint32_t keyHash = 0;
    Variant value;
    // Whether the original's bag keeps it: a Moe bag skips type-0 properties
    // and keeps the first of two equal keys; a DBNode bag skips type-14
    // properties and keeps the last of two equal keys.
    bool inBag = true;
};

struct EntityRecord {
    std::uint32_t classId = 0;
    std::vector<StreamProperty> properties; // in stream order

    // The bag the original's reader builds for this entity.
    PropertyBag makeBag() const;
};

struct EntityStreamHeader {
    std::uint32_t version = 0;
    std::uint32_t entityCount = 0;
    std::uint32_t reserved = 0; // not read by the original (the editor's next UID, probably)
    std::uint32_t rootUid = 0;  // file UID of the root entity
};

struct EntityStream {
    EntityStreamHeader header;
    std::vector<EntityRecord> entities;
    std::size_t bytesRead = 0; // where the reader stopped; the original ignores what follows
};

struct EntityStreamOptions {
    // MA 0x000ce2c0 Game::LoadMissionHeader sets the global 0x36876c, which
    // makes the reader stop after the first entity (the level's MARoot).
    bool firstEntityOnly = false;
};

// The framing half of MA 0x00070270 MoeEntityStream::Read: every check the
// original makes, in its order. Any failure rejects the whole stream (the
// original then destroys every entity it created). Never throws.
std::optional<EntityStream> readEntityStream(std::span<const std::byte> data, std::string* error = nullptr,
                                             const EntityStreamOptions& options = {});

// Whether `data` starts with the entity stream magic.
bool isEntityStream(std::span<const std::byte> data);

} // namespace ma::moe
