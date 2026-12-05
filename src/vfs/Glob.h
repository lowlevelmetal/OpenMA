// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#pragma once

#include <string_view>

namespace ma::vfs {

// Shell-style match without regard to case: '*' is any run of characters
// (separators included), '?' any one character. For tools' file filters.
bool globMatch(std::string_view pattern, std::string_view text);

} // namespace ma::vfs
