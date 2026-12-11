#pragma once

// The class ids the brains test entities against (the engine CRC-32 of each
// class's name, which the original's class-id globals hold; their slots are
// in engine/bootstrap/StaticInitTable.cpp). Each is computed once.

#include "engine/bootstrap/Registry.h"

#include <cstdint>

namespace ma::game::ai_class_ids {

#define MA_G11_CLASS_ID(name)                                                                                \
    inline std::uint32_t name() {                                                                            \
        static const std::uint32_t id = ::ma::engine::classId(#name);                                        \
        return id;                                                                                           \
    }

MA_G11_CLASS_ID(MACorporal)      // 0x387df4
MA_G11_CLASS_ID(MAMover)         // 0x388b2c
MA_G11_CLASS_ID(MAMech)          // 0x387e8c
MA_G11_CLASS_ID(MAPerson)        // 0x388b78
MA_G11_CLASS_ID(MAFlyer)         // 0x388b84
MA_G11_CLASS_ID(MATurret)        // 0x388e50
MA_G11_CLASS_ID(MATank)          // 0x388e60
MA_G11_CLASS_ID(MAVehicle)       // 0x388e70
MA_G11_CLASS_ID(MAAIGroup)       // 0x388d88
MA_G11_CLASS_ID(MAAttack)        // 0x388d58
MA_G11_CLASS_ID(MAPatrol)        // 0x388d64
MA_G11_CLASS_ID(MADefend)        // 0x388d4c
MA_G11_CLASS_ID(MAFollow)        // 0x388d40
MA_G11_CLASS_ID(MAWaypointGroup) // 0x389224
MA_G11_CLASS_ID(MARoad)          // 0x388c18
MA_G11_CLASS_ID(MoeEntitySet)    // 0x368788

#undef MA_G11_CLASS_ID

} // namespace ma::game::ai_class_ids
