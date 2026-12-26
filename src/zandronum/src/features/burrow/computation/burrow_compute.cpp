// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

#include "features/burrow/computation/burrow_compute.h"

#include <algorithm>
#include <cmath>

namespace zx { namespace burrow {

namespace
{
// [MGOOOOOO] One 16.16 step, below which two heights or parameters count as the same.
const double kEps = 1.0 / 65536.0;
// [MGOOOOOO] Stands for "never" where a parameter or a time has no finite value.
const double kNever = 1e30;
// [MGOOOOOO] How far behind the impact the analysis starts, so a box already resting on the face it burrows meets that face at 0.
const double kBack = 1.0;
// [MGOOOOOO] How many points the search for room to come out tries before it gives up on a gap.
const int kFitSamples = 4096;
// [MGOOOOOO] How far along its path past the exit face the box comes to rest, so it never stands flush on the line, which the engine's position check counts as touching.
const double kExitSlack = 1.0;
// [MGOOOOOO] How many points along a run the search for where a struck missile explodes tries before narrowing down.
const int kStrikeSamples = 512;

// [MGOOOOOO] What a segment's starting boundary is: the start of the analysis, a line the path crosses, or a plane its column passes.
enum Cause { CAUSE_Start, CAUSE_Line, CAUSE_Plane };

// [MGOOOOOO] A plane the column passes at u: 0 the floor, 1 the ceiling, 2 + 2k slab k's bottom and 3 + 2k its top.
struct Event { double u; int plane; };

const Plane &PlaneOf(const Cell &c, int plane)
{
	if (plane == 0)
		return c.floor;
	if (plane == 1)
		return c.ceiling;
	const Slab &s = c.slabs[(plane - 2) / 2];
	return (plane % 2 == 0) ? s.bottom : s.top;
}

// [MGOOOOOO] The parameters strictly inside (lo, hi) where the box's bottom (off 0) or top (off its height) is level with p.
void AddPlaneRoots(const Flight &f, const Plane &p, double off, int plane, double lo, double hi, std::vector<Event> &out)
{
	double r[2];
	const int n = ComputeQuadraticRoots(-f.gravity / 2, f.vz + f.gravity / 2 - p.a * f.vx - p.b * f.vy,
		f.z + off - p.a * f.x - p.b * f.y - p.c, r);
	for (int i = 0; i < n; i++)
	{
		if (r[i] > lo && r[i] < hi)
			out.push_back({ r[i], plane });
	}
}

Face MakeFace(Cause cause, int plane, const Cell &c, Material before, Material after)
{
	Face face;
	if (cause == CAUSE_Line)
	{
		face.surface = (before == MAT_Slab || after == MAT_Slab) ? SURF_3DFloor : SURF_Wall;
		face.sealed = c.sealed || (after == MAT_Floor && c.skyFloor) || (after == MAT_Ceiling && c.skyCeiling);
		face.nx = c.nx;
		face.ny = c.ny;
	}
	else if (cause == CAUSE_Plane)
	{
		// [MGOOOOOO] The surface is the solid's, not the plane's, so two planes at one height still name the material entered or left.
		const Material solid = (after == MAT_Open) ? before : after;
		const Plane &p = PlaneOf(c, plane);
		const double len = std::sqrt(p.a * p.a + p.b * p.b + 1);
		face.surface = (solid == MAT_Floor) ? SURF_Floor : (solid == MAT_Ceiling) ? SURF_Ceiling : SURF_3DFloor;
		face.sealed = (solid == MAT_Floor && c.skyFloor) || (solid == MAT_Ceiling && c.skyCeiling);
		face.nx = -p.a / len;
		face.ny = -p.b / len;
		face.nz = 1 / len;
	}
	return face;
}

void Append(std::vector<Segment> &out, double u0, double u1, Material m, bool wholly, Cause cause, int plane, const Cell &c)
{
	if (!out.empty() && out.back().material == m && out.back().wholly == wholly)
	{
		out.back().u1 = u1;
		return;
	}
	Segment s;
	s.u0 = u0;
	s.u1 = u1;
	s.material = m;
	s.wholly = wholly;
	if (!out.empty())
		s.face = MakeFace(cause, plane, c, out.back().material, m);
	out.push_back(s);
}

// [MGOOOOOO] Whether a burrow-proof line or plane lies on the path after the analysis start and at or before limit.
bool SealedUpTo(const std::vector<Cell> &cells, const std::vector<Segment> &segs, double limit)
{
	for (size_t i = 1; i < cells.size(); i++)
	{
		if (cells[i].sealed && cells[i].u0 <= limit)
			return true;
	}
	for (size_t i = 1; i < segs.size(); i++)
	{
		if (segs[i].face.sealed && segs[i].u0 <= limit)
			return true;
	}
	return false;
}

// [MGOOOOOO] The first parameter in [lo, hi] at which the box fits the cells and has room by the map's word, stepping about a map unit of path at a time.
bool FindFit(const Flight &f, const std::vector<Cell> &cells, double lo, double hi, const std::function<bool(double)> &roomAt, double &out)
{
	double dx, dy, dz;
	ComputePathSlope(f, lo, dx, dy, dz);
	const double du = 1 / std::max(std::sqrt(dx * dx + dy * dy + dz * dz), 1.0);
	for (int k = 0; k < kFitSamples && lo + k * du <= hi; k++)
	{
		const double u = lo + k * du;
		if (ComputeBoxFits(f, cells[ComputeCellAt(cells, u)], u) && (!roomAt || roomAt(u)))
		{
			out = u;
			return true;
		}
	}
	return false;
}

// [MGOOOOOO] The integral of sqrt(h*h + w*w) dw, which the arc length of a parabola reduces to.
double ArcPrimitive(double h, double w)
{
	if (h == 0)
		return w * std::fabs(w) / 2;
	return (w * std::sqrt(h * h + w * w) + h * h * std::asinh(w / h)) / 2;
}

// [MGOOOOOO] Ends the plan as a dead end at the end of the solid it may cross from a, or refuses it when a burrow-proof face comes first.
Plan DeadEnd(Plan p, const Flight &f, const std::vector<Cell> &cells, const std::vector<Segment> &segs, double a, double uIn,
	double budget, double uMax)
{
	const double uEnd = std::min(ComputeParamAtLength(f, a, budget), uMax);
	if (SealedUpTo(cells, segs, uEnd))
	{
		p.outcome = OUT_Refused;
		return p;
	}
	p.outcome = OUT_DeadEnd;
	p.uIn = std::max(0.0, std::min(uIn, uEnd));
	p.uOutStart = p.uOut = p.uExit = uEnd;
	return p;
}
} // namespace

double ComputePlaneZ(const Plane &p, double x, double y)
{
	return p.a * x + p.b * y + p.c;
}

Plane ComputePlaneFromFixed(double a, double b, double ic, double d)
{
	const double k = 1.0 / 65536.0;
	Plane p;
	p.a = -(a * k) * (ic * k);
	p.b = -(b * k) * (ic * k);
	p.c = -(d * k) * (ic * k);
	return p;
}

void ComputeFlightPos(const Flight &f, double u, double &x, double &y, double &z)
{
	x = f.x + f.vx * u;
	y = f.y + f.vy * u;
	z = f.z + f.vz * u - f.gravity * u * (u - 1) / 2;
}

void ComputeFlightVel(const Flight &f, double u, double &vx, double &vy, double &vz)
{
	vx = f.vx;
	vy = f.vy;
	vz = f.vz - f.gravity * u;
}

void ComputePathSlope(const Flight &f, double u, double &dx, double &dy, double &dz)
{
	dx = f.vx;
	dy = f.vy;
	dz = f.vz + f.gravity / 2 - f.gravity * u;
}

double ComputeArcLength(const Flight &f, double u1, double u2)
{
	const double h = std::sqrt(f.vx * f.vx + f.vy * f.vy);
	if (f.gravity == 0)
		return std::sqrt(h * h + f.vz * f.vz) * (u2 - u1);
	const double p = f.vz + f.gravity / 2;
	return (ArcPrimitive(h, p - f.gravity * u1) - ArcPrimitive(h, p - f.gravity * u2)) / f.gravity;
}

double ComputeParamAtLength(const Flight &f, double from, double length)
{
	if (length <= 0)
		return from;
	if (f.gravity == 0)
	{
		const double s = std::sqrt(f.vx * f.vx + f.vy * f.vy + f.vz * f.vz);
		return s > 0 ? from + length / s : from;
	}
	double hi = 1;
	while (ComputeArcLength(f, from, from + hi) < length)
		hi *= 2;
	double lo = 0;
	for (int i = 0; i < 64; i++)
	{
		const double mid = (lo + hi) / 2;
		if (ComputeArcLength(f, from, from + mid) < length)
			lo = mid;
		else
			hi = mid;
	}
	return from + hi;
}

int ComputeQuadraticRoots(double a, double b, double c, double out[2])
{
	if (std::fabs(a) < 1e-12)
	{
		if (std::fabs(b) < 1e-12)
			return 0;
		out[0] = -c / b;
		return 1;
	}
	const double disc = b * b - 4 * a * c;
	if (disc < 0)
		return 0;
	const double sq = std::sqrt(disc);
	const double q = -0.5 * (b + (b >= 0 ? sq : -sq));
	out[0] = q / a;
	if (q == 0)
		return 1;
	out[1] = c / q;
	return 2;
}

Material ComputeMaterial(const Cell &c, double x, double y, double zb, double height)
{
	if (c.isVoid)
		return MAT_Void;
	if (zb < ComputePlaneZ(c.floor, x, y) - kEps)
		return MAT_Floor;
	if (zb + height > ComputePlaneZ(c.ceiling, x, y) + kEps)
		return MAT_Ceiling;
	for (const Slab &s : c.slabs)
	{
		if (zb < ComputePlaneZ(s.top, x, y) - kEps && zb + height > ComputePlaneZ(s.bottom, x, y) + kEps)
			return MAT_Slab;
	}
	return MAT_Open;
}

bool ComputeWhollyInside(const Cell &c, double x, double y, double zb, double height)
{
	if (c.isVoid)
		return true;
	if (zb + height <= ComputePlaneZ(c.floor, x, y) + kEps)
		return true;
	if (zb >= ComputePlaneZ(c.ceiling, x, y) - kEps)
		return true;
	for (const Slab &s : c.slabs)
	{
		if (zb >= ComputePlaneZ(s.bottom, x, y) - kEps && zb + height <= ComputePlaneZ(s.top, x, y) + kEps)
			return true;
	}
	return false;
}

std::vector<Segment> ComputeSegments(const Flight &f, const std::vector<Cell> &cells, double uMin, double uMax)
{
	std::vector<Segment> out;
	for (size_t i = 0; i < cells.size(); i++)
	{
		const Cell &c = cells[i];
		const bool crossed = i > 0 && c.u0 >= uMin;
		const double lo = crossed ? c.u0 : uMin;
		const double hi = (i + 1 < cells.size()) ? std::min(cells[i + 1].u0, uMax) : uMax;
		if (hi - lo <= kEps)
			continue;
		std::vector<Event> events;
		if (!c.isVoid)
		{
			for (int plane = 0; plane < 2 + 2 * (int)c.slabs.size(); plane++)
			{
				AddPlaneRoots(f, PlaneOf(c, plane), 0, plane, lo, hi, events);
				AddPlaneRoots(f, PlaneOf(c, plane), f.height, plane, lo, hi, events);
			}
			std::sort(events.begin(), events.end(), [](const Event &x, const Event &y) { return x.u < y.u; });
		}
		events.push_back({ hi, -1 });
		double prev = lo;
		Cause cause = crossed ? CAUSE_Line : CAUSE_Start;
		int plane = -1;
		for (const Event &e : events)
		{
			if (e.u - prev > kEps)
			{
				double x, y, z;
				ComputeFlightPos(f, (prev + e.u) / 2, x, y, z);
				const Material m = ComputeMaterial(c, x, y, z, f.height);
				Append(out, prev, e.u, m, m != MAT_Open && ComputeWhollyInside(c, x, y, z, f.height), cause, plane, c);
				prev = e.u;
			}
			cause = CAUSE_Plane;
			plane = e.plane;
		}
	}
	return out;
}

size_t ComputeCellAt(const std::vector<Cell> &cells, double u)
{
	size_t at = 0;
	for (size_t i = 1; i < cells.size(); i++)
	{
		if (cells[i].u0 <= u)
			at = i;
	}
	return at;
}

bool ComputeBoxFits(const Flight &f, const Cell &c, double u)
{
	if (c.isVoid)
		return false;
	double x, y, zb;
	ComputeFlightPos(f, u, x, y, zb);
	double floorTop = -kNever, ceilBottom = kNever;
	std::vector<double> slabTop(c.slabs.size(), -kNever), slabBottom(c.slabs.size(), kNever);
	for (int corner = 0; corner < 4; corner++)
	{
		const double cx = x + ((corner & 1) ? f.radius : -f.radius);
		const double cy = y + ((corner & 2) ? f.radius : -f.radius);
		floorTop = std::max(floorTop, ComputePlaneZ(c.floor, cx, cy));
		ceilBottom = std::min(ceilBottom, ComputePlaneZ(c.ceiling, cx, cy));
		for (size_t s = 0; s < c.slabs.size(); s++)
		{
			slabTop[s] = std::max(slabTop[s], ComputePlaneZ(c.slabs[s].top, cx, cy));
			slabBottom[s] = std::min(slabBottom[s], ComputePlaneZ(c.slabs[s].bottom, cx, cy));
		}
	}
	if (zb < floorTop - kEps || zb + f.height > ceilBottom + kEps)
		return false;
	for (size_t s = 0; s < c.slabs.size(); s++)
	{
		if (zb < slabTop[s] - kEps && zb + f.height > slabBottom[s] + kEps)
			return false;
	}
	return true;
}

double ComputeFaceClearance(const Flight &f, const Face &face)
{
	if (face.surface == SURF_None || face.nz != 0)
		return 0;
	const double across = std::fabs(f.vx * face.nx + f.vy * face.ny);
	if (across < 1e-9)
		return kNever;
	return f.radius * (std::fabs(face.nx) + std::fabs(face.ny)) / across;
}

double ComputeBudget(const Request &r)
{
	const double cap = (r.maxDistance > 0) ? std::min(r.maxDistance, (double)TRACE_CAP) : (double)TRACE_CAP;
	return std::max(cap - r.distanceUsed, 0.0);
}

double ComputeTraceReach(const Flight &f, const Request &r)
{
	const double from = r.alreadyInside ? r.startU : r.approach;
	double dx, dy, dz;
	ComputePathSlope(f, from, dx, dy, dz);
	const double margin = std::sqrt(dx * dx + dy * dy + dz * dz) + 2 * (f.radius + f.height) + 32;
	return ComputeParamAtLength(f, from, ComputeBudget(r) + margin);
}

Plan ComputeBurrowPath(const Flight &f, const std::vector<Cell> &cells, double uMax, const Request &r)
{
	Plan p;
	if (cells.empty() || uMax <= 0)
		return p;
	const std::vector<Segment> segs = ComputeSegments(f, cells, r.alreadyInside ? r.startU : -kBack, uMax);
	if (segs.empty())
		return p;
	const double budget = ComputeBudget(r);
	size_t j = 0;
	double a = r.alreadyInside ? r.startU : 0, entryClear = 0;
	if (!r.alreadyInside)
	{
		if (segs[0].material != MAT_Open)
		{
			p.outcome = OUT_Refused;
			return p;
		}
		if (segs.size() == 1)
			return p;
		j = 1;
		const Face &entry = segs[1].face;
		a = segs[1].u0;
		entryClear = ComputeFaceClearance(f, entry);
		p.entrySurface = entry.surface;
		p.uEntry = a;
		double dx, dy, dz;
		ComputePathSlope(f, a, dx, dy, dz);
		p.entrySide = ComputeFaceSide(entry, dz, false);
		if (a - entryClear > r.approach)
			return p;
		if (entry.sealed || !(r.surfaces & entry.surface))
		{
			p.outcome = OUT_Refused;
			return p;
		}
	}
	double firstWholly = kNever, lastWhollyEnd = kNever;
	for (;;)
	{
		while (j < segs.size() && segs[j].material != MAT_Open)
		{
			if (segs[j].wholly)
			{
				firstWholly = std::min(firstWholly, segs[j].u0);
				lastWhollyEnd = segs[j].u1;
			}
			j++;
		}
		const double uIn = r.alreadyInside ? r.startU : (firstWholly < kNever ? std::max(firstWholly, a + entryClear) : kNever);
		if (j == segs.size())
			return DeadEnd(p, f, cells, segs, a, uIn, budget, uMax);
		const double b = segs[j].u0;
		if (ComputeArcLength(f, a, b) > budget)
			return DeadEnd(p, f, cells, segs, a, uIn, budget, uMax);
		const Face &exit = segs[j].face;
		double dx, dy, dz;
		ComputePathSlope(f, b, dx, dy, dz);
		p.exitSide = ComputeFaceSide(exit, dz, true);
		const double exitClear = ComputeFaceClearance(f, exit);
		const double hi = (j + 1 < segs.size()) ? segs[j].u1 - ComputeFaceClearance(f, segs[j + 1].face) : segs[j].u1;
		double fit = 0;
		if (FindFit(f, cells, ComputeParamAtLength(f, b + exitClear, kExitSlack), hi, r.roomAt, fit))
		{
			p.exitSurface = exit.surface;
			p.uExit = b;
			if ((exit.surface != SURF_None && !(r.surfaces & exit.surface)) || SealedUpTo(cells, segs, b))
			{
				p.outcome = OUT_Refused;
				return p;
			}
			double outStart = (lastWhollyEnd < kNever) ? std::min(lastWhollyEnd, b - exitClear) : (r.alreadyInside ? r.startU : kNever);
			double in = uIn;
			// [MGOOOOOO] Never wholly in (a step lower than the box), or a wall thinner than the box: in and out meet halfway.
			if (in == kNever || in > outStart)
			{
				const double mid = (in < kNever) ? (in + outStart) / 2 : (a + b) / 2;
				in = outStart = mid;
			}
			p.outcome = OUT_Tunnel;
			p.uOut = fit;
			p.uIn = std::max(0.0, std::min(in, fit));
			p.uOutStart = std::max(p.uIn, std::min(outStart, fit));
			return p;
		}
		j++;
	}
}

Timeline ComputeBurrowSchedule(const Plan &p, int enterTics, int exitTics)
{
	Timeline tl;
	tl.tIn = (enterTics > 0) ? enterTics : p.uIn;
	tl.tOutStart = tl.tIn + (p.uOutStart - p.uIn);
	tl.tOut = tl.tOutStart;
	if (p.outcome != OUT_DeadEnd)
		tl.tOut += (exitTics > 0) ? exitTics : (p.uOut - p.uOutStart);
	return tl;
}

double ComputeBurrowStep(const Plan &p, const Timeline &tl, double t)
{
	if (t <= 0)
		return 0;
	if (t < tl.tIn)
		return p.uIn * t / tl.tIn;
	if (t < tl.tOutStart)
		return p.uIn + (t - tl.tIn);
	if (t < tl.tOut)
		return p.uOutStart + (p.uOut - p.uOutStart) * (t - tl.tOutStart) / (tl.tOut - tl.tOutStart);
	return p.uOut;
}

Phase ComputeBurrowPhase(const Timeline &tl, double t)
{
	if (t < tl.tIn)
		return PHASE_Entering;
	if (t < tl.tOutStart)
		return PHASE_Inside;
	if (t < tl.tOut)
		return PHASE_Emerging;
	return PHASE_None;
}

double ComputeBurrowDepth(const Flight &f, const Plan &p, Phase phase, double u)
{
	if (phase == PHASE_Entering || phase == PHASE_Inside)
		return ComputeArcLength(f, p.uEntry, u);
	if (phase == PHASE_Emerging)
		return ComputeArcLength(f, u, p.uExit);
	return 0;
}

bool ComputeBurrowChecksThings(Phase phase, bool authority, bool rips)
{
	return phase != PHASE_None && (authority || rips);
}

bool ComputeRunsPass(bool moverBurrows, bool thingBurrows)
{
	return moverBurrows && thingBurrows;
}

Entry ComputeEntry(Outcome outcome, bool deadEnds, bool authority, bool bounces)
{
	if (outcome == OUT_Tunnel || (outcome == OUT_DeadEnd && deadEnds))
		return ENTRY_Burrow;
	return (authority || bounces) ? ENTRY_None : ENTRY_Hold;
}

bool ComputeStoppedAhead(const Flight &f, const std::vector<Cell> &cells, double uMax, const Request &r, bool deadEnds)
{
	const std::vector<Segment> segs = ComputeSegments(f, cells, -kBack, uMax);
	if (segs.empty() || segs[0].material != MAT_Open)
		return false;
	const Plan p = ComputeBurrowPath(f, cells, uMax, r);
	return p.outcome == OUT_Refused || (p.outcome == OUT_DeadEnd && !deadEnds);
}

bool ComputeEnclosed(const Cell &c, double x, double y, double zb, double height)
{
	if (c.isVoid)
		return true;
	const double lo = std::max(zb, ComputePlaneZ(c.floor, x, y));
	const double hi = std::min(zb + height, ComputePlaneZ(c.ceiling, x, y));
	std::vector<std::pair<double, double>> solid;
	for (const Slab &s : c.slabs)
		solid.push_back({ ComputePlaneZ(s.bottom, x, y), ComputePlaneZ(s.top, x, y) });
	std::sort(solid.begin(), solid.end());
	// [MGOOOOOO] Up from the lowest open height, each slab that starts at or below it covers it up to the slab's top; a slab starting higher leaves a gap.
	double covered = lo;
	for (const std::pair<double, double> &s : solid)
	{
		if (covered >= hi - kEps || s.first > covered + kEps)
			break;
		covered = std::max(covered, s.second);
	}
	return covered >= hi - kEps;
}

namespace
{
// [MGOOOOOO] The squared distance from the box's middle at u to the point (x, y, z).
double MiddleDistanceSq(const Flight &f, double u, double x, double y, double z)
{
	double px, py, pz;
	ComputeFlightPos(f, u, px, py, pz);
	pz += f.height / 2;
	return (px - x) * (px - x) + (py - y) * (py - y) + (pz - z) * (pz - z);
}

// [MGOOOOOO] Whether the box's column at u is enclosed in the cell its centre is in; with no cells, nothing is.
bool EnclosedAt(const Flight &f, const std::vector<Cell> &cells, double u)
{
	if (cells.empty())
		return false;
	double x, y, z;
	ComputeFlightPos(f, u, x, y, z);
	return ComputeEnclosed(cells[ComputeCellAt(cells, u)], x, y, z, f.height);
}

// [MGOOOOOO] The nearest point within one sample step either side of u, narrowed down as an arc's distance is no simple quadratic.
double NarrowNearest(const Flight &f, double lo, double hi, double u, double step, double x, double y, double z)
{
	double a = std::max(lo, u - step), b = std::min(hi, u + step);
	for (int i = 0; i < 64; i++)
	{
		const double m1 = a + (b - a) / 3, m2 = b - (b - a) / 3;
		if (MiddleDistanceSq(f, m1, x, y, z) < MiddleDistanceSq(f, m2, x, y, z))
			b = m2;
		else
			a = m1;
	}
	return (a + b) / 2;
}
} // namespace

double ComputeStrikeParam(const Flight &f, const Plan &p, const std::vector<Cell> &cells, double x, double y, double z)
{
	const double lo = 0, hi = p.uOut;
	if (hi <= lo)
		return lo;
	// [MGOOOOOO] Sampled along the run for the nearest stretch, the nearest open one first, then narrowed down within it.
	const double step = (hi - lo) / kStrikeSamples;
	double best = lo, bestD = kNever, open = lo, openD = kNever;
	for (int k = 0; k <= kStrikeSamples; k++)
	{
		const double u = lo + step * k;
		const double d = MiddleDistanceSq(f, u, x, y, z);
		if (d < bestD)
		{
			best = u;
			bestD = d;
		}
		if (d < openD && !EnclosedAt(f, cells, u))
		{
			open = u;
			openD = d;
		}
	}
	if (openD == kNever)
		return NarrowNearest(f, lo, hi, best, step, x, y, z);
	const double nearest = NarrowNearest(f, lo, hi, open, step, x, y, z);
	if (!EnclosedAt(f, cells, nearest))
		return nearest;
	// [MGOOOOOO] The nearest point is enclosed, so the nearest open one is the face between it and the open sample, then a hair into the open unless that is enclosed again.
	double a = open, b = nearest;
	for (int i = 0; i < 64; i++)
	{
		const double m = (a + b) / 2;
		if (EnclosedAt(f, cells, m))
			b = m;
		else
			a = m;
	}
	const double nudged = std::max(lo, std::min(hi, (a > b) ? a + kFaceNudge : a - kFaceNudge));
	return EnclosedAt(f, cells, nudged) ? a : nudged;
}

int ComputeFaceSide(const Face &face, double dz, bool leaving)
{
	if (face.nz == 0)
		return SIDE_Wall;
	return ((dz < 0) != leaving) ? SIDE_Floor : SIDE_Ceiling;
}

BurrowRun ComputeRunStart(const Flight &f, const Plan &p, int enterTics, int exitTics)
{
	BurrowRun run;
	run.flight = f;
	run.plan = p;
	run.timeline = ComputeBurrowSchedule(p, enterTics, exitTics);
	return run;
}

RunTic ComputeRunTic(const BurrowRun &run)
{
	RunTic rt;
	const double t = run.t;
	rt.u = ComputeBurrowStep(run.plan, run.timeline, t);
	rt.phase = ComputeBurrowPhase(run.timeline, t);
	rt.finished = t >= run.timeline.tOut;
	rt.emerging = run.plan.outcome == OUT_Tunnel && (rt.phase == PHASE_Emerging || rt.finished);
	rt.depth = ComputeBurrowDepth(run.flight, run.plan, rt.phase, rt.u);
	return rt;
}

bool ComputeBackToSpawn(int runFlags)
{
	return (runFlags & RUN_InBurrowState) && !(runFlags & RUN_InExitState);
}

bool ComputeBurrowSpent(int burrowCount, int burrowsDone)
{
	return burrowCount > 0 && burrowsDone >= burrowCount;
}

bool ComputeBounceGoesFirst(bool bounceBeforeBurrow, bool bouncesOffIt, int bounceCount)
{
	return bounceBeforeBurrow && bouncesOffIt && bounceCount != 1;
}

Flight ComputeProbeFlight(double x, double y, double z, double radius, double height, double angle, double pitch)
{
	const double turn = 2 * std::acos(-1.0), a = angle * turn, p = pitch * turn;
	Flight f;
	f.x = x;
	f.y = y;
	f.z = z;
	f.vx = std::cos(a) * std::cos(p);
	f.vy = std::sin(a) * std::cos(p);
	f.vz = -std::sin(p);
	f.radius = radius;
	f.height = height;
	return f;
}

Request ComputeProbeRequest(double distance, int surfaces)
{
	Request r;
	r.surfaces = surfaces & SURF_All;
	r.maxDistance = (distance > 0 && distance < TRACE_CAP) ? distance : (double)TRACE_CAP;
	r.approach = r.maxDistance;
	return r;
}

double ComputeProbeAnswer(const Flight &f, const Plan &p)
{
	switch (p.outcome)
	{
	case OUT_Tunnel:
		return ComputeArcLength(f, p.uEntry, p.uExit);
	case OUT_DeadEnd:
		return PROBE_DeadEnd;
	case OUT_Refused:
		return PROBE_Refused;
	default:
		return PROBE_NothingSolid;
	}
}

int ComputeToRaw16(double v)
{
	const double raw = std::round(v * 65536.0);
	return (int)std::max(-2147483648.0, std::min(raw, 2147483647.0));
}

namespace
{
double FromRaw16(int raw)
{
	return raw / 65536.0;
}
} // namespace

WireRun ComputeRunToWire(const BurrowRun &run)
{
	WireRun w;
	w.x = ComputeToRaw16(run.flight.x);
	w.y = ComputeToRaw16(run.flight.y);
	w.z = ComputeToRaw16(run.flight.z);
	w.vx = ComputeToRaw16(run.flight.vx);
	w.vy = ComputeToRaw16(run.flight.vy);
	w.vz = ComputeToRaw16(run.flight.vz);
	w.gravity = ComputeToRaw16(run.flight.gravity);
	w.outcome = run.plan.outcome;
	w.faces = (run.plan.entrySurface & SURF_All) | ((run.plan.exitSurface & SURF_All) << 4);
	w.sides = (run.plan.entrySide & 3) | ((run.plan.exitSide & 3) << 2);
	w.uEntry = ComputeToRaw16(run.plan.uEntry);
	w.uIn = ComputeToRaw16(run.plan.uIn);
	w.uOutStart = ComputeToRaw16(run.plan.uOutStart);
	w.uOut = ComputeToRaw16(run.plan.uOut);
	w.uExit = ComputeToRaw16(run.plan.uExit);
	w.tIn = ComputeToRaw16(run.timeline.tIn);
	w.tOutStart = ComputeToRaw16(run.timeline.tOutStart);
	w.tOut = ComputeToRaw16(run.timeline.tOut);
	w.t = ComputeToRaw16(run.t);
	w.flags = run.flags & 0xFF;
	return w;
}

BurrowRun ComputeRunFromWire(const WireRun &w, double radius, double height)
{
	BurrowRun run;
	run.flight.x = FromRaw16(w.x);
	run.flight.y = FromRaw16(w.y);
	run.flight.z = FromRaw16(w.z);
	run.flight.vx = FromRaw16(w.vx);
	run.flight.vy = FromRaw16(w.vy);
	run.flight.vz = FromRaw16(w.vz);
	run.flight.gravity = FromRaw16(w.gravity);
	run.flight.radius = radius;
	run.flight.height = height;
	run.plan.outcome = (Outcome)w.outcome;
	run.plan.entrySurface = w.faces & SURF_All;
	run.plan.exitSurface = (w.faces >> 4) & SURF_All;
	run.plan.entrySide = w.sides & 3;
	run.plan.exitSide = (w.sides >> 2) & 3;
	run.plan.uEntry = FromRaw16(w.uEntry);
	run.plan.uIn = FromRaw16(w.uIn);
	run.plan.uOutStart = FromRaw16(w.uOutStart);
	run.plan.uOut = FromRaw16(w.uOut);
	run.plan.uExit = FromRaw16(w.uExit);
	run.timeline.tIn = FromRaw16(w.tIn);
	run.timeline.tOutStart = FromRaw16(w.tOutStart);
	run.timeline.tOut = FromRaw16(w.tOut);
	run.t = FromRaw16(w.t);
	run.flags = w.flags;
	return run;
}

}} // namespace zx::burrow
