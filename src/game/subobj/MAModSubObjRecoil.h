#pragma once

// The helpers the recoil and snap modifiers share (MAModSubObjPosRecoil,
// MAModSubObjRotRecoil, MAModSubObjPosSnap; local/re/maps/subobj.md 5.7).
// The original has no MAModSubObjRecoil class: the name groups the functions
// emitted with MAModSubObjRotRecoil's code that both recoil classes' editor
// slots and the rotation recoil's update call.
//
// The barrel types name the bits of BarrelBits (+0x110 / +0x114): a recoil
// modifier runs on a corporal while the barrel whose index the corporal
// fired (MACorporal +0x10c) has its bit set. The editor sets the bits by
// these names; the game only tests them.

#include "core/Vector.h"

#include <cstdint>
#include <string_view>

namespace ma::game {

struct MAModSubObjRecoil {
    // The distance below which a snap or a return is complete: 5 degrees in
    // radians (0x3db2b8c3, at 0x34d0b4 and 0x3090c8).
    static constexpr float kArrivalRadius = 0x1.657186p-4f;

    // MA 0x00151d60 MAModSubObjRecoil::SignCrossed(a, b, c, d, e, f): true
    // when a*d, b*e or c*f (x87 products of the float arguments), tested in
    // that order, is below zero.
    static bool signCrossed(float a, float b, float c, float d, float e, float f);

    // OpenMA: the step towards `target` that MA 0x00152b10, 0x00152ca0 and
    // 0x00153e30 compute inline, with the roundings their code makes:
    // current += (target - current) * speed * frameDt (the timer's double
    // frame time), where x rounds the scaled difference and then the step to
    // float, y rounds only the step, and z rounds the difference first and
    // keeps the step unrounded; each sum is rounded when stored.
    static void easeToward(Vec3& current, const Vec3& target, float speed);

    // MA 0x00152090 MAModSubObjRecoil::ParseBarrelType(bits, type, on) and
    // its helper MA 0x00151cd0 (unnamed; the bit set or cleared): the bit of
    // the barrel type named (case-insensitively, _stricmp) is set when `on`,
    // cleared otherwise; false for a name that is none of the 15 types. Only
    // the editor's SetAttribute calls it (MA 0x00150b00, 0x001525d0).
    static bool setBarrelType(std::uint32_t& bits, std::string_view type, bool on);
    // MA 0x00152370 (unnamed; OpenMA: GetBarrelType): `on` takes the bit of
    // the barrel type named; false for a name that is none of the types. Only
    // the editor's GetAttribute calls it (MA 0x00150c50, 0x00152790).
    static bool barrelType(std::uint32_t bits, std::string_view type, std::uint32_t& on);
};

} // namespace ma::game
