#pragma once

// The C runtime's sscanf as the original's text readers use it (IniFile::Scan
// and every .mesh/.mat/.node/.mgFont reader pass a value string and a scanf
// format). OpenMA replaces the Xbox C runtime, so this is its own scanner:
// the same results on every platform, whatever the host's sscanf does, with
// type-checked targets instead of varargs.
//
// Conversions: %d %i %u %x %o (with the h length for 16-bit targets), %f %e
// %g (l for double), %s, %c, %[set] and %[^set], %%, '*' suppression and field
// widths. Whitespace in the format skips any whitespace in the input; other
// characters must match. The result is the number of targets assigned, or -1
// when the input ran out before anything was converted (so an empty value
// gives -1, which the original's "Scan(...) != 0" tests take as success).
//
// Numbers follow the 2002 Microsoft C runtime (inferred from its documented
// behaviour): integers accumulate in 32 bits and wrap, %x accepts an optional
// "0x"; floats take an optional sign, digits, '.', digits and an exponent
// (no "inf", "nan" or hex floats) and are rounded once to the target type.

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace ma::fmt {

class ScanTarget {
public:
    enum class Kind : std::uint8_t { Int, UInt, Short, UShort, Float, Double, String, Char };

    ScanTarget(int* p) : m_kind(Kind::Int), m_ptr(p) {}
    ScanTarget(unsigned* p) : m_kind(Kind::UInt), m_ptr(p) {}
    ScanTarget(short* p) : m_kind(Kind::Short), m_ptr(p) {}
    ScanTarget(unsigned short* p) : m_kind(Kind::UShort), m_ptr(p) {}
    ScanTarget(float* p) : m_kind(Kind::Float), m_ptr(p) {}
    ScanTarget(double* p) : m_kind(Kind::Double), m_ptr(p) {}
    ScanTarget(std::string* p) : m_kind(Kind::String), m_ptr(p) {}
    ScanTarget(char* p) : m_kind(Kind::Char), m_ptr(p) {}

    Kind kind() const { return m_kind; }
    void* pointer() const { return m_ptr; }

private:
    Kind m_kind;
    void* m_ptr;
};

// The scanner. A conversion whose target has the wrong kind (%d into a float,
// %hd into an int, ...) stops the scan as a matching failure.
int scanValues(std::string_view input, std::string_view format, std::span<const ScanTarget> targets);

template <class... T>
int scan(std::string_view input, std::string_view format, T*... targets) {
    const std::array<ScanTarget, sizeof...(T)> list{ScanTarget(targets)...};
    return scanValues(input, format, list);
}

} // namespace ma::fmt
