#pragma once

// Mesh descriptions (.mesh, GraphRend mgMesh): an engine INI file whose
// [mesh] section names the vertex data, the index data and the material, all
// relative to the .mesh's directory (the loader pushes it). Format notes:
// docs/formats/mesh-material.md.
//
//   [fileinfo]  file_version = 2          (not read by the mesh loader)
//   [mesh]      name = "Plane01"          (optional)
//               type = INDEXEDLIST        (not read: every mesh is an indexed list)
//               vertices = "Plane01.geomVert"
//               faces = "Plane01.geomFace"
//               material = "../Materials/flash.mat"
//               shader = "..."            (optional; no retail file has one)

#include "fmt/IniFile.h"

#include <optional>
#include <span>
#include <string>

namespace ma::fmt {

struct MeshDesc {
    std::optional<std::string> name;
    std::string vertices; // as written, relative to the .mesh's directory
    std::string faces;
    std::string material;
    std::optional<std::string> shader;
};

// MA 0x41880 mgMesh::ParseIni, the key reads: FindSection("[mesh]"), then
// Scan(name), Scan(vertices), Scan(faces), Scan(material), each with
// ` "%[^"]`; the last three are required. The original then loads the vertex
// data, the index data and the material (any failure fails the mesh) before it
// reads the optional `shader` key; loading is the caller's.
std::optional<MeshDesc> readMesh(IniFile& ini, std::string* error = nullptr);

// MA 0x41ab0 mgMesh::LoadFile over the file's bytes.
std::optional<MeshDesc> readMesh(std::span<const std::byte> file, std::string* error = nullptr);

} // namespace ma::fmt
