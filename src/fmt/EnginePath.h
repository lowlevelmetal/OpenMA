#pragma once

// The path helpers the scene readers need: the engine's Path::Split over the
// C runtime's _splitpath, and the join OpenMA's tools and tests use to follow
// the relative names inside the game's text files (a .node naming its meshes,
// a .mesh its geometry and material). The engine itself resolves those names
// against the directory its loaders push (MA 0x28f70 Path::PushDir, 0x28720
// Path::MakeAbsolute); that belongs to the file layer (vfs).

#include <string>
#include <string_view>

namespace ma::fmt {

// The C runtime's _splitpath: drive ("X:"), directory up to and including the
// last '\' or '/', file name, and extension from the last '.' of the name.
struct SplitPath {
    std::string drive;
    std::string dir;
    std::string name;
    std::string ext;
};

// The C runtime's _splitpath (replaced) on its own: '\' and '/' both end the
// directory, which keeps the separators as written.
SplitPath cSplitPath(std::string_view path);

// MA 0x285f0 Path::Split: turns '/' into '\' and splits the result as
// _splitpath does.
SplitPath splitPath(std::string_view path);

// OpenMA: `relative` (as a .node, .mesh or .mat writes it, with '/' or '\')
// against the directory of the file that names it, with '\' separators,
// "." segments dropped and ".." segments removing the segment before them
// (inferred: the engine's own rule lives in its file layer). A `relative`
// that starts with '\' or a drive is returned as it is, separators aside.
std::string joinPath(std::string_view dir, std::string_view relative);

// OpenMA: the directory part of `path` with its trailing separator
// ("Models\X\Y.node" -> "Models\X\"), '/' turned into '\'.
std::string directoryOf(std::string_view path);

} // namespace ma::fmt
