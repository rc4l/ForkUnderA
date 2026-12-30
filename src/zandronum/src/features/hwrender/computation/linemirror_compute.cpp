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

bool ComputeBehindMirror(float nx, float ny, float d, float x1, float y1, float x2, float y2)
{
	return nx * x1 + ny * y1 <= d && nx * x2 + ny * y2 <= d;
}

NestedMirror ComputeNestedMirror(bool levelDrawn, bool viewsWalked, bool chainWalked, bool onScreen)
{
	if (levelDrawn && viewsWalked) return chainWalked ? NestedMirror::kPicture : NestedMirror::kNone;
	return onScreen ? NestedMirror::kBlack : NestedMirror::kNone;
}

MirrorPictureRect ComputeMirrorPictureRect(const float mvp[16], const float corners[4][3], int width, int height)
{
	float minX = 1.f, maxX = -1.f, minY = 1.f, maxY = -1.f;
	for (int k = 0; k < 4; k++)
	{
		float c[4];
		for (int r = 0; r < 4; r++) c[r] = mvp[r] * corners[k][0] + mvp[4 + r] * corners[k][1] + mvp[8 + r] * corners[k][2] + mvp[12 + r];
		if (c[3] <= 0.01f) return { 0, 0, width, height };
		const float x = std::min(std::max(c[0] / c[3], -1.f), 1.f), y = std::min(std::max(c[1] / c[3], -1.f), 1.f);
		minX = std::min(minX, x); maxX = std::max(maxX, x);
		minY = std::min(minY, y); maxY = std::max(maxY, y);
	}
	if (minX >= maxX || minY >= maxY) return { 0, 0, 0, 0 };
	// [Doruk-Aksoy] A texel to spare on every side, for the filter the face reads through and its edge's rounding.
	const int spare = 2;
	MirrorPictureRect r;
	r.x0 = std::max((int)std::floor((1.f - maxX) * 0.5f * width) - spare, 0);
	r.x1 = std::min((int)std::ceil((1.f - minX) * 0.5f * width) + spare, width);
	r.y0 = std::max((int)std::floor((1.f - maxY) * 0.5f * height) - spare, 0);
	r.y1 = std::min((int)std::ceil((1.f - minY) * 0.5f * height) + spare, height);
	return r;
}

int ComputeSharedMirrorPicture(std::vector<std::vector<MirrorPictureRect> > &taken, const MirrorPictureRect &rect)
{
	const auto meets = [&rect](const MirrorPictureRect &t) { return t.x0 < rect.x1 && rect.x0 < t.x1 && t.y0 < rect.y1 && rect.y0 < t.y1; };
	size_t at = 0;
	while (at < taken.size() && std::any_of(taken[at].begin(), taken[at].end(), meets)) at++;
	if (at == taken.size()) taken.emplace_back();
	taken[at].push_back(rect);
	return (int)at;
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
