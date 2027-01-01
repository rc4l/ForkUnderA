// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/hwrender/computation/linemirror_compute.h"

#include <math.h>
#include <algorithm>
#include <cmath>
#include <cstddef>

namespace zx { namespace hwrender {

bool ComputeMirrorEye(float nx, float ny, float d, float px, float py, unsigned angle, float &rx, float &ry, unsigned &outAngle)
{
	const float dist = nx * px + ny * py - d;
	if (dist <= 0.f) return false;
	rx = px - 2.f * dist * nx;
	ry = py - 2.f * dist * ny;
	// [rc4l] The line's own direction is (-ny, nx), the normal being (dy, -dx) over the length.
	const float twoPi = 2.f * 3.14159265f;
	const float mirrorAng = atan2f(nx, -ny);
	const float camAng = (float)(angle >> 19) * twoPi / 8192.f;
	// [rc4l] Wrapped before converting, since a negative angle into an unsigned BAM is undefined.
	float refAng = fmodf(2.f * mirrorAng - camAng, twoPi);
	if (refAng < 0.f) refAng += twoPi;
	outAngle = (unsigned)(refAng / twoPi * 4294967296.0);
	return true;
}

bool ComputeMirrorLevelDrawn(int level, int recursions)
{
	return level <= recursions;
}

bool ComputeLineViewDrawn(bool portal, int level, int mirrorRecursions, int portalRecursions)
{
	return ComputeMirrorLevelDrawn(level, portal ? portalRecursions : mirrorRecursions);
}

bool ComputeBehindMirror(float nx, float ny, float d, float x1, float y1, float x2, float y2)
{
	return nx * x1 + ny * y1 <= d && nx * x2 + ny * y2 <= d;
}

NestedMirror ComputeNestedMirror(bool levelDrawn, bool viewsWalked, bool chainWalked, bool onScreen)
{
	if (levelDrawn && viewsWalked) return chainWalked ? NestedMirror::kPicture : NestedMirror::kNone;
	return onScreen ? NestedMirror::kBlack : NestedMirror::kNone;
}

float ComputePassShare(const MirrorPictureRect &shown, int width, int height)
{
	if (shown.Empty() || width <= 0 || height <= 0) return 1.f;
	return (float)(shown.x1 - shown.x0) * (float)(shown.y1 - shown.y0) / ((float)width * (float)height);
}

MirrorPictureRect ComputeEdgesOnScreen(const float mvp[16], const float (*corners)[3], const int (*edges)[2], int count, int width, int height)
{
	// [Doruk-Aksoy] How far in front of the eye an edge is cut off, since dividing by depth folds what is behind it to the wrong side.
	const float nearest = 0.01f;
	float minX = 1.f, maxX = -1.f, minY = 1.f, maxY = -1.f;
	const auto reach = [&](float cx, float cy, float w)
	{
		const float x = std::min(std::max(cx / w, -1.f), 1.f), y = std::min(std::max(cy / w, -1.f), 1.f);
		minX = std::min(minX, x); maxX = std::max(maxX, x);
		minY = std::min(minY, y); maxY = std::max(maxY, y);
	};
	for (int k = 0; k < count; k++)
	{
		float a[4], b[4];
		for (int r = 0; r < 4; r++)
		{
			const float *p = corners[edges[k][0]], *q = corners[edges[k][1]];
			a[r] = mvp[r] * p[0] + mvp[4 + r] * p[1] + mvp[8 + r] * p[2] + mvp[12 + r];
			b[r] = mvp[r] * q[0] + mvp[4 + r] * q[1] + mvp[8 + r] * q[2] + mvp[12 + r];
		}
		if (a[3] >= nearest) reach(a[0], a[1], a[3]);
		if (b[3] >= nearest) reach(b[0], b[1], b[3]);
		if ((a[3] >= nearest) == (b[3] >= nearest)) continue;
		const float t = (nearest - a[3]) / (b[3] - a[3]);
		reach(a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, nearest);
	}
	if (minX >= maxX || minY >= maxY) return { 0, 0, 0, 0 };
	// [Doruk-Aksoy] A texel to spare on every side, for the filter the face reads through and its edge's rounding.
	const int spare = 2;
	return { (int)std::floor((minX + 1.f) * 0.5f * width) - spare, (int)std::floor((1.f - maxY) * 0.5f * height) - spare,
		(int)std::ceil((maxX + 1.f) * 0.5f * width) + spare, (int)std::ceil((1.f - minY) * 0.5f * height) + spare };
}

MirrorPictureRect ComputeMirrorPictureRect(const float mvp[16], const float corners[4][3], int width, int height, const MirrorPictureRect &shown, bool flipped)
{
	static const int kRound[4][2] = { { 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 0 } };
	const MirrorPictureRect seen = ComputeEdgesOnScreen(mvp, corners, kRound, 4, width, height);
	const int left = std::max(seen.x0, shown.x0), right = std::min(seen.x1, shown.x1);
	const int top = std::max(seen.y0, shown.y0), bottom = std::min(seen.y1, shown.y1);
	if (!flipped) return { left, top, right, bottom };
	return { width - right, top, width - left, bottom };
}

MirrorPicturePlace ComputeMirrorPicturePlace(std::vector<std::vector<MirrorPictureRect> > &taken, const MirrorPictureRect &rect, int width, int height)
{
	const int w = rect.x1 - rect.x0, h = rect.y1 - rect.y0;
	for (size_t at = 0; at < taken.size(); at++)
	{
		std::vector<MirrorPictureRect> &held = taken[at];
		const auto fits = [&](int x, int y)
		{
			return x + w <= width && y + h <= height && std::none_of(held.begin(), held.end(),
				[&](const MirrorPictureRect &t) { return t.x0 < x + w && x < t.x1 && t.y0 < y + h && y < t.y1; });
		};
		// [Doruk-Aksoy] Beside a taken rect at its top, or under it at its left.
		for (size_t k = 0; k < held.size() * 2; k++)
		{
			const MirrorPictureRect t = held[k / 2];
			const int x = k % 2 == 0 ? t.x1 : t.x0, y = k % 2 == 0 ? t.y0 : t.y1;
			if (!fits(x, y)) continue;
			held.push_back({ x, y, x + w, y + h });
			return { (int)at, x, y };
		}
	}
	taken.push_back({ { 0, 0, w, h } });
	return { (int)taken.size() - 1, 0, 0 };
}

void ComputeMirrorPlaneRecords(const float *faceVerts, unsigned mirrors, const int *lines, float *out)
{
	for (unsigned i = 0; i < mirrors; i++)
	{
		const float *v = faceVerts + i * kMirrorFaceFloats;
		float *o = out + i * kMirrorPlaneFloats;
		o[0] = v[3]; o[1] = v[4]; o[2] = v[5]; o[3] = (float)lines[i];
	}
}

}} // namespace zx::hwrender
