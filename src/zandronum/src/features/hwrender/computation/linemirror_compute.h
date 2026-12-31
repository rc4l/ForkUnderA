// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] A line mirror's reflected eye and how deep GL nests mirrors, as GLMirrorPortal::DrawContents reflects the view and r_mirror_recursions stops it.

#ifndef ZX_LINEMIRROR_COMPUTE_H
#define ZX_LINEMIRROR_COMPUTE_H

#include <vector>

namespace zx { namespace hwrender {

// [rc4l] The eye that sees the reflection, in mirror plane nx * x + ny * y = d, of an eye at (px, py) facing BAM angle `angle`: across the plane, facing twice the mirror's direction less its own; false when the eye is on or behind the plane.
bool ComputeMirrorEye(float nx, float ny, float d, float px, float py, unsigned angle, float &rx, float &ry, unsigned &outAngle);

// [rc4l] Whether GL draws a mirror `level` deep (1 for the one the player sees) under r_mirror_recursions, rather than clearing it black.
bool ComputeMirrorLevelDrawn(int level, int recursions);

// [Doruk-Aksoy] Whether a view through a line `level` deep is drawn, a line portal's under r_portal_recursions and a mirror's under r_mirror_recursions, the two counted together as UZDoom's renderdepth counts them.
bool ComputeLineViewDrawn(bool portal, int level, int mirrorRecursions, int portalRecursions);

// [Doruk-Aksoy] Whether a wall from (x1, y1) to (x2, y2) lies wholly on or behind mirror plane nx * x + ny * y = d, between the glass and the reflected eye, which HWMirrorPortal::ClipSeg leaves out of the reflection.
bool ComputeBehindMirror(float nx, float ny, float d, float x1, float y1, float x2, float y2);

// [Doruk-Aksoy] What a mirror seen inside a reflection shows: nothing, GLPortal::ClearScreen's black, or a picture of its own, each of which costs a render of the world.
enum class NestedMirror { kNone, kBlack, kPicture };

// [Doruk-Aksoy] By whether its level is drawn (ComputeMirrorLevelDrawn), whether the frame's portal views were walked, whether a walk went down its chain of mirrors, and whether the reflection's frustum holds it, which walls hide nothing from and so never earns a picture.
NestedMirror ComputeNestedMirror(bool levelDrawn, bool viewsWalked, bool chainWalked, bool onScreen);

// [Doruk-Aksoy] The texels x0 to x1, y0 to y1 (ends left out) of a reflection's picture that its mirror's face shows.
struct MirrorPictureRect
{
	int x0, y0, x1, y1;
	bool Empty() const { return x0 >= x1 || y0 >= y1; }
};

// [Doruk-Aksoy] The share of a pass of width by height texels that is drawn when only `shown` of it is ever read, all of it when that is none.
float ComputePassShare(const MirrorPictureRect &shown, int width, int height);

// [Doruk-Aksoy] The texels, rows from the top and not kept to the pass's, that `edges` between `corners` reach through mvp in a pass of width by height, with a few to spare; none when every corner is behind the eye.
MirrorPictureRect ComputeEdgesOnScreen(const float mvp[16], const float (*corners)[3], const int (*edges)[2], int count, int width, int height);

// [Doruk-Aksoy] Those of a face with these corners, in order round it, seen through mvp in a pass of width by height texels of which only `shown` is ever seen, rows counted from the top, flipped left to right as a mirror's face reads its picture, a line portal's reading it as it is.
MirrorPictureRect ComputeMirrorPictureRect(const float mvp[16], const float corners[4][3], int width, int height, const MirrorPictureRect &shown, bool flipped);

// [Doruk-Aksoy] Where a reflection's texels are kept: which of the shared pictures, and the column and row there of their top left.
struct MirrorPicturePlace
{
	int picture, x, y;
};

// [Doruk-Aksoy] The first room for `rect`'s texels among pictures of width by height with these already taken, against their edges or a taken rect's, a new picture when none has it, taking them there: each mirror holding a picture of its own filled the GPU's memory.
MirrorPicturePlace ComputeMirrorPicturePlace(std::vector<std::vector<MirrorPictureRect> > &taken, const MirrorPictureRect &rect, int width, int height);

// [rc4l] The floats a mirror face takes in the traced structure's vertices (six vertices of position and normal) and in its plane records (normal and line).
enum { kMirrorFaceFloats = 36, kMirrorPlaneFloats = 4 };

// [rc4l] Each of `mirrors` faces' plane record for the traced shader: its first vertex's normal and its mirror's line, which a ray bouncing off it steps views by.
void ComputeMirrorPlaneRecords(const float *faceVerts, unsigned mirrors, const int *lines, float *out);

// [rc4l] The nodes from the root down to `node`, root first, following parentOf (-1 above the root).
template <class ParentOf> void ComputeRootPath(int node, ParentOf parentOf, std::vector<int> &out)
{
	out.clear();
	for (int n = node; n >= 0; n = parentOf(n)) out.insert(out.begin(), n);
}

}} // namespace zx::hwrender

#endif // ZX_LINEMIRROR_COMPUTE_H
