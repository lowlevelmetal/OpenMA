#include "moe/Dump.h"

#include "moe/ClassRegistry.h"
#include "moe/EntityLibrary.h"

#include <format>
#include <unordered_map>
#include <unordered_set>

namespace ma::moe {
namespace {

std::string quoted(std::string_view s) {
    std::string out = "\"";
    for (char c : s) {
        const auto u = static_cast<unsigned char>(c);
        if (c == '"' || c == '\\')
            out += std::format("\\{}", c);
        else if (u < 0x20 || u >= 0x7F)
            out += std::format("\\x{:02x}", u);
        else
            out += c;
    }
    return out + '"';
}

std::string indent(int depth) {
    return std::string(static_cast<std::size_t>(depth) * 2, ' ');
}

std::string classLabel(ClassFamily family, std::uint32_t id) {
    if (const ClassInfo* c = findClass(family, id))
        return std::string(c->name);
    if (const auto n = knownName(id))
        return std::format("{} (unregistered)", *n);
    return std::format("{:#010x} (unregistered)", id);
}

std::string streamTypeLabel(std::uint32_t type) {
    if (type == 0)
        return "0";
    if (const auto n = knownName(type))
        return std::format("{:#010x} ({})", type, *n);
    return std::format("{:#010x}", type);
}

void appendProperty(std::string& out, const StreamProperty& p, int depth, const DumpOptions& options) {
    out += std::format("{}{} : {} = {}{}\n", indent(depth), keyLabel(p.keyHash),
                       variantTypeName(static_cast<std::uint32_t>(p.value.type())), formatVariant(p.value),
                       p.inBag ? "" : "  [not stored by the original's reader]");
    if (p.value.type() == VariantType::Blob && isDBNodeStream(p.value.blob())) {
        std::string error;
        if (const auto nested = readDBNodeStream(p.value.blob(), std::nullopt, &error))
            out += dumpDBNodeStream(*nested, options, depth + 1);
        else
            out += std::format("{}(embedded DBNode stream: {})\n", indent(depth + 1), error);
    }
}

} // namespace

std::string formatVariant(const Variant& v) {
    switch (v.type()) {
    case VariantType::None:
        return "-";
    case VariantType::Int8:
        return std::format("{}", static_cast<int>(v.scalar<std::int8_t>()));
    case VariantType::Int16:
        return std::format("{}", v.scalar<std::int16_t>());
    case VariantType::Int32:
        return std::format("{}", v.scalar<std::int32_t>());
    case VariantType::UInt8:
        return std::format("{}", static_cast<unsigned>(v.scalar<std::uint8_t>()));
    case VariantType::UInt16:
        return std::format("{}", v.scalar<std::uint16_t>());
    case VariantType::UInt32: {
        const auto u = v.scalar<std::uint32_t>();
        return u < 0x10000 ? std::format("{}", u) : std::format("{:#010x}", u);
    }
    case VariantType::Float:
        return std::format("{}", v.scalar<float>());
    case VariantType::Double:
        return std::format("{}", v.scalar<double>());
    case VariantType::String:
        return quoted(v.string());
    case VariantType::Vec2:
        return std::format("({}, {})", v.vec2().x, v.vec2().y);
    case VariantType::Vec3:
        return std::format("({}, {}, {})", v.vec3().x, v.vec3().y, v.vec3().z);
    case VariantType::Colour:
        return std::format("#{:08X}", v.colour());
    case VariantType::Blob: {
        const auto b = v.blob();
        if (isDBNodeStream(b))
            return std::format("<{} bytes: DBNode stream>", b.size());
        if (b.size() >= 4 && b[0] == std::byte{'M'} && b[1] == std::byte{'G'} && b[2] == std::byte{'I'} &&
            b[3] == std::byte{'c'})
            return std::format("<{} bytes: MGIc chunk file>", b.size());
        return std::format("<{} bytes>", b.size());
    }
    case VariantType::Rotation: {
        const auto& r = v.rotation();
        return std::format("rotation({}, {}, {})", r.value(0), r.value(1), r.value(2));
    }
    case VariantType::Rect: {
        const auto& r = v.rect();
        return std::format("[{}, {}, {}, {}]", r[0], r[1], r[2], r[3]);
    }
    case VariantType::Bool: {
        const auto b = v.scalar<std::uint8_t>();
        return b <= 1 ? (b ? "true" : "false") : std::format("bool({})", b);
    }
    }
    return std::format("type {}", static_cast<std::uint32_t>(v.type()));
}

std::string keyLabel(std::uint32_t hash) {
    if (auto name = keyName(hash))
        return *name;
    return std::format("{:#010x}", hash);
}

std::string dumpEntityStream(const EntityStream& stream, const DumpOptions& options) {
    std::string out;
    out += std::format("entity stream: version {}, {} entities, root file UID {:#x}, reserved {:#x}\n",
                       stream.header.version, stream.entities.size(), stream.header.rootUid,
                       stream.header.reserved);

    EntityLibrary library;
    const auto loaded = library.instantiate(stream);
    std::unordered_map<const Entity*, std::size_t> recordOf;
    for (std::size_t i = 0; i < loaded.entities.size(); ++i)
        recordOf.emplace(loaded.entities[i], i);

    std::unordered_set<const Entity*> visited;
    const auto printEntity = [&](auto&& self, const Entity* e, int depth) -> void {
        if (!e || !visited.insert(e).second)
            return;
        const std::size_t i = recordOf.at(e);
        const auto& record = stream.entities[i];
        out += std::format("{}{} {} uid {:#x} (file {:#x})\n", indent(depth),
                           classLabel(ClassFamily::Moe, record.classId), quoted(e->description()), e->uid(),
                           e->fileUid());
        if (options.properties)
            for (const auto& p : record.properties)
                appendProperty(out, p, depth + 2, options);
        for (const Entity* c = e->child(); c; c = c->sibling()) {
            if (visited.contains(c))
                break; // a cycle in the links
            self(self, c, depth + 1);
        }
    };

    if (loaded.root)
        printEntity(printEntity, loaded.root, 0);
    else
        out += "(no root entity)\n";
    bool header = false;
    for (const Entity* e : loaded.entities) {
        if (visited.contains(e))
            continue;
        if (!header) {
            out += "not reachable from the root:\n";
            header = true;
        }
        printEntity(printEntity, e, 1);
    }
    return out;
}

std::string dumpDBNodeStream(const DBNodeStream& stream, const DumpOptions& options, int depth) {
    std::string out;
    out +=
        std::format("{}DBNode stream: {} objects, stream type {}, reserved {:#x}\n", indent(depth),
                    stream.objects.size(), streamTypeLabel(stream.header.streamType), stream.header.reserved);

    const std::uint32_t idKey = DBPropertyBag::hashKey("SerializeObj::ID");
    const std::uint32_t parentKey = DBPropertyBag::hashKey("CompParent");
    const std::uint32_t childKey = DBPropertyBag::hashKey("CompChild");
    const std::uint32_t siblingKey = DBPropertyBag::hashKey("CompSibling");
    const Variant zero = Variant::makeUInt32(0);

    std::vector<DBPropertyBag> bags;
    std::unordered_map<std::uint32_t, std::size_t> byId;
    for (std::size_t i = 0; i < stream.objects.size(); ++i) {
        bags.push_back(stream.objects[i].makeBag());
        if (const Variant* id = bags.back().find(idKey))
            byId.try_emplace(id->asUInt32(), i);
    }
    const auto linked = [&](std::size_t i, std::uint32_t key) -> std::optional<std::size_t> {
        const std::uint32_t id = bags[i].getByHash(key, zero).asUInt32();
        if (id == 0)
            return std::nullopt;
        const auto it = byId.find(id);
        return it == byId.end() ? std::nullopt : std::optional(it->second);
    };

    std::vector<bool> visited(stream.objects.size(), false);
    const auto printObject = [&](auto&& self, std::size_t i, int d) -> void {
        if (visited[i])
            return;
        visited[i] = true;
        const auto& record = stream.objects[i];
        const std::string description = bags[i].get("Description", Variant::makeString("")).asString();
        out += std::format("{}{} {}\n", indent(d), classLabel(ClassFamily::Runtime, record.classId),
                           quoted(description));
        if (options.properties)
            for (const auto& p : record.properties)
                appendProperty(out, p, d + 2, options);
        for (auto c = linked(i, childKey); c && !visited[*c]; c = linked(*c, siblingKey))
            self(self, *c, d + 1);
    };

    // Roots first (no parent among the objects), in stream order, then the rest.
    for (std::size_t i = 0; i < stream.objects.size(); ++i)
        if (!linked(i, parentKey))
            printObject(printObject, i, depth + 1);
    for (std::size_t i = 0; i < stream.objects.size(); ++i)
        printObject(printObject, i, depth + 1);
    return out;
}

} // namespace ma::moe
