#pragma once

// The class ids the actions test entities against: the engine CRC-32 of each
// class's name, which is what the original's class-id globals hold (their
// addresses in the comments). Each is computed once.

#include "engine/bootstrap/Registry.h"

#include <cstdint>

namespace ma::game::action_ids {

#define MA_G29_CLASS_ID(name)                                                                                \
    inline std::uint32_t name() {                                                                            \
        static const std::uint32_t id = ::ma::engine::classId(#name);                                        \
        return id;                                                                                           \
    }

MA_G29_CLASS_ID(MAAction)           // 0x38919c
MA_G29_CLASS_ID(MAEntity)           // 0x388b08
MA_G29_CLASS_ID(MACorporal)         // 0x387df4
MA_G29_CLASS_ID(MAMover)            // 0x388b2c
MA_G29_CLASS_ID(MAMech)             // 0x387e8c
MA_G29_CLASS_ID(MAFlyer)            // 0x388b84
MA_G29_CLASS_ID(MAPlayer)           // 0x387cec
MA_G29_CLASS_ID(MASpawner)          // 0x388bf4
MA_G29_CLASS_ID(MAEffect)           // 0x388de8
MA_G29_CLASS_ID(MATerrain)          // 0x387d30
MA_G29_CLASS_ID(MACamera)           // 0x388ea4
MA_G29_CLASS_ID(MAGroup)            // 0x388d10
MA_G29_CLASS_ID(MATrigger)          // 0x38920c
MA_G29_CLASS_ID(MATriggerPoint)     // 0x389200
MA_G29_CLASS_ID(MoeEntitySet)       // 0x368788
MA_G29_CLASS_ID(MoeEntityReference) // 0x525480

#undef MA_G29_CLASS_ID

} // namespace ma::game::action_ids
