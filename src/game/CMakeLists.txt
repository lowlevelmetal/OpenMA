# ma_game: the game's own code ported (buildMA: the App, the world and its entities, AI, weapons, cameras, the HUD
# and menus), namespace ma::game. Sources are found by globbing (cmake/PortModules.cmake): each unit of the port
# adds files under its own directory. game::registerUnits (RegisterAll.gen.cpp) is generated from the units'
# <UnitId>.regunit files under src/engine, src/nal and src/game.
set(generated "${CMAKE_CURRENT_BINARY_DIR}/generated/game/RegisterAll.gen.cpp")
openma_generate_register_units(
    OUTPUT "${generated}"
    FUNCTION ma::game::registerUnits
    PARAMETER "ma::engine::Registry&"
    INCLUDES "game/bootstrap/RegisterAll.h"
    ROOTS "${PROJECT_SOURCE_DIR}/src/engine" "${PROJECT_SOURCE_DIR}/src/nal" "${PROJECT_SOURCE_DIR}/src/game")
openma_port_module(game LINKS engine nal ui SOURCES "${generated}")
