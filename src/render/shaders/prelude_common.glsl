// The RHI's shader library, included in every shader after the backend
// prelude (prelude_vk.glsl / prelude_gl.glsl) and a stage define (MA_VERTEX
// or MA_FRAGMENT): vertex input locations, the per-draw fixed-function block
// (maFixed, filled from DrawCall::fixed by the device) and the parts of
// Direct3D's fixed function that run in shaders: XYZRHW positions, the
// backend clip conventions, point sizes and sprites, the alpha test and
// table fog. Shaders compiled at runtime (Device::createShader) also get the
// standard vertex inputs (MA_STANDARD_INPUTS) and their texture stages
// maTex0..maTex3.

// Vertex input locations, one per VertexSemantic (render/Types.h).
#define MA_LOC_POSITION 0
#define MA_LOC_BLENDWEIGHT 1
#define MA_LOC_NORMAL 2
#define MA_LOC_PSIZE 3
#define MA_LOC_DIFFUSE 4
#define MA_LOC_SPECULAR 5
#define MA_LOC_TEXCOORD0 6
#define MA_LOC_TEXCOORD1 7
#define MA_LOC_TEXCOORD2 8
#define MA_LOC_TEXCOORD3 9

// detail::GpuFixedBlock (render/GpuConstants.h).
FIXED_BLOCK {
    ivec4 info;        // vertex semantics present, MA_FIXED_* flags, alpha CompareOp, FogMode
    vec4 viewport;     // the pass viewport: x, y, width, height (target pixels)
    vec4 rhwViewport;  // the space of XYZRHW positions and point sizes: x, y, width, height
    vec4 misc;         // y flip, target pixels per rhwViewport pixel, alpha reference (0..255), max point size
    vec4 screenOffset; // xy, rhwViewport pixels; z the subpixel grid (0 = off)
    vec4 fogColor;
    vec4 fogParams;    // start, end, density
    vec4 pointParams;  // size, min, max (rhwViewport pixels)
    vec4 pointScale;   // A, B, C
} maFixed;

const int MA_FIXED_PRETRANSFORMED = 1;
const int MA_FIXED_POINT_SPRITE = 2;
const int MA_FIXED_POINT_SCALE = 4;
const int MA_FIXED_ALPHA_TEST = 8;

// The engine uses Direct3D's clip space (y up, depth 0..1). Vulkan flips y
// with a negative viewport height. OpenGL 3.3 clips depth to -1..1, and
// renders offscreen targets upside down (misc.x = -1) so that they are
// stored top row first as on Vulkan.
vec4 clipFixup(vec4 p) {
#ifdef MA_OPENGL
    return vec4(p.x, p.y * maFixed.misc.x, p.z * 2.0 - p.w, p.w);
#else
    return p;
#endif
}

bool ma_pretransformed() {
    return (maFixed.info.y & MA_FIXED_PRETRANSFORMED) != 0;
}

// A point size in rhwViewport pixels (the original's screen), in target
// pixels, clamped to what the device rasterises.
float ma_pointSizePixels(float size) {
    return clamp(size * maFixed.misc.y, 1.0, maFixed.misc.w);
}

#ifdef MA_VERTEX

// The clip-space position of an XYZRHW vertex: x and y in rhwViewport
// pixels, z the depth 0..1, w = 1 / rhw.
vec4 ma_rhwToClip(vec4 p) {
    float w = p.w != 0.0 ? 1.0 / p.w : 1.0;
    vec2 ndc = vec2((p.x - maFixed.rhwViewport.x) / maFixed.rhwViewport.z * 2.0 - 1.0,
                    1.0 - (p.y - maFixed.rhwViewport.y) / maFixed.rhwViewport.w * 2.0);
    return vec4(ndc * w, p.z * w, w);
}

// gl_Position from a clip-space position: the screen-space offset, the
// subpixel grid (FixedState::subpixelGrid), then the backend's clip
// conventions.
//
// With a grid of n, the screen position in rhwViewport pixels (the
// original's back buffer, viewport origin included) is cut towards zero to
// a multiple of 1/n, as the NV2A cuts it to 4 fractional bits (n = 16) before
// it rasterises; the host then decides the pixels whose centres lie on an
// edge by its top-left rule, as the NV2A does. Where the target is scaled
// (target pixels per rhwViewport pixel other than 1), a pre-transformed
// position that lands on a back-buffer pixel centre moves to that pixel's
// top-left corner, in x and y separately: an edge through a pixel centre
// starts the pixel when it is a left or top edge and ends the one before
// when it is a right or bottom edge, so the pixels it bounds are the ones it
// bounds in the back buffer, at any scale (the 2D layer's rectangles whose
// corners are on integers then cover the whole back-buffer pixels they
// cover at 1x, the screen's first row and column included).
vec4 ma_finishPosition(vec4 clip) {
    clip.xy += maFixed.screenOffset.xy * vec2(2.0 / maFixed.rhwViewport.z, -2.0 / maFixed.rhwViewport.w) * clip.w;
    float grid = maFixed.screenOffset.z;
    if (grid > 0.0 && clip.w > 0.0) {
        vec2 origin = maFixed.rhwViewport.xy;
        vec2 size = maFixed.rhwViewport.zw;
        vec2 ndc = clip.xy / clip.w;
        vec2 p = origin + vec2(ndc.x + 1.0, 1.0 - ndc.y) * 0.5 * size;
        p = trunc(p * grid) / grid;
        if (ma_pretransformed()) {
            vec2 scale = maFixed.viewport.zw / size;
            vec2 centre = vec2(equal(fract(p), vec2(0.5))) * vec2(notEqual(scale, vec2(1.0)));
            p -= 0.5 * centre;
        }
        vec2 q = (p - origin) / size * 2.0;
        clip.xy = vec2(q.x - 1.0, 1.0 - q.y) * clip.w;
    }
    return clipFixup(clip);
}

// Direct3D's fixed-function point size, in target pixels: `size` (the
// vertex's, or D3DRS_POINTSIZE), with POINTSCALEENABLE scaled by the eye
// distance as rhwViewport.height * size * sqrt(1 / (A + B*d + C*d^2)), then
// clamped to POINTSIZE_MIN..POINTSIZE_MAX.
float ma_pointSize(float size, vec3 eyePosition) {
    if ((maFixed.info.y & MA_FIXED_POINT_SCALE) != 0 && !ma_pretransformed()) {
        float d = length(eyePosition);
        size = maFixed.rhwViewport.w * size *
               sqrt(1.0 / (maFixed.pointScale.x + maFixed.pointScale.y * d + maFixed.pointScale.z * d * d));
    }
    return ma_pointSizePixels(clamp(size, maFixed.pointParams.y, maFixed.pointParams.z));
}

#ifdef MA_STANDARD_INPUTS
// Missing elements read Direct3D's defaults (render::kVertexDefaults).
ATTR(MA_LOC_POSITION) vec4 maInPosition; // xyz1, or xyzrhw when pretransformed
ATTR(MA_LOC_BLENDWEIGHT) vec4 maInBlendWeight;
ATTR(MA_LOC_NORMAL) vec3 maInNormal;
ATTR(MA_LOC_PSIZE) float maInPointSize;
ATTR(MA_LOC_DIFFUSE) vec4 maInDiffuse;
ATTR(MA_LOC_SPECULAR) vec4 maInSpecular;
ATTR(MA_LOC_TEXCOORD0) vec4 maInTexCoord0;
ATTR(MA_LOC_TEXCOORD1) vec4 maInTexCoord1;
ATTR(MA_LOC_TEXCOORD2) vec4 maInTexCoord2;
ATTR(MA_LOC_TEXCOORD3) vec4 maInTexCoord3;

bool ma_hasInput(int location) {
    return (maFixed.info.x & (1 << location)) != 0;
}
// The vertex's point size, or D3DRS_POINTSIZE without one.
float ma_inPointSize() {
    return ma_hasInput(MA_LOC_PSIZE) ? maInPointSize : maFixed.pointParams.x;
}
#endif // MA_STANDARD_INPUTS

#endif // MA_VERTEX

#ifdef MA_FRAGMENT

// Texture coordinates across a point sprite (POINTSPRITEENABLE): (0, 0) at
// the top-left corner of the point, else `uv`.
vec2 ma_spriteCoord(vec2 uv) {
    return (maFixed.info.y & MA_FIXED_POINT_SPRITE) != 0 ? gl_PointCoord : uv;
}

// a FUNC b for a CompareOp (render/Types.h).
bool ma_compare(int func, float a, float b) {
    switch (func) {
    case 0: return false;
    case 1: return a < b;
    case 2: return a == b;
    case 3: return a <= b;
    case 4: return a > b;
    case 5: return a != b;
    case 6: return a >= b;
    default: return true;
    }
}

// D3DRS_ALPHATESTENABLE/ALPHAFUNC/ALPHAREF on the alpha quantised to 8 bits.
bool ma_alphaTestPasses(float alpha) {
    if ((maFixed.info.y & MA_FIXED_ALPHA_TEST) == 0)
        return true;
    return ma_compare(maFixed.info.z, floor(clamp(alpha, 0.0, 1.0) * 255.0 + 0.5), maFixed.misc.z);
}
void ma_alphaTest(float alpha) {
    if (!ma_alphaTestPasses(alpha))
        discard;
}

// The fog factor (1 = no fog) at eye-space depth `depth` (D3DRS_FOGTABLEMODE).
float ma_fogFactor(float depth) {
    int mode = maFixed.info.w;
    if (mode == 0)
        return 1.0;
    float f;
    if (mode == 1) {
        // FOGSTART == FOGEND: the D3D library's slope of 8192 per unit
        // (MA 0x0026dcb0), a step at the end rather than a division by 0.
        float range = maFixed.fogParams.y - maFixed.fogParams.x;
        f = range != 0.0 ? (maFixed.fogParams.y - depth) / range : (maFixed.fogParams.y - depth) * 8192.0;
    } else {
        float t = depth * maFixed.fogParams.z;
        f = exp(mode == 2 ? -t : -(t * t));
    }
    return clamp(f, 0.0, 1.0);
}
vec4 ma_applyFog(vec4 color, float depth) {
    return vec4(mix(maFixed.fogColor.rgb, color.rgb, ma_fogFactor(depth)), color.a);
}

#endif // MA_FRAGMENT
