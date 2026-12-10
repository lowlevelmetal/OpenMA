#pragma once

// The C runtime's wide-string formatting as the front end uses it (unit G32):
// swprintf with the string table's formats (MA 0x001d10ba swprintf, the CRT,
// replaced) and _wtoi (MA 0x001d2905). Only the conversions the game's
// texts and the front end's own formats use are supported: %s (%ls, %S), %d
// (%i) with an optional width and zero flag (%02d), and %%. Anything else is
// copied as it stands.

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <variant>

namespace ma::game::wide {

using Arg = std::variant<std::int32_t, std::u16string_view>;

// swprintf(buffer, format, args...) into a string, cut at `capacity` - 1
// characters as the caller's buffer would be (the original's buffers are
// 260 or 120 wide characters).
std::u16string format(std::u16string_view format, std::span<const Arg> args, std::size_t capacity = 260);

// _wtoi: leading white space, a sign, decimal digits; 0 when none.
std::int32_t toInt(std::u16string_view text);

// The ASCII text as a wide string (the front end's own formats).
std::u16string widen(std::string_view text);

} // namespace ma::game::wide
