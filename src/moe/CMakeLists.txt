# The engine's object model: Variant values, property bags, the class
# registries, the Moe entity and DBNode stream readers, the entity library.
add_library(ma_moe STATIC
    Variant.cpp
    PropertyBag.cpp
    EntityStream.cpp
    DBNodeStream.cpp
    ClassTables.cpp
    ClassRegistry.cpp
    Entity.cpp
    EntityLibrary.cpp
    Dump.cpp)
target_link_libraries(ma_moe PUBLIC OpenMA::core)
add_library(OpenMA::moe ALIAS ma_moe)
