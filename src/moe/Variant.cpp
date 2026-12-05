#include "moe/Variant.h"

#include <algorithm>
#include <bit>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <format>
#include <limits>
#include <type_traits>

namespace ma::moe {
namespace {

constexpr std::string_view kTypeNames[kVariantTypeCount] = {
    "none",   "int8", "int16", "int32",  "uint8", "uint16",   "uint32", "float", "double",
    "string", "vec2", "vec3",  "colour", "blob",  "rotation", "rect",   "bool",
};

bool isSpace(char c) {
    // The "C" locale's isspace, which the runtime's atoi uses.
    return c == ' ' || (c >= '\t' && c <= '\r');
}

// The C runtime's "%f" (six decimals) as the original's runtime prints it.
// Values whose fixed form needs more than 17 significant digits get 17 correct
// digits followed by zeros, and infinities and NaNs print in the runtime's
// "1.#INF00" style (both inferred from the Visual C++ 7 runtime the XBE links;
// no retail value reaches either case).
std::string formatFixed6(double v) {
    if (std::isinf(v))
        return v < 0 ? "-1.#INF00" : "1.#INF00";
    if (std::isnan(v)) {
        const auto bits = std::bit_cast<std::uint64_t>(v);
        const bool negative = (bits >> 63) != 0;
        const bool quiet = ((bits >> 51) & 1u) != 0;
        const bool indefinite = negative && quiet && (bits & 0x0007FFFFFFFFFFFFull) == 0;
        if (indefinite)
            return "-1.#IND00";
        return std::string(negative ? "-" : "") + (quiet ? "1.#QNAN0" : "1.#SNAN0");
    }
    const std::string exact = std::format("{:.6f}", v);
    const double mag = std::fabs(v);
    if (mag < 1e11) // at most 11 integer digits + 6 decimals = 17 significant digits
        return exact;
    // 17 significant digits, then zeros.
    const std::string sci = std::format("{:.16e}", mag); // d.dddddddddddddddde+XX
    const auto ePos = sci.find('e');
    int exp10 = 0;
    const char* expText = sci.data() + ePos + 1;
    if (*expText == '+')
        ++expText; // from_chars takes no plus sign
    if (std::from_chars(expText, sci.data() + sci.size(), exp10).ec != std::errc())
        return exact; // cannot happen: std::format wrote the exponent
    const std::string digits = sci.substr(0, 1) + sci.substr(2, ePos - 2); // 17 digits
    const auto digit = [&digits](int i) {
        return i < static_cast<int>(digits.size()) ? digits[static_cast<std::size_t>(i)] : '0';
    };
    std::string out = v < 0 ? "-" : "";
    const int intDigits = exp10 + 1; // >= 12 here
    for (int i = 0; i < intDigits; ++i)
        out += digit(i);
    out += '.';
    for (int i = intDigits; i < intDigits + 6; ++i)
        out += digit(i);
    return out;
}

// Whether an unsigned decimal number (digits [. digits] [e [sign] digits])
// that std::from_chars reports out of the double range is too large rather
// than too small: the decimal exponent of its first non-zero digit is >= 0.
bool overflowsDouble(std::string_view text) {
    const std::size_t ePos = text.find_first_of("eE");
    const std::string_view mantissa = text.substr(0, ePos);
    const std::size_t dot = mantissa.find('.');
    const std::size_t intDigits = dot == std::string_view::npos ? mantissa.size() : dot;
    const std::size_t first = mantissa.find_first_of("123456789");
    if (first == std::string_view::npos)
        return false;
    long long magnitude = first < intDigits ? static_cast<long long>(intDigits - first) - 1
                                            : -static_cast<long long>(first - intDigits);
    if (ePos != std::string_view::npos) {
        std::string_view exp = text.substr(ePos + 1);
        const bool negative = !exp.empty() && exp.front() == '-';
        if (!exp.empty() && (exp.front() == '-' || exp.front() == '+'))
            exp.remove_prefix(1);
        long long e = 0;
        for (char c : exp)
            e = std::min(e * 10 + (c - '0'), 1'000'000'000LL); // saturates far beyond the double range
        magnitude += negative ? -e : e;
    }
    return magnitude >= 0;
}

// sscanf(s, "%f, %f[, %f]") as the original calls it for string-to-vector
// conversions: fields that do not parse keep their value. A number is
// [sign] digits [. digits] [e [sign] digits], read as a double and stored as a
// float (inferred from the runtime's float assignment). Beyond the double
// range a number reads as HUGE_VAL, below it as 0 (inferred from the C
// runtime's strtod rules).
void scanFloats(std::string_view s, float* out, int count) {
    std::size_t pos = 0;
    for (int i = 0; i < count; ++i) {
        if (i > 0) {
            if (pos >= s.size() || s[pos] != ',')
                return;
            ++pos;
        }
        while (pos < s.size() && isSpace(s[pos]))
            ++pos;
        const std::size_t start = pos;
        if (pos < s.size() && (s[pos] == '+' || s[pos] == '-'))
            ++pos;
        const std::size_t mantissa = pos;
        std::size_t nDigits = 0;
        while (pos < s.size() && s[pos] >= '0' && s[pos] <= '9')
            ++pos, ++nDigits;
        if (pos < s.size() && s[pos] == '.') {
            ++pos;
            while (pos < s.size() && s[pos] >= '0' && s[pos] <= '9')
                ++pos, ++nDigits;
        }
        if (nDigits == 0)
            return;
        if (pos < s.size() && (s[pos] == 'e' || s[pos] == 'E')) {
            std::size_t e = pos + 1;
            if (e < s.size() && (s[e] == '+' || s[e] == '-'))
                ++e;
            if (e < s.size() && s[e] >= '0' && s[e] <= '9') {
                while (e < s.size() && s[e] >= '0' && s[e] <= '9')
                    ++e;
                pos = e;
            }
        }
        double value = 0.0;
        std::string text(s.substr(mantissa, pos - mantissa));
        if (!text.empty() && text.front() == '.')
            text.insert(text.begin(), '0');
        const auto [ptr, ec] = std::from_chars(text.data(), text.data() + text.size(), value);
        if (ec == std::errc::result_out_of_range)
            value = overflowsDouble(text) ? HUGE_VAL : 0.0; // from_chars leaves value unset
        else if (ec != std::errc())
            return;
        if (s[start] == '-')
            value = -value;
        out[i] = static_cast<float>(value);
    }
}

// A float loaded onto the x87 stack and stored or returned from there (FLD):
// the value is unchanged except that a signalling NaN comes back quiet, the
// invalid-operation exception being masked. Copies through integer
// registers keep the bits.
float throughX87(float v) {
    auto bits = std::bit_cast<std::uint32_t>(v);
    if ((bits & 0x7F800000u) == 0x7F800000u && (bits & 0x007FFFFFu) != 0)
        bits |= 0x00400000u;
    return std::bit_cast<float>(bits);
}

} // namespace

std::string_view variantTypeName(std::uint32_t type) {
    if (type < kVariantTypeCount)
        return kTypeNames[type];
    static thread_local std::string unknown;
    unknown = std::format("type{}", type);
    return unknown;
}

float VariantRotation::value(int i) const {
    return std::bit_cast<float>(words[static_cast<std::size_t>(i)]);
}

std::int32_t crtAtoi(std::string_view s) {
    std::size_t pos = 0;
    while (pos < s.size() && isSpace(s[pos]))
        ++pos;
    // The runtime stops at the terminating NUL; a string_view may hold one.
    const char sign = pos < s.size() ? s[pos] : '\0';
    if (sign == '-' || sign == '+')
        ++pos;
    std::uint32_t total = 0;
    while (pos < s.size() && s[pos] >= '0' && s[pos] <= '9') {
        total = total * 10u + static_cast<std::uint32_t>(s[pos] - '0');
        ++pos;
    }
    if (sign == '-')
        total = 0u - total;
    return static_cast<std::int32_t>(total);
}

std::int64_t ftol(double x) {
    if (!(x >= -9223372036854775808.0 && x < 9223372036854775808.0))
        return std::numeric_limits<std::int64_t>::min();
    return static_cast<std::int64_t>(x); // C++ float-to-integer conversion truncates
}

template <class T>
T Variant::scalar() const {
    static_assert(sizeof(T) <= 8 && std::is_trivially_copyable_v<T>);
    T v;
    std::memcpy(&v, m_scalar.data(), sizeof(T)); // the slot is little-endian, as on the Xbox
    return v;
}

template <class T>
void Variant::setScalar(T v) {
    // The original writes only sizeof(T) bytes of the slot.
    std::memcpy(m_scalar.data(), &v, sizeof(T));
}

template std::int8_t Variant::scalar<std::int8_t>() const;
template std::int16_t Variant::scalar<std::int16_t>() const;
template std::int32_t Variant::scalar<std::int32_t>() const;
template std::uint8_t Variant::scalar<std::uint8_t>() const;
template std::uint16_t Variant::scalar<std::uint16_t>() const;
template std::uint32_t Variant::scalar<std::uint32_t>() const;
template std::uint64_t Variant::scalar<std::uint64_t>() const;
template float Variant::scalar<float>() const;
template double Variant::scalar<double>() const;
template bool Variant::scalar<bool>() const;

Variant Variant::makeInt8(std::int8_t v) {
    Variant r;
    r.m_type = VariantType::Int8;
    r.setScalar(v);
    return r;
}
Variant Variant::makeInt16(std::int16_t v) {
    Variant r;
    r.m_type = VariantType::Int16;
    r.setScalar(v);
    return r;
}
Variant Variant::makeInt32(std::int32_t v) {
    Variant r;
    r.m_type = VariantType::Int32;
    r.setScalar(v);
    return r;
}
Variant Variant::makeUInt8(std::uint8_t v) {
    Variant r;
    r.m_type = VariantType::UInt8;
    r.setScalar(v);
    return r;
}
Variant Variant::makeUInt16(std::uint16_t v) {
    Variant r;
    r.m_type = VariantType::UInt16;
    r.setScalar(v);
    return r;
}
Variant Variant::makeUInt32(std::uint32_t v) {
    Variant r;
    r.m_type = VariantType::UInt32;
    r.setScalar(v);
    return r;
}
Variant Variant::makeFloat(float v) {
    Variant r;
    r.m_type = VariantType::Float;
    r.setScalar(v);
    return r;
}
Variant Variant::makeDouble(double v) {
    Variant r;
    r.m_type = VariantType::Double;
    r.setScalar(v);
    return r;
}
Variant Variant::makeString(std::string_view v) {
    Variant r;
    r.m_type = VariantType::String;
    r.m_string = std::string(v.substr(0, v.find('\0')));
    return r;
}
Variant Variant::makeVec2(Vec2 v) {
    Variant r;
    r.m_type = VariantType::Vec2;
    r.m_vec2 = v;
    return r;
}
Variant Variant::makeVec3(Vec3 v) {
    Variant r;
    r.m_type = VariantType::Vec3;
    r.m_vec3 = v;
    return r;
}
Variant Variant::makeColour(std::uint32_t argb) {
    Variant r;
    r.m_type = VariantType::Colour;
    r.m_colour = argb;
    return r;
}
Variant Variant::makeBlob(std::vector<std::byte> bytes) {
    Variant r;
    r.m_type = VariantType::Blob;
    r.m_blob = std::move(bytes);
    return r;
}
Variant Variant::makeRotation(VariantRotation rot) {
    Variant r;
    r.m_type = VariantType::Rotation;
    r.m_rotation = rot;
    return r;
}
Variant Variant::makeRect(std::array<std::uint32_t, 4> rect) {
    Variant r;
    r.m_type = VariantType::Rect;
    r.m_rect = rect;
    return r;
}
Variant Variant::makeBool(bool v) {
    Variant r;
    r.m_type = VariantType::Bool;
    r.setScalar(v);
    return r;
}

Variant Variant::fromPayload(VariantType type, std::span<const std::byte> payload) {
    Variant r;
    r.m_type = type;
    const auto copyTo = [&payload](void* dst, std::size_t size) {
        // An empty payload may have a null data pointer, which memcpy must not get.
        if (const std::size_t n = std::min(size, payload.size()); n != 0)
            std::memcpy(dst, payload.data(), n);
    };
    switch (type) {
    case VariantType::None:
        break;
    case VariantType::Int8:
    case VariantType::Int16:
    case VariantType::Int32:
    case VariantType::UInt8:
    case VariantType::UInt16:
    case VariantType::UInt32:
    case VariantType::Float:
    case VariantType::Double:
    case VariantType::Bool:
        copyTo(r.m_scalar.data(), r.m_scalar.size());
        break;
    case VariantType::String: {
        std::string_view text(reinterpret_cast<const char*>(payload.data()), payload.size());
        r.m_string = std::string(text.substr(0, text.find('\0')));
        break;
    }
    case VariantType::Vec2: {
        std::uint32_t w[2] = {};
        copyTo(w, sizeof(w));
        r.m_vec2 = Vec2{std::bit_cast<float>(w[0]), std::bit_cast<float>(w[1])};
        break;
    }
    case VariantType::Vec3: {
        std::uint32_t w[3] = {};
        copyTo(w, sizeof(w));
        r.m_vec3 = Vec3{std::bit_cast<float>(w[0]), std::bit_cast<float>(w[1]), std::bit_cast<float>(w[2])};
        break;
    }
    case VariantType::Colour:
        copyTo(&r.m_colour, sizeof(r.m_colour));
        break;
    case VariantType::Blob:
        r.m_blob.assign(payload.begin(), payload.end());
        break;
    case VariantType::Rotation: {
        std::uint32_t w[3] = {};
        copyTo(w, sizeof(w));
        r.m_rotation = VariantRotation::euler(w[0], w[1], w[2]);
        break;
    }
    case VariantType::Rect:
        copyTo(r.m_rect.data(), sizeof(r.m_rect));
        break;
    }
    return r;
}

// MA 0x0002a160 Variant::SizeOfType (a jump table over the 17 types).
std::uint32_t Variant::sizeOfType() const {
    switch (m_type) {
    case VariantType::None:
        return 0;
    case VariantType::Int8:
    case VariantType::UInt8:
    case VariantType::Bool:
        return 1;
    case VariantType::Int16:
    case VariantType::UInt16:
        return 2;
    case VariantType::Int32:
    case VariantType::UInt32:
    case VariantType::Float:
    case VariantType::Colour:
        return 4;
    case VariantType::Double:
    case VariantType::Vec2:
        return 8;
    case VariantType::String:
        return static_cast<std::uint32_t>(m_string.size());
    case VariantType::Vec3:
    case VariantType::Rotation:
        return 12;
    case VariantType::Blob:
        return static_cast<std::uint32_t>(m_blob.size());
    case VariantType::Rect:
        return 16;
    }
    // The original indexes its table without a bound check; the port's readers
    // reject unknown types before asking.
    return 0;
}

// MA 0x00022d00 (unnamed): free the blob, empty the string, type None.
void Variant::reset() {
    m_blob.clear();
    m_blob.shrink_to_fit();
    m_string.clear();
    m_type = VariantType::None;
}

// MA 0x0002a9c0 Variant::ConvertFrom. The original resets this variant, sets
// the type, and then dispatches on the source's type through one jump table
// per destination type; the source type is read after the reset, so a
// conversion in place (src is this) sees the new type and mostly leaves only
// the reset behind, as here. Where a destination type has no rule for a
// source type the slot keeps its previous bits. Several table entries share
// code that writes another slot (a scalar destination converted from a vector
// zeroes its own vector slot; anything converted from a rotation sets its own
// rotation to the euler (0, 0, 0)); the port keeps those writes.
void Variant::convertFrom(VariantType target, const Variant& src) {
    if (src.m_type == VariantType::None)
        return;
    if (target == src.m_type) {
        if (&src != this)
            *this = src;
        return;
    }
    reset();
    m_type = target;

    const VariantType from = src.m_type; // after the reset (see above)
    const auto zeroVec2 = [this] { m_vec2 = Vec2{}; };
    const auto zeroVec3 = [this] { m_vec3 = Vec3{}; };
    const auto zeroRotation = [this] { m_rotation = VariantRotation::euler(0, 0, 0); };
    const auto srcFloat = [&src] { return static_cast<double>(src.scalar<float>()); };
    const auto srcDouble = [&src] { return src.scalar<double>(); };

    switch (target) {
    case VariantType::None:
        return;

    case VariantType::Int8:
    case VariantType::UInt8:
        switch (from) {
        case VariantType::Int8:
        case VariantType::Int16:
        case VariantType::Int32:
        case VariantType::UInt8:
        case VariantType::UInt16:
        case VariantType::UInt32:
            setScalar(src.scalar<std::uint8_t>()); // the low byte
            return;
        case VariantType::Float:
            setScalar(static_cast<std::uint8_t>(ftol(srcFloat())));
            return;
        case VariantType::Double:
            setScalar(static_cast<std::uint8_t>(ftol(srcDouble())));
            return;
        case VariantType::String:
            setScalar(static_cast<std::uint8_t>(crtAtoi(src.m_string)));
            return;
        case VariantType::Vec2:
            zeroVec2();
            return;
        case VariantType::Vec3:
            zeroVec3();
            return;
        case VariantType::Colour:
            setScalar(std::uint8_t{0});
            return;
        case VariantType::Rotation:
            zeroRotation();
            return;
        default:
            return;
        }

    case VariantType::Int16:
    case VariantType::UInt16:
        switch (from) {
        case VariantType::Int8:
            setScalar(static_cast<std::int16_t>(src.scalar<std::int8_t>()));
            return;
        case VariantType::UInt8:
            setScalar(static_cast<std::uint16_t>(src.scalar<std::uint8_t>()));
            return;
        case VariantType::Int16:
        case VariantType::Int32:
        case VariantType::UInt16:
        case VariantType::UInt32:
            setScalar(src.scalar<std::uint16_t>()); // the low word
            return;
        case VariantType::Float:
            setScalar(static_cast<std::uint16_t>(ftol(srcFloat())));
            return;
        case VariantType::Double:
            setScalar(static_cast<std::uint16_t>(ftol(srcDouble())));
            return;
        case VariantType::String:
            setScalar(static_cast<std::uint16_t>(crtAtoi(src.m_string)));
            return;
        case VariantType::Vec2:
            zeroVec2();
            return;
        case VariantType::Vec3:
            zeroVec3();
            return;
        case VariantType::Colour:
            setScalar(std::uint16_t{0});
            return;
        case VariantType::Rotation:
            zeroRotation();
            return;
        default:
            return;
        }

    case VariantType::Int32:
    case VariantType::UInt32:
        switch (from) {
        case VariantType::Int8:
            setScalar(static_cast<std::int32_t>(src.scalar<std::int8_t>()));
            return;
        case VariantType::Int16:
            setScalar(static_cast<std::int32_t>(src.scalar<std::int16_t>()));
            return;
        case VariantType::UInt8:
            setScalar(static_cast<std::uint32_t>(src.scalar<std::uint8_t>()));
            return;
        case VariantType::UInt16:
            setScalar(static_cast<std::uint32_t>(src.scalar<std::uint16_t>()));
            return;
        case VariantType::Int32:
        case VariantType::UInt32:
        case VariantType::Colour: // reads the scalar slot, not the colour
            setScalar(src.scalar<std::uint32_t>());
            return;
        case VariantType::Float:
            setScalar(static_cast<std::uint32_t>(ftol(srcFloat())));
            return;
        case VariantType::Double:
            setScalar(static_cast<std::uint32_t>(ftol(srcDouble())));
            return;
        case VariantType::String:
            setScalar(crtAtoi(src.m_string));
            return;
        case VariantType::Vec2:
            zeroVec2();
            return;
        case VariantType::Vec3:
            zeroVec3();
            return;
        case VariantType::Rotation:
            zeroRotation();
            return;
        default:
            return;
        }

    case VariantType::Float:
        switch (from) {
        case VariantType::Int8:
            setScalar(static_cast<float>(src.scalar<std::int8_t>()));
            return;
        case VariantType::Int16:
            setScalar(static_cast<float>(src.scalar<std::int16_t>()));
            return;
        case VariantType::Int32:
            setScalar(static_cast<float>(src.scalar<std::int32_t>()));
            return;
        case VariantType::UInt8:
            setScalar(static_cast<float>(src.scalar<std::uint8_t>()));
            return;
        case VariantType::UInt16:
            setScalar(static_cast<float>(src.scalar<std::uint16_t>()));
            return;
        case VariantType::UInt32:
            // FILD plus 2^32 when the sign bit is set: exact in double, one
            // rounding to float at the store.
            setScalar(static_cast<float>(src.scalar<std::uint32_t>()));
            return;
        case VariantType::Double:
            setScalar(static_cast<float>(srcDouble()));
            return;
        case VariantType::String:
            setScalar(static_cast<float>(crtAtoi(src.m_string)));
            return;
        case VariantType::Vec2:
            zeroVec2();
            return;
        case VariantType::Vec3:
            zeroVec3();
            return;
        case VariantType::Colour:
            setScalar(std::uint32_t{0});
            return;
        case VariantType::Rotation:
            zeroRotation();
            return;
        default:
            return;
        }

    case VariantType::Double:
        switch (from) {
        case VariantType::Int8:
            setScalar(static_cast<double>(src.scalar<std::int8_t>()));
            return;
        case VariantType::Int16:
            setScalar(static_cast<double>(src.scalar<std::int16_t>()));
            return;
        case VariantType::Int32:
            setScalar(static_cast<double>(src.scalar<std::int32_t>()));
            return;
        case VariantType::UInt8:
            setScalar(static_cast<double>(src.scalar<std::uint8_t>()));
            return;
        case VariantType::UInt16:
            setScalar(static_cast<double>(src.scalar<std::uint16_t>()));
            return;
        case VariantType::UInt32:
            setScalar(static_cast<double>(src.scalar<std::uint32_t>()));
            return;
        case VariantType::Float:
            setScalar(srcFloat());
            return;
        case VariantType::String:
            setScalar(static_cast<double>(crtAtoi(src.m_string)));
            return;
        case VariantType::Vec2:
            zeroVec2();
            return;
        case VariantType::Vec3:
            zeroVec3();
            return;
        case VariantType::Colour:
            setScalar(std::uint64_t{0});
            return;
        case VariantType::Rotation:
            zeroRotation();
            return;
        default:
            return;
        }

    case VariantType::String: {
        // The original allocates the string object here when it has none; the
        // reset above left it empty.
        std::string text;
        switch (from) {
        case VariantType::Int8:
            text = std::format("{}", static_cast<int>(src.scalar<std::int8_t>()));
            break;
        case VariantType::Int16:
            text = std::format("{}", static_cast<int>(src.scalar<std::int16_t>()));
            break;
        case VariantType::Int32:
            text = std::format("{}", src.scalar<std::int32_t>());
            break;
        case VariantType::UInt8:
            text = std::format("{}", static_cast<unsigned>(src.scalar<std::uint8_t>()));
            break;
        case VariantType::UInt16:
            text = std::format("{}", static_cast<unsigned>(src.scalar<std::uint16_t>()));
            break;
        case VariantType::UInt32:
            text = std::format("{}", src.scalar<std::uint32_t>());
            break;
        case VariantType::Float:
        case VariantType::Double:
            // "%f" of the slot read as a float, for doubles too (the original
            // loads 4 bytes in both cases).
            text = formatFixed6(srcFloat());
            break;
        case VariantType::Vec2:
        case VariantType::Vec3: {
            // sprintf("%d, %d"[, "%d"]) with the components passed as doubles:
            // the integers printed are the 32-bit halves of the doubles
            // (x low, x high[, y low]).
            const auto x = std::bit_cast<std::uint64_t>(
                static_cast<double>(from == VariantType::Vec2 ? src.m_vec2.x : src.m_vec3.x));
            text = std::format("{}, {}", static_cast<std::int32_t>(x & 0xFFFFFFFFu),
                               static_cast<std::int32_t>(x >> 32));
            if (from == VariantType::Vec3) {
                const auto y = std::bit_cast<std::uint64_t>(static_cast<double>(src.m_vec3.y));
                text += std::format(", {}", static_cast<std::int32_t>(y & 0xFFFFFFFFu));
            }
            break;
        }
        case VariantType::Colour:
            text = std::format("#{:02X}{:02X}{:02X}", (src.m_colour >> 16) & 0xFFu,
                               (src.m_colour >> 8) & 0xFFu, src.m_colour & 0xFFu);
            break;
        case VariantType::Rotation:
            zeroRotation();
            return;
        default:
            return;
        }
        m_string = std::move(text);
        return;
    }

    case VariantType::Vec2:
        switch (from) {
        case VariantType::Int8:
        case VariantType::Int16:
        case VariantType::Int32:
        case VariantType::UInt8:
        case VariantType::UInt16:
        case VariantType::UInt32:
        case VariantType::Float:
        case VariantType::Double:
            zeroVec2();
            return;
        case VariantType::String: {
            float v[2] = {0.0f, 0.0f};
            scanFloats(src.m_string, v, 2);
            m_vec2 = Vec2{v[0], v[1]};
            return;
        }
        case VariantType::Vec3:
            // x moves through an integer register, y through the x87 stack.
            m_vec2 = Vec2{src.m_vec3.x, throughX87(src.m_vec3.y)};
            return;
        case VariantType::Rotation:
            zeroRotation();
            return;
        default:
            return;
        }

    case VariantType::Vec3:
        switch (from) {
        case VariantType::Int8:
        case VariantType::Int16:
        case VariantType::Int32:
        case VariantType::UInt8:
        case VariantType::UInt16:
        case VariantType::UInt32:
        case VariantType::Float:
        case VariantType::Double:
            zeroVec3();
            return;
        case VariantType::String: {
            float v[3] = {0.0f, 0.0f, 0.0f};
            scanFloats(src.m_string, v, 3);
            m_vec3 = Vec3{v[0], v[1], v[2]};
            return;
        }
        case VariantType::Vec2:
            m_vec3 = Vec3{src.m_vec2.x, throughX87(src.m_vec2.y), 0.0f}; // as above
            return;
        case VariantType::Rotation:
            zeroRotation();
            return;
        default:
            return;
        }

    case VariantType::Bool:
        switch (from) {
        case VariantType::Int8:
        case VariantType::UInt8:
            setScalar(src.scalar<std::uint8_t>() != 0);
            return;
        case VariantType::Int16:
        case VariantType::UInt16:
            setScalar(src.scalar<std::uint16_t>() != 0);
            return;
        case VariantType::Int32:
        case VariantType::UInt32:
            setScalar(src.scalar<std::uint32_t>() != 0);
            return;
        case VariantType::Float:
            setScalar(src.scalar<float>() != 0.0f); // NaN gives true
            return;
        case VariantType::Double:
            setScalar(src.scalar<double>() != 0.0);
            return;
        default:
            return;
        }

    case VariantType::Colour:
    case VariantType::Blob:
    case VariantType::Rotation:
    case VariantType::Rect:
        break;
    }
    // Colour, blob, rotation and rect destinations (and codes above 16) have
    // no conversion: the original resets again, leaving None.
    reset();
}

template <class T>
T Variant::convertedScalar(VariantType type) const {
    if (m_type == type)
        return scalar<T>();
    // A temporary converted from this. The original reads the temporary's
    // uninitialised scalar when no rule wrote it, and recurses without end
    // when this is None; the port gives the zeroed slot.
    Variant tmp;
    tmp.convertFrom(type, *this);
    return tmp.scalar<T>();
}

std::int32_t Variant::asInt32() const {
    return convertedScalar<std::int32_t>(VariantType::Int32);
}

std::uint32_t Variant::asUInt32() const {
    return convertedScalar<std::uint32_t>(VariantType::UInt32);
}

std::uint8_t Variant::asUInt8() const {
    return convertedScalar<std::uint8_t>(VariantType::UInt8);
}

float Variant::asFloat() const {
    // The result is returned on the x87 stack.
    return throughX87(convertedScalar<float>(VariantType::Float));
}

bool Variant::asBool() const {
    return convertedScalar<std::uint8_t>(VariantType::Bool) != 0;
}

Vec3 Variant::asVec3() const {
    if (m_type == VariantType::Vec3)
        return m_vec3;
    // The original converts into a static scratch value, so sources without a
    // rule (colour, blob, rect, bool, None) return whatever vector the scratch
    // held from an earlier call; the port returns zeros.
    Variant tmp;
    tmp.convertFrom(VariantType::Vec3, *this);
    return tmp.m_vec3;
}

std::string Variant::asString() const {
    if (m_type == VariantType::None)
        return {};
    if (m_type == VariantType::String)
        return m_string;
    Variant tmp;
    tmp.convertFrom(VariantType::String, *this);
    return tmp.m_string;
}

std::uint32_t Variant::asColour() const {
    if (m_type == VariantType::Colour)
        return m_colour;
    // The original converts to colour, which always yields None, and then
    // recurses without end; the port returns 0.
    return 0;
}

} // namespace ma::moe
