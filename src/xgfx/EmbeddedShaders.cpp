#include "xgfx/EmbeddedShaders.h"

#include "core/File.h"
#include "xgfx/Xbe.h"

#include <cstring>
#include <format>

namespace ma::xgfx {

namespace {

bool fail(std::string* error, std::string message) {
    if (error)
        *error = std::move(message);
    return false;
}

std::optional<std::uint32_t> expectedCount(std::uint32_t address) {
    for (const EmbeddedVertexProgram& p : kEmbeddedVertexPrograms)
        if (p.address == address)
            return p.instructions;
    return std::nullopt;
}

} // namespace

std::optional<std::vector<std::uint32_t>>
loadEmbeddedVertexProgramWords(const XbeImage& xbe, std::uint32_t address, std::string* error) {
    const auto header = xbe.read(address, 4);
    if (header.empty()) {
        fail(error, std::format("0x{:08x} is not in the executable's data", address));
        return std::nullopt;
    }
    const auto type = loadLE<std::uint16_t>(header.data());
    const auto count = loadLE<std::uint16_t>(header.data() + 2);
    if (type != kVertexProgramType) {
        fail(error, std::format("0x{:08x}: header type 0x{:04x} is not a vertex program", address, type));
        return std::nullopt;
    }
    if (const auto want = expectedCount(address); want && *want != count) {
        fail(error, std::format("0x{:08x}: {} instructions, expected {}", address, count, *want));
        return std::nullopt;
    }
    const auto bytes = xbe.read(address, 4 + std::size_t{count} * 16);
    if (bytes.empty()) {
        fail(error, std::format("0x{:08x}: program runs past the executable's data", address));
        return std::nullopt;
    }
    std::vector<std::uint32_t> words(bytes.size() / 4);
    for (std::size_t i = 0; i < words.size(); ++i)
        words[i] = loadLE<std::uint32_t>(bytes.data() + i * 4);
    return words;
}

std::optional<nv2a::VertexProgram> loadEmbeddedVertexProgram(const XbeImage& xbe, std::uint32_t address,
                                                             std::string* error) {
    const auto words = loadEmbeddedVertexProgramWords(xbe, address, error);
    if (!words)
        return std::nullopt;
    std::string e;
    auto p = nv2a::parseVertexProgram(std::span<const std::uint32_t>(*words), &e);
    if (!p)
        fail(error, std::format("0x{:08x}: {}", address, e));
    return p;
}

std::optional<std::vector<std::uint32_t>> loadEmbeddedDeclaration(const XbeImage& xbe, std::uint32_t address,
                                                                  std::string* error) {
    std::vector<std::uint32_t> tokens;
    for (std::uint32_t i = 0; i < 32; ++i) {
        const auto b = xbe.read(address + i * 4, 4);
        if (b.empty())
            break;
        tokens.push_back(loadLE<std::uint32_t>(b.data()));
        if (tokens.back() == D3DVSD_END)
            return tokens;
    }
    fail(error, std::format("0x{:08x}: no D3DVSD_END within 32 tokens", address));
    return std::nullopt;
}

std::optional<D3DPIXELSHADERDEF> loadEmbeddedPixelShader(const XbeImage& xbe, std::uint32_t address,
                                                         std::string* error) {
    const auto bytes = xbe.read(address, sizeof(D3DPIXELSHADERDEF));
    if (bytes.empty()) {
        fail(error, std::format("0x{:08x} is not in the executable's data", address));
        return std::nullopt;
    }
    D3DPIXELSHADERDEF def;
    std::uint32_t* d = &def.PSAlphaInputs[0];
    for (std::size_t i = 0; i < sizeof(def) / 4; ++i) {
        const std::uint32_t v = loadLE<std::uint32_t>(bytes.data() + i * 4);
        std::memcpy(reinterpret_cast<std::byte*>(d) + i * 4, &v, 4);
    }
    for (const EmbeddedPixelShader& p : kEmbeddedPixelShaders) {
        if (p.address == address && (def.PSCombinerCount & 0xFF) != p.combiners) {
            fail(error, std::format("0x{:08x}: {} combiner stages, expected {}", address,
                                    def.PSCombinerCount & 0xFF, p.combiners));
            return std::nullopt;
        }
    }
    if ((def.PSCombinerCount & 0xFF) == 0 || (def.PSCombinerCount & 0xFF) > 8) {
        fail(error, std::format("0x{:08x}: not a pixel shader definition", address));
        return std::nullopt;
    }
    return def;
}

} // namespace ma::xgfx
