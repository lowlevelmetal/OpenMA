#pragma once

// A blast's splash damage (unit G09; local/re/maps/mech.md 6.3, 7.5): a
// sphere of a radius and an amount, embedded in MAProjectile at +0x1ec
// (0x18 bytes). When it goes off, every entity of the spatial database near
// the centre that can take damage gets a splash damage message from the
// source.

#include "core/Math.h"

#include <cstdint>

namespace ma::engine {
class MoeEntity;
} // namespace ma::engine

namespace ma::game {

class BlastDamage {
public:
    // MA 0x0018ecf0 BlastDamage::BlastDamage: all six words 0.
    BlastDamage() = default;

    // MA 0x0018ef00 BlastDamage::Fire(center, source): the centre and source
    // kept; with a radius (not 0) and an amount (not 0), the World's spatial
    // database is asked for the objects near the centre (a sphere of the
    // radius, into a vector kept from call to call, a function-local static
    // 0x003894e4 in the original) and each scene node's owner, when it has
    // one, is damaged (DamageEntity).
    void fire(const Vec3& center, engine::MoeEntity* source);
    // MA 0x0018ed10 BlastDamage::DamageEntity(entity): an MAEntity that is
    // not flagged 0x100, destructible (+0x94 clear) and alive (+0x88 > 0), a
    // corporal but no projectile, collidable and with a scene node, whose
    // node's world sphere centre is within the radius of the centre
    // (FastLength), gets an MADamageMsg from the source, splash, with an
    // impact of no body, normal (0, 1, 0) and the source as the other.
    void damageEntity(engine::MoeEntity* entity);

    float radius() const { return m_radius; }
    void setRadius(float radius) { m_radius = radius; }
    std::uint32_t amount() const { return m_amount; }
    void setAmount(std::uint32_t amount) { m_amount = amount; }
    const Vec3& center() const { return m_center; }
    engine::MoeEntity* source() const { return m_source; }

private:
    float m_radius = 0.0f;                 // +0x00 ProjectileSplashDamageRadius
    std::uint32_t m_amount = 0;            // +0x04 the splash damage (the barrel's)
    Vec3 m_center;                         // +0x08
    engine::MoeEntity* m_source = nullptr; // +0x14
};

} // namespace ma::game
