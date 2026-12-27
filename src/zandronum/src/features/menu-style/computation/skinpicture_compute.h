// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] Where a styled menu's pictures land: a picture cut into nine pieces over any rect, a backdrop over the screen, an icon in its box.

#ifndef ZX_SKINPICTURE_COMPUTE_H
#define ZX_SKINPICTURE_COMPUTE_H

#include <string>
#include <vector>

namespace zx
{

// [Doruk-Aksoy] A picture a lump names, with the edges, in the picture's own pixels, that keep their size while the middle stretches or tiles.
struct StylePicture
{
	std::string name;
	int left, top, right, bottom;
	bool tile;

	StylePicture() : left(0), top(0), right(0), bottom(0), tile(false) {}
};

// [Doruk-Aksoy] One draw of the whole picture at `x`,`y` sized `w` by `h`, showing only the screen pixels from `clipLeft`,`clipTop` to `clipRight`,`clipBottom`.
struct PictureDraw
{
	double x, y, w, h;
	int clipLeft, clipTop, clipRight, clipBottom;
};

struct PictureRect
{
	int x, y, w, h;
};

// [Doruk-Aksoy] The most copies one direction is tiled into; a smaller tile is enlarged until it fits.
const int kMaxTiles = 32;

// [Doruk-Aksoy] The draws that cover `dest` with a picture of `texW` by `texH`, its edges at `scale` screen pixels each, cut to the rows from `clipTop` to `clipBottom` when clipTop is not negative.
std::vector<PictureDraw> ComputePictureDraws(const StylePicture &picture, int texW, int texH, const PictureRect &dest, double scale,
	int clipTop, int clipBottom);

// [Doruk-Aksoy] How a backdrop covers the screen: cropped to keep its shape, squeezed onto it, or repeated at the menu's scale.
enum class BackdropFit { Fill, Stretch, Tile };

std::vector<PictureDraw> ComputeBackdropDraws(BackdropFit fit, int texW, int texH, int screenW, int screenH, double scale);

// [Doruk-Aksoy] A picture at its own size, shrunk to fit `boxW` by `boxH` when it is larger, never enlarged.
PictureRect ComputeFittedPicture(int texW, int texH, int boxW, int boxH);

} // namespace zx

#endif // ZX_SKINPICTURE_COMPUTE_H
