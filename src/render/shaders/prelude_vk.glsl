// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#version 450
#define MA_VULKAN 1
#define ATTR(n) layout(location = n) in
#define IN(n) layout(location = n) in
#define OUT(n) layout(location = n) out
// Set 0: per view (the frame constants). Set 1: per draw (the
// fixed-function block and the shader's own constants). Set 2: the four
// texture stages. The draw constants are push constants.
#define FRAME_BLOCK layout(set = 0, binding = 0, std140) uniform FrameBlock
#define FIXED_BLOCK layout(set = 1, binding = 0, std140) uniform FixedBlock
#define USER_BLOCK layout(set = 1, binding = 1, std140) uniform UserBlock
#define DRAW_BLOCK layout(push_constant, std430) uniform DrawBlock
#define TEXTURE_2D(n) layout(set = 2, binding = n) uniform sampler2D
#define TEXTURE_CUBE(n) layout(set = 2, binding = n) uniform samplerCube
#define TEXTURE0 TEXTURE_2D(0)
#define TEXTURE1 TEXTURE_2D(1)
#define VERTEX_ID gl_VertexIndex
