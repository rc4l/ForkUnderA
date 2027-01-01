// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: viewpoints_compute.h
//
// Description: The view points an eye sees from: itself, the far side of each line portal, wall
// mirrors, sector stacks and skybox rooms, nearest first up to a cap, and which of them suits an
// actor or event best. Pure: viewpoints.cpp reads the map, for the server and the client alike.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_VIEWPOINTS_COMPUTE_H__
#define __SNAP_VIEWPOINTS_COMPUTE_H__

#include "basictypes.h"
#include "features/portals/computation/portaleye_compute.h"

// [Kaori-Chani] Degrees past each edge of a camera's view that still count as in it.
#define SNAP_VIEW_CAMERAMARGIN	20

// [Kaori-Chani] The most view points a list holds, the eye among them, whatever the setting says.
#define SNAP_VIEWS_MAX		32
// [Kaori-Chani] How deep the server follows portals and mirrors, counted together, as UZDoom does.
#define SNAP_VIEW_DEPTH		4
// [Kaori-Chani] And stacks, as deep as the renderer draws them (kStackNestLevels).
#define SNAP_VIEW_STACKS	4
// [Kaori-Chani] The nearest a skybox's room counts, the second distance band, so it never outranks
// what stands beside the player.
#define SNAP_VIEW_SKYNEAR	512

namespace zx { namespace netsnapshot {

enum SnapViewKind
{
	SNAP_VIEW_EYE = 0,
	SNAP_VIEW_PORTAL,
	SNAP_VIEW_MIRROR,
	SNAP_VIEW_STACK,
	SNAP_VIEW_SKY,
	SNAP_VIEW_CAMERA,
};

// [Kaori-Chani] One place seen from, in map units, where only what is in front of `clip` counts.
struct SnapView
{
	double		x, y, z;
	DWORD		angle;
	double		cosA, sinA;		// its facing
	long long	ux, uy;			// its place in whole units, as records hold theirs
	BYTE		kind;			// SNAP_VIEW_*
	BYTE		level;			// how many portals, mirrors, stacks or skyboxes deep
	SBYTE		plane;			// a stack's plane
	int			sky;			// the skybox it is in, by its place in the map's list, or -1
	bool		bClip;
	zx::portaltable::PortalLineEnds clip;
	double		nearest;		// what it sees counts as no nearer than this
	double		camCos;			// a camera's half-view cosine, its margin in
	double		key;			// how far the eye is from what shows it, for the cap
};

// [Kaori-Chani] A line portal or a wall mirror as it stands, a mirror's `move` and `to` unread.
struct SnapViewDoor
{
	bool		bMirror;
	zx::portaltable::PortalLineEnds line, to;
	zx::portaltable::PortalMove move;
};

// [Kaori-Chani] The bounds of one sector or wall showing a skybox or stack.
struct SnapViewBox
{
	double		x1, y1, x2, y2;
};

// [Kaori-Chani] A stack: how far it moves the eye, and what shows it.
struct SnapViewStack
{
	double		dx, dy;
	int			plane;
	const SnapViewBox* boxes;
	unsigned int count;
};

// [Kaori-Chani] A skybox: its viewpoint's place and turn, and what shows it.
struct SnapViewSky
{
	double		x, y, z;
	DWORD		angle;
	const SnapViewBox* boxes;
	unsigned int count;
};

// [Kaori-Chani] A camera a texture shows, and its field of view in degrees.
struct SnapViewCamera
{
	double	x, y, z;
	DWORD	angle;
	int		fov;
};

// [Kaori-Chani] Everything on a map that shows somewhere else, as it stands.
struct SnapViewMap
{
	const SnapViewDoor*	doors;
	unsigned int		doorCount;
	const SnapViewStack* stacks;
	unsigned int		stackCount;
	const SnapViewSky*	skies;
	unsigned int		skyCount;
	const SnapViewCamera* cameras;
	unsigned int		cameraCount;
};

// [Kaori-Chani] How many view points one side gives an eye, and how far it follows them.
struct SnapViewLimits
{
	unsigned int cap;			// the most view points, the eye among them
	double		reach;			// what is only seen from farther than this adds none
	int			portalDepth, mirrorDepth, stackDepth;
};

// [Kaori-Chani] The eye as the first view point.
SnapView ComputeEyeView(double x, double y, double z, DWORD angle);

// [Kaori-Chani] The eye's view points into `out`, which holds SNAP_VIEWS_MAX, nearest first after
// the eye at 0, and in the room left the skyboxes its portals and mirrors show and the mirrors and
// stacks in skyboxes; returns how many.
unsigned int ComputeViews(const SnapView& eye, const SnapViewMap& map, const SnapViewLimits& limits,
	SnapView* out);

// [Kaori-Chani] How far a point is from a line's nearest part, and from a box, 0 inside it.
double ComputeSegmentDist(const zx::portaltable::PortalLineEnds& line, double x, double y);
double ComputeBoxDist(const SnapViewBox& box, double x, double y);

// [Kaori-Chani] Whether a view point can show a place at all: in front of what it looks through.
bool ComputeViewShows(const SnapView& view, double x, double y);

// [Kaori-Chani] The view point nearest a place and showing it, or the eye, and its square distance
// from there in whole units.
unsigned int ComputeNearestView(const SnapView* views, unsigned int count, long long x, long long y,
	long long& distSq);

// [Kaori-Chani] And its distance in three dimensions, for an effect.
double ComputeNearestViewDist(const SnapView* views, unsigned int count, double x, double y,
	double z);

// [Kaori-Chani] The view point that ranks a place highest: in the cone and the cull, then by its
// distance ring, two back when behind, then by distance; the eye on a tie.
unsigned int ComputeBestView(const SnapView* views, unsigned int count, long long x, long long y,
	int cullDist, double cullHalfCos);

}} // namespace zx::netsnapshot

#endif // __SNAP_VIEWPOINTS_COMPUTE_H__
