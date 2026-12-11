#pragma once

// MAComponent3D (RuntimeClass, parent MAComponent; vtable 0x2f6c68, 22 slots,
// 0xc0 bytes, descriptor 0x34bab8; frontend map 8.2: "3D Model Component",
// its help text "Not yet fully functional."): a scene node file (.node) shown
// in the viewport through a scene manager of its own (a dummy spatial
// database, no fog, no shadows) and a camera looking at the origin. Its
// "CamRotation" vector is given to the model as a direction (Transform's
// direction and up form with up (0, 1, 0)), and "CamDist" moves the camera
// along -z. No retail form holds it.
//
// Frame rate (PLAN 4.11): its scene is its own and is updated (with 0 ms)
// and drawn in Render (drawn frames); nothing of it is game state. Its update
// does not end a game frame (SceneMgr::setEndsGameFrames), which would stop
// the World's nodes blending; its model is drawn as the last update left it.

#include "core/Vector.h"
#include "game/gui/MAComponent.h"

#include <cstdint>
#include <memory>
#include <string>

namespace ma::engine {
class CameraNode;
class SceneMgr;
class SceneNode;
} // namespace ma::engine

namespace ma::game {

class MAComponent3D : public MAComponent {
public:
    // The camera's lens (MA 0x000b2830's SetLens arguments) and place.
    static constexpr float kNear = 0.0f;
    static constexpr float kFar = 200.0f;            // 0x43480000
    static constexpr float kFov = 64.0f;             // 0x42800000
    static constexpr float kInitialCameraZ = -10.0f; // 0xc1200000
    // The renderer's clear before the scene is drawn: the z buffer only
    // (flags 2), colour 0, z 1.0, stencil 0.
    static constexpr std::uint32_t kClearZ = 2;
    // The editor outline's colour.
    static constexpr Rgba8 kFrameColour = {0xff, 0xff, 0xff, 0x80};

    // MA 0x000b2bd0 MAComponent3D::ctor: MAComponent's; no scene, model or
    // camera, rotation (0, 0, 0), distance 20 (0x41a00000), +0xb0 set, no
    // model name; DBNode flags |= 0x11.
    MAComponent3D();
    // MA 0x000b2c90 MAComponent3D::dtor, MA 0x000b2d60 (deleting). The scene
    // is freed by Release only.
    ~MAComponent3D() override;

    // MA 0x000b2d00 MAComponent3D::Create (0xc0 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x003845ac).
    static std::uint32_t staticClassId();

    // slot 0 MA 0x000b2700 MAComponent3D::GetRuntimeClass (descriptor 0x34bab8)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 (+0x10) MA 0x000b3100 MAComponent3D::LoadProperties:
    // "sModelName" (string), "CamRotation" (vec3), "CamDist" (float); then
    // MAComponent's.
    bool loadProperties(const moe::DBPropertyBag& bag) override;
    // slot 5 (+0x14) MA 0x000b32d0 MAComponent3D::WriteAttributes.
    bool saveProperties(moe::DBPropertyBag& bag) override;
    // slot 6 (+0x18) MA 0x000b2830 MAComponent3D::Initialize: the base's; a
    // scene manager on the World's renderer, set up with a dummy spatial
    // database (false when that fails), fog and shadows off; with a model
    // name, the World's resource cache's instance of it (false without one)
    // placed at the origin unturned and added; a camera on the viewport with
    // the lens (0, 200, 64), at (0, 0, -10) looking at the origin, visible,
    // active and added. True.
    bool initialize() override;
    // slot 7 (+0x1c) MA 0x000b2a20 MAComponent3D::Release: with a scene, the
    // model's and the camera's trees destroyed (slot 4) and the scene
    // deleted; then GoGuiComponent's.
    void release() override;
    // slot 8 (+0x20) MA 0x000b2710 MAComponent3D::GetTypeName.
    const char* typeDescription() const override { return "3D Model Component"; }
    // slot 13 (+0x34) MA 0x000b2a90 MAComponent3D::Render (drawn frames):
    // MAComponent's; false without a camera or a scene; the camera on the
    // viewport; with a model, the camera at (0, 0, -distance) and the
    // model's rotation the direction "CamRotation" with up (0, 1, 0); the
    // renderer's z buffer cleared (slot 21); the scene updated with 0 ms and
    // drawn; the editor outline. True.
    bool render() override;
    // slot 14: MA 0x0008b690 (shared): GoGuiComponent's.
    // slot 15 (+0x3c) MA 0x000b2720 MAComponent3D::GetHelpText.
    const char* helpText() const override { return "Not yet fully functional."; }

    engine::SceneMgr* scene() const { return m_scene; }
    engine::SceneNode* model() const { return m_model; }
    engine::CameraNode* camera() const { return m_camera; }
    const Vec3& cameraRotation() const { return m_cameraRotation; }
    float cameraDistance() const { return m_cameraDistance; }
    const std::string& modelName() const { return m_modelName; }
    bool byteB0() const { return m_byteB0; }

private:
    engine::SceneMgr* m_scene = nullptr;    // +0x94, its own (0x3c bytes)
    engine::SceneNode* m_model = nullptr;   // +0x98
    engine::CameraNode* m_camera = nullptr; // +0x9c
    Vec3 m_cameraRotation;                  // +0xa0 "CamRotation"
    float m_cameraDistance = 20.0f;         // +0xac "CamDist"
    bool m_byteB0 = true;                   // +0xb0, set by the constructor; nothing reads it
    std::string m_modelName;                // +0xb4 "sModelName"
};

} // namespace ma::game
