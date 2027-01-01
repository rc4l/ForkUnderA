// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: viewpoints.cpp
//
// Description: Where an eye sees from on this map. See viewpoints.h.
//
//-----------------------------------------------------------------------------

#include "features/net-snapshot/viewpoints.h"

#include "actor.h"
#include "doomstat.h"
#include "p_lnspec.h"
#include "r_defs.h"
#include "r_sky.h"
#include "r_state.h"
#include "r_utility.h"	// [Kaori-Chani] FCanvasTextureInfo
#include "tarray.h"
#include "features/portals/portals.h"
#include "g_shared/a_sharedglobal.h"

using namespace zx::netsnapshot;
using namespace zx::portaltable;

// [Kaori-Chani] A skybox's or stack's slot and its run of g_viewBoxes.
struct SnapViewSlot
{
	unsigned int	slot, first, count;
};

static TArray<int>				g_viewMirrors;
static TArray<SnapViewSlot>		g_viewSlots;
static TArray<SnapViewBox>		g_viewBoxes;
static bool						g_viewMapRead = false;
static unsigned int				g_viewPlanes = 0;	// the portal table's stamp it was read at

// [Kaori-Chani] And this tic's, as portals, viewpoints and the lines they are on all move.
static TArray<SnapViewDoor>		g_viewDoors;
static TArray<SnapViewStack>	g_viewStacks;
static TArray<SnapViewSky>		g_viewSkies;
static TArray<SnapViewCamera>	g_viewCameras;
static int						g_viewTic = -1;

void zx::netsnapshot::ViewMapChanged()
{
	g_viewMapRead = false;
	g_viewTic = -1;
	g_viewMirrors.Clear();
	g_viewSlots.Clear();
	g_viewBoxes.Clear();
	g_viewDoors.Clear();
	g_viewStacks.Clear();
	g_viewSkies.Clear();
	g_viewCameras.Clear();
}

static PortalLineEnds viewpt_Ends(const line_t& line)
{
	const PortalLineEnds e = { FIXED2DBL(line.v1->x), FIXED2DBL(line.v1->y), FIXED2DBL(line.v2->x),
		FIXED2DBL(line.v2->y) };
	return e;
}

static bool viewpt_HasLength(const line_t& line)
{
	return (line.dx != 0) || (line.dy != 0);
}

static void viewpt_Grow(SnapViewBox& box, const line_t& line)
{
	const PortalLineEnds e = viewpt_Ends(line);
	box.x1 = MIN(box.x1, MIN(e.x1, e.x2));
	box.y1 = MIN(box.y1, MIN(e.y1, e.y2));
	box.x2 = MAX(box.x2, MAX(e.x1, e.x2));
	box.y2 = MAX(box.y2, MAX(e.y1, e.y2));
}

// [Kaori-Chani] Whether a slot shows actors elsewhere: a skybox with its viewpoint, or a stack; a
// linked one isn't drawn yet, and an EE plane or horizon has none.
static bool viewpt_SlotShows(unsigned int slot)
{
	FSectorPortal& p = sectorPortals[slot];
	return (p.mType == kPortsSkyViewpoint) ? (p.mSkybox != NULL)
		: ((p.mType == kPortsStackedSectorThing) || (p.mType == kPortsPortal));
}

// [Kaori-Chani] The slot a plane shows, or -1: a skybox marked for the sky flat only on that alone.
static int viewpt_PlaneSlot(const sector_t& sec, int plane)
{
	const unsigned int slot = sec.Portals[plane];
	if ((slot >= sectorPortals.Size()) || (viewpt_SlotShows(slot) == false))
		return -1;
	const bool bSkyOnly = (sectorPortals[slot].mType == kPortsSkyViewpoint)
		&& ((sectorPortals[slot].mFlags & kPortsfSkyFlatOnly) != 0);
	return (bSkyOnly && (sec.GetTexture(plane) != skyflatnum)) ? -1 : (int)slot;
}

static int viewpt_WallSlot(const line_t& line)
{
	const unsigned int slot = line.portaltransferred;
	return ((slot < sectorPortals.Size()) && viewpt_SlotShows(slot)) ? (int)slot : -1;
}

// [Kaori-Chani] Runs `take(slot, box)` for each plane and wall showing a skybox or a stack.
template <class Take> static void viewpt_EachShown(Take take)
{
	for (int i = 0; i < numsectors; ++i)
	{
		const sector_t& sec = sectors[i];
		const int floorSlot = viewpt_PlaneSlot(sec, sector_t::floor);
		const int ceilSlot = viewpt_PlaneSlot(sec, sector_t::ceiling);
		if (((floorSlot < 0) && (ceilSlot < 0)) || (sec.linecount == 0))
			continue;
		SnapViewBox box = { 1e30, 1e30, -1e30, -1e30 };
		for (int k = 0; k < sec.linecount; ++k)
			viewpt_Grow(box, *sec.lines[k]);
		if (floorSlot >= 0)
			take((unsigned int)floorSlot, box);
		if ((ceilSlot >= 0) && (ceilSlot != floorSlot))
			take((unsigned int)ceilSlot, box);
	}
	for (int i = 0; i < numlines; ++i)
	{
		const int slot = viewpt_WallSlot(lines[i]);
		if (slot < 0)
			continue;
		SnapViewBox box = { 1e30, 1e30, -1e30, -1e30 };
		viewpt_Grow(box, lines[i]);
		take((unsigned int)slot, box);
	}
}

// [Kaori-Chani] The mirrors, once a map, as the renderer takes them, and what shows each slot,
// again whenever a plane's or wall's slot changes.
static void viewpt_ReadMap()
{
	const unsigned int planes = P_PortalPlanesStamp();
	if (g_viewMapRead && (g_viewPlanes == planes))
		return;
	if (g_viewMapRead == false)
	{
		for (int i = 0; i < numlines; ++i)
			if ((lines[i].special == Line_Mirror) && (lines[i].sidedef[1] == NULL)
				&& viewpt_HasLength(lines[i]))
				g_viewMirrors.Push(i);
	}
	g_viewMapRead = true;
	g_viewPlanes = planes;
	g_viewTic = -1;
	g_viewSlots.Clear();
	g_viewBoxes.Clear();

	TArray<unsigned int> counts;
	bool bAny = false;
	for (unsigned int i = 0; i < sectorPortals.Size(); ++i)
	{
		counts.Push(0);
		bAny = bAny || viewpt_SlotShows(i);
	}
	if (bAny == false)
		return;
	viewpt_EachShown([&](unsigned int slot, const SnapViewBox&) { ++counts[slot]; });
	TArray<int> at;
	unsigned int total = 0;
	for (unsigned int i = 0; i < counts.Size(); ++i)
	{
		// [Kaori-Chani] A skybox for the sky flat stays with nothing showing it, as a script can
		// open a ceiling to the sky and no slot changes.
		const bool bTake = (counts[i] > 0) || (viewpt_SlotShows(i)
			&& ((sectorPortals[i].mFlags & kPortsfSkyFlatOnly) != 0));
		at.Push(bTake ? (int)g_viewSlots.Size() : -1);
		if (bTake == false)
			continue;
		const SnapViewSlot s = { i, total, 0 };
		g_viewSlots.Push(s);
		total += counts[i];
	}
	g_viewBoxes.Resize(total);
	viewpt_EachShown([&](unsigned int slot, const SnapViewBox& box)
	{
		SnapViewSlot& s = g_viewSlots[at[slot]];
		g_viewBoxes[s.first + s.count++] = box;
	});
}

// [Kaori-Chani] This tic's portals and mirrors as they stand, asked of the table each time as one
// can move, open or lead elsewhere, then its stacks and skyboxes.
static void viewpt_ReadTic()
{
	if (g_viewTic == gametic)
		return;
	g_viewTic = gametic;
	g_viewDoors.Clear();
	g_viewStacks.Clear();
	g_viewSkies.Clear();
	g_viewCameras.Clear();
	for (FCanvasTextureInfo* p = FCanvasTextureInfo::GetList(); p != NULL; p = p->Next)
	{
		const AActor* const pCamera = p->Viewpoint;
		if (pCamera == NULL)
			continue;
		const SnapViewCamera camera = { FIXED2DBL(pCamera->x), FIXED2DBL(pCamera->y),
			FIXED2DBL(pCamera->z), pCamera->angle, p->FOV };
		g_viewCameras.Push(camera);
	}
	for (unsigned int i = 0; i < linePortals.Size(); ++i)
	{
		const FLinePortal& p = linePortals[i];
		if ((P_LinePortalShows(p) == false) || (viewpt_HasLength(*p.mOrigin) == false)
			|| (viewpt_HasLength(*p.mDestination) == false))
			continue;
		SnapViewDoor d;
		d.bMirror = false;
		d.line = viewpt_Ends(*p.mOrigin);
		d.to = viewpt_Ends(*p.mDestination);
		d.move = P_LinePortalMove(p);
		g_viewDoors.Push(d);
	}
	for (unsigned int i = 0; i < g_viewMirrors.Size(); ++i)
	{
		const line_t& line = lines[g_viewMirrors[i]];
		if (line.special != Line_Mirror)
			continue;
		SnapViewDoor d;
		d.bMirror = true;
		d.line = d.to = viewpt_Ends(line);
		d.move = ComputePortalMove(d.line, d.line, true, 0);
		g_viewDoors.Push(d);
	}
	for (unsigned int i = 0; i < g_viewSlots.Size(); ++i)
	{
		const SnapViewSlot& s = g_viewSlots[i];
		if (viewpt_SlotShows(s.slot) == false)
			continue;
		FSectorPortal& p = sectorPortals[s.slot];
		const SnapViewBox* const boxes = (s.count > 0) ? &g_viewBoxes[s.first] : NULL;
		if (p.mType != kPortsSkyViewpoint)
		{
			const SnapViewStack stack = { FIXED2DBL(p.mXDisplacement), FIXED2DBL(p.mYDisplacement),
				p.mPlane, boxes, s.count };
			g_viewStacks.Push(stack);
			continue;
		}
		const AActor* const box = p.mSkybox;
		const SnapViewSky sky = { FIXED2DBL(box->x), FIXED2DBL(box->y), FIXED2DBL(box->z),
			box->angle, boxes, s.count };
		g_viewSkies.Push(sky);
	}
}

void zx::netsnapshot::GatherViews(const AActor* pEye, const SnapViewLimits& limits,
	SnapViewSet& out)
{
	out.count = 0;
	out.view[0] = ComputeEyeView(0, 0, 0, 0);
	if (pEye == NULL)
		return;
	GatherViews(ComputeEyeView(FIXED2DBL(pEye->x), FIXED2DBL(pEye->y), FIXED2DBL(pEye->z),
		pEye->angle), limits, out);
}

void zx::netsnapshot::GatherViews(const SnapView& eye, const SnapViewLimits& limits,
	SnapViewSet& out)
{
	out.view[0] = eye;
	out.count = 1;
	if (limits.cap <= 1)
		return;
	viewpt_ReadMap();
	if (((linePortals.Size() | g_viewMirrors.Size() | g_viewSlots.Size()) == 0)
		&& (FCanvasTextureInfo::GetList() == NULL))
		return;
	viewpt_ReadTic();
	const SnapViewMap map = {
		(g_viewDoors.Size() > 0) ? &g_viewDoors[0] : NULL, g_viewDoors.Size(),
		(g_viewStacks.Size() > 0) ? &g_viewStacks[0] : NULL, g_viewStacks.Size(),
		(g_viewSkies.Size() > 0) ? &g_viewSkies[0] : NULL, g_viewSkies.Size(),
		(g_viewCameras.Size() > 0) ? &g_viewCameras[0] : NULL, g_viewCameras.Size() };
	out.count = ComputeViews(eye, map, limits, out.view);
}
