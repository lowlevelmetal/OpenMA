#include "render/ShaderSource.h"

#include "render/ShaderBlobs.h"

#include <format>

namespace ma::render {

std::string assembleShaderSource(Backend backend, ShaderStage stage, const ShaderDesc& desc) {
    std::string s = backend == Backend::OpenGL ? shaders::prelude_gl_glsl : shaders::prelude_vk_glsl;
    if (stage == ShaderStage::Vertex) {
        s += "#define MA_VERTEX 1\n#define MA_STANDARD_INPUTS 1\n";
    } else {
        s += "#define MA_FRAGMENT 1\n";
        for (std::uint32_t i = 0; i < kMaxTextureStages; ++i) {
            if (desc.textures[i] == TextureKind::Tex2D)
                s += std::format("TEXTURE_2D({0}) maTex{0};\n", i);
            else if (desc.textures[i] == TextureKind::Cube)
                s += std::format("TEXTURE_CUBE({0}) maTex{0};\n", i);
        }
    }
    s += shaders::prelude_common_glsl;
    s += "\n#line 1\n";
    s += stage == ShaderStage::Vertex ? desc.vertexSource : desc.fragmentSource;
    s += '\n';
    return s;
}

std::uint64_t shaderHash(const ShaderDesc& desc) {
    // FNV-1a over the sources and texture kinds.
    std::uint64_t h = 0xcbf29ce484222325ull;
    auto mix = [&h](const void* data, std::size_t size) {
        const auto* p = static_cast<const unsigned char*>(data);
        for (std::size_t i = 0; i < size; ++i) {
            h ^= p[i];
            h *= 0x100000001b3ull;
        }
    };
    mix(desc.vertexSource.data(), desc.vertexSource.size());
    const char sep = 0;
    mix(&sep, 1);
    mix(desc.fragmentSource.data(), desc.fragmentSource.size());
    mix(desc.textures.data(), desc.textures.size());
    return h;
}

} // namespace ma::render
