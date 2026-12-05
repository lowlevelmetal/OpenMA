#include "render/ShaderCompiler.h"

#include <glslang/Include/glslang_c_interface.h>
#include <glslang/Public/resource_limits_c.h>
#include <memory>
#include <mutex>

namespace ma::render {
namespace {

void initGlslang() {
    // glslang keeps process-wide tables: set up once, kept for the
    // program's lifetime.
    static std::once_flag once;
    std::call_once(once, [] { glslang_initialize_process(); });
}

struct ShaderDeleter {
    void operator()(glslang_shader_t* s) const { glslang_shader_delete(s); }
};
struct ProgramDeleter {
    void operator()(glslang_program_t* p) const { glslang_program_delete(p); }
};
using ShaderPtr = std::unique_ptr<glslang_shader_t, ShaderDeleter>;
using ProgramPtr = std::unique_ptr<glslang_program_t, ProgramDeleter>;

std::string shaderLog(glslang_shader_t* shader) {
    std::string text = glslang_shader_get_info_log(shader);
    const char* debug = glslang_shader_get_info_debug_log(shader);
    if (debug && *debug)
        text += debug;
    return text;
}

glslang_stage_t toGlslang(ShaderStage stage) {
    return stage == ShaderStage::Vertex ? GLSLANG_STAGE_VERTEX : GLSLANG_STAGE_FRAGMENT;
}

// Parses and links one stage. The shader must outlive the program.
ProgramPtr build(ShaderStage stage, const std::string& source, bool vulkan, ShaderPtr& shader,
                 std::string* error) {
    initGlslang();
    glslang_input_t input{};
    input.language = GLSLANG_SOURCE_GLSL;
    input.stage = toGlslang(stage);
    if (vulkan) {
        input.client = GLSLANG_CLIENT_VULKAN;
        input.client_version = GLSLANG_TARGET_VULKAN_1_1;
        input.target_language = GLSLANG_TARGET_SPV;
        input.target_language_version = GLSLANG_TARGET_SPV_1_3;
    } else {
        input.client = GLSLANG_CLIENT_OPENGL;
        input.client_version = GLSLANG_TARGET_OPENGL_450;
        input.target_language = GLSLANG_TARGET_NONE;
    }
    input.code = source.c_str();
    input.default_version = vulkan ? 450 : 330;
    input.default_profile = vulkan ? GLSLANG_NO_PROFILE : GLSLANG_CORE_PROFILE;
    int messages = GLSLANG_MSG_DEFAULT_BIT;
    if (vulkan)
        messages |= GLSLANG_MSG_SPV_RULES_BIT | GLSLANG_MSG_VULKAN_RULES_BIT;
    input.messages = static_cast<glslang_messages_t>(messages);
    input.resource = glslang_default_resource();

    shader.reset(glslang_shader_create(&input));
    if (!shader) {
        if (error)
            *error = "glslang: cannot create a shader";
        return nullptr;
    }
    if (!glslang_shader_preprocess(shader.get(), &input) || !glslang_shader_parse(shader.get(), &input)) {
        if (error)
            *error = shaderLog(shader.get());
        return nullptr;
    }
    ProgramPtr linked(glslang_program_create());
    glslang_program_add_shader(linked.get(), shader.get());
    if (!glslang_program_link(linked.get(), messages)) {
        if (error)
            *error = glslang_program_get_info_log(linked.get());
        return nullptr;
    }
    return linked;
}

} // namespace

std::optional<std::vector<std::uint32_t>> compileSpirv(ShaderStage stage, const std::string& source,
                                                       std::string* error) {
    ShaderPtr shader;
    ProgramPtr linked = build(stage, source, true, shader, error);
    if (!linked)
        return std::nullopt;
    glslang_program_SPIRV_generate(linked.get(), toGlslang(stage));
    std::vector<std::uint32_t> words(glslang_program_SPIRV_get_size(linked.get()));
    if (words.empty()) {
        if (error)
            *error = "glslang: no SPIR-V generated";
        return std::nullopt;
    }
    glslang_program_SPIRV_get(linked.get(), words.data());
    return words;
}

bool checkGlsl(ShaderStage stage, const std::string& source, std::string* error) {
    ShaderPtr shader;
    return build(stage, source, false, shader, error) != nullptr;
}

} // namespace ma::render
