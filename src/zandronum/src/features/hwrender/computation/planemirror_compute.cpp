// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/hwrender/computation/planemirror_compute.h"
#include "features/hwrender/computation/slot_compute.h"

#include <algorithm>

namespace zx { namespace hwrender {

bool ComputePlaneMirrorFaces(bool ceiling, float planeZ, float viewZ)
{
	return ceiling ? viewZ <= planeZ : viewZ >= planeZ;
}

float ComputePlaneMirrorEyeZ(float planeZ, float viewZ)
{
	return 2.f * planeZ - viewZ;
}

void ComputePlaneMirrorClip(bool ceiling, float planeZ, float out[4])
{
	out[0] = 0.f; out[2] = 0.f;
	out[1] = ceiling ? -1.f : 1.f;
	out[3] = ceiling ? planeZ : -planeZ;
	if (out[3] == 0.f) out[3] = ceiling ? 0.0001f : -0.0001f;
}

int ComputePlaneMirrorSlot(MirrorPlane *slots, int &used, int maxSlots, MirrorPlane p)
{
	return ComputeSlotFor(slots, used, maxSlots, p);
}

bool ComputeBoxMayBeVisible(const float *mvp, const float mn[3], const float mx[3])
{
	// [rc4l] Bit k set when a corner is outside plane k: x<-w, x>w, y<-w, y>w, z<0, z>w.
	int allOutside = 63;
	for (int c = 0; c < 8; c++)
	{
		const float p[3] = { (c & 1) ? mx[0] : mn[0], (c & 2) ? mx[1] : mn[1], (c & 4) ? mx[2] : mn[2] };
		float clip[4];
		for (int r = 0; r < 4; r++)
			clip[r] = mvp[r] * p[0] + mvp[4 + r] * p[1] + mvp[8 + r] * p[2] + mvp[12 + r];
		int out = 0;
		if (clip[0] < -clip[3]) out |= 1;
		if (clip[0] >  clip[3]) out |= 2;
		if (clip[1] < -clip[3]) out |= 4;
		if (clip[1] >  clip[3]) out |= 8;
		if (clip[2] < 0.f)      out |= 16;
		if (clip[2] >  clip[3]) out |= 32;
		allOutside &= out;
	}
	return allOutside == 0;
}

bool ComputeBoxShowsFrom(const float mvp[16], const float box[6], float dx, float dy)
{
	const float mn[3] = { box[0] - dx, box[1], box[2] - dy }, mx[3] = { box[3] - dx, box[4], box[5] - dy };
	return ComputeBoxMayBeVisible(mvp, mn, mx);
}

MirrorPictureRect ComputePlaneMirrorRect(const float mvp[16], const float mn[3], const float mx[3], int sceneW, int sceneH, int width, int height, const MirrorPictureRect &within, const MirrorPictureRect &already)
{
	float corners[8][3];
	int edges[12][2], count = 0;
	for (int c = 0; c < 8; c++)
		for (int axis = 0; axis < 3; axis++)
		{
			corners[c][axis] = (c >> axis) & 1 ? mx[axis] : mn[axis];
			if ((c >> axis) & 1) continue;
			edges[count][0] = c;
			edges[count++][1] = c | (1 << axis);
		}
	const MirrorPictureRect all = ComputeEdgesOnScreen(mvp, corners, edges, count, sceneW, sceneH);
	const MirrorPictureRect seen = { std::max(all.x0, within.x0), std::max(all.y0, within.y0), std::min(all.x1, within.x1), std::min(all.y1, within.y1) };
	const MirrorPictureRect read = { std::max(seen.x0, 0), std::max(height - seen.y1, 0), std::min(seen.x1, width), std::min(height - seen.y0, height) };
	if (seen.Empty() || read.Empty()) return already;
	if (already.Empty()) return read;
	return { std::min(read.x0, already.x0), std::min(read.y0, already.y0), std::max(read.x1, already.x1), std::max(read.y1, already.y1) };
}

bool ComputeBoxBehindPlane(const float plane[4], const float mn[3], const float mx[3])
{
	float most = plane[3];
	for (int axis = 0; axis < 3; axis++) most += plane[axis] * (plane[axis] > 0.f ? mx[axis] : mn[axis]);
	return most < 0.f;
}

PassPlanes ComputePassPlanes(const float mvp[16], const float clip[4], const float level[4])
{
	PassPlanes out;
	for (int i = 0; i < 4; i++)
	{
		const float x = mvp[i * 4], y = mvp[i * 4 + 1], z = mvp[i * 4 + 2], w = mvp[i * 4 + 3];
		const float at[8] = { clip[i], level[i], w + x, w - x, w + y, w - y, z, w - z };
		for (int p = 0; p < 8; p++) out.plane[p][i] = at[p];
	}
	return out;
}

bool ComputeBoxMayShow(const PassPlanes &planes, const float mn[3], const float mx[3])
{
	for (const auto &plane : planes.plane) if (ComputeBoxBehindPlane(plane, mn, mx)) return false;
	return true;
}

NdcWindow ComputeShownWindow(const MirrorPictureRect &shown, int width, int height)
{
	if (shown.Empty() || width <= 0 || height <= 0) return { 1.f, 1.f, 0.f, 0.f };
	const float sx = (float)width / (shown.x1 - shown.x0), sy = (float)height / (shown.y1 - shown.y0);
	return { sx, sy, sx - (float)(shown.x0 + shown.x1) / (shown.x1 - shown.x0), (float)(shown.y0 + shown.y1) / (shown.y1 - shown.y0) - sy };
}

}} // namespace zx::hwrender
