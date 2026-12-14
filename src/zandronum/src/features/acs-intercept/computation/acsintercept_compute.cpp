// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/acs-intercept/computation/acsintercept_compute.h"

#include <climits>
#include <cmath>
#include <cstdint>

namespace zx { namespace acsintercept {

namespace {

const double kPi = 3.14159265358979323846;

double Dot(const Vec3 &a, const Vec3 &b)
{
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

// [Doruk-Aksoy] The time whose needed speed |d/t + v| is least: 1/t = -(d.v)/(d.d) when the target closes in, else the cap.
double ClosestTime(const Vec3 &d, const Vec3 &v)
{
	const double u = -Dot(d, v) / Dot(d, d);
	if (u <= 1.0 / kMaxClosestTime) return kMaxClosestTime;
	return 1.0 / u;
}

} // namespace

ShotArgs ComputeInterceptArgs(const int *args, int argCount, bool spawn)
{
	// [Doruk-Aksoy] fua_SpawnIntercept's type sits before the speed, so everything after moves one along.
	const int b = spawn ? 4 : 3;
	struct Reader
	{
		const int *args;
		int count;
		int operator()(int i) const { return i < count ? args[i] : 0; }
	} at = { args, argCount };
	ShotArgs a;
	a.speed = at(b - 1);
	a.flags = at(b);
	a.side = at(b + 1);
	a.forward = at(b + 2);
	a.up = at(b + 3);
	a.angoff = spawn ? at(8) : 0;
	a.spawnSide = spawn ? at(9) : 0;
	a.spawnForward = spawn ? at(10) : 0;
	a.spawnUp = spawn ? at(11) : 0;
	a.time = spawn ? at(12) : 0;
	a.newtid = spawn ? at(13) : 0;
	const int zaimAt = spawn ? 14 : 7;
	a.hasZaim = argCount > zaimAt;
	a.zaim = at(zaimAt);
	return a;
}

Vec3 ComputeInterceptOffset(const Vec3 &base, double angle, const Vec3 &offset)
{
	const double a = angle * 2.0 * kPi;
	const double c = std::cos(a);
	const double s = std::sin(a);
	// [Doruk-Aksoy] Right is the angle less a quarter turn: (sin, -cos).
	Vec3 out = { base.x + offset.y * c + offset.x * s, base.y + offset.y * s - offset.x * c, base.z + offset.z };
	return out;
}

bool ComputeInterceptSolve(const Vec3 &d, const Vec3 &v, double speed, double &t)
{
	const double c = Dot(d, d);
	if (c == 0.0)
	{
		t = 0.0;
		return true;
	}
	// [Doruk-Aksoy] |d + v t| = speed t, as (v.v - speed^2) t^2 + 2 (d.v) t + d.d = 0.
	const double a = Dot(v, v) - speed * speed;
	const double b = 2.0 * Dot(d, v);
	double best = -1.0;
	if (a == 0.0)
	{
		if (b < 0.0) best = -c / b;
	}
	else
	{
		const double disc = b * b - 4.0 * a * c;
		if (disc >= 0.0)
		{
			// [Doruk-Aksoy] The stable pair of roots; q is never 0 here, since c > 0 and a != 0.
			const double q = -0.5 * (b + (b < 0.0 ? -std::sqrt(disc) : std::sqrt(disc)));
			const double r1 = q / a;
			const double r2 = c / q;
			if (r1 > 0.0) best = r1;
			if (r2 > 0.0 && (best < 0.0 || r2 < best)) best = r2;
		}
	}
	if (best > 0.0)
	{
		t = best;
		return true;
	}
	t = ClosestTime(d, v);
	return false;
}

InterceptOut ComputeIntercept(const InterceptIn &in)
{
	InterceptOut out;
	const Vec3 origin = ComputeInterceptOffset(in.shooter, in.angle, in.offset);
	const double aimZ = in.target.z + (in.hasZaim ? in.zaim : in.targetHeight / 2.0);
	const Vec3 d = { in.target.x - origin.x, in.target.y - origin.y, aimZ - origin.z };
	Vec3 v = in.targetVel;
	if (!in.targetNoGravity && !(in.flags & kTargetZVel)) v.z = 0.0;

	if (in.time > 0.0)
	{
		out.time = in.time;
		out.reached = true;
	}
	else
	{
		Vec3 solveD = d;
		if (in.flags & kFlatSolve) solveD.z = 0.0;
		out.reached = ComputeInterceptSolve(solveD, v, in.speed, out.time);
	}

	const double t = out.time;
	const Vec3 p = { d.x + v.x * t, d.y + v.y * t, d.z + v.z * t };
	out.leadAngle = (p.x == 0.0 && p.y == 0.0) ? in.angle : std::atan2(p.y, p.x) / (2.0 * kPi);
	const double lead = out.leadAngle * 2.0 * kPi;
	const double speed = in.speed > 0.0 ? in.speed : 0.0;

	if (in.flags & kFixedSpeed)
	{
		double vz = t > 0.0 ? p.z / t : 0.0;
		if (vz > speed) vz = speed;
		if (vz < -speed) vz = -speed;
		const double h = std::sqrt(speed * speed - vz * vz);
		out.vel.x = std::cos(lead) * h;
		out.vel.y = std::sin(lead) * h;
		out.vel.z = vz;
	}
	else if (t > 0.0)
	{
		out.vel.x = p.x / t;
		out.vel.y = p.y / t;
		out.vel.z = p.z / t;
	}
	else
	{
		// [Doruk-Aksoy] The target sits on the origin: straight along the lead angle.
		out.vel.x = std::cos(lead) * speed;
		out.vel.y = std::sin(lead) * speed;
		out.vel.z = 0.0;
	}

	out.angle = out.leadAngle + in.angoff;
	if (in.angoff != 0.0)
	{
		const double r = in.angoff * 2.0 * kPi;
		const double c = std::cos(r);
		const double s = std::sin(r);
		const double x = out.vel.x * c - out.vel.y * s;
		out.vel.y = out.vel.x * s + out.vel.y * c;
		out.vel.x = x;
	}

	out.spawn = ComputeInterceptOffset(origin, in.angle, in.spawnOffset);
	return out;
}

int64_t ComputeInterceptRaw(double units)
{
	const double kLimit = 4611686018427387904.0; // [Doruk-Aksoy] 2^62 raw, well inside a 48.16 value
	const double raw = units * 65536.0;
	if (std::isnan(raw)) return 0;
	if (raw >= kLimit) return INT64_C(4611686018427387904);
	if (raw <= -kLimit) return -INT64_C(4611686018427387904);
	return static_cast<int64_t>(std::llround(raw));
}

int ComputeInterceptTimeRaw(double tics)
{
	const double raw = tics * 65536.0;
	if (std::isnan(raw)) return 0;
	if (raw >= double(INT_MAX)) return INT_MAX;
	if (raw <= double(INT_MIN)) return INT_MIN;
	return static_cast<int>(std::lround(raw));
}

uint32_t ComputeInterceptAngle(double turns)
{
	if (!std::isfinite(turns)) return 0;
	const double frac = turns - std::floor(turns);
	return static_cast<uint32_t>(static_cast<uint64_t>(std::llround(frac * 4294967296.0)));
}

}} // namespace zx::acsintercept
