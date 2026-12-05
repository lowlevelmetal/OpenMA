#pragma once

// The Direct3D 8 (Xbox, XDK 4831) vocabulary the game uses: render state and
// texture stage state indices, their values, the structures passed to the
// device (D3DMATERIAL8, D3DLIGHT8, D3DVIEWPORT8, D3DPRESENT_PARAMETERS,
// D3DPIXELSHADERDEF), the vertex shader declaration tokens and the Xbox
// texture formats. Names are the XDK's so that ported code reads like the
// original calls; the values are the Xbox's, which differ from PC Direct3D 8
// in many places (render states, primitive types, texture formats, blend and
// compare values are OpenGL-style enumerants, colour write bits).
//
// Where the values come from (docs/parity/xgfx.md):
//   * render states 0..91 (simple): the D3D library's method table at
//     0x002e87c8, indexed by state in D3DDevice_SetRenderStateNotInline
//     (0x00266e60), maps each to one NV2A method; 92..135 (deferred): the
//     dirty-flag table at 0x002e85a8 groups them (fog, lighting, points);
//     136..165 (complex): the handler table at 0x00271780 + state * 4; each
//     handler was read and its NV2A method checked;
//   * texture stage states: D3DDevice_SetTextureStageStateNotInline
//     (0x00267890) and the game's calls (render.md 2.1);
//   * the remaining values: the XDK's d3d8types.h as publicly documented,
//     checked against the game's calls where it makes them (inferred).

#include <array>
#include <bit>
#include <cstdint>

namespace ma::xgfx {

using D3DCOLOR = std::uint32_t; // 0xAARRGGBB

constexpr D3DCOLOR D3DCOLOR_ARGB(std::uint32_t a, std::uint32_t r, std::uint32_t g, std::uint32_t b) {
    return ((a & 0xFF) << 24) | ((r & 0xFF) << 16) | ((g & 0xFF) << 8) | (b & 0xFF);
}

// --- Render states (D3DRENDERSTATETYPE) ----------------------------------------------

// Simple states (< D3DRS_SIMPLE_MAX): one NV2A method each. 0..56 are the
// pixel shader (register combiner) registers, laid out as D3DPIXELSHADERDEF's
// first 57 dwords; D3DDevice_SetPixelShader copies them here.
inline constexpr std::uint32_t D3DRS_PSALPHAINPUTS0 = 0; // .. 7
inline constexpr std::uint32_t D3DRS_PSFINALCOMBINERINPUTSABCD = 8;
inline constexpr std::uint32_t D3DRS_PSFINALCOMBINERINPUTSEFG = 9;
inline constexpr std::uint32_t D3DRS_PSCONSTANT0_0 = 10;   // .. 17
inline constexpr std::uint32_t D3DRS_PSCONSTANT1_0 = 18;   // .. 25
inline constexpr std::uint32_t D3DRS_PSALPHAOUTPUTS0 = 26; // .. 33
inline constexpr std::uint32_t D3DRS_PSRGBINPUTS0 = 34;    // .. 41
inline constexpr std::uint32_t D3DRS_PSCOMPAREMODE = 42;
inline constexpr std::uint32_t D3DRS_PSFINALCOMBINERCONSTANT0 = 43;
inline constexpr std::uint32_t D3DRS_PSFINALCOMBINERCONSTANT1 = 44;
inline constexpr std::uint32_t D3DRS_PSRGBOUTPUTS0 = 45; // .. 52
inline constexpr std::uint32_t D3DRS_PSCOMBINERCOUNT = 53;
inline constexpr std::uint32_t D3DRS_PS_RESERVED = 54;
inline constexpr std::uint32_t D3DRS_PSDOTMAPPING = 55;
inline constexpr std::uint32_t D3DRS_PSINPUTTEXTURE = 56;
inline constexpr std::uint32_t D3DRS_ZFUNC = 57;
inline constexpr std::uint32_t D3DRS_ALPHAFUNC = 58;
inline constexpr std::uint32_t D3DRS_ALPHABLENDENABLE = 59;
inline constexpr std::uint32_t D3DRS_ALPHATESTENABLE = 60;
inline constexpr std::uint32_t D3DRS_ALPHAREF = 61;
inline constexpr std::uint32_t D3DRS_SRCBLEND = 62;
inline constexpr std::uint32_t D3DRS_DESTBLEND = 63;
inline constexpr std::uint32_t D3DRS_ZWRITEENABLE = 64;
inline constexpr std::uint32_t D3DRS_DITHERENABLE = 65;
inline constexpr std::uint32_t D3DRS_SHADEMODE = 66;
inline constexpr std::uint32_t D3DRS_COLORWRITEENABLE = 67;
inline constexpr std::uint32_t D3DRS_STENCILZFAIL = 68;
inline constexpr std::uint32_t D3DRS_STENCILPASS = 69;
inline constexpr std::uint32_t D3DRS_STENCILFUNC = 70;
inline constexpr std::uint32_t D3DRS_STENCILREF = 71;
inline constexpr std::uint32_t D3DRS_STENCILMASK = 72;
inline constexpr std::uint32_t D3DRS_STENCILWRITEMASK = 73;
inline constexpr std::uint32_t D3DRS_BLENDOP = 74;
inline constexpr std::uint32_t D3DRS_BLENDCOLOR = 75;
inline constexpr std::uint32_t D3DRS_SWATHWIDTH = 76;
inline constexpr std::uint32_t D3DRS_POLYGONOFFSETZSLOPESCALE = 77; // float
inline constexpr std::uint32_t D3DRS_POLYGONOFFSETZOFFSET = 78;     // float
inline constexpr std::uint32_t D3DRS_POINTOFFSETENABLE = 79;
inline constexpr std::uint32_t D3DRS_WIREFRAMEOFFSETENABLE = 80;
inline constexpr std::uint32_t D3DRS_SOLIDOFFSETENABLE = 81;
inline constexpr std::uint32_t D3DRS_DEPTHCLIPCONTROL = 82;
inline constexpr std::uint32_t D3DRS_STIPPLEENABLE = 83;
inline constexpr std::uint32_t D3DRS_SIMPLE_MAX = 92; // 84..91 unused in this XDK
// Deferred states (applied at the next draw).
inline constexpr std::uint32_t D3DRS_FOGENABLE = 92;
inline constexpr std::uint32_t D3DRS_FOGTABLEMODE = 93;
inline constexpr std::uint32_t D3DRS_FOGSTART = 94;   // float
inline constexpr std::uint32_t D3DRS_FOGEND = 95;     // float
inline constexpr std::uint32_t D3DRS_FOGDENSITY = 96; // float
inline constexpr std::uint32_t D3DRS_RANGEFOGENABLE = 97;
inline constexpr std::uint32_t D3DRS_WRAP0 = 98; // .. WRAP3 = 101
inline constexpr std::uint32_t D3DRS_LIGHTING = 102;
inline constexpr std::uint32_t D3DRS_SPECULARENABLE = 103;
inline constexpr std::uint32_t D3DRS_LOCALVIEWER = 104;
inline constexpr std::uint32_t D3DRS_COLORVERTEX = 105;
inline constexpr std::uint32_t D3DRS_BACKSPECULARMATERIALSOURCE = 106;
inline constexpr std::uint32_t D3DRS_BACKDIFFUSEMATERIALSOURCE = 107;
inline constexpr std::uint32_t D3DRS_BACKAMBIENTMATERIALSOURCE = 108;
inline constexpr std::uint32_t D3DRS_BACKEMISSIVEMATERIALSOURCE = 109;
inline constexpr std::uint32_t D3DRS_SPECULARMATERIALSOURCE = 110;
inline constexpr std::uint32_t D3DRS_DIFFUSEMATERIALSOURCE = 111;
inline constexpr std::uint32_t D3DRS_AMBIENTMATERIALSOURCE = 112;
inline constexpr std::uint32_t D3DRS_EMISSIVEMATERIALSOURCE = 113;
inline constexpr std::uint32_t D3DRS_BACKAMBIENT = 114;
inline constexpr std::uint32_t D3DRS_AMBIENT = 115;
inline constexpr std::uint32_t D3DRS_POINTSIZE = 116;     // float
inline constexpr std::uint32_t D3DRS_POINTSIZE_MIN = 117; // float
inline constexpr std::uint32_t D3DRS_POINTSPRITEENABLE = 118;
inline constexpr std::uint32_t D3DRS_POINTSCALEENABLE = 119;
inline constexpr std::uint32_t D3DRS_POINTSCALE_A = 120;  // float
inline constexpr std::uint32_t D3DRS_POINTSCALE_B = 121;  // float
inline constexpr std::uint32_t D3DRS_POINTSCALE_C = 122;  // float
inline constexpr std::uint32_t D3DRS_POINTSIZE_MAX = 123; // float
inline constexpr std::uint32_t D3DRS_PATCHEDGESTYLE = 124;
inline constexpr std::uint32_t D3DRS_PATCHSEGMENTS = 125;
inline constexpr std::uint32_t D3DRS_DEFERRED_MAX = 136;
// Complex states (a handler each, table 0x00271780).
inline constexpr std::uint32_t D3DRS_PSTEXTUREMODES = 136;
inline constexpr std::uint32_t D3DRS_VERTEXBLEND = 137;
inline constexpr std::uint32_t D3DRS_FOGCOLOR = 138;
inline constexpr std::uint32_t D3DRS_FILLMODE = 139;
inline constexpr std::uint32_t D3DRS_BACKFILLMODE = 140;
inline constexpr std::uint32_t D3DRS_TWOSIDEDLIGHTING = 141;
inline constexpr std::uint32_t D3DRS_NORMALIZENORMALS = 142;
inline constexpr std::uint32_t D3DRS_ZENABLE = 143;
inline constexpr std::uint32_t D3DRS_STENCILENABLE = 144;
inline constexpr std::uint32_t D3DRS_STENCILFAIL = 145;
inline constexpr std::uint32_t D3DRS_FRONTFACE = 146;
inline constexpr std::uint32_t D3DRS_CULLMODE = 147;
inline constexpr std::uint32_t D3DRS_TEXTUREFACTOR = 148;
inline constexpr std::uint32_t D3DRS_ZBIAS = 149;
inline constexpr std::uint32_t D3DRS_LOGICOP = 150;
inline constexpr std::uint32_t D3DRS_EDGEANTIALIAS = 151;
inline constexpr std::uint32_t D3DRS_MULTISAMPLEANTIALIAS = 152;
inline constexpr std::uint32_t D3DRS_MULTISAMPLEMASK = 153;
inline constexpr std::uint32_t D3DRS_MULTISAMPLEMODE = 154;
inline constexpr std::uint32_t D3DRS_MULTISAMPLERENDERTARGETMODE = 155;
inline constexpr std::uint32_t D3DRS_SHADOWFUNC = 156;
inline constexpr std::uint32_t D3DRS_LINEWIDTH = 157; // float
inline constexpr std::uint32_t D3DRS_SAMPLEALPHA = 158;
inline constexpr std::uint32_t D3DRS_DXT1NOISEENABLE = 159;
inline constexpr std::uint32_t D3DRS_YUVENABLE = 160;
inline constexpr std::uint32_t D3DRS_OCCLUSIONCULLENABLE = 161;
inline constexpr std::uint32_t D3DRS_STENCILCULLENABLE = 162;
inline constexpr std::uint32_t D3DRS_ROPZCMPALWAYSREAD = 163;
inline constexpr std::uint32_t D3DRS_ROPZREAD = 164;
inline constexpr std::uint32_t D3DRS_DONOTCULLUNCOMPRESSED = 165;
inline constexpr std::uint32_t D3DRS_MAX = 166; // the game's RenderStateCache has 166 slots (render.md 3.3)

// --- Texture stage states (D3DTEXTURESTAGESTATETYPE) ----------------------------------

inline constexpr std::uint32_t D3DTSS_ADDRESSU = 0;
inline constexpr std::uint32_t D3DTSS_ADDRESSV = 1;
inline constexpr std::uint32_t D3DTSS_ADDRESSW = 2;
inline constexpr std::uint32_t D3DTSS_MAGFILTER = 3;
inline constexpr std::uint32_t D3DTSS_MINFILTER = 4;
inline constexpr std::uint32_t D3DTSS_MIPFILTER = 5;
inline constexpr std::uint32_t D3DTSS_MIPMAPLODBIAS = 6; // float
inline constexpr std::uint32_t D3DTSS_MAXMIPLEVEL = 7;
inline constexpr std::uint32_t D3DTSS_MAXANISOTROPY = 8;
inline constexpr std::uint32_t D3DTSS_COLORKEYOP = 9;
inline constexpr std::uint32_t D3DTSS_COLORSIGN = 10;
inline constexpr std::uint32_t D3DTSS_ALPHAKILL = 11;
inline constexpr std::uint32_t D3DTSS_COLOROP = 12;
inline constexpr std::uint32_t D3DTSS_COLORARG0 = 13;
inline constexpr std::uint32_t D3DTSS_COLORARG1 = 14;
inline constexpr std::uint32_t D3DTSS_COLORARG2 = 15;
inline constexpr std::uint32_t D3DTSS_ALPHAOP = 16;
inline constexpr std::uint32_t D3DTSS_ALPHAARG0 = 17;
inline constexpr std::uint32_t D3DTSS_ALPHAARG1 = 18;
inline constexpr std::uint32_t D3DTSS_ALPHAARG2 = 19;
inline constexpr std::uint32_t D3DTSS_RESULTARG = 20;
inline constexpr std::uint32_t D3DTSS_TEXTURETRANSFORMFLAGS = 21;
inline constexpr std::uint32_t D3DTSS_BUMPENVMAT00 = 22;
inline constexpr std::uint32_t D3DTSS_BUMPENVMAT01 = 23;
inline constexpr std::uint32_t D3DTSS_BUMPENVMAT11 = 24;
inline constexpr std::uint32_t D3DTSS_BUMPENVMAT10 = 25;
inline constexpr std::uint32_t D3DTSS_BUMPENVLSCALE = 26;
inline constexpr std::uint32_t D3DTSS_BUMPENVLOFFSET = 27;
inline constexpr std::uint32_t D3DTSS_TEXCOORDINDEX = 28;
inline constexpr std::uint32_t D3DTSS_BORDERCOLOR = 29;
inline constexpr std::uint32_t D3DTSS_COLORKEYCOLOR = 30;
inline constexpr std::uint32_t D3DTSS_MAX = 32;

inline constexpr std::uint32_t kStageCount = 4; // the NV2A's texture stages

// D3DTEXTUREOP (the Xbox order; the game uses 1, 2, 4, 5, 7, 0xb, 0xd, 0xf
// and 0x16, render.md 2.1).
inline constexpr std::uint32_t D3DTOP_DISABLE = 1;
inline constexpr std::uint32_t D3DTOP_SELECTARG1 = 2;
inline constexpr std::uint32_t D3DTOP_SELECTARG2 = 3;
inline constexpr std::uint32_t D3DTOP_MODULATE = 4;
inline constexpr std::uint32_t D3DTOP_MODULATE2X = 5;
inline constexpr std::uint32_t D3DTOP_MODULATE4X = 6;
inline constexpr std::uint32_t D3DTOP_ADD = 7;
inline constexpr std::uint32_t D3DTOP_ADDSIGNED = 8;
inline constexpr std::uint32_t D3DTOP_ADDSIGNED2X = 9;
inline constexpr std::uint32_t D3DTOP_SUBTRACT = 10;
inline constexpr std::uint32_t D3DTOP_ADDSMOOTH = 11;
inline constexpr std::uint32_t D3DTOP_BLENDDIFFUSEALPHA = 12;
inline constexpr std::uint32_t D3DTOP_BLENDCURRENTALPHA = 13;
inline constexpr std::uint32_t D3DTOP_BLENDTEXTUREALPHA = 14;
inline constexpr std::uint32_t D3DTOP_BLENDFACTORALPHA = 15;
inline constexpr std::uint32_t D3DTOP_BLENDTEXTUREALPHAPM = 16;
inline constexpr std::uint32_t D3DTOP_PREMODULATE = 17;
inline constexpr std::uint32_t D3DTOP_MODULATEALPHA_ADDCOLOR = 18;
inline constexpr std::uint32_t D3DTOP_MODULATECOLOR_ADDALPHA = 19;
inline constexpr std::uint32_t D3DTOP_MODULATEINVALPHA_ADDCOLOR = 20;
inline constexpr std::uint32_t D3DTOP_MODULATEINVCOLOR_ADDALPHA = 21;
inline constexpr std::uint32_t D3DTOP_DOTPRODUCT3 = 22;
inline constexpr std::uint32_t D3DTOP_MULTIPLYADD = 23;
inline constexpr std::uint32_t D3DTOP_LERP = 24;
inline constexpr std::uint32_t D3DTOP_BUMPENVMAP = 25;
inline constexpr std::uint32_t D3DTOP_BUMPENVMAPLUMINANCE = 26;

// D3DTA_* texture arguments.
inline constexpr std::uint32_t D3DTA_SELECTMASK = 0x0F;
inline constexpr std::uint32_t D3DTA_DIFFUSE = 0;
inline constexpr std::uint32_t D3DTA_CURRENT = 1;
inline constexpr std::uint32_t D3DTA_TEXTURE = 2;
inline constexpr std::uint32_t D3DTA_TFACTOR = 3;
inline constexpr std::uint32_t D3DTA_SPECULAR = 4;
inline constexpr std::uint32_t D3DTA_TEMP = 5;
inline constexpr std::uint32_t D3DTA_COMPLEMENT = 0x10;
inline constexpr std::uint32_t D3DTA_ALPHAREPLICATE = 0x20;

// D3DTSS_TEXCOORDINDEX generation modes (high word).
inline constexpr std::uint32_t D3DTSS_TCI_PASSTHRU = 0x00000;
inline constexpr std::uint32_t D3DTSS_TCI_CAMERASPACENORMAL = 0x10000;
inline constexpr std::uint32_t D3DTSS_TCI_CAMERASPACEPOSITION = 0x20000;
inline constexpr std::uint32_t D3DTSS_TCI_CAMERASPACEREFLECTIONVECTOR = 0x30000;
inline constexpr std::uint32_t D3DTSS_TCI_SPHEREMAP = 0x40000;

// D3DTEXTURETRANSFORMFLAGS.
inline constexpr std::uint32_t D3DTTFF_DISABLE = 0;
inline constexpr std::uint32_t D3DTTFF_COUNT1 = 1;
inline constexpr std::uint32_t D3DTTFF_COUNT2 = 2;
inline constexpr std::uint32_t D3DTTFF_COUNT3 = 3;
inline constexpr std::uint32_t D3DTTFF_COUNT4 = 4;
inline constexpr std::uint32_t D3DTTFF_PROJECTED = 256;

// D3DTEXTUREADDRESS.
inline constexpr std::uint32_t D3DTADDRESS_WRAP = 1;
inline constexpr std::uint32_t D3DTADDRESS_MIRROR = 2;
inline constexpr std::uint32_t D3DTADDRESS_CLAMP = 3;
inline constexpr std::uint32_t D3DTADDRESS_BORDER = 4;
inline constexpr std::uint32_t D3DTADDRESS_CLAMPTOEDGE = 5;

// D3DTEXTUREFILTERTYPE.
inline constexpr std::uint32_t D3DTEXF_NONE = 0;
inline constexpr std::uint32_t D3DTEXF_POINT = 1;
inline constexpr std::uint32_t D3DTEXF_LINEAR = 2;
inline constexpr std::uint32_t D3DTEXF_ANISOTROPIC = 3;
inline constexpr std::uint32_t D3DTEXF_QUINCUNX = 4;
inline constexpr std::uint32_t D3DTEXF_GAUSSIANCUBIC = 5;

// --- Render state values ----------------------------------------------------------------

// D3DCMPFUNC.
inline constexpr std::uint32_t D3DCMP_NEVER = 0x200;
inline constexpr std::uint32_t D3DCMP_LESS = 0x201;
inline constexpr std::uint32_t D3DCMP_EQUAL = 0x202;
inline constexpr std::uint32_t D3DCMP_LESSEQUAL = 0x203;
inline constexpr std::uint32_t D3DCMP_GREATER = 0x204;
inline constexpr std::uint32_t D3DCMP_NOTEQUAL = 0x205;
inline constexpr std::uint32_t D3DCMP_GREATEREQUAL = 0x206;
inline constexpr std::uint32_t D3DCMP_ALWAYS = 0x207;

// D3DBLEND.
inline constexpr std::uint32_t D3DBLEND_ZERO = 0;
inline constexpr std::uint32_t D3DBLEND_ONE = 1;
inline constexpr std::uint32_t D3DBLEND_SRCCOLOR = 0x300;
inline constexpr std::uint32_t D3DBLEND_INVSRCCOLOR = 0x301;
inline constexpr std::uint32_t D3DBLEND_SRCALPHA = 0x302;
inline constexpr std::uint32_t D3DBLEND_INVSRCALPHA = 0x303;
inline constexpr std::uint32_t D3DBLEND_DESTALPHA = 0x304;
inline constexpr std::uint32_t D3DBLEND_INVDESTALPHA = 0x305;
inline constexpr std::uint32_t D3DBLEND_DESTCOLOR = 0x306;
inline constexpr std::uint32_t D3DBLEND_INVDESTCOLOR = 0x307;
inline constexpr std::uint32_t D3DBLEND_SRCALPHASAT = 0x308;
inline constexpr std::uint32_t D3DBLEND_CONSTANTCOLOR = 0x8001;
inline constexpr std::uint32_t D3DBLEND_INVCONSTANTCOLOR = 0x8002;
inline constexpr std::uint32_t D3DBLEND_CONSTANTALPHA = 0x8003;
inline constexpr std::uint32_t D3DBLEND_INVCONSTANTALPHA = 0x8004;

// D3DBLENDOP.
inline constexpr std::uint32_t D3DBLENDOP_ADD = 0x8006;
inline constexpr std::uint32_t D3DBLENDOP_MIN = 0x8007;
inline constexpr std::uint32_t D3DBLENDOP_MAX = 0x8008;
inline constexpr std::uint32_t D3DBLENDOP_SUBTRACT = 0x800A;
inline constexpr std::uint32_t D3DBLENDOP_REVSUBTRACT = 0x800B;

// D3DSTENCILOP.
inline constexpr std::uint32_t D3DSTENCILOP_ZERO = 0;
inline constexpr std::uint32_t D3DSTENCILOP_KEEP = 0x1E00;
inline constexpr std::uint32_t D3DSTENCILOP_REPLACE = 0x1E01;
inline constexpr std::uint32_t D3DSTENCILOP_INCRSAT = 0x1E02;
inline constexpr std::uint32_t D3DSTENCILOP_DECRSAT = 0x1E03;
inline constexpr std::uint32_t D3DSTENCILOP_INVERT = 0x150A;
inline constexpr std::uint32_t D3DSTENCILOP_INCR = 0x8507;
inline constexpr std::uint32_t D3DSTENCILOP_DECR = 0x8508;

// D3DCULL (compared with D3DRS_FRONTFACE by the CULLMODE/FRONTFACE handlers
// 0x00267200/0x00267270: the faces of the CULLMODE winding are culled).
inline constexpr std::uint32_t D3DCULL_NONE = 0;
inline constexpr std::uint32_t D3DCULL_CW = 0x900;
inline constexpr std::uint32_t D3DCULL_CCW = 0x901;
inline constexpr std::uint32_t D3DFRONT_CW = 0x900;
inline constexpr std::uint32_t D3DFRONT_CCW = 0x901;

// D3DFILLMODE, D3DSHADEMODE.
inline constexpr std::uint32_t D3DFILL_POINT = 0x1B00;
inline constexpr std::uint32_t D3DFILL_WIREFRAME = 0x1B01;
inline constexpr std::uint32_t D3DFILL_SOLID = 0x1B02;
inline constexpr std::uint32_t D3DSHADE_FLAT = 0x1D00;
inline constexpr std::uint32_t D3DSHADE_GOURAUD = 0x1D01;

// D3DFOGMODE (D3DRS_FOGTABLEMODE).
inline constexpr std::uint32_t D3DFOG_NONE = 0;
inline constexpr std::uint32_t D3DFOG_EXP = 1;
inline constexpr std::uint32_t D3DFOG_EXP2 = 2;
inline constexpr std::uint32_t D3DFOG_LINEAR = 3;

// D3DMATERIALCOLORSOURCE.
inline constexpr std::uint32_t D3DMCS_MATERIAL = 0;
inline constexpr std::uint32_t D3DMCS_COLOR1 = 1;
inline constexpr std::uint32_t D3DMCS_COLOR2 = 2;

// D3DZBUFFERTYPE (D3DRS_ZENABLE).
inline constexpr std::uint32_t D3DZB_FALSE = 0;
inline constexpr std::uint32_t D3DZB_TRUE = 1;
inline constexpr std::uint32_t D3DZB_USEW = 2;

// D3DCOLORWRITEENABLE: the NV2A colour mask layout (alpha, red, green, blue
// bytes), written unchanged to the hardware by D3DRS_COLORWRITEENABLE.
inline constexpr std::uint32_t D3DCOLORWRITEENABLE_RED = 1u << 16;
inline constexpr std::uint32_t D3DCOLORWRITEENABLE_GREEN = 1u << 8;
inline constexpr std::uint32_t D3DCOLORWRITEENABLE_BLUE = 1u << 0;
inline constexpr std::uint32_t D3DCOLORWRITEENABLE_ALPHA = 1u << 24;
inline constexpr std::uint32_t D3DCOLORWRITEENABLE_ALL = 0x01010101;

// D3DCLEAR flags (MA 0x00037820 maps the engine's 1/2/4 to 0xf0/1/2).
inline constexpr std::uint32_t D3DCLEAR_ZBUFFER = 0x01;
inline constexpr std::uint32_t D3DCLEAR_STENCIL = 0x02;
inline constexpr std::uint32_t D3DCLEAR_TARGET_R = 0x10;
inline constexpr std::uint32_t D3DCLEAR_TARGET_G = 0x20;
inline constexpr std::uint32_t D3DCLEAR_TARGET_B = 0x40;
inline constexpr std::uint32_t D3DCLEAR_TARGET_A = 0x80;
inline constexpr std::uint32_t D3DCLEAR_TARGET = 0xF0;

// D3DPRIMITIVETYPE (the game draws 1, 2, 4, 5 and 6).
inline constexpr std::uint32_t D3DPT_POINTLIST = 1;
inline constexpr std::uint32_t D3DPT_LINELIST = 2;
inline constexpr std::uint32_t D3DPT_LINELOOP = 3;
inline constexpr std::uint32_t D3DPT_LINESTRIP = 4;
inline constexpr std::uint32_t D3DPT_TRIANGLELIST = 5;
inline constexpr std::uint32_t D3DPT_TRIANGLESTRIP = 6;
inline constexpr std::uint32_t D3DPT_TRIANGLEFAN = 7;
inline constexpr std::uint32_t D3DPT_QUADLIST = 8;
inline constexpr std::uint32_t D3DPT_QUADSTRIP = 9;
inline constexpr std::uint32_t D3DPT_POLYGON = 10;

// D3DTRANSFORMSTATETYPE (the game sets 0, 1, 3 and 6).
inline constexpr std::uint32_t D3DTS_VIEW = 0;
inline constexpr std::uint32_t D3DTS_PROJECTION = 1;
inline constexpr std::uint32_t D3DTS_TEXTURE0 = 2; // .. TEXTURE3 = 5
inline constexpr std::uint32_t D3DTS_WORLD = 6;
inline constexpr std::uint32_t D3DTS_WORLD1 = 7;
inline constexpr std::uint32_t D3DTS_WORLD2 = 8;
inline constexpr std::uint32_t D3DTS_WORLD3 = 9;
inline constexpr std::uint32_t D3DTS_MAX = 10;

// D3DLIGHTTYPE.
inline constexpr std::uint32_t D3DLIGHT_POINT = 1;
inline constexpr std::uint32_t D3DLIGHT_SPOT = 2;
inline constexpr std::uint32_t D3DLIGHT_DIRECTIONAL = 3;

// D3DMULTISAMPLE_TYPE values BuildPresentParameters (0x000370b0) uses.
inline constexpr std::uint32_t D3DMULTISAMPLE_NONE = 0x0011;
inline constexpr std::uint32_t D3DMULTISAMPLE_2_SAMPLES_MULTISAMPLE_LINEAR = 0x1021;
inline constexpr std::uint32_t D3DMULTISAMPLE_2_SAMPLES_MULTISAMPLE_QUINCUNX = 0x1121;
inline constexpr std::uint32_t D3DMULTISAMPLE_2_SAMPLES_SUPERSAMPLE_HORIZONTAL_LINEAR = 0x2021;
inline constexpr std::uint32_t D3DMULTISAMPLE_2_SAMPLES_SUPERSAMPLE_VERTICAL_LINEAR = 0x2012;

// Presentation intervals (0x000370b0: vsync ? TWO_OR_IMMEDIATE : IMMEDIATE).
inline constexpr std::uint32_t D3DPRESENT_INTERVAL_DEFAULT = 0;
inline constexpr std::uint32_t D3DPRESENT_INTERVAL_ONE = 1;
inline constexpr std::uint32_t D3DPRESENT_INTERVAL_TWO = 2;
inline constexpr std::uint32_t D3DPRESENT_INTERVAL_IMMEDIATE = 0x80000000;
inline constexpr std::uint32_t D3DPRESENT_INTERVAL_TWO_OR_IMMEDIATE = 0x80000002;

// --- Texture formats (D3DFORMAT, Xbox) --------------------------------------------------

// Swizzled formats (Morton order in memory; see Swizzle.h).
inline constexpr std::uint32_t D3DFMT_L8 = 0x00;
inline constexpr std::uint32_t D3DFMT_AL8 = 0x01;
inline constexpr std::uint32_t D3DFMT_A1R5G5B5 = 0x02;
inline constexpr std::uint32_t D3DFMT_X1R5G5B5 = 0x03;
inline constexpr std::uint32_t D3DFMT_A4R4G4B4 = 0x04;
inline constexpr std::uint32_t D3DFMT_R5G6B5 = 0x05;
inline constexpr std::uint32_t D3DFMT_A8R8G8B8 = 0x06;
inline constexpr std::uint32_t D3DFMT_X8R8G8B8 = 0x07;
inline constexpr std::uint32_t D3DFMT_P8 = 0x0B;
inline constexpr std::uint32_t D3DFMT_A8 = 0x19;
inline constexpr std::uint32_t D3DFMT_A8L8 = 0x1A;
inline constexpr std::uint32_t D3DFMT_R6G5B5 = 0x27;
// Compressed (4x4 blocks, not swizzled).
inline constexpr std::uint32_t D3DFMT_DXT1 = 0x0C;
inline constexpr std::uint32_t D3DFMT_DXT2 = 0x0E; // = DXT3 (premultiplied naming, D3DXSetDXT3DXT5)
inline constexpr std::uint32_t D3DFMT_DXT3 = 0x0E;
inline constexpr std::uint32_t D3DFMT_DXT4 = 0x0F; // = DXT5
inline constexpr std::uint32_t D3DFMT_DXT5 = 0x0F;
// Linear formats (rows; the pitch a multiple of 64 bytes).
inline constexpr std::uint32_t D3DFMT_LIN_A1R5G5B5 = 0x10;
inline constexpr std::uint32_t D3DFMT_LIN_R5G6B5 = 0x11;
inline constexpr std::uint32_t D3DFMT_LIN_A8R8G8B8 = 0x12;
inline constexpr std::uint32_t D3DFMT_LIN_L8 = 0x13;
inline constexpr std::uint32_t D3DFMT_LIN_AL8 = 0x1B;
inline constexpr std::uint32_t D3DFMT_LIN_X1R5G5B5 = 0x1C;
inline constexpr std::uint32_t D3DFMT_LIN_A4R4G4B4 = 0x1D;
inline constexpr std::uint32_t D3DFMT_LIN_X8R8G8B8 = 0x1E;
inline constexpr std::uint32_t D3DFMT_LIN_A8 = 0x1F;
inline constexpr std::uint32_t D3DFMT_LIN_A8L8 = 0x20;
inline constexpr std::uint32_t D3DFMT_LIN_R6G5B5 = 0x37;
inline constexpr std::uint32_t D3DFMT_LIN_R5G5B5A1 = 0x3D; // engine format table 0x00345c58 entry 10
// YUV, depth.
inline constexpr std::uint32_t D3DFMT_YUY2 = 0x24;
inline constexpr std::uint32_t D3DFMT_UYVY = 0x25;
inline constexpr std::uint32_t D3DFMT_D24S8 = 0x2A;
inline constexpr std::uint32_t D3DFMT_F24S8 = 0x2B;
inline constexpr std::uint32_t D3DFMT_D16 = 0x2C;
inline constexpr std::uint32_t D3DFMT_F16 = 0x2D;
inline constexpr std::uint32_t D3DFMT_LIN_D24S8 = 0x2E;
inline constexpr std::uint32_t D3DFMT_LIN_F24S8 = 0x2F;
inline constexpr std::uint32_t D3DFMT_LIN_D16 = 0x30;
inline constexpr std::uint32_t D3DFMT_UNKNOWN = 0xFFFFFFFF;

// D3DUSAGE bits for resources.
inline constexpr std::uint32_t D3DUSAGE_RENDERTARGET = 0x00000001;
inline constexpr std::uint32_t D3DUSAGE_DEPTHSTENCIL = 0x00000002;

// --- Structures -----------------------------------------------------------------------

struct D3DCOLORVALUE {
    float r = 0, g = 0, b = 0, a = 0;
};
struct D3DVECTOR {
    float x = 0, y = 0, z = 0;
};

// 17 floats (D3DDevice_SetMaterial copies 17 dwords, render.md 2).
struct D3DMATERIAL8 {
    D3DCOLORVALUE Diffuse;
    D3DCOLORVALUE Ambient;
    D3DCOLORVALUE Specular;
    D3DCOLORVALUE Emissive;
    float Power = 0;
};
static_assert(sizeof(D3DMATERIAL8) == 17 * 4);

// 26 dwords (render.md 2: D3DDevice_SetLight).
struct D3DLIGHT8 {
    std::uint32_t Type = D3DLIGHT_DIRECTIONAL;
    D3DCOLORVALUE Diffuse;
    D3DCOLORVALUE Specular;
    D3DCOLORVALUE Ambient;
    D3DVECTOR Position;
    D3DVECTOR Direction; // the direction the light travels
    float Range = 0;
    float Falloff = 0;
    float Attenuation0 = 0;
    float Attenuation1 = 0;
    float Attenuation2 = 0;
    float Theta = 0; // inner cone angle (radians)
    float Phi = 0;   // outer cone angle (radians)
};
static_assert(sizeof(D3DLIGHT8) == 26 * 4);

struct D3DVIEWPORT8 {
    std::uint32_t X = 0, Y = 0, Width = 0, Height = 0;
    float MinZ = 0.0f, MaxZ = 1.0f;
};

struct D3DRECT {
    std::int32_t x1 = 0, y1 = 0, x2 = 0, y2 = 0;
};

// The parts of D3DPRESENT_PARAMETERS the game fills (0x000370b0).
struct D3DPRESENT_PARAMETERS {
    std::uint32_t BackBufferWidth = 640;
    std::uint32_t BackBufferHeight = 480;
    std::uint32_t BackBufferFormat = D3DFMT_X8R8G8B8;
    std::uint32_t BackBufferCount = 1;
    std::uint32_t MultiSampleType = D3DMULTISAMPLE_NONE;
    std::uint32_t SwapEffect = 1; // DISCARD
    bool EnableAutoDepthStencil = true;
    std::uint32_t AutoDepthStencilFormat = D3DFMT_D24S8;
    std::uint32_t Flags = 0;
    std::uint32_t FullScreen_RefreshRateInHz = 0;
    std::uint32_t FullScreen_PresentationInterval = D3DPRESENT_INTERVAL_IMMEDIATE;
};

// D3DGAMMARAMP: 256 entries per channel.
struct D3DGAMMARAMP {
    std::array<std::uint8_t, 256> red{};
    std::array<std::uint8_t, 256> green{};
    std::array<std::uint8_t, 256> blue{};
};

// The register combiner program of a pixel shader, 60 dwords (0xF0 bytes).
// The first 57 dwords are render states 0..56 (PSTextureModes goes to
// D3DRS_PSTEXTUREMODES); see Combiners.h for the encodings.
struct D3DPIXELSHADERDEF {
    std::uint32_t PSAlphaInputs[8];
    std::uint32_t PSFinalCombinerInputsABCD;
    std::uint32_t PSFinalCombinerInputsEFG;
    std::uint32_t PSConstant0[8];
    std::uint32_t PSConstant1[8];
    std::uint32_t PSAlphaOutputs[8];
    std::uint32_t PSRGBInputs[8];
    std::uint32_t PSCompareMode;
    std::uint32_t PSFinalCombinerConstant0;
    std::uint32_t PSFinalCombinerConstant1;
    std::uint32_t PSRGBOutputs[8];
    std::uint32_t PSCombinerCount;
    std::uint32_t PSTextureModes;
    std::uint32_t PSDotMapping;
    std::uint32_t PSInputTexture;
    std::uint32_t PSC0Mapping;
    std::uint32_t PSC1Mapping;
    std::uint32_t PSFinalCombinerConstants;
};
static_assert(sizeof(D3DPIXELSHADERDEF) == 60 * 4);

// --- Vertex shader declarations (D3DVSD tokens) ----------------------------------------

inline constexpr std::uint32_t D3DVSD_TOKEN_NOP = 0;
inline constexpr std::uint32_t D3DVSD_TOKEN_STREAM = 1;
inline constexpr std::uint32_t D3DVSD_TOKEN_STREAMDATA = 2;
inline constexpr std::uint32_t D3DVSD_TOKEN_TESSELLATOR = 3;
inline constexpr std::uint32_t D3DVSD_TOKEN_CONSTMEM = 4;
inline constexpr std::uint32_t D3DVSD_TOKEN_EXT = 5;
inline constexpr std::uint32_t D3DVSD_TOKEN_END = 7;

constexpr std::uint32_t D3DVSD_STREAM(std::uint32_t stream) {
    return (D3DVSD_TOKEN_STREAM << 29) | stream;
}
constexpr std::uint32_t D3DVSD_REG(std::uint32_t reg, std::uint32_t type) {
    return (D3DVSD_TOKEN_STREAMDATA << 29) | (type << 16) | reg;
}
constexpr std::uint32_t D3DVSD_SKIP(std::uint32_t dwords) {
    return (D3DVSD_TOKEN_STREAMDATA << 29) | 0x10000000 | (dwords << 16);
}
constexpr std::uint32_t D3DVSD_CONST(std::uint32_t reg, std::uint32_t count) {
    return (D3DVSD_TOKEN_CONSTMEM << 29) | (count << 25) | reg;
}
inline constexpr std::uint32_t D3DVSD_END = 0xFFFFFFFF;

// D3DVSDT data types (low nibble the NV2A type, high nibble the count). The
// game's declarations (0x00345bdc, 0x00345d54) use FLOAT1-3 and D3DCOLOR.
inline constexpr std::uint32_t D3DVSDT_FLOAT1 = 0x12;
inline constexpr std::uint32_t D3DVSDT_FLOAT2 = 0x22;
inline constexpr std::uint32_t D3DVSDT_FLOAT3 = 0x32;
inline constexpr std::uint32_t D3DVSDT_FLOAT4 = 0x42;
inline constexpr std::uint32_t D3DVSDT_D3DCOLOR = 0x40;
inline constexpr std::uint32_t D3DVSDT_SHORT2 = 0x25;
inline constexpr std::uint32_t D3DVSDT_SHORT4 = 0x45;
inline constexpr std::uint32_t D3DVSDT_NONE = 0x02;

// D3DVSDE input registers of FVF vertex shaders.
inline constexpr std::uint32_t D3DVSDE_POSITION = 0;
inline constexpr std::uint32_t D3DVSDE_BLENDWEIGHT = 1;
inline constexpr std::uint32_t D3DVSDE_NORMAL = 2;
inline constexpr std::uint32_t D3DVSDE_DIFFUSE = 3;
inline constexpr std::uint32_t D3DVSDE_SPECULAR = 4;
inline constexpr std::uint32_t D3DVSDE_FOG = 5;
inline constexpr std::uint32_t D3DVSDE_POINTSIZE = 6;
inline constexpr std::uint32_t D3DVSDE_BACKDIFFUSE = 7;
inline constexpr std::uint32_t D3DVSDE_BACKSPECULAR = 8;
inline constexpr std::uint32_t D3DVSDE_TEXCOORD0 = 9; // .. TEXCOORD3 = 12

// The vertex program header type of D3DDevice_CreateVertexShader (0x00263710):
// "x " (0x2078) for a program, "xs" (0x7378) for a state shader.
inline constexpr std::uint16_t kVertexProgramType = 0x2078;
inline constexpr std::uint16_t kVertexStateProgramType = 0x7378;

// Floats travel through SetRenderState / SetTextureStageState as their bits.
constexpr std::uint32_t FtoDW(float f) {
    return std::bit_cast<std::uint32_t>(f);
}
constexpr float DWtoF(std::uint32_t u) {
    return std::bit_cast<float>(u);
}

} // namespace ma::xgfx
