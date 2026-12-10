#pragma once

// Small helpers unit G27's property loaders share.

#include "moe/Variant.h"

#include <string>

namespace ma::game::mission_detail {

// A string key as the loaders assign it: Variant::AsString's characters up
// to the first NUL (assign(first, first + strlen)).
inline std::string cString(const moe::Variant& value) {
    std::string s = value.asString();
    const std::size_t nul = s.find('\0');
    if (nul != std::string::npos)
        s.resize(nul);
    return s;
}

} // namespace ma::game::mission_detail
