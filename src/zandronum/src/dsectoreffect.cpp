//-----------------------------------------------------------------------------
//
// Copyright 1993-1996 id Software
// Copyright 1999-2016 Marisa Heit
// Copyright 2002-2016 Christoph Oelckers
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
//		Base class for effects on sectors.
//		[RH] Created this class hierarchy.
//
//-----------------------------------------------------------------------------

#include "dsectoreffect.h"
#include "gi.h"
#include "p_local.h"
#include "p_3dmidtex.h"
#include "r_data/r_interpolate.h"
#include "statnums.h"
#include "farchive.h"
#include "features/net-snapshot/movers.h"   // [Kaori-Chani] MoverDiscardsAttachedVeto
#include "features/line-specials/computation/movers_compute.h"   // [Doruk-Aksoy] ComputeCrushStopsMove

IMPLEMENT_CLASS (DSectorEffect)

DSectorEffect::DSectorEffect ()
: DThinker(STAT_SECTOREFFECT)
{
	m_Sector = NULL;
}

void DSectorEffect::Destroy()
{
	if (m_Sector)
	{
		if (m_Sector->floordata == this)
		{
			m_Sector->floordata = NULL;
		}
		if (m_Sector->ceilingdata == this)
		{
			m_Sector->ceilingdata = NULL;
		}
		if (m_Sector->lightingdata == this)
		{
			m_Sector->lightingdata = NULL;
		}
	}
	Super::Destroy();
}

DSectorEffect::DSectorEffect (sector_t *sector)
{
	m_Sector = sector;
}

void DSectorEffect::Serialize (FArchive &arc)
{
	Super::Serialize (arc);
	arc << m_Sector;
}

IMPLEMENT_POINTY_CLASS (DMover)
	DECLARE_POINTER(interpolation)
END_POINTERS

DMover::DMover ()
{
}

DMover::DMover (sector_t *sector)
	: DSectorEffect (sector)
{
	interpolation = NULL;
}

void DMover::Destroy()
{
	StopInterpolation();
	Super::Destroy();
}

void DMover::Serialize (FArchive &arc)
{
	Super::Serialize (arc);
	arc << interpolation;
}

void DMover::StopInterpolation(bool force)
{
	if (interpolation != NULL)
	{
		interpolation->DelRef(force);
		interpolation = NULL;
	}
}



IMPLEMENT_CLASS (DMovingFloor)

DMovingFloor::DMovingFloor ()
{
}

DMovingFloor::DMovingFloor (sector_t *sector)
	: DMover (sector)
{
	sector->floordata = this;
	interpolation = sector->SetInterpolation(sector_t::FloorMove, true);
}

IMPLEMENT_CLASS (DMovingCeiling)

DMovingCeiling::DMovingCeiling ()
{
}

DMovingCeiling::DMovingCeiling (sector_t *sector)
	: DMover (sector)
{
	sector->ceilingdata = this;
	interpolation = sector->SetInterpolation(sector_t::CeilingMove, true);
}

// [Doruk-Aksoy] uzdoom@4f02fc2837: crushed says whether a linked sector or 3D midtexture was blocked, unless a client discarded that veto.
bool DMover::MoveAttached(int crush, fixed_t move, int floorOrCeiling, bool resetfailed, bool *crushed)
{
	if (crushed != NULL)
		*crushed = false;
	// [Kaori-Chani] features/net-snapshot: a client discards this veto as it discards
	// P_ChangeSector's, so a rollback here cannot hold its mover back.
	if (!P_Scroll3dMidtex(m_Sector, crush, move, !!floorOrCeiling))
	{
		const bool discarded = resetfailed && zx::netsnapshot::MoverDiscardsAttachedVeto( );
		if (crushed != NULL && !discarded)
			*crushed = true;
		if (resetfailed && !discarded)
		{
			P_Scroll3dMidtex(m_Sector, crush, -move, !!floorOrCeiling);
			return false;
		}
	}
	if (!P_MoveLinkedSectors(m_Sector, crush, move, !!floorOrCeiling, "mover"))
	{
		const bool discarded = resetfailed && zx::netsnapshot::MoverDiscardsAttachedVeto( );
		if (crushed != NULL && !discarded)
			*crushed = true;
		if (resetfailed && !discarded)
		{
			P_MoveLinkedSectors(m_Sector, crush, -move, !!floorOrCeiling, "revert");
			P_Scroll3dMidtex(m_Sector, crush, -move, !!floorOrCeiling);
			return false;
		}
	}
	return true;
}

//
// Move a plane (floor or ceiling) and check for crushing
// [RH] Crush specifies the actual amount of crushing damage inflictable.
//		(Use -1 to prevent it from trying to crush)
//		dest is the desired d value for the plane
// [Doruk-Aksoy] uzdoom@4f02fc2837: a Doom crusher's linked sectors and 3D midtextures crush as it does instead of stopping it, and its last step keeps a move that lands on its destination.
//
DMover::EResult DMover::MovePlane (fixed_t speed, fixed_t dest, int crush,
								   int floorOrCeiling, int direction, bool hexencrush)
{
	bool	 	flag;
	fixed_t 	lastpos;
	fixed_t		movedest;
	fixed_t		move;
	bool		blocked = false;
	bool		stopMoving;
	//fixed_t		destheight;	//jff 02/04/98 used to keep floors/ceilings
							// from moving thru each other

	// [BC] Flag this sector's height as changed, so we can tell new clients that connect the
	// new height.
	m_Sector->floorOrCeiling = floorOrCeiling;
	if ( floorOrCeiling == 0 )
		m_Sector->bFloorHeightChange = true;
	else
		m_Sector->bCeilingHeightChange = true;

	switch (floorOrCeiling)
	{
	case 0:
		// FLOOR
		lastpos = m_Sector->floorplane.d;
		switch (direction)
		{
		case -1:
			// DOWN
			movedest = m_Sector->floorplane.GetChangedHeight (-speed);
			if (movedest >= dest)
			{
				move = m_Sector->floorplane.HeightDiff (lastpos, dest);

				if (!MoveAttached(crush, move, 0, true)) return pastdest;

				m_Sector->floorplane.d = dest;
				flag = P_ChangeSector (m_Sector, crush,(int)( move), 0, false);
				if (flag)
				{
					m_Sector->floorplane.d = lastpos;
					P_ChangeSector (m_Sector, crush,(int)( -move), 0, true);
					MoveAttached(crush, -move, 0, false);
				}
				else
				{
					m_Sector->ChangePlaneTexZ(sector_t::floor, move);
					m_Sector->AdjustFloorClip ();
				}
				return pastdest;
			}
			else
			{
				if (!MoveAttached(crush, -speed, 0, true, &blocked)) return crushed;

				m_Sector->floorplane.d = movedest;

				flag = P_ChangeSector (m_Sector, crush,(int)( -speed), 0, false);
				if (flag)
				{
					m_Sector->floorplane.d = lastpos;
					P_ChangeSector (m_Sector, crush,(int)( speed), 0, true);
					MoveAttached(crush, speed, 0, false);
					return crushed;
				}
				else
				{
					m_Sector->ChangePlaneTexZ(sector_t::floor, m_Sector->floorplane.HeightDiff (lastpos));
					m_Sector->AdjustFloorClip ();
					if (blocked)
						return crushed;
				}
			}
			break;

		case 1:
			// UP
			// jff 02/04/98 keep floor from moving thru ceilings
			// [RH] not so easy with arbitrary planes
			//destheight = (dest < m_Sector->ceilingheight) ? dest : m_Sector->ceilingheight;
			if ((m_Sector->ceilingplane.a | m_Sector->ceilingplane.b |
				 m_Sector->floorplane.a | m_Sector->floorplane.b) == 0 &&
				(!(i_compatflags2 & COMPATF2_FLOORMOVE) && -dest > m_Sector->ceilingplane.d))
			{
				dest = -m_Sector->ceilingplane.d;
			}

			movedest = m_Sector->floorplane.GetChangedHeight (speed);

			if (movedest <= dest)
			{
				stopMoving = zx::linespecials::ComputeCrushStopsMove(crush, hexencrush, true, movedest == dest);
				move = m_Sector->floorplane.HeightDiff (lastpos, dest);

				if (!MoveAttached(crush, move, 0, stopMoving)) return pastdest;

				m_Sector->floorplane.d = dest;

				flag = P_ChangeSector (m_Sector, crush,(int)( move), 0, false);
				if (flag && stopMoving)
				{
					m_Sector->floorplane.d = lastpos;
					P_ChangeSector (m_Sector, crush,(int)( -move), 0, true);
					MoveAttached(crush, -move, 0, false);
				}
				else
				{
					m_Sector->ChangePlaneTexZ(sector_t::floor, move);
					m_Sector->AdjustFloorClip ();
				}
				return pastdest;
			}
			else
			{
				stopMoving = zx::linespecials::ComputeCrushStopsMove(crush, hexencrush, false, false);
				if (!MoveAttached(crush, speed, 0, stopMoving, &blocked)) return crushed;

				m_Sector->floorplane.d = movedest;

				// COULD GET CRUSHED
				flag = P_ChangeSector (m_Sector, crush,(int)( speed), 0, false);
				if (flag)
				{
					if (!stopMoving)
					{
						m_Sector->ChangePlaneTexZ(sector_t::floor, m_Sector->floorplane.HeightDiff (lastpos));
						m_Sector->AdjustFloorClip ();
						return crushed;
					}
					m_Sector->floorplane.d = lastpos;
					P_ChangeSector (m_Sector, crush,(int)( -speed), 0, true);
					MoveAttached(crush, -speed, 0, false);
					return crushed;
				}
				m_Sector->ChangePlaneTexZ(sector_t::floor, m_Sector->floorplane.HeightDiff (lastpos));
				m_Sector->AdjustFloorClip ();
				if (blocked)
					return crushed;
			}
			break;
		}
		break;

	  case 1:
		// CEILING
		lastpos = m_Sector->ceilingplane.d;
		switch (direction)
		{
		case -1:
			// DOWN
			// jff 02/04/98 keep ceiling from moving thru floors
			// [RH] not so easy with arbitrary planes
			//destheight = (dest > m_Sector->floorheight) ? dest : m_Sector->floorheight;
			if ((m_Sector->ceilingplane.a | m_Sector->ceilingplane.b |
				 m_Sector->floorplane.a | m_Sector->floorplane.b) == 0 &&
				(!(i_compatflags2 & COMPATF2_FLOORMOVE) && dest < -m_Sector->floorplane.d))
			{
				dest = -m_Sector->floorplane.d;
			}
			movedest = m_Sector->ceilingplane.GetChangedHeight (-speed);
			if (movedest <= dest)
			{
				stopMoving = zx::linespecials::ComputeCrushStopsMove(crush, hexencrush, true, movedest == dest);
				move = m_Sector->ceilingplane.HeightDiff (lastpos, dest);

				if (!MoveAttached(crush, move, 1, stopMoving)) return pastdest;

				m_Sector->ceilingplane.d = dest;
				flag = P_ChangeSector (m_Sector, crush,(int)( move), 1, false);

				if (flag && stopMoving)
				{
					m_Sector->ceilingplane.d = lastpos;
					P_ChangeSector (m_Sector, crush,(int)( -move), 1, true);
					MoveAttached(crush, -move, 1, false);
				}
				else
				{
					m_Sector->ChangePlaneTexZ(sector_t::ceiling, move);
				}
				return pastdest;
			}
			else
			{
				stopMoving = zx::linespecials::ComputeCrushStopsMove(crush, hexencrush, false, false);
				if (!MoveAttached(crush, -speed, 1, stopMoving, &blocked)) return crushed;

				m_Sector->ceilingplane.d = movedest;

				// COULD GET CRUSHED
				flag = P_ChangeSector (m_Sector, crush,(int)( -speed), 1, false);
				if (flag)
				{
					if (!stopMoving)
					{
						m_Sector->ChangePlaneTexZ(sector_t::ceiling, m_Sector->ceilingplane.HeightDiff (lastpos));
						return crushed;
					}
					m_Sector->ceilingplane.d = lastpos;
					P_ChangeSector (m_Sector, crush,(int)( speed), 1, true);
					MoveAttached(crush, speed, 1, false);
					return crushed;
				}
				m_Sector->ChangePlaneTexZ(sector_t::ceiling, m_Sector->ceilingplane.HeightDiff (lastpos));
				if (blocked)
					return crushed;
			}
			break;

		case 1:
			// UP
			movedest = m_Sector->ceilingplane.GetChangedHeight (speed);
			if (movedest >= dest)
			{
				move = m_Sector->ceilingplane.HeightDiff (lastpos, dest);

				if (!MoveAttached(crush, move, 1, true)) return pastdest;

				m_Sector->ceilingplane.d = dest;

				flag = P_ChangeSector (m_Sector, crush,(int)( move), 1, false);
				if (flag)
				{
					// [Doruk-Aksoy] uzdoom@4f02fc2837: put back by the move's opposite, where this put it back by the move again.
					m_Sector->ceilingplane.d = lastpos;
					P_ChangeSector (m_Sector, crush,(int)( -move), 1, true);
					MoveAttached(crush, -move, 1, false);
				}
				else
				{
					m_Sector->ChangePlaneTexZ(sector_t::ceiling, move);
				}
				return pastdest;
			}
			else
			{
				if (!MoveAttached(crush, speed, 1, true, &blocked)) return crushed;

				m_Sector->ceilingplane.d = movedest;

				flag = P_ChangeSector (m_Sector, crush,(int)( speed), 1, false);
				if (flag)
				{
					m_Sector->ceilingplane.d = lastpos;
					P_ChangeSector (m_Sector, crush,(int)( -speed), 1, true);
					MoveAttached(crush, -speed, 1, false);
					return crushed;
				}
				m_Sector->ChangePlaneTexZ(sector_t::ceiling, m_Sector->ceilingplane.HeightDiff (lastpos));
				if (blocked)
					return crushed;
			}
			break;
		}
		break;

	}
	return ok;
}
