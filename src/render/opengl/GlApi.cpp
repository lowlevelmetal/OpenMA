// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#include "render/opengl/GlApi.h"

#include <SDL3/SDL_video.h>

namespace ma::render::gl {

bool Api::load(std::string* missing) {
    bool ok = true;
    auto get = [&](auto& fn, const char* name, bool required) {
        fn = reinterpret_cast<std::remove_reference_t<decltype(fn)>>(SDL_GL_GetProcAddress(name));
        if (!fn && required) {
            ok = false;
            if (missing) {
                if (!missing->empty())
                    *missing += ", ";
                *missing += name;
            }
        }
    };
#define MA_GL_LOAD(ret, name, params) get(name, "gl" #name, true);
    MA_GL_FUNCTIONS(MA_GL_LOAD)
#undef MA_GL_LOAD
    get(DebugMessageCallback, "glDebugMessageCallback", false);
    get(ObjectLabel, "glObjectLabel", false);
    return ok;
}

} // namespace ma::render::gl
