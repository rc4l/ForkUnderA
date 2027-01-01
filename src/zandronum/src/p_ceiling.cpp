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
// DESCRIPTION:  Ceiling animation (lowering, crushing, raising)
//
//-----------------------------------------------------------------------------



#include "doomdef.h"
#include "p_local.h"
#include "p_lnspec.h"	// [Doruk-Aksoy] SECRET_MASK
#include "s_sound.h"
#include "s_sndseq.h"
#include "doomstat.h"
#include "r_state.h"
#include "gi.h"
#include "farchive.h"
// [BB] New #includes.
#include "cl_demo.h"
#include "features/net-snapshot/movers.h"	// [Kaori-Chani] the capture and its holds
#include "features/net-snapshot/capture.h"	// [Kaori-Chani] MoverServerStops
#include "features/line-specials/computation/movers_compute.h"	// [Doruk-Aksoy] crush modes
#include "features/interpolation/computation/retire_compute.h"	// [MGOOOOOO] ComputeCeilingInstant
#include "network.h"
#include "sv_commands.h"
#include "features/net-replication/mapstate.h"

//============================================================================
//
// 
//
//============================================================================

inline FArchive &operator<< (FArchive &arc, DCeiling::ECeiling &type)
{
	BYTE val = (BYTE)type;
	arc << val;
	type = (DCeiling::ECeiling)val;
	return arc;
}

//============================================================================
//
// CEILINGS
//
//============================================================================

IMPLEMENT_CLASS (DCeiling)

DCeiling::DCeiling ()
{
}

//============================================================================
//
// 
//
//============================================================================

void DCeiling::Serialize (FArchive &arc)
{
	Super::Serialize (arc);
	arc << m_Type
		<< m_BottomHeight
		<< m_TopHeight
		<< m_Speed
		<< m_Speed1
		<< m_Speed2
		<< m_Crush
		<< m_Silent
		<< m_Direction
		<< m_Texture
		<< m_NewSpecial
		<< m_Tag
		<< m_OldDirection
		<< m_Hexencrush
		// [BC]
		<< m_CeilingID;
	// [Doruk-Aksoy] features/line-specials: older saves slowed only at one unit a tic both ways.
	if (SaveVersion >= 4548)
		arc << m_CrushSlowdown;
	else
		m_CrushSlowdown = zx::linespecials::ComputeCrushSlowdown(zx::linespecials::kCrushDoom, m_Speed1 == FRACUNIT && m_Speed2 == FRACUNIT);
}

//============================================================================
//
// 
//
//============================================================================

void DCeiling::PlayCeilingSound ()
{
	P_CeilingSoundSector (m_Sector, m_Silent);
}

// [Kaori-Chani] features/net-snapshot: PlayCeilingSound's body from the sector and the silence
// it was given, unchanged but for m_Sector and m_Silent becoming arguments.
void P_CeilingSoundSector (sector_t *sec, int silent)
{
	if (sec->seqType >= 0)
	{
		SN_StartSequence (sec, CHAN_CEILING, sec->seqType, SEQ_PLATFORM, 0, false);
	}
	else if (sec->SeqName != NAME_None)
	{
		SN_StartSequence (sec, CHAN_CEILING, sec->SeqName, 0);
	}
	else
	{
		if (silent == 2)
			SN_StartSequence (sec, CHAN_CEILING, "Silence", 0);
		else if (silent == 1)
			SN_StartSequence (sec, CHAN_CEILING, "CeilingSemiSilent", 0);
		else
			SN_StartSequence (sec, CHAN_CEILING, "CeilingNormal", 0);
	}
}

//============================================================================
//
// DCeiling :: Tick
//
//============================================================================

void DCeiling::Tick ()
{
	EResult res;
	fixed_t snapWas;	// [Kaori-Chani] the plane before the move, for the stall test

	// [Kaori-Chani] features/net-snapshot: the state this tic starts in.
	SnapCapture( );
		
	switch (m_Direction)
	{
	case 0:
		// IN STASIS
		break;
	case 1:
		// UP
		// [Kaori-Chani] features/net-snapshot: a plane the server says stalled stays put.
		if ( zx::netsnapshot::MoverHoldsPlane( m_SnapBlocked ))
			break;
		res = MoveCeiling (m_Speed, m_TopHeight, m_Direction);
		m_SnapBlocked = zx::netsnapshot::MoverPlaneStalled( m_SnapBlocked, res == crushed );
		
		// [BC] Don't need to do anything more here if we're a client.
		if ( NETWORK_InClientMode() )
		{
			// [Kaori-Chani] features/net-snapshot: a crusher records own on this client and that
			// one has reached turns here as the server's case below does.
			if (( res == pastdest ) && ( m_Type == ceilCrushAndRaise )
				&& zx::netsnapshot::MoverClientDerivesReversal( SNAPMV_CEILING, m_SnapSeen ))
			{
				m_Direction = -1;
				m_Speed = m_Speed1;
			}
			break;
		}

		if (res == pastdest)
		{
			// [BC] If the sector has reached its destination, this is probably a good time to verify all the clients
			// have the correct floor/ceiling height for this sector.
			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
			{
				// [Kaori-Chani] features/net-snapshot: a record writes this plane.
				if ( zx::netsnapshot::MoverServerStops( SNAPMV_CEILING, true ) == false )
				{
					if ( m_Sector->floorOrCeiling == 0 )
						SERVERCOMMANDS_SetSectorFloorPlane( ULONG( m_Sector - sectors ));
					else
						SERVERCOMMANDS_SetSectorCeilingPlane( ULONG( m_Sector - sectors ));
				}
			}

			switch (m_Type)
			{
			case ceilCrushAndRaise:
				m_Direction = -1;
				m_Speed = m_Speed1;
				if (!SN_IsMakingLoopingSound (m_Sector))
					PlayCeilingSound ();

				// [BC] If we're the server, send out a bunch of updates to clients.
				if ( NETWORK_GetState( ) == NETSTATE_SERVER )
				{
					// Tell clients to change the direction of the ceiling.
					SERVERCOMMANDS_ChangeCeilingDirection( m_CeilingID, m_Direction );

					// Tell clients to change the speed of the ceiling.
					SERVERCOMMANDS_ChangeCeilingSpeed( m_CeilingID,(LONG)( m_Speed ));

					// Potentially tell clients to stop playing a ceiling sound.
					if ( SN_IsMakingLoopingSound( m_Sector ) == false )
						zx::netsnapshot::MoverSendCeilingSound( m_Sector, m_CeilingID, m_Silent );
				}
				break;
				
			// movers with texture change, change the texture then get removed
			case genCeilingChgT:
			case genCeilingChg0:
				m_Sector->special = (m_Sector->special & SECRET_MASK) | m_NewSpecial;	// [Doruk-Aksoy] a secret stays one, as UZDoom's
				// fall through
			case genCeilingChg:
				m_Sector->SetTexture(sector_t::ceiling, m_Texture);

				// [TP] If we're the server, tell the client to change the ceiling texture.
				if ( NETWORK_GetState() == NETSTATE_SERVER )
					zx::netreplication::TouchSector( m_Sector - sectors );

				// [BB] Also, mark this sector as having its flat changed.
				m_Sector->bFlatChange = true;

				// fall through
			default:

				// [BC] If we're the server, tell the client to destroy this ceiling.
				if ( NETWORK_GetState( ) == NETSTATE_SERVER )
				{
					SERVERCOMMANDS_StopSectorSequence( m_Sector );
					SERVERCOMMANDS_DestroyCeiling( m_CeilingID );
				}

				SN_StopSequence (m_Sector, CHAN_CEILING);
				Destroy ();
				break;
			}
		}
		break;
		
	case -1:
		// DOWN
		// [Kaori-Chani] features/net-snapshot: as going up.
		if ( zx::netsnapshot::MoverHoldsPlane( m_SnapBlocked ))
			break;
		snapWas = m_Sector->ceilingplane.d;
		res = MoveCeiling (m_Speed, m_BottomHeight, m_Crush, m_Direction, m_Hexencrush);

		// [Kaori-Chani] features/net-snapshot: stalled is crushed with the plane unmoved,
		// since a Doom crush moves on regardless.
		m_SnapBlocked = zx::netsnapshot::MoverPlaneStalled( m_SnapBlocked,
			( res == crushed ) && ( m_Sector->ceilingplane.d == snapWas ));
		
		// [BC] Don't need to do anything more here if we're a client.
		if ( NETWORK_InClientMode() )
		{
			// [Kaori-Chani] features/net-snapshot: as the up stroke, for the two types the
			// server's case below turns at the bottom.
			if (( res == pastdest )
				&& (( m_Type == ceilCrushAndRaise ) || ( m_Type == ceilCrushRaiseAndStay ))
				&& zx::netsnapshot::MoverClientDerivesReversal( SNAPMV_CEILING, m_SnapSeen ))
			{
				m_Speed = m_Speed2;
				m_Direction = 1;
			}
			break;
		}

		if (res == pastdest)
		{
			// [BC] If the sector has reached its destination, this is probably a good time to verify all the clients
			// have the correct floor/ceiling height for this sector.
			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
			{
				// [Kaori-Chani] features/net-snapshot: a record writes this plane.
				if ( zx::netsnapshot::MoverServerStops( SNAPMV_CEILING, true ) == false )
				{
					if ( m_Sector->floorOrCeiling == 0 )
						SERVERCOMMANDS_SetSectorFloorPlane( ULONG( m_Sector - sectors ));
					else
						SERVERCOMMANDS_SetSectorCeilingPlane( ULONG( m_Sector - sectors ));
				}
			}

			switch (m_Type)
			{
			case ceilCrushAndRaise:
			case ceilCrushRaiseAndStay:
				m_Speed = m_Speed2;
				m_Direction = 1;
				if (!SN_IsMakingLoopingSound (m_Sector))
					PlayCeilingSound ();

				// [BC] If we're the server, send out a bunch of updates to clients.
				if ( NETWORK_GetState( ) == NETSTATE_SERVER )
				{
					// Tell clients to change the direction of the ceiling.
					SERVERCOMMANDS_ChangeCeilingDirection( m_CeilingID, m_Direction );

					// Tell clients to change the speed of the ceiling.
					SERVERCOMMANDS_ChangeCeilingSpeed( m_CeilingID,(LONG)( m_Speed ));

					// Potentially tell clients to stop playing a ceiling sound.
					if ( SN_IsMakingLoopingSound( m_Sector ) == false )
						zx::netsnapshot::MoverSendCeilingSound( m_Sector, m_CeilingID, m_Silent );
				}
				break;

			// in the case of ceiling mover/changer, change the texture
			// then remove the active ceiling
			case genCeilingChgT:
			case genCeilingChg0:
				m_Sector->special = (m_Sector->special & SECRET_MASK) | m_NewSpecial;	// [Doruk-Aksoy] a secret stays one, as UZDoom's
				// fall through
			case genCeilingChg:
				m_Sector->SetTexture(sector_t::ceiling, m_Texture);

				// [TP] If we're the server, tell the client to change the ceiling texture.
				if ( NETWORK_GetState() == NETSTATE_SERVER )
					zx::netreplication::TouchSector( m_Sector - sectors );

				// [BB] Also, mark this sector as having its flat changed.
				m_Sector->bFlatChange = true;

				// fall through
			default:

				// [BC] If we're the server, tell the client to destroy this ceiling.
				if ( NETWORK_GetState( ) == NETSTATE_SERVER )
				{
					SERVERCOMMANDS_StopSectorSequence( m_Sector );
					SERVERCOMMANDS_DestroyCeiling( m_CeilingID );
				}

				SN_StopSequence (m_Sector, CHAN_CEILING);
				Destroy ();
				break;
			}
		}
		else // ( res != pastdest )
		{
			if (res == crushed)
			{
				switch (m_Type)
				{
				case ceilCrushAndRaise:
				case ceilLowerAndCrush:
				case ceilLowerAndCrushDist:
					if (m_CrushSlowdown)
					{
						m_Speed = FRACUNIT / 8;

						// [BC] If we're the server, tell clients to change the ceiling's speed.
						if ( NETWORK_GetState( ) == NETSTATE_SERVER )
							SERVERCOMMANDS_ChangeCeilingSpeed( m_CeilingID,(LONG)( m_Speed ));
					}
					break;

				default:
					break;
				}
			}
		}
		break;
	}

	// [Kaori-Chani] features/net-snapshot: the state the tic ended in, unless a Destroy
	// above captured the GONE already.
	if (( ObjectFlags & OF_EuthanizeMe ) == 0 )
		SnapCapture( );
}

// [Kaori-Chani] features/net-snapshot: the GONE, and the only hook that catches a ceiling
// destroyed outside Tick, such as the map reset's loop.
void DCeiling::Destroy()
{
	SnapCapture( true );
	Super::Destroy();
}

void DCeiling::UpdateToClient( ULONG ulClient )
{
	SERVERCOMMANDS_DoCeiling( m_Type, m_Sector, m_Direction,(LONG)( m_BottomHeight),(LONG)( m_TopHeight),(LONG)( m_Speed), m_Crush, m_Hexencrush, m_Silent, m_CeilingID, ulClient, SVCF_ONLYTHISCLIENT );
}

//============================================================================
//
// 
//
//============================================================================

DCeiling::DCeiling (sector_t *sec)
	: DMovingCeiling (sec)
{
	// [BB]
	m_CeilingID = -1;
}

DCeiling::DCeiling (sector_t *sec, fixed_t speed1, fixed_t speed2, int silent)
	: DMovingCeiling (sec)
{
	m_Crush = -1;
	m_Hexencrush = false;
	m_Speed = m_Speed1 = speed1;
	m_Speed2 = speed2;
	m_Silent = silent;
	// [BB]
	m_CeilingID = -1;
}

bool DCeiling::StopInterpolationIfInstant ()
{
	if (!zx::interpolation::ComputeCeilingInstant<fixed_t>(m_Direction, m_Speed, m_Sector->ceilingplane.d, m_BottomHeight, m_TopHeight))
		return false;
	StopInterpolation(true);
	return true;
}

LONG DCeiling::GetID( void )
{
	return ( m_CeilingID );
}

void DCeiling::SetID( LONG lID )
{
	m_CeilingID = lID;
}

fixed_t DCeiling::GetTopHeight( void )
{
	return ( m_TopHeight );
}

void DCeiling::SetTopHeight( fixed_t TopHeight )
{
	m_TopHeight = TopHeight;
}

fixed_t DCeiling::GetBottomHeight( void )
{
	return ( m_BottomHeight );
}

void DCeiling::SetBottomHeight( fixed_t BottomHeight )
{
	m_BottomHeight = BottomHeight;
}

fixed_t DCeiling::GetSpeed( void )
{
	return ( m_Speed );
}

void DCeiling::SetSpeed( fixed_t Speed )
{
	m_Speed = Speed;
}

LONG DCeiling::GetDirection( void )
{
	return ( m_Direction );
}

void DCeiling::SetDirection( LONG lDirection )
{
	m_Direction = lDirection;
}

DCeiling::ECeiling DCeiling::GetType( void )
{
	return ( m_Type );
}

void DCeiling::SetType( ECeiling Type )
{
	m_Type = Type;
}

LONG DCeiling::GetCrush( void )
{
	return ( m_Crush );
}

void DCeiling::SetCrush( LONG lCrush )
{
	m_Crush = lCrush;
}

bool DCeiling::GetHexencrush( void )
{
	return ( m_Hexencrush );
}

void DCeiling::SetHexencrush( bool Hexencrush )
{
	m_Hexencrush = Hexencrush;
}

//============================================================================
//
// 
//
//============================================================================

DCeiling *DCeiling::Create(sector_t *sec, DCeiling::ECeiling type, line_t *line, int tag, 
				   fixed_t speed, fixed_t speed2, fixed_t height,
				   int crush, int silent, int change, int crushmode)
{
	fixed_t		targheight = 0;	// Silence, GCC

	// if ceiling already moving, don't start a second function on it
	if (sec->PlaneMoving(sector_t::ceiling))
	{
		return NULL;
	}
	
	// new door thinker
	DCeiling *ceiling = new DCeiling (sec, speed, speed2, silent);
	vertex_t *spot = sec->lines[0]->v1;

	// [BC] If we're not a client, assign a network ID to the ceiling.
	if ( NETWORK_GetState() == NETSTATE_SERVER )
		ceiling->m_CeilingID = P_GetFirstFreeCeilingID( );

	switch (type)
	{
	case ceilCrushAndRaise:
	case ceilCrushRaiseAndStay:
		ceiling->m_TopHeight = sec->ceilingplane.d;
	case ceilLowerAndCrush:
	case ceilLowerAndCrushDist:
		// [Doruk-Aksoy] uzdoom@e277fbe81d: every crusher stops its height above the floor, which each special passes (8 for the plain ones).
		targheight = sec->FindHighestFloorPoint (&spot) + height;
		ceiling->m_BottomHeight = sec->ceilingplane.PointToDist (spot, targheight);
		ceiling->m_Direction = -1;
		break;

	case ceilRaiseToHighest:
		targheight = sec->FindHighestCeilingSurrounding (&spot);
		ceiling->m_TopHeight = sec->ceilingplane.PointToDist (spot, targheight);
		ceiling->m_Direction = 1;
		break;

	case ceilLowerByValue:
		targheight = sec->ceilingplane.ZatPoint (spot) - height;
		ceiling->m_BottomHeight = sec->ceilingplane.PointToDist (spot, targheight);
		ceiling->m_Direction = -1;
		break;

	case ceilRaiseByValue:
		targheight = sec->ceilingplane.ZatPoint (spot) + height;
		ceiling->m_TopHeight = sec->ceilingplane.PointToDist (spot, targheight);
		ceiling->m_Direction = 1;
		break;

	case ceilMoveToValue:
		{
			// [Doruk-Aksoy] Compared whole, where a cast to int wrapped a move of 32768 units or more the other way.
			const bool down = height < sec->ceilingplane.ZatPoint (spot);

			targheight = height;
			if (down)
			{
				ceiling->m_BottomHeight = sec->ceilingplane.PointToDist (spot, height);
				ceiling->m_Direction = -1;
			}
			else
			{
				ceiling->m_TopHeight = sec->ceilingplane.PointToDist (spot, height);
				ceiling->m_Direction = 1;
			}
		}
		break;

	case ceilLowerToHighestFloor:
		// [Doruk-Aksoy] uzdoom@c1a4dd74c4: stops its gap above the highest floor around.
		targheight = sec->FindHighestFloorSurrounding (&spot) + height;
		ceiling->m_BottomHeight = sec->ceilingplane.PointToDist (spot, targheight);
		ceiling->m_Direction = -1;
		break;

	case ceilRaiseToHighestFloor:
		targheight = sec->FindHighestFloorSurrounding (&spot);
		ceiling->m_TopHeight = sec->ceilingplane.PointToDist (spot, targheight);
		ceiling->m_Direction = 1;
		break;

	case ceilLowerInstant:
		targheight = sec->ceilingplane.ZatPoint (spot) - height;
		ceiling->m_BottomHeight = sec->ceilingplane.PointToDist (spot, targheight);
		ceiling->m_Direction = -1;
		ceiling->m_Speed = height;
		break;

	case ceilRaiseInstant:
		targheight = sec->ceilingplane.ZatPoint (spot) + height;
		ceiling->m_TopHeight = sec->ceilingplane.PointToDist (spot, targheight);
		ceiling->m_Direction = 1;
		ceiling->m_Speed = height;
		break;

	case ceilLowerToNearest:
		targheight = sec->FindNextLowestCeiling (&spot);
		ceiling->m_BottomHeight = sec->ceilingplane.PointToDist (spot, targheight);
		ceiling->m_Direction = -1;
		break;

	case ceilRaiseToNearest:
		targheight = sec->FindNextHighestCeiling (&spot);
		ceiling->m_TopHeight = sec->ceilingplane.PointToDist (spot, targheight);
		ceiling->m_Direction = 1;
		break;

	case ceilLowerToLowest:
		targheight = sec->FindLowestCeilingSurrounding (&spot);
		ceiling->m_BottomHeight = sec->ceilingplane.PointToDist (spot, targheight);
		ceiling->m_Direction = -1;
		break;

	case ceilRaiseToLowest:
		targheight = sec->FindLowestCeilingSurrounding (&spot);
		ceiling->m_TopHeight = sec->ceilingplane.PointToDist (spot, targheight);
		ceiling->m_Direction = 1;
		break;

	case ceilLowerToFloor:
		// [Doruk-Aksoy] uzdoom@62afe5f0a9's gap: the height it stops above the floor (Generic_Ceiling target 5).
		targheight = sec->FindHighestFloorPoint (&spot) + height;
		ceiling->m_BottomHeight = sec->ceilingplane.PointToDist (spot, targheight);
		ceiling->m_Direction = -1;
		break;

	case ceilRaiseToFloor:	// [RH] What's this for?
		// [Doruk-Aksoy] Plus uzdoom@62afe5f0a9's gap (Ceiling_ToFloorInstant, Generic_Ceiling target 5 going up).
		targheight = sec->FindHighestFloorPoint (&spot) + height;
		ceiling->m_TopHeight = sec->ceilingplane.PointToDist (spot, targheight);
		ceiling->m_Direction = 1;
		break;

	case ceilLowerToHighest:
		targheight = sec->FindHighestCeilingSurrounding (&spot);
		ceiling->m_BottomHeight = sec->ceilingplane.PointToDist (spot, targheight);
		ceiling->m_Direction = -1;
		break;

	case ceilLowerByTexture:
		targheight = sec->ceilingplane.ZatPoint (spot) - sec->FindShortestUpperAround ();
		ceiling->m_BottomHeight = sec->ceilingplane.PointToDist (spot, targheight);
		ceiling->m_Direction = -1;
		break;

	case ceilRaiseByTexture:
		targheight = sec->ceilingplane.ZatPoint (spot) + sec->FindShortestUpperAround ();
		ceiling->m_TopHeight = sec->ceilingplane.PointToDist (spot, targheight);
		ceiling->m_Direction = 1;
		break;

	default:
		break;	// Silence GCC
	}
			
	ceiling->m_Tag = tag;
	ceiling->m_Type = type;
	ceiling->m_Crush = crush;
	ceiling->m_Hexencrush = ( crushmode == zx::linespecials::kCrushHexen );
	// [Doruk-Aksoy] features/line-specials: UZDoom's slowdown mode, which each crusher special picks by its speeds as UZDoom's do.
	ceiling->m_CrushSlowdown = ( crushmode == zx::linespecials::kCrushSlowdown );

	// Do not interpolate instant movement ceilings.
	// Note for ZDoomGL: Check to make sure that you update the sector
	// after the ceiling moves, because it hasn't actually moved yet.
	ceiling->StopInterpolationIfInstant();

	// [BC] If we're the server, tell clients to create a ceiling.
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		SERVERCOMMANDS_DoCeiling( type, sec, ceiling->m_Direction,(LONG)( ceiling->m_BottomHeight),(LONG)( ceiling->m_TopHeight),(LONG)( ceiling->m_Speed), ceiling->m_Crush, ceiling->m_Hexencrush, ceiling->m_Silent, ceiling->m_CeilingID );

	// set texture/type change properties
	if (change & 3)		// if a texture change is indicated
	{
		if (change & 4)	// if a numeric model change
		{
			sector_t *modelsec;

			//jff 5/23/98 find model with floor at target height if target
			//is a floor type
			modelsec = (/*type == ceilRaiseToHighest ||*/
				   type == ceilRaiseToFloor ||
				   /*type == ceilLowerToHighest ||*/
				   type == ceilLowerToFloor) ?
				sec->FindModelFloorSector (targheight) :
				sec->FindModelCeilingSector (targheight);
			if (modelsec != NULL)
			{
				ceiling->m_Texture = modelsec->GetTexture(sector_t::ceiling);
				switch (change & 3)
				{
					case 1:		// type is zeroed
						ceiling->m_NewSpecial = 0;
						ceiling->m_Type = genCeilingChg0;
						break;
					case 2:		// type is copied
						ceiling->m_NewSpecial = sec->special & ~SECRET_MASK;
						ceiling->m_Type = genCeilingChgT;
						break;
					case 3:		// type is left alone
						ceiling->m_Type = genCeilingChg;
						break;
				}
			}
		}
		else if (line)	// else if a trigger model change
		{
			ceiling->m_Texture = line->frontsector->GetTexture(sector_t::ceiling);
			switch (change & 3)
			{
				case 1:		// type is zeroed
					ceiling->m_NewSpecial = 0;
					ceiling->m_Type = genCeilingChg0;
					break;
				case 2:		// type is copied
					ceiling->m_NewSpecial = line->frontsector->special & ~SECRET_MASK;
					ceiling->m_Type = genCeilingChgT;
					break;
				case 3:		// type is left alone
					ceiling->m_Type = genCeilingChg;
					break;
			}
		}
	}

	ceiling->PlayCeilingSound ();

	// [BC] If we're the server, tell clients to play the ceiling sound.
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		zx::netsnapshot::MoverSendCeilingSound( ceiling->m_Sector, ceiling->m_CeilingID,
			ceiling->m_Silent );

	return ceiling;
}

//============================================================================
//
// EV_DoCeiling
// Move a ceiling up/down and all around!
//
// [RH] Added tag, speed, speed2, height, crush, silent, change params
//
//============================================================================

bool EV_DoCeiling (DCeiling::ECeiling type, line_t *line,
				   int tag, fixed_t speed, fixed_t speed2, fixed_t height,
				   int crush, int silent, int change, int crushmode)
{
	int 		secnum;
	bool 		rtn;
	sector_t*	sec;
		
	rtn = false;

	// check if a manual trigger, if so do just the sector on the backside
	if (tag == 0)
	{
		if (!line || !(sec = line->backsector))
			return rtn;
		secnum = (int)(sec-sectors);
		// [RH] Hack to let manual crushers be retriggerable, too
		tag ^= secnum | 0x1000000;
		P_ActivateInStasisCeiling (tag);
		return !!DCeiling::Create(sec, type, line, tag, speed, speed2, height, crush, silent, change, crushmode);
	}
	
	//	Reactivate in-stasis ceilings...for certain types.
	// This restarts a crusher after it has been stopped
	if (type == DCeiling::ceilCrushAndRaise)
	{
		// [Doruk-Aksoy] uzdoom@0f0abfcc18: a restarted crusher counts as the line working, so its switch flips.
		rtn |= P_ActivateInStasisCeiling (tag);
	}

	// affects all sectors with the same tag as the linedef
	FSectorTagIterator it(tag);
	while ((secnum = it.Next()) >= 0)
	{
		rtn |= !!DCeiling::Create(&sectors[secnum], type, line, tag, speed, speed2, height, crush, silent, change, crushmode);
	}
	return rtn;
}


//============================================================================
//
// Restart a ceiling that's in-stasis
// [RH] Passed a tag instead of a line and rewritten to use a list
//
//============================================================================

bool P_ActivateInStasisCeiling (int tag)
{
	DCeiling *scan;
	bool rtn = false;
	TThinkerIterator<DCeiling> iterator;

	while ( (scan = iterator.Next ()) )
	{
		if (scan->m_Tag == tag && scan->m_Direction == 0)
		{
			scan->m_Direction = scan->m_OldDirection;
			rtn = true;
			scan->PlayCeilingSound ();

			// [BC] If we're the server, tell clients to change the ceiling direction, and
			// play the ceiling sound.
			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
			{
				SERVERCOMMANDS_ChangeCeilingDirection( scan->GetID( ), scan->GetDirection( ));
				zx::netsnapshot::MoverSendCeilingSound( scan->m_Sector, scan->GetID( ),
					scan->m_Silent );
			}
		}
	}
	return rtn;
}

//============================================================================
//
// EV_CeilingCrushStop
// Stop a ceiling from crushing!
// [RH] Passed a tag instead of a line and rewritten to use a list
//
//============================================================================

bool EV_CeilingCrushStop (int tag, bool remove)
{
	bool rtn = false;
	DCeiling *scan;
	TThinkerIterator<DCeiling> iterator;

	while ( (scan = iterator.Next ()) )
	{
		if (scan->m_Tag == tag && scan->m_Direction != 0)
		{
			// [Doruk-Aksoy] uzdoom@7104b01193: a removed crusher is gone from clients too, and its ceiling free for a new mover.
			if (remove)
			{
				P_StopSectorMover (scan->m_Sector, true);
				rtn = true;
				continue;
			}
			// [BC] If we're stopping, this is probably a good time to verify all the clients
			// have the correct floor/ceiling height for this sector.
			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
			{
				// [Kaori-Chani] features/net-snapshot: a record writes this plane.
				if ( zx::netsnapshot::MoverServerStops( SNAPMV_CEILING, true ) == false )
				{
					if ( scan->m_Sector->floorOrCeiling == 0 )
						SERVERCOMMANDS_SetSectorFloorPlane( ULONG( scan->m_Sector - sectors ));
					else
						SERVERCOMMANDS_SetSectorCeilingPlane( ULONG( scan->m_Sector - sectors ));
				}

				// Tell clients to stop the floor's sound sequence.
				SERVERCOMMANDS_StopSectorSequence( scan->m_Sector );
			}

			SN_StopSequence (scan->m_Sector, CHAN_CEILING);
			scan->m_OldDirection = scan->m_Direction;
			scan->m_Direction = 0;		// in-stasis;
			rtn = true;

			// [BB] Also tell the updated direction to the clients.
			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
				SERVERCOMMANDS_ChangeCeilingDirection( scan->GetID( ), scan->GetDirection( ));
		}
	}

	return rtn;
}

//*****************************************************************************
//
DCeiling *P_GetCeilingByID( LONG lID )
{
	DCeiling	*pCeiling;

	TThinkerIterator<DCeiling>		Iterator;

	while (( pCeiling = Iterator.Next( )))
	{
		if ( pCeiling->GetID( ) == lID )
			return ( pCeiling );
	}

	return ( NULL );
}

//*****************************************************************************
//
LONG P_GetFirstFreeCeilingID( void )
{
	return NETWORK_GetFirstFreeID<DCeiling>();
}
