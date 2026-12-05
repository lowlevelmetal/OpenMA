#include "fmt/Scan.h"

#include <charconv>
#include <initializer_list>
#include <limits>
#include <string>
#include <utility>

namespace ma::fmt {
namespace {

// The "C" locale's isspace: tab, line feed, vertical tab, form feed, carriage
// return and space.
bool isSpace(char c) {
    return c == ' ' || (c >= '\t' && c <= '\r');
}

bool isDigit(char c) {
    return c >= '0' && c <= '9';
}

int digitValue(char c) {
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return 99;
}

class Cursor {
public:
    explicit Cursor(std::string_view s) : m_s(s) {}

    bool atEnd() const { return m_pos >= m_s.size(); }
    char peek(std::size_t ahead = 0) const { return m_pos + ahead < m_s.size() ? m_s[m_pos + ahead] : '\0'; }
    bool has(std::size_t ahead) const { return m_pos + ahead < m_s.size(); }
    void advance(std::size_t n = 1) { m_pos += n; }
    void skipSpace() {
        while (!atEnd() && isSpace(m_s[m_pos]))
            ++m_pos;
    }
    std::size_t pos() const { return m_pos; }

private:
    std::string_view m_s;
    std::size_t m_pos = 0;
};

enum class Length : std::uint8_t { None, Short, Long };

// An integer conversion; `base` 0 detects it as %i does. Returns false when no
// digit was read.
bool readInteger(Cursor& in, std::size_t width, int base, std::uint32_t& out) {
    std::size_t used = 0;
    auto room = [&] { return width == 0 || used < width; };
    bool negative = false;
    if (room() && (in.peek() == '+' || in.peek() == '-') && in.has(0)) {
        negative = in.peek() == '-';
        in.advance();
        ++used;
    }
    const bool hexPrefix = in.peek() == '0' && (in.peek(1) == 'x' || in.peek(1) == 'X') &&
                           digitValue(in.peek(2)) < 16 && (width == 0 || used + 2 < width);
    if (base == 0)
        base = hexPrefix ? 16 : (in.peek() == '0' ? 8 : 10);
    if (base == 16 && hexPrefix) {
        in.advance(2);
        used += 2;
    }
    std::uint32_t value = 0;
    bool any = false;
    while (room() && !in.atEnd() && digitValue(in.peek()) < base) {
        value = value * static_cast<std::uint32_t>(base) + static_cast<std::uint32_t>(digitValue(in.peek()));
        in.advance();
        ++used;
        any = true;
    }
    if (!any)
        return false;
    out = negative ? 0u - value : value;
    return true;
}

// A floating-point conversion: [sign] digits [. digits] [e [sign] digits].
bool readFloat(Cursor& in, std::size_t width, double& asDouble, float& asFloat) {
    std::string text;
    std::size_t used = 0;
    auto room = [&] { return width == 0 || used < width; };
    bool negative = false;
    if (room() && !in.atEnd() && (in.peek() == '+' || in.peek() == '-')) {
        negative = in.peek() == '-';
        in.advance();
        ++used;
    }
    bool digits = false;
    while (room() && !in.atEnd() && isDigit(in.peek())) {
        text += in.peek();
        in.advance();
        ++used;
        digits = true;
    }
    if (room() && !in.atEnd() && in.peek() == '.') {
        text += '.';
        in.advance();
        ++used;
        while (room() && !in.atEnd() && isDigit(in.peek())) {
            text += in.peek();
            in.advance();
            ++used;
            digits = true;
        }
    }
    if (!digits)
        return false;
    if (room() && (in.peek() == 'e' || in.peek() == 'E')) {
        // The exponent is taken only when a digit follows its sign.
        const bool signed_ = in.peek(1) == '+' || in.peek(1) == '-';
        const std::size_t need = signed_ ? 3 : 2;
        if (isDigit(in.peek(signed_ ? 2 : 1)) && (width == 0 || used + need <= width)) {
            text += 'e';
            if (signed_)
                text += in.peek(1);
            in.advance(need - 1);
            used += need - 1;
            while (room() && !in.atEnd() && isDigit(in.peek())) {
                text += in.peek();
                in.advance();
                ++used;
            }
        }
    }
    const char* first = text.data();
    const char* last = text.data() + text.size();
    double d = 0.0;
    if (std::from_chars(first, last, d).ec == std::errc::result_out_of_range)
        d = (text.find("e-") != std::string::npos) ? 0.0 : std::numeric_limits<double>::infinity();
    float f = 0.0f;
    if (std::from_chars(first, last, f).ec == std::errc::result_out_of_range)
        f = static_cast<float>(d);
    asDouble = negative ? -d : d;
    asFloat = negative ? -f : f;
    return true;
}

// A %[...] scanset starting after the '['. Returns the position after ']'
// (or the end of the format when it is unterminated).
std::size_t parseScanset(std::string_view format, std::size_t at, bool (&set)[256]) {
    bool negate = false;
    if (at < format.size() && format[at] == '^') {
        negate = true;
        ++at;
    }
    bool member[256] = {};
    bool first = true;
    while (at < format.size() && (format[at] != ']' || first)) {
        const auto c = static_cast<unsigned char>(format[at]);
        if (at + 2 < format.size() && format[at + 1] == '-' && format[at + 2] != ']') {
            // A range a-z (in either order, as the Microsoft runtime takes it).
            unsigned char lo = c;
            unsigned char hi = static_cast<unsigned char>(format[at + 2]);
            if (lo > hi)
                std::swap(lo, hi);
            for (unsigned v = lo; v <= hi; ++v)
                member[v] = true;
            at += 3;
        } else {
            member[c] = true;
            ++at;
        }
        first = false;
    }
    for (int i = 0; i < 256; ++i)
        set[i] = negate ? !member[i] : member[i];
    if (at < format.size())
        ++at; // the ']'
    return at;
}

} // namespace

int scanValues(std::string_view input, std::string_view format, std::span<const ScanTarget> targets) {
    Cursor in(input);
    std::size_t next = 0; // next target
    int assigned = 0;
    bool converted = false; // any conversion matched, assigned or not
    bool inputFailure = false;

    auto target = [&](std::initializer_list<ScanTarget::Kind> kinds) -> const ScanTarget* {
        if (next >= targets.size())
            return nullptr;
        for (auto k : kinds)
            if (targets[next].kind() == k)
                return &targets[next];
        return nullptr;
    };

    std::size_t f = 0;
    while (f < format.size()) {
        const char fc = format[f];
        if (isSpace(fc)) {
            while (f < format.size() && isSpace(format[f]))
                ++f;
            in.skipSpace();
            continue;
        }
        if (fc != '%' || (f + 1 < format.size() && format[f + 1] == '%')) {
            if (fc == '%') {
                ++f; // "%%" matches one '%' after any whitespace
                in.skipSpace();
            }
            if (in.atEnd()) {
                inputFailure = true;
                break;
            }
            if (in.peek() != fc)
                break;
            in.advance();
            ++f;
            continue;
        }

        // A conversion: %[*][width][h|l]type
        ++f;
        bool suppress = false;
        if (f < format.size() && format[f] == '*') {
            suppress = true;
            ++f;
        }
        std::size_t width = 0;
        while (f < format.size() && isDigit(format[f]))
            width = width * 10 + static_cast<std::size_t>(format[f++] - '0');
        Length length = Length::None;
        if (f < format.size() && (format[f] == 'h' || format[f] == 'l' || format[f] == 'L')) {
            length = format[f] == 'h' ? Length::Short : Length::Long;
            ++f;
        }
        if (f >= format.size())
            break;
        const char conv = format[f++];

        bool ok = true;
        switch (conv) {
        case 'd':
        case 'i':
        case 'u':
        case 'x':
        case 'X':
        case 'o': {
            const ScanTarget* t = nullptr;
            if (!suppress) {
                t = length == Length::Short ? target({ScanTarget::Kind::Short, ScanTarget::Kind::UShort})
                                            : target({ScanTarget::Kind::Int, ScanTarget::Kind::UInt});
                if (!t) {
                    ok = false;
                    break;
                }
            }
            in.skipSpace();
            if (in.atEnd()) {
                inputFailure = true;
                ok = false;
                break;
            }
            const int base = conv == 'd' || conv == 'u' ? 10 : conv == 'i' ? 0 : conv == 'o' ? 8 : 16;
            std::uint32_t value = 0;
            if (!readInteger(in, width, base, value)) {
                ok = false;
                break;
            }
            converted = true;
            if (t) {
                switch (t->kind()) {
                case ScanTarget::Kind::Int:
                    *static_cast<int*>(t->pointer()) = static_cast<int>(value);
                    break;
                case ScanTarget::Kind::UInt:
                    *static_cast<unsigned*>(t->pointer()) = value;
                    break;
                case ScanTarget::Kind::Short:
                    *static_cast<short*>(t->pointer()) =
                        static_cast<short>(static_cast<std::uint16_t>(value));
                    break;
                default:
                    *static_cast<unsigned short*>(t->pointer()) = static_cast<std::uint16_t>(value);
                    break;
                }
                ++next;
                ++assigned;
            }
            break;
        }
        case 'f':
        case 'e':
        case 'E':
        case 'g':
        case 'G': {
            const ScanTarget* t = nullptr;
            if (!suppress) {
                t = target({length == Length::Long ? ScanTarget::Kind::Double : ScanTarget::Kind::Float});
                if (!t) {
                    ok = false;
                    break;
                }
            }
            in.skipSpace();
            if (in.atEnd()) {
                inputFailure = true;
                ok = false;
                break;
            }
            double d = 0.0;
            float fl = 0.0f;
            if (!readFloat(in, width, d, fl)) {
                ok = false;
                break;
            }
            converted = true;
            if (t) {
                if (t->kind() == ScanTarget::Kind::Double)
                    *static_cast<double*>(t->pointer()) = d;
                else
                    *static_cast<float*>(t->pointer()) = fl;
                ++next;
                ++assigned;
            }
            break;
        }
        case 's':
        case '[':
        case 'c': {
            bool set[256] = {};
            if (conv == '[') {
                f = parseScanset(format, f, set);
            } else if (conv == 's') {
                for (int i = 0; i < 256; ++i)
                    set[i] = !isSpace(static_cast<char>(i)) && i != 0;
            } else {
                for (bool& b : set)
                    b = true;
            }
            const ScanTarget* t = nullptr;
            if (!suppress) {
                t = conv == 'c' && width <= 1 ? target({ScanTarget::Kind::Char, ScanTarget::Kind::String})
                                              : target({ScanTarget::Kind::String});
                if (!t) {
                    ok = false;
                    break;
                }
            }
            if (conv == 's')
                in.skipSpace();
            if (in.atEnd()) {
                inputFailure = true;
                ok = false;
                break;
            }
            const std::size_t limit = conv == 'c' && width == 0 ? 1 : width;
            std::string text;
            while (!in.atEnd() && (limit == 0 || text.size() < limit) &&
                   set[static_cast<unsigned char>(in.peek())]) {
                text += in.peek();
                in.advance();
            }
            if (text.empty()) {
                ok = false;
                break;
            }
            converted = true;
            if (t) {
                if (t->kind() == ScanTarget::Kind::Char)
                    *static_cast<char*>(t->pointer()) = text[0];
                else
                    *static_cast<std::string*>(t->pointer()) = std::move(text);
                ++next;
                ++assigned;
            }
            break;
        }
        case 'n': {
            if (!suppress) {
                const ScanTarget* t = target({ScanTarget::Kind::Int});
                if (!t) {
                    ok = false;
                    break;
                }
                *static_cast<int*>(t->pointer()) = static_cast<int>(in.pos());
                ++next;
            }
            break;
        }
        default:
            ok = false;
            break;
        }
        if (!ok)
            break;
    }
    if (inputFailure && assigned == 0 && !converted)
        return -1;
    return assigned;
}

} // namespace ma::fmt
