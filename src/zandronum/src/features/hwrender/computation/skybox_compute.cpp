// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/hwrender/computation/skybox_compute.h"

namespace zx { namespace hwrender {

namespace {

const float kHalf = 128.f;

// [rc4l] A quad's four corners, in RenderBox's strip order, as two triangles (0,1,2) and (2,1,3); the sky pipeline culls nothing, so winding does not matter.
void PushQuad(SkyBoxCorner *corners, int &n, const float x[4], const float y[4], const float z[4], const float u[4], const float v[4])
{
	static const int order[6] = { 0, 1, 2, 2, 1, 3 };
	for (int i = 0; i < 6; i++)
	{
		const int k = order[i];
		const SkyBoxCorner c = { x[k], y[k], z[k], u[k], v[k] };
		corners[n++] = c;
	}
}

} // namespace

int ComputeSkyBoxGeometry(bool sixFace, bool flipTop, float stretch, SkyBoxCorner *corners, int *cornerCount, SkyBoxRun *runs)
{
	const float T = kHalf, H = kHalf / (stretch > 0.f ? stretch : 1.f);
	int n = 0, r = 0;
	// [rc4l] North, east, south and west, as RenderBox's FaceStart(0..3).
	const float wx[4][4] = { { T, -T, T, -T }, { -T, -T, -T, -T }, { -T, T, -T, T }, { T, T, T, T } };
	const float wy[4] = { H, H, -H, -H };
	const float wz[4][4] = { { -T, -T, -T, -T }, { -T, T, -T, T }, { T, T, T, T }, { T, -T, T, -T } };
	const float wv[4] = { 0.f, 0.f, 1.f, 1.f };
	for (int f = 0; f < 4; f++)
	{
		// [rc4l] A wrapped texture's U runs 0, .25, .5, .75, 1 around the walls, so the four walls are one run of faces[0].
		const float u0 = sixFace ? 0.f : f * 0.25f, u1 = sixFace ? 1.f : u0 + 0.25f;
		const float wu[4] = { u0, u1, u0, u1 };
		if (sixFace || f == 0) { const SkyBoxRun run = { sixFace ? f : 0, n, 0 }; runs[r++] = run; }
		PushQuad(corners, n, wx[f], wy, wz[f], wu, wv);
		runs[r - 1].count = n - runs[r - 1].first;
	}
	const int top = sixFace ? 4 : 1;
	const float px[4] = { T, -T, T, -T }, pz[4] = { -T, -T, T, T }, pu[4] = { 0.f, 1.f, 0.f, 1.f };
	const float f0 = flipTop ? 1.f : 0.f;
	const float ty[4] = { H, H, H, H }, tv[4] = { f0, f0, 1.f - f0, 1.f - f0 };
	runs[r].face = top; runs[r].first = n;
	PushQuad(corners, n, px, ty, pz, pu, tv);
	runs[r].count = n - runs[r].first; r++;
	const float by[4] = { -H, -H, -H, -H }, bv[4] = { 0.f, 0.f, 1.f, 1.f };
	runs[r].face = top + 1; runs[r].first = n;
	PushQuad(corners, n, px, by, pz, pu, bv);
	runs[r].count = n - runs[r].first; r++;
	*cornerCount = n;
	return r;
}

}} // namespace zx::hwrender
