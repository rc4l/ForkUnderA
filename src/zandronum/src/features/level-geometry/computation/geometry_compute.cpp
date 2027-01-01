// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/level-geometry/computation/geometry_compute.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace zx { namespace levelgeometry {

namespace {

const double kTurn = 6.283185307179586;

// [Doruk-Aksoy] Twice the signed area of a, b and p: above 0 with p left of the way from a to b, exactly 0 on the line.
double Cross(const Segment &line, const Point &p)
{
	return (line.b.x - line.a.x) * (p.y - line.a.y) - (line.b.y - line.a.y) * (p.x - line.a.x);
}

bool OnSegment(const Segment &line, const Point &p)
{
	return Cross(line, p) == 0 && p.x >= std::min(line.a.x, line.b.x) && p.x <= std::max(line.a.x, line.b.x)
		&& p.y >= std::min(line.a.y, line.b.y) && p.y <= std::max(line.a.y, line.b.y);
}

// [Doruk-Aksoy] Where a line crosses the row at y and how far it leans per unit up; its lower end counts and its upper one doesn't, so a corner is crossed once.
struct Crossing
{
	bool crosses;
	double x, slope;
};

Crossing CrossRow(const Segment &line, double y)
{
	const Point &low = line.a.y < line.b.y ? line.a : line.b;
	const Point &high = line.a.y < line.b.y ? line.b : line.a;
	if (y < low.y || y >= high.y)
		return Crossing{ false, 0, 0 };
	const double slope = (high.x - low.x) / (high.y - low.y);
	return Crossing{ true, low.x + (y - low.y) * slope, slope };
}

} // namespace

EastRay::EastRay(const Point &from) : from(from), onLine(false), onOpen(false), crossed(false), open(false), crossX(0), crossSlope(0)
{
}

void EastRay::Add(const Segment &line, bool frontOpen, bool backOpen)
{
	if (OnSegment(line, from))
	{
		onLine = true;
		onOpen = onOpen || frontOpen || backOpen;
		return;
	}
	const Crossing c = CrossRow(line, from.y);
	if (!c.crosses || c.x < from.x)
		return;
	// [Doruk-Aksoy] A line heading south has its front to the west, where the point is.
	const bool facing = line.b.y < line.a.y ? frontOpen : backOpen;
	const bool same = crossed && c.x == crossX && c.slope == crossSlope;
	if (same)
	{
		open = open || facing;
		return;
	}
	// [Doruk-Aksoy] Of two lines rising from one corner, the one leaning further west is met first.
	if (crossed && (c.x > crossX || (c.x == crossX && c.slope > crossSlope)))
		return;
	crossed = true;
	crossX = c.x;
	crossSlope = c.slope;
	open = facing;
}

bool EastRay::DecidedBefore(double x) const
{
	return onLine || (crossed && crossX < x);
}

bool EastRay::Inside() const
{
	return onLine ? onOpen : open;
}

bool ComputeInsideLoops(const std::vector<Segment> &lines, const Point &at)
{
	bool inside = false;
	for (const Segment &line : lines)
	{
		const Crossing c = CrossRow(line, at.y);
		if (c.crosses && c.x > at.x)
			inside = !inside;
	}
	return inside;
}

Nearest ComputeNearestOnLine(const Segment &line, const Point &to)
{
	const double dx = line.b.x - line.a.x, dy = line.b.y - line.a.y;
	const double length2 = dx * dx + dy * dy;
	const double along = length2 > 0 ? ((to.x - line.a.x) * dx + (to.y - line.a.y) * dy) / length2 : 0;
	Point at;
	if (along <= 0)
		at = line.a;
	else if (along >= 1)
		at = line.b;
	else
		at = Point{ line.a.x + along * dx, line.a.y + along * dy };
	const double ox = to.x - at.x, oy = to.y - at.y;
	return Nearest{ at, std::sqrt(ox * ox + oy * oy) };
}

int ComputeLineSide(const Segment &line, const Point &at)
{
	return Cross(line, at) > 0 ? 1 : 0;
}

bool ComputeIsWall(int kind, const WallFacts &facts)
{
	if (kind == kWallAny || !facts.twoSided)
		return true;
	if (kind == kWallOneSided)
		return false;
	return facts.blocks || (facts.checkOpening && (facts.openBottom > facts.needBottom || facts.openTop < facts.needTop
		|| facts.openTop - facts.openBottom < facts.needTop - facts.needBottom));
}

double ComputeNextRadius(double radius, double longest)
{
	return std::min(radius * 4, longest);
}

int ComputePointLocation(bool inside, bool inPolyobj, double z, double floor, double ceiling, const std::vector<Span> &solids)
{
	if (!inside)
		return kPointVoid;
	if (z < floor)
		return kPointBelowFloor;
	if (z > ceiling)
		return kPointAboveCeiling;
	if (inPolyobj)
		return kPointInPolyobj;
	for (const Span &s : solids)
	{
		if (z >= s.bottom && z < s.top)
			return kPointIn3DFloor;
	}
	return kPointOpen;
}

Shape ComputeShape(int sector, const std::vector<Edge> &edges)
{
	Shape shape = {};
	std::unordered_multimap<int, size_t> leaving;
	double twice = 0;
	for (size_t i = 0; i < edges.size(); i++)
	{
		const Point &a = edges[i].line.a, &b = edges[i].line.b;
		leaving.emplace(edges[i].from, i);
		const int other = edges[i].other;
		if (other != sector)
			twice += a.y * b.x - a.x * b.y;
		if (other >= 0 && other != sector && std::find(shape.neighbours.begin(), shape.neighbours.end(), other) == shape.neighbours.end())
			shape.neighbours.push_back(other);
		if (i == 0)
			shape.minX = shape.maxX = a.x, shape.minY = shape.maxY = a.y;
		for (const Point *p : { &a, &b })
		{
			shape.minX = std::min(shape.minX, p->x);
			shape.maxX = std::max(shape.maxX, p->x);
			shape.minY = std::min(shape.minY, p->y);
			shape.maxY = std::max(shape.maxY, p->y);
		}
	}
	shape.area = std::fabs(twice) / 2;

	std::vector<bool> walked(edges.size(), false);
	std::unordered_set<int> met;
	const auto meet = [&](int v) { if (met.insert(v).second) shape.vertices.push_back(v); };
	for (size_t first = 0; first < edges.size(); first++)
	{
		size_t at = first;
		bool more = !walked[first];
		while (more)
		{
			walked[at] = true;
			meet(edges[at].from);
			meet(edges[at].to);
			more = false;
			size_t next = 0;
			const auto range = leaving.equal_range(edges[at].to);
			for (auto it = range.first; it != range.second; ++it)
			{
				// [Doruk-Aksoy] The lowest one, as a multimap's order differs between standard libraries.
				if (!walked[it->second] && (!more || it->second < next))
				{
					next = it->second;
					more = true;
				}
			}
			at = next;
		}
	}
	return shape;
}

bool ComputeCrossesBox(const Segment &line, const Point &middle, double radius)
{
	const double left = middle.x - radius, right = middle.x + radius, bottom = middle.y - radius, top = middle.y + radius;
	if (std::max(line.a.x, line.b.x) <= left || std::min(line.a.x, line.b.x) >= right || std::max(line.a.y, line.b.y) <= bottom
		|| std::min(line.a.y, line.b.y) >= top)
		return false;
	int onLeft = 0, onRight = 0;
	for (const Point &corner : { Point{ left, bottom }, Point{ left, top }, Point{ right, bottom }, Point{ right, top } })
	{
		const double side = Cross(line, corner);
		onLeft += side > 0;
		onRight += side < 0;
	}
	return onLeft > 0 && onRight > 0;
}

bool ComputeRoomFits(double z, double height, double floor, double ceiling, const std::vector<Span> &solids)
{
	return z >= floor && z + height <= ceiling
		&& std::none_of(solids.begin(), solids.end(), [&](const Span &s) { return s.top > z && s.bottom < z + height; });
}

void ComputeSortFound(std::vector<Found> &found)
{
	std::sort(found.begin(), found.end(), [](const Found &a, const Found &b) {
		return a.distance < b.distance || (a.distance == b.distance && a.line < b.line);
	});
}

Point ComputePickedPoint(const Shape &shape, double u, double v)
{
	return Point{ shape.minX + (shape.maxX - shape.minX) * u, shape.minY + (shape.maxY - shape.minY) * v };
}

int32_t ComputeWholeToAcs(double value)
{
	return int32_t(std::min(std::max(std::floor(value + 0.5), double(INT32_MIN)), double(INT32_MAX)));
}

int32_t ComputeUnitsToAcs(double units)
{
	return ComputeWholeToAcs(units * 65536);
}

int32_t ComputeHeading(const Segment &line)
{
	const double turn = std::atan2(line.b.y - line.a.y, line.b.x - line.a.x) / kTurn;
	return ComputeUnitsToAcs(turn < 0 ? turn + 1 : turn) & 0xFFFF;
}

}} // namespace zx::levelgeometry
