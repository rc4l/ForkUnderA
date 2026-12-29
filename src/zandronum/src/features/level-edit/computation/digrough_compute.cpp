// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/level-edit/computation/digrough_compute.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "features/level-edit/computation/leveledit_compute.h"

namespace zx { namespace leveledit {

namespace {

const double kTurn = 2 * 3.14159265358979323846;

// [Doruk-Aksoy] How much of the way to the next corner one may move, so that a triangle's stay less than half a turn apart.
const double kMostShift = 0.4;

// [Doruk-Aksoy] The random numbers a corner and a lump take, and where the lumps' start.
const int kCornerSteps = 2;
const int kLumpSteps = 6;
const int kFirstLumpStep = 1000;

} // namespace

bool ComputeRoughnessKnown(const Roughness &rough)
{
	return rough.jagged >= 0 && rough.jagged <= kMostJagged && rough.uneven >= 0 && rough.uneven <= 1 && rough.lumps >= 0 && rough.lumps <= kMostLumps
		&& (rough.flags & ~kRoughFlags) == 0;
}

double ComputeRandomPart(int seed, int step)
{
	uint32_t h = uint32_t(seed) * 0x9E3779B9u + uint32_t(step) * 0x85EBCA6Bu + 0x2545F491u;
	h = (h ^ (h >> 15)) * 0x2C1B3C6Du;
	h = (h ^ (h >> 12)) * 0x297A2D39u;
	h ^= h >> 15;
	return h / 4294967296.0;
}

std::vector<Point> ComputeRoughPolygon(const Point &centre, double radius, int corners, double angle, const Roughness &rough)
{
	if (rough.jagged <= 0)
		return ComputePolygon(centre, radius, corners, angle);
	std::vector<double> in(corners);
	for (int i = 0; i < corners; i++)
	{
		const double part = ComputeRandomPart(rough.seed, i * kCornerSteps);
		// [Doruk-Aksoy] A spike keeps most of its reach and what is between two loses most of it.
		in[i] = (rough.flags & kRoughSpikes) == 0 ? part : i % 2 == 0 ? part / 4 : (1 + part) / 2;
	}
	if ((rough.flags & kRoughSmooth) != 0)
	{
		const std::vector<double> was = in;
		for (int i = 0; i < corners; i++)
			in[i] = (was[(i + corners - 1) % corners] + 2 * was[i] + was[(i + 1) % corners]) / 4;
	}
	std::vector<Point> points;
	for (int i = 0; i < corners; i++)
	{
		const double shift = (ComputeRandomPart(rough.seed, i * kCornerSteps + 1) - 0.5) * kMostShift * rough.jagged;
		const double at = angle + (i + shift) * kTurn / corners, out = radius * (1 - rough.jagged * in[i]);
		points.push_back(ComputeSnapped(Point{ centre.x + std::cos(at) * out, centre.y + std::sin(at) * out }));
	}
	return points;
}

std::vector<Lump> ComputeLumps(const Point &centre, double radius, const Roughness &rough)
{
	std::vector<Lump> lumps;
	for (int i = 0; rough.uneven > 0 && i < rough.lumps; i++)
	{
		const auto part = [&rough, i](int k) { return ComputeRandomPart(rough.seed, kFirstLumpStep + i * kLumpSteps + k); };
		// [Doruk-Aksoy] The root spreads them evenly over the hole, not round its middle.
		const double at = part(0) * kTurn, out = std::sqrt(part(1)) * radius * 0.8, by = rough.uneven * (0.3 + 0.7 * part(3));
		Lump l;
		l.centre = Point{ centre.x + std::cos(at) * out, centre.y + std::sin(at) * out };
		l.radius = radius * (0.2 + 0.25 * part(2));
		l.corners = 4 + int(part(4) * 4);
		l.angle = part(5) * kTurn;
		// [Doruk-Aksoy] Deeper and less deep by turns, so that even two differ.
		l.depth = i % 2 == 0 ? 1 - by : 1 + by;
		l.seed = rough.seed + (i + 1) * 7919;
		lumps.push_back(l);
	}
	return lumps;
}

}} // namespace zx::leveledit
