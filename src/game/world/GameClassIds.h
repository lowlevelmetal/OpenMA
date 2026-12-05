#pragma once

// The class ids the World and the Game test entities against: the engine
// CRC-32 of each class's name, which is what the original's class-id globals
// hold (MoeClassInfo registration stores info->id there; the globals' slots
// are in engine/bootstrap/StaticInitTable.cpp). Each is computed once.

#include "engine/bootstrap/Registry.h"

#include <cstdint>

namespace ma::game::class_ids {

#define MA_G02_CLASS_ID(name)                                                                                \
    inline std::uint32_t name() {                                                                            \
        static const std::uint32_t id = ::ma::engine::classId(#name);                                        \
        return id;                                                                                           \
    }

MA_G02_CLASS_ID(MACorporal)           // 0x387df4
MA_G02_CLASS_ID(MAEntity)             // 0x388b08
MA_G02_CLASS_ID(MAMover)              // 0x388b2c
MA_G02_CLASS_ID(MAMech)               // 0x387e8c
MA_G02_CLASS_ID(MAPlayer)             // 0x387cec
MA_G02_CLASS_ID(MARoot)               // 0x388ac4
MA_G02_CLASS_ID(MAGroup)              // 0x388d10
MA_G02_CLASS_ID(MANoIteration)        // 0x388bc4
MA_G02_CLASS_ID(MAModifierHolder)     // 0x388bd0
MA_G02_CLASS_ID(MASeldomIterate)      // 0x388bdc
MA_G02_CLASS_ID(MARoad)               // 0x388c18
MA_G02_CLASS_ID(MARoadGroup)          // 0x388cf8
MA_G02_CLASS_ID(MACloud)              // 0x388c0c
MA_G02_CLASS_ID(MASky2)               // 0x388c00
MA_G02_CLASS_ID(MASpawner)            // 0x388bf4
MA_G02_CLASS_ID(MAPowerUp)            // 0x387c38
MA_G02_CLASS_ID(MABuilding)           // 0x388be8
MA_G02_CLASS_ID(MAModSubObjectEffect) // 0x388d04
MA_G02_CLASS_ID(MAModSubObject)       // 0x388d1c
MA_G02_CLASS_ID(MAEnvironment)        // 0x387d08
MA_G02_CLASS_ID(MAWeaponLoadout)      // 0x38496c
MA_G02_CLASS_ID(MAWpnGrpRef)          // 0x388dac
MA_G02_CLASS_ID(MAWpnGrp)             // 0x388b98
MA_G02_CLASS_ID(MABarrel)             // 0x388b6c
MA_G02_CLASS_ID(MAEffect)             // 0x388de8
MA_G02_CLASS_ID(MACamera)             // 0x388ea4
MA_G02_CLASS_ID(MACameraThird)        // 0x387d5c
MA_G02_CLASS_ID(MALevelStart)         // 0x38926c
MA_G02_CLASS_ID(MATrigger)            // 0x38920c
MA_G02_CLASS_ID(MAPrecipitation)      // 0x388d94
MA_G02_CLASS_ID(MoeEntityReference)   // 0x525480
MA_G02_CLASS_ID(MoeEntitySubModifier) // 0x525474
MA_G02_CLASS_ID(MoeEntityModifier)
MA_G02_CLASS_ID(MoeSubObject)         // 0x525494
MA_G02_CLASS_ID(MoeGroupSet)          // 0x36877c
MA_G02_CLASS_ID(MoeEntitySet)         // 0x368788

#undef MA_G02_CLASS_ID

} // namespace ma::game::class_ids
