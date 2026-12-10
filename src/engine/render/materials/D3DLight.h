#pragma once

// The renderer's lights (render map 9; vtables 0x2eaa68 and its four
// classes): fixed-function Direct3D lights the light manager (D3DLightMgr,
// unit E03) makes and the scene's light nodes drive. Each keeps its colours as
// D3DCOLOR bytes (blue, green, red, alpha) and writes its D3DLIGHT8 whenever
// a setting changes while it is on; turning it off disables its index.
//
// Light types (slot 1): 1 ambient (the AMBIENT render state, no index), 2
// directional, 3 point, 4 spot.

#include "core/Transform.h"
#include "core/Vector.h"
#include "xgfx/XboxD3D.h"

#include <cstdint>

namespace ma::xgfx {
class Device;
}

namespace ma::engine {

// The abstract light (vtable 0x2eaa68, 7 slots; constructor MA 0x0003d770,
// deleting destructor MA 0x0003d750).
class D3DLight {
public:
    D3DLight() = default;
    D3DLight(const D3DLight&) = delete;
    D3DLight& operator=(const D3DLight&) = delete;

    // slot 0
    virtual ~D3DLight() = default;
    // slot 1 (+0x04)
    virtual std::int32_t type() const = 0;
    // slot 2 (+0x08): on or off, applied.
    virtual bool enable(bool on) = 0;
    // slot 3 (+0x0c)
    virtual bool isEnabled() const = 0;
    // slot 4 (+0x10): the colour (blue, green, red, alpha), applied.
    virtual bool setColor(const std::uint8_t* bgra) = 0;
    // slot 5 (+0x14): the colour into `bgra`, which is returned.
    virtual std::uint8_t* getColor(std::uint8_t* bgra) const = 0;
    // slot 6 (+0x18): the light written to the device.
    virtual bool apply() = 0;
};

// The ambient light (vtable 0x2eaa84, 0x10 bytes; the map's AmbientOverride):
// the AMBIENT render state while it is on.
class mgD3DAmbientLight : public D3DLight {
public:
    // MA 0x0003d7c0: off, grey (0x32, 0x32, 0x32).
    explicit mgD3DAmbientLight(xgfx::Device* device);
    // slot 0 MA 0x0003d8e0 (deleting), MA 0x0003d7f0: an enabled light
    // turns the ambient colour to black.
    ~mgD3DAmbientLight() override;

    // slot 1 MA 0x001fae00
    std::int32_t type() const override { return 1; }
    // slot 2 MA 0x0003d780: AMBIENT = the colour (alpha 0) when on, 0 when
    // off. Returns the state cache's result as a truth value (always false).
    bool enable(bool on) override;
    // slot 3 MA 0x00011690: always true.
    bool isEnabled() const override { return true; }
    // slot 4 MA 0x0003d850: AMBIENT written when on (then false, as slot 2);
    // true when off.
    bool setColor(const std::uint8_t* bgra) override;
    // slot 5 MA 0x0003d910
    std::uint8_t* getColor(std::uint8_t* bgra) const override;
    // slot 6 MA 0x0003d8b0: AMBIENT written when on. Returns true.
    bool apply() override;

    // OpenMA: what the original reads from the members.
    bool on() const { return m_enabled; }
    std::uint32_t ambientWord() const;
    xgfx::Device* device() const { return m_device; }

private:
    bool m_enabled = false;                          // +0x04
    std::uint8_t m_color[4] = {0x32, 0x32, 0x32, 0}; // +0x05 (the alpha byte is not set by the constructor)
    xgfx::Device* m_device = nullptr;                // +0x0c
};

// A directional light (vtable 0x2eaaa0, 12 slots, 0x80 bytes): its direction
// is the forward vector of its rotation.
class mgD3DDirectionalLight : public D3DLight {
public:
    // MA 0x0003dab0 mgD3DDirectionalLight::mgD3DDirectionalLight(device,
    // index): off, the identity rotation, grey colour and specular (0x80).
    mgD3DDirectionalLight(xgfx::Device* device, std::int32_t index);
    // slot 0 MA 0x0003dc30 (deleting), MA 0x0003dbe0: an enabled light is
    // turned off and applied.
    ~mgD3DDirectionalLight() override;

    // slot 1 MA 0x001f8680
    std::int32_t type() const override { return 2; }
    // slot 2 MA 0x0003db20
    bool enable(bool on) override;
    // slot 3 MA 0x0005bf00
    bool isEnabled() const override { return m_enabled; }
    // slot 4 MA 0x0003db30
    bool setColor(const std::uint8_t* bgra) override;
    // slot 5 MA 0x0003d910
    std::uint8_t* getColor(std::uint8_t* bgra) const override;
    // slot 6 MA 0x0003dbd0 (the same code as MA 0x0003d990
    // mgD3DDirectionalLight::Apply, which the setters call).
    bool apply() override;
    // slot 7 MA 0x0003d930
    virtual std::uint8_t* getSpecular(std::uint8_t* bgra) const;
    // slot 8 MA 0x0003db60
    virtual bool setSpecular(const std::uint8_t* bgra);
    // slot 9 MA 0x0003db90: the rotation copied (its cached matrix only when
    // it is not dirty; OpenMA copies it whole, which nothing observes).
    virtual bool setTransform(const Transform& transform);
    // slot 10 MA 0x00196660
    virtual Transform& transform() { return m_transform; }
    // slot 11 MA 0x0003d950: the rotation's direction (Transform::GetPosDir).
    virtual Vec3* getDirection(Vec3* out);

    // MA 0x0003d900: the light index.
    std::int32_t index() const { return m_index; }
    // OpenMA: the D3DLIGHT8 apply() writes while the light is on.
    xgfx::D3DLIGHT8 d3dLight();

private:
    bool m_enabled = false;                             // +0x04
    std::uint8_t m_color[4] = {0x80, 0x80, 0x80, 0};    // +0x05 (alpha not set by the constructor)
    std::uint8_t m_specular[4] = {0x80, 0x80, 0x80, 0}; // +0x09 (alpha not set by the constructor)
    Transform m_transform;                              // +0x10
    xgfx::Device* m_device = nullptr;                   // +0x70
    std::int32_t m_index = 0;                           // +0x74
};

// A point light (vtable 0x2eaad0, 13 slots, 0x28 bytes).
class mgD3DPointLight : public D3DLight {
public:
    // MA 0x0003dd70 (device, index): off, white, no specular, at (1, 1, 1),
    // range 1.
    mgD3DPointLight(xgfx::Device* device, std::int32_t index);
    // slot 0 MA 0x0003deb0 (deleting), MA 0x0003de80.
    ~mgD3DPointLight() override;

    // slot 1 MA 0x0003a170
    std::int32_t type() const override { return 3; }
    // slot 2 MA 0x0003ddc0 (and MA 0x0003ddbc, the same body one byte
    // earlier as the analysis split it)
    bool enable(bool on) override;
    // slot 3 MA 0x0005bf00
    bool isEnabled() const override { return m_enabled; }
    // slot 4 MA 0x0003ddd0
    bool setColor(const std::uint8_t* bgra) override;
    // slot 5 MA 0x0003df50
    std::uint8_t* getColor(std::uint8_t* bgra) const override;
    // slot 6 MA 0x0003de70 (the same code as MA 0x0003dc50
    // mgD3DPointLight::Apply)
    bool apply() override;
    // slot 7 MA 0x0003de30
    virtual bool setPosition(const Vec3& position);
    // slot 8 MA 0x0003de00
    virtual bool setSpecular(const std::uint8_t* bgra);
    // slot 9 MA 0x0003de60
    virtual bool setRange(float range);
    // slot 10 MA 0x0003dee0
    virtual Vec3* getPosition(Vec3* out) const;
    // slot 11 MA 0x0003df70
    virtual std::uint8_t* getSpecular(std::uint8_t* bgra) const;
    // slot 12 MA 0x00196670
    virtual float range() const { return m_range; }

    // MA 0x0002fbc0 (an /OPT:ICF getter of +0x24): the light index.
    std::int32_t index() const { return m_index; }
    // OpenMA: the D3DLIGHT8 apply() writes while the light is on.
    xgfx::D3DLIGHT8 d3dLight() const;

private:
    bool m_enabled = false;                          // +0x04
    std::uint8_t m_color[4] = {0xff, 0xff, 0xff, 0}; // +0x06 (alpha not set by the constructor)
    std::uint8_t m_specular[4] = {0, 0, 0, 0};       // +0x0a (alpha not set by the constructor)
    Vec3 m_position{1.0f, 1.0f, 1.0f};               // +0x10
    float m_range = 1.0f;                            // +0x1c
    xgfx::Device* m_device = nullptr;                // +0x20
    std::int32_t m_index = 0;                        // +0x24
};

// A spot light (vtable 0x2eab08, 19 slots, 0xa0 bytes): a position, the
// direction of its rotation, a range and the inner and outer cone angles.
class mgD3DSpotLight : public D3DLight {
public:
    // MA 0x0003e110 (device, index): off, white, no specular, at (1, 1, 1),
    // the identity rotation, range 5, cone 0.4 inside and 0.7 outside.
    mgD3DSpotLight(xgfx::Device* device, std::int32_t index);
    // slot 0 MA 0x0003e350 (deleting), MA 0x0003e300.
    ~mgD3DSpotLight() override;

    // slot 1 MA 0x0003ded0
    std::int32_t type() const override { return 4; }
    // slot 2 MA 0x0003e1b0
    bool enable(bool on) override;
    // slot 3 MA 0x0005bf00
    bool isEnabled() const override { return m_enabled; }
    // slot 4 MA 0x0003e1c0
    bool setColor(const std::uint8_t* bgra) override;
    // slot 5 MA 0x0003df50
    std::uint8_t* getColor(std::uint8_t* bgra) const override;
    // slot 6 MA 0x0003e290 (the same code as MA 0x0003df90
    // mgD3DSpotLight::Apply)
    bool apply() override;
    // slot 7 MA 0x0003e220
    virtual bool setPosition(const Vec3& position);
    // slot 8 MA 0x0003dee0
    virtual Vec3* getPosition(Vec3* out) const;
    // slot 9 MA 0x0003e250 (the rotation copied as the directional light's)
    virtual bool setTransform(const Transform& transform);
    // slot 10 MA 0x0003df00
    virtual Transform& transform() { return m_transform; }
    // slot 11 MA 0x0003df70
    virtual std::uint8_t* getSpecular(std::uint8_t* bgra) const;
    // slot 12 MA 0x0003e1f0
    virtual bool setSpecular(const std::uint8_t* bgra);
    // slots 13-18 MA 0x0003e2a0, 0x0003df20, 0x0003e2c0, 0x0003df30,
    // 0x0003e2e0, 0x0003df40: the range and the cone angles.
    virtual bool setRange(float range);
    virtual float range() const { return m_range; }
    virtual bool setTheta(float theta);
    virtual float theta() const { return m_theta; }
    virtual bool setPhi(float phi);
    virtual float phi() const { return m_phi; }

    // MA 0x0003df10: the light index.
    std::int32_t index() const { return m_index; }
    // OpenMA: the D3DLIGHT8 apply() writes while the light is on.
    xgfx::D3DLIGHT8 d3dLight();

private:
    bool m_enabled = false;                          // +0x04
    std::uint8_t m_color[4] = {0xff, 0xff, 0xff, 0}; // +0x06 (alpha not set by the constructor)
    std::uint8_t m_specular[4] = {0, 0, 0, 0};       // +0x0a (alpha not set by the constructor)
    Vec3 m_position{1.0f, 1.0f, 1.0f};               // +0x10
    Transform m_transform;                           // +0x20
    float m_range = 5.0f;                            // +0x80
    float m_theta = 0.4f;                            // +0x84
    float m_phi = 0.7f;                              // +0x88
    xgfx::Device* m_device = nullptr;                // +0x8c
    std::int32_t m_index = 0;                        // +0x90
};

} // namespace ma::engine
