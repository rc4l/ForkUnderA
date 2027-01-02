//-----------------------------------------------------------------------------
//
// Copyright 1993-1996 id Software
// Copyright 1994-1996 Raven Software
// Copyright 1998-1998 Chi Hoang, Lee Killough, Jim Flynn, Rand Phares, Ty Halderman
// Copyright 1999-2016 Marisa Heit
// Copyright 2002-2017 Christoph Oelckers
// Copyright 2012-2024 Zandronum Development Team
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see http://www.gnu.org/licenses/
//
//-----------------------------------------------------------------------------
// DESCRIPTION:
//		Movement/collision utility functions,
//		as used by function in p_map.c. 
//		BLOCKMAP Iterator functions,
//		and some PIT_* functions to use for iteration.
//
//-----------------------------------------------------------------------------



#include <stdlib.h>


#include "m_bbox.h"

#include "doomdef.h"
#include "doomstat.h"
#include "p_local.h"
#include "features/portals/portals.h"	// [Doruk-Aksoy] PortalRelocate
#include "features/portals/linkedgroups.h"	// [Doruk-Aksoy] linked portals
#include "unlagged.h"	// [Kaori-Chani] UNLAGGED_BodyPlaced
#include "p_3dmidtex.h"

// State.
#include "r_state.h"
#include "templates.h"
#include "po_man.h"

// [Leo] Zandronum includes
#include "v_text.h"
#include "sv_main.h"
#include "features/gamecopy/actorlists.h"   // [rc4l] NoteActorLists
#include "features/relink-in-place/computation/relink_compute.h"
#include "features/blockmap-filter/cellarrays.h"
#include "features/decorate-uzdoom/clientside.h"   // [Doruk-Aksoy] UZDoom's client-side actors
#include "features/decorate-methods/computation/methods_compute.h"   // [Doruk-Aksoy] RoughMonsterSearch frontonly and fov
#include "features/acs-traces/computation/tracesize_compute.h"   // [Doruk-Aksoy] thick traces
#include "features/fixed64/computation/blockwalk_compute.h"   // [Doruk-Aksoy] ComputeBlockWalk
#include "features/reverse-gravity/reversegravity.h"   // [MGOOOOOO] a reversed actor's ceilings take the floors' fudge
#include <cstddef>

// [Doruk-Aksoy] uzdoom@a8e7a7c9c9: what P_RoughMonsterSearch skips, UZDoom's BlockCheckInfo.
struct RoughSearchInfo
{
	bool onlyseekable;
	bool frontonly;
	double fov;
};

static AActor *RoughBlockCheck (AActor *mo, int index, void *);


//==========================================================================
//
// P_AproxDistance
//
// Gives an estimation of distance (not exact)
// 
//==========================================================================

fixed_t P_AproxDistance (fixed_t dx, fixed_t dy)
{
	dx = abs(dx);
	dy = abs(dy);
	return (dx < dy) ? dx+dy-(dx>>1) : dx+dy-(dy>>1);
}

//==========================================================================
//
// P_InterceptVector
//
// Returns the fractional intercept point along the first divline.
//
//==========================================================================

fixed_t P_InterceptVector (const divline_t *v2, const divline_t *v1)
{
#if 0	// [RH] Use 64 bit ints, so long divlines don't overflow

	SQWORD den = ( ((SQWORD)v1->dy*v2->dx - (SQWORD)v1->dx*v2->dy) >> FRACBITS );
	if (den == 0)
		return 0;		// parallel
	SQWORD num = ((SQWORD)(v1->x - v2->x)*v1->dy + (SQWORD)(v2->y - v1->y)*v1->dx);
	return (fixed_t)(num / den);

#elif 0	// This is the original Doom version

	fixed_t 	frac;
	fixed_t 	num;
	fixed_t 	den;

	den = FixedMul (v1->dy>>8,v2->dx) - FixedMul(v1->dx>>8,v2->dy);

	if (den == 0)
		return 0;
	//	I_Error ("P_InterceptVector: parallel");
	
	num =
		FixedMul ( (v1->x - v2->x)>>8 ,v1->dy )
		+FixedMul ( (v2->y - v1->y)>>8, v1->dx );

	frac = FixedDiv (num , den);

	return frac;

#else	// optimized version of the float debug version. A lot faster on modern systens.


	double frac;
	double num;
	double den;

	// There's no need to divide by FRACUNIT here.
	// At the end both num and den will contain a factor 
	// 1/(FRACUNIT*FRACUNIT) so they'll cancel each other out.
	double v1x = (double)v1->x;
	double v1y = (double)v1->y;
	double v1dx = (double)v1->dx;
	double v1dy = (double)v1->dy;
	double v2x = (double)v2->x;
	double v2y = (double)v2->y;
	double v2dx = (double)v2->dx;
	double v2dy = (double)v2->dy;
		
	den = v1dy*v2dx - v1dx*v2dy;

	if (den == 0)
		return 0;		// parallel
	
	num = (v1x - v2x)*v1dy + (v2y - v1y)*v1dx;
	frac = num / den;

	return FLOAT2FIXED(frac);
#endif
}


//==========================================================================
//
// P_LineOpening
//
// Sets opentop and openbottom to the window
// through a two sided line.
//
//==========================================================================

void P_LineOpening (FLineOpening &open, AActor *actor, const line_t *linedef, 
					fixed_t x, fixed_t y, fixed_t refx, fixed_t refy, int flags)
{
	open.topffloor = open.bottomffloor = NULL;
	open.lowfloorthroughportal = false;
	if (!(flags & FFCF_ONLY3DFLOORS))
	{
		sector_t *front, *back;
		fixed_t fc, ff, bc, bf;

		if (linedef->sidedef[1] == NULL)
		{
			// single sided line
			open.range = 0;
			return;
		}

		front = linedef->frontsector;
		back = linedef->backsector;

		fc = front->ceilingplane.ZatPoint (x, y);
		ff = front->floorplane.ZatPoint (x, y);
		bc = back->ceilingplane.ZatPoint (x, y);
		bf = back->floorplane.ZatPoint (x, y);
		if (linedef->flags & ML_PORTALCONNECT) P_OpenLinkedPlanes (open, linedef, x, y, flags, fc, bc, ff, bf);	// [Doruk-Aksoy] features/portals

		/*Printf ("]]]]]] %d %d\n", ff, bf);*/

		// [MGOOOOOO] features/reverse-gravity: which side's plane an actor crossing stands on, the [RH] fudge's choice when it nearly meets the other's; the back test's front b is upstream's.
		auto standOnFront = [&](zx::reversegravity::OpeningSide side) {
			return side == zx::reversegravity::OpeningSide::Front ||
				(side == zx::reversegravity::OpeningSide::ActorsSide && !P_PointOnLineSide (refx, refy, linedef));
		};

		// [MGOOOOOO] features/reverse-gravity: a reversed actor stands on the ceilings, so it takes the fudge there as others take it on floors.
		if (actor != NULL && zx::reversegravity::Reversed (actor))
		{
			const bool frontTop = standOnFront (zx::reversegravity::ComputeOpeningSide (refx == FIXED_MIN, -fc.Raw(), -bc.Raw(),
				(front->ceilingplane.a | front->ceilingplane.b) == 0, (back->ceilingplane.a | front->ceilingplane.b) == 0));
			open.topsec = frontTop ? front : back;
			open.top = frontTop ? fc : bc;
		}
		else
		{
			open.topsec = fc < bc? front : back;
			open.top = fc < bc ? fc : bc;
		}
		open.ceilingpic = open.topsec->GetTexture(sector_t::ceiling);

		// [RH] fudge a bit for actors that are moving across lines
		// bordering a slope/non-slope that meet on the floor. Note
		// that imprecisions in the plane equation mean there is a
		// good chance that even if a slope and non-slope look like
		// they line up, they won't be perfectly aligned.
		const bool usefront = standOnFront (zx::reversegravity::ComputeOpeningSide (refx == FIXED_MIN, ff.Raw(), bf.Raw(),
			(front->floorplane.a | front->floorplane.b) == 0, (back->floorplane.a | front->floorplane.b) == 0));

		if (usefront)
		{
			open.bottom = ff;
			open.bottomsec = front;
			open.floorpic = front->GetTexture(sector_t::floor);
			open.lowfloor = bf;
		}
		else
		{
			open.bottom = bf;
			open.bottomsec = back;
			open.floorpic = back->GetTexture(sector_t::floor);
			open.lowfloor = ff;
		}
		if (linedef->flags & ML_PORTALCONNECT)
		{
			open.lowfloor = open.SideFloor(usefront);
			open.lowfloorthroughportal = (usefront ? bf : ff) == LINEOPEN_MIN;
		}
	}
	else
	{ // Dummy stuff to have some sort of opening for the 3D checks to modify
		open.topsec = NULL;
		open.ceilingpic.SetInvalid();
		open.top = FIXED_MAX;
		open.bottomsec = NULL;
		open.floorpic.SetInvalid();
		open.bottom = FIXED_MIN;
		open.lowfloor = FIXED_MAX;
	}

	// Check 3D floors
	if (actor != NULL)
	{
		P_LineOpening_XFloors(open, actor, linedef, x, y, refx, refy, !!(flags & FFCF_3DRESTRICT));
	}

	if (actor != NULL && linedef->frontsector != NULL && linedef->backsector != NULL && 
		linedef->flags & ML_3DMIDTEX)
	{
		open.touchmidtex = P_LineOpening_3dMidtex(actor, linedef, open, !!(flags & FFCF_3DRESTRICT));
	}
	else
	{
		open.abovemidtex = open.touchmidtex = false;
	}

	open.range = open.top - open.bottom;
}


//
// THING POSITION SETTING
//

//==========================================================================
//
// P_UnsetThingPosition
// Unlinks a thing from block map and sectors.
// On each position change, BLOCKMAP and other
// lookups maintaining lists of things inside
// these structures need to be updated.
//
//==========================================================================

void AActor::UnlinkFromWorld ()
{
	sector_list = NULL;
	if (!(flags & MF_NOSECTOR))
	{
		// invisible things don't need to be in sector list
		// unlink from subsector

		// killough 8/11/98: simpler scheme using pointers-to-pointers for prev
		// pointers, allows head node pointers to be treated like everything else
		AActor **prev = sprev;
		AActor  *next = snext;
		zx::gamecopy::NoteActorLists();

		if (prev != NULL)	// prev will be NULL if this actor gets deleted due to cleaning up from a broken savegame
		{
			// [BB] If this condition is not fulfilled, UnlinkFromWorld erroneously has
			// been called twice. Definitely this has to be caused by a bug in the code,
			// nevertheless I don't want this to crash Skulltag. A warning should be
			// sufficient to track down this bug.
			if ( prev != (AActor **)(size_t)0xBeefCafe )
			{
				if ((*prev = next))  // unlink from sector list
					next->sprev = prev;
			}
			else
				Printf ( TEXTCOLOR_RED "Warning: 0xBeefCafe encountered!\n" );

			snext = NULL;
			sprev = (AActor **)(size_t)0xBeefCafe;	// Woo! Bug-catching value!

			// phares 3/14/98
			//
			// Save the sector list pointed to by touching_sectorlist.
			// In P_SetThingPosition, we'll keep any nodes that represent
			// sectors the Thing still touches. We'll add new ones then, and
			// delete any nodes for sectors the Thing has vacated. Then we'll
			// put it back into touching_sectorlist. It's done this way to
			// avoid a lot of deleting/creating for nodes, when most of the
			// time you just get back what you deleted anyway.
			//
			// If this Thing is being removed entirely, then the calling
			// routine will clear out the nodes in sector_list.

			sector_list = touching_sectorlist;
			touching_sectorlist = NULL; //to be restored by P_SetThingPosition
		}
	}
		
	if (!(flags & MF_NOBLOCKMAP))
	{
		// [RH] Unlink from all blocks this actor uses
		FBlockNode *block = this->BlockNode;

		while (block != NULL)
		{
			if (block->NextActor != NULL)
			{
				block->NextActor->PrevActor = block->PrevActor;
			}
			*(block->PrevActor) = block->NextActor;
			FBlockNode *next = block->NextBlock;
			zx::cells::Unlink (block);	// [Doruk-Aksoy] features/blockmap-filter
			block->Release ();
			block = next;
		}
		BlockNode = NULL;
	}
}


//==========================================================================
//
// P_SetThingPosition
// Links a thing into both a block and a subsector based on it's x y.
// Sets thing->sector properly
//
//==========================================================================

void AActor::LinkToWorld (bool buggy)
{
	// link into subsector
	sector_t *sec;

	if (!buggy || numgamenodes == 0)
	{
		sec = P_PointInSector (x, y);
	}
	else
	{
		sec = LinkToWorldForMapThing ();
	}

	LinkToWorld (sec);
	// [Doruk-Aksoy] features/relink-in-place: this sector came from the point, which a relink there would find again.
	if (!buggy || numgamenodes == 0) FuaLinkedAt.byPoint = true;
}

// [RH] Link into every block this actor touches, not just the center one
// [Doruk-Aksoy] features/portals: at a point of a portal group, `elsewhere` when it has or gets nodes in another group's blocks too; kGroups false, where no linked portal is near, builds neither in.
template<bool kGroups>
inline void AActor::LinkToBlocks (fixed_t atx, fixed_t aty, fixed_t linkradius, int group, bool elsewhere, FBlockNode **&alink)
{
	int x1 = GetSafeBlockX(atx - linkradius - bmaporgx);
	int x2 = GetSafeBlockX(atx + linkradius - bmaporgx);
	int y1 = GetSafeBlockY(aty - linkradius - bmaporgy);
	int y2 = GetSafeBlockY(aty + linkradius - bmaporgy);

	if (x1 >= bmapwidth || x2 < 0 || y1 >= bmapheight || y2 < 0) return;	// thing is off the map
	x1 = MAX (0, x1);
	y1 = MAX (0, y1);
	x2 = MIN (bmapwidth - 1, x2);
	y2 = MIN (bmapheight - 1, y2);
	// [Doruk-Aksoy] features/blockmap-filter: whether the actor gets nodes in more than one cell, which the walks hash.
	const bool multicell = (kGroups && elsewhere) || x2 > x1 || y2 > y1;
	for (int y = y1; y <= y2; ++y)
	{
		for (int x = x1; x <= x2; ++x)
		{
			FBlockNode **link = &blocklinks[y*bmapwidth + x];
			FBlockNode *node = FBlockNode::Create (this, x, y, kGroups ? group : -1);

			// Link in to block
			if ((node->NextActor = *link) != NULL)
			{
				(*link)->PrevActor = &node->NextActor;
			}
			node->PrevActor = link;
			*link = node;

			// Link in to actor
			node->PrevBlock = alink;
			node->NextBlock = NULL;
			(*alink) = node;
			alink = &node->NextBlock;
			zx::cells::Link (node, this, multicell);	// [Doruk-Aksoy] features/blockmap-filter
		}
	}
}

// [Doruk-Aksoy] uzdoom: into its own group's blocks, then those of each group its box reaches.
FUA_NOINLINE void AActor::LinkToGroups (fixed_t linkradius, FBlockNode **&alink)
{
	FPortalGroupArray reached;
	P_CollectGroups (reached, Sector, x, y, z, z + height, linkradius);
	LinkToBlocks<true> (x, y, linkradius, -1, reached.Size() > 0, alink);
	for (size_t i = 0; i < reached.Size(); i++)
	{
		const fixedvec3 at = portals_PosInGroup (this, reached.Group(i));
		LinkToBlocks<true> (at.x, at.y, linkradius, reached.Group(i), true, alink);
	}
}

void AActor::LinkToWorld (sector_t *sec)
{
	if (sec == NULL)
	{
		LinkToWorld ();
		return;
	}
	Sector = sec;
	subsector = R_PointInSubsector(x, y);	// this is from the rendering nodes, not the gameplay nodes!

	if ( !(flags & MF_NOSECTOR) )
	{
		// invisible things don't go into the sector links
		// killough 8/11/98: simpler scheme using pointer-to-pointer prev
		// pointers, allows head nodes to be treated like everything else

		AActor **link = &sec->thinglist;
		AActor *next = *link;
		if ((snext = next))
			next->sprev = &snext;
		sprev = link;
		*link = this;
		zx::gamecopy::NoteActorLists();

		// phares 3/16/98
		//
		// If sector_list isn't NULL, it has a collection of sector
		// nodes that were just removed from this Thing.

		// Collect the sectors the object will live in by looking at
		// the existing sector_list and adding new nodes and deleting
		// obsolete ones.

		// When a node is deleted, its sector links (the links starting
		// at sector_t->touching_thinglist) are broken. When a node is
		// added, new sector links are created.
		// [Doruk-Aksoy] features/relink-in-place: client-side NOINTERACTION effects stay out of the sector lists, so the nodes their last link left are freed instead.
		// [Doruk-Aksoy] uzdoom@f7e62a8cd6: a client-side actor joins no sector's list, so no mover or crusher meets it.
		if (!zx::decorateuzdoom::IsClientSide(this) && ComputeJoinsSectorLists((flags5 & MF5_NOINTERACTION) != 0, (NetworkFlags & NETFL_CLIENTSIDEONLY) != 0,
			(flags5 & MF5_MOVEWITHSECTOR) || (flags2 & (MF2_FLOORCLIP | MF2_WINDTHRUST))))
		{
			P_CreateSecNodeList (this, x, y);
		}
		else
		{
			P_DelSeclist (sector_list);
			sector_list = NULL;
			P_DiscardSecnodeReplay ();
		}
		touching_sectorlist = sector_list;	// Attach to thing
		sector_list = NULL;		// clear for next time
    }

	
	// link into blockmap (inert things don't need to be in the blockmap)
	// [Doruk-Aksoy] uzdoom@f7e62a8cd6: nor do client-side ones, which nothing in the world may bump into or find.
	if ( !(flags & MF_NOBLOCKMAP) && !zx::decorateuzdoom::IsClientSide(this) )
	{
		// [MGOOOOOO] Link on the larger of the movement radius and the attack radius so that
		// actors with a widened ProjectilePassRadius are actually visited by attack sweeps
		// that reach beyond their physical radius. This only widens which blocks the actor
		// occupies; every non-attack collision test still gates on the physical radius, so a
		// wide-linked actor is merely considered and then rejected (the old MAXRADIUS role).
		fixed_t linkradius = MAX(radius, GetAttackRadius());
		FBlockNode **alink = &this->BlockNode;
		*alink = NULL;	// a thing off the map keeps none
		if (!P_LinkedNear(Sector, x, y, linkradius)) LinkToBlocks<false> (x, y, linkradius, -1, false, alink);
		else LinkToGroups (linkradius, alink);
	}
	FuaLinkedAt = ZxLinkedAt{ x.Raw(), y.Raw(), radius.Raw(), false, (flags & MF_NOSECTOR) != 0, Sector, subsector };
}

// [Doruk-Aksoy] features/relink-in-place: unlinking and linking at the last link's point leaves every list as it was but for this actor at the head of its sector's things, so that is all this does, with the sector and subsector that link found.
void AActor::RelinkInPlace ()
{
	Sector = static_cast<sector_t *>(FuaLinkedAt.sector);
	subsector = static_cast<subsector_t *>(FuaLinkedAt.subsector);
	if (flags & MF_NOSECTOR) return;
	zx::gamecopy::NoteActorLists();
	if ((*sprev = snext)) snext->sprev = sprev;
	AActor **link = &Sector->thinglist;
	if ((snext = *link)) snext->sprev = &snext;
	sprev = link;
	*link = this;
	P_DiscardSecnodeReplay();
}

//==========================================================================
//
// [RH] LinkToWorldForMapThing
//
// Emulate buggy PointOnLineSide and fix actors that lie on
// lines to compensate for some IWAD maps.
//
//==========================================================================

static int R_PointOnSideSlow (fixed_t x, fixed_t y, node_t *node)
{
	// [RH] This might have been faster than two multiplies and an
	// add on a 386/486, but it certainly isn't on anything newer than that.
	fixed_t	dx;
	fixed_t	dy;
	double	left;
	double	right;

	if (!node->dx)
	{
		if (x <= node->x)
			return node->dy > 0;

		return node->dy < 0;
	}
	if (!node->dy)
	{
		if (y <= node->y)
			return node->dx < 0;

		return node->dx > 0;
	}

	dx = (x - node->x);
	dy = (y - node->y);

	// Try to quickly decide by looking at sign bits.
	if ( (node->dy ^ node->dx ^ dx ^ dy)&0x80000000 )
	{
		if  ( (node->dy ^ dx) & 0x80000000 )
		{
			// (left is negative)
			return 1;
		}
		return 0;
	}

	// we must use doubles here because the fixed point code will produce errors due to loss of precision for extremely short linedefs.
	left = (double)node->dy * (double)dx;
	right = (double)dy * (double)node->dx;

	if (right < left)
	{
		// front side
		return 0;
	}
	// back side
	return 1;
}

sector_t *AActor::LinkToWorldForMapThing ()
{
	node_t *node = gamenodes + numgamenodes - 1;

	do
	{
		// Use original buggy point-on-side test when spawning
		// things at level load so that the map spots in the
		// emerald key room of Hexen MAP01 are spawned on the
		// window ledge instead of the blocking floor in front
		// of it. Why do I consider it buggy? Because a point
		// that lies directly on a line should always be
		// considered as "in front" of the line. The orientation
		// of the line should be irrelevant.
		node = (node_t *)node->children[R_PointOnSideSlow (x, y, node)];
	}
	while (!((size_t)node & 1));

	subsector_t *ssec = (subsector_t *)((BYTE *)node - 1);

	if (flags4 & MF4_FIXMAPTHINGPOS)
	{
		// If the thing is exactly on a line, move it into the subsector
		// slightly in order to resolve clipping issues in the renderer.
		// This check needs to use the blockmap, because an actor on a
		// one-sided line might go into a subsector behind the line, so
		// the line would not be included as one of its subsector's segs.

		int blockx = GetSafeBlockX(x - bmaporgx);
		int blocky = GetSafeBlockY(y - bmaporgy);

		if ((unsigned int)blockx < (unsigned int)bmapwidth &&
			(unsigned int)blocky < (unsigned int)bmapheight)
		{
			int *list;

			for (list = blockmaplump + blockmap[blocky*bmapwidth + blockx] + 1; *list != -1; ++list)
			{
				line_t *ldef = &lines[*list];

				if (ldef->frontsector == ldef->backsector)
				{ // Skip two-sided lines inside a single sector
					continue;
				}
				if (ldef->backsector != NULL)
				{
					if (ldef->frontsector->floorplane == ldef->backsector->floorplane &&
						ldef->frontsector->ceilingplane == ldef->backsector->ceilingplane)
					{ // Skip two-sided lines without any height difference on either side
						continue;
					}
				}

				// Not inside the line's bounding box
				if (x + radius <= ldef->bbox[BOXLEFT]
					|| x - radius >= ldef->bbox[BOXRIGHT]
					|| y + radius <= ldef->bbox[BOXBOTTOM]
					|| y - radius >= ldef->bbox[BOXTOP] )
					continue;

				// Get the exact distance to the line
				divline_t dll, dlv;
				fixed_t linelen = (fixed_t)sqrt((double)((double)ldef->dx*double(ldef->dx) + (double)ldef->dy*double(ldef->dy)));

				P_MakeDivline (ldef, &dll);

				dlv.x = x;
				dlv.y = y;
				dlv.dx = FixedDiv(dll.dy, linelen);
				dlv.dy = -FixedDiv(dll.dx, linelen);

				fixed_t distance = abs(P_InterceptVector(&dlv, &dll));

				if (distance < radius)
				{
					DPrintf ("%s at (%d,%d) lies on %s line %td, distance = %f\n",
						this->GetClass()->TypeName.GetChars(), x>>FRACBITS, y>>FRACBITS, 
						ldef->dx == 0? "vertical" :	ldef->dy == 0? "horizontal" : "diagonal",
						ldef-lines, FIXED2FLOAT(distance));
					angle_t finean = R_PointToAngle2 (0, 0, ldef->dx, ldef->dy);
					if (ldef->backsector != NULL && ldef->backsector == ssec->sector)
					{
						finean += ANGLE_90;
					}
					else
					{
						finean -= ANGLE_90;
					}
					finean >>= ANGLETOFINESHIFT;

					// Get the distance we have to move the object away from the wall
					distance = radius - distance;
					x += FixedMul(distance, finecosine[finean]);
					y += FixedMul(distance, finesine[finean]);
					return P_PointInSector (x, y);
				}
			}
		}
	}

	return ssec->sector;
}

void AActor::SetOrigin (fixed_t ix, fixed_t iy, fixed_t iz)
{
	UnlinkFromWorld ();
	x = ix;
	y = iy;
	z = iz;
	LinkToWorld ();
	floorz = Sector->floorplane.ZatPoint (ix, iy);
	ceilingz = Sector->ceilingplane.ZatPoint (ix, iy);
	P_FindFloorCeiling(this, FFCF_ONLYSPAWNPOS);

	// [BC] Flag this actor as having moved.
	STFlags |= STFL_POSITIONCHANGED;

	// [Kaori-Chani] A player's shots start from no place before a jump, which no walk makes here.
	if (player != NULL && player->mo == this)
		UNLAGGED_BodyPlaced (player);
}

FBlockNode *FBlockNode::FreeBlocks = NULL;

FBlockNode *FBlockNode::Create (AActor *who, int x, int y, int group)
{
	FBlockNode *block;

	if (FreeBlocks != NULL)
	{
		block = FreeBlocks;
		FreeBlocks = block->NextBlock;
	}
	else
	{
		block = new FBlockNode;
	}
	block->BlockIndex = x + y*bmapwidth;
	block->Group = group;
	block->Me = who;
	block->NextActor = NULL;
	block->PrevActor = NULL;
	block->PrevBlock = NULL;
	block->NextBlock = NULL;
	return block;
}

void FBlockNode::Release ()
{
	NextBlock = FreeBlocks;
	FreeBlocks = this;
}

//
// BLOCK MAP ITERATORS
// For each line/thing in the given mapblock,
// call the passed PIT_* function.
// If the function returns false,
// exit with false without checking anything else.
//


//===========================================================================
//
// FBlockLinesIterator
//
//===========================================================================
extern polyblock_t **PolyBlockMap;

FBlockLinesIterator::FBlockLinesIterator(int _minx, int _miny, int _maxx, int _maxy, bool keepvalidcount)
{
	if (!keepvalidcount) validcount++;
	minx = _minx;
	maxx = _maxx;
	miny = _miny;
	maxy = _maxy;
	Reset();
}

FBlockLinesIterator::FBlockLinesIterator(const FBoundingBox &box)
{
	validcount++;
	maxy = GetSafeBlockY(box.Top() - bmaporgy);
	miny = GetSafeBlockY(box.Bottom() - bmaporgy);
	maxx = GetSafeBlockX(box.Right() - bmaporgx);
	minx = GetSafeBlockX(box.Left() - bmaporgx);
	Reset();
}


//===========================================================================
//
// FBlockLinesIterator :: StartBlock
//
//===========================================================================

void FBlockLinesIterator::StartBlock(int x, int y) 
{ 
	curx = x; 
	cury = y; 
	if (x >= 0 && y >= 0 && x < bmapwidth && y <bmapheight)
	{
		int offset = y*bmapwidth + x;
		polyLink = PolyBlockMap? PolyBlockMap[offset] : NULL;
		polyIndex = 0;

		// There is an extra entry at the beginning of every block.
		// Apparently, id had originally intended for it to be used
		// to keep track of things, but the final code does not do that.
		list = blockmaplump + *(blockmap + offset) + 1;
	}
	else
	{
		// invalid block
		list = NULL;
		polyLink = NULL;
	}
}

//===========================================================================
//
// FBlockLinesIterator :: Next
//
//===========================================================================

line_t *FBlockLinesIterator::Next()
{
	while (true)
	{
		while (polyLink != NULL)
		{
			if (polyLink->polyobj)
			{
				if (polyIndex == 0)
				{
					if (polyLink->polyobj->validcount == validcount)
					{
						polyLink = polyLink->next;
						continue;
					}
					polyLink->polyobj->validcount = validcount;
				}

				line_t *ld = polyLink->polyobj->Linedefs[polyIndex];

				if (++polyIndex >= (int)polyLink->polyobj->Linedefs.Size())
				{
					polyLink = polyLink->next;
					polyIndex = 0;
				}

				if (ld->validcount == validcount)
				{
					continue;
				}
				else
				{
					ld->validcount = validcount;
					return ld;
				}
			}
			else polyLink = polyLink->next;
		}

		if (list != NULL)
		{
			while (*list != -1)
			{
				line_t *ld = &lines[*list];

				list++;
				if (ld->validcount != validcount)
				{
					ld->validcount = validcount;
					return ld;
				}
			}
		}

		if (++curx > maxx)
		{
			curx = minx;
			if (++cury > maxy) return NULL;
		}
		StartBlock(curx, cury);
	}
}

//===========================================================================
//
// FBlockThingsIterator :: FBlockThingsIterator
//
//===========================================================================

// [rc4l] The DynHash(0) initializers were removed: TArray(0) still calls
// M_Malloc, so every iterator paid a malloc+free pair even though most
// blocks fit in FixedHash and never touch DynHash. Dense blocks now lease a
// hash block from a shared pool (returned by the destructor), so grown
// capacity survives across iterators instead of being reallocated for every
// crowded collision check. This is one of the hottest object constructions
// in the sim, so both halves matter in mass-actor storms.

TArray<TArray<FBlockThingsIterator::HashEntry> *> FBlockThingsIterator::DynHashPool;

FBlockThingsIterator::FBlockThingsIterator()
{
	minx = maxx = 0;
	miny = maxy = 0;
	DynHash = NULL;
	ClearHash();
	block = NULL;
}

FBlockThingsIterator::FBlockThingsIterator(int _minx, int _miny, int _maxx, int _maxy)
{
	minx = _minx;
	maxx = _maxx;
	miny = _miny;
	maxy = _maxy;
	DynHash = NULL;
	ClearHash();
	Reset();
}

FBlockThingsIterator::FBlockThingsIterator(const FBoundingBox &box)
{
	DynHash = NULL;
	maxy = GetSafeBlockY(box.Top() - bmaporgy);
	miny = GetSafeBlockY(box.Bottom() - bmaporgy);
	maxx = GetSafeBlockX(box.Right() - bmaporgx);
	minx = GetSafeBlockX(box.Left() - bmaporgx);
	ClearHash();
	Reset();
}

void FBlockThingsIterator::Restart(const FBoundingBox &box)
{
	FuaCompact = false;
	maxy = GetSafeBlockY(box.Top() - bmaporgy);
	miny = GetSafeBlockY(box.Bottom() - bmaporgy);
	maxx = GetSafeBlockX(box.Right() - bmaporgx);
	minx = GetSafeBlockX(box.Left() - bmaporgx);
	Reset();
}

//===========================================================================
//
// FBlockThingsIterator :: ClearHash
//
//===========================================================================

void FBlockThingsIterator::ClearHash()
{
	clearbuf(Buckets, countof(Buckets), -1);
	NumFixedHash = 0;
	if (DynHash != NULL)
		DynHash->Clear();
}

FBlockThingsIterator::~FBlockThingsIterator()
{
	if (DynHash != NULL)
	{
		DynHash->Clear();
		DynHashPool.Push(DynHash);
		DynHash = NULL;
	}
}

//===========================================================================
//
// FBlockThingsIterator :: StartBlock
//
//===========================================================================

void FBlockThingsIterator::StartBlock(int x, int y) 
{ 
	curx = x; 
	cury = y; 
	if (x >= 0 && y >= 0 && x < bmapwidth && y <bmapheight)
	{
		block = blocklinks[y*bmapwidth + x];
		// [Doruk-Aksoy] features/blockmap-filter: the cell's array, read from its head at the back.
		if (FuaCompact)
		{
			FuaCell = &zx::cells::Things(y*bmapwidth + x);
			FuaPos = (int)FuaCell->size() - 1;
		}
	}
	else
	{
		// invalid block
		block = NULL;
		FuaCell = NULL;
		FuaPos = -1;
	}
}

//===========================================================================
//
// FBlockThingsIterator :: SwitchBlock
//
//===========================================================================

void FBlockThingsIterator::SwitchBlock(int x, int y)
{
	minx = maxx = x;
	miny = maxy = y;
	StartBlock(x, y);
}

//===========================================================================
//
// FBlockThingsIterator :: Next
//
//===========================================================================

// [Doruk-Aksoy] features/blockmap-filter: adds an actor that spans blocks to the checked ones, or says false when it already is.
bool FBlockThingsIterator::FuaHashAdd(AActor *me)
{
	HashEntry *entry;
	int i;
	size_t hash = ((size_t)me >> 3) % countof(Buckets);
	for (i = Buckets[hash]; i >= 0; )
	{
		entry = GetHashEntry(i);
		if (entry->Actor == me)
		{
			return false;
		}
		i = entry->Next;
	}
	if (NumFixedHash < (int)countof(FixedHash))
	{
		entry = &FixedHash[NumFixedHash];
		entry->Next = Buckets[hash];
		Buckets[hash] = NumFixedHash++;
	}
	else
	{
		if (DynHash == NULL)
		{
			// Lease a block; pooled ones keep their grown capacity.
			if (DynHashPool.Size() > 0)
			{
				DynHash = DynHashPool[DynHashPool.Size() - 1];
				DynHashPool.Delete(DynHashPool.Size() - 1);
			}
			else
			{
				DynHash = new TArray<HashEntry>;
			}
		}
		if (DynHash->Size() == 0 && DynHash->Max() == 0)
		{
			DynHash->Grow(50);
		}
		i = DynHash->Reserve(1);
		entry = &(*DynHash)[i];
		entry->Next = Buckets[hash];
		Buckets[hash] = i + countof(FixedHash);
	}
	entry->Actor = me;
	return true;
}

// [Doruk-Aksoy] features/blockmap-filter: starts P_CheckPosition's walk over the arrays at the cell the lists' walk starts at.
void FBlockThingsIterator::FuaCompactFor(const AActor *mover, fixed_t x, fixed_t y)
{
	FuaMoverRadius = mover->radius.Raw();
	FuaMoverMissile = (mover->flags & MF_MISSILE) != 0;
	FuaMoverX = x;
	FuaMoverY = y;
	FuaCompact = true;
	FuaEpoch = zx::cells::Epoch;
	StartBlock(curx, cury);
}

// [Doruk-Aksoy] features/blockmap-filter: the lists' walk read from the arrays: same cells, same order, same hash, and `block` holding the node the lists' walk would go on from.
AActor *FBlockThingsIterator::FuaNextCompact()
{
	for (;;)
	{
		while (FuaPos >= 0)
		{
			const zx::cells::ThingEntry &e = (*FuaCell)[FuaPos--];
			block = FuaPos >= 0 ? static_cast<FBlockNode *>((*FuaCell)[FuaPos].node) : NULL;
			AActor *me = static_cast<AActor *>(e.actor);
			if (e.multi && !FuaHashAdd(me)) continue;
			if (zx::cells::Missed(e, FuaMoverX.Raw(), FuaMoverY.Raw(), FuaMoverRadius, FuaMoverMissile)) continue;
			return me;
		}
		if (++curx > maxx)
		{
			curx = minx;
			if (++cury > maxy) return NULL;
		}
		StartBlock(curx, cury);
	}
}

AActor *FBlockThingsIterator::Next(bool centeronly)
{
	// [Doruk-Aksoy] features/blockmap-filter: a link or unlink since the walk began hands it to the lists, at the node it holds and with the hash it built.
	if (FuaCompact)
	{
		if (zx::cells::Epoch == FuaEpoch && !centeronly) return FuaNextCompact();
		FuaCompact = false;
	}
	for (;;)
	{
		while (block != NULL)
		{
			AActor *me = block->Me;
			FBlockNode *mynode = block;

			block = block->NextActor;
			// Don't recheck things that were already checked
			if (mynode->NextBlock == NULL && mynode->PrevBlock == &me->BlockNode)
			{ // This actor doesn't span blocks, so we know it can only ever be checked once.
				return me;
			}
			if (centeronly)
			{
				// Block boundaries for compatibility mode
				fixed_t blockleft = (curx << MAPBLOCKSHIFT) + bmaporgx;
				fixed_t blockright = blockleft + MAPBLOCKSIZE;
				fixed_t blockbottom = (cury << MAPBLOCKSHIFT) + bmaporgy;
				fixed_t blocktop = blockbottom + MAPBLOCKSIZE;

				// only return actors with the center in this block
				if (me->x >= blockleft && me->x < blockright &&
					me->y >= blockbottom && me->y < blocktop)
				{
					return me;
				}
			}
			else
			{
				if (!FuaHashAdd(me)) continue;	// I've already been checked. Skip to the next actor.
				return me;
			}
		}

		if (++curx > maxx)
		{
			curx = minx;
			if (++cury > maxy) return NULL;
		}
		StartBlock(curx, cury);
	}
}


//===========================================================================
//
// FPathTraverse :: Intercepts
//
//===========================================================================

TArray<intercept_t> FPathTraverse::intercepts(128);


//===========================================================================
//
// FPathTraverse :: AddLineIntercepts.
// Looks for lines in the given block
// that intercept the given trace
// to add to the intercepts list.
//
// A line is crossed if its endpoints
// are on opposite sides of the trace.
//
//===========================================================================

void FPathTraverse::AddLineIntercepts(int bx, int by)
{
	FBlockLinesIterator it(bx, by, bx, by, true);
	line_t *ld;

	while ((ld = it.Next()))
	{
		int 				s1;
		int 				s2;
		fixed_t 			frac;
		divline_t			dl;

		// avoid precision problems with two routines
		if ( trace.dx > FRACUNIT*16
			 || trace.dy > FRACUNIT*16
			 || trace.dx < -FRACUNIT*16
			 || trace.dy < -FRACUNIT*16)
		{
			s1 = P_PointOnDivlineSide (ld->v1->x, ld->v1->y, &trace);
			s2 = P_PointOnDivlineSide (ld->v2->x, ld->v2->y, &trace);
		}
		else
		{
			s1 = P_PointOnLineSide (trace.x, trace.y, ld);
			s2 = P_PointOnLineSide (trace.x+trace.dx, trace.y+trace.dy, ld);
		}
		
		if (s1 == s2) continue;	// line isn't crossed
		
		// hit the line
		P_MakeDivline (ld, &dl);
		frac = P_InterceptVector (&trace, &dl);

		if (frac < startfrac || ld == skipline) continue;	// behind source
			
		intercept_t newintercept;

		newintercept.frac = frac;
		newintercept.isaline = true;
		newintercept.done = false;
		newintercept.d.line = ld;
		intercepts.Push (newintercept);
	}
}


//===========================================================================
//
// FPathTraverse :: AddThingIntercepts
//
//===========================================================================

void FPathTraverse::AddThingIntercepts (int bx, int by, FBlockThingsIterator &it, bool compatible)
{
	AActor *thing;

	it.SwitchBlock(bx, by);
	while ((thing = it.Next(compatible)))
	{
		int numfronts = 0;
		divline_t line;
		int i;

		// [MGOOOOOO] Attack traces test against the actor's attack radius (ProjectilePassRadius);
		// everything else keeps using the physical movement radius.
		fixed_t thingradius = usePassWidth ? thing->GetAttackRadius() : thing->radius;

		// [MGOOOOOO] features/hitshape: an attack trace meets a polygon hit shape at its faces, or with compatible where it passes level with its centre.
		const int hitsides = usePassWidth ? thing->GetAttackSides() : zx::hitshape::kHitSidesBox;
		// [Doruk-Aksoy] features/acs-traces: a thick trace meets the shape grown by its pad, where it is first entered across the ground.
		// [Doruk-Aksoy] features/portals: so does one past a portal, at the portal when that is inside the shape.
		if (padRadius > 0 || (startfrac > 0 && !compatible))
		{
			const zx::acstraces::PadSpan span = zx::acstraces::ComputePaddedSpan(double((trace.x - thing->x).Raw()), double((trace.y - thing->y).Raw()),
				double(trace.dx.Raw()), double(trace.dy.Raw()), double(thingradius.Raw()), hitsides, double(padRadius.Raw()));
			const double begin = FIXED2DBL(startfrac);
			if (span.hit && span.exit >= begin && span.enter <= 1.0)
			{
				intercept_t newintercept;
				newintercept.frac = FLOAT2FIXED(span.enter > begin ? span.enter : begin);
				newintercept.isaline = false;
				newintercept.done = false;
				newintercept.d.thing = thing;
				intercepts.Push (newintercept);
			}
			continue;
		}
		if (hitsides > zx::hitshape::kHitSidesBox)
		{
			const zx::hitshape::HitMeet meet = zx::hitshape::ComputeHitTraceMeet(double((trace.x - thing->x).Raw()), double((trace.y - thing->y).Raw()),
				double(trace.dx.Raw()), double(trace.dy.Raw()), double(thingradius.Raw()), hitsides, compatible);
			if (meet.hit && FLOAT2FIXED(meet.frac) >= startfrac)
			{
				intercept_t newintercept;
				newintercept.frac = FLOAT2FIXED(meet.frac);
				newintercept.isaline = false;
				newintercept.done = false;
				newintercept.d.thing = thing;
				intercepts.Push (newintercept);
			}
			continue;
		}

		if (!compatible)
		{
			// [RH] Don't check a corner to corner crossection for hit.
			// Instead, check against the actual bounding box (but not if compatibility optioned.)

			// There's probably a smarter way to determine which two sides
			// of the thing face the trace than by trying all four sides...
			for (i = 0; i < 4; ++i)
			{
				switch (i)
				{
				case 0:		// Top edge
					line.x = thing->x + thingradius;
					line.y = thing->y + thingradius;
					line.dx = -thingradius * 2;
					line.dy = 0;
					break;

				case 1:		// Right edge
					line.x = thing->x + thingradius;
					line.y = thing->y - thingradius;
					line.dx = 0;
					line.dy = thingradius * 2;
					break;

				case 2:		// Bottom edge
					line.x = thing->x - thingradius;
					line.y = thing->y - thingradius;
					line.dx = thingradius * 2;
					line.dy = 0;
					break;

				case 3:		// Left edge
					line.x = thing->x - thingradius;
					line.y = thing->y + thingradius;
					line.dx = 0;
					line.dy = thingradius * -2;
					break;
				}
				// Check if this side is facing the trace origin
				if (P_PointOnDivlineSide (trace.x, trace.y, &line) == 0)
				{
					numfronts++;

					// If it is, see if the trace crosses it
					if (P_PointOnDivlineSide (line.x, line.y, &trace) !=
						P_PointOnDivlineSide (line.x + line.dx, line.y + line.dy, &trace))
					{
						// It's a hit
						fixed_t frac = P_InterceptVector (&trace, &line);
						if (frac < 0)
						{ // behind source
							continue;
						}

						intercept_t newintercept;
						newintercept.frac = frac;
						newintercept.isaline = false;
						newintercept.done = false;
						newintercept.d.thing = thing;
						intercepts.Push (newintercept);
						continue;
					}
				}
			}

			// If none of the sides was facing the trace, then the trace
			// must have started inside the box, so add it as an intercept.
			if (numfronts == 0)
			{
				intercept_t newintercept;
				newintercept.frac = 0;
				newintercept.isaline = false;
				newintercept.done = false;
				newintercept.d.thing = thing;
				intercepts.Push (newintercept);
			}
		}
		else
		{
			// Old code for compatibility purposes
			fixed_t 		x1, y1, x2, y2;
			int 			s1, s2;
			divline_t		dl;
			fixed_t 		frac;
				
			bool tracepositive = (trace.dx ^ trace.dy)>0;
						
			// check a corner to corner crossection for hit
			if (tracepositive)
			{
				x1 = thing->x - thingradius;
				y1 = thing->y + thingradius;

				x2 = thing->x + thingradius;
				y2 = thing->y - thingradius;
			}
			else
			{
				x1 = thing->x - thingradius;
				y1 = thing->y - thingradius;

				x2 = thing->x + thingradius;
				y2 = thing->y + thingradius;
			}
			
			s1 = P_PointOnDivlineSide (x1, y1, &trace);
			s2 = P_PointOnDivlineSide (x2, y2, &trace);

			if (s1 != s2)
			{
				dl.x = x1;
				dl.y = y1;
				dl.dx = x2-x1;
				dl.dy = y2-y1;
				
				frac = P_InterceptVector (&trace, &dl);

				if (frac >= startfrac)
				{
					intercept_t newintercept;
					newintercept.frac = frac;
					newintercept.isaline = false;
					newintercept.done = false;
					newintercept.d.thing = thing;
					intercepts.Push (newintercept);
				}
			}
		}
	}
}


//===========================================================================
//
// FPathTraverse :: Next
// 
//===========================================================================

// [Doruk-Aksoy] features/acs-traces: a thick trace's things from every block its pad reaches, one hash so each is met once.
void FPathTraverse::AddPaddedThingIntercepts(FBlockThingsIterator &it)
{
	// [Doruk-Aksoy] A unit more than the pad, for a start nudged off a block line and the blocks' edges.
	const double pad = double((padRadius + FRACUNIT).Raw());
	const std::vector<zx::acstraces::BlockRun> runs = zx::acstraces::ComputePaddedBlockRuns(double(trace.x.Raw()), double(trace.y.Raw()),
		double(trace.dx.Raw()), double(trace.dy.Raw()), pad, double(bmaporgx.Raw()), double(bmaporgy.Raw()), double(MAPBLOCKSIZE.Raw()), bmapwidth, bmapheight);
	for (const zx::acstraces::BlockRun &run : runs)
		for (int by = run.by0; by <= run.by1; ++by)
			AddThingIntercepts(run.bx, by, it, false);
}

intercept_t *FPathTraverse::Next()
{
	intercept_t *in = NULL;

	fixed_t dist = FIXED_MAX;
	for (unsigned scanpos = intercept_index; scanpos < intercepts.Size (); scanpos++)
	{
		intercept_t *scan = &intercepts[scanpos];
		if (scan->frac < dist && !scan->done)
		{
			dist = scan->frac;
			in = scan;
		}
	}
	
	if (dist > maxfrac || in == NULL) return NULL;	// checked everything in range			
	in->done = true;
	return in;
}

//===========================================================================
//
// FPathTraverse
// Traces a line from x1,y1 to x2,y2,
//
//===========================================================================

FPathTraverse::FPathTraverse (fixed_t x1, fixed_t y1, fixed_t x2, fixed_t y2, int flags, bool usePassWidth, fixed_t padRadius, fixed_t startfrac)
{
	this->usePassWidth = usePassWidth;
	this->padRadius = padRadius;
	this->startfrac = startfrac;
	skipline = NULL;
	intercept_index = intercepts.Size();
		
	if ( ((x1-bmaporgx)&(MAPBLOCKSIZE-1)) == 0)
		x1 += FRACUNIT; // don't side exactly on a line
	
	if ( ((y1-bmaporgy)&(MAPBLOCKSIZE-1)) == 0)
		y1 += FRACUNIT; // don't side exactly on a line

	trace.x = x1;
	trace.y = y1;
	if (flags & PT_DELTA)
	{
		trace.dx = x2;
		trace.dy = y2;
	}
	else
	{
		trace.dx = x2 - x1;
		trace.dy = y2 - y1;
	}

	Walk(flags);
}

bool FPathTraverse::PortalRelocate(const intercept_t *in, int flags, FPortalPos &pos)
{
	if (!in->isaline || !P_LinePortalPassable(in->d.line)) return false;
	if (P_PointOnLineSide(trace.x, trace.y, in->d.line) == 1) return false;

	const FLinePortal &portal = *P_GetLinePortal(in->d.line);
	const zx::portaltable::PortalMove move = P_LinePortalMove(portal);
	const FPortalPos start = P_ThroughPortal(move, { trace.x, trace.y, 0, 0 });
	const FPortalPos end = P_ThroughPortal(move, { trace.x + trace.dx, trace.y + trace.dy, 0, 0 });
	pos = P_ThroughPortal(move, pos);
	trace.x = start.x;
	trace.y = start.y;
	trace.dx = end.x - start.x;
	trace.dy = end.y - start.y;
	WalkOn(flags, in->frac, portal.mDestination);
	return true;
}

void FPathTraverse::PortalRelocate(const fixedvec2 &displacement, int flags, fixed_t frac)
{
	trace.x += displacement.x;
	trace.y += displacement.y;
	WalkOn(flags, frac, NULL);
}

void FPathTraverse::WalkOn(int flags, fixed_t frac, const line_t *line)
{
	startfrac = frac;
	skipline = line;
	intercepts.Resize(intercept_index);
	Walk(flags);
}

void FPathTraverse::Walk(int flags)
{
	// [Doruk-Aksoy] features/acs-traces: a thick trace takes its things from the blocks its pad reaches once the line's are walked.
	const bool padded = padRadius > 0;
	int 		count;

	validcount++;
	const fixed_t fromx = trace.x + FixedMul(trace.dx, startfrac), fromy = trace.y + FixedMul(trace.dy, startfrac);

	// [Doruk-Aksoy] features/fixed64: at full width, since an end past 32768 units from the blockmap's origin was cut to 32 bits and the trace found nothing.
	const zx::BlockWalk walk = zx::ComputeBlockWalk((fromx - bmaporgx).Raw(), (fromy - bmaporgy).Raw(),
		(trace.x + trace.dx - bmaporgx).Raw(), (trace.y + trace.dy - bmaporgy).Raw());
	const int xt2 = walk.endx, yt2 = walk.endy;
	const int mapxstep = walk.stepx, mapystep = walk.stepy;
	const fixed_t xstep = fixed_t::FromRaw(walk.xstep), ystep = fixed_t::FromRaw(walk.ystep);
	fixed_t xintercept = fixed_t::FromRaw(walk.xintercept), yintercept = fixed_t::FromRaw(walk.yintercept);

	// Step through map blocks.
	// Count is present to prevent a round off error
	// from skipping the break statement.
	int mapx = walk.mapx;
	int mapy = walk.mapy;

	bool compatible = (flags & PT_COMPATIBLE) && (i_compatflags & COMPATF_HITSCAN);
		
	// we want to use one list of checked actors for the entire operation
	FBlockThingsIterator btit;
	for (count = 0 ; count < 100 ; count++)
	{
		if (flags & PT_ADDLINES)
		{
			AddLineIntercepts(mapx, mapy);
		}
		
		if ((flags & PT_ADDTHINGS) && !padded)
		{
			AddThingIntercepts(mapx, mapy, btit, compatible);
		}
				
		if (mapx == xt2 && mapy == yt2)
		{
			break;
		}

		// [RH] Handle corner cases properly instead of pretending they don't exist.
		switch ((((yintercept >> FRACBITS) == mapy) << 1) | ((xintercept >> FRACBITS) == mapx))
		{
		case 0:		// neither xintercept nor yintercept match!
			count = 100;	// Stop traversing, because somebody screwed up.
			break;

		case 1:		// xintercept matches
			xintercept += xstep;
			mapy += mapystep;
			break;

		case 2:		// yintercept matches
			yintercept += ystep;
			mapx += mapxstep;
			break;

		case 3:		// xintercept and yintercept both match
			// The trace is exiting a block through its corner. Not only does the block
			// being entered need to be checked (which will happen when this loop
			// continues), but the other two blocks adjacent to the corner also need to
			// be checked.
			if (!compatible)
			{
				if (flags & PT_ADDLINES)
				{
					AddLineIntercepts(mapx + mapxstep, mapy);
					AddLineIntercepts(mapx, mapy + mapystep);
				}
				
				if ((flags & PT_ADDTHINGS) && !padded)
				{
					AddThingIntercepts(mapx + mapxstep, mapy, btit, false);
					AddThingIntercepts(mapx, mapy + mapystep, btit, false);
				}
				xintercept += xstep;
				yintercept += ystep;
				mapx += mapxstep;
				mapy += mapystep;
			}
			else
			{
				count = 100; //	Doom originally did not handle this case so do the same in compatibility mode.
			}
			break;
		}
	}
	if ((flags & PT_ADDTHINGS) && padded)
	{
		AddPaddedThingIntercepts(btit);
	}
	maxfrac = FRACUNIT;
}

FPathTraverse::~FPathTraverse()
{
	intercepts.Resize(intercept_index);
}


//===========================================================================
//
// P_RoughMonsterSearch
//
// Searches though the surrounding mapblocks for monsters/players
//		distance is in MAPBLOCKUNITS
//===========================================================================

AActor *P_RoughMonsterSearch (AActor *mo, int distance, bool onlyseekable, bool frontonly, double fov)
{
	RoughSearchInfo info = { onlyseekable, frontonly, fov };
	return P_BlockmapSearch (mo, distance, RoughBlockCheck, &info);
}

AActor *P_BlockmapSearch (AActor *mo, int distance, AActor *(*check)(AActor*, int, void *), void *params)
{
	int blockX;
	int blockY;
	int startX, startY;
	int blockIndex;
	int firstStop;
	int secondStop;
	int thirdStop;
	int finalStop;
	int count;
	AActor *target;

	startX = GetSafeBlockX(mo->x-bmaporgx);
	startY = GetSafeBlockY(mo->y-bmaporgy);
	validcount++;
	
	if (startX >= 0 && startX < bmapwidth && startY >= 0 && startY < bmapheight)
	{
		if ( (target = check (mo, startY*bmapwidth+startX, params)) )
		{ // found a target right away
			return target;
		}
	}
	for (count = 1; count <= distance; count++)
	{
		blockX = clamp (startX-count, 0, bmapwidth-1);
		blockY = clamp (startY-count, 0, bmapheight-1);

		blockIndex = blockY*bmapwidth+blockX;
		firstStop = startX+count;
		if (firstStop < 0)
		{
			continue;
		}
		if (firstStop >= bmapwidth)
		{
			firstStop = bmapwidth-1;
		}
		secondStop = startY+count;
		if (secondStop < 0)
		{
			continue;
		}
		if (secondStop >= bmapheight)
		{
			secondStop = bmapheight-1;
		}
		thirdStop = secondStop*bmapwidth+blockX;
		secondStop = secondStop*bmapwidth+firstStop;
		firstStop += blockY*bmapwidth;
		finalStop = blockIndex;		

		// Trace the first block section (along the top)
		for (; blockIndex <= firstStop; blockIndex++)
		{
			if ( (target = check (mo, blockIndex, params)) )
			{
				return target;
			}
		}
		// Trace the second block section (right edge)
		for (blockIndex--; blockIndex <= secondStop; blockIndex += bmapwidth)
		{
			if ( (target = check (mo, blockIndex, params)) )
			{
				return target;
			}
		}		
		// Trace the third block section (bottom edge)
		for (blockIndex -= bmapwidth; blockIndex >= thirdStop; blockIndex--)
		{
			if ( (target = check (mo, blockIndex, params)) )
			{
				return target;
			}
		}
		// Trace the final block section (left edge)
		for (blockIndex++; blockIndex > finalStop; blockIndex -= bmapwidth)
		{
			if ( (target = check (mo, blockIndex, params)) )
			{
				return target;
			}
		}
	}
	return NULL;	
}

//===========================================================================
//
// RoughBlockCheck
//
//===========================================================================

static AActor *RoughBlockCheck (AActor *mo, int index, void *param)
{
	const RoughSearchInfo *info = static_cast<const RoughSearchInfo *>(param);
	FBlockNode *link;
	const double yaw = mo->angle * (360. / 4294967296.);

	for (link = blocklinks[index]; link != NULL; link = link->NextActor)
	{
		if (link->Me != mo)
		{
			if (info->onlyseekable && !mo->CanSeek(link->Me))
			{
				continue;
			}
			// [Doruk-Aksoy] uzdoom@a8e7a7c9c9: frontonly keeps one side of the searcher's frontline, fov an arc of its facing.
			if (info->frontonly && !zx::decoratemethods::ComputeRoughFrontKeeps(FIXED2DBL(mo->Vec2To(link->Me).x), FIXED2DBL(mo->Vec2To(link->Me).y), yaw))
			{
				continue;
			}
			if (info->fov > 0 && !zx::decoratemethods::ComputeInFov(mo->AngleTo(link->Me) * (360. / 4294967296.), yaw, info->fov))
			{
				continue;
			}
			if (mo->IsOkayToAttack (link->Me))
			{
				return link->Me;
			}
		}
	}
	return NULL;
}
