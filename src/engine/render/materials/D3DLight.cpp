#include "engine/render/materials/D3DLight.h"

#include "core/X87.h"
#include "engine/render/RenderStateCache.h"
#include "xgfx/Device.h"

#include <bit>

namespace ma::engine {

namespace {

namespace x = xgfx;

// 1/255 (0x002e97f4), the scale from a colour byte to a D3DCOLORVALUE
// component.
const float kInv255 = std::bit_cast<float>(0x3b808081u);
// 2.0f (0x002eaa64), the quadratic attenuation's numerator.
constexpr float kAttenuationScale = 2.0f;

float channel(std::uint8_t byte) {
    return static_cast<float>(static_cast<X87>(byte) * static_cast<X87>(kInv255));
}

// A D3DCOLORVALUE of the bytes (blue, green, red), alpha 0.
x::D3DCOLORVALUE colorValue(const std::uint8_t* bgra) {
    x::D3DCOLORVALUE c;
    c.r = channel(bgra[2]);
    c.g = channel(bgra[1]);
    c.b = channel(bgra[0]);
    return c;
}

void copyColor(std::uint8_t* to, const std::uint8_t* from) {
    to[2] = from[2];
    to[1] = from[1];
    to[0] = from[0];
    to[3] = from[3];
}

// 2 / (range * range), rounded to float once.
float quadraticAttenuation(float range) {
    const X87 r = range;
    return static_cast<float>(static_cast<X87>(kAttenuationScale) / (r * r));
}

// D3DDevice_SetLight and D3DDevice_LightEnable as the lights call them: the
// light is written only while on, the index enabled or disabled either way.
// OpenMA: without a device there is nothing to write; that counts as
// success.
bool writeLight(x::Device* device, std::int32_t index, bool on, const x::D3DLIGHT8& light) {
    if (device == nullptr)
        return true;
    if (on && !device->SetLight(static_cast<std::uint32_t>(index), light))
        return false;
    return device->LightEnable(static_cast<std::uint32_t>(index), on);
}

// The AMBIENT word: the colour's blue, green and red bytes, alpha 0.
std::uint32_t colorWord24(const std::uint8_t* bgra) {
    return static_cast<std::uint32_t>(bgra[0]) | static_cast<std::uint32_t>(bgra[1]) << 8 |
           static_cast<std::uint32_t>(bgra[2]) << 16;
}

} // namespace

// --- mgD3DAmbientLight -----------------------------------------------------------------------

// MA 0x0003d7c0
mgD3DAmbientLight::mgD3DAmbientLight(xgfx::Device* device) : m_device(device) {}

// MA 0x0003d7f0
mgD3DAmbientLight::~mgD3DAmbientLight() {
    if (m_enabled) {
        m_enabled = false;
        RenderStateCache::instance().setRenderState(x::D3DRS_AMBIENT, 0);
    }
}

std::uint32_t mgD3DAmbientLight::ambientWord() const {
    return colorWord24(m_color);
}

// MA 0x0003d780
bool mgD3DAmbientLight::enable(bool on) {
    m_enabled = on;
    const std::uint32_t value = on ? ambientWord() : 0;
    return RenderStateCache::instance().setRenderState(x::D3DRS_AMBIENT, value) != 0;
}

// MA 0x0003d850
bool mgD3DAmbientLight::setColor(const std::uint8_t* bgra) {
    copyColor(m_color, bgra);
    if (!m_enabled)
        return true;
    return RenderStateCache::instance().setRenderState(x::D3DRS_AMBIENT, ambientWord()) != 0;
}

// MA 0x0003d910
std::uint8_t* mgD3DAmbientLight::getColor(std::uint8_t* bgra) const {
    copyColor(bgra, m_color);
    return bgra;
}

// MA 0x0003d8b0
bool mgD3DAmbientLight::apply() {
    if (m_enabled)
        RenderStateCache::instance().setRenderState(x::D3DRS_AMBIENT, ambientWord());
    return true;
}

// --- mgD3DDirectionalLight -------------------------------------------------------------------

// MA 0x0003dab0 mgD3DDirectionalLight::mgD3DDirectionalLight
mgD3DDirectionalLight::mgD3DDirectionalLight(xgfx::Device* device, std::int32_t index)
    : m_device(device), m_index(index) {
    m_transform.setIdentityEuler();
}

// MA 0x0003dbe0
mgD3DDirectionalLight::~mgD3DDirectionalLight() {
    if (m_enabled) {
        m_enabled = false;
        apply();
    }
}

// MA 0x0003d990 mgD3DDirectionalLight::Apply: type 3, diffuse and specular
// from the bytes, the rotation's direction; nothing else.
xgfx::D3DLIGHT8 mgD3DDirectionalLight::d3dLight() {
    x::D3DLIGHT8 light{};
    light.Type = x::D3DLIGHT_DIRECTIONAL;
    light.Diffuse = colorValue(m_color);
    light.Specular = colorValue(m_specular);
    Vec3 direction;
    Vec3 up;
    m_transform.getDirectionUp(&direction, &up);
    light.Direction = {direction.x, direction.y, direction.z};
    return light;
}

// slot 6 MA 0x0003dbd0, MA 0x0003d990 mgD3DDirectionalLight::Apply
bool mgD3DDirectionalLight::apply() {
    x::D3DLIGHT8 light{};
    if (m_enabled)
        light = d3dLight();
    return writeLight(m_device, m_index, m_enabled, light);
}

// MA 0x0003db20
bool mgD3DDirectionalLight::enable(bool on) {
    m_enabled = on;
    return apply();
}

// MA 0x0003db30
bool mgD3DDirectionalLight::setColor(const std::uint8_t* bgra) {
    copyColor(m_color, bgra);
    return apply();
}

// MA 0x0003d910
std::uint8_t* mgD3DDirectionalLight::getColor(std::uint8_t* bgra) const {
    copyColor(bgra, m_color);
    return bgra;
}

// MA 0x0003d930
std::uint8_t* mgD3DDirectionalLight::getSpecular(std::uint8_t* bgra) const {
    copyColor(bgra, m_specular);
    return bgra;
}

// MA 0x0003db60
bool mgD3DDirectionalLight::setSpecular(const std::uint8_t* bgra) {
    copyColor(m_specular, bgra);
    return apply();
}

// MA 0x0003db90
bool mgD3DDirectionalLight::setTransform(const Transform& transform) {
    if (&transform != &m_transform)
        m_transform = transform;
    return apply();
}

// MA 0x0003d950
Vec3* mgD3DDirectionalLight::getDirection(Vec3* out) {
    Vec3 direction;
    Vec3 up;
    m_transform.getDirectionUp(&direction, &up);
    *out = direction;
    return out;
}

// --- mgD3DPointLight -------------------------------------------------------------------------

// MA 0x0003dd70
mgD3DPointLight::mgD3DPointLight(xgfx::Device* device, std::int32_t index)
    : m_device(device), m_index(index) {}

// MA 0x0003de80
mgD3DPointLight::~mgD3DPointLight() {
    if (m_enabled) {
        m_enabled = false;
        apply();
    }
}

// MA 0x0003dc50 mgD3DPointLight::Apply: type 1, diffuse and specular from
// the bytes, the position, the range, attenuation (1, 0, 2 / range^2).
xgfx::D3DLIGHT8 mgD3DPointLight::d3dLight() const {
    x::D3DLIGHT8 light{};
    light.Type = x::D3DLIGHT_POINT;
    light.Diffuse = colorValue(m_color);
    light.Specular = colorValue(m_specular);
    light.Position = {m_position.x, m_position.y, m_position.z};
    light.Range = m_range;
    light.Attenuation0 = 1.0f;
    light.Attenuation1 = 0.0f;
    light.Attenuation2 = quadraticAttenuation(m_range);
    return light;
}

// slot 6 MA 0x0003de70, MA 0x0003dc50 mgD3DPointLight::Apply
bool mgD3DPointLight::apply() {
    x::D3DLIGHT8 light{};
    if (m_enabled)
        light = d3dLight();
    return writeLight(m_device, m_index, m_enabled, light);
}

// MA 0x0003ddc0
bool mgD3DPointLight::enable(bool on) {
    m_enabled = on;
    return apply();
}

// MA 0x0003ddd0
bool mgD3DPointLight::setColor(const std::uint8_t* bgra) {
    copyColor(m_color, bgra);
    return apply();
}

// MA 0x0003df50
std::uint8_t* mgD3DPointLight::getColor(std::uint8_t* bgra) const {
    copyColor(bgra, m_color);
    return bgra;
}

// MA 0x0003de30
bool mgD3DPointLight::setPosition(const Vec3& position) {
    m_position = position;
    return apply();
}

// MA 0x0003de00
bool mgD3DPointLight::setSpecular(const std::uint8_t* bgra) {
    copyColor(m_specular, bgra);
    return apply();
}

// MA 0x0003de60
bool mgD3DPointLight::setRange(float range) {
    m_range = range;
    return apply();
}

// MA 0x0003dee0
Vec3* mgD3DPointLight::getPosition(Vec3* out) const {
    *out = m_position;
    return out;
}

// MA 0x0003df70
std::uint8_t* mgD3DPointLight::getSpecular(std::uint8_t* bgra) const {
    copyColor(bgra, m_specular);
    return bgra;
}

// --- mgD3DSpotLight --------------------------------------------------------------------------

// MA 0x0003e110
mgD3DSpotLight::mgD3DSpotLight(xgfx::Device* device, std::int32_t index) : m_device(device), m_index(index) {
    m_transform.setIdentityEuler();
}

// MA 0x0003e300
mgD3DSpotLight::~mgD3DSpotLight() {
    if (m_enabled) {
        m_enabled = false;
        apply();
    }
}

// MA 0x0003df90 mgD3DSpotLight::Apply: type 2, diffuse and specular from the
// bytes, the position, the rotation's direction, the range, falloff 1,
// attenuation (1, 0, 2 / range^2), the cone angles.
xgfx::D3DLIGHT8 mgD3DSpotLight::d3dLight() {
    x::D3DLIGHT8 light{};
    light.Type = x::D3DLIGHT_SPOT;
    light.Diffuse = colorValue(m_color);
    light.Specular = colorValue(m_specular);
    light.Position = {m_position.x, m_position.y, m_position.z};
    Vec3 direction;
    Vec3 up;
    m_transform.getDirectionUp(&direction, &up);
    light.Direction = {direction.x, direction.y, direction.z};
    light.Range = m_range;
    light.Attenuation2 = quadraticAttenuation(m_range);
    light.Theta = m_theta;
    light.Phi = m_phi;
    light.Falloff = 1.0f;
    light.Attenuation0 = 1.0f;
    light.Attenuation1 = 0.0f;
    return light;
}

// slot 6 MA 0x0003e290, MA 0x0003df90 mgD3DSpotLight::Apply
bool mgD3DSpotLight::apply() {
    x::D3DLIGHT8 light{};
    if (m_enabled)
        light = d3dLight();
    return writeLight(m_device, m_index, m_enabled, light);
}

// MA 0x0003e1b0
bool mgD3DSpotLight::enable(bool on) {
    m_enabled = on;
    return apply();
}

// MA 0x0003e1c0
bool mgD3DSpotLight::setColor(const std::uint8_t* bgra) {
    copyColor(m_color, bgra);
    return apply();
}

// MA 0x0003df50
std::uint8_t* mgD3DSpotLight::getColor(std::uint8_t* bgra) const {
    copyColor(bgra, m_color);
    return bgra;
}

// MA 0x0003e220
bool mgD3DSpotLight::setPosition(const Vec3& position) {
    m_position = position;
    return apply();
}

// MA 0x0003dee0
Vec3* mgD3DSpotLight::getPosition(Vec3* out) const {
    *out = m_position;
    return out;
}

// MA 0x0003e250
bool mgD3DSpotLight::setTransform(const Transform& transform) {
    if (&transform != &m_transform)
        m_transform = transform;
    return apply();
}

// MA 0x0003df70
std::uint8_t* mgD3DSpotLight::getSpecular(std::uint8_t* bgra) const {
    copyColor(bgra, m_specular);
    return bgra;
}

// MA 0x0003e1f0
bool mgD3DSpotLight::setSpecular(const std::uint8_t* bgra) {
    copyColor(m_specular, bgra);
    return apply();
}

// MA 0x0003e2a0
bool mgD3DSpotLight::setRange(float range) {
    m_range = range;
    return apply();
}

// MA 0x0003e2c0
bool mgD3DSpotLight::setTheta(float theta) {
    m_theta = theta;
    return apply();
}

// MA 0x0003e2e0
bool mgD3DSpotLight::setPhi(float phi) {
    m_phi = phi;
    return apply();
}

} // namespace ma::engine
