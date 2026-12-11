# Parity record: E05 (materials and lights)

## Scope

Unit E05 of the port plan: the materials (`mgMaterial`, vtable 0x2ea908, 26
slots with the resource interface at +4, and its eight classes INTERNAL
0x2ea1d0, BASE 0x2eae78, ANIMATED 0x2eb590, ENV 0x2eb688, BUMP 0x2eb750,
DETAIL_BLENDED 0x2eb7f8, DETAIL 0x2eb8b0, SOLID 0x2eb970), their factory,
heap and manager (`MaterialManager`, vtable 0x2ea2c0), the rules of
`MaterialRenderState` (constructor, defaults, SetScale, Merge, Apply), the
renderer's lights (the abstract 0x2eaa68, the ambient light 0x2eaa84 the
maps called AmbientOverride, `mgD3DDirectionalLight` 0x2eaaa0, the point
light 0x2eaad0, the spot light 0x2eab08), and the helpers that sit in the
same translation units (FVFToVertexDeclaration, HashVertexShader,
D3DFormatToString). Maps: `render.md` 7, 9, 14.6; `vtables.md` 7.3-7.5;
`census.md` 4.10, 5; `world.md` 2.10.

Original address ranges: 0x3a090-0x3ad4e, 0x3ae00-0x3b415, 0x3c3f0-0x3e478,
0x3fa60-0x40146, 0x42360-0x42366, 0x42480-0x46b88 (the plan's), plus the
resource-cache bodies this unit had to port (0x26880-0x26920, 0x275a0-0x276a0,
0x26640, 0x1ff5d0-0x1ff670, see "Taken from other owners").

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/engine/render/materials/mgMaterial.h/.cpp` | 205 / 502 | P | mgMaterial, MaterialHeap::Alloc, the common parsers, Load/LoadFile, SetupPass, SetupLighting, the wireframe pass, ParseTiling |
| `src/engine/render/materials/BaseMaterial.h/.cpp` | 69 / 176 | P | BASE |
| `src/engine/render/materials/AnimatedMaterial.h/.cpp` | 113 / 279 | P | ANIMATED |
| `src/engine/render/materials/EnvMaterial.h/.cpp` | 69 / 234 | P | ENV |
| `src/engine/render/materials/BumpMaterial.h/.cpp` | 64 / 263 | P | BUMP |
| `src/engine/render/materials/DetailBlendedMaterial.h/.cpp` | 93 / 303 | P | DETAIL_BLENDED and its pixel shaders (read from the user's XBE) |
| `src/engine/render/materials/DetailMaterial.h/.cpp` | 76 / 307 | P | DETAIL |
| `src/engine/render/materials/SolidMaterial.h/.cpp` | 33 / 48 | P | SOLID |
| `src/engine/render/materials/InternalMaterial.h/.cpp` | 66 / 151 | P | the internal material (the screen overlay) |
| `src/engine/render/materials/MaterialManager.h/.cpp` | 76 / 180 | P | the manager, CreateByType, CreateFromIni, LoadMaterialFile |
| `src/engine/render/materials/D3DLight.h/.cpp` | 247 / 394 | P | the lights |
| `src/engine/render/materials/VertexDeclaration.h/.cpp` | 29 / 183 | P | FVFToVertexDeclaration, HashVertexShader, D3DFormatToString |
| `src/engine/render/MaterialRenderState.h/.cpp` | 90 / 230 | P | E03's struct extended (E03's three functions stay there) |
| `src/engine/core/ResourceCache.h/.cpp` | 127 / 133 | P | the resource interface, the content cache, File::GetCrc, the cache root |
| `src/engine/render/materials/E05Pending.h/.cpp`, `RegisterE05.cpp`, `E05.regunit` | 47 / 41, 13, 1 | O | the pending stubs (PLAN 4.7); the empty registration |

Tests: `tests/engine/render/test_materials.cpp` (render-state rules and
Apply's state sequence, the lights' D3DLIGHT8, the factory, loading SOLID,
BASE, ANIMATED, DETAIL and DETAIL_BLENDED from synthetic files, Clone, the
SOLID pass and the wireframe passes, BUMP's light vector, the content cache
through MaterialManager::Find on a synthetic archive, the declaration
helpers) and `tests/engine/render/test_retail_materials.cpp` (every one of
the 5,252 distinct retail .mat files made by CreateFromIni and loaded by
Load, compared field by field, bit for bit, with `fmt::readMaterial`).

## Functions

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `materialHeap`, `mgMaterial::operator new/delete` | `0x0003a550 MaterialHeap::Alloc` | deviation | the "GraphRend\Materials" heap made once with flag 0x1000; the memory comes from the C++ allocator (as the other ported heaps) |
| `MaterialManager::createByType` | `0x0003a5f0 MaterialFactory::CreateByType` | verified | 0-7 (SOLID, BASE, DETAIL, DETAIL_BLENDED, BUMP, ENV, ANIMATED, internal), one reference (slot 13); null and false for another type |
| `MaterialManager::createFromIni` | `0x0003a7f0 MaterialFactory::CreateFromIni` | verified | `[material]` type `" %s"` compared exactly, in the order BASE, SOLID, DETAIL, DETAIL_BLENDED, BUMP, ENV, ANIMATED; no reference |
| `MaterialManager::load` | `0x0003aa70 MaterialManager::LoadMaterialFile` (slot 1), `0x001ff000 IniFile::Parse` (stream) | verified | open flags 9; the folder pushed around CreateFromIni and Load; a failed Load deletes the material |
| `MaterialManager::find` | `0x0003a5b0 MaterialManager::Find` | verified | FindOrLoadByCrc, the resource converted back to the material |
| `MaterialManager::MaterialManager`, `~MaterialManager` | `0x0003ac30`, `0x0003ac90`, `0x0003ad30` (deleting) | verified | the destructor unsets the device's stages 0-3, deletes every listed material |
| `MaterialManager::deleteAll`, `remove`, `create`, `link` | `0x0003abc0`, `0x0003abf0` (slot 3), `0x00212410` (slot 4, ReturnZero), `0x0003ad50` (STLport list push_back) | deviation | the list holds the resource pointers; Remove finds the node by value instead of the node kept at material +0x94 (same result, linear time) |
| `mgMaterial::mgMaterial`, `~mgMaterial` | `0x0003cdb0`, `0x0003c3a0`, `0x0003c700`/`0x0003c6f0` (deleting, nofunc and thunk), `0x0003d0f0` | verified | white D3D material (diffuse, ambient (1,1,1,0.5), specular alpha 1), base diffuse (1,1,1,0.5), both states constructed then given the defaults, one pass; joins the owner's list (OpenMA: none without an owner) |
| `mgMaterial::clone` | `0x0003c3f0 mgMaterial::Clone` | verified | assembly read: CreateByType on the owner (resource +0xc), then the copy's slot 3; a failed copy is released |
| `mgMaterial::copyFrom` | `0x0003c440 mgMaterial::CopyFrom` | verified | +0x18..+0x8c (not +0x90 correct_shading), and the unique flag |
| `mgMaterial::setRenderState`, `renderState` | `0x0003c720`, `0x0003c550` | verified | the renderer's cached material flushed, slot 22 again |
| `setDiffuse`, `setSelfIllumination`, `setSpecular`, `diffuse` | `0x0003c5c0`, `0x0003c610`, `0x0003c660`, `0x0003c840` | verified | bytes (blue, green, red); x87: each `byte * k` (and `* strength * k`) rounded once at its store, k = 1/255 (0x3b808081) or 1/510; diffuse(): ftol(c * 255.0f) per byte, alpha 0xff (assembly read) |
| `refCount`, `addRef`, `release` | `0x0003c4e0`, `0x0003c4f0`, `0x0003c500`, `0x0003a200`/`0x0003a210` (+4 thunks), `0x00040490` | verified | the resource interface's count |
| `setupPass` | `0x0003cea0 mgMaterial::SetupPass` | verified | the instance's bits 6:5: 3 adds a wireframe pass, 2 draws only the wireframe; the first pass runs slots 23 and 24; every pass slot 25 |
| `endPass` (base) | `0x002134c0` (ReturnTrue) | verified | |
| `setInstanceState`, `instanceState`, `resetInstanceState` | `0x0003c560`, `0x0003c590`, `0x0003c5a0` | verified | |
| `parseParams` (base), `postLoad` (base) | `0x00071750`, `0x000117e0` | verified | ICF true / nothing |
| `setupLighting` | `0x0003c750 mgMaterial::SetupLighting` | verified | assembly read (x87: SPECULARENABLE = power > 0 with NaN off; the scale path when the instance's scale bit is set and the scale is not 1 (NaN scales), each `s * c` rounded once; diffuse alpha = alpha * 0.5f for blends 2-4; ambient = diffuse; Apply on the instance) |
| `applyMaterial` | `0x0003c830` | verified | D3DDevice_SetMaterial |
| `loadFile` | `0x0003d030 mgMaterial::LoadFile`, `0x001ff510 IniFile::Load` (F:fmt) | verified | the file's folder pushed; IniFile::Load ported locally (fmt has no file layer) |
| `cloneResource`, `unload` | `0x0003c510`, `0x00011690` | verified | |
| `load` | `0x0003cf40 mgMaterial::Load`, `0x0003cf3f` (the same body one byte early, a mis-split) | verified | version 0 fails; [fileinfo] unique; [material] diffuse, from 2.0 specular and two_sided, shading, blending, slot 21, slot 22 (the retail test compares all 5,252 files with fmt::readMaterial) |
| `parseDiffuse`, `parseSpecular`, `parseTwoSided`, `parseShading`, `parseBlending` | `0x0003c970`, `0x0003ca30`, `0x0003cb00`, `0x0003cb60`, `0x0003cc40` | verified | the bit operations as the listing; opacity required and taken in [0, 1] (ordered); unknown words ignored (0x11a10 is the ICF no-op) |
| `passCount` | `0x0003c6c0 mgMaterial::GetPassCount` | verified | |
| `setupWireframePass` | `0x0003c8a0 mgMaterial::SetupWireframePass` | verified | |
| `switchToAlphaBlending` (BASE, BUMP, DETAIL postLoad; ENV's) | `0x0003fd20`, `0x00043640` | verified | alpha bits > 1 and blend 0/1: alpha blending, SetAlpha(1), z write on; ENV skips modulated maps. The alpha bits are E04's texture member (pending: 0) |
| `parseTiling` | `0x0003fbe0 BaseMaterial::ParseTiling`, `0x000433d0` (ENV), `0x00042370` (ANIMATED, listed under E04) | verified | later names win |
| `BaseMaterial` (all) | `0x0003fa60`, `0x0003fab0`, `0x0003fd00` (nofunc), `0x0003fcf0`, `0x001fae00` (type, count), `0x0003fb10`, `0x0003fb70`, `0x0003fba0`, `0x0003ffe0`, `0x00040070` | verified | copyFrom references the other's texture without releasing its own (as the original) |
| `BaseMaterial::setupClassPass` | `0x0003fd90` | verified | assembly read: the unlit correct_shading TFACTOR is ftol(a * 255 [* instance alpha for blends 2-4]) << 24 \| r << 16 \| g << 8 \| b, each from the unrounded x87 product; MODULATE then the flag's ALPHAOP; stages after: off/unbound (the cache ignores stages above 3) |
| `SolidMaterial` (all) | `0x000458d0`, `0x000458f0`, `0x00045940` (nofunc), `0x00045930`, `0x00105c20`, `0x00045910`, `0x00045920`, `0x00045960` | verified | slot 15 reads the block as colour bytes and answers false (assembly read) |
| `InternalMaterial` (all) | `0x0003a090`, `0x0003a0d0`, `0x0003a220`, `0x0003a1f0`, `0x0003a160`, `0x0003a170`, `0x0003a180`, `0x0021cca0`, `0x00071750`, `0x0003a300`, `0x0003a460`, `0x001fae00` (slot 26) | verified | the counter 0x3678f8 counts up and is cleared by a destructor; the debug dump (0x3678f4, 0 in retail) is kept |
| `InternalMaterial::setSourceTexture`, `renderSourceToTarget` | `0x0003a4e0`, `0x0003a240` | fixed | assembly read: the render target (renderer slot 61) of the source's (width, height, 0) (the port passed `height != 0` as the second argument until unit E04 ported CreateRenderTarget, `0x0003b3b0`, after wave 3); the sprite drawn over a square of the width in 0xff808080 (the sprite batch is G01/E06: pending) |
| `AnimatedMaterial` construction, copy, slots 10, 11, 15, 17 | `0x00042e60`, `0x00042f20`, `0x00043030`, `0x00042f10`, `0x00042360`, `0x00042480`, `0x00042490`, `0x000424c0`, `0x00042980`, `0x00042bc0` | verified | copyFrom does not copy the addressing and redraws the start and period from MTRandom A (0x3679c8); the frames it had are not released (as the original) |
| `AnimatedMaterial::parseParams` | `0x00043050` | verified | assembly read: animRate's draw `rand(float(max - min)) + min` then animRandomStart's `gameTime + rand(start)` (a double), stream A; frames `"%s %02d%s"` (fmt::MaterialDesc::animFrame) for 1..animMaxFrameNum, those found kept |
| `AnimatedMaterial::setupClassPass`, `setupStage`, `setupCrossfade` | `0x00042860`, `0x00042510`, `0x00042630` | verified | assembly read: nothing before the start (ordered, NaN passes) or past loops * count; position = (t - start) / period (double, stored float); frame = count * position; the cross-fade TFACTOR is ftol(Math::FMod(frame, 1) * 255) & 0xff in every byte. setupCrossfade sets stages s+1 (BLENDFACTORALPHA (TEXTURE, CURRENT)) and s+2 (MODULATE2X (CURRENT, DIFFUSE)) and disables s+3; setupStage on stage 0 clears textures 1-3 but leaves those stages' operations on, as the original does: the D3D library then makes stages reading their missing texture pass CURRENT on (xgfx.md, `0x00270e30`), so the leaf cards of a non-fading frame draw 8 T V^2 when a point-sprite draw left stage 3 on. OpenMA: a negative frame index returns false instead of reading before the array |
| `AnimatedMaterial::setDrawnGameTime` | | openma | PLAN 4.11: the frame driver (`App::drawFrame`) gives a drawn frame between game frames the game time less (1 - alpha) times the frame step, as the tree shader takes it, and the passes show it; unset (alpha 1, the game frames), the game time, the original's picture |
| `EnvMaterial` (all but the pass) | `0x000432b0`, `0x00043310`, `0x000434f0` (nofunc), `0x000434e0`, `0x001a9c50`, `0x00044420`, `0x0003fb70`, `0x00043370`, `0x000436b0`, `0x00043510`, `0x00043640` | verified | copyFrom and setParams answer false (so a cloned ENV material fails); the destructor does not release the cube map (as the original) |
| `EnvMaterial::setupClassPass` | `0x00043750 EnvMaterial::SetupPass` | verified | assembly read: modulated TFACTOR alpha ftol(reflectivity * 510.0f), others * 255.0f; the texture transform is the view matrix with its translation cleared, transposed, on TEXTURE1; masked maps alpha-test LESSEQUAL 0xe0 then a second pass GREATEREQUAL 0xe0 |
| `BumpMaterial` (all but the pass) | `0x00043ba0`, `0x00043be0`, `0x00043d60`, `0x00043d30`, `0x0003ded0`, `0x001f8680`, `0x00043c50`, `0x00043c90`, `0x00043ce0`, `0x00043d80`, `0x00043e50`, `0x0003fd20` | verified | two passes; setParams answers false |
| `BumpMaterial::setupClassPass`, `lightFactor` | `0x00043ee0 BumpMaterial::SetupPass` | verified | x87 review (assembly read): pass 0 halves the fog colour's bytes; pass 1: the light's luminance ((b 0.114 + g 0.587) + r 0.299, stored float) / 128 clamped above at 1.33 (NaN kept); x' = abs(float(s cos(float(atan2(z, x))))), y' = float(y s); the world matrix transposed, the direction transformed and normalized; ambient a = lum * 0.75 + 128, range 255 - a; red = x' range + a, green = a - y' range, blue = a, each clamped above at 255 (NaN 255) and ftol'd; TFACTOR = blue \| green << 8 \| (red \| 0xffffff00) << 16 in 32-bit arithmetic (a negative green's high bits spill, as the original). FSIN/FCOS/FPATAN results are ulp-level until hardware data exists |
| `Vec3::operator*=` (core) | `0x00043d40` | verified | a Vector3 scale COMDAT in BUMP's unit; core's is the same rounding |
| `DetailBlendedMaterial` (all) | `0x000448a0`, `0x000444f0`, `0x000449a0`, `0x00044590`, `0x0003a170`, `0x00044420`, `0x00044430`, `0x000449c0`, `0x000446f0`, `0x000445a0`, `0x000444a0`, `0x000444b0`, `0x00044820`, `0x00044cd0`, `0x00044aa0` | verified | the level factor ftol(level * 255.0) (a double constant, assembly read); the four pixel shaders read from the user's XBE (xgfx EmbeddedShaders; given by the application with the game source, a warning once without it, when the material draws with no pixel shader: black under the terrain's lighting); with the renderer's overlay material its render target is the fourth texture; constant 0 = (level, level, level, level) |
| `DetailMaterial` (all) | `0x00044e00`, `0x00044ce0`, `0x00044e60`, `0x00044df0`, `0x001f8680`, `0x00044d50`, `0x00043c90`, `0x00045020`, `0x000457e0`, `0x00044e80`, `0x00044db0`, `0x00045890`, `0x000450c0`, `0x00045240`, `0x00045470`, `0x00045640` | verified | detail_blend compared exactly; copyFrom does not copy the blend mode |
| `MaterialRenderState::construct`, `setDefaults`, `setScale` | `0x0003d530`, `0x0003d550`, `0x0003d500` | verified | |
| `MaterialRenderState::merge` | `0x0003d570 MaterialRenderState::Merge` | verified | each test reads both masks again (SetBlend claims the z write); alphas and scales multiply (x87, rounded once as the float argument) |
| `MaterialRenderState::apply` | `0x0003d160 MaterialRenderState::Apply` | verified | assembly read: ALPHAREF 0xe0 (0x2e9cbc) for normal, 0 (0x2e9cb8) for the others; additive doubles FOGEND and blacks the fog, subtractive blacks it, normal and alpha restore both; OpenMA: before the renderer's Init the device wrapper's constructor modes (colour, z write) are assumed |
| copies of the state | `0x0003d100`, `0x0003d130` | verified | the struct's implicit copies |
| `mgD3DAmbientLight` | `0x0003d7c0`, `0x0003d7f0`, `0x0003d8e0`, `0x001fae00`, `0x0003d780`, `0x00011690`, `0x0003d850`, `0x0003d910`, `0x0003d8b0` | verified | the maps' "AmbientOverride"; isEnabled is the shared `return true`; enable/setColor return the state cache's 0 as false |
| `D3DLight` | `0x0003d770`, `0x0003d750` | verified | the abstract light |
| `mgD3DDirectionalLight` | `0x0003dab0`, `0x0003dbe0`, `0x0003dc30`, `0x0003d990`, `0x0003dbd0`, `0x0003db20`, `0x0005bf00`, `0x0003db30`, `0x0003d910`, `0x0003d930`, `0x0003db60`, `0x0003db90`, `0x00196660`, `0x0003d950`, `0x0003d900`, `0x001f8680` | verified | colour bytes * 1/255 (0x2e97f4); setTransform copies the whole Transform (the original skips the cached matrix when it is dirty, which nothing observes) |
| `mgD3DPointLight` | `0x0003dd70`, `0x0003de80`, `0x0003deb0`, `0x0003dc50`, `0x0003de70`, `0x0003ddc0`, `0x0003ddbc` (mis-split), `0x0003ddd0`, `0x0003df50`, `0x0003de30`, `0x0003de00`, `0x0003de60`, `0x0003dee0`, `0x0003df70`, `0x00196670`, `0x0002fbc0` (index), `0x0003a170` | verified | assembly read: attenuation (1, 0, 2.0f / (range * range)) |
| `mgD3DSpotLight` | `0x0003e110`, `0x0003e300`, `0x0003e350`, `0x0003df90`, `0x0003e290`, `0x0003e1b0`, `0x0003e1c0`, `0x0003e220`, `0x0003e250`, `0x0003df00`, `0x0003e1f0`, `0x0003e2a0`, `0x0003df20`, `0x0003e2c0`, `0x0003df30`, `0x0003e2e0`, `0x0003df40`, `0x0003df10`, `0x0003ded0` | verified | range 5, cone 0.4 / 0.7, falloff 1 |
| `d3dLight` (each light) | | openma | the D3DLIGHT8 Apply writes, for tests (no device in unit tests) |
| `fvfToVertexDeclaration`, `hashVertexShader` | `0x0003e370`, `0x0003e420` | verified | the tokens and the chained CRC |
| `d3dFormatName` | `0x0003ae00 D3DFormatToString` | verified | the XDK names the listing returns ("?" otherwise) |
| `CachedResource` | `0x00026880`, `0x000268b0`, `0x00026910`, `0x00026920` (F:vfs) | verified | crc +8, owner +0xc, unique +0x10 of the interface; the destructor calls the owner's Remove |
| `resource_registry::find/set/erase/clear` | `0x00027680`/`0x00027600`, `0x000276a0`, `0x000275a0`, `0x00027510` (F:vfs) | verified | an ordered map; find inserts a missing key as the original's operator[] |
| `fileContentCrc` | `0x00026640 File::GetCrc`, `0x00026570 File::ComputeCrc` (F:vfs) | deviation | the package record's CRC (the archives store every file's), else the drive file's; the original's file-access callback is not called |
| `ResourceCache::load`, `findOrLoad`, `forget` | `0x001ff5f0`, `0x001ff670 ResourceCache::FindOrLoadByCrc` (G27), `0x001ff630`, `0x001ff5d0`/`0x001ff5e0`/`0x001ff650` (F:fmt) | verified | OpenMA: a failed clone of a unique resource returns null instead of referencing null |

## Taken from other owners

The resource cache is engine code every cache class (materials, textures,
meshes, animations) runs through, but the plan lists its bodies as
foundation-owned (F:vfs 0x26880-0x26920, 0x275a0-0x276a0, 0x26640; F:fmt
0x1ff5d0-0x1ff650) and FindOrLoadByCrc (0x1ff670) under G27, a game unit the
engine cannot call. None of them was in a module, and MaterialManager::Find
cannot work without them, so this unit ported them in
`engine/core/ResourceCache.{h,cpp}`; G27 and the foundation should drop
them. 0x42370 (ANIMATED's tiling parser, listed under E04) is AnimatedMaterial's
and is ported here. 0x1ff510 IniFile::Load (F:fmt) is ported locally in
mgMaterial.cpp.

## Not functions

| MA | What |
| --- | --- |
| `0x0003daab` | NOP padding after `mgD3DDirectionalLight::Apply` (missing_functions.tsv) |
| `0x0003cf3f`, `0x0003ddbc`, `0x0003b20d` | the next function's body decoded from one byte early (cited with it) |

## Reassigned

| MA | What | To |
| --- | --- | --- |
| `0x0003b0e0`, `0x0003b20d`, `0x0003b210`, `0x0003b240`, `0x0003b300`, `0x0003b3b0` | TextureManager's Find (.mgp/.tif swap), the before-reset pass, the memory sum, CreateTexture, CreateRenderTarget: methods of E04's TextureManager (E03's stubs already list them under E04) | E04 (ported there after wave 3) |
| `0x00045a00`, `0x00045a40`, `0x00045a50`, `0x00045a60`, `0x00045ac0`, `0x00045b50`, `0x00045bc0`, `0x00045c40`, `0x00045cc0`, `0x00045d70`, `0x00045da0`, `0x00045e20`, `0x00045ea0`, `0x00045f10`, `0x00045f60`, `0x00045fd0`, `0x00046040`, `0x00046122`, `0x00046150`, `0x000461d0`, `0x000462b0`, `0x00046330`, `0x00046400`, `0x000464c0`, `0x000465a0`, `0x00046680`, `0x00046780`, `0x000467b0`, `0x000467e0`, `0x00046860`, `0x00046a00`, `0x00046a80` (32 functions) | the vertex buffer pool (the static object 0x367918) that VertexData::CreateBuffer (0x46b90, really the pool's constructor) builds: Alloc 0x46780 (a header from the free-header deque 0x464c0, a block from the power-of-two bucket 0x465a0/0x45a00 or contiguous memory above 0x800 bytes, the header set up 0x45a60), Lock 0x45ac0, Unlock 0x45a40, Free 0x46680 (stream 0 rebound to the 0x60-byte dummy buffer first), the page refill 0x46400, the statistics 0x45bc0/0x45c40, the reset 0x461d0 and destructor 0x46a00, and their STLport deque/vector internals; render map 1 puts 0x45a00-0x47180 with the meshes | E04 (ported there after wave 3) |

After wave 3 the plan gives both groups to unit E04 (PLAN.md section 5, E04
"moved here": segments.py), which ports them with the pool's constructor
`0x00046b90` and static initialiser `0x00234520`
(docs/parity/E04-textures-meshes.md, "The vertex buffer pool" and the
texture manager's rows); E03's and E04's stubs for them are gone.

## Missing

Other units' functions this unit calls through `E05Pending.cpp`:

| MA | What | Owner |
| --- | --- | --- |
| `0x0003e8a0` (mgD3DTexture +0x20) | the texture's D3D texture the passes bind | E04 |
| `0x0003efa0` (mgD3DTexture +0x28) | the texture's alpha depth PostLoad reads | E04 |
| `0x000111d0`, `0x00048d00` | SpriteBatch::Get and DrawSprite (the internal material's draw) | G01, E06 |

Stubs elsewhere that cite this unit's resource forwarders through mgMesh's
vtable (`0x0003c4f0`, `0x0003c500` in E03Pending `meshRelease`, E08Pending,
G02Pending, G22Pending `Mesh_Release`) become the mesh's own calls when
E04's mgMesh lands.

## Merge with unit E04

E04's branch also ported the resource cache, as `engine/render/ResourceCache.{h,cpp}`
(`ResourceCache`, `CachedResource`, `resource_registry::`), while this unit had
`engine/core/ResourceCache.{h,cpp}` (`ResourceCache`, `Resource`,
`contentcache::`). The wave 3 merge keeps one copy in `engine/core/ResourceCache.{h,cpp}`
with E04's names (`CachedResource`, slots `loadResource`, `unload`,
`cloneResource`, `isUnique`; the cache's `load`, `findOrLoad`, `forget`,
`createResource`; `resource_registry::`) and this unit's FindOrLoadByCrc and
File::GetCrc; the material manager and the materials were renamed onto it.

## Review

Read again against the listing (REA `procedure_assembly`, the constants read
from the executable) by the unit's reviewer, with no difference found:
`0x00043ee0` BumpMaterial::SetupPass (x87 review: every store, the clamps'
NaN polarity, the 32-bit TFACTOR packing), `0x00043750` EnvMaterial::SetupPass
(510.0f at 0x002eb728, ALPHAREF 0xe0), `0x0003d160` MaterialRenderState::Apply
(the jump table at 0x0003d4e8: 1 normal, 2 alpha, 3 additive, 4 subtractive),
`0x0003d570` Merge, `0x0003c750` SetupLighting, `0x0003c660` SetSpecular,
`0x0003c840` GetDiffuse, `0x0003cea0` SetupPass, `0x0003c8a0`
SetupWireframePass, `0x00042860` AnimatedMaterial::SetupPass, `0x00042630`
SetupCrossfade, `0x00043050` ParseParams (the format strings, stream A),
`0x00042bc0` CopyFrom (start before period), `0x0003fd90` BaseMaterial::SetupPass
(the ftol order r, a, g, b), `0x000448a0`, `0x00044aa0` and `0x000444b0`
(DETAIL_BLENDED), `0x00045020` and `0x00045240` (DETAIL), `0x0003df90`
mgD3DSpotLight::Apply (the D3DLIGHT8 field by field), `0x001ff670`
FindOrLoadByCrc; `0x0003a5f0` CreateByType, `0x0003e370` and `0x0003e420`
from the pseudocode.

## Summary

verified 53, fixed 1, deviation 3, inferred 0, open 0, openma 2 (59 rows;
most rows cover several functions). The unit lists 235 functions and 5 bodies
without a Ghidra function: 196 functions and the 4 nofunc deleting
destructors are ported and cited (with 0x42370 from E04's list and the
resource cache's bodies above), 1 nofunc body is padding, 3 are mis-split
duplicates, and 38 are reassigned to E04, which ports them (see
Reassigned).
