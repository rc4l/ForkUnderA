// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Adapted from uzdoom@082042818b (sector portals) and UZDoom's playsim/portal.cpp and maploader/specials.cpp (line portals), in fixed point.

#include "features/portals/portals.h"

#include <climits>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "a_sharedglobal.h"
#include "doomstat.h"
#include "farchive.h"
#include "p_lnspec.h"
#include "p_local.h"
#include "p_tags.h"
#include "r_defs.h"
#include "r_state.h"
#include "r_sky.h"
#include "r_utility.h"
#include "v_text.h"
#include "actor.h"
#include "features/net-session/netrole.h"
#include "features/portals/linkedgroups.h"
#include "features/portals/portalactors.h"
#include "features/portals/portalcross.h"
#include "features/portals/computation/portalcross_compute.h"

using namespace zx::portaltable;

TArray<FSectorPortal> sectorPortals;
TArray<FLinePortal> linePortals;
TArray<unsigned> interactivePortals;
unsigned portalPlanesStamp = 0;

// [Kaori-Chani] A wall showing `slot` from now on.
static void portals_SetWall(line_t &line, unsigned slot)
{
	line.portaltransferred = slot;
	line.NoteChanged();
	portalPlanesStamp++;
}

// [Doruk-Aksoy] Each line portal as map setup left it, for a map reset and a loaded game's types, kept apart from the table so a loaded game's table leaves them be.
struct LinePortalSetup
{
	line_t *destination;
	int flags;
	int type, defFlags;
};
static TArray<LinePortalSetup> g_linePortalSetup;

void FSectorPortal::Clear()
{
	mType = kPortsSkyViewpoint;
	mFlags = 0;
	mPlane = 0;
	mOrigin = NULL;
	mDestination = NULL;
	mXDisplacement = mYDisplacement = 0;
	mPlaneZ = 0;
	mSkybox = NULL;
}

void FLinePortal::Clear()
{
	mOrigin = mDestination = NULL;
	mXDisplacement = mYDisplacement = 0;
	mType = kPorttVisual;
	mFlags = mDefFlags = 0;
	mAlign = kPorgAbsolute;
	mAngleDiff = 0;
}

static unsigned portals_Add()
{
	const unsigned i = sectorPortals.Reserve(1);
	sectorPortals[i].Clear();
	return i;
}

void P_ClearPortals()
{
	sectorPortals.Clear();
	linePortals.Clear();
	interactivePortals.Clear();
	g_linePortalSetup.Clear();
	P_ClearPortalGroups();
	// [Doruk-Aksoy] Slot 0 holds the default skybox once one spawns; slot 1 never holds one.
	portals_Add();
	portals_Add();
	sectorPortals[kDefaultSkyboxSlot].mFlags = sectorPortals[kPlainSkySlot].mFlags = kPortsfSkyFlatOnly;
}

unsigned P_GetSkyboxPortal(ASkyViewpoint *box)
{
	if (box == NULL) return kPlainSkySlot;
	TArray<SkyboxEntry> entries(sectorPortals.Size());
	for (unsigned i = 0; i < sectorPortals.Size(); i++)
	{
		const SkyboxEntry e = { sectorPortals[i].mType, sectorPortals[i].mSkybox != NULL, sectorPortals[i].mSkybox == box };
		entries.Push(e);
	}
	const int found = ComputeSkyboxSlot(entries.Size() ? &entries[0] : NULL, (int)entries.Size());
	if (found >= 0 && sectorPortals[found].mSkybox == box) return (unsigned)found;
	const unsigned i = found >= 0 ? (unsigned)found : portals_Add();
	sectorPortals[i].Clear();
	sectorPortals[i].mFlags = ComputeSkyboxPortalFlags(box->IsKindOf(PClass::FindClass("SkyCamCompat")));
	sectorPortals[i].mSkybox = box;
	sectorPortals[i].mDestination = box->Sector;
	portalPlanesStamp++;
	return i;
}

unsigned P_GetPortal(int type, int plane, sector_t *from, sector_t *to, fixed_t dx, fixed_t dy)
{
	const unsigned i = portals_Add();
	FSectorPortal &p = sectorPortals[i];
	p.mType = type;
	p.mPlane = plane;
	p.mOrigin = from;
	p.mDestination = to;
	p.mXDisplacement = dx;
	p.mYDisplacement = dy;
	p.mPlaneZ = type == kPortsLinkedPortal ? from->GetPlaneTexZ(plane) : 0;
	return i;
}

unsigned P_GetStackPortal(AStackPoint *point, ASkyViewpoint *skyv, int plane)
{
	return P_GetPortal(kPortsStackedSectorThing, plane, point->Sector, skyv->Sector, skyv->x - point->x, skyv->y - point->y);
}

SkyboxPlane P_SkyboxPlaneOf(const sector_t *sec, int plane)
{
	const unsigned slot = sec->Portals[plane];
	const bool known = slot < sectorPortals.Size();
	ASkyViewpoint *const box = known ? (ASkyViewpoint *)sectorPortals[slot].mSkybox : NULL;
	const SkyboxPlaneShown s = ComputeSkyboxPlaneShown(slot, known ? sectorPortals[slot].mType : (int)kPortsPortal, box != NULL);
	const SkyboxPlane p = { s.own ? box : NULL, s.plain };
	return p;
}

ASkyViewpoint *P_GetDefaultSkybox()
{
	return sectorPortals.Size() > kDefaultSkyboxSlot ? (ASkyViewpoint *)sectorPortals[kDefaultSkyboxSlot].mSkybox : NULL;
}

void P_SetDefaultSkybox(ASkyViewpoint *box)
{
	if (sectorPortals.Size() == 0) P_ClearPortals();
	portalPlanesStamp++;
	sectorPortals[kDefaultSkyboxSlot].mSkybox = box;
	sectorPortals[kDefaultSkyboxSlot].mDestination = box != NULL ? box->Sector : NULL;
}

void P_ForgetSkybox(ASkyViewpoint *box)
{
	for (int i = 0; i < numsectors; i++)
	{
		for (int plane = 0; plane < 2; plane++)
		{
			const unsigned slot = sectors[i].Portals[plane];
			if (slot != kDefaultSkyboxSlot && slot < sectorPortals.Size() && sectorPortals[slot].mSkybox == box)
				sectors[i].SetPortal(plane, kDefaultSkyboxSlot);
		}
	}
	// [Doruk-Aksoy] Its wall copies show the plain sky, or they would show the next skybox given the emptied slot.
	for (int i = 0; i < numlines; i++)
	{
		const unsigned slot = lines[i].portaltransferred;
		if (slot < sectorPortals.Size() && sectorPortals[slot].mSkybox == box)
			portals_SetWall(lines[i], kPlainSkySlot);
	}
	for (unsigned i = 0; i < sectorPortals.Size(); i++)
	{
		if (sectorPortals[i].mSkybox != box) continue;
		sectorPortals[i].mSkybox = NULL;
		sectorPortals[i].mDestination = NULL;
		// [Doruk-Aksoy] As upstream: an EE skybox whose viewpoint is gone shows on the sky flat only.
		sectorPortals[i].mFlags |= kPortsfSkyFlatOnly;
	}
}

int P_MoveSkybox(ASkyViewpoint *from, ASkyViewpoint *to)
{
	int moved = 0;
	for (unsigned i = 0; i < sectorPortals.Size(); i++)
	{
		if (sectorPortals[i].mSkybox != from) continue;
		sectorPortals[i].mSkybox = to;
		moved++;
	}
	if (moved == 0) return 0;
	for (int i = 0; i < numsectors; i++)
	{
		for (int plane = 0; plane < 2; plane++)
		{
			const unsigned slot = sectors[i].Portals[plane];
			if (slot < sectorPortals.Size() && sectorPortals[slot].mSkybox == to) sectors[i].NoteChanged();
		}
	}
	return moved;
}

void P_MarkPortals()
{
	for (unsigned i = 0; i < sectorPortals.Size(); i++) GC::Mark(sectorPortals[i].mSkybox);
}

static void portals_NoteShown(const FLinePortal &p);

static void portals_ListInteractive()
{
	interactivePortals.Clear();
	for (unsigned i = 0; i < linePortals.Size(); i++)
	{
		if (linePortals[i].mDestination != NULL && (linePortals[i].mFlags & kPortfInteractive)) interactivePortals.Push(i);
	}
	P_ListPairedPortals();
}

sector_t *portals_SoundSector(const line_t *line)
{
	const FLinePortal *p = P_GetLinePortal(line);
	return p != NULL && p->mDestination != NULL && (p->mFlags & kPortfSoundTraverse) ? p->mDestination->frontsector : NULL;
}

void P_SerializePortals(FArchive &arc)
{
	DWORD count = sectorPortals.Size();
	arc << count;
	if (arc.IsLoading()) { sectorPortals.Resize(count); }
	for (unsigned i = 0; i < count; i++)
	{
		FSectorPortal &p = sectorPortals[i];
		if (arc.IsLoading()) p.Clear();
		arc << p.mType << p.mFlags << p.mPlane << p.mOrigin << p.mDestination << p.mXDisplacement << p.mYDisplacement << p.mPlaneZ << p.mSkybox;
	}
	// [Doruk-Aksoy] A save from before the table had none, and the map's two slots must stand.
	if (arc.IsLoading() && sectorPortals.Size() < kFirstFreeSlot) P_ClearPortals();
	count = linePortals.Size();
	arc << count;
	if (arc.IsLoading()) { linePortals.Resize(count); }
	for (unsigned i = 0; i < count; i++)
	{
		FLinePortal &p = linePortals[i];
		if (arc.IsLoading()) p.Clear();
		arc << p.mOrigin << p.mDestination << p.mXDisplacement << p.mYDisplacement << p.mType << p.mFlags << p.mDefFlags << p.mAlign << p.mAngleDiff;
		// [Doruk-Aksoy] Its type is the map's under this build, since a save may come from one that capped it lower.
		if (arc.IsLoading() && i < g_linePortalSetup.Size())
		{
			const LinePortalState saved = { p.mType, p.mFlags, p.mDefFlags };
			const LinePortalState s = ComputeLoadedLinePortal(saved, g_linePortalSetup[i].type, g_linePortalSetup[i].defFlags, p.mDestination != NULL);
			p.mType = s.type;
			p.mFlags = s.flags;
			p.mDefFlags = s.defFlags;
		}
		// [Doruk-Aksoy] A retargeted portal's line shows what the save says, not what the map set up.
		if (arc.IsLoading() && p.mOrigin != NULL) portals_NoteShown(p);
	}
	if (!arc.IsLoading()) return;
	portals_ListInteractive();
	P_LinkPortalGroups(portalGroupsActive);
	P_RelinkAcrossGroups();
}

void P_TakeLegacySkyboxes(sector_t *sec, ASkyViewpoint *floorBox, ASkyViewpoint *ceilingBox)
{
	ASkyViewpoint *const boxes[2] = { floorBox, ceilingBox };
	for (int plane = 0; plane < 2; plane++)
	{
		ASkyViewpoint *const box = boxes[plane];
		const LegacySkybox kind = box == NULL ? LegacySkybox::kNone : box->IsKindOf(RUNTIME_CLASS(AStackPoint)) ? LegacySkybox::kStackPoint : LegacySkybox::kSkybox;
		const bool noSkybox = (sec->MoreFlags & (SECF_NOFLOORSKYBOX << plane)) != 0;
		const int slot = ComputeLegacySkyboxSlot(kind, noSkybox, sec->Portals[plane]);
		sec->Portals[plane] = slot >= 0 ? (unsigned)slot : P_GetSkyboxPortal(box);
		portalPlanesStamp++;
	}
	sec->MoreFlags &= ~(SECF_NOFLOORSKYBOX | SECF_NOCEILINGSKYBOX);
}

// [Doruk-Aksoy] The first line other than `src` with the id, of the special if one is asked for.
static line_t *portals_FindDestination(line_t *src, int id, int matchSpecial)
{
	if (id == 0) return NULL;
	FLineIdIterator it(id);
	int lineno;
	while ((lineno = it.Next()) >= 0)
	{
		if (&lines[lineno] != src && (matchSpecial == -1 || matchSpecial == lines[lineno].special)) return &lines[lineno];
	}
	return NULL;
}

static unsigned portals_AddLine(line_t *origin, line_t *destination, int type, int align, int defFlags)
{
	const unsigned i = linePortals.Reserve(1);
	FLinePortal &p = linePortals[i];
	p.Clear();
	p.mOrigin = origin;
	p.mDestination = destination;
	p.mType = type;
	p.mAlign = align;
	p.mDefFlags = defFlags;
	origin->portalindex = i;
	return i;
}

void P_SpawnLinePortal(line_t *line)
{
	const LinePortalSpawn s = ComputeLinePortalSpawn(line->special, line->args);
	if (s.kind == LinePortalSpawnKind::kSingle)
	{
		const int id = s.tagFromLineId ? tagManager.GetFirstLineID(line) : line->args[0];
		if (s.zDemoted) Printf(TEXTCOLOR_RED "Warning: z-offsetting not allowed for interactive portals. Changing line %d to teleport-portal!\n", int(line - lines));
		portals_AddLine(line, portals_FindDestination(line, id, s.matchSpecial), s.type, s.align, s.defFlags);
	}
	else if (s.kind == LinePortalSpawnKind::kEEPair)
	{
		const int mytag = tagManager.GetFirstLineID(line);
		for (int i = 0; i < numlines; i++)
		{
			line_t *ln = &lines[i];
			if (tagManager.GetFirstLineID(ln) != mytag || ln->args[0] != 1 || ln->special != kLineSetPortal) continue;
			portals_AddLine(line, ln, s.type, s.align, s.defFlags);
			portals_AddLine(ln, line, s.type, s.align, s.defFlags);
		}
	}
}

FLinePortal *P_GetLinePortal(const line_t *line)
{
	return line != NULL && line->portalindex < linePortals.Size() ? &linePortals[line->portalindex] : NULL;
}

bool P_LinePortalShows(const FLinePortal &p)
{
	return ComputeLinePortalShows(p.mFlags, p.mDestination != NULL);
}

bool portals_Passable(const line_t *line)
{
	const FLinePortal *p = P_GetLinePortal(line);
	return p != NULL && ComputeLinePortalPassable(p->mFlags, p->mDestination != NULL);
}

PortalLineEnds P_LineEnds(const line_t *line)
{
	const PortalLineEnds e = { FIXED2DBL(line->v1->x), FIXED2DBL(line->v1->y), FIXED2DBL(line->v2->x), FIXED2DBL(line->v2->y) };
	return e;
}

PortalMove P_LinePortalMove(const FLinePortal &p)
{
	// [Doruk-Aksoy] A portal without a destination keeps what it carries on its own line, so nothing reads a null one.
	const line_t *src = p.mOrigin, *dst = p.mDestination != NULL ? p.mDestination : p.mOrigin;
	const double dz = ComputePortalZShift(p.mAlign,
		FIXED2DBL(src->frontsector->floorplane.ZatPoint(src->v1)), FIXED2DBL(src->frontsector->ceilingplane.ZatPoint(src->v1)),
		FIXED2DBL(dst->frontsector->floorplane.ZatPoint(dst->v2)), FIXED2DBL(dst->frontsector->ceilingplane.ZatPoint(dst->v2)));
	return ComputePortalMove(P_LineEnds(src), P_LineEnds(dst), p.mType == kPorttLinked, dz);
}

static bool portals_OnPolyobj(const line_t *line)
{
	return line->sidedef[0] != NULL && (line->sidedef[0]->Flags & WALLF_POLYOBJ) != 0;
}

// [Doruk-Aksoy] Upstream's SetPortalRotation: a portal with a destination takes its turn, and unless linked whether a polyobject carries either end.
static void portals_SetRotation(FLinePortal &p)
{
	if (p.mDestination == NULL) return;
	p.mAngleDiff = P_LinePortalMove(p).angleDiff;
	if (p.mType == kPorttLinked) return;
	if (portals_OnPolyobj(p.mOrigin) || portals_OnPolyobj(p.mDestination)) p.mFlags |= kPortfPolyobj;
	else p.mFlags &= ~kPortfPolyobj;
}

// [Doruk-Aksoy] The origin line's copy of what its portal shows, which the renderer reads in place of the table, noted for the render copy.
static void portals_NoteShown(const FLinePortal &p)
{
	line_t *line = p.mOrigin;
	line->portaldest = P_LinePortalShows(p) ? int(p.mDestination - lines) : -1;
	line->portalalign = p.mAlign;
	line->NoteChanged();
}

void P_FinalizePortals()
{
	// [Doruk-Aksoy] Upstream's UpdatePortal for every portal first, since each reads its destination's type.
	for (unsigned i = 0; i < linePortals.Size(); i++)
	{
		FLinePortal &p = linePortals[i];
		const FLinePortal *back = P_GetLinePortal(p.mDestination);
		const LinePortalState in = { p.mType, p.mFlags, p.mDefFlags };
		const LinePortalUpdate u = ComputeLinePortalUpdate(in, p.mOrigin->backsector != NULL, portals_OnPolyobj(p.mOrigin),
			p.mDestination != NULL, back != NULL && back->mDestination == p.mOrigin, back != NULL ? back->mType : -1);
		if (u.warning == LinePortalWarning::kNoBackSector)
			Printf(TEXTCOLOR_RED "Warning: Traversable portals must have a back-sector and empty space behind them (or be on a polyobject)! Changing line %d to visual-portal!\n", int(p.mOrigin - lines));
		else if (u.warning == LinePortalWarning::kNoReverse)
			Printf(TEXTCOLOR_RED "Warning: linked portal did not have matching reverse portal. Changing line %d to teleport-portal!\n", int(p.mOrigin - lines));
		if (u.linkedDisplacement)
		{
			p.mXDisplacement = p.mDestination->v2->x - p.mOrigin->v1->x;
			p.mYDisplacement = p.mDestination->v2->y - p.mOrigin->v1->y;
		}
		p.mType = u.state.type;
		p.mFlags = u.state.flags;
		p.mDefFlags = u.state.defFlags;
	}
	const int supported = ComputeLinePortalTypeSupported(zx::net::IsServer() || zx::net::InClientMode());
	// [Doruk-Aksoy] Before the types are capped, since a linked pair whose group does not hold becomes a teleport.
	P_LinkPortalGroups(supported == kPorttLinked);
	for (unsigned i = 0; i < linePortals.Size(); i++)
	{
		FLinePortal &p = linePortals[i];
		const LinePortalState in = { p.mType, p.mFlags, p.mDefFlags };
		const LinePortalState s = ComputeSupportedLinePortal(in, supported);
		p.mType = s.type;
		p.mFlags = s.flags;
		p.mDefFlags = s.defFlags;
		portals_SetRotation(p);
		portals_NoteShown(p);
	}
	g_linePortalSetup.Resize(linePortals.Size());
	for (unsigned i = 0; i < linePortals.Size(); i++)
	{
		g_linePortalSetup[i].destination = linePortals[i].mDestination;
		g_linePortalSetup[i].flags = linePortals[i].mFlags;
		g_linePortalSetup[i].type = linePortals[i].mType;
		g_linePortalSetup[i].defFlags = linePortals[i].mDefFlags;
	}
	portals_ListInteractive();
	P_RelinkAcrossGroups();
}

void P_ResetLinePortals(LinePortalRetargeted retargeted)
{
	for (unsigned i = 0; i < linePortals.Size() && i < g_linePortalSetup.Size(); i++)
	{
		FLinePortal &p = linePortals[i];
		const LinePortalSetup &setup = g_linePortalSetup[i];
		if (p.mDestination == setup.destination && p.mFlags == setup.flags) continue;
		p.mDestination = setup.destination;
		p.mFlags = setup.flags;
		portals_SetRotation(p);
		portals_NoteShown(p);
		retargeted(p.mOrigin);
	}
	portals_ListInteractive();
}

bool P_ChangePortalLine(line_t *line, int destid)
{
	return P_SetLinePortalDestination(line, portals_FindDestination(line, destid, -1));
}

bool P_SetLinePortalDestination(line_t *line, line_t *dst)
{
	FLinePortal *p = P_GetLinePortal(line);
	if (p == NULL) return false;
	FLinePortal *back = P_GetLinePortal(dst);
	const LinePortalRetarget r = ComputeLinePortalRetarget(p->mType, p->mDefFlags, dst != NULL,
		back != NULL && back->mType == kPorttInteractive && back->mDestination == line);
	if (!r.changed) return false;
	p->mDestination = dst;
	p->mFlags = r.flags;
	if (r.pairInteractive)
	{
		back->mFlags = back->mDefFlags | kPortfInteractive;
		portals_SetRotation(*back);
	}
	portals_SetRotation(*p);
	portals_NoteShown(*p);
	portals_ListInteractive();
	return true;
}

int P_LinePortalDestination(const line_t *line)
{
	const FLinePortal *p = P_GetLinePortal(line);
	return p != NULL && p->mDestination != NULL ? int(p->mDestination - lines) : -1;
}

// [Doruk-Aksoy] One line's retarget, told to the caller when it changed.
static bool portals_ChangeAndTell(line_t *line, int destid, LinePortalRetargeted retargeted)
{
	if (!P_ChangePortalLine(line, destid)) return false;
	retargeted(line);
	return true;
}

bool P_ChangePortal(line_t *line, int thisid, int destid, LinePortalRetargeted retargeted)
{
	if (thisid == 0) return line != NULL && portals_ChangeAndTell(line, destid, retargeted);
	bool changed = false;
	FLineIdIterator it(thisid);
	int lineno;
	while ((lineno = it.Next()) >= 0) changed |= portals_ChangeAndTell(&lines[lineno], destid, retargeted);
	return changed;
}

// [Doruk-Aksoy] Upstream's MapLoader::SetPortal: a plane takes pnum only over a skybox, and an opaque plane takes alpha.
static void portals_SetPlane(sector_t *sector, int plane, unsigned pnum, fixed_t alpha)
{
	const bool sky = sectorPortals[pnum].mType == kPortsSkyViewpoint;
	if (plane > 0)
	{
		if (sector->SetSkyPortal(sector_t::ceiling, pnum))
		{
			if (sector->GetAlpha(sector_t::ceiling) == OPAQUE) sector->SetAlpha(sector_t::ceiling, alpha);
			if (sky) sector->SetTexture(sector_t::ceiling, skyflatnum, false);
		}
	}
	if (plane == 2 || plane == 0)
	{
		sector->SetSkyPortal(sector_t::floor, pnum);
		if (sector->GetAlpha(sector_t::floor) == OPAQUE) sector->SetAlpha(sector_t::floor, alpha);
		if (sky) sector->SetTexture(sector_t::floor, skyflatnum, false);
	}
}

static void portals_SetTagged(int tag, int plane, unsigned pnum, fixed_t alpha)
{
	FSectorTagIterator itr(tag);
	int s;
	while ((s = itr.Next()) >= 0) portals_SetPlane(&sectors[s], plane, pnum, alpha);
}

void P_CopyPortal(int sectortag, int plane, unsigned pnum, fixed_t alpha, bool tolines)
{
	portals_SetTagged(sectortag, plane, pnum, alpha);
	for (int i = 0; i < numlines; i++)
	{
		line_t &line = lines[i];
		if (ComputeCopiesPortal(line.special, line.args, sectortag, plane))
		{
			if (line.args[0] == 0) portals_SetPlane(line.frontsector, plane, pnum, alpha);
			else portals_SetTagged(line.args[0], plane, pnum, alpha);
		}
		if (tolines && ComputeCopiesPortalToLine(line.special, line.args, sectortag))
		{
			// [Doruk-Aksoy] Noted, since a SkyCamCompat a script spawns copies to walls mid-level.
			if (line.args[0] == 0) portals_SetWall(line, pnum);
			else
			{
				FLineIdIterator itr(line.args[0]);
				int l;
				while ((l = itr.Next()) >= 0) portals_SetWall(lines[l], pnum);
			}
		}
	}
}

// [Doruk-Aksoy] Upstream's MapLoader::SpawnPortal: the anchor's stack to the view about its reference line, the anchor's arg 4 its alpha.
static void portals_SpawnStack(line_t *line, int sectortag, int plane, int bytealpha, int type)
{
	const bool linked = type == 6;
	if (!ComputeStackPlaneValid(plane, linked)) return;
	for (int i = 0; i < numlines; i++)
	{
		line_t &ref = lines[i];
		if (!ComputeIsStackReference(ref.special, ref.args, sectortag, type, plane)) continue;
		const fixed_t x1 = (line->v1->x + line->v2->x) >> 1;
		const fixed_t y1 = (line->v1->y + line->v2->y) >> 1;
		const fixed_t x2 = (ref.v1->x + ref.v2->x) >> 1;
		const fixed_t y2 = (ref.v1->y + ref.v2->y) >> 1;
		const unsigned pnum = P_GetPortal(linked ? kPortsLinkedPortal : kPortsPortal, plane, line->frontsector, ref.frontsector, x2 - x1, y2 - y1);
		P_CopyPortal(sectortag, plane, pnum, Scale(bytealpha, OPAQUE, 255), false);
		return;
	}
}

void P_SpawnSectorSetPortal(line_t *line)
{
	switch (ComputeSectorSetPortalAction(line->args[1], line->args[3]))
	{
	case SectorSetPortalAction::kStack:
	case SectorSetPortalAction::kLinkedStack:
		portals_SpawnStack(line, line->args[0], line->args[2], line->args[4], line->args[1]);
		break;
	case SectorSetPortalAction::kPlane:
	case SectorSetPortalAction::kHorizon:
	{
		// [Doruk-Aksoy] Upstream's zero alpha, so the flat gives way to the horizon features/horizon draws in its place.
		const int type = line->args[1] == 3 ? kPortsPlane : kPortsHorizon;
		P_CopyPortal(line->args[0], line->args[2], P_GetPortal(type, line->args[2], line->frontsector, NULL, 0, 0), 0, true);
		break;
	}
	case SectorSetPortalAction::kNone:
		break;
	}
}

// [Doruk-Aksoy] A *StackLookOnly thing's plane: an upper one's floor shows the lower one of its tid, a lower one's ceiling the upper.
struct FStackPairing
{
	AStackPoint *point;
	ASkyViewpoint *skyv;
	unsigned slot;
};

static void portals_SetupStackThing(AStackPoint *point, FName partner, int plane, TArray<FStackPairing> &pairings)
{
	NActorIterator it(partner, point->tid);
	ASkyViewpoint *skyv = static_cast<ASkyViewpoint *>(it.Next());
	if (skyv == NULL) return;
	sector_t *sector = point->Sector;
	if (sector->GetAlpha(plane) == OPAQUE) sector->SetAlpha(plane, Scale(point->args[0], OPAQUE, 255));
	const FStackPairing p = { point, skyv, P_GetStackPortal(point, skyv, plane) };
	sector->SetPortal(plane, p.slot);
	pairings.Push(p);
}

void P_ClearLinePortals()
{
	for (int i = 0; i < numlines; i++)
	{
		lines[i].portalindex = lines[i].portaltransferred = UINT_MAX;
		lines[i].portaldest = -1;
		lines[i].portalalign = kPorgAbsolute;
	}
}

void P_SetupPortals()
{
	TArray<FStackPairing> pairings;
	TThinkerIterator<AStackPoint> it;
	AStackPoint *pt;
	while ((pt = it.Next()))
	{
		const FName nm = pt->GetClass()->TypeName;
		if (nm == NAME_UpperStackLookOnly) portals_SetupStackThing(pt, NAME_LowerStackLookOnly, sector_t::floor, pairings);
		else if (nm == NAME_LowerStackLookOnly) portals_SetupStackThing(pt, NAME_UpperStackLookOnly, sector_t::ceiling, pairings);
		pt->special1 = 0;
	}
	// [Doruk-Aksoy] Points sharing a viewpoint all look through its last pairing, as UZDoom's overwritten target makes them.
	std::vector<uintptr_t> views(pairings.Size());
	for (unsigned i = 0; i < pairings.Size(); i++) views[i] = (uintptr_t)pairings[i].skyv;
	const std::vector<size_t> last = ComputeLastStackMate(views);
	for (unsigned i = 0; i < pairings.Size(); i++)
	{
		const FStackPairing &mate = pairings[last[i]];
		sectorPortals[pairings[i].slot].mXDisplacement = mate.skyv->x - mate.point->x;
		sectorPortals[pairings[i].slot].mYDisplacement = mate.skyv->y - mate.point->y;
	}
}
