// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/smart-chase/computation/passages_compute.h"
#include "features/smart-chase/computation/walklinks_compute.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <utility>
#include <vector>

namespace zx { namespace smartchase {

namespace {

int64_t ToSixteenths(double v) { return (int64_t)std::llround(v * kUnit); }

double Across(const WayPoint &a, const WayPoint &b) { return std::hypot((double)(a.x - b.x), (double)(a.y - b.y)); }

void Shift(WayPoint &point, const WayPoint &from, const WayPoint &to)
{
	point.x += to.x - from.x;
	point.y += to.y - from.y;
	point.z += to.z - from.z;
}

bool SameSide(const Way &a, const Way &b) { return a.through.id == b.through.id && a.through.mouth == b.through.mouth && a.through.side == b.through.side; }

} // namespace

std::vector<Mouths> ComputeMouths(const std::vector<Passage> &passages)
{
	std::vector<Mouths> out;
	for (const Passage &p : passages)
		if (p.id != 0 && out.size() < (size_t)kMostPassages)
			out.push_back(Mouths{ p.id, { { ToSixteenths(p.x[0]), ToSixteenths(p.y[0]), ToSixteenths(p.z[0]) }, { ToSixteenths(p.x[1]), ToSixteenths(p.y[1]), ToSixteenths(p.z[1]) } }, ToSixteenths(p.radius) });
	return out;
}

const Mouths *ComputeMouthsOf(const std::vector<Mouths> &all, int id)
{
	for (const Mouths &pair : all)
		if (pair.id == id)
			return &pair;
	return nullptr;
}

WayPoint ComputeMouthSide(const Mouths &pair, int mouth, int side, int64_t away)
{
	const WayPoint &at = pair.at[mouth];
	const double part = (side & 1) ? away * std::sqrt(0.5) : (double)away;
	return { at.x + std::llround(kDirX[side] * part), at.y + std::llround(kDirY[side] * part), at.z - pair.radius };
}

std::vector<WayPoint> ComputeMouthApproach(const Mouths &pair, int mouth, int side, int64_t before, int64_t step)
{
	std::vector<WayPoint> out;
	for (int64_t away = pair.radius + before; out.empty() || away > pair.radius - 2 * step; away -= step)
		out.push_back(ComputeMouthSide(pair, mouth, side, away));
	return out;
}

bool ComputeInMouth(const Mouths &pair, int mouth, const WayPoint &feet, int64_t tall)
{
	const WayPoint &at = pair.at[mouth];
	return Across(feet, at) < (double)pair.radius && std::abs(feet.z + tall / 2 - at.z) < pair.radius;
}

WayPoint ComputeMouthExit(const Mouths &pair, int mouth, int side, int64_t x, int64_t y)
{
	const WayPoint &in = pair.at[mouth], &out = pair.at[1 - mouth];
	const double dx = (double)(x - in.x), dy = (double)(y - in.y), deep = std::hypot(dx, dy);
	if (deep < 1)
		return ComputeMouthSide(pair, 1 - mouth, (side + kSides / 2) % kSides, 2 * pair.radius);
	const double part = (2.0 * pair.radius - deep) / deep;
	return { out.x - std::llround(dx * part), out.y - std::llround(dy * part), out.z - pair.radius };
}

MouthNews ComputeMouthNews(const std::vector<Mouths> &was, const std::vector<Mouths> &now)
{
	MouthNews news = was.size() == now.size() ? kSameMouths : kOtherMouths;
	for (const Mouths &pair : now)
	{
		const Mouths *before = ComputeMouthsOf(was, pair.id);
		if (before == nullptr || before->radius != pair.radius)
			return kOtherMouths;
		for (int k = 0; k < 2; k++)
		{
			const double moved = std::max(Across(before->at[k], pair.at[k]), (double)std::abs(before->at[k].z - pair.at[k].z));
			news = std::max(news, moved > 4.0 * pair.radius ? kOtherMouths : moved >= kCell ? kMovedMouths : kSameMouths);
		}
	}
	return news;
}

bool ComputeWaysMoved(const std::vector<Mouths> &was, const std::vector<Mouths> &now, std::vector<Way> &ways)
{
	const size_t count = ways.size();
	ways.erase(std::remove_if(ways.begin(), ways.end(), [&](Way &way) {
		if (way.through.id == 0)
			return false;
		const Mouths *before = ComputeMouthsOf(was, way.through.id), *pair = ComputeMouthsOf(now, way.through.id);
		if (before == nullptr || pair == nullptr)
			return true;
		for (WayPoint &point : way.path)
			Shift(point, before->at[way.through.mouth], pair->at[way.through.mouth]);
		Shift(way.land, before->at[1 - way.through.mouth], pair->at[1 - way.through.mouth]);
		return false;
	}), ways.end());
	return ways.size() != count;
}

bool ComputeWaysTaken(std::vector<Way> &ways, std::vector<Way> found)
{
	size_t before = 0, same = 0;
	for (const Way &way : ways)
	{
		if (way.through.id == 0)
			continue;
		before++;
		for (Way &next : found)
		{
			if (!SameSide(way, next))
				continue;
			next.hold = way.hold;
			same += way.from == next.from && way.to == next.to;
		}
	}
	ways.erase(std::remove_if(ways.begin(), ways.end(), [](const Way &way) { return way.through.id != 0; }), ways.end());
	const bool news = before != same || found.size() != same;
	for (Way &way : found)
		ways.push_back(std::move(way));
	return news;
}

}} // namespace zx::smartchase
