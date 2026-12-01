// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/hwrender/computation/skylook_compute.h"

namespace zx { namespace hwrender {

SkyLook ComputeSkyLook(const SkyLookIn &in)
{
	SkyLook s = { -1, 0.f, 0.f, false, -1, 0.f };
	if ((in.sectorSky & kSkyFlatFlag) && (in.sectorSky & (kSkyFlatFlag - 1)))
	{
		// [rc4l] Lightning swaps to the line's lower texture when it has one.
		const bool bottom = in.swapSkies && in.lineBottomValid;
		if (bottom ? in.lineBottomDraws : in.lineTopDraws)
		{
			s.texture = bottom ? in.lineBottom : in.lineTop;
			s.xOffset = bottom ? in.lineBottomX : in.lineTopX;
			s.yOffset = bottom ? in.lineBottomY : in.lineTopY;
			s.mirrored = in.lineMirrored;
			return s;
		}
	}
	if (in.doubleSky)
	{
		s.secondTexture = in.sky1;
		s.secondXOffset = in.sky1Pos;
	}
	const bool wantsSky2 = in.swapSkies || in.sectorSky == kSkyFlatFlag || in.doubleSky;
	if (wantsSky2 && in.sky2 != in.sky1)
	{
		s.texture = in.sky2;
		s.xOffset = in.sky2Pos;
	}
	else
	{
		s.texture = in.sky1;
		s.xOffset = in.sky1Pos;
	}
	// [rc4l] GLSkyPortal::DrawContents draws no second layer of the same texture.
	if (s.secondTexture == s.texture) s.secondTexture = -1;
	return s;
}

int ComputeSkyLookPicture(SkyLook *looks, int &count, int room, const SkyLook &look, const SkyLook &level)
{
	if (ComputeSameSkyLook(look, level)) return -1;
	for (int p = 0; p < count; p++) if (ComputeSameSkyLook(look, looks[p])) return p;
	if (count >= room) return -1;
	looks[count] = look;
	return count++;
}

int ComputeLevelSkyKeys(const int *sectorSkies, int count, int *keys, int room)
{
	if (room <= 0) return 0;
	int n = 0;
	keys[n++] = 0;
	for (int i = 0; i < count && n < room; i++)
	{
		const int key = ComputeSkyQuadKey(sectorSkies[i]);
		bool seen = false;
		for (int k = 0; k < n && !seen; k++) seen = keys[k] == key;
		if (!seen) keys[n++] = key;
	}
	return n;
}

int ComputeSkyLookPicturesAhead(const SkyLook *looks, int count, int room)
{
	int different = 0;
	for (int i = 0; i < count; i++)
	{
		bool earlier = false;
		for (int j = 0; j < i && !earlier; j++) earlier = ComputeSameSkyLook(looks[i], looks[j]);
		if (!earlier) different++;
	}
	const int pictures = different > 0 ? different - 1 : 0;
	return pictures < room ? pictures : room;
}

int ComputeSkyQuadKey(int sectorSky)
{
	if (!(sectorSky & kSkyFlatFlag)) return 0;
	const int line = sectorSky & (kSkyFlatFlag - 1);
	return line == 0 ? 1 : line + 1;
}

int ComputeSkyFromQuadKey(int key)
{
	if (key <= 0) return 0;
	return key == 1 ? kSkyFlatFlag : kSkyFlatFlag | (key - 1);
}

void ComputeSkyDrawConstants(float xOffsetDeg, bool mirrored, float yOffset, float vscale, int texh, bool secondLayer, float out[4])
{
	out[0] = (-180.0f + xOffsetDeg) * 3.14159265f / 180.0f;
	out[1] = mirrored ? -1.f : 1.f;
	out[2] = texh > 0 ? vscale * yOffset / (float)texh : 0.f;
	out[3] = secondLayer ? 1.f : 0.f;
}

bool ComputeSameSkyLook(const SkyLook &a, const SkyLook &b)
{
	return a.texture == b.texture && a.xOffset == b.xOffset && a.yOffset == b.yOffset && a.mirrored == b.mirrored &&
		a.secondTexture == b.secondTexture && (a.secondTexture < 0 || a.secondXOffset == b.secondXOffset);
}

SkyLook ComputeSkyBoxLook(const SkyLook &look)
{
	// [rc4l] UZDoom's RenderBox takes only the texture and the turn.
	SkyLook s = look;
	s.mirrored = false;
	s.yOffset = 0.f;
	s.secondTexture = -1;
	s.secondXOffset = 0.f;
	return s;
}

int ComputeBackgroundSkyKey(const int *keys, int count)
{
	// [rc4l] A view shows few skies, so their counts sit in a small table; keys past it are left out of the vote.
	const int kRoom = 32;
	int seen[kRoom], tally[kRoom], distinct = 0;
	for (int i = 0; i < count; i++)
	{
		int at = 0;
		while (at < distinct && seen[at] != keys[i]) at++;
		if (at == distinct)
		{
			if (distinct == kRoom) continue;
			seen[distinct] = keys[i]; tally[distinct] = 0; distinct++;
		}
		tally[at]++;
	}
	int best = 0, bestCount = 0;
	for (int i = 0; i < distinct; i++)
	{
		const int key = seen[i], n = tally[i];
		if (n > bestCount || (n == bestCount && best != 0 && (key == 0 || key < best))) { best = key; bestCount = n; }
	}
	return best;
}

}} // namespace zx::hwrender
