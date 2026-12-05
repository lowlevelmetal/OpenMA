#pragma once

// Lookups over the generated class and key tables (ClassTables.h).

#include "moe/ClassTables.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace ma::moe {

// CRC-32("MoeEntity"): the class the library creates for an unregistered id.
inline constexpr std::uint32_t kMoeEntityClassId = 0x5e283ea9u;
// CRC-32("MoeSubObject") and CRC-32("CSubObjectNode") (see MAEntityLibrary::RemapClassId).
inline constexpr std::uint32_t kMoeSubObjectClassId = 0x738192b6u;
inline constexpr std::uint32_t kSubObjectNodeId = 0x10375f12u;

// The registered class with this id in one family (MA 0x0006c770
// MoeClassInfo::FindById for Moe classes, the RuntimeClass map for the other).
const ClassInfo* findClass(ClassFamily family, std::uint32_t id);
const ClassInfo* findClassByName(ClassFamily family, std::string_view name);

// MA 0x0006d630 MoeEntity::IsKindOf and MA 0x0001d060 RuntimeObj::IsKindOf:
// whether `baseId` is the class `classId` or one of its ancestors, walking
// parent ids through the family's registry. RuntimeObj::IsKindOf answers
// false for a base id of 0; an id that is not registered is kind of nothing.
bool isKindOf(ClassFamily family, std::uint32_t classId, std::uint32_t baseId);

// The key string of a property hash: a key of the dictionary, or one of the
// sprintf patterns with its index below kMaxKeyPatternIndex (patterns with
// two indices: both below kMaxKeyPatternIndex2). OpenMA: the bounds only
// limit the names a dump can show; the original builds the keys from counts
// in the data.
inline constexpr int kMaxKeyPatternIndex = 4096;
inline constexpr int kMaxKeyPatternIndex2 = 64;
std::optional<std::string> keyName(std::uint32_t hash);

// The name of a class id of `family`, or of a known unregistered id
// (CSubObjectNode, MAVariantTable) or stream type.
std::optional<std::string_view> className(ClassFamily family, std::uint32_t id);
std::optional<std::string_view> knownName(std::uint32_t hash);

} // namespace ma::moe
