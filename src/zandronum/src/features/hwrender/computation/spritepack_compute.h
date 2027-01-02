// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] A piece's record as the scene shaders read it, and a plain sprite's packed into a third of it with its four corners, so a frame's thousands of sprites send 112 bytes each instead of a record and six vertices.

#ifndef ZX_SPRITEPACK_COMPUTE_H
#define ZX_SPRITEPACK_COMPUTE_H

namespace zx { namespace hwrender {

// [rc4l] What a piece knows about itself, once rather than once per vertex, in vec4s since std430 pads a vec3 to 16 bytes anyway.
struct ScenePieceData
{
	float r, g, b, softLight;
	float fogDensity, alpha, fogMode, matSlot;
	float fogR, fogG, fogB, warpStyle;   // [rc4l] ANIMDEFS warp (1) or warp2 (2), else 0
	float nx, ny, nz, warpSpeed;
	// [rc4l] A flooded gap: u = floodU.xy . (x, y) + floodU.z on the plane at height floodU.w, v likewise, flood 1 to switch it on.
	float floodUx, floodUy, floodU0, floodZ;
	float floodVx, floodVy, floodV0, flood;
	// [rc4l] A sprite's or model's light from the CPU (GL's gl_SetDynSpriteLight), cpuLight 1 to use it instead of the shader's loop.
	float actorR, actorG, actorB, cpuLight;
	// [rc4l] The slot holding this material's brightmap in the bindless array (0 for none), the piece's PieceStackId plus one (0 for a sprite or model, never culled), 1 when both slots go through SlotRemap, and 1 when GL draws it unmasked so no texel is discarded.
	float brightSlot, stackId, animates, plain;
	// [rc4l] A wall's glow (MeshPiece::glowTop and the rest): two colours with their heights, and the ceiling and floor planes they are measured from.
	float glowTop[4], glowBottom[4], glowTopPlane[4], glowBottomPlane[4];
	// [rc4l] A player's damage tint (MeshPiece::tint): colour and strength, then its texture-V span and 1 when it glows.
	float tint[4], tintRange[4];
	float desaturation, scrollU, scrollV, texFlags;   // [rc4l] the colormap's desaturation, 0..1, which main.fp mixes every texel toward grey by, the texture shift a scroller added since the bake, and the piece's texture modes, styles and passes (ComputePieceTexFlags)
	float actorRow, user1, user2, user3;   // [Doruk-Aksoy] the drawn actor's fua_Material uniform row plus one (0 for none, ComputeActorUniformRow), and three spare (a level flat's height entry plus one and baked height, FillPieceDataWith; a model's atlas rectangle, ComputeAtlasModelWords)
};

// [rc4l] One corner of a quad, its position and texture coordinate.
struct SpriteCorner { float x, y, z, u, v; };

// [rc4l] The 32-bit words a packed sprite takes, a multiple of four so each starts on a word offset whose low two bits can carry a corner.
enum { kSpriteWords = 36 };

// [Doruk-Aksoy] The most pieces of sprites cut at translucent walls one pass draws, for which the dynamic words and refs keep room behind the frame's own (ComputeSpritePiece).
enum { kSpritePiecesMax = 4096, kSpritePieceRefs = 6 };

// [Doruk-Aksoy] A face sprite the shader turns to the view and interpolates, its tic centre and perpendicular (scene x, map y) and the tic's move (x, height, map y), in words 27-34; xy when it is XY-billboarded, face when it faces the camera.
struct SpriteMotion { float cx, cy, px, py, dx, dh, dy; bool xy, face; };

// [Doruk-Aksoy] What one frame turns every moving sprite by: the actor fraction, the view's perpendicular, the cosine and sine of an XY billboard's -pitch, the map's pixel stretch, and the camera's map x and y a face-camera sprite turns to.
struct SpriteFrameView { float frac, perpX, perpY, cs, sn, stretch, camX, camY; };

// [Doruk-Aksoy] A frame's view, its tilt worked out once from the pitch in degrees.
SpriteFrameView ComputeSpriteFrameView(float frac, float perpX, float perpY, float pitchDeg, float stretch, float camX, float camY);

// [Doruk-Aksoy] The corners the dynamic scene shader draws a moving packed sprite's stored corners at (kDynamicVS, step for step): turned from the tic's perpendicular to the view's, or a face-camera one's width about its middle square to the camera's bearing, slid back by 1 - frac of the move, and an XY billboard tilted about its middle round that width with the map's pixel stretch undone, as ComputeSpriteCorners turns it.
void ComputeSpriteMotionCorners(const SpriteCorner in[4], const SpriteMotion &m, const SpriteFrameView &v, SpriteCorner out[4]);

// [rc4l] Packs a quad's record and corners into out, false when the record holds anything the packed form cannot carry bit for bit: a warp, a normal, a flood, a glow, a tint, a scroll, a stacked view, an animated slot, a plain draw, a colour off an 8-bit step, texture coordinates that are no rectangle, or a slot or texture flag past 16 bits.
bool ComputeSpritePack(const ScenePieceData &pd, const SpriteCorner corners[4], unsigned out[kSpriteWords], const SpriteMotion *motion = nullptr);

// [rc4l] The record and the corner'th corner a packed sprite holds, as the dynamic scene shader reads them (dgscene_glsl.h kDynamicVS).
void ComputeSpriteUnpack(const unsigned in[kSpriteWords], int corner, ScenePieceData &pd, SpriteCorner &c);

// [rc4l] A vertex of the dynamic stream: a corner of the packed sprite at wordOffset (a multiple of four), else the general vertex at index; the shader tells them apart by the top bit.
unsigned ComputeSpriteRef(unsigned wordOffset, int corner);
unsigned ComputeGeneralRef(unsigned index);

// [Doruk-Aksoy] Half the way across the map from an upright quad's left edge to its right, corners as ComputeSpritePack takes them, or 0 and 0 for one that leans.
void ComputeSpriteLine(const SpriteCorner c[4], float &ex, float &ey);

// [Doruk-Aksoy] The part of a quad from `from` to `to` across it, 0 its left edge and 1 its right, which come back bit for bit.
void ComputeSpritePart(const SpriteCorner in[4], float from, float to, SpriteCorner out[4]);

// [Doruk-Aksoy] The part of the quad whose first vertex is ref in the dynamic words, a packed sprite as this view draws it or six general vertices: the kSpriteWords words to put at word offset at (a multiple of twelve), and the six refs that draw them.
void ComputeSpritePiece(const unsigned *words, unsigned ref, const SpriteFrameView &view, float from, float to, unsigned at, unsigned out[kSpriteWords], unsigned refs[kSpritePieceRefs]);

// [Doruk-Aksoy] Whether a pass draws dynamic run `run`: a camera texture's pass leaves out the first `ticRuns`, the player's tic stream, since it draws its own view's sprites.
bool ComputePassDrawsRun(unsigned run, unsigned ticRuns, bool cameraPass);

// [Doruk-Aksoy] Whether the backend draws a tic stream: with a bindless table, or where each material is bound with its draw (OpenGL, Direct3D 11), whose tic sprites bind the sprite atlas's page or their own material as the frame's do.
bool ComputeTicSpritesSupported(bool bindless, bool bindsEachMaterial);

// [Doruk-Aksoy] Whether the tic stream must be packed again for the atlas: it was reset since (a new generation), or it came on or off (a texture filter change).
bool ComputeTicAtlasChanged(unsigned builtGen, bool builtActive, unsigned gen, bool active);

// [Doruk-Aksoy] The buffers a tic region was sent to, by their device ids (0 for none), which no later buffer shares, where a new one can take a freed one's address.
struct TicBuffers { int words = 0, refs = 0; };
// [Doruk-Aksoy] Whether the region must be sent again, as either buffer is another one now.
bool ComputeTicBuffersReplaced(const TicBuffers &sent, const TicBuffers &now);

// [Doruk-Aksoy] Each piece's place in a region packed at the pieces' own indices once it closes up past those that did not pack, -1 for those, and how many packed.
int ComputeClosedPlaces(const char *packed, int count, int *place);

}} // namespace zx::hwrender

#endif // ZX_SPRITEPACK_COMPUTE_H
