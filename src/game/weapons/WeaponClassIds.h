#pragma once

// The class ids unit G43 tests entities against (the engine CRC-32 of each
// class's name, what the original's class-id globals hold; their slots are
// in engine/bootstrap/StaticInitTable.cpp), and the class test the unit uses
// on templates.

#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntity.h"
#include "moe/ClassRegistry.h"

#include <cstdint>
#include <string_view>

namespace ma::game::weapon_ids {

#define MA_G43_CLASS_ID(name)                                                                                \
    inline std::uint32_t name() {                                                                            \
        static const std::uint32_t id = ::ma::engine::classId(#name);                                        \
        return id;                                                                                           \
    }

MA_G43_CLASS_ID(MACorporal)          // 0x387df4
MA_G43_CLASS_ID(MATerrain)           // 0x387d30
MA_G43_CLASS_ID(MAMech)              // 0x387e8c
MA_G43_CLASS_ID(MAPowerUp)           // 0x387c38
MA_G43_CLASS_ID(MAMover)             // 0x388b2c
MA_G43_CLASS_ID(MABarrel)            // 0x388b6c
MA_G43_CLASS_ID(MAPerson)            // 0x388b78
MA_G43_CLASS_ID(MAFlyer)             // 0x388b84
MA_G43_CLASS_ID(MAWpnGrp)            // 0x388b98
MA_G43_CLASS_ID(MABuilding)          // 0x388be8
MA_G43_CLASS_ID(MAWpnGrpRef)         // 0x388dac
MA_G43_CLASS_ID(MAProjectile)        // 0x388db8
MA_G43_CLASS_ID(MAEffectShield)      // 0x388ddc
MA_G43_CLASS_ID(MAEffect)            // 0x388de8
MA_G43_CLASS_ID(MATank)              // 0x388e60
MA_G43_CLASS_ID(MAModSubObjectState) // 0x389044
MA_G43_CLASS_ID(MAWeaponLoadout)     // 0x38496c
MA_G43_CLASS_ID(MAGroup)             // 0x388d10

#undef MA_G43_CLASS_ID

// The original's test of an entity's class by name (MA 0x0006ddb0: the class
// infos walked from the entity's own up, names compared without case),
// which IsKindOf by the name's id answers the same for registered classes.
// OpenMA: an entity standing in for a class not ported yet (a plain
// MoeEntity, MoeEntityLibrary::createEntity) is tested as the class it stands
// in for, so that templates of those classes still validate.
inline bool isKindOfClass(const engine::MoeEntity& entity, std::uint32_t classId) {
    if (entity.isKindOf(classId))
        return true;
    for (const moe::ClassInfo* info = moe::findClass(moe::ClassFamily::Moe, entity.standInFor()); info;
         info = moe::findClass(moe::ClassFamily::Moe, info->parentId)) {
        if (info->id == classId)
            return true;
    }
    return false;
}

} // namespace ma::game::weapon_ids
