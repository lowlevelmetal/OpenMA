# ma_engine: the original's engine code ported (buildCore: mgCore, the renderer, the scene, sound, mgFX, the
# terrain, GoGui and the Moe runtime), namespace ma::engine. Sources are found by globbing (cmake/PortModules.cmake):
# each unit of the port adds files under its own directory.
openma_port_module(engine LINKS core vfs fmt model moe render xgfx input audio video)
