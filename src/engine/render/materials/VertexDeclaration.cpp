#include "engine/render/materials/VertexDeclaration.h"

#include "core/Crc32.h"

#include <cstring>
#include <span>

namespace ma::engine {

namespace {

constexpr std::uint32_t kStream0 = 0x20000000; // D3DVSD_STREAM(0)
constexpr std::uint32_t kEnd = 0xffffffffu;    // D3DVSD_END

constexpr std::uint32_t reg(std::uint32_t reg, std::uint32_t type) {
    return 0x40000000u | type << 16 | reg;
}

} // namespace

// MA 0x0003e370 FVFToVertexDeclaration
bool fvfToVertexDeclaration(std::uint32_t fvf, std::uint32_t* declaration) {
    std::uint32_t* out = declaration;
    *out++ = kStream0;
    if ((fvf & 0x1) != 0)
        *out++ = (fvf & 0x20) == 0 ? reg(0, 0x32) : reg(0, 0x42);
    if ((fvf & 0x4) != 0)
        *out++ = reg(1, 0x12);
    if ((fvf & 0x2) != 0)
        *out++ = reg(2, 0x32);
    if ((fvf & 0x8) != 0)
        *out++ = reg(3, 0x40);
    if ((fvf & 0x10) != 0)
        *out++ = reg(4, 0x40);
    if ((fvf & 0x1000) != 0)
        *out++ = reg(9, 0x22);
    if ((fvf & 0x2000) != 0)
        *out++ = reg(10, 0x22);
    if ((fvf & 0x4000) != 0)
        *out++ = reg(11, 0x22);
    if ((fvf & 0x8000) != 0)
        *out++ = reg(12, 0x22);
    *out = kEnd;
    return true;
}

// MA 0x0003e420 HashVertexShader (MA 0x0001c210 Crc32::HashBuf)
std::uint32_t hashVertexShader(const std::uint32_t* declaration, const std::uint32_t* function) {
    std::size_t words = 0;
    while (declaration[words] != kEnd)
        ++words;
    std::uint16_t instructions = 0;
    std::memcpy(&instructions, reinterpret_cast<const std::byte*>(function) + 2, sizeof(instructions));
    const std::uint32_t crc = crc32::update(std::as_bytes(std::span(declaration, words + 1)), crc32::kSeed);
    return crc32::update(std::as_bytes(std::span(function, (static_cast<std::size_t>(instructions) * 4 + 1))),
                         crc);
}

// MA 0x0003ae00 D3DFormatToString
std::string_view d3dFormatName(std::int32_t format) {
    if (format == 0x7fffffff)
        return "D3DFMT_FORCE_DWORD";
    switch (format) {
    case 0x00:
        return "D3DFMT_L8";
    case 0x01:
        return "D3DFMT_AL8";
    case 0x02:
        return "D3DFMT_A1R5G5B5";
    case 0x03:
        return "D3DFMT_X1R5G5B5";
    case 0x04:
        return "D3DFMT_A4R4G4B4";
    case 0x05:
        return "D3DFMT_R5G6B5";
    case 0x06:
        return "D3DFMT_A8R8G8B8";
    case 0x07:
        return "D3DFMT_X8R8G8B8";
    case 0x0b:
        return "D3DFMT_P8";
    case 0x0c:
        return "D3DFMT_DXT1";
    case 0x0e:
        return "D3DFMT_DXT3";
    case 0x0f:
        return "D3DFMT_DXT5";
    case 0x10:
        return "D3DFMT_LIN_A1R5G5B5";
    case 0x11:
        return "D3DFMT_LIN_R5G6B5";
    case 0x12:
        return "D3DFMT_LIN_A8R8G8B8";
    case 0x13:
        return "D3DFMT_LIN_L8";
    case 0x16:
        return "D3DFMT_LIN_R8B8";
    case 0x17:
        return "D3DFMT_LIN_G8B8";
    case 0x19:
        return "D3DFMT_A8";
    case 0x1a:
        return "D3DFMT_A8L8";
    case 0x1b:
        return "D3DFMT_LIN_AL8";
    case 0x1c:
        return "D3DFMT_LIN_X1R5G5B5";
    case 0x1d:
        return "D3DFMT_LIN_A4R4G4B4";
    case 0x1e:
        return "D3DFMT_LIN_X8R8G8B8";
    case 0x1f:
        return "D3DFMT_LIN_A8";
    case 0x20:
        return "D3DFMT_LIN_A8L8";
    case 0x24:
        return "D3DFMT_YUY2";
    case 0x25:
        return "D3DFMT_UYVY";
    case 0x27:
        return "D3DFMT_R6G5B5";
    case 0x28:
        return "D3DFMT_G8B8";
    case 0x29:
        return "D3DFMT_R8B8";
    case 0x2a:
        return "D3DFMT_D24S8";
    case 0x2b:
        return "D3DFMT_F24S8";
    case 0x2c:
        return "D3DFMT_D16_LOCKABLE";
    case 0x2d:
        return "D3DFMT_F16";
    case 0x2e:
        return "D3DFMT_LIN_D24S8";
    case 0x2f:
        return "D3DFMT_LIN_F24S8";
    case 0x30:
        return "D3DFMT_LIN_D16";
    case 0x31:
        return "D3DFMT_LIN_F16";
    case 0x32:
        return "D3DFMT_L16";
    case 0x33:
        return "D3DFMT_V16U16";
    case 0x35:
        return "D3DFMT_LIN_L16";
    case 0x36:
        return "D3DFMT_LIN_V16U16";
    case 0x37:
        return "D3DFMT_LIN_R6G5B5";
    case 0x38:
        return "D3DFMT_R5G5B5A1";
    case 0x39:
        return "D3DFMT_R4G4B4A4";
    case 0x3a:
        return "D3DFMT_A8B8G8R8";
    case 0x3b:
        return "D3DFMT_B8G8R8A8";
    case 0x3c:
        return "D3DFMT_R8G8B8A8";
    case 0x3d:
        return "D3DFMT_LIN_R5G5B5A1";
    case 0x3e:
        return "D3DFMT_LIN_R4G4B4A4";
    case 0x3f:
        return "D3DFMT_LIN_A8B8G8R8";
    case 0x40:
        return "D3DFMT_LIN_B8G8R8A8";
    case 0x41:
        return "D3DFMT_LIN_R8G8B8A8";
    case 100:
        return "D3DFMT_VERTEXDATA";
    case 0x65:
        return "D3DFMT_INDEX16";
    case -1:
        return "D3DFMT_UNKNOWN";
    default:
        return "?";
    }
}

} // namespace ma::engine
