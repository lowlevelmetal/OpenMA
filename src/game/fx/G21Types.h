#pragma once

// What unit G21 (the effect entities and the pickups) holds of other units'
// classes while they are ported in parallel (local/re/port/PLAN.md 4.7): a
// plain data stand-in of the one record it embeds by value. Every use goes
// through game/fx/G21Pending.h; the unit that ports the class replaces the
// stand-in here with its header.

#include "core/Math.h"

#include <cstdint>

namespace ma::engine {
class MoeEntity;
} // namespace ma::engine

namespace ma::game::g21_pending {

// Unit G09's BlastDamage (0x18 bytes), which MAEffect embeds at +0x18c: the
// radius and the damage the effect's properties load, and what
// BlastDamage::Fire (MA 0x0018ef00) records of the blast. Its constructor
// (MA 0x0018ecf0 BlastDamage::BlastDamage, unit G09) zeroes the six words,
// which the initialisers below give.
struct BlastDamage {
    float radius = 0.0f;                 // +0x00 (MAEffect +0x18c) EffectBlastRadius
    std::uint32_t damage = 0;            // +0x04 (MAEffect +0x190) EffectBlastDamage
    Vec3 position;                       // +0x08 Fire's position
    engine::MoeEntity* source = nullptr; // +0x14 Fire's source (the effect)
};

} // namespace ma::game::g21_pending
