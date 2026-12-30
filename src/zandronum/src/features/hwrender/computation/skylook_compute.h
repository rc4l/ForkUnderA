// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Which sky a sector shows, as GL's GLWall::SkyPlane fills a GLSkyInfo: MBF's sky taken from a line, sky2, and the swapped and double skies of a level.

#ifndef ZX_SKYLOOK_COMPUTE_H
#define ZX_SKYLOOK_COMPUTE_H

#include "features/id24-skydefs/computation/skydefs_compute.h"   // [Doruk-Aksoy] SkyLayerDraw, how a SKYDEFS layer draws

namespace zx { namespace hwrender {

// [rc4l] r_defs.h's PL_SKYFLAT: on its own a sector shows sky2, with a line number plus one under it that line's sky.
const int kSkyFlatFlag = 0x40000000;

// [Doruk-Aksoy] A sector features/id24-skydefs turned to sky for its SKYDEFS-mapped flat: the flat mapping's index under it.
const int kSkyDefFlag = 0x20000000;

// [Doruk-Aksoy] The first sky quad key of a mapped flat's sky, above every line's.
const int kSkyDefKeyBase = 1 << 22;

// [rc4l] One sky: its texture (an FTextureID index) turned xOffset degrees, raised yOffset texels and mirrored, and a double sky's second layer drawn over it (secondTexture -1 for none).
struct SkyLook
{
	int texture;
	float xOffset, yOffset;
	bool mirrored;
	int secondTexture;
	float secondXOffset;
	// [Doruk-Aksoy] A SKYDEFS layer's u and v scales, then the second layer's own raise (from the look's before its layer's) and scales.
	float xScale = 1.f, yScale = 1.f;
	float secondYOffset = 0.f, secondXScale = 1.f, secondYScale = 1.f;
};

// [rc4l] What GL reads to pick a sector's sky.
struct SkyLookIn
{
	int sectorSky;                     // [rc4l] sector_t::sky
	// [rc4l] The transfer line's front sidedef: its upper and lower textures, whether each is a valid id and whether it draws (not the null texture), their offsets (x in degrees), and !args[2].
	int lineTop, lineBottom;
	bool lineTopDraws, lineBottomValid, lineBottomDraws;
	float lineTopX, lineTopY, lineBottomX, lineBottomY;
	bool lineMirrored;
	bool swapSkies, doubleSky;         // [rc4l] LEVEL_SWAPSKIES (lightning) and LEVEL_DOUBLESKY
	int sky1, sky2;                    // [rc4l] sky1texture and sky2texture
	float sky1Pos, sky2Pos;            // [rc4l] their scroll, in degrees
	int flatSky = -1;                  // [Doruk-Aksoy] a mapped flat's sky texture (kSkyDefFlag), -1 for none
};

// [rc4l] The sky a sector shows: the line's texture when the line gives one that draws, else sky2 where the level or sector asks for it and it differs from sky1, else sky1, under sky1 again as a double sky's second layer.
SkyLook ComputeSkyLook(const SkyLookIn &in);

// [Doruk-Aksoy] look with its texture's SKYDEFS layer bg added (null for none) and a foreground sky's top layer fg over it in fgTexture (-1 for none).
SkyLook ComputeSkyDefLook(const SkyLook &look, const skydefs::SkyLayerDraw *bg, int fgTexture, const skydefs::SkyLayerDraw *fg);

// [rc4l] Whether two skies draw the same picture, so one picture serves both.
bool ComputeSameSkyLook(const SkyLook &a, const SkyLook &b);

// [rc4l] The sky key most of a view's count sky surfaces carry, which UZDoom paints full-screen as its first sky portal (the one with the most lines), ties going to the level's own sky (key 0) and then the lower key.
int ComputeBackgroundSkyKey(const int *keys, int count);

// [rc4l] A skybox's look with what its cube never draws cleared (mirror, raise, a second layer), so a transfer line naming the level's box shares the level's picture.
SkyLook ComputeSkyBoxLook(const SkyLook &look);

// [rc4l] The picture of `count` in `looks` (at most `room`) that a pass's sky `look` paints from: -1 for the level's own sky, else an equal look's, else a new one appended while there is room, else -1.
int ComputeSkyLookPicture(SkyLook *looks, int &count, int room, const SkyLook &look, const SkyLook &level);

// [rc4l] The sky keys a level's sectors carry (their sector_t::sky through ComputeSkyQuadKey), the level's own (0) first and each other once in the order met, at most room; returns how many.
int ComputeLevelSkyKeys(const int *sectorSkies, int count, int *keys, int room);

// [rc4l] How many pictures the player's view can ever ask for among a level's count looks: one for each different look but its background, which may be any of them, at most room.
int ComputeSkyLookPicturesAhead(const SkyLook *looks, int count, int room);

// [rc4l] A sector's sky as the small number its sky quads carry in their texture u: 0 the level's, 1 sky2, a line's that line plus 2, a mapped flat's kSkyDefKeyBase plus its mapping; and back.
int ComputeSkyQuadKey(int sectorSky);
int ComputeSkyFromQuadKey(int key);

// [rc4l] One dome draw: its turn in degrees, mirror, raise in texels, dome v scale and texture height, and whether it is a double sky's second layer.
// [Doruk-Aksoy] With a SKYDEFS layer's u and v scales and the dome's v at the horizon that v scales about.
struct SkyDrawIn
{
	float xOffset = 0.f;
	bool mirrored = false;
	float yOffset = 0.f, vscale = 1.f;
	int texh = 0;
	bool secondLayer = false;
	float uScale = 1.f, vScale = 1.f, horizonV = 0.f;
};

// [rc4l] One dome draw's constants as RenderDome's matrices give them: its turn in radians (-180 degrees plus xOffset), u's multiplier (its scale, negated mirrored), v's raise (yOffset texels of a texh-high texture at the dome's v scale), 1 for a double sky's second layer, then v's scale and the horizon's v.
void ComputeSkyDrawConstants(const SkyDrawIn &in, float out[8]);

// [Doruk-Aksoy] The v at eye level of a dome of four rows built with RenderDome's model scale and translate and texture v scale, which a SKYDEFS layer's v scales about.
float ComputeSkyHorizonV(float modelScaleY, float modelTransY, float vscale);

// [Doruk-Aksoy] How many times a sky `texw` wide goes around the dome, a whole number so that it meets itself, as UZDoom's SetupMatrices counts it.
float ComputeSkyWraps(int texw);

}} // namespace zx::hwrender

#endif // ZX_SKYLOOK_COMPUTE_H
