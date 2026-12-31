// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/hwrender/computation/spriteatlas_compute.h"

#include <cstddef>
#include <cmath>
#include <cstring>

namespace zx { namespace hwrender {

bool ComputeAtlasPlace(std::vector<AtlasPage> &pages, int maxPages, int pageW, int pageH, int w, int h, AtlasPlace &out)
{
	if (w <= 0 || h <= 0 || w > pageW || h > pageH) return false;
	for (int p = 0; p < maxPages; p++)
	{
		if (p == (int)pages.size()) pages.emplace_back();
		AtlasPage &page = pages[p];
		for (AtlasShelf &s : page.shelves)
		{
			if (s.height < h || s.height > h * 2 || s.x + w > pageW) continue;
			out = { p, s.x, s.y };
			s.x += w;
			return true;
		}
		if (page.top + h > pageH) continue;
		page.shelves.push_back({ page.top, h, w });
		out = { p, 0, page.top };
		page.top += h;
		return true;
	}
	return false;
}

void ComputeAtlasUV(int x, int y, int w, int h, int pageW, int pageH, float &u, float &v)
{
	u = (x + u * w) / (float)pageW;
	v = (y + v * h) / (float)pageH;
}

void ComputeAtlasSpan(int y, int h, int pageH, float &top, float &bottom)
{
	float u = 0.f;
	ComputeAtlasUV(0, y, 0, h, 1, pageH, u, top);
	ComputeAtlasUV(0, y, 0, h, 1, pageH, u, bottom);
}

AtlasMiss ComputeAtlasMissReason(const AtlasPieceFacts &f)
{
	// [Doruk-Aksoy] A model surface is never a quad and always solid, so those two ask nothing of it; a non-quad's UVs must stay inside, as a quad's sprite UVs do.
	if (f.gpuModel && !f.uvInside) return kAtlasMissModel;
	if (!f.gpuModel && !f.quad && !f.uvInside) return kAtlasMissShape;
	if (!f.gpuModel && f.solid) return kAtlasMissSolid;
	if (f.hud) return kAtlasMissHud;
	if (f.mirrorView >= 0 || f.onMirror >= 0) return kAtlasMissMirror;
	if (f.fuzz != 0) return kAtlasMissFuzz;
	if (f.actorMaterial) return kAtlasMissActorMaterial;
	return kAtlasTakes;
}

bool ComputeAtlasUVInside(const float *uv, int count, int stride)
{
	if (uv == nullptr || count <= 0) return false;
	for (int i = 0; i < count; i++)
	{
		const float u = uv[(size_t)i * stride], v = uv[(size_t)i * stride + 1];
		if (!(u >= 0.f && u <= 1.f && v >= 0.f && v <= 1.f)) return false;
	}
	return true;
}

bool ComputeAtlasPieceEligible(const AtlasPieceFacts &f)
{
	return ComputeAtlasMissReason(f) == kAtlasTakes;
}

void ComputeAtlasModelWords(int pageSize, int x, int y, int w, int h, float out[3])
{
	out[0] = (float)pageSize;
	out[1] = (float)(x * 4096 + y);
	out[2] = (float)(w * 4096 + h);
}

void ComputeAtlasModelUV(const float words[3], float &u, float &v)
{
	if (words[0] < 0.5f) return;
	const float x = std::floor(words[1] / 4096.f), y = words[1] - x * 4096.f;
	const float w = std::floor(words[2] / 4096.f), h = words[2] - w * 4096.f;
	const int page = (int)(words[0] + 0.5f);
	ComputeAtlasUV((int)x, (int)y, (int)w, (int)h, page, page, u, v);
}

bool ComputeAtlasEligible(const AtlasCandidate &c, int maxSide)
{
	return c.perMaterial && c.pointSampled && c.sprite && c.plainTexture && c.registered && c.width > 0 && c.height > 0 && c.width <= maxSide && c.height <= maxSide;
}

void ComputeAtlasFramed(const unsigned char *rgba, int w, int h, std::vector<unsigned char> &out)
{
	const int fw = w + 2;
	out.assign((size_t)fw * (h + 2) * 4, 0);
	for (int y = 0; y < h; y++) memcpy(&out[((size_t)(y + 1) * fw + 1) * 4], rgba + (size_t)y * w * 4, (size_t)w * 4);
}

AtlasLayout ComputeAtlasLayout(bool bindsEachMaterial)
{
	return bindsEachMaterial ? AtlasLayout{ 4096, 1 } : AtlasLayout{ 2048, 2 };
}

unsigned long long ComputeAtlasKey(int textureIndex, int slotTranslation, bool cropped)
{
	return ((unsigned long long)((unsigned)textureIndex * 2u + (cropped ? 1u : 0u)) << 32) | (unsigned)slotTranslation;
}

}} // namespace zx::hwrender
