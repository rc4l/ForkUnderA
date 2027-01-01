// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The sprite atlas's arithmetic: rectangles packed into fixed pages, where a sprite's texture coordinates land on its page, and which sprites may draw from one.

#ifndef ZX_HWRENDER_SPRITEATLAS_COMPUTE_H
#define ZX_HWRENDER_SPRITEATLAS_COMPUTE_H

#include <vector>

namespace zx { namespace hwrender {

// [rc4l] A row of a page, filled left to right with rectangles no taller than it.
struct AtlasShelf { int y, height, x; };
// [rc4l] A page's shelves, stacked from the top, and the first row below them.
struct AtlasPage { std::vector<AtlasShelf> shelves; int top = 0; };
// [rc4l] Where a rectangle went.
struct AtlasPlace { int page, x, y; };

// [rc4l] Places a w by h rectangle on the first page with room, on a shelf tall enough for it and at most twice its height, else on a new shelf, else on a new page up to maxPages; false when none has room.
bool ComputeAtlasPlace(std::vector<AtlasPage> &pages, int maxPages, int pageW, int pageH, int w, int h, AtlasPlace &out);

// [rc4l] Texture coordinate u, v of a w by h image at x, y of a pageW by pageH page, as the page's own coordinates.
void ComputeAtlasUV(int x, int y, int w, int h, int pageW, int pageH, float &u, float &v);

// [MGOOOOOO] A span of texture V, such as a damage tint's, on a h high image at y of a pageH high page, as the page's own V.
void ComputeAtlasSpan(int y, int h, int pageH, float &top, float &bottom);

// [rc4l] What decides whether a dynamic piece draws from the atlas.
struct AtlasCandidate
{
	bool perMaterial;    // [rc4l] drawn with a binding per material, the path the atlas spares
	bool pointSampled;   // [rc4l] point sampled without mipmaps, so a one-texel gutter keeps neighbours apart
	bool sprite;         // [rc4l] a flat quad, not a decal, model or HUD surface
	bool plainTexture;   // [rc4l] not a camera texture, a warp or a hardware shader, which read their own coordinates
	int width, height;
	bool registered;     // [Doruk-Aksoy] the texture manager's own texture at its index, which keys the image (MaterialInfo::registered)
};

// [Doruk-Aksoy] What a dynamic piece is, for whether it counts as a flat sprite the atlas may take.
struct AtlasPieceFacts
{
	bool quad, solid, hud;
	int mirrorView, onMirror;   // [Doruk-Aksoy] -1 when the piece is in no mirror's view and on no mirror
	int fuzz;                   // [Doruk-Aksoy] its fuzz shader, 0 for none, whose noise and splat read the sprite's own texture coordinates
	bool gpuModel;              // [Doruk-Aksoy] a model surface the vertex shader places from resident geometry
	bool uvInside;              // [Doruk-Aksoy] a model surface's or other non-quad's texture coordinates all inside 0..1 (ComputeModelSpanUVInside, ComputeAtlasUVInside), so moving them onto a page wraps nothing
	bool actorMaterial;         // [Doruk-Aksoy] drawn under a fua_Material, whose shader reads the sprite's own coordinates and its Texture lines, neither of which a page gives
};

// [Doruk-Aksoy] Why the atlas would not take a piece, the first that holds, or kAtlasTakes for a flat sprite, or a model surface or other non-quad (a decal) whose UVs stay inside 0..1.
enum AtlasMiss { kAtlasTakes, kAtlasMissModel, kAtlasMissShape, kAtlasMissSolid, kAtlasMissHud, kAtlasMissMirror, kAtlasMissFuzz, kAtlasMissActorMaterial, kAtlasMissKinds };
AtlasMiss ComputeAtlasMissReason(const AtlasPieceFacts &f);

// [Doruk-Aksoy] Whether every one of count texture coordinates, u then v each stride floats apart from the last, is inside 0..1; false for none.
bool ComputeAtlasUVInside(const float *uv, int count, int stride);

// [Doruk-Aksoy] Whether the atlas may take a piece (ComputeAtlasMissReason gives kAtlasTakes).
bool ComputeAtlasPieceEligible(const AtlasPieceFacts &f);

// [Doruk-Aksoy] The three piece-record words (ScenePieceData user1..user3) that move a GPU model surface's UVs onto its atlas rectangle: the page size, then x and y, then w and h, each pair as a * 4096 + b, exact in a float; all 0 for no atlas.
void ComputeAtlasModelWords(int pageSize, int x, int y, int w, int h, float out[3]);

// [Doruk-Aksoy] The dynamic vertex shader's fuaAtlasUV, step for step: u, v as the record's words move them (ComputeAtlasUV), unchanged where the page size is 0.
void ComputeAtlasModelUV(const float words[3], float &u, float &v);

// [rc4l] Whether a piece draws from the atlas: all of the above and no side over maxSide texels.
bool ComputeAtlasEligible(const AtlasCandidate &c, int maxSide);

// [rc4l] A w by h RGBA image inside a one-texel transparent border, (w + 2) by (h + 2), so a point sample at its very edge never reads a neighbour.
void ComputeAtlasFramed(const unsigned char *rgba, int w, int h, std::vector<unsigned char> &out);

// [Doruk-Aksoy] The atlas's page size and most pages on a device.
struct AtlasLayout { int pageSize, maxPages; };

// [Doruk-Aksoy] One large page where each material is bound with its draw (OpenGL, Direct3D 11), whose sorted sprites merge into one draw only while neighbours share a page, else two smaller ones.
AtlasLayout ComputeAtlasLayout(bool bindsEachMaterial);

// [Doruk-Aksoy] An image's key: its texture, whether it is a sprite's crop, and its translation as the slot table files it (ComputeSlotTranslation), so a translation's changed colours make a new image.
unsigned long long ComputeAtlasKey(int textureIndex, int slotTranslation, bool cropped);

}} // namespace zx::hwrender

#endif // ZX_HWRENDER_SPRITEATLAS_COMPUTE_H
