#include "fmt/Mesh.h"

#include <utility>

namespace ma::fmt {
namespace {

constexpr std::string_view kQuoted = " \"%[^\"]";

std::optional<MeshDesc> fail(std::string* error, std::string message) {
    if (error)
        *error = std::move(message);
    return std::nullopt;
}

} // namespace

// MA 0x41880 mgMesh::ParseIni
std::optional<MeshDesc> readMesh(IniFile& ini, std::string* error) {
    if (!ini.findSection("[mesh]"))
        return fail(error, "mesh: no [mesh] section");
    MeshDesc mesh;
    std::string name;
    if (ini.scan("name", kQuoted, &name) != 0)
        mesh.name = name;
    if (ini.scan("vertices", kQuoted, &mesh.vertices) == 0)
        return fail(error, "mesh: no vertices key");
    if (ini.scan("faces", kQuoted, &mesh.faces) == 0)
        return fail(error, "mesh: no faces key");
    if (ini.scan("material", kQuoted, &mesh.material) == 0)
        return fail(error, "mesh: no material key");
    // (The original loads the vertices, faces and material here.)
    std::string shader;
    if (ini.scan("shader", kQuoted, &shader) != 0)
        mesh.shader = shader;
    return mesh;
}

// MA 0x41ab0 mgMesh::LoadFile
std::optional<MeshDesc> readMesh(std::span<const std::byte> file, std::string* error) {
    IniFile ini;
    ini.parse(file);
    return readMesh(ini, error);
}

} // namespace ma::fmt
