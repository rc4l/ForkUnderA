// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: viewpoints_compute.cpp
//
// Description: The view points an eye sees from. See viewpoints_compute.h.
//
//-----------------------------------------------------------------------------

#include <math.h>

#include "features/net-snapshot/computation/viewpoints_compute.h"
#include "features/net-snapshot/computation/interest_compute.h"
#include "features/hwrender/computation/linemirror_compute.h"

using namespace zx::netsnapshot;
using namespace zx::portaltable;

// [Kaori-Chani] How many are kept waiting, past the cap since a wide portal's lines all show one.
#define SNAP_VIEW_WAITING	64

// [Kaori-Chani] A view point not made yet: the one it is seen from, and what shows it.
struct SnapViewNext
{
	double			key;
	unsigned int	from;
	unsigned int	index;
	BYTE			shownBy;		// VIEWPT_*
};
enum { VIEWPT_DOOR = 0, VIEWPT_STACK, VIEWPT_SKY };

static void viewpt_Turn(SnapView& v, DWORD angle)
{
	const double rad = (double)angle * (2.0 * 3.14159265358979323846 / 4294967296.0);
	v.angle = angle;
	v.cosA = cos(rad);
	v.sinA = sin(rad);
}

static void viewpt_Place(SnapView& v, double x, double y, double z)
{
	v.x = x;
	v.y = y;
	v.z = z;
	v.ux = (long long)floor(x);
	v.uy = (long long)floor(y);
}

SnapView zx::netsnapshot::ComputeEyeView(double x, double y, double z, DWORD angle)
{
	SnapView v;
	viewpt_Place(v, x, y, z);
	viewpt_Turn(v, angle);
	v.kind = SNAP_VIEW_EYE;
	v.level = 0;
	v.plane = -1;
	v.sky = -1;
	v.bClip = false;
	v.clip.x1 = v.clip.y1 = v.clip.x2 = v.clip.y2 = 0;
	v.nearest = 0;
	v.camCos = -1;
	v.key = 0;
	return v;
}

double zx::netsnapshot::ComputeSegmentDist(const PortalLineEnds& line, double x, double y)
{
	const double dx = line.x2 - line.x1, dy = line.y2 - line.y1;
	const double len = dx * dx + dy * dy;
	double t = (len > 0) ? ((x - line.x1) * dx + (y - line.y1) * dy) / len : 0;
	t = (t < 0) ? 0 : (t > 1) ? 1 : t;
	const double ox = x - (line.x1 + t * dx), oy = y - (line.y1 + t * dy);
	return sqrt(ox * ox + oy * oy);
}

double zx::netsnapshot::ComputeBoxDist(const SnapViewBox& box, double x, double y)
{
	const double ox = (x < box.x1) ? box.x1 - x : (x > box.x2) ? x - box.x2 : 0;
	const double oy = (y < box.y1) ? box.y1 - y : (y > box.y2) ? y - box.y2 : 0;
	return sqrt(ox * ox + oy * oy);
}

bool zx::netsnapshot::ComputeViewShows(const SnapView& view, double x, double y)
{
	if (view.kind == SNAP_VIEW_CAMERA)
	{
		const double dx = x - view.x, dy = y - view.y;
		return (dx * view.cosA + dy * view.sinA) >= (view.camCos * sqrt(dx * dx + dy * dy));
	}
	return (view.bClip == false) || ComputeInFrontOfLine(view.clip, x, y);
}

// [Kaori-Chani] Whether a view point can show any of a box: one corner in front of its line.
static bool viewpt_ShowsBox(const SnapView& v, const SnapViewBox& b)
{
	return ComputeViewShows(v, b.x1, b.y1) || ComputeViewShows(v, b.x2, b.y1)
		|| ComputeViewShows(v, b.x1, b.y2) || ComputeViewShows(v, b.x2, b.y2);
}

// [Kaori-Chani] The nearest a view point shows of a stack's or a skybox's boxes; with none it is
// past any reach.
static double viewpt_BoxesDist(const SnapView& v, const SnapViewBox* boxes, unsigned int count)
{
	double best = 1e30;
	for (unsigned int i = 0; (i < count) && (best > 0); ++i)
	{
		if (viewpt_ShowsBox(v, boxes[i]) == false)
			continue;
		const double d = ComputeBoxDist(boxes[i], v.x, v.y);
		best = (d < best) ? d : best;
	}
	return best;
}

// [Kaori-Chani] Keeps the nearest `room` of what is still to follow, in order.
static void viewpt_Note(SnapViewNext* next, unsigned int& count, unsigned int room,
	const SnapViewNext& n)
{
	if (count >= room)
	{
		if (n.key >= next[room - 1].key)
			return;
		count = room - 1;
	}
	unsigned int at = count++;
	for (; (at > 0) && (next[at - 1].key > n.key); --at)
		next[at] = next[at - 1];
	next[at] = n;
}

// [Kaori-Chani] What a view point shows in its turn: portals and mirrors, but none in a stack and
// only mirrors in a skybox, and stacks, in one those on its own plane alone, as the renderer walks.
static void viewpt_Follow(const SnapView* views, unsigned int from, const SnapViewMap& map,
	const SnapViewLimits& limits, SnapViewNext* next, unsigned int& count)
{
	const SnapView& v = views[from];
	SnapViewNext n;
	n.from = from;
	n.shownBy = VIEWPT_DOOR;
	const bool bPortals = (v.kind != SNAP_VIEW_STACK) && (v.sky < 0)
		&& (v.level < limits.portalDepth);
	const bool bMirrors = (v.kind != SNAP_VIEW_STACK) && (v.level < limits.mirrorDepth);
	for (unsigned int i = 0; (bPortals || bMirrors) && (i < map.doorCount); ++i)
	{
		const SnapViewDoor& d = map.doors[i];
		if (((d.bMirror ? bMirrors : bPortals) == false)
			|| (ComputeInFrontOfLine(d.line, v.x, v.y) == false)
			|| ((ComputeViewShows(v, d.line.x1, d.line.y1) == false)
				&& (ComputeViewShows(v, d.line.x2, d.line.y2) == false)))
			continue;
		const double dist = ComputeSegmentDist(d.line, v.x, v.y);
		n.key = (dist > v.key) ? dist : v.key;
		n.index = i;
		if (n.key <= limits.reach)
			viewpt_Note(next, count, SNAP_VIEW_WAITING, n);
	}

	const bool bStacks = (v.level < limits.stackDepth);
	n.shownBy = VIEWPT_STACK;
	for (unsigned int i = 0; bStacks && (i < map.stackCount); ++i)
	{
		const SnapViewStack& s = map.stacks[i];
		// [Kaori-Chani] A slot for both planes (2) is seen on through either.
		if ((v.kind == SNAP_VIEW_STACK) && (v.plane != s.plane) && (v.plane != 2) && (s.plane != 2))
			continue;
		const double dist = viewpt_BoxesDist(v, s.boxes, s.count);
		n.key = (dist > v.key) ? dist : v.key;
		n.index = i;
		if (n.key <= limits.reach)
			viewpt_Note(next, count, SNAP_VIEW_WAITING, n);
	}
}

// [Kaori-Chani] The skyboxes a portal's or a mirror's view shows, but the one it is in, turned with
// it and not with the eye.
static void viewpt_FollowSkies(const SnapView* views, unsigned int from, const SnapViewMap& map,
	SnapViewNext* next, unsigned int& count)
{
	const SnapView& v = views[from];
	if ((v.kind != SNAP_VIEW_PORTAL) && (v.kind != SNAP_VIEW_MIRROR))
		return;
	for (unsigned int i = 0; i < map.skyCount; ++i)
	{
		const SnapViewNext n = { v.key, from, i, VIEWPT_SKY };
		if ((int)i != v.sky)
			viewpt_Note(next, count, SNAP_VIEW_WAITING, n);
	}
}

// [Kaori-Chani] A skybox as `from` sees it: its viewpoint's place, turned with that view.
static SnapView viewpt_Sky(const SnapView& from, const SnapViewMap& map, const SnapViewNext& n)
{
	const SnapViewSky& s = map.skies[n.index];
	SnapView v = ComputeEyeView(s.x, s.y, s.z, from.angle + s.angle);
	v.kind = SNAP_VIEW_SKY;
	v.level = from.level + 1;
	v.sky = (int)n.index;
	v.nearest = SNAP_VIEW_SKYNEAR;
	v.key = n.key;
	return v;
}

static SnapView viewpt_Make(const SnapView& from, const SnapViewMap& map, const SnapViewNext& n)
{
	if (n.shownBy == VIEWPT_SKY)
		return viewpt_Sky(from, map, n);

	SnapView v = from;
	v.key = n.key;
	++v.level;
	if (n.shownBy == VIEWPT_STACK)
	{
		const SnapViewStack& s = map.stacks[n.index];
		viewpt_Place(v, from.x + s.dx, from.y + s.dy, from.z);
		// [Kaori-Chani] The line it was seen through moves with it.
		v.clip.x1 += s.dx;
		v.clip.x2 += s.dx;
		v.clip.y1 += s.dy;
		v.clip.y2 += s.dy;
		v.kind = SNAP_VIEW_STACK;
		v.plane = (SBYTE)s.plane;
		return v;
	}

	const SnapViewDoor& d = map.doors[n.index];
	v.bClip = true;
	if (d.bMirror == false)
	{
		const PortalPose eye = { from.x, from.y, from.z, (uint32_t)from.angle };
		const PortalPose to = ComputePortalEye(d.move, eye);
		viewpt_Place(v, to.x, to.y, to.z);
		viewpt_Turn(v, to.angle);
		v.kind = SNAP_VIEW_PORTAL;
		v.clip = d.to;
		return v;
	}
	const double dx = d.line.x2 - d.line.x1, dy = d.line.y2 - d.line.y1;
	const double len = sqrt(dx * dx + dy * dy);
	const double nx = dy / len, ny = -dx / len;
	float rx = 0, ry = 0;
	unsigned int angle = 0;
	// [Kaori-Chani] From the line's own start, so a far mirror keeps its place in a float.
	zx::hwrender::ComputeMirrorEye((float)nx, (float)ny, 0.f, (float)(from.x - d.line.x1),
		(float)(from.y - d.line.y1), from.angle, rx, ry, angle);
	viewpt_Place(v, d.line.x1 + rx, d.line.y1 + ry, from.z);
	viewpt_Turn(v, angle);
	v.kind = SNAP_VIEW_MIRROR;
	v.clip = d.line;
	return v;
}

// [Kaori-Chani] Whether two show the same: one place and facing, behind one straight line, as a
// wide portal or mirror made of several lines gives.
static bool viewpt_Same(const SnapView& a, const SnapView& b)
{
	const int turn = (int)(a.angle - b.angle);
	if ((fabs(a.x - b.x) > 0.125) || (fabs(a.y - b.y) > 0.125) || (fabs(a.z - b.z) > 0.125)
		|| (turn > (1 << 20)) || (turn < -(1 << 20)) || (a.bClip != b.bClip))
		return false;
	if (a.bClip == false)
		return true;
	const double dx = b.clip.x2 - b.clip.x1, dy = b.clip.y2 - b.clip.y1;
	const double len = sqrt(dx * dx + dy * dy);
	const double off1 = ((a.clip.x1 - b.clip.x1) * dy - (a.clip.y1 - b.clip.y1) * dx) / len;
	const double off2 = ((a.clip.x2 - b.clip.x1) * dy - (a.clip.y2 - b.clip.y1) * dx) / len;
	return (fabs(off1) < 1) && (fabs(off2) < 1)
		&& (((a.clip.x2 - a.clip.x1) * dx + (a.clip.y2 - a.clip.y1) * dy) > 0);
}

// [Kaori-Chani] The skyboxes join from the eye alone: all when they fit, as one is seen from any
// distance, and past the cap in order with the rest by the nearest sector showing each.
static unsigned int viewpt_AddSkies(const SnapView& eye, const SnapViewMap& map, unsigned int cap,
	SnapView* out, unsigned int count)
{
	SnapViewNext next[SNAP_VIEWS_MAX];
	unsigned int skies = 0;
	const bool bFit = (count + map.skyCount) <= cap;
	for (unsigned int i = 0; i < map.skyCount; ++i)
	{
		const SnapViewSky& s = map.skies[i];
		SnapViewNext n;
		n.key = bFit ? 0 : viewpt_BoxesDist(eye, s.boxes, s.count);
		n.from = 0;
		n.index = i;
		n.shownBy = VIEWPT_SKY;
		viewpt_Note(next, skies, cap - 1, n);
	}
	// [Kaori-Chani] The farthest goes first, a view point's own followers being farther than it.
	while ((count + skies) > cap)
	{
		if ((count > 1) && ((skies == 0) || (out[count - 1].key > next[skies - 1].key)))
			--count;
		else
			--skies;
	}
	for (unsigned int k = 0; k < skies; ++k)
		out[count++] = viewpt_Sky(eye, map, next[k]);
	return count;
}

// [Kaori-Chani] And the cameras in what the rest leave, whether or not a screen of one is in view.
static unsigned int viewpt_AddCameras(const SnapViewMap& map, unsigned int cap, SnapView* out,
	unsigned int count)
{
	for (unsigned int i = 0; (i < map.cameraCount) && (count < cap); ++i)
	{
		const SnapViewCamera& c = map.cameras[i];
		SnapView v = ComputeEyeView(c.x, c.y, c.z, c.angle);
		const double half = c.fov * 0.5 + SNAP_VIEW_CAMERAMARGIN;
		v.kind = SNAP_VIEW_CAMERA;
		v.camCos = cos(((half < 180) ? half : 180) * (3.14159265358979323846 / 180.0));
		out[count++] = v;
	}
	return count;
}

// [Kaori-Chani] Makes what waits, nearest first, and what each shows in its turn, up to the cap;
// `bSkies` follows skyboxes too.
static unsigned int viewpt_Grow(const SnapViewMap& map, const SnapViewLimits& limits, bool bSkies,
	unsigned int cap, SnapViewNext* next, unsigned int waiting, SnapView* out, unsigned int count)
{
	while ((waiting > 0) && (count < cap))
	{
		const SnapView v = viewpt_Make(out[next[0].from], map, next[0]);
		--waiting;
		for (unsigned int k = 0; k < waiting; ++k)
			next[k] = next[k + 1];
		bool bKnown = false;
		for (unsigned int k = 0; (k < count) && (bKnown == false); ++k)
			bKnown = viewpt_Same(v, out[k]);
		if (bKnown)
			continue;
		out[count++] = v;
		viewpt_Follow(out, count - 1, map, limits, next, waiting);
		if (bSkies)
			viewpt_FollowSkies(out, count - 1, map, next, waiting);
	}
	return count;
}

// [Kaori-Chani] Last, in the room all else leaves: the skyboxes the portals and mirrors show, and
// the mirrors and stacks standing in the skyboxes.
static unsigned int viewpt_AddThroughSkies(const SnapViewMap& map, const SnapViewLimits& limits,
	unsigned int cap, SnapView* out, unsigned int count)
{
	if (((map.doorCount | map.stackCount) == 0) || (map.skyCount == 0) || (count >= cap))
		return count;
	SnapViewNext next[SNAP_VIEW_WAITING];
	unsigned int waiting = 0;
	for (unsigned int i = 1; i < count; ++i)
	{
		viewpt_FollowSkies(out, i, map, next, waiting);
		if (out[i].kind == SNAP_VIEW_SKY)
			viewpt_Follow(out, i, map, limits, next, waiting);
	}
	return viewpt_Grow(map, limits, true, cap, next, waiting, out, count);
}

unsigned int zx::netsnapshot::ComputeViews(const SnapView& eye, const SnapViewMap& map,
	const SnapViewLimits& limits, SnapView* out)
{
	out[0] = eye;
	const unsigned int cap = (limits.cap < SNAP_VIEWS_MAX) ? limits.cap : SNAP_VIEWS_MAX;
	if ((cap <= 1) || ((map.doorCount | map.stackCount | map.skyCount | map.cameraCount) == 0))
		return 1;

	SnapViewNext next[SNAP_VIEW_WAITING];
	unsigned int waiting = 0;
	viewpt_Follow(out, 0, map, limits, next, waiting);
	unsigned int count = viewpt_Grow(map, limits, false, cap, next, waiting, out, 1);
	if (map.skyCount > 0)
		count = viewpt_AddSkies(eye, map, cap, out, count);
	count = viewpt_AddCameras(map, cap, out, count);
	return viewpt_AddThroughSkies(map, limits, cap, out, count);
}

// [Kaori-Chani] A place's square distance from one view point, no less than its nearest.
static long long viewpt_DistSq(const SnapView& v, long long x, long long y)
{
	const long long dx = x - v.ux, dy = y - v.uy;
	const long long sq = dx * dx + dy * dy, least = (long long)(v.nearest * v.nearest);
	return (sq < least) ? least : sq;
}

unsigned int zx::netsnapshot::ComputeNearestView(const SnapView* views, unsigned int count,
	long long x, long long y, long long& distSq)
{
	unsigned int best = 0;
	distSq = viewpt_DistSq(views[0], x, y);
	for (unsigned int i = 1; i < count; ++i)
	{
		const long long sq = viewpt_DistSq(views[i], x, y);
		if ((sq >= distSq) || (ComputeViewShows(views[i], (double)x, (double)y) == false))
			continue;
		best = i;
		distSq = sq;
	}
	return best;
}

double zx::netsnapshot::ComputeNearestViewDist(const SnapView* views, unsigned int count, double x,
	double y, double z)
{
	double best = 0;
	for (unsigned int i = 0; i < count; ++i)
	{
		const SnapView& v = views[i];
		const double dx = x - v.x, dy = y - v.y, dz = z - v.z;
		double dist = sqrt(dx * dx + dy * dy + dz * dz);
		dist = (dist < v.nearest) ? v.nearest : dist;
		if ((i == 0) || ((dist < best) && ComputeViewShows(v, x, y)))
			best = dist;
	}
	return best;
}

unsigned int zx::netsnapshot::ComputeBestView(const SnapView* views, unsigned int count,
	long long x, long long y, int cullDist, double cullHalfCos)
{
	unsigned int best = 0;
	unsigned int bestRank = 0;
	long long bestSq = 0;
	const long long cullSq = (long long)cullDist * (long long)cullDist;
	for (unsigned int i = 0; i < count; ++i)
	{
		const SnapView& v = views[i];
		if ((i > 0) && (ComputeViewShows(v, (double)x, (double)y) == false))
			continue;
		const long long sq = viewpt_DistSq(v, x, y);
		const double dot = (double)(x - v.ux) * v.cosA + (double)(y - v.uy) * v.sinA;
		// [Kaori-Chani] ComputeTier's own order: out of view, then past the cull, then the ring.
		unsigned int rank = ComputeDistRing(sq) + ((dot < 0.0) ? 2 : 0);
		if (ComputeOutOfView(sq, dot, cullHalfCos))
			rank += 200;
		else if (sq > cullSq)
			rank += 100;
		if ((i == 0) || (rank < bestRank) || ((rank == bestRank) && (sq < bestSq)))
		{
			best = i;
			bestRank = rank;
			bestSq = sq;
		}
	}
	return best;
}
