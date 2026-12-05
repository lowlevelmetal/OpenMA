# Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#
# Modules, in dependency order. A module is built when its directory has a
# CMakeLists.txt, so subsystems can land independently. Each module is one
# static library `ma_<module>` (alias OpenMA::<module>) in namespace
# ma::<module>; a module links only modules above it in this list.
#
#   core      engine services and math: logging, INI settings, files, paths,
#             strings, the platform-identical libm, the vector/matrix library
#             (no third-party dependencies)
#   vfs       read-only game file sources: the Xbox disc image (XDVDFS, XISO
#             or full dump), a folder of the disc's files, the .mgf archives,
#             the mount stack the game's file layer reads through
#   fmt       readers of the game's data formats: MGIc chunk files, PIC
#             textures (swizzle, DXT), text and font tables, the engine's INI
#             dialect, meshes, materials, scene nodes and bounds, effects
#   model     the Granny .gr2 reader and animation sampler that replace the
#             RAD Granny runtime linked into the original
#   moe       the engine's object model: Variant values, property bags, the
#             class registries, the Moe entity and DBNode stream readers
#   platform  SDL3 window, display modes, raw keyboard/mouse/gamepad devices,
#             clock and frame limiter, native dialogs, ImGui platform glue
#   render    the RHI: Device abstraction with Vulkan and OpenGL backends,
#             composite, 2D overlay, ImGui renderer, screenshots
#   xgfx      a Direct3D 8 (Xbox) shaped layer over render/: the API the
#             ported renderer calls where the original called D3D
#   input     the virtual Xbox controller (XINPUT_GAMEPAD per port) fed by
#             keyboard, mouse and any SDL gamepad, with the bindings
#   audio     software mixer, SDL audio output, sound banks
#   video     Bink movie decoding and playback
#   ui        the OpenMA settings page and ImGui widgets
#   net       networking: transport, LAN discovery (System Link replacement)
#   nal       Day 1's network abstraction layer ported: transport, messaging,
#             lobby (ma::nal)
#   engine    the original's engine code ported (buildCore: mgCore, the
#             renderer, scene, sound, mgFX, terrain, GoGui, the Moe runtime),
#             the class registry and the game clock (ma::engine)
#   game      the game's own code ported (buildMA), and registerAll (ma::game)
#   app       the openma executable: setup, the main loop, the screens
#
# nal, engine and game glob their sources (cmake/PortModules.cmake): each unit
# of the port adds files under its own directories, and a <UnitId>.regunit
# file naming its registration function, without editing a list.
#
# OPENMA_MODULES is defined in the top-level CMakeLists.txt.
foreach(module IN LISTS OPENMA_MODULES)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${module}/CMakeLists.txt")
        add_subdirectory(${module})
    endif()
endforeach()
