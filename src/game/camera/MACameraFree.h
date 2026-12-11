#pragma once

// MACameraFree, the spectator camera (MoeClassInfo 0x0034cd60, 0x12c bytes,
// primary vtable 0x003071c8 with 32 slots; its property interface (0x003071c0)
// and receiver (0x003071b8) hold MACamera's slots; unit G15,
// local/re/maps/camera.md 6): "Camera - Free". A player without a usable
// vehicle gets one (NullController, unit G03), which moves it with the
// player's stick through Move; it has no UpdateView of its own.
//
// Slots it keeps: MACamera's 7, 10, 14, 21, 24 (the no-op), 25-31, the
// property interface's and the receiver's. Slots 16-18 are MACamera's editor
// slots.

#include "game/camera/MACamera.h"

namespace ma::game {

class MACameraFree : public MACamera {
public:
    static constexpr float kMoveSpeed = 100.0f;  // MA 0x34cd8c (units a second)
    static constexpr float kTurnRate = 1.0f;     // MA 0x34cd88 (radians a second)
    static constexpr float kMinClearance = 0.5f; // 0x3f000000 (above the terrain)

    // MA 0x0013eb40 MACameraFree::MACameraFree: MACamera's (and the copy
    // inlined in MA 0x0013ebd0 MACameraFree::Create).
    MACameraFree();
    // MA 0x0013ebd0 MACameraFree::Create (0x12c bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 (+0x04) MA 0x0013eca0 MACameraFree::ScalarDeletingDtor, MA
    // 0x0013eb60 MACameraFree::~MACameraFree.
    ~MACameraFree() override;
    // slot 2 (+0x08) MA 0x0013efc0 MACameraFree::Validate: MAEntity's; then a
    // parent ("MACameraFree must have a parent") that is an MAPlayer
    // ("MACameraFree parent must be an MAPlayer class").
    bool validate(void* context, std::string& error) override;
    // slot 3 (+0x0c) MA 0x0013eb80 MACameraFree::IsValidParent: an MAPlayer
    // (then MA 0x00070d30, "true").
    bool isValidParent(engine::MoeEntity* parent) override;
    // slot 4 (+0x10) MA 0x0013ebc0: "Camera - Free".
    const char* typeName() const override;
    // slot 9 (+0x24) MA 0x0013ecc0 MACameraFree::Activate: under an MAPlayer
    // only: MACamera's, then the render camera 10 above the player's position
    // (its slot 24). Answers MACamera's answer; false without an MAPlayer
    // parent.
    bool activate() override;
    // slot 20 (+0x50) MA 0x0013eb30 MACameraFree::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // MA 0x0013ed40 MACameraFree::Move(forward, lateral, up, yaw, pitch,
    // roll): the render camera moves along its forward, up and right (up x
    // forward) vectors at 100 units a second times the inputs, kept 0.5
    // above the terrain, and turns by the rates times the frame time (its
    // slots 30 and 31).
    void move(float forward, float lateral, float up, float yaw, float pitch, float roll);
};

} // namespace ma::game
