// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/level-edit/computation/wallpush_compute.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>

namespace zx { namespace leveledit {

namespace {

// [Doruk-Aksoy] A line by its start, unit direction and length; its right-hand normal is the front.
struct Course
{
	Point at, dir;
	double length;

	explicit Course(const Segment &s) : at(s.a), dir{ 0, 0 }, length(std::hypot(s.b.x - s.a.x, s.b.y - s.a.y))
	{
		if (length > 0)
			dir = Point{ (s.b.x - s.a.x) / length, (s.b.y - s.a.y) / length };
	}
	double Along(const Point &p) const { return (p.x - at.x) * dir.x + (p.y - at.y) * dir.y; }
	double Off(const Point &p) const { return (p.x - at.x) * dir.y - (p.y - at.y) * dir.x; }
};

// [Doruk-Aksoy] 1 for a wall's front and -1 for its back: where the body was, or where the wall is off to when it stood on it.
double SideBefore(const Point &at, const MovedWall &wall)
{
	const Course was(wall.was), now(wall.now);
	const double along = was.Along(at);
	if (along < 0 || along > was.length)
		return now.Off(at) < 0 ? -1 : 1;
	double off = was.Off(at);
	if (std::fabs(off) < kPushGap)
		off = was.Off(Point{ (wall.now.a.x + wall.now.b.x) / 2, (wall.now.a.y + wall.now.b.y) / 2 });
	return off < 0 ? -1 : 1;
}

bool PushOn(PushWorld &world, int body, const Point &to, std::vector<int> &row)
{
	if (int(row.size()) >= kPushRow || !world.Fits(body, to))
		return false;
	row.push_back(body);
	const Body from = world.At(body), mover = { to, from.radius };
	const Point way = { to.x - from.at.x, to.y - from.at.y };
	for (int other : world.InWay(body, to))
	{
		if (std::find(row.begin(), row.end(), other) != row.end() || !PushOn(world, other, ComputePushedOn(mover, world.At(other), way), row))
			return false;
	}
	row.pop_back();
	world.Put(body, to);
	return true;
}

} // namespace

Point ComputeWayOut(const Body &body, const MovedWall &wall)
{
	const Course now(wall.now);
	const double along = now.Along(body.at), half = body.radius * (std::fabs(now.dir.x) + std::fabs(now.dir.y));
	const double side = SideBefore(body.at, wall), off = now.Off(body.at) * side;
	if (now.length <= 0 || along + half <= 0 || along - half >= now.length || off >= half)
		return Point{ 0, 0 };
	const double push = (half + kPushGap - off) * side;
	return Point{ now.dir.y * push, -now.dir.x * push };
}

Point ComputeClearOf(const Body &body, const std::vector<MovedWall> &walls)
{
	Body b = body;
	for (int pass = 0; pass < 8; pass++)
	{
		Point farthest = { 0, 0 };
		for (const MovedWall &w : walls)
		{
			const Point way = ComputeWayOut(b, w);
			if (std::hypot(way.x, way.y) > std::hypot(farthest.x, farthest.y))
				farthest = way;
		}
		if (farthest.x == 0 && farthest.y == 0)
			break;
		b.at.x += farthest.x;
		b.at.y += farthest.y;
	}
	return b.at;
}

Point ComputePushedOn(const Body &mover, const Body &other, const Point &way)
{
	const double reach = mover.radius + other.radius + kPushGap;
	const Point apart = { other.at.x - mover.at.x, other.at.y - mover.at.y };
	const double length = std::hypot(way.x, way.y);
	if (length > 0 && (apart.x + way.x) * way.x + (apart.y + way.y) * way.y > 0)
	{
		const auto until = [reach](double from, double speed) {
			return speed == 0 ? std::numeric_limits<double>::infinity() : ((speed > 0 ? reach : -reach) - from) / speed;
		};
		const double far = std::min(until(apart.x, way.x / length), until(apart.y, way.y / length));
		return Point{ other.at.x + way.x / length * far, other.at.y + way.y / length * far };
	}
	if (std::fabs(apart.x) > std::fabs(apart.y))
		return Point{ mover.at.x + (apart.x < 0 ? -reach : reach), other.at.y };
	return Point{ other.at.x, mover.at.y + (apart.y < 0 ? -reach : reach) };
}

bool ComputePush(PushWorld &world, int body, const Point &to)
{
	std::vector<int> row;
	return PushOn(world, body, to, row);
}

}} // namespace zx::leveledit
