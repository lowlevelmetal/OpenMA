#pragma once

// OpenMA: readable dumps of entity and DBNode streams (matool moe / db), with
// class and key names resolved from the generated tables.

#include "moe/DBNodeStream.h"
#include "moe/EntityStream.h"
#include "moe/Variant.h"

#include <cstdint>
#include <string>

namespace ma::moe {

struct DumpOptions {
    bool properties = true; // false: classes and descriptions only
};

// One value on one line: numbers, quoted strings, "(x, y, z)", "#AARRGGBB",
// "<n bytes>" for blobs.
std::string formatVariant(const Variant& v);

// The key's name, or its hash as 0x%08x.
std::string keyLabel(std::uint32_t hash);

// The stream as an indented tree: entities under their parents (the
// parent/child/sibling links, resolved by loading the stream into an
// EntityLibrary), each with its properties; entities not reachable from the
// root follow. Blobs holding a DBNode stream are dumped inline.
std::string dumpEntityStream(const EntityStream& stream, const DumpOptions& options = {});

// The stream as an indented tree built from SerializeObj::ID and the
// CompParent/CompChild/CompSibling keys (GoGui forms), or as a list when the
// objects carry no ids (.cbx).
std::string dumpDBNodeStream(const DBNodeStream& stream, const DumpOptions& options = {}, int depth = 0);

} // namespace ma::moe
