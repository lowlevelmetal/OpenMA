// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#version 330 core
#define MA_OPENGL 1
#define ATTR(n) layout(location = n) in
// GLSL 3.30 matches varyings by name (no location qualifiers).
#define IN(n) in
#define OUT(n) out
// GLSL 3.30 has no binding qualifiers: the device assigns the uniform block
// bindings (FrameBlock 0, DrawBlock 1, FixedBlock 2, UserBlock 3) and the
// texture units (stage n = unit n) by name after linking.
#define FRAME_BLOCK layout(std140) uniform FrameBlock
#define FIXED_BLOCK layout(std140) uniform FixedBlock
#define USER_BLOCK layout(std140) uniform UserBlock
#define DRAW_BLOCK layout(std140) uniform DrawBlock
#define TEXTURE_2D(n) uniform sampler2D
#define TEXTURE_CUBE(n) uniform samplerCube
#define TEXTURE0 TEXTURE_2D(0)
#define TEXTURE1 TEXTURE_2D(1)
#define VERTEX_ID gl_VertexID
