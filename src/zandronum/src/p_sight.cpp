//**************************************************************************
//**
//** p_sight.cpp : Heretic 2 : Raven Software, Corp.
//**
//** $RCSfile: p_sight.c,v $
//** $Revision: 1.1 $
//** $Date: 95/05/11 00:22:50 $
//** $Author: bgokey $
//**
//**************************************************************************

#include <assert.h>

#include "doomdef.h"
#include "i_system.h"
#include "p_local.h"
#include "m_random.h"
#include "m_bbox.h"
#include "p_lnspec.h"
#include "g_level.h"
#include "po_man.h"

// State.
#include "r_state.h"

#include "stats.h"
#include "features/portals/linkedgroups.h"	// [Doruk-Aksoy] sight through linked portals
#include "features/portals/portals.h"
#include "features/blockmap-filter/cellarrays.h"
#include "features/fixed64/computation/blockwalk_compute.h"	// [Doruk-Aksoy] ComputeBlockWalk
#include "features/reverse-gravity/reversegravity.h"	// [MGOOOOOO] SightZ, the looker's eye
#include <cstdint>

static FRandom pr_botchecksight ("BotCheckSight");
static FRandom pr_checksight ("CheckSight");

/*
==============================================================================

							P_CheckSight

This uses specialized forms of the maputils routines for optimized performance

==============================================================================
*/

// Performance meters
static int sightcounts[6];
static cycle_t SightCycles;
static cycle_t MaxSightCycles;

static TArray<intercept_t> intercepts (128);

// [Doruk-Aksoy] uzdoom: a look that goes on from a portal: how far along the trace, the cone left there, the way it goes (-1 for any) and the group it goes on in.
struct SightTask
{
	fixed_t frac;
	fixed_t topslope, bottomslope;
	int direction;
	int portalgroup;
};
static TArray<SightTask> sightTasks;
static const unsigned MAX_SIGHT_TASKS = 64;	// planes that lead back into each other would go on for ever

// [Doruk-Aksoy] Whether a sector, or either side of a line, has a linked plane looked through.
static bool P_HasSightPlane (const sector_t *sec)
{
	return !sec->PortalBlocksSight (sector_t::floor) || !sec->PortalBlocksSight (sector_t::ceiling);
}
static bool P_LineHasSightPlane (const line_t *li)
{
	return P_HasSightPlane (li->frontsector) || (li->backsector != NULL && P_HasSightPlane (li->backsector));
}

// [Doruk-Aksoy] uzdoom P_SightOpening: a line's opening with no top or bottom where a linked plane is looked through; a one-sided line has none.
static void P_SightOpening (FLineOpening &open, const line_t *li, fixed_t x, fixed_t y)
{
	const sector_t *const sides[2] = { li->frontsector, li->backsector != NULL ? li->backsector : li->frontsector };
	open.top = LINEOPEN_MAX;
	open.bottom = LINEOPEN_MIN;
	for (const sector_t *sec : sides)
	{
		if (sec->PortalBlocksSight (sector_t::ceiling)) open.top = MIN (open.top, sec->ceilingplane.ZatPoint (x, y));
		if (sec->PortalBlocksSight (sector_t::floor)) open.bottom = MAX (open.bottom, sec->floorplane.ZatPoint (x, y));
	}
	open.range = li->backsector != NULL && open.bottom < open.top ? FRACUNIT : fixed_t(0);
}

// [Doruk-Aksoy] features/portals: kLinked looks through linked planes and lines and collects what goes on past them, so a level without any keeps the plain check.
template<bool kLinked>
class SightCheck
{
	fixed_t sightzstart;				// eye z of looker
	const AActor * sightthing;
	const AActor * seeingthing;
	fixed_t lastztop;				// z at last line
	fixed_t lastzbottom;				// z at last line
	sector_t * lastsector;			// last sector being entered by trace
	fixed_t topslope, bottomslope;	// slopes to top and bottom of target
	int Flags;
	divline_t trace;
	int myseethrough;

	// [Doruk-Aksoy] features/portals, for kLinked alone: where the look starts along the trace, its way and group, and whether a cell it came through may hold a linked line.
	fixed_t startfrac;
	int portaldir, portalgroup;
	bool portalfound;

	bool PTR_SightTraverse (intercept_t *in);
	bool LineBlocksSight (const line_t *ld) const;
	bool P_SightCheckLine (line_t *ld);
	bool P_SightCheckCrossedLine (line_t *ld);
	int P_SightBlockLinesIterator (int x, int y);
	bool P_SightTraverseIntercepts ();
	void NotePlanePortals (const line_t *li, fixed_t frac, int frontflag) const;
	void NoteLinkedLine (const FLinePortal &portal, fixed_t frac) const;

public:
	bool P_SightPathTraverse (fixed_t x1, fixed_t y1, fixed_t x2, fixed_t y2);

	SightCheck(const AActor * t1, const AActor * t2, int flags)
	{
		lastztop = lastzbottom = sightzstart = zx::reversegravity::SightZ (t1);	// [MGOOOOOO] over its bottom when reversed
		lastsector = t1->Sector;
		sightthing=t1;
		seeingthing=t2;
		bottomslope = t2->z - sightzstart;
		topslope = bottomslope + t2->height;
		Flags = flags;

		myseethrough = FF_SEETHROUGH;
		startfrac = 0;
		portaldir = -1;
		portalgroup = 0;
		portalfound = false;
	}

	// [Doruk-Aksoy] uzdoom SightCheck::init: one look of `task`'s, from `sec` or wherever it starts.
	SightCheck(const AActor *t1, const AActor *t2, int flags, const SightTask &task, sector_t *sec) : SightCheck(t1, t2, flags)
	{
		lastsector = sec;
		topslope = task.topslope;
		bottomslope = task.bottomslope;
		startfrac = task.frac;
		portaldir = task.direction;
		portalgroup = task.portalgroup;
	}
};

/*
==============
=
= PTR_SightTraverse
=
==============
*/

/*
static bool PTR_SightTraverse (intercept_t *in)
*/
template<bool kLinked>
bool SightCheck<kLinked>::PTR_SightTraverse (intercept_t *in)
{
	line_t  *li;
	fixed_t slope;
	FLineOpening open;

	li = in->d.line;

//
// crosses a two sided line
//

	// ignore self referencing sectors if COMPAT_TRACE is on
	if ((i_compatflags & COMPATF_TRACE) && li->frontsector == li->backsector) 
		return true;

	fixed_t trX=trace.x + FixedMul (trace.dx, in->frac);
	fixed_t trY=trace.y + FixedMul (trace.dy, in->frac);
	// [Doruk-Aksoy] features/portals: a linked look goes past a closed line only through the portals on it.
	const FLinePortal *const lport = kLinked ? P_GetLinePortal (li) : NULL;
	const bool linkedline = lport != NULL && lport->mType == zx::portaltable::kPorttLinked;
	const bool planeportal = kLinked && (li->flags & ML_PORTALCONNECT) && P_LineHasSightPlane (li);
	if (kLinked)
	{
		P_SightOpening (open, li, trX, trY);
		if (LineBlocksSight (li))
		{
			open.range = 0;
			if (open.bottom != LINEOPEN_MIN) open.bottom = open.top;
		}
		if (open.range <= 0 && !planeportal && !linkedline) return false;
		if (in->frac == 0) return true;
	}
	else
	{
		P_LineOpening (open, NULL, li, trX, trY);

		if (open.range <= 0)		// quick test for totally closed doors
			return false;		// stop
	}

	// check bottom
	if (!kLinked || open.bottom > LINEOPEN_MIN)
	{
		slope = FixedDiv (open.bottom - sightzstart, in->frac);
		if (slope > bottomslope)
			bottomslope = slope;
	}

	// check top
	if (!kLinked || open.top < LINEOPEN_MAX)
	{
		slope = FixedDiv (open.top - sightzstart, in->frac);
		if (slope < topslope)
			topslope = slope;
	}

	if (planeportal)
	{
		const int side = P_PointOnLineSidePrecise (trace.x, trace.y, li);
		if (side != 0 && li->backsector == NULL) return false;	// from behind a one-sided line
		NotePlanePortals (li, in->frac, side);
	}
	if (linkedline)
	{
		NoteLinkedLine (*lport, in->frac);
		return false;
	}

	if (topslope <= bottomslope || (kLinked && open.range <= 0))
		return false;		// stop

#ifdef _3DFLOORS
	// now handle 3D-floors
	if(li->frontsector->e->XFloor.ffloors.Size() || li->backsector->e->XFloor.ffloors.Size())
	{
		int  frontflag;
		
		frontflag = kLinked ? P_PointOnLineSidePrecise(trace.x, trace.y, li) : P_PointOnLineSidePrecise(sightthing->x, sightthing->y, li);
		
		//Check 3D FLOORS!
		for(int i=1;i<=2;i++)
		{
			sector_t * s=i==1? li->frontsector:li->backsector;
			fixed_t    highslope, lowslope;

			fixed_t topz= FixedMul (topslope, in->frac) + sightzstart;
			fixed_t bottomz= FixedMul (bottomslope, in->frac) + sightzstart;

			for(unsigned int j=0;j<s->e->XFloor.ffloors.Size();j++)
			{
				F3DFloor*  rover=s->e->XFloor.ffloors[j];

				if((rover->flags & FF_SEETHROUGH) == myseethrough || !(rover->flags & FF_EXISTS)) continue;
				if ((Flags & SF_IGNOREWATERBOUNDARY) && (rover->flags & FF_SOLID) == 0) continue;
				
				fixed_t ff_bottom=rover->bottom.plane->ZatPoint(trX, trY);
				fixed_t ff_top=rover->top.plane->ZatPoint(trX, trY);

				highslope = FixedDiv (ff_top - sightzstart, in->frac);
				lowslope = FixedDiv (ff_bottom - sightzstart, in->frac);

				if (highslope>=topslope)
				{
					// blocks completely
					if (lowslope<=bottomslope) return false;	
					// blocks upper edge of view
					if (lowslope<topslope) topslope=lowslope;
				}
				else if (lowslope<=bottomslope)
				{
					// blocks lower edge of view
					if (highslope>bottomslope)  bottomslope=highslope;
				}
				else
				{
					// the 3D-floor is inside the viewing cone but neither clips the top nor the bottom so by 
					// itself it can't be view blocking.
					// However, if there's a 3D-floor on the other side that obstructs the same vertical range
					// the 2 together will block sight.
					sector_t * sb=i==2? li->frontsector:li->backsector;

					for(unsigned int k=0;k<sb->e->XFloor.ffloors.Size();k++)
					{
						F3DFloor*  rover2=sb->e->XFloor.ffloors[k];

						if((rover2->flags & FF_SEETHROUGH) == myseethrough || !(rover2->flags & FF_EXISTS)) continue;
						if ((Flags & SF_IGNOREWATERBOUNDARY) && (rover->flags & FF_SOLID) == 0) continue;
						
						fixed_t ffb_bottom=rover2->bottom.plane->ZatPoint(trX, trY);
						fixed_t ffb_top=rover2->top.plane->ZatPoint(trX, trY);

						if ( (ffb_bottom >= ff_bottom && ffb_bottom<=ff_top) ||
							(ffb_top <= ff_top && ffb_top >= ff_bottom) ||
							(ffb_top >= ff_top && ffb_bottom <= ff_bottom) ||
							(ffb_top <= ff_top && ffb_bottom >= ff_bottom) )
						{
							return false;
						}
					}
				}
				// trace is leaving a sector with a 3d-floor
				if (s==lastsector && frontflag==i-1)
				{
					// upper slope intersects with this 3d-floor
					if (lastztop<=ff_bottom && topz>ff_top)
					{
						topslope=lowslope;
					}
					// lower slope intersects with this 3d-floor
					if (lastzbottom>=ff_top && bottomz<ff_top)
					{
						bottomslope=highslope;
					}
				}
				if (topslope <= bottomslope) return false;		// stop
			}
		}
		lastsector = frontflag==0 ? li->backsector : li->frontsector;
	}
	else lastsector=NULL;	// don't need it if there are no 3D-floors

	lastztop= FixedMul (topslope, in->frac) + sightzstart;
	lastzbottom= FixedMul (bottomslope, in->frac) + sightzstart;
#endif

	return true;			// keep going
}



/*
==================
=
= P_SightCheckLine
=
===================
*/

template<bool kLinked>
bool SightCheck<kLinked>::P_SightCheckLine (line_t *ld)
{
	divline_t dl;

	if (ld->validcount == validcount)
	{
		return true;
	}
	ld->validcount = validcount;
	if (P_PointOnDivlineSide (ld->v1->x, ld->v1->y, &trace) ==
		P_PointOnDivlineSide (ld->v2->x, ld->v2->y, &trace))
	{
		return true;		// line isn't crossed
	}
	P_MakeDivline (ld, &dl);
	if (P_PointOnDivlineSide (trace.x, trace.y, &dl) ==
		P_PointOnDivlineSide (trace.x+trace.dx, trace.y+trace.dy, &dl))
	{
		return true;		// line isn't crossed
	}
	return P_SightCheckCrossedLine (ld);
}

// [Doruk-Aksoy] uzdoom LineBlocksSight: what a line alone says, before any opening is looked at.
template<bool kLinked>
bool SightCheck<kLinked>::LineBlocksSight (const line_t *ld) const
{
	// try to early out the check
	if (!ld->backsector || !(ld->flags & ML_TWOSIDED) || (ld->flags & ML_BLOCKSIGHT))
		return true;	// stop checking

	// [RH] don't see past block everything lines
	if (ld->flags & ML_BLOCKEVERYTHING)
	{
		if (!(Flags & SF_SEEPASTBLOCKEVERYTHING))
		{
			return true;
		}
		// Pretend the other side is invisible if this is not an impact line
		// that runs a script on the current map. Used to prevent monsters
		// from trying to attack through a block everything line unless
		// there's a chance their attack will make it nonblocking.
		if (!(Flags & SF_SEEPASTSHOOTABLELINES))
		{
			if (!(ld->activation & SPAC_Impact))
			{
				return true;
			}
			if (ld->special != ACS_Execute && ld->special != ACS_ExecuteAlways)
			{
				return true;
			}
			if (ld->args[1] != 0 && ld->args[1] != level.levelnum)
			{
				return true;
			}
		}
	}
	return false;
}

// [Doruk-Aksoy] The look goes on past a linked line, noted out of line so the plain check carries no task on its stack.
template<bool kLinked>
FUA_NOINLINE void SightCheck<kLinked>::NoteLinkedLine (const FLinePortal &portal, fixed_t frac) const
{
	const SightTask past = { frac, topslope, bottomslope, portaldir, portal.mDestination->frontsector->PortalGroup };
	sightTasks.Push (past);
}

// [Doruk-Aksoy] uzdoom PTR_SightTraverse: a linked plane a line opens onto, which the sector before it has not, is looked through from there.
template<bool kLinked>
FUA_NOINLINE void SightCheck<kLinked>::NotePlanePortals (const line_t *li, fixed_t frac, int frontflag) const
{
	const sector_t *const near_ = frontflag ? li->backsector : li->frontsector, *const far_ = frontflag ? li->frontsector : li->backsector;
	if (far_ == NULL) return;
	for (int plane = 0; plane < 2; plane++)
	{
		const int against = plane == sector_t::ceiling ? sector_t::floor : sector_t::ceiling;
		if (portaldir == against || far_->PortalBlocksSight (plane) || !near_->PortalBlocksSight (plane)) continue;
		const SightTask past = { frac, topslope, bottomslope, plane, P_GroupPastPlane (far_, plane) };
		sightTasks.Push (past);
	}
}

// [Doruk-Aksoy] The rest of P_SightCheckLine, for a line the trace crosses and meets for the first time.
template<bool kLinked>
bool SightCheck<kLinked>::P_SightCheckCrossedLine (line_t *ld)
{
	// [Doruk-Aksoy] uzdoom: past a cell with a linked line only the line's place in order tells whether it blocks.
	if (!(kLinked && portalfound) && LineBlocksSight (ld))
		return false;

	sightcounts[3]++;
	// store the line for later intersection testing
	intercept_t newintercept;
	newintercept.isaline = true;
	newintercept.d.line = ld;
	intercepts.Push (newintercept);

	return true;
}

/*
==================
=
= P_SightBlockLinesIterator
=
===================
*/

template<bool kLinked>
int SightCheck<kLinked>::P_SightBlockLinesIterator (int x, int y)
{
	int offset;
	int *list;

	polyblock_t *polyLink;
	unsigned int i;
	extern polyblock_t **PolyBlockMap;

	offset = y*bmapwidth+x;

	// [Doruk-Aksoy] uzdoom: a line may end the collecting past a cell with a linked one, never the look, which has that portal to go through.
	int res = 1;
	if (kLinked)
	{
		if (x < 0 || y < 0 || x >= bmapwidth || y >= bmapheight) return 1;
		portalfound = portalfound || P_CellHasPortal (offset);
	}

	polyLink = PolyBlockMap[offset];
	while (polyLink)
	{
		if (polyLink->polyobj)
		{ // only check non-empty links
			if (polyLink->polyobj->validcount != validcount)
			{
				polyLink->polyobj->validcount = validcount;
				for (i = 0; i < polyLink->polyobj->Linedefs.Size(); i++)
				{
					if (!P_SightCheckLine (polyLink->polyobj->Linedefs[i]))
					{
						if (!kLinked || !portalfound) return 0;
						res = -1;
					}
				}
			}
		}
		polyLink = polyLink->next;
	}

	// [Doruk-Aksoy] features/blockmap-filter: the crossing tests read the cell's array, and only a crossed line is marked and read.
	if (!(kLinked && portalfound) && po_NumPolyobjs == 0 && zx::cells::SightReady())
	{
		const int64_t tx = trace.x.Raw(), ty = trace.y.Raw(), tdx = trace.dx.Raw(), tdy = trace.dy.Raw();
		for (const zx::cells::SightLineEntry &e : zx::cells::SightLines(offset))
		{
			if (!zx::cells::ComputeSightLineCrossed(e, tx, ty, tdx, tdy)) continue;
			line_t *ld = &lines[e.line];
			if (ld->validcount == validcount) continue;
			ld->validcount = validcount;
			if (!P_SightCheckCrossedLine (ld)) return 0;
		}
		return 1;
	}

	offset = *(blockmap + offset);

	for (list = blockmaplump + offset + 1; *list != -1; list++)
	{
		if (!P_SightCheckLine (&lines[*list]))
		{
			if (!kLinked || !portalfound) return 0;
			res = -1;
		}
	}

	return res;			// everything was checked
}

/*
====================
=
= P_SightTraverseIntercepts
=
= Returns true if the traverser function returns true for all lines
====================
*/

template<bool kLinked>
bool SightCheck<kLinked>::P_SightTraverseIntercepts ()
{
	unsigned count;
	fixed_t dist;
	intercept_t *scan, *in;
	unsigned scanpos;
	divline_t dl;

	count = intercepts.Size ();
//
// calculate intercept distance
//
	for (scanpos = 0; scanpos < intercepts.Size (); scanpos++)
	{
		scan = &intercepts[scanpos];
		P_MakeDivline (scan->d.line, &dl);
		scan->frac = P_InterceptVector (&trace, &dl);
		if (kLinked && scan->frac < startfrac)
		{
			scan->frac = FIXED_MAX;
			count--;
		}
	}

//
// go through in order
// [RH] Is it really necessary to go through in order? All we care about is if
// the trace is obstructed, not what specifically obstructed it.
//
	in = NULL;

	while (count--)
	{
		dist = FIXED_MAX;
		for (scanpos = 0; scanpos < intercepts.Size (); scanpos++)
		{
			scan = &intercepts[scanpos];
			if (scan->frac < dist)
			{
				dist = scan->frac;
				in = scan;
			}
		}

		if (in != NULL)
		{
			if (!PTR_SightTraverse (in))
				return false;					// don't bother going farther
			in->frac = FIXED_MAX;
		}
	}

#ifdef _3DFLOORS
	if (lastsector==seeingthing->Sector && lastsector->e->XFloor.ffloors.Size())
	{
		// we must do one last check whether the trace has crossed a 3D floor in the last sector

		fixed_t topz= topslope + sightzstart;
		fixed_t bottomz= bottomslope + sightzstart;
		
		for(unsigned int i=0;i<lastsector->e->XFloor.ffloors.Size();i++)
		{
			F3DFloor*  rover = lastsector->e->XFloor.ffloors[i];

			if((rover->flags & FF_SOLID) == myseethrough || !(rover->flags & FF_EXISTS)) continue;
			if ((Flags & SF_IGNOREWATERBOUNDARY) && (rover->flags & FF_SOLID) == 0) continue;
			
			fixed_t ff_bottom=rover->bottom.plane->ZatPoint(seeingthing->x, seeingthing->y);
			fixed_t ff_top=rover->top.plane->ZatPoint(seeingthing->x, seeingthing->y);

			if (lastztop<=ff_bottom && topz>ff_bottom && lastzbottom<=ff_bottom && bottomz>ff_bottom) return false;
			if (lastzbottom>=ff_top && bottomz<ff_top && lastztop>=ff_top && topz<ff_top) return false;
		}
	
	}
#endif
	return true;			// everything was traversed
}



/*
==================
=
= P_SightPathTraverse
=
= Traces a line from x1,y1 to x2,y2, calling the traverser function for each block
= Returns true if the traverser function returns true for all lines
==================
*/

template<bool kLinked>
bool SightCheck<kLinked>::P_SightPathTraverse (fixed_t x1, fixed_t y1, fixed_t x2, fixed_t y2)
{
	int count;

	validcount++;
	intercepts.Clear ();

	const fixed_t fromx = x1, fromy = y1;
	if (kLinked)
	{
		x1 += FixedMul (x2 - x1, startfrac);
		y1 += FixedMul (y2 - y1, startfrac);
		if (lastsector == NULL) lastsector = P_PointInSector (x1, y1);
	}
	bool checkfloor = true, checkceiling = true;

#ifdef _3DFLOORS
	// for FF_SEETHROUGH the following rule applies:
	// If the viewer is in an area without FF_SEETHROUGH he can only see into areas without this flag
	// If the viewer is in an area with FF_SEETHROUGH he can only see into areas with this flag
	for(unsigned int i=0;i<lastsector->e->XFloor.ffloors.Size();i++)
	{
		F3DFloor*  rover = lastsector->e->XFloor.ffloors[i];

		if(!(rover->flags & FF_EXISTS)) continue;
		
		fixed_t ff_bottom=rover->bottom.plane->ZatPoint(fromx, fromy);
		fixed_t ff_top=rover->top.plane->ZatPoint(fromx, fromy);

		if (sightzstart < ff_top) checkceiling = false;
		if (sightzstart >= ff_bottom) checkfloor = false;

		if (sightzstart < ff_top && sightzstart >= ff_bottom) 
		{
			myseethrough = rover->flags & FF_SEETHROUGH;
			break;
		}
	}
#endif

	if ( ((x1-bmaporgx)&(MAPBLOCKSIZE-1)) == 0)
		x1 += FRACUNIT;							// don't side exactly on a line
	if ( ((y1-bmaporgy)&(MAPBLOCKSIZE-1)) == 0)
		y1 += FRACUNIT;							// don't side exactly on a line
	trace.x = kLinked ? fromx : x1;
	trace.y = kLinked ? fromy : y1;
	trace.dx = x2 - trace.x;
	trace.dy = y2 - trace.y;

	// [Doruk-Aksoy] uzdoom: the planes open where the look starts are looked through from there.
	if (kLinked)
	{
		const bool open[2] = { checkfloor && portaldir != sector_t::ceiling, checkceiling && portaldir != sector_t::floor };
		for (int plane = 1; plane >= 0; plane--)
		{
			if (!open[plane] || lastsector->PortalBlocksSight (plane)) continue;
			const SightTask past = { startfrac, topslope, bottomslope, plane, P_GroupPastPlane (lastsector, plane) };
			sightTasks.Push (past);
		}
	}

	const zx::BlockWalk walk = zx::ComputeBlockWalk((x1 - bmaporgx).Raw(), (y1 - bmaporgy).Raw(), (x2 - bmaporgx).Raw(), (y2 - bmaporgy).Raw());
	int mapx = walk.mapx, mapy = walk.mapy;
	const int xt2 = walk.endx, yt2 = walk.endy;

// points should never be out of bounds, but check once instead of
// each block
	// [Doruk-Aksoy] But a linked look's may be, seen from the group past a portal, and its walk ends at the blockmap's edge instead.
	if (!kLinked && (mapx<0 || mapy<0 || mapx>=bmapwidth || mapy>=bmapheight
	||  xt2<0 || yt2<0 || xt2>=bmapwidth || yt2>=bmapheight))
		return false;

	int mapxstep = walk.stepx, mapystep = walk.stepy;
	const fixed_t xstep = fixed_t::FromRaw(walk.xstep), ystep = fixed_t::FromRaw(walk.ystep);
	fixed_t xintercept = fixed_t::FromRaw(walk.xintercept), yintercept = fixed_t::FromRaw(walk.yintercept);

//
// step through map blocks
// Count is present to prevent a round off error from skipping the break

	int walked = 1;
	for (count = 0 ; count < (kLinked ? 1000 : 100) ; count++)
	{
		if (kLinked && (mapx < 0 || mapy < 0 || mapx >= bmapwidth || mapy >= bmapheight))
		{
			walked = -1;
			break;
		}
		walked = P_SightBlockLinesIterator (mapx, mapy);
		if (walked == 0)
		{
sightcounts[1]++;
			return false;	// early out
		}

		if ((kLinked && walked == -1) || (mapxstep | mapystep) == 0)
			break;

		switch ((((yintercept >> FRACBITS) == mapy) << 1) | ((xintercept >> FRACBITS) == mapx))
		{
		case 0:		// neither xintercept nor yintercept match!
sightcounts[5]++;
			// Continuing won't make things any better, so we might as well stop right here
			if (kLinked) return false;
			count = 100;
			break;

		case 1:		// xintercept matches
			xintercept += xstep;
			mapy += mapystep;
			if (mapy == yt2)
				mapystep = 0;
			break;

		case 2:		// yintercept matches
			yintercept += ystep;
			mapx += mapxstep;
			if (mapx == xt2)
				mapxstep = 0;
			break;

		case 3:		// xintercept and yintercept both match
			sightcounts[4]++;
			// The trace is exiting a block through its corner. Not only does the block
			// being entered need to be checked (which will happen when this loop
			// continues), but the other two blocks adjacent to the corner also need to
			// be checked.
			if (!P_SightBlockLinesIterator (mapx + mapxstep, mapy) ||
				!P_SightBlockLinesIterator (mapx, mapy + mapystep))
			{
sightcounts[1]++;
				return false;
			}
			xintercept += xstep;
			yintercept += ystep;
			mapx += mapxstep;
			mapy += mapystep;
			if (mapx == xt2)
				mapxstep = 0;
			if (mapy == yt2)
				mapystep = 0;
			break;
		}
	}


//
// couldn't early out, so go through the sorted list
//
sightcounts[2]++;

	const bool seen = P_SightTraverseIntercepts ( );
	// [Doruk-Aksoy] uzdoom: a walk a line ended only looked for more portals, and a look in another group than the seen thing's says nothing of it.
	if (kLinked && (walked == -1 || seeingthing->Sector->PortalGroup != portalgroup)) return false;
	return seen;
}

/*
=====================
=
= P_CheckSight
=
= Returns true if a straight line between t1 and t2 is unobstructed
= look from eyes of t1 to any part of t2
=
= killough 4/20/98: cleaned up, made to use new LOS struct
=
=====================
*/

// [Doruk-Aksoy] uzdoom P_CheckSight's looks on a level with linked portals: the straight one, then those its portals led to, each in its own group.
static bool P_SightThroughGroups (const AActor *t1, const AActor *t2, int flags)
{
	if (!P_GroupsJoined (t1->Sector->PortalGroup, t2->Sector->PortalGroup)) return false;	// no portal leads there, so no look does
	// [Doruk-Aksoy] The straight look meets no portal outside the cells between the two, so where those hold none the plain look says it all, and nothing of another group is seen.
	const bool same = t1->Sector->PortalGroup == t2->Sector->PortalGroup;
	const fixedvec3 at = t2->PosRelative (t1);
	FBoundingBox between (t1->x, t1->y, 0);
	between.AddToBox (at.x, at.y);
	if (!P_PortalsInBox (between, false))
	{
		if (same)
		{
			SightCheck<false> plain (t1, t2, flags);
			if (plain.P_SightPathTraverse (t1->x, t1->y, t2->x, t2->y)) return true;	// linked planes only open the way further
			if (P_BetweenLinkedPlanes (t1, t2)) return false;	// and every way to it stays between them
		}
		if (!P_HasSightPlane (t1->Sector) && !P_PortalsInBox (between, true)) return false;
	}
	const fixed_t eye = zx::reversegravity::SightZ (t1);
	fixed_t x = t1->x, y = t1->y;
	sector_t *sec = t1->Sector;
	P_ThroughLinkedPlanes (x, y, eye, sec, true);
	const fixed_t bottom = t2->z - eye;
	const SightTask first = { 0, bottom + t2->height, bottom, -1, sec->PortalGroup };
	sightTasks.Clear ();
	sightTasks.Push (first);
	const fixed_t step = FixedDiv (FRACUNIT, MAX<fixed_t> (FRACUNIT, t1->AproxDistance (t2)));
	for (unsigned i = 0; i < MIN (sightTasks.Size (), MAX_SIGHT_TASKS); i++)
	{
		SightTask task = sightTasks[i];
		if (i > 0) task.frac += step;
		const fixedvec3 from = portals_PosInGroup (t1, task.portalgroup), to = portals_PosInGroup (t2, task.portalgroup);
		SightCheck<true> s (t1, t2, flags, task, i == 0 ? sec : NULL);
		if (s.P_SightPathTraverse (from.x, from.y, to.x, to.y)) return true;
	}
	return false;
}

bool P_CheckSight (const AActor *t1, const AActor *t2, int flags)
{
	SightCycles.Clock();

	bool res;

	assert (t1 != NULL);
	assert (t2 != NULL);
	if (t1 == NULL || t2 == NULL)
	{
		return false;
	}
	// [Doruk-Aksoy] uzdoom: sight checks to a +MVISBLOCKED actor always fail (features/decorate-uzdoom).
	if ((t2->flags8 & MF8_MVISBLOCKED) && !(flags & SF_IGNOREVISIBILITY))
	{
		SightCycles.Unclock();
		return false;
	}

	const sector_t *s1 = t1->Sector;
	const sector_t *s2 = t2->Sector;
	int pnum = int(s1 - sectors) * numsectors + int(s2 - sectors);

//
// check for trivial rejection
//
	if (rejectmatrix != NULL &&
		(rejectmatrix[pnum>>3] & (1 << (pnum & 7))))
	{
sightcounts[0]++;
		res = false;			// can't possibly be connected
		goto done;
	}

//
// check precisely
//
	// [RH] Andy Baker's stealth monsters:
	// Cannot see an invisible object
	// [Doruk-Aksoy] uzdoom: +MINVISIBLE hides an actor from monsters as RF_INVISIBLE does.
	if ((flags & SF_IGNOREVISIBILITY) == 0 && ((t2->renderflags & RF_INVISIBLE) || (t2->flags8 & MF8_MINVISIBLE) || !t2->RenderStyle.IsVisible(t2->alpha)))
	{ // small chance of an attack being made anyway
		if (pr_checksight() > 50)
		{
			res = false;
			goto done;
		}
	}

	// killough 4/19/98: make fake floors and ceilings block monster view

	if (!(flags & SF_IGNOREWATERBOUNDARY))
	{
		if ((s1->GetHeightSec() &&
			((t1->z + t1->height <= s1->heightsec->floorplane.ZatPoint (t1->x, t1->y) &&
			  t2->z >= s1->heightsec->floorplane.ZatPoint (t2->x, t2->y)) ||
			 (t1->z >= s1->heightsec->ceilingplane.ZatPoint (t1->x, t1->y) &&
			  t2->z + t1->height <= s1->heightsec->ceilingplane.ZatPoint (t2->x, t2->y))))
			||
			(s2->GetHeightSec() &&
			 ((t2->z + t2->height <= s2->heightsec->floorplane.ZatPoint (t2->x, t2->y) &&
			   t1->z >= s2->heightsec->floorplane.ZatPoint (t1->x, t1->y)) ||
			  (t2->z >= s2->heightsec->ceilingplane.ZatPoint (t2->x, t2->y) &&
			   t1->z + t2->height <= s2->heightsec->ceilingplane.ZatPoint (t1->x, t1->y)))))
		{
			res = false;
			goto done;
		}
	}

	// An unobstructed LOS is possible.
	// Now look from eyes of t1 to any part of t2.

	validcount++;
	if (portalGroupsActive)	// [Doruk-Aksoy] features/portals
	{
		res = P_SightThroughGroups (t1, t2, flags);
	}
	else
	{
		SightCheck<false> s(t1, t2, flags);
		res = s.P_SightPathTraverse (t1->x, t1->y, t2->x, t2->y);
	}

done:
	SightCycles.Unclock();
	return res;
}

ADD_STAT (sight)
{
	FString out;
	out.Format ("%04.1f ms (%04.1f max), %5d %2d%4d%4d%4d%4d%4d\n",
		SightCycles.TimeMS(), MaxSightCycles.TimeMS(),
		sightcounts[3], sightcounts[0], sightcounts[1], sightcounts[2], sightcounts[3], sightcounts[4], sightcounts[5]);
	return out;
}

void P_ResetSightCounters (bool full)
{
	if (full)
	{
		MaxSightCycles.Reset();
	}
	if (SightCycles.Time() > MaxSightCycles.Time())
	{
		MaxSightCycles = SightCycles;
	}
	SightCycles.Reset();
	memset (sightcounts, 0, sizeof(sightcounts));
}


