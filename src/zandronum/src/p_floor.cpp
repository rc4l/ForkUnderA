//-----------------------------------------------------------------------------
//
// Copyright 1993-1996 id Software
// Copyright 1994-1996 Raven Software
// Copyright 1998-1998 Chi Hoang, Lee Killough, Jim Flynn, Rand Phares, Ty Halderman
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
//		Floor animation: raising stairs.
//
//-----------------------------------------------------------------------------

#include "doomdef.h"
#include "p_local.h"
#include "p_lnspec.h"
#include "s_sound.h"
#include "s_sndseq.h"
#include "doomstat.h"
#include "r_state.h"
#include "tables.h"
#include "farchive.h"
#include "p_3dmidtex.h"
#include "r_data/r_interpolate.h"
// [BB] New #includes.
#include "cl_demo.h"
#include "features/net-snapshot/movers.h"	// [Kaori-Chani] the capture and its holds
#include "features/net-snapshot/capture.h"	// [Kaori-Chani] MoverServerStops
#include "features/line-specials/computation/movers_compute.h"	// [Doruk-Aksoy] stair flags and crush
#include "features/interpolation/computation/retire_compute.h"	// [MGOOOOOO] ComputeFloorInstant
#include "network.h"
#include "sv_commands.h"
#include "features/net-replication/mapstate.h"
#include "features/autocompat/autocompat.h"	// [rc4l] TransferredSpecial

//==========================================================================
//
//
//
//==========================================================================

inline FArchive &operator<< (FArchive &arc, DFloor::EFloor &type)
{
	BYTE val = (BYTE)type;
	arc << val;
	type = (DFloor::EFloor)val;
	return arc;
}

//==========================================================================
//
//
//
//==========================================================================

void P_FloorSoundSector (sector_t *sec)
{
	if (sec->seqType >= 0)
	{
		SN_StartSequence (sec, CHAN_FLOOR, sec->seqType, SEQ_PLATFORM, 0);
	}
	else if (sec->SeqName != NAME_None)
	{
		SN_StartSequence (sec, CHAN_FLOOR, sec->SeqName, 0);
	}
	else
	{
		SN_StartSequence (sec, CHAN_FLOOR, "Floor", 0);
	}
}


//==========================================================================
//
// FLOORS
//
//==========================================================================

IMPLEMENT_CLASS (DFloor)

DFloor::DFloor ()
{
}

void DFloor::Serialize (FArchive &arc)
{
	Super::Serialize (arc);
	arc << m_Type
		<< m_Crush
		<< m_Direction
		<< m_NewSpecial
		<< m_Texture
		<< m_FloorDestDist
		<< m_Speed
		<< m_ResetCount;
	// [Doruk-Aksoy] Whole from 4553 on; before, an int's raw low 32 bits.
	if (SaveVersion >= 4553)
		arc << m_OrgDist;
	else
	{
		int orgDist = 0;
		arc << orgDist;
		m_OrgDist = fixed_t::FromRaw(orgDist);
	}
	arc << m_Delay
		<< m_PauseTime
		<< m_StepTime
		<< m_PerStepTime
		<< m_Hexencrush
		// [BC]
		<< m_FloorID;
}

//==========================================================================
// [BC]
void DElevator::UpdateToClient( ULONG ulClient )
{
	SERVERCOMMANDS_DoElevator( m_Type, m_Sector,(LONG)( m_Speed), m_Direction,(LONG)( m_FloorDestDist),(LONG)( m_CeilingDestDist), m_ElevatorID, ulClient, SVCF_ONLYTHISCLIENT );
}

// [BC]
LONG DElevator::GetID( void )
{
	return ( m_ElevatorID );
}

// [BC]
void DElevator::SetID( LONG lID )
{
	m_ElevatorID = lID;
}

// [BC]
void DElevator::SetType( EElevator Type )
{
	m_Type = Type;
}

// [BC]
void DElevator::SetSpeed( LONG lSpeed )
{
	m_Speed = lSpeed;
}

// [BC]
void DElevator::SetDirection( LONG lDirection )
{
	m_Direction = lDirection;
}

// [BC]
void DElevator::SetFloorDestDist( LONG lDestDist )
{
	m_FloorDestDist = lDestDist;
}

// [BC]
void DElevator::SetCeilingDestDist( LONG lDestDist )
{
	m_CeilingDestDist = lDestDist;
}

//
// MOVE A FLOOR TO ITS DESTINATION (UP OR DOWN)
//
//==========================================================================

void DFloor::Tick ()
{
	EResult res;

	// [Kaori-Chani] features/net-snapshot: the state this tic starts in.
	SnapCapture( );

	// [RH] Handle resetting stairs
	if (m_Type == buildStair || m_Type == waitStair)
	{
		if (m_ResetCount)
		{
			if (--m_ResetCount == 0)
			{
				m_Type = resetStair;
				m_Direction = (m_Direction > 0) ? -1 : 1;
				m_FloorDestDist = m_OrgDist;
			}
		}
		if (m_PauseTime)
		{
			m_PauseTime--;
			return;
		}
		else if (m_StepTime)
		{
			if (--m_StepTime == 0)
			{
				m_PauseTime = m_Delay;
				m_StepTime = m_PerStepTime;
			}
		}
	}

	if (m_Type == waitStair)
		return;

	// [Kaori-Chani] features/net-snapshot: a plane the server says stalled stays put.
	if ( zx::netsnapshot::MoverHoldsPlane( m_SnapBlocked ))
		return;

	const fixed_t snapWas = m_Sector->floorplane.d;
	res = MoveFloor (m_Speed, m_FloorDestDist, m_Crush, m_Direction, m_Hexencrush);

	// [Kaori-Chani] features/net-snapshot: stalled is crushed with the plane unmoved, since
	// a Doom crush moves on regardless.
	m_SnapBlocked = zx::netsnapshot::MoverPlaneStalled( m_SnapBlocked,
		( res == crushed ) && ( m_Sector->floorplane.d == snapWas ));

	// [BC] If we're in client mode, just move the floor and get out. The server will
	// tell us when it stops.
	if ( NETWORK_InClientMode() )
	{
		return;
	}

	if (res == pastdest)
	{
		// [BC] If the sector has reached its destination, this is probably a good time to verify all the clients
		// have the correct floor/ceiling height for this sector.
		if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		{
			// [Kaori-Chani] features/net-snapshot: a record writes this plane.
			if ( zx::netsnapshot::MoverServerStops( SNAPMV_FLOOR, true ) == false )
			{
				if ( m_Sector->floorOrCeiling == 0 )
					SERVERCOMMANDS_SetSectorFloorPlane( ULONG( m_Sector - sectors ));
				else
					SERVERCOMMANDS_SetSectorCeilingPlane( ULONG( m_Sector - sectors ));
			}
		}

		// [BC] If we're the server, tell clients to stop the floor's sound sequence.
		if ( NETWORK_GetState( ) == NETSTATE_SERVER )
			SERVERCOMMANDS_StopSectorSequence( m_Sector );

		SN_StopSequence (m_Sector, CHAN_FLOOR);

		if (m_Type == buildStair)
		{
			m_Type = waitStair;

			// [BC] Tell clients to change the floor type.
			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
				SERVERCOMMANDS_ChangeFloorType( m_FloorID, m_Type );
		}

		if (m_Type != waitStair || m_ResetCount == 0)
		{
			if (m_Direction == 1)
			{
				switch (m_Type)
				{
				case donutRaise:
				case genFloorChgT:
				case genFloorChg0:
					m_Sector->special = (m_Sector->special & SECRET_MASK) | m_NewSpecial;
					//fall thru
				case genFloorChg:
					m_Sector->SetTexture(sector_t::floor, m_Texture);

					// [BC] Update clients about this flat change.
					if ( NETWORK_GetState( ) == NETSTATE_SERVER )
						zx::netreplication::TouchSector( ULONG( m_Sector - sectors ));

					// [BC] Also, mark this sector as having its flat changed.
					m_Sector->bFlatChange = true;
					break;
				default:
					break;
				}
			}
			else if (m_Direction == -1)
			{
				switch (m_Type)
				{
				case floorLowerAndChange:
				case genFloorChgT:
				case genFloorChg0:
					m_Sector->special = (m_Sector->special & SECRET_MASK) | m_NewSpecial;
					//fall thru
				case genFloorChg:
					m_Sector->SetTexture(sector_t::floor, m_Texture);

					// [BC] Update clients about this flat change.
					if ( NETWORK_GetState( ) == NETSTATE_SERVER )
						zx::netreplication::TouchSector( ULONG( m_Sector - sectors ));

					// [BC] Also, mark this sector as having its flat changed.
					m_Sector->bFlatChange = true;
					break;
				default:
					break;
				}
			}

			m_Sector->floordata = NULL; //jff 2/22/98
			StopInterpolation();

			//jff 2/26/98 implement stair retrigger lockout while still building
			// note this only applies to the retriggerable generalized stairs

			if (m_Sector->stairlock == -2)		// if this sector is stairlocked
			{
				sector_t *sec = m_Sector;
				sec->stairlock = -1;				// thinker done, promote lock to -1

				while (sec->prevsec != -1 && sectors[sec->prevsec].stairlock != -2)
					sec = &sectors[sec->prevsec];	// search for a non-done thinker
				if (sec->prevsec == -1)				// if all thinkers previous are done
				{
					sec = m_Sector;			// search forward
					while (sec->nextsec != -1 && sectors[sec->nextsec].stairlock != -2) 
						sec = &sectors[sec->nextsec];
					if (sec->nextsec == -1)			// if all thinkers ahead are done too
					{
						while (sec->prevsec != -1)	// clear all locks
						{
							sec->stairlock = 0;
							sec = &sectors[sec->prevsec];
						}
						sec->stairlock = 0;
					}
				}
			}

			// [BC] If we're the server, tell clients to destroy the floor.
			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
				SERVERCOMMANDS_DestroyFloor( m_FloorID );

			Destroy ();
		}
	}

	// [Kaori-Chani] features/net-snapshot: the state the tic ended in, unless a Destroy
	// above captured the GONE already.
	if (( ObjectFlags & OF_EuthanizeMe ) == 0 )
		SnapCapture( );
}

// [Kaori-Chani] features/net-snapshot: the GONE, and the only hook that catches a floor
// destroyed outside Tick, such as the map reset's loop.
void DFloor::Destroy ()
{
	SnapCapture( true );
	Super::Destroy();
}

//==========================================================================
//
//
//
//==========================================================================

void DFloor::UpdateToClient( ULONG ulClient )
{
	if ( ( m_Type != buildStair ) && ( m_Type != waitStair ) && ( m_Type != resetStair ) )
		SERVERCOMMANDS_DoFloor( m_Type, m_Sector, m_Direction,(LONG)( m_Speed),(LONG)( m_FloorDestDist), m_Crush, m_Hexencrush, m_FloorID, ulClient, SVCF_ONLYTHISCLIENT );
	else
		SERVERCOMMANDS_BuildStair( m_Type, m_Sector, m_Direction, m_Speed, m_FloorDestDist, m_Crush, m_Hexencrush, m_ResetCount, m_Delay, m_PauseTime, m_StepTime, m_PerStepTime, m_FloorID, ulClient, SVCF_ONLYTHISCLIENT );
	// [Kaori-Chani] features/net-snapshot: one of the two sound commands, never both.
	zx::netsnapshot::MoverSendFloorSound( m_Sector, m_FloorID, ulClient, SVCF_ONLYTHISCLIENT );
}

void DFloor::SetFloorChangeType (sector_t *sec, int change)
{
	m_Texture = sec->GetTexture(sector_t::floor);

	switch (change & 3)
	{
	case 1:
		m_NewSpecial = 0;
		m_Type = DFloor::genFloorChg0;
		break;
	case 2:
		m_Type = DFloor::genFloorChg;
		break;
	case 3:
		m_NewSpecial = sec->special & ~SECRET_MASK;
		m_Type = DFloor::genFloorChgT;
		break;
	}
}

//==========================================================================
//
//
//
//==========================================================================

void DFloor::StartFloorSound ()
{
	P_FloorSoundSector (m_Sector);
}

//==========================================================================
//
//
//
//==========================================================================

DFloor::DFloor (sector_t *sec)
	: DMovingFloor (sec)
{
	// [EP]
	m_FloorID = -1;
}

LONG DFloor::GetID( void )
{
	return ( m_FloorID );
}

void DFloor::SetID( LONG lID )
{
	m_FloorID = lID;
}

DFloor::EFloor DFloor::GetType( void )
{
	return ( m_Type );
}

void DFloor::SetType( DFloor::EFloor Type )
{
	m_Type = Type;
}

LONG DFloor::GetCrush( void )
{
	return ( m_Crush );
}

void DFloor::SetCrush( LONG lCrush )
{
	m_Crush = lCrush;
}

bool DFloor::GetHexencrush( void ) 
{
	return ( m_Hexencrush );
}

void DFloor::SetHexencrush( bool Hexencrush )
{
	m_Hexencrush = Hexencrush;
}

fixed_t DFloor::GetSpeed( void )
{
	return ( m_Speed );
}

void DFloor::SetSpeed( fixed_t Speed )
{
	m_Speed = Speed;
}

LONG DFloor::GetResetCount( void )
{
	return ( m_ResetCount );
}

void DFloor::SetResetCount( LONG lResetCount )
{
	m_ResetCount = lResetCount;
}

fixed_t DFloor::GetOrgDist( void )
{
	return ( m_OrgDist );
}

void DFloor::SetOrgDist( fixed_t OrgDist )
{
	m_OrgDist = OrgDist;
}

LONG DFloor::GetDirection( void )
{
	return ( m_Direction );
}

void DFloor::SetDirection( LONG lDirection )
{
	m_Direction = lDirection;
}

fixed_t DFloor::GetFloorDestDist( void ) 
{
	return ( m_FloorDestDist );
}

void DFloor::SetFloorDestDist( fixed_t FloorDestDist )
{
	m_FloorDestDist = FloorDestDist;
}

int DFloor::GetDelay( void )
{
	return m_Delay;
}

void DFloor::SetDelay( int Delay )
{
	m_Delay = Delay;
}

int DFloor::GetPauseTime( void )
{
	return m_PauseTime;
}

void DFloor::SetPauseTime( int PauseTime )
{
	m_PauseTime = PauseTime;
}

int DFloor::GetStepTime( void )
{
	return m_StepTime;
}

void DFloor::SetStepTime( int StepTime )
{
	m_StepTime = StepTime;
}

int DFloor::GetPerStepTime( void )
{
	return m_PerStepTime;
}

void DFloor::SetPerStepTime( int PerStepTime )
{
	m_PerStepTime = PerStepTime;
}

bool DFloor::StopInterpolationIfInstant ()
{
	if (!zx::interpolation::ComputeFloorInstant<fixed_t>(m_Direction, m_Speed, m_Sector->floorplane.d, m_FloorDestDist))
		return false;
	StopInterpolation(true);
	return true;
}

//==========================================================================
//
// HANDLE FLOOR TYPES
// [RH] Added tag, speed, height, crush, change params.
// This functions starts too many different things.
//
//==========================================================================

bool EV_DoFloor (DFloor::EFloor floortype, line_t *line, int tag,
				 fixed_t speed, fixed_t height, int crush, int change, bool hexencrush, bool hereticlower)
{
	int 		secnum;
	bool 		rtn;
	sector_t*	sec;
	DFloor*		floor;
	fixed_t		ceilingheight;
	fixed_t		newheight;
	vertex_t	*spot, *spot2;

	rtn = false;

	// check if a manual trigger; if so do just the sector on the backside
	FSectorTagIterator it(tag, line);
	while ((secnum = it.Next()) >= 0)
	{
		sec = &sectors[secnum];
		// ALREADY MOVING?	IF SO, KEEP GOING...
		if (sec->PlaneMoving(sector_t::floor))
		{
			continue;
		}
		
		
		// new floor thinker
		rtn = true;
		floor = new DFloor (sec);
		floor->m_Type = floortype;
		// [Doruk-Aksoy] features/line-specials: every type takes the crush, as uzdoom@6f7b83faa1.
		floor->m_Crush = crush;
		floor->m_Hexencrush = hexencrush;
		floor->m_Speed = speed;
		floor->m_ResetCount = 0;				// [RH]
		floor->m_OrgDist = sec->floorplane.d;	// [RH]

		// [BC] Assign the floor's network ID. However, don't do this on the client end.
		if ( NETWORK_GetState() == NETSTATE_SERVER )
			floor->m_FloorID = P_GetFirstFreeFloorID( );

		switch (floortype)
		{
		case DFloor::floorLowerToHighest:
			floor->m_Direction = -1;
			newheight = sec->FindHighestFloorSurrounding (&spot);
			floor->m_FloorDestDist = sec->floorplane.PointToDist (spot, newheight);
			// [RH] DOOM's turboLower type did this. I've just extended it
			//		to be applicable to all LowerToHighest types.
			if (hereticlower || floor->m_FloorDestDist != sec->floorplane.d)
				floor->m_FloorDestDist = sec->floorplane.PointToDist (spot, newheight+height);
			break;

		case DFloor::floorLowerToLowest:
			floor->m_Direction = -1;
			newheight = sec->FindLowestFloorSurrounding (&spot);
			floor->m_FloorDestDist = sec->floorplane.PointToDist (spot, newheight);
			break;

		case DFloor::floorLowerToNearest:
			//jff 02/03/30 support lowering floor to next lowest floor
			floor->m_Direction = -1;
			newheight = sec->FindNextLowestFloor (&spot);
			floor->m_FloorDestDist = sec->floorplane.PointToDist (spot, newheight);
			break;

		case DFloor::floorLowerInstant:
			floor->m_Speed = height;
		case DFloor::floorLowerByValue:
			floor->m_Direction = -1;
			newheight = sec->floorplane.ZatPoint(fixed_t(0), fixed_t(0)) - height;
			floor->m_FloorDestDist = sec->floorplane.PointToDist (0, 0, newheight);
			break;

		case DFloor::floorRaiseInstant:
			floor->m_Speed = height;
		case DFloor::floorRaiseByValue:
			floor->m_Direction = 1;
			newheight = sec->floorplane.ZatPoint(fixed_t(0), fixed_t(0)) + height;
			floor->m_FloorDestDist = sec->floorplane.PointToDist (0, 0, newheight);
			break;

		case DFloor::floorMoveToValue:
			sec->FindHighestFloorPoint (&spot);
			floor->m_FloorDestDist = sec->floorplane.PointToDist (spot, height);
			floor->m_Direction = (floor->m_FloorDestDist > sec->floorplane.d) ? -1 : 1;
			break;

		case DFloor::floorRaiseAndCrushDoom:
			height = 8*FRACUNIT;
			// fall through
		case DFloor::floorRaiseToLowestCeiling:
			// [Doruk-Aksoy] uzdoom@9229146eeb: stops its height below the lowest ceiling, which Generic_Floor's target 4 passes.
			floor->m_Direction = 1;
			newheight = sec->FindLowestCeilingSurrounding (&spot) - height;
			ceilingheight = sec->FindLowestCeilingPoint (&spot2);
			floor->m_FloorDestDist = sec->floorplane.PointToDist (spot, newheight);
			if (sec->floorplane.ZatPointDist (spot2, floor->m_FloorDestDist) > ceilingheight)
				floor->m_FloorDestDist = sec->floorplane.PointToDist (spot2, ceilingheight - height);
			break;

		case DFloor::floorRaiseToHighest:
			floor->m_Direction = 1;
			newheight = sec->FindHighestFloorSurrounding (&spot);
			floor->m_FloorDestDist = sec->floorplane.PointToDist (spot, newheight);
			break;

		case DFloor::floorRaiseToNearest:
			floor->m_Direction = 1;
			newheight = sec->FindNextHighestFloor (&spot);
			floor->m_FloorDestDist = sec->floorplane.PointToDist (spot, newheight);
			break;

		case DFloor::floorRaiseToLowest:
			floor->m_Direction = 1;
			newheight = sec->FindLowestFloorSurrounding (&spot);
			floor->m_FloorDestDist = sec->floorplane.PointToDist (spot, newheight);
			break;

		case DFloor::floorRaiseAndCrush:
			floor->m_Direction = 1;
			newheight = sec->FindLowestCeilingPoint (&spot) - 8*FRACUNIT;
			floor->m_FloorDestDist = sec->floorplane.PointToDist (spot, newheight);
			break;

		case DFloor::floorRaiseToCeiling:
			floor->m_Direction = 1;
			// [Doruk-Aksoy] uzdoom@62afe5f0a9's gap: the height it stops short of the ceiling (Floor_RaiseToCeiling, Generic_Floor target 5).
			newheight = sec->FindLowestCeilingPoint (&spot) - height;
			floor->m_FloorDestDist = sec->floorplane.PointToDist (spot, newheight);
			break;

		case DFloor::floorLowerToLowestCeiling:
			floor->m_Direction = -1;
			newheight = sec->FindLowestCeilingSurrounding (&spot);
			floor->m_FloorDestDist = sec->floorplane.PointToDist (spot, newheight);
			break;

		case DFloor::floorLowerByTexture:
			floor->m_Direction = -1;
			newheight = sec->floorplane.ZatPoint(fixed_t(0), fixed_t(0)) - sec->FindShortestTextureAround ();
			floor->m_FloorDestDist = sec->floorplane.PointToDist (0, 0, newheight);
			break;

		case DFloor::floorLowerToCeiling:
			// [RH] Essentially instantly raises the floor to the ceiling
			floor->m_Direction = -1;
			// [Doruk-Aksoy] Less uzdoom@62afe5f0a9's gap (Floor_ToCeilingInstant, Generic_Floor target 5 going down).
			newheight = sec->FindLowestCeilingPoint (&spot) - height;
			floor->m_FloorDestDist = sec->floorplane.PointToDist (spot, newheight);
			break;

		case DFloor::floorRaiseByTexture:
			floor->m_Direction = 1;
			// [RH] Use P_FindShortestTextureAround from BOOM to do this
			//		since the code is identical to what was here. (Oddly
			//		enough, BOOM preserved the code here even though it
			//		also had this function.)
			newheight = sec->floorplane.ZatPoint(fixed_t(0), fixed_t(0)) + sec->FindShortestTextureAround ();
			floor->m_FloorDestDist = sec->floorplane.PointToDist (0, 0, newheight);
			break;

		case DFloor::floorRaiseAndChange:
			floor->m_Direction = 1;
			newheight = sec->floorplane.ZatPoint(fixed_t(0), fixed_t(0)) + height;
			floor->m_FloorDestDist = sec->floorplane.PointToDist (0, 0, newheight);
			if (line != NULL)
			{
				FTextureID oldpic = sec->GetTexture(sector_t::floor);
				sec->SetTexture(sector_t::floor, line->frontsector->GetTexture(sector_t::floor));

				// [BC] Update clients about this flat change.
				if ( NETWORK_GetState( ) == NETSTATE_SERVER )
					zx::netreplication::TouchSector( ULONG( sec - sectors ));

				// [BC] Also, mark this sector as having its flat changed.
				sec->bFlatChange = true;

				sec->special = zx::autocompat::TransferredSpecial(sec->special, line->frontsector->special);	// [rc4l] uzdoom@c2200d678
			}
			else
			{
				sec->special &= SECRET_MASK;
				sec->NoteChanged();	// [Doruk-Aksoy] features/gamecopy
			}
			break;
		  
		case DFloor::floorLowerAndChange:
			floor->m_Direction = -1;
			newheight = sec->FindLowestFloorSurrounding (&spot);
			floor->m_FloorDestDist = sec->floorplane.PointToDist (spot, newheight);
			floor->m_Texture = sec->GetTexture(sector_t::floor);
			// jff 1/24/98 make sure floor->m_NewSpecial gets initialized
			// in case no surrounding sector is at floordestheight
			// --> should not affect compatibility <--
			floor->m_NewSpecial = sec->special & ~SECRET_MASK; 

			//jff 5/23/98 use model subroutine to unify fixes and handling
			sector_t *modelsec;
			modelsec = sec->FindModelFloorSector (newheight);
			if (modelsec != NULL)
			{
				floor->m_Texture = modelsec->GetTexture(sector_t::floor);
				floor->m_NewSpecial = modelsec->special & ~SECRET_MASK;

				// [BC] Update clients about this flat change.
				if ( NETWORK_GetState( ) == NETSTATE_SERVER )
					zx::netreplication::TouchSector( ULONG( sec - sectors ));

				// [BC] Also, mark this sector as having its flat changed.
				sec->bFlatChange = true;
			}
			break;

		  default:
			break;
		}

		// [BC] If we're the server, tell clients to create the floor.
		if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		{
			SERVERCOMMANDS_DoFloor( floortype, &sectors[secnum], floor->m_Direction,(LONG)( floor->m_Speed),(LONG)( floor->m_FloorDestDist), floor->m_Crush, floor->m_Hexencrush, floor->m_FloorID );
		}

		// Do not interpolate instant movement floors.
		bool silent = false;

		if (floor->StopInterpolationIfInstant())
		{
			// [Graf Zahl]
			// Don't make sounds for instant movement hacks but make an exception for
			// switches that activate their own back side. 
			if (!(i_compatflags & COMPATF_SILENT_INSTANT_FLOORS))
			{
				if (!line || !(line->activation & (SPAC_Use|SPAC_Push)) || line->backsector!=sec)
					silent = true;
			}
		}
		// [Doruk-Aksoy] As UZDoom, the sound starts here alone, so an instant floor stays silent where Zandronum started it on every floor.
		if (!silent)
		{
			floor->StartFloorSound ();
			zx::netsnapshot::MoverSendFloorSound( floor->m_Sector, floor->m_FloorID );
		}

		if (change & 3)
		{
			// [RH] Need to do some transferring
			if (change & 4)
			{
				// Numeric model change
				sector_t *modelsec;

				modelsec = (floortype == DFloor::floorRaiseToLowestCeiling ||
					   floortype == DFloor::floorLowerToLowestCeiling ||
					   floortype == DFloor::floorRaiseToCeiling ||
					   floortype == DFloor::floorLowerToCeiling) ?
					  sec->FindModelCeilingSector (-floor->m_FloorDestDist) :
					  sec->FindModelFloorSector (-floor->m_FloorDestDist);

				if (modelsec != NULL)
				{
					floor->SetFloorChangeType (modelsec, change);

					// [BC] Update clients about this flat change.
					if ( NETWORK_GetState( ) == NETSTATE_SERVER )
						zx::netreplication::TouchSector( ULONG( modelsec - sectors ));
				}
			}
			else if (line)
			{
				// Trigger model change
				floor->SetFloorChangeType (line->frontsector, change);

				// [BC] Update clients about this flat change.
				if ( NETWORK_GetState( ) == NETSTATE_SERVER )
					zx::netreplication::TouchSector( ULONG( sec - sectors ));
			}
		}
	}
	return rtn;
}

//==========================================================================
//
// [Doruk-Aksoy] features/line-specials: P_StopSectorMover
// Stop whatever mover holds a sector's floor or ceiling, as UZDoom's
// Floor_Stop and Ceiling_Stop do, and tell clients to drop it.
//
//==========================================================================

// [Doruk-Aksoy] Each mover class's snapshot record and the legacy command that drops it on a client, an animated door having none.
template<class T> static void P_SendDestroyMover( DSectorEffect *mover, void (*send)( LONG, ULONG, ServerCommandFlags ))
{
	send( static_cast<T *>( mover )->GetID( ), MAXPLAYERS, 0 );
}

static void P_DestroyMoverOnClients( DSectorEffect *mover, BYTE &snapClass )
{
	struct MoverKind { const PClass *cls; BYTE snap; void (*destroy)( DSectorEffect * ); };
	static const MoverKind kinds[] =
	{
		{ RUNTIME_CLASS( DPlat ), SNAPMV_PLAT, []( DSectorEffect *m ) { P_SendDestroyMover<DPlat>( m, SERVERCOMMANDS_DestroyPlat ); } },
		{ RUNTIME_CLASS( DFloor ), SNAPMV_FLOOR, []( DSectorEffect *m ) { P_SendDestroyMover<DFloor>( m, SERVERCOMMANDS_DestroyFloor ); } },
		{ RUNTIME_CLASS( DElevator ), SNAPMV_ELEVATOR, []( DSectorEffect *m ) { P_SendDestroyMover<DElevator>( m, SERVERCOMMANDS_DestroyElevator ); } },
		{ RUNTIME_CLASS( DPillar ), SNAPMV_PILLAR, []( DSectorEffect *m ) { P_SendDestroyMover<DPillar>( m, SERVERCOMMANDS_DestroyPillar ); } },
		{ RUNTIME_CLASS( DCeiling ), SNAPMV_CEILING, []( DSectorEffect *m ) { P_SendDestroyMover<DCeiling>( m, SERVERCOMMANDS_DestroyCeiling ); } },
		{ RUNTIME_CLASS( DDoor ), SNAPMV_DOOR, []( DSectorEffect *m ) { P_SendDestroyMover<DDoor>( m, SERVERCOMMANDS_DestroyDoor ); } },
		{ RUNTIME_CLASS( DAnimatedDoor ), SNAPMV_ANIMDOOR, NULL },
		{ RUNTIME_CLASS( DWaggleBase ), SNAPMV_COUNT, []( DSectorEffect *m ) { P_SendDestroyMover<DWaggleBase>( m, SERVERCOMMANDS_DestroyWaggle ); } },
	};
	snapClass = SNAPMV_COUNT;
	for ( const MoverKind &kind : kinds )
	{
		if ( mover->IsKindOf( kind.cls ) == false )
			continue;
		snapClass = kind.snap;
		if ( kind.destroy != NULL )
			kind.destroy( mover );
		return;
	}
}

void P_StopSectorMover( sector_t *sec, bool ceiling )
{
	DSectorEffect *mover = ceiling ? sec->ceilingdata : sec->floordata;
	if ( mover == NULL )
		return;

	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
	{
		// [BC] If we're stopping, this is probably a good time to verify all the clients
		// have the correct floor/ceiling height for this sector.
		BYTE snapClass;
		const bool floorPlane = ( sec->floordata == mover );
		const bool ceilingPlane = ( sec->ceilingdata == mover );
		P_DestroyMoverOnClients( mover, snapClass );
		// [Kaori-Chani] features/net-snapshot: a record writes this plane.
		if ( zx::netsnapshot::MoverServerStops( snapClass, true ) == false )
		{
			if ( floorPlane )
				SERVERCOMMANDS_SetSectorFloorPlane( ULONG( sec - sectors ));
			if ( ceilingPlane )
				SERVERCOMMANDS_SetSectorCeilingPlane( ULONG( sec - sectors ));
		}
		SERVERCOMMANDS_StopSectorSequence( sec );
	}

	SN_StopSequence( sec, ceiling ? CHAN_CEILING : CHAN_FLOOR );
	mover->Destroy( );
	if ( ceiling )
		sec->ceilingdata = NULL;
	else
		sec->floordata = NULL;
}

//==========================================================================
//
// [RH]
// EV_FloorCrushStop
// Stop a floor from crushing!
//
//==========================================================================

bool EV_FloorCrushStop (int tag, line_t *line)
{
	int secnum;
	// [Doruk-Aksoy] uzdoom@069e4e9b0b: tag 0 stops the line's back sector.
	FSectorTagIterator it(tag, line);
	while ((secnum = it.Next()) >= 0)
	{
		sector_t *sec = sectors + secnum;

		if (sec->floordata && sec->floordata->IsKindOf (RUNTIME_CLASS(DFloor)) &&
			barrier_cast<DFloor *>(sec->floordata)->m_Type == DFloor::floorRaiseAndCrush)
		{
			P_StopSectorMover (sec, false);
		}
	}
	return true;
}

// [Doruk-Aksoy] features/line-specials: UZDoom's Floor_Stop (275) and Ceiling_Stop (276), any mover on the tagged sectors' plane.
bool EV_StopFloor (int tag, line_t *line)
{
	int secnum;
	FSectorTagIterator it(tag, line);
	while ((secnum = it.Next()) >= 0)
		P_StopSectorMover (&sectors[secnum], false);
	return true;
}

bool EV_StopCeiling (int tag, line_t *line)
{
	int secnum;
	FSectorTagIterator it(tag, line);
	while ((secnum = it.Next()) >= 0)
		P_StopSectorMover (&sectors[secnum], true);
	return true;
}

//==========================================================================
//
// BUILD A STAIRCASE!
// [RH] Added stairsize, srcspeed, delay, reset, igntxt, usespecials parameters
//		usespecials holds UZDoom's stair flags (features/line-specials): steps
//		found by their special, kept in "sync", and a crushing first step.
//
//==========================================================================

bool EV_BuildStairs (int tag, DFloor::EStair type, line_t *line,
					 fixed_t stairsize, fixed_t speed, int delay, int reset, int igntxt,
					 int usespecials)
{
	int 				secnum = -1;
	int					osecnum;	//jff 3/4/98 save old loop index
	fixed_t				height;	// [Doruk-Aksoy] whole, where an int wrapped past 32768 units
	fixed_t				stairstep;
	int 				i;
	int 				newsecnum = -1;
	FTextureID			texture;
	int 				ok;
	int					persteptime;
	bool 				rtn = false;
	
	sector_t*			sec;
	sector_t*			tsec = NULL;
	sector_t*			prev = NULL;

	DFloor*				floor;

	if (speed == 0)
		return false;

	persteptime = (int)(FixedDiv (stairsize, speed) >> FRACBITS);

	// check if a manual trigger, if so do just the sector on the backside
	FSectorTagIterator itr(tag, line);
	// The compatibility mode doesn't work with a hashing algorithm.
	// It needs the original linear search method. This was broken in Boom.
	bool compatible = tag != 0 && (i_compatflags & COMPATF_STAIRINDEX);
	while ((secnum = itr.NextCompat(compatible, secnum)) >= 0)
	{
		sec = &sectors[secnum];

		// ALREADY MOVING?	IF SO, KEEP GOING...
		//jff 2/26/98 add special lockout condition to wait for entire
		//staircase to build before retriggering
		if (sec->PlaneMoving(sector_t::floor) || sec->stairlock)
		{
			continue;
		}
		
		// new floor thinker
		rtn = true;
		floor = new DFloor (sec);
		floor->m_Direction = (type == DFloor::buildUp) ? 1 : -1;
		stairstep = stairsize * floor->m_Direction;
		floor->m_Type = DFloor::buildStair;	//jff 3/31/98 do not leave uninited
		floor->m_ResetCount = reset;	// [RH] Tics until reset (0 if never)
		floor->m_OrgDist = sec->floorplane.d;	// [RH] Height to reset to
		// [RH] Set up delay values
		floor->m_Delay = delay;
		floor->m_PauseTime = 0;
		floor->m_StepTime = floor->m_PerStepTime = persteptime;

		// [Doruk-Aksoy] features/line-specials: a crush flag's first step as UZDoom, else Doom's turbo stairs.
		const zx::linespecials::StairCrush firstCrush = zx::linespecials::ComputeStairCrush( usespecials, true, speed == 4*FRACUNIT );
		floor->m_Crush = firstCrush.crush; //jff 2/27/98 fix uninitialized crush field
		floor->m_Hexencrush = firstCrush.hexen;

		floor->m_Speed = speed;
		height = sec->floorplane.ZatPoint(fixed_t(0), fixed_t(0)) + stairstep;
		floor->m_FloorDestDist = sec->floorplane.PointToDist (0, 0, height);

		texture = sec->GetTexture(sector_t::floor);
		osecnum = secnum;				//jff 3/4/98 preserve loop index

		// [BC] Assign the floor's network ID. However, don't do this on the client end.
		if ( NETWORK_GetState() == NETSTATE_SERVER )
			floor->m_FloorID = P_GetFirstFreeFloorID( );

		// [BC] If we're the server, tell clients to create the floor.
		if ( NETWORK_GetState( ) == NETSTATE_SERVER )
			SERVERCOMMANDS_BuildStair( floor->m_Type, &sectors[secnum], floor->m_Direction, floor->m_Speed, floor->m_FloorDestDist, floor->m_Crush, floor->m_Hexencrush, floor->m_ResetCount, floor->m_Delay, floor->m_PauseTime, floor->m_StepTime, floor->m_PerStepTime, floor->m_FloorID );

		// Find next sector to raise
		// 1. Find 2-sided line with same sector side[0] (lowest numbered)
		// 2. Other side is the next sector to raise
		// 3. Unless already moving, or different texture, then stop building
		// [Doruk-Aksoy] uzdoom@63fa01205f: each step is marked, so special-driven stairs never walk back onto one and loop.
		validcount++;
		sec->validcount = validcount;
		do
		{
			ok = 0;

			if (usespecials & zx::linespecials::kStairUseSpecials)
			{
				// [RH] Find the next sector by scanning for Stairs_Special?
				tsec = sec->NextSpecialSector (
						(sec->special & 0xff) == Stairs_Special1 ?
							Stairs_Special2 : Stairs_Special1, NULL, true);

				if ( (ok = (tsec != NULL)) )
				{
					tsec->validcount = validcount;
					height += stairstep;

					// if sector's floor already moving, look for another
					//jff 2/26/98 special lockout condition for retriggering
					if (tsec->PlaneMoving(sector_t::floor) || tsec->stairlock)
					{
						prev = sec;
						sec = tsec;
						continue;
					}
					
				}
				newsecnum = (int)(tsec - sectors);
			}
			else
			{
				for (i = 0; i < sec->linecount; i++)
				{
					if ( !((sec->lines[i])->flags & ML_TWOSIDED) )
						continue;

					tsec = (sec->lines[i])->frontsector;
					newsecnum = (int)(tsec-sectors);

					if (secnum != newsecnum)
						continue;

					tsec = (sec->lines[i])->backsector;
					if (!tsec) continue;	//jff 5/7/98 if no backside, continue
					newsecnum = (int)(tsec - sectors);

					if (!igntxt && tsec->GetTexture(sector_t::floor) != texture)
						continue;

					// Doom bug: Height was changed before discarding the sector as part of the stairs.
					// Needs to be compatibility optioned because some maps (Eternall MAP25) depend on it.
					if (i_compatflags & COMPATF_STAIRINDEX) height += stairstep;

					// if sector's floor already moving, look for another
					//jff 2/26/98 special lockout condition for retriggering
					if (tsec->PlaneMoving(sector_t::floor) || tsec->stairlock)
						continue;

					if (!(i_compatflags & COMPATF_STAIRINDEX)) height += stairstep;

					ok = true;
					break;
				}
			}

			if (ok)
			{
				// jff 2/26/98
				// link the stair chain in both directions
				// lock the stair sector until building complete
				sec->nextsec = newsecnum; // link step to next
				tsec->prevsec = secnum;   // link next back
				tsec->nextsec = -1;       // set next forward link as end
				tsec->stairlock = -2;     // lock the step

				prev = sec;
				sec = tsec;
				secnum = newsecnum;

				// create and initialize a thinker for the next step
				floor = new DFloor (sec);
				floor->StartFloorSound ();
				floor->m_Direction = (type == DFloor::buildUp) ? 1 : -1;
				floor->m_FloorDestDist = sec->floorplane.PointToDist (0, 0, height);
				// [RH] Set up delay values
				floor->m_Delay = delay;
				floor->m_PauseTime = 0;
				floor->m_StepTime = floor->m_PerStepTime = persteptime;

				if (usespecials & zx::linespecials::kStairSync)
				{
					// [RH]
					fixed_t rise = height - sec->CenterFloor();
					floor->m_Speed = Scale (speed, rise, stairstep);
				}
				else
				{
					floor->m_Speed = speed;
				}
				floor->m_Type = DFloor::buildStair;	//jff 3/31/98 do not leave uninited
				//jff 2/27/98 fix uninitialized crush field
				const zx::linespecials::StairCrush stepCrush = zx::linespecials::ComputeStairCrush( usespecials, false, speed == 4*FRACUNIT );
				floor->m_Crush = stepCrush.crush;
				floor->m_Hexencrush = stepCrush.hexen;
				floor->m_ResetCount = reset;	// [RH] Tics until reset (0 if never)
				floor->m_OrgDist = sec->floorplane.d;	// [RH] Height to reset to

				// [BC] Assign the floor's network ID. However, don't do this on the client end.
				if ( NETWORK_GetState() == NETSTATE_SERVER )
					floor->m_FloorID = P_GetFirstFreeFloorID( );

				// [BC] If we're the server, tell clients to create the floor.
				if ( NETWORK_GetState( ) == NETSTATE_SERVER )
				{
					SERVERCOMMANDS_BuildStair( floor->m_Type, &sectors[secnum], floor->m_Direction, floor->m_Speed, floor->m_FloorDestDist, floor->m_Crush, floor->m_Hexencrush, floor->m_ResetCount, floor->m_Delay, floor->m_PauseTime, floor->m_StepTime, floor->m_PerStepTime, floor->m_FloorID );
					zx::netsnapshot::MoverSendFloorSound( floor->m_Sector, floor->m_FloorID );
				}
			}
		} while (ok);
		// [RH] make sure the first sector doesn't point to a previous one, otherwise
		// it can infinite loop when the first sector stops moving.
		sectors[osecnum].prevsec = -1;	
	}
	return rtn;
}

//==========================================================================
//
// [RH] Added pillarspeed and slimespeed parameters
//
//==========================================================================

bool EV_DoDonut (int tag, line_t *line, fixed_t pillarspeed, fixed_t slimespeed)
{
	sector_t*			s1;
	sector_t*			s2;
	sector_t*			s3;
	int 				secnum;
	bool 				rtn;
	int 				i;
	DFloor*				floor;
	vertex_t*			spot;
	fixed_t				height;
		
	rtn = false;

	FSectorTagIterator itr(tag, line);
	while ((secnum = itr.Next()) >= 0)
	{
		s1 = &sectors[secnum];					// s1 is pillar's sector

		// ALREADY MOVING?	IF SO, KEEP GOING...
		if (s1->PlaneMoving(sector_t::floor))
			continue; // safe now, because we check that tag is non-0 in the looping condition [fdari]

		rtn = true;
		s2 = getNextSector (s1->lines[0], s1);	// s2 is pool's sector
		if (!s2)								// note lowest numbered line around
			continue;							// pillar must be two-sided

		// [Doruk-Aksoy] uzdoom@54e0201204: vanilla's donut starts over a moving pool under compat_floormove, and takes any line with a back sector.
		if (!(i_compatflags2 & COMPATF2_FLOORMOVE) && s2->PlaneMoving(sector_t::floor))
			continue;

		for (i = 0; i < s2->linecount; i++)
		{
			if (s2->lines[i]->backsector == NULL ||
				(s2->lines[i]->backsector == s1))
				continue;
			s3 = s2->lines[i]->backsector;
			
			//	Spawn rising slime
			floor = new DFloor (s2);
			floor->m_Type = DFloor::donutRaise;
			floor->m_Crush = -1;
			floor->m_Hexencrush = false;
			floor->m_Direction = 1;
			floor->m_Sector = s2;
			floor->m_Speed = slimespeed;
			floor->m_Texture = s3->GetTexture(sector_t::floor);
			floor->m_NewSpecial = 0;
			height = s3->FindHighestFloorPoint (&spot);
			floor->m_FloorDestDist = s2->floorplane.PointToDist (spot, height);
			floor->StartFloorSound ();
			
			// [BC] Assign the floor's network ID. However, don't do this on the client end.
			if ( NETWORK_GetState() == NETSTATE_SERVER )
				floor->m_FloorID = P_GetFirstFreeFloorID( );

			// [BC] If we're the server, tell clients to create the floor.
			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
			{
				SERVERCOMMANDS_DoFloor( floor->m_Type, floor->m_Sector, floor->m_Direction,(LONG)( floor->m_Speed),(LONG)( floor->m_FloorDestDist), floor->m_Crush, floor->m_Hexencrush, floor->m_FloorID );
				zx::netsnapshot::MoverSendFloorSound( floor->m_Sector, floor->m_FloorID );
			}

			//	Spawn lowering donut-hole
			floor = new DFloor (s1);
			floor->m_Type = DFloor::floorLowerToNearest;
			floor->m_Crush = -1;
			floor->m_Hexencrush = false;
			floor->m_Direction = -1;
			floor->m_Sector = s1;
			floor->m_Speed = pillarspeed;
			height = s3->FindHighestFloorPoint (&spot);
			floor->m_FloorDestDist = s1->floorplane.PointToDist (spot, height);
			floor->StartFloorSound ();

			// [BC] Assign the floor's network ID. However, don't do this on the client end.
			if ( NETWORK_GetState() == NETSTATE_SERVER )
				floor->m_FloorID = P_GetFirstFreeFloorID( );

			// [BC] If we're the server, tell clients to create the floor.
			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
			{
				SERVERCOMMANDS_DoFloor( floor->m_Type, floor->m_Sector, floor->m_Direction,(LONG)( floor->m_Speed),(LONG)( floor->m_FloorDestDist), floor->m_Crush, floor->m_Hexencrush, floor->m_FloorID );
				zx::netsnapshot::MoverSendFloorSound( floor->m_Sector, floor->m_FloorID );
			}

			break;
		}
	}
	return rtn;
}

//==========================================================================
//
// Elevators
//
//==========================================================================

IMPLEMENT_POINTY_CLASS (DElevator)
	DECLARE_POINTER(m_Interp_Floor)
	DECLARE_POINTER(m_Interp_Ceiling)
END_POINTERS

inline FArchive &operator<< (FArchive &arc, DElevator::EElevator &type)
{
	BYTE val = (BYTE)type;
	arc << val;
	type = (DElevator::EElevator)val;
	return arc;
}

DElevator::DElevator ()
{
}

DElevator::DElevator (sector_t *sec)
	: Super (sec)
{
	sec->floordata = this;
	sec->ceilingdata = this;
	m_Interp_Floor = sec->SetInterpolation(sector_t::FloorMove, true);
	m_Interp_Ceiling = sec->SetInterpolation(sector_t::CeilingMove, true);
	// [EP]
	m_ElevatorID = -1;
}

void DElevator::Serialize (FArchive &arc)
{
	Super::Serialize (arc);
	arc << m_Type
		<< m_Direction
		<< m_FloorDestDist
		<< m_CeilingDestDist
		<< m_Speed
		<< m_Interp_Floor
		<< m_Interp_Ceiling
		// [BC]
		<< m_ElevatorID;
}

//==========================================================================
//
//
//
//==========================================================================

void DElevator::Destroy()
{
	// [Kaori-Chani] features/net-snapshot: the GONE, which also catches an elevator
	// destroyed outside Tick, such as the map reset's loop.
	SnapCapture( true );

	if (m_Interp_Ceiling != NULL)
	{
		m_Interp_Ceiling->DelRef();
		m_Interp_Ceiling = NULL;
	}
	if (m_Interp_Floor != NULL)
	{
		m_Interp_Floor->DelRef();
		m_Interp_Floor = NULL;
	}
	Super::Destroy();
}

//==========================================================================
//
// T_MoveElevator()
//
// Move an elevator to it's destination (up or down)
// Called once per tick for each moving floor.
//
// Passed an elevator_t structure that contains all pertinent info about the
// move. See P_SPEC.H for fields.
// No return.
//
// jff 02/22/98 added to support parallel floor/ceiling motion
//
//==========================================================================

void DElevator::Tick ()
{
	EResult res;

	fixed_t oldfloor, oldceiling;

	// [Kaori-Chani] features/net-snapshot: the state this tic starts in.
	SnapCapture( );

	// [Kaori-Chani] features/net-snapshot: an elevator moves both planes together and
	// reverses one if the other is crushed, so its record carries a single stall.
	if ( zx::netsnapshot::MoverHoldsPlane( m_SnapBlocked ))
		return;

	oldfloor = m_Sector->floorplane.d;
	oldceiling = m_Sector->ceilingplane.d;

	if (m_Direction < 0)	// moving down
	{
		res = MoveFloor (m_Speed, m_FloorDestDist, m_Direction);
		if (res == ok || res == pastdest)
		{
			res = MoveCeiling (m_Speed, m_CeilingDestDist, m_Direction);
			if (res == crushed)
			{
				MoveFloor (m_Speed, oldfloor, -m_Direction);
			}
		}
	}
	else // up
	{
		res = MoveCeiling (m_Speed, m_CeilingDestDist, m_Direction);
		if (res == ok || res == pastdest)
		{
			res = MoveFloor (m_Speed, m_FloorDestDist, m_Direction);
			if (res == crushed)
			{
				MoveCeiling (m_Speed, oldceiling, -m_Direction);
			}
		}
	}

	// [Kaori-Chani] features/net-snapshot: a stall rather than a reversal, and here rather
	// than at the tail, which the branch below may reach with this elevator destroyed.
	m_SnapBlocked = zx::netsnapshot::MoverPlaneStalled( m_SnapBlocked, res == crushed );

	// [BC] This is all we need to do in client mode.
	if ( NETWORK_InClientMode() )
	{
		return;
	}

	if (res == pastdest)	// if destination height acheived
	{
		// [BC] If the sector has reached its destination, this is probably a good time to verify all the clients
		// have the correct floor/ceiling height for this sector.
		if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		{
			// [Kaori-Chani] features/net-snapshot: a record writes both planes.
			if ( zx::netsnapshot::MoverServerStops( SNAPMV_ELEVATOR, true ) == false )
			{
				SERVERCOMMANDS_SetSectorFloorPlane( ULONG( m_Sector - sectors ));
				SERVERCOMMANDS_SetSectorCeilingPlane( ULONG( m_Sector - sectors ));
			}
		}

		// [BC] If we're the server, tell clients to play the elevator sound, and then
		// destroy the elevator.
		if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		{
			SERVERCOMMANDS_StopSectorSequence( m_Sector );
			SERVERCOMMANDS_DestroyElevator( m_ElevatorID );
		}

		// make floor stop sound
		SN_StopSequence (m_Sector, CHAN_FLOOR);

		m_Sector->floordata = NULL;		//jff 2/22/98
		m_Sector->ceilingdata = NULL;	//jff 2/22/98
		Destroy ();		// remove elevator from actives
	}

	// [Kaori-Chani] features/net-snapshot: skipped once Destroy has taken the GONE.
	if (( ObjectFlags & OF_EuthanizeMe ) == 0 )
		SnapCapture( );
}

//==========================================================================
//
//
//
//==========================================================================

void DElevator::StartFloorSound ()
{
	P_FloorSoundSector (m_Sector);
}

//==========================================================================
//
// EV_DoElevator
//
// Handle elevator linedef types
//
// Passed the linedef that triggered the elevator and the elevator action
//
// jff 2/22/98 new type to move floor and ceiling in parallel
// [RH] Added speed, tag, and height parameters and new types.
//
//==========================================================================

bool EV_DoElevator (line_t *line, DElevator::EElevator elevtype,
					fixed_t speed, fixed_t height, int tag)
{
	int			secnum;
	bool		rtn;
	sector_t*	sec;
	DElevator*	elevator;
	fixed_t		floorheight, ceilingheight;
	fixed_t		newheight;
	vertex_t*	spot;

	if (!line && (elevtype == DElevator::elevateCurrent))
		return false;

	secnum = -1;
	rtn = false;

	FSectorTagIterator itr(tag, line);

	// act on all sectors with the same tag as the triggering linedef
	while ((secnum = itr.Next()) >= 0)
	{
		sec = &sectors[secnum];
		// If either floor or ceiling is already activated, skip it
		if (sec->PlaneMoving(sector_t::floor) || sec->ceilingdata) //jff 2/22/98
			continue; // the loop used to break at the end if tag were 0, but would miss that step if "continue" occured [FDARI]

		// create and initialize new elevator thinker
		rtn = true;
		elevator = new DElevator (sec);
		elevator->m_Type = elevtype;
		elevator->m_Speed = speed;
		elevator->StartFloorSound ();

		// [BC] Assign the floor's network ID. However, don't do this on the client end.
		if ( NETWORK_InClientMode() == false )
			elevator->m_ElevatorID = P_GetFirstFreeElevatorID( );

		floorheight = sec->CenterFloor ();
		ceilingheight = sec->CenterCeiling ();

		// set up the fields according to the type of elevator action
		switch (elevtype)
		{
		// elevator down to next floor
		case DElevator::elevateDown:
			elevator->m_Direction = -1;
			newheight = sec->FindNextLowestFloor (&spot);
			elevator->m_FloorDestDist = sec->floorplane.PointToDist (spot, newheight);
			newheight += sec->ceilingplane.ZatPoint (spot) - sec->floorplane.ZatPoint (spot);
			elevator->m_CeilingDestDist = sec->ceilingplane.PointToDist (spot, newheight);
			break;

		// elevator up to next floor
		case DElevator::elevateUp:
			elevator->m_Direction = 1;
			newheight = sec->FindNextHighestFloor (&spot);
			elevator->m_FloorDestDist = sec->floorplane.PointToDist (spot, newheight);
			newheight += sec->ceilingplane.ZatPoint (spot) - sec->floorplane.ZatPoint (spot);
			elevator->m_CeilingDestDist = sec->ceilingplane.PointToDist (spot, newheight);
			break;

		// elevator to floor height of activating switch's front sector
		case DElevator::elevateCurrent:
			newheight = line->frontsector->floorplane.ZatPoint (line->v1);
			elevator->m_FloorDestDist = sec->floorplane.PointToDist (line->v1, newheight);
			newheight += sec->ceilingplane.ZatPoint (line->v1) - sec->floorplane.ZatPoint (line->v1);
			elevator->m_CeilingDestDist = sec->ceilingplane.PointToDist (line->v1, newheight);

			elevator->m_Direction =
				elevator->m_FloorDestDist > sec->floorplane.d ? -1 : 1;
			break;

		// [RH] elevate up by a specific amount
		case DElevator::elevateRaise:
			elevator->m_Direction = 1;
			elevator->m_FloorDestDist = sec->floorplane.PointToDist (sec->soundorg[0], sec->soundorg[1], floorheight + height);
			elevator->m_CeilingDestDist = sec->ceilingplane.PointToDist (sec->soundorg[0], sec->soundorg[1], ceilingheight + height);
			break;

		// [RH] elevate down by a specific amount
		case DElevator::elevateLower:
			elevator->m_Direction = -1;
			elevator->m_FloorDestDist = sec->floorplane.PointToDist (sec->soundorg[0], sec->soundorg[1], floorheight - height);
			elevator->m_CeilingDestDist = sec->ceilingplane.PointToDist (sec->soundorg[0], sec->soundorg[1], ceilingheight - height);
			break;
		}

		// [BC] If we're the server, tell clients to create the elevator.
		if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		{
			SERVERCOMMANDS_DoElevator( elevator->m_Type, elevator->m_Sector,(LONG)( elevator->m_Speed), elevator->m_Direction,(LONG)( elevator->m_FloorDestDist),(LONG)( elevator->m_CeilingDestDist), elevator->m_ElevatorID );
			zx::netsnapshot::MoverSendElevatorSound( elevator->m_Sector, elevator->m_ElevatorID );
		}

	}
	return rtn;
}


//==========================================================================
//
// EV_DoChange()
//
// Handle pure change types. These change floor texture and sector type
// by trigger or numeric model without moving the floor.
//
// The linedef causing the change and the type of change is passed
// Returns true if any sector changes
//
// jff 3/15/98 added to better support generalized sector types
// [RH] Added tag parameter.
//
//==========================================================================

bool EV_DoChange (line_t *line, EChange changetype, int tag)
{
	int			secnum;
	bool		rtn;
	sector_t	*sec;
	sector_t	*secm;

	rtn = false;
	// change all sectors with the same tag as the linedef
	FSectorTagIterator it(tag);
	while ((secnum = it.Next()) >= 0)
	{
		sec = &sectors[secnum];
              
		rtn = true;

		// handle trigger or numeric change type
		FTextureID oldpic = sec->GetTexture(sector_t::floor);

		switch(changetype)
		{
		case trigChangeOnly:
			if (line)
			{ // [RH] if no line, no change
				sec->SetTexture(sector_t::floor, line->frontsector->GetTexture(sector_t::floor));
				sec->special = zx::autocompat::TransferredSpecial(sec->special, line->frontsector->special);	// [rc4l] uzdoom@c2200d678

				// [BC] Update clients about this flat change.
				if ( NETWORK_GetState( ) == NETSTATE_SERVER )
					zx::netreplication::TouchSector( ULONG( sec - sectors ));

				// [BC] Also, mark this sector as having its flat changed.
				sec->bFlatChange = true;
			}
			break;
		case numChangeOnly:
			secm = sec->FindModelFloorSector (sec->CenterFloor());
			if (secm)
			{ // if no model, no change
				sec->SetTexture(sector_t::floor, secm->GetTexture(sector_t::floor));
				sec->special = zx::autocompat::TransferredSpecial(sec->special, secm->special);	// [rc4l] uzdoom@c2200d678: a secret stays one, and the model's may join it

				// [BC] Update clients about this flat change.
				if ( NETWORK_GetState( ) == NETSTATE_SERVER )
					zx::netreplication::TouchSector( ULONG( sec - sectors ));

				// [BC] Also, mark this sector as having its flat changed.
				sec->bFlatChange = true;
			}
			break;
		default:
			break;
		}
	}
	return rtn;
}


//==========================================================================
//
//
//
//==========================================================================

IMPLEMENT_POINTY_CLASS (DWaggleBase)
	DECLARE_POINTER(m_Interpolation)
END_POINTERS

IMPLEMENT_CLASS (DFloorWaggle)
IMPLEMENT_CLASS (DCeilingWaggle)

DWaggleBase::DWaggleBase ()
{
}

void DWaggleBase::Serialize (FArchive &arc)
{
	Super::Serialize (arc);
	arc << m_OriginalDist
		<< m_Accumulator
		<< m_AccDelta
		<< m_TargetScale
		<< m_Scale
		<< m_ScaleDelta
		<< m_Ticker
		<< m_State
		<< m_Interpolation
		// [BC]
		<< m_WaggleID;
}

//==========================================================================
//
// WaggleBase
//
//==========================================================================

#define WGLSTATE_EXPAND 1
#define WGLSTATE_STABLE 2
#define WGLSTATE_REDUCE 3

DWaggleBase::DWaggleBase (sector_t *sec)
	: Super (sec)
{
	// [EP]
	m_WaggleID = -1;
}

void DWaggleBase::Destroy()
{
	if (m_Interpolation != NULL)
	{
		m_Interpolation->DelRef();
		m_Interpolation = NULL;
	}
	Super::Destroy();
}

// [BC]
void DWaggleBase::UpdateToClient( ULONG ulClient )
{
	SERVERCOMMANDS_DoWaggle( GetClass( ) == RUNTIME_CLASS( DCeilingWaggle ), m_Sector,(LONG)( m_OriginalDist),(LONG)( m_Accumulator),(LONG)( m_AccDelta),(LONG)( m_TargetScale),(LONG)( m_Scale),(LONG)( m_ScaleDelta), m_Ticker, m_State, m_WaggleID, ulClient, SVCF_ONLYTHISCLIENT );
}

// [BC]
LONG DWaggleBase::GetID( void )
{
	return ( m_WaggleID );
}

// [BC]
void DWaggleBase::SetID( LONG lID )
{
	m_WaggleID = lID;
}

// [BC]
void DWaggleBase::SetOriginalDistance( LONG lOriginalDistance )
{
	m_OriginalDist = lOriginalDistance;
}

// [BC]
void DWaggleBase::SetAccumulator( LONG lAccumulator )
{
	m_Accumulator = lAccumulator;
}

// [BC]
void DWaggleBase::SetAccelerationDelta( LONG lAccelerationDelta )
{
	m_AccDelta = lAccelerationDelta;
}

// [BC]
void DWaggleBase::SetTargetScale( LONG lScale )
{
	m_TargetScale = lScale;
}

// [BC]
void DWaggleBase::SetScale( LONG lScale )
{
	m_Scale = lScale;
}

// [BC]
void DWaggleBase::SetScaleDelta( LONG lScaleDelta )
{
	m_ScaleDelta = lScaleDelta;
}

// [BC]
void DWaggleBase::SetTicker( LONG lTicker )
{
	m_Ticker = lTicker;
}

// [BC]
void DWaggleBase::SetState( LONG lState )
{
	m_State = lState;
}

//==========================================================================
//
//
//
//==========================================================================
// [Kaori-Chani] features/net-snapshot: the write DoWaggle makes when a waggle ends, named
// here because a client ending one by record needs it too; the plane comes from the class.
void DWaggleBase::EndPlane()
{
	if (m_Sector == NULL)
		return;

	const bool bCeiling = IsKindOf( RUNTIME_CLASS( DCeilingWaggle ));
	secplane_t *plane = bCeiling ? &m_Sector->ceilingplane : &m_Sector->floorplane;
	const fixed_t dist = FixedMul (m_OriginalDist - plane->d, plane->ic);
	m_Sector->ChangePlaneTexZ( bCeiling ? sector_t::ceiling : sector_t::floor,
		-plane->HeightDiff (m_OriginalDist));
	plane->d = m_OriginalDist;
	P_ChangeSector (m_Sector, true,(int)( dist), bCeiling, false);
}

void DWaggleBase::DoWaggle (bool ceiling)
{
	secplane_t *plane;
	int pos;
	fixed_t dist;
	// [BC]
	ULONG	ulIdx;

	if (ceiling)
	{
		plane = &m_Sector->ceilingplane;
		pos = sector_t::ceiling;
		// [BB] The ceiling is going to be moved in here. Is this the best place to put this?
		// Why do we need these bools anyway? Wouldn't it be better to check the current
		// ceiling/floor values agains the saved intial values?
		m_Sector->bCeilingHeightChange = true;
	}
	else
	{
		plane = &m_Sector->floorplane;
		pos = sector_t::floor;
		// [BB] The floor is going to be moved in here. Is this the best place to put this?
		m_Sector->bFloorHeightChange = true;
	}

	switch (m_State)
	{
	case WGLSTATE_EXPAND:
		if ((m_Scale += m_ScaleDelta) >= m_TargetScale)
		{
			m_Scale = m_TargetScale;
			m_State = WGLSTATE_STABLE;
		}
		break;

	case WGLSTATE_REDUCE:
		if ((m_Scale -= m_ScaleDelta) <= 0)
		{ // Remove
			// [Kaori-Chani] features/net-snapshot: the same write, named above.
			EndPlane( );
			if (ceiling)
			{
				m_Sector->ceilingdata = NULL;
			}
			else
			{
				m_Sector->floordata = NULL;
			}

			// [BC] If we're the server, tell clients to delete the waggle.
			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
				SERVERCOMMANDS_DestroyWaggle( m_WaggleID );

			Destroy ();
			return;
		}
		break;

	case WGLSTATE_STABLE:
		if (m_Ticker != -1)
		{
			if (!--m_Ticker)
			{
				m_State = WGLSTATE_REDUCE;
			}
		}
		break;
	}
	m_Accumulator += m_AccDelta;


	fixed_t mag = finesine[(int)((m_Accumulator>>9)&8191)]*8;

	dist = plane->d;
	plane->d = m_OriginalDist + plane->PointToDist (0, 0, FixedMul (mag, m_Scale));
	m_Sector->ChangePlaneTexZ(pos, plane->HeightDiff (dist));
	dist = plane->HeightDiff (dist);

	// Interesting: Hexen passes 'true' for the crunch parameter which really is crushing damage here...
	// Also, this does not reset the move if it blocks.
	P_Scroll3dMidtex(m_Sector, 1, dist, ceiling);
	P_MoveLinkedSectors(m_Sector, 1, dist, ceiling);
	P_ChangeSector (m_Sector, 1,(int)( dist), ceiling, false);

	// [BC] At the peak and troughs of the waggle, update the clients with the current
	// position of the floor/ceiling.
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
	{
		for ( ulIdx = 0; ulIdx < MAXPLAYERS; ulIdx++ )
		{
			if (( SERVER_IsValidClient( ulIdx ) == false ) ||
				(( players[ulIdx].ulTime % ( 5 * TICRATE )) != 0 ))
			{
				continue;
			}

			SERVERCOMMANDS_UpdateWaggle( m_WaggleID,(LONG)( m_Accumulator), ulIdx, SVCF_ONLYTHISCLIENT );
		}
	}
}

//==========================================================================
//
// FloorWaggle
//
//==========================================================================

DFloorWaggle::DFloorWaggle ()
{
}

DFloorWaggle::DFloorWaggle (sector_t *sec)
	: Super (sec)
{
	sec->floordata = this;
	m_Interpolation = sec->SetInterpolation(sector_t::FloorMove, true);
}

void DFloorWaggle::Tick ()
{
	DoWaggle (false);
}

//==========================================================================
//
// CeilingWaggle
//
//==========================================================================

DCeilingWaggle::DCeilingWaggle ()
{
}

DCeilingWaggle::DCeilingWaggle (sector_t *sec)
	: Super (sec)
{
	sec->ceilingdata = this;
	m_Interpolation = sec->SetInterpolation(sector_t::CeilingMove, true);
}

void DCeilingWaggle::Tick ()
{
	DoWaggle (true);
}

//==========================================================================
//
// EV_StartWaggle
//
//==========================================================================

bool EV_StartWaggle (int tag, line_t *line, int height, int speed, int offset,
	int timer, bool ceiling)
{
	int sectorIndex;
	sector_t *sector;
	DWaggleBase *waggle;
	bool retCode;

	retCode = false;

	FSectorTagIterator itr(tag, line);

	while ((sectorIndex = itr.Next()) >= 0)
	{
		sector = &sectors[sectorIndex];
		if ((!ceiling && sector->PlaneMoving(sector_t::floor)) || 
			(ceiling && sector->PlaneMoving(sector_t::ceiling)))
		{ // Already busy with another thinker
			continue;
		}
		retCode = true;
		if (ceiling)
		{
			waggle = new DCeilingWaggle (sector);
			waggle->m_OriginalDist = sector->ceilingplane.d;
		}
		else
		{
			waggle = new DFloorWaggle (sector);
			waggle->m_OriginalDist = sector->floorplane.d;
		}
		waggle->m_Accumulator = offset*FRACUNIT;
		waggle->m_AccDelta = speed << (FRACBITS-6);
		waggle->m_Scale = 0;
		waggle->m_TargetScale = height << (FRACBITS-6);
		waggle->m_ScaleDelta = waggle->m_TargetScale
			/(TICRATE+((3*TICRATE)*height)/255);
		waggle->m_Ticker = timer ? timer*TICRATE : -1;
		waggle->m_State = WGLSTATE_EXPAND;

		// [BC] Assign the waggle's network ID. However, don't do this on the client end.
		if ( NETWORK_InClientMode() == false )
			waggle->m_WaggleID = P_GetFirstFreeWaggleID( );

		// [BC] If we're the server, tell clients to do the waggle.
		if ( NETWORK_GetState( ) == NETSTATE_SERVER )
			SERVERCOMMANDS_DoWaggle( ceiling, sector,(LONG)( waggle->m_OriginalDist),(LONG)( waggle->m_Accumulator),(LONG)( waggle->m_AccDelta),(LONG)( waggle->m_TargetScale),(LONG)( waggle->m_Scale),(LONG)( waggle->m_ScaleDelta), waggle->m_Ticker, waggle->m_State, waggle->m_WaggleID );

	}
	return retCode;
}

//*****************************************************************************
//
DFloor *P_GetFloorByID( LONG lID )
{
	DFloor	*pFloor;

	TThinkerIterator<DFloor>		Iterator;

	while (( pFloor = Iterator.Next( )))
	{
		if ( pFloor->GetID( ) == lID )
			return ( pFloor );
	}

	return ( NULL );
}

//*****************************************************************************
//
DElevator *P_GetElevatorByID( LONG lID )
{
	DElevator	*pElevator;

	TThinkerIterator<DElevator>		Iterator;

	while (( pElevator = Iterator.Next( )))
	{
		if ( pElevator->GetID( ) == lID )
			return ( pElevator );
	}

	return ( NULL );
}

//*****************************************************************************
//
DWaggleBase *P_GetWaggleByID( LONG lID )
{
	DWaggleBase	*pWaggleBase;

	TThinkerIterator<DWaggleBase>		Iterator;

	while (( pWaggleBase = Iterator.Next( )))
	{
		if ( pWaggleBase->GetID( ) == lID )
			return ( pWaggleBase );
	}

	return ( NULL );
}

//*****************************************************************************
//
LONG P_GetFirstFreeFloorID( void )
{
	return NETWORK_GetFirstFreeID<DFloor>();
}

//*****************************************************************************
//
LONG P_GetFirstFreeElevatorID( void )
{
	return NETWORK_GetFirstFreeID<DElevator>();
}

//*****************************************************************************
//
LONG P_GetFirstFreeWaggleID( void )
{
	return NETWORK_GetFirstFreeID<DWaggleBase>();
}
