// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Reflective floors and ceilings (Sector_SetPlaneReflection) as GL's GLPlaneMirrorPortal draws them: the world seen from the eye mirrored through the plane, clipped to the plane's own side.

#ifndef ZX_PLANEMIRROR_COMPUTE_H
#define ZX_PLANEMIRROR_COMPUTE_H

#include "features/hwrender/computation/backendview_compute.h"   // [Doruk-Aksoy] NdcWindow
#include "features/hwrender/computation/linemirror_compute.h"   // [Doruk-Aksoy] MirrorPictureRect

namespace zx { namespace hwrender {

// [rc4l] One mirror plane: a floor or a ceiling, at a height.
struct MirrorPlane
{
	bool  ceiling;
	float z;
	bool operator==(const MirrorPlane &o) const { return ceiling == o.ceiling && z == o.z; }
};

// [rc4l] Whether the eye is on the reflecting side: at or above a floor, at or below a ceiling, as GLWall::SkyPlane decides.
bool ComputePlaneMirrorFaces(bool ceiling, float planeZ, float viewZ);

// [rc4l] The mirrored eye's height: as far behind the plane as the eye is in front of it.
float ComputePlaneMirrorEyeZ(float planeZ, float viewZ);

// [rc4l] The clip plane, in mesh space (x, z-up, y), that keeps only what the mirror faces; its w is never 0, which the shader reads as "no clip".
void ComputePlaneMirrorClip(bool ceiling, float planeZ, float out[4]);

// [rc4l] The reflection slot for a plane: one already taken by the same plane, a new one while fewer than maxSlots are used, else -1.
int ComputePlaneMirrorSlot(MirrorPlane *slots, int &used, int maxSlots, MirrorPlane p);

// [rc4l] Whether any part of a box can be on screen through a column-major view-projection with Vulkan depth (0..w): false only when all eight corners are outside one clip plane.
bool ComputeBoxMayBeVisible(const float *mvp, const float mn[3], const float mx[3]);

// [Doruk-Aksoy] The same of a box (three lows, then three highs) from the eye mvp looks from moved by (dx, dy) on the map, as a stacked view's is.
bool ComputeBoxShowsFrom(const float mvp[16], const float box[6], float dx, float dy);

// [Doruk-Aksoy] The texels of a reflection's picture of width by height that reflective pieces inside a box read, turned upside down as they read it, joined with those `already` read; the pass that draws it covers the picture's top left sceneW by sceneH, and only `within` of the pass showing the pieces is ever seen.
MirrorPictureRect ComputePlaneMirrorRect(const float mvp[16], const float mn[3], const float mx[3], int sceneW, int sceneH, int width, int height, const MirrorPictureRect &within, const MirrorPictureRect &already);

// [Doruk-Aksoy] Whether a box lies wholly on the side plane drops, which holds what has x * plane[0] + y * plane[1] + z * plane[2] + plane[3] at 0 or more; an all-zero plane drops nothing.
bool ComputeBoxBehindPlane(const float plane[4], const float mn[3], const float mx[3]);

// [Doruk-Aksoy] The planes that bound what a pass shows, each as ComputeBoxBehindPlane reads one, its two clip planes and then the six of its view-projection (column-major, Vulkan depth).
struct PassPlanes
{
	float plane[8][4];
};
PassPlanes ComputePassPlanes(const float mvp[16], const float clip[4], const float level[4]);

// [Doruk-Aksoy] Whether any of a box can show in the pass: false only when it lies wholly behind one of the planes, which for the view's is ComputeBoxMayBeVisible's answer without its eight corners.
bool ComputeBoxMayShow(const PassPlanes &planes, const float mn[3], const float mx[3]);

// [Doruk-Aksoy] The clip-space window that spreads the texels `shown` of a pass of width by height, rows from the top, over the whole of it, so a box test sees only what lands in them; the pass itself when that is none.
NdcWindow ComputeShownWindow(const MirrorPictureRect &shown, int width, int height);

}} // namespace zx::hwrender

#endif // ZX_PLANEMIRROR_COMPUTE_H
