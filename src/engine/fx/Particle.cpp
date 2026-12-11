#include "engine/fx/Particle.h"

namespace ma::engine::mgfx {

namespace {

float blend(float a, float b, float t) {
    return a + (b - a) * t;
}

Vec3 blend(const Vec3& a, const Vec3& b, float t) {
    return {blend(a.x, b.x, t), blend(a.y, b.y, t), blend(a.z, b.z, t)};
}

} // namespace

void Particle::keepPrevious(std::uint32_t frame) {
    previousPosition = position;
    previousSize = size;
    previousRotation = rotation;
    for (int i = 0; i < 4; ++i)
        previousColor[i] = color[i];
    previousFrame = frame;
}

void Particle::resetPrevious(std::uint32_t frame) {
    keepPrevious(frame);
}

Particle Particle::drawState(float alpha, std::uint32_t frame) const {
    Particle out = *this;
    if (!(alpha < 1.0f) || previousFrame + 1 != frame)
        return out;
    const float t = alpha < 0.0f ? 0.0f : alpha;
    out.position = blend(previousPosition, position, t);
    out.size = blend(previousSize, size, t);
    out.rotation = blend(previousRotation, rotation, t);
    for (int i = 0; i < 4; ++i) {
        const float c = blend(static_cast<float>(previousColor[i]), static_cast<float>(color[i]), t);
        out.color[i] = static_cast<std::uint8_t>(c + 0.5f);
    }
    return out;
}

} // namespace ma::engine::mgfx
