// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/menu-style/computation/skinpicture_compute.h"

#include <algorithm>
#include <cstddef>

namespace zx
{

namespace
{

// [Doruk-Aksoy] One draw's share of one direction: where the whole picture starts, how long it is, and the pixels of it that show.
struct Span
{
	double start, length;
	int from, to;
};

int Rounded(double v)
{
	return static_cast<int>(v + 0.5);
}

void AddSpan(std::vector<Span> &out, double start, double length, int from, int to)
{
	if (to <= from)
		return;
	const Span s = { start, length, from, to };
	out.push_back(s);
}

// [Doruk-Aksoy] The middle of one direction, `src` picture pixels starting `before` into it, repeated over `from` to `to`.
void AddTiles(std::vector<Span> &out, int tex, int before, int src, int from, int to, double scale)
{
	const double step = std::max(src * scale, static_cast<double>(to - from) / kMaxTiles);
	const double perPixel = step / src;
	for (int i = 0; from + Rounded(i * step) < to; ++i)
	{
		const double at = from + i * step;
		AddSpan(out, at - before * perPixel, tex * perPixel, from + Rounded(i * step), std::min(to, from + Rounded((i + 1) * step)));
	}
}

// [Doruk-Aksoy] One direction cut into its two edges, which share a rect too small for both, and the middle between them.
std::vector<Span> Spans(int tex, int before, int after, int pos, int len, double scale, bool tile)
{
	// [Doruk-Aksoy] Edges that would leave no middle give up one pixel each, so there is always one to stretch.
	before = std::min(before, std::max(0, (tex - 1) / 2));
	after = std::min(after, std::max(0, (tex - 1) / 2));

	double capA = before * scale, capB = after * scale;
	if (capA + capB > len)
	{
		const double shrink = len / (capA + capB);
		capA *= shrink;
		capB *= shrink;
	}
	const int a = pos + Rounded(capA);
	const int b = std::max(a, pos + len - Rounded(capB));

	std::vector<Span> out;
	if (before > 0)
		AddSpan(out, pos, tex * capA / before, pos, a);

	const int src = tex - before - after;
	if (tile)
		AddTiles(out, tex, before, src, a, b, scale);
	else
	{
		const double perPixel = static_cast<double>(b - a) / src;
		AddSpan(out, a - before * perPixel, tex * perPixel, a, b);
	}

	if (after > 0)
	{
		const double full = tex * capB / after;
		AddSpan(out, pos + len - full, full, b, pos + len);
	}
	return out;
}

std::vector<PictureDraw> Cross(const std::vector<Span> &across, const std::vector<Span> &down, int clipTop, int clipBottom)
{
	std::vector<PictureDraw> out;
	for (std::size_t j = 0; j < down.size(); ++j)
	{
		const int top = (clipTop >= 0) ? std::max(down[j].from, clipTop) : down[j].from;
		const int bottom = (clipTop >= 0) ? std::min(down[j].to, clipBottom) : down[j].to;
		if (bottom <= top)
			continue;

		for (std::size_t i = 0; i < across.size(); ++i)
		{
			const PictureDraw d = { across[i].start, down[j].start, across[i].length, down[j].length, across[i].from, top, across[i].to, bottom };
			out.push_back(d);
		}
	}
	return out;
}

} // namespace

std::vector<PictureDraw> ComputePictureDraws(const StylePicture &picture, int texW, int texH, const PictureRect &dest, double scale,
	int clipTop, int clipBottom)
{
	if (texW <= 0 || texH <= 0 || dest.w <= 0 || dest.h <= 0 || scale <= 0)
		return std::vector<PictureDraw>();

	return Cross(Spans(texW, picture.left, picture.right, dest.x, dest.w, scale, picture.tile),
		Spans(texH, picture.top, picture.bottom, dest.y, dest.h, scale, picture.tile), clipTop, clipBottom);
}

std::vector<PictureDraw> ComputeBackdropDraws(BackdropFit fit, int texW, int texH, int screenW, int screenH, double scale)
{
	const PictureRect whole = { 0, 0, screenW, screenH };
	StylePicture plain;
	plain.tile = (fit == BackdropFit::Tile);
	std::vector<PictureDraw> out = ComputePictureDraws(plain, texW, texH, whole, scale, -1, -1);
	if (fit != BackdropFit::Fill || out.empty())
		return out;

	const double cover = std::max(static_cast<double>(screenW) / texW, static_cast<double>(screenH) / texH);
	out[0].w = texW * cover;
	out[0].h = texH * cover;
	out[0].x = (screenW - out[0].w) / 2;
	out[0].y = (screenH - out[0].h) / 2;
	return out;
}

PictureRect ComputeFittedPicture(int texW, int texH, int boxW, int boxH)
{
	PictureRect r = { 0, 0, 0, 0 };
	if (texW <= 0 || texH <= 0 || boxW <= 0 || boxH <= 0)
		return r;

	const double shrink = std::min(1.0, std::min(static_cast<double>(boxW) / texW, static_cast<double>(boxH) / texH));
	r.w = std::max(1, Rounded(texW * shrink));
	r.h = std::max(1, Rounded(texH * shrink));
	return r;
}

} // namespace zx
