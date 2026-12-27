// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/hwrender/computation/skyportal_compute.h"

#include <cstddef>   // [Doruk-Aksoy] NULL

namespace zx { namespace hwrender {

bool ComputeBeyondSkyPortalReach(float minX, float maxX, float minY, float maxY,
                                 float camX, float camY, float reach)
{
	return minX > camX + reach || maxX < camX - reach || minY > camY + reach || maxY < camY - reach;
}

bool ComputeSkyPortalLeavesOut(bool skyPortalPass, bool skyboxWalked, float reach, float minX, float maxX, float minY, float maxY,
                               float camX, float camY)
{
	return skyPortalPass && !skyboxWalked && reach > 0.f && ComputeBeyondSkyPortalReach(minX, maxX, minY, maxY, camX, camY, reach);
}

void ComputePassEye(bool skyPortalPass, const float *player, const float *portal, const float *viewEye, float *out)
{
	const float *eye = skyPortalPass ? portal : viewEye != NULL ? viewEye : player;
	for (int i = 0; i < 3; i++) out[i] = eye[i];
}

int ComputeSkyPortalViewCap(int asked)
{
	return asked < 1 ? 1 : asked > kMaxSkyPortalViews ? (int)kMaxSkyPortalViews : asked;
}

int ComputeSkyPicture(int viewpoint, const int *drawn, int count)
{
	for (int i = 0; i < count; i++) if (drawn[i] == viewpoint) return i;
	return 0;
}

void ComputeSkyPictureRuns(const int *quadPicture, int quads, int pictures, int *order, int *runFirst, int *runCount)
{
	for (int p = 0; p < pictures; p++) runCount[p] = 0;
	for (int q = 0; q < quads; q++) runCount[quadPicture[q]]++;
	int first = 0;
	for (int p = 0; p < pictures; p++) { runFirst[p] = first; first += runCount[p]; }
	int filled[kMaxSkyPortalViews] = {};
	for (int q = 0; q < quads; q++)
	{
		const int p = quadPicture[q];
		order[runFirst[p] + filled[p]++] = q;
	}
}

bool ComputeSkyViewComplete(bool color, bool depth, bool binding)
{
	return color && depth && binding;
}

int ComputeSkyViewSlots(int total, int wanted, const std::function<bool(int)> &usable, int *slots)
{
	int ready = 0;
	for (int i = 0; i < total && ready < wanted; i++)
		if (usable(i)) slots[ready++] = i;
	return ready;
}

int ComputeSkyPortalDivisor(int asked)
{
	return asked < 1 ? 1 : asked > 4 ? 4 : asked;
}

std::string ComputePictureDivShader(const char *shader, int divisor)
{
	static const std::string token = "PICTURE_DIV";
	const std::string number = std::to_string(divisor) + ".0";
	std::string out = shader;
	for (size_t at = out.find(token); at != std::string::npos; at = out.find(token, at + number.size())) out.replace(at, token.size(), number);
	return out;
}

}} // namespace zx::hwrender
