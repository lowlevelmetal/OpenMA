// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
// Composites the 3D scene onto the window: a plain copy, point sampled at
// the window's size, bilinear when the render scale differs (the sampler
// the backend binds). The Xbox gamma ramp (SetGammaRamp) belongs here when
// it is ported.

TEXTURE0 uScene;

IN(0) vec2 vUv;

layout(location = 0) out vec4 oColor;

void main() { oColor = vec4(texture(uScene, vUv).rgb, 1.0); }
