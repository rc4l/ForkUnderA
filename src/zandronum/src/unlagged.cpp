//-----------------------------------------------------------------------------
//
// Unlagged Source
// Copyright (C) 2010 "Spleen"
// Copyright (C) 2010-2012 Skulltag Development Team
// All rights reserved.
//
// Redistribution and use in source and binary forms, with or without
// modification, are permitted provided that the following conditions are met:
//
// 1. Redistributions of source code must retain the above copyright notice,
//    this list of conditions and the following disclaimer.
// 2. Redistributions in binary form must reproduce the above copyright notice,
//    this list of conditions and the following disclaimer in the documentation
//    and/or other materials provided with the distribution.
// 3. Neither the name of the Skulltag Development Team nor the names of its
//    contributors may be used to endorse or promote products derived from this
//    software without specific prior written permission.
// 4. Redistributions in any form must be accompanied by information on how to
//    obtain complete source code for the software and any accompanying
//    software that uses the software. The source code must either be included
//    in the distribution or be available for no more than the cost of
//    distribution plus a nominal fee, and must be freely redistributable
//    under reasonable conditions. For an executable file, complete source
//    code means the source code for all modules it contains. It does not
//    include source code for modules or files that typically accompany the
//    major components of the operating system on which the executable file
//    runs.
//
// THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
// AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
// IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
// ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE
// LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
// CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
// SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
// INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
// CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
// ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
// POSSIBILITY OF SUCH DAMAGE.
//
//
//
// Filename: unlagged.cpp
//
// Description: Contains variables and routines related to the backwards
// reconciliation.
//
//-----------------------------------------------------------------------------

#include "unlagged.h"
#include "doomstat.h"
#include "doomdef.h"
#include "actor.h"
#include "d_player.h"
#include "r_defs.h"
#include "network.h"
#include "r_state.h"
#include "p_local.h"
#include "i_system.h"
#include "sv_commands.h"
#include "templates.h"
#include "d_netinf.h"
#include "features/reverse-gravity/reversegravity.h"	// [MGOOOOOO] Reversed, the reverse gravity gate
#include "features/net-snapshot/capture.h"	// [Kaori-Chani] PlayerPastAt
#include "features/net-snapshot/computation/drawntic_compute.h"	// [Kaori-Chani] the told tic
#include "features/net-snapshot/ghostactor.h"	// [Kaori-Chani] RewindShownPlayers
#include "features/net-snapshot/missilelog.h"	// [Kaori-Chani] fua_missile_report

CVAR(Flag, sv_nounlagged, zadmflags, ZADF_NOUNLAGGED);
CVAR( Bool, sv_unlagged_debugactors, false, 0 )

bool reconciledGame = false;
int reconciliationBlockers = 0;

// [Doruk-Aksoy] The shooter Reconcile rewound for, so Restore puts the world back after a script's shooter left the game.
static player_t *reconciledPlayer = NULL;
// [Kaori-Chani] And where it put each player, which a level-3 shooter's drawn tic has no slot for.
static TVector3<fixed_t> reconciledPos[MAXPLAYERS];
static fixed_t reconciledHeight[MAXPLAYERS];

// To keep track of the shooter's height adjustement.
fixed_t reconcilledZ;

// [Kaori-Chani] Each player's places before their last commands, on a client its own player's; and
// whether it is unlagged that moves a body, whose places a shot leaves standing.
static zx::netsnapshot::SnapOwnPast ownPast[MAXPLAYERS];
static bool movingBodies = false;

// [Kaori-Chani] Whether it is a missile's extra tics the game is reconciled for, which shifts only
// the sectors whose planes the slots have moving, and the player each step puts back, if any.
static bool missileRun = false;
static AActor *runBody[MAXPLAYERS];
static TArray<int> movedSectors;
// [Kaori-Chani] By sector, the tics its planes' last move is still in a slot for.
static TArray<BYTE> movedLeft;

// [Kaori-Chani] Calls `shift` with each sector a reconciliation shifts.
template<typename F> static void unlagged_EachShifted( F shift )
{
	const int count = missileRun ? static_cast<int>( movedSectors.Size( )) : numsectors;
	for ( int i = 0; i < count; ++i )
		shift( sectors[missileRun ? movedSectors[i] : i] );
}

// [Kaori-Chani] A client's own shooter while its shot is traced, apart from reconciledGame, by
// which planes and scripts read a rewind of the server's.
struct ClientShooter
{
	AActor *body;
	fixed_t was[3], put[3];
	fixed_t floorz, ceilingz, dropoffz;
	sector_t *floorsector, *ceilingsector;
	FTextureID floorpic, ceilingpic;
};
static ClientShooter clientShooter;

void UNLAGGED_Tick( void )
{
	// [BB] Only the server has to do anything here.
	if ( NETWORK_GetState() != NETSTATE_SERVER )
		return;

	// [Spleen] Record sectors soon before they are reconciled/restored
	UNLAGGED_RecordSectors( );

	// [Spleen] Record players
	for ( ULONG ulIdx = 0; ulIdx < MAXPLAYERS; ++ulIdx )
	{
		if ( PLAYER_IsValidPlayerWithMo( ulIdx ) )
			UNLAGGED_RecordPlayer( &players[ulIdx] );
	}
	zx::netsnapshot::NoteMissileTic( );
}

//Figure out which tic to use for reconciliation
int UNLAGGED_Gametic( player_t *player )
{
	// [BB] Sanity check.
	if ( player == NULL )
		return gametic;

	const ULONG playerNum = static_cast<ULONG> ( player - players );

	// Sanity check
	if ( playerNum >= MAXPLAYERS )
		return gametic;

	// [CK] We do tick-based ping now.
	const CLIENT_s *pClient = SERVER_GetClient(playerNum);
	if ( pClient == NULL )
		return gametic;

	// [rc4l] Ported from zandronum@6205f7d50549454848a749ec88c69b00fe934933: gametic unlagged alone, ping unlagged gone.
	int unlaggedGametic = pClient->lLastServerGametic;

	// Do not let the client send us invalid gametics ahead of the server's
	// gametic. This should be guarded against, but just in case...
	if ( unlaggedGametic > gametic )
		unlaggedGametic = gametic;

	//don't look up tics that are too old
	if ( (gametic - unlaggedGametic) >= UNLAGGEDTICS)
		unlaggedGametic = gametic - UNLAGGEDTICS + 1;

	//don't look up negative tics
	if (unlaggedGametic < 0)
		unlaggedGametic = 0;

	return unlaggedGametic;
}

int UNLAGGED_DrawnTic( player_t *player, int other )
{
	const int playerNum = ( player != NULL ) ? static_cast<int>( player - players ) : -1;
	if (( playerNum < 0 ) || ( playerNum >= MAXPLAYERS ))
		return -1;

	const CLIENT_s *pClient = SERVER_GetClient( playerNum );
	if (( pClient == NULL ) || ( pClient->drawnTics.all == 0 )
		|| ( zx::netsnapshot::LegacyLevel( ) < SNAPLEGACY_EXISTENCE ))
		return -1;

	const int steps = zx::netsnapshot::SNAP_DRAWN_STEPS;
	const int drawn = UNLAGGED_Gametic( player ) * steps
		- zx::netsnapshot::ComputeDrawnBehind(
			zx::netsnapshot::ComputeDrawnToldOf( pClient->drawnTics, other ));
	// [Kaori-Chani] No further back than a legacy client's shots go, whatever it tells.
	return MAX( drawn, MAX( gametic - UNLAGGEDTICS + 1, 0 ) * steps );
}

// [Kaori-Chani] Where a shooter's rewind puts another player: on the tic it drew them, or at its
// slot, as a legacy client's always is and one who just spawned has nothing else.
static void unlagged_PlaceAt( const player_t &other, int slotTic, player_t *shooter,
	TVector3<fixed_t> &pos, fixed_t &height )
{
	const int number = static_cast<int>( &other - players );
	const int drawnTic = UNLAGGED_DrawnTic( shooter, number );
	zx::netsnapshot::SnapPastPlace at;
	if (( drawnTic >= 0 ) && zx::netsnapshot::PlayerPastAt( number, drawnTic,
		zx::netsnapshot::ComputeDrawnAheadOf(
			SERVER_GetClient( static_cast<int>( shooter - players ))->drawnTics,
			UNLAGGED_Gametic( shooter ), number ), at ))
	{
		pos[0] = at.x;
		pos[1] = at.y;
		pos[2] = at.z;
		height = at.height;
	}
	else if ( slotTic == gametic )
	{
		// [Kaori-Chani] This tic's slot may not be recorded yet.
		pos[0] = other.mo->x;
		pos[1] = other.mo->y;
		pos[2] = other.mo->z;
		height = other.mo->height;
	}
	else
	{
		pos = other.unlaggedPos[slotTic % UNLAGGEDTICS];
		height = other.unlaggedHeight[slotTic % UNLAGGEDTICS];
	}
}

int UNLAGGED_NoteCommand( player_t *player )
{
	const int playerNum = static_cast<int>( player - players );
	if ( player->mo == NULL )
		return 0;
	const fixed_t at[3] = { player->mo->x, player->mo->y, player->mo->z };
	zx::netsnapshot::ComputeOwnNote( ownPast[playerNum], at );
	return zx::netsnapshot::ComputeOwnReach( ownPast[playerNum] );
}

void UNLAGGED_ForgetOwnPast( player_t *player )
{
	zx::netsnapshot::ComputeOwnReset( ownPast[player - players] );
}

// [Kaori-Chani] On a server alone: a client's prediction places its own body so each tic, and hears
// of a jump by command.
void UNLAGGED_BodyPlaced( player_t *player )
{
	if (( NETWORK_GetState( ) == NETSTATE_SERVER ) && ( movingBodies == false ))
		UNLAGGED_ForgetOwnPast( player );
}

// [Kaori-Chani] The steps back a server's shooter told of their own place, none below level 3.
static int unlagged_OwnBack( const player_t *player )
{
	const CLIENT_s *pClient = SERVER_GetClient( static_cast<int>( player - players ));
	if (( pClient == NULL ) || ( pClient->drawnTics.all == 0 )
		|| ( zx::netsnapshot::LegacyLevel( ) < SNAPLEGACY_EXISTENCE ))
		return 0;
	return pClient->drawnTics.frame;
}

// [Kaori-Chani] Moves a shooter to where the frame `steps` before their command showed them, held
// between the floor and the ceiling there. By how far they moved since, not to the place itself, so
// what else has moved them this tic stands.
static void unlagged_ShiftOwn( AActor *actor, int steps )
{
	fixed_t by[3];
	if ( zx::netsnapshot::ComputeOwnShift( ownPast[actor->player - players], steps, by ) == false )
		return;
	actor->UnlinkFromWorld( );
	actor->x += by[0];
	actor->y += by[1];
	actor->z += by[2];
	actor->LinkToWorld( );
	actor->floorz = actor->Sector->floorplane.ZatPoint( actor->x, actor->y );
	actor->ceilingz = actor->Sector->ceilingplane.ZatPoint( actor->x, actor->y );
	P_FindFloorCeiling( actor, false );
	if ( actor->z + actor->height > actor->ceilingz )
		actor->z = actor->ceilingz - actor->height;
	if ( actor->z < actor->floorz )
		actor->z = actor->floorz;
}

// [Kaori-Chani] A client's own shot, from the place and at the places its command told, so that it
// predicts the server's puffs and decals.
static void unlagged_ReconcileClient( AActor *actor, bool ownPlace )
{
	if (( clientShooter.body != NULL ) || ( actor->player != &players[consoleplayer] )
		|| ( zx::netsnapshot::RewindShownPlayers( ) == false ))
		return;
	const ClientShooter s = { actor, { actor->x, actor->y, actor->z }, { 0, 0, 0 },
		actor->floorz, actor->ceilingz, actor->dropoffz, actor->floorsector, actor->ceilingsector,
		actor->floorpic, actor->ceilingpic };
	clientShooter = s;
	if ( ownPlace )
		unlagged_ShiftOwn( actor, zx::netsnapshot::ToldOwnBack( ));
	clientShooter.put[0] = actor->x;
	clientShooter.put[1] = actor->y;
	clientShooter.put[2] = actor->z;
}

static void unlagged_RestoreClient( )
{
	const ClientShooter s = clientShooter;
	clientShooter.body = NULL;
	zx::netsnapshot::RestoreShownPlayers( );
	const bool moved = ( s.put[0] != s.was[0] ) || ( s.put[1] != s.was[1] )
		|| ( s.put[2] != s.was[2] );
	if (( moved == false ) || ( s.body->x != s.put[0] ) || ( s.body->y != s.put[1] )
		|| ( s.body->z != s.put[2] ))
		return;
	s.body->UnlinkFromWorld( );
	s.body->x = s.was[0];
	s.body->y = s.was[1];
	s.body->z = s.was[2];
	s.body->LinkToWorld( );
	s.body->floorz = s.floorz;
	s.body->ceilingz = s.ceilingz;
	s.body->dropoffz = s.dropoffz;
	s.body->floorsector = s.floorsector;
	s.body->ceilingsector = s.ceilingsector;
	s.body->floorpic = s.floorpic;
	s.body->ceilingpic = s.ceilingpic;
}

// Shift stuff back in time before doing hitscan calculations
// Call UNLAGGED_Restore afterwards to restore everything
void UNLAGGED_Reconcile( AActor *actor, bool ownPlace )
{
	// [AK] Don't do anything if it's not a server with unlagged or if reconciliation is being blocked.
	// [Kaori-Chani] A client rewinds its own shot too, below.
	if ((( NETWORK_GetState( ) != NETSTATE_SERVER ) && ( NETWORK_GetState( ) != NETSTATE_CLIENT ))
		|| ( zadmflags & ZADF_NOUNLAGGED ) || ( reconciliationBlockers > 0 ))
		return;

	// [AK] Don't do anything if the actor isn't a player, is a bot, or if this player disabled unlagged for themselves.
	if (( actor == NULL ) || ( actor->player == NULL ) || ( actor->player->bIsBot ) || (( actor->player->userinfo.GetClientFlags( ) & CLIENTFLAGS_UNLAGGED ) == 0 ))
		return;

	if ( NETWORK_GetState( ) == NETSTATE_CLIENT )
	{
		unlagged_ReconcileClient( actor, ownPlace );
		return;
	}

	//Something went wrong, reconciliation was attempted when the gamestate
	//was already reconciled!
	if (reconciledGame)
	{
		// [BB] I_Error terminates the current game, so we need to reset the value of reconciledGame,
		// otherwise UNLAGGED_Reconcile will always trigger this error from now on.
		reconciledGame = false;
		I_Error("UNLAGGED_Reconcile called while reconciledGame is true");
	}

	const int unlaggedGametic = UNLAGGED_Gametic( actor->player );
	const int drawnTic = UNLAGGED_DrawnTic( actor->player );

	//Don't reconcile if the unlagged gametic is the same as the current
	//because unlagged data for this tic may not be completely recorded yet
	// [Kaori-Chani] A level-3 client's players are drawn behind it even then.
	if ((unlaggedGametic == gametic) && (drawnTic < 0))
		return;

	reconciledGame = true;
	movingBodies = true;

	//find the index
	const int unlaggedIndex = unlaggedGametic % UNLAGGEDTICS;
	reconciledPlayer = actor->player;

	//reconcile the sectors
	for (int i = 0; i < numsectors; ++i)
	{
		sectors[i].floorplane.restoreD = sectors[i].floorplane.d;
		sectors[i].ceilingplane.restoreD = sectors[i].ceilingplane.d;

		// [Kaori-Chani] On this very tic the planes are as they stand.
		if (unlaggedGametic == gametic)
			continue;

		sectors[i].floorplane.d = sectors[i].floorplane.unlaggedD[unlaggedIndex];
		sectors[i].ceilingplane.d = sectors[i].ceilingplane.unlaggedD[unlaggedIndex];
	}

	//reconcile the players
	for (int i = 0; i < MAXPLAYERS; ++i)
	{
		if (playeringame[i] && players[i].mo && !players[i].bSpectating)
		{
			players[i].restorePos[0] = players[i].mo->x;
			players[i].restorePos[1] = players[i].mo->y;
			players[i].restorePos[2] = players[i].mo->z;

			//Work around limitations of SetOrigin to prevent players
			//from getting stuck in ledges
			players[i].restoreFloorZ = players[i].mo->floorz;
			// [BB] ... and from jumping up through solid 3D floors.
			players[i].restoreCeilingZ = players[i].mo->ceilingz;

			//Also, don't reconcile the shooter because the client is supposed
			//to predict him
			if (players+i != actor->player)
			{
				// [Kaori-Chani] Each on the tic the shooter drew them on, not one for all.
				unlagged_PlaceAt( players[i], unlaggedGametic, actor->player, reconciledPos[i],
					reconciledHeight[i] );
				players[i].mo->SetOrigin( reconciledPos[i][0], reconciledPos[i][1],
					reconciledPos[i][2] );

				// [AK] We only need to restore the heights of the other players except the shooter.
				players[i].restoreHeight = players[i].mo->height;
				players[i].mo->height = reconciledHeight[i];
			}
			else
				//However, the client sometimes mispredicts itself if it's on a moving sector.
				//We need to correct for that.
			{
				//current server floorz/ceilingz before reconciliation
				fixed_t serverFloorZ = actor->floorz;
				fixed_t serverCeilingZ = actor->ceilingz;

				// [BB] Try to reset floorz/ceilingz to account for the fact that the sector the actor is in was possibly reconciled.
				actor->floorz = actor->Sector->floorplane.ZatPoint (actor->x, actor->y);
				actor->ceilingz = actor->Sector->ceilingplane.ZatPoint (actor->x, actor->y);
				P_FindFloorCeiling(actor, false);

				//force the shooter out of the floor/ceiling - a client has to mispredict in this case,
				//because not mispredicting would mean the client would think he's inside the floor/ceiling
				if (actor->z + actor->height > actor->ceilingz)
					actor->z = actor->ceilingz - actor->height;

				if (actor->z < actor->floorz)
					actor->z = actor->floorz;

				//floor moved up - a client might have mispredicted himself too low due to gravity
				//and the client thinking the floor is lower than it actually is
				// [BB] But only do this if the sector actually moved. Note: This adjustment seems to break on some kind of non-moving 3D floors.
				//shooter was standing on the floor, let's pull him down to his floor if
				//he wasn't falling
				// [MGOOOOOO] features/reverse-gravity: a reversed shooter under a ceiling that stood higher is raised to it.
				const bool sectorMoved = ( actor->Sector->floorplane.restoreD != actor->Sector->floorplane.d ) || ( actor->Sector->ceilingplane.restoreD != actor->Sector->ceilingplane.d );
				actor->z = fixed_t::FromRaw( zx::reversegravity::ComputeUnlaggedGroundZ( zx::reversegravity::Reversed( actor ), sectorMoved, actor->z.Raw( ), actor->height.Raw( ), actor->velz.Raw( ),
					serverFloorZ.Raw( ), serverCeilingZ.Raw( ), actor->floorz.Raw( ), actor->ceilingz.Raw( )));

				//todo: more correction for client misprediction

				// [Kaori-Chani] Then where their own screen last showed them.
				if ( ownPlace )
					unlagged_ShiftOwn( actor, unlagged_OwnBack( actor->player ));

				// Keep track of our adjustements.
				reconcilledZ = actor->z;
				reconciledPos[i][0] = actor->x;
				reconciledPos[i][1] = actor->y;
				reconciledPos[i][2] = actor->z;
			}
		}
	}
	movingBodies = false;
}

void UNLAGGED_SwapSectorUnlaggedStatus( )
{
	if ( reconciledGame == false )
		return;

	unlagged_EachShifted( []( sector_t &sector )
	{
		swapvalues ( sector.floorplane.d, sector.floorplane.restoreD );
		swapvalues ( sector.ceilingplane.d, sector.ceilingplane.restoreD );
	} );
}

bool UNLAGGED_MayRun( const player_t *shooter )
{
	return ( NETWORK_GetState( ) == NETSTATE_SERVER ) && (( zadmflags & ZADF_NOUNLAGGED ) == 0 )
		&& ( reconciledGame == false ) && ( reconciliationBlockers == 0 )
		&& ( shooter->mo != NULL ) && ( shooter->bIsBot == false )
		&& (( shooter->userinfo.GetClientFlags( ) & CLIENTFLAGS_UNLAGGED ) != 0 );
}

// [Kaori-Chani] Every player starts where they stand, the shooter staying there throughout.
void UNLAGGED_RunBegin( player_t *shooter )
{
	reconciledGame = true;
	missileRun = true;
	reconciledPlayer = shooter;
	unlagged_EachShifted( []( sector_t &sector )
	{
		sector.floorplane.restoreD = sector.floorplane.d;
		sector.ceilingplane.restoreD = sector.ceilingplane.d;
	} );

	for ( int i = 0; i < MAXPLAYERS; ++i )
	{
		runBody[i] = NULL;
		if (( PLAYER_IsValidPlayerWithMo( i ) == false ) || players[i].bSpectating )
			continue;
		AActor *const body = players[i].mo;
		players[i].restorePos[0] = reconciledPos[i][0] = body->x;
		players[i].restorePos[1] = reconciledPos[i][1] = body->y;
		players[i].restorePos[2] = reconciledPos[i][2] = body->z;
		players[i].restoreFloorZ = body->floorz;
		players[i].restoreCeilingZ = body->ceilingz;
		players[i].restoreHeight = reconciledHeight[i] = body->height;
		if ( players + i != shooter )
			runBody[i] = body;
		else
			reconcilledZ = body->z;
	}
	// [Kaori-Chani] A hitscan shot fired within is traced in the world as the run has it.
	UNLAGGED_AddReconciliationBlocker( );
}

// [Kaori-Chani] Where a player stood on a drawn tic, else at the slot of it, as one who just
// spawned.
static void unlagged_RunPlace( int number, int tic16, const zx::netsnapshot::SnapAhead &ahead,
	TVector3<fixed_t> &pos, fixed_t &height )
{
	zx::netsnapshot::SnapPastPlace at;
	if ( zx::netsnapshot::PlayerPastAt( number, tic16, ahead, at ))
	{
		pos[0] = at.x;
		pos[1] = at.y;
		pos[2] = at.z;
		height = at.height;
		return;
	}
	const int slot = MAX( tic16 / zx::netsnapshot::SNAP_DRAWN_STEPS, 0 ) % UNLAGGEDTICS;
	pos = players[number].unlaggedPos[slot];
	height = players[number].unlaggedHeight[slot];
}

void UNLAGGED_RunStep( int planeTic, const int *playerTics,
	const zx::netsnapshot::SnapAhead *ahead )
{
	const int slot = MAX( planeTic, 0 ) % UNLAGGEDTICS;
	unlagged_EachShifted( [slot]( sector_t &sector )
	{
		sector.floorplane.d = sector.floorplane.unlaggedD[slot];
		sector.ceilingplane.d = sector.ceilingplane.unlaggedD[slot];
	} );

	movingBodies = true;
	for ( int i = 0; i < MAXPLAYERS; ++i )
	{
		if ( runBody[i] == NULL )
			continue;
		AActor *const body = players[i].mo;
		// [Kaori-Chani] One the missile sent elsewhere or killed stays as it left them.
		if (( body != runBody[i] ) || ( body->x != reconciledPos[i][0] )
			|| ( body->y != reconciledPos[i][1] ) || ( body->z != reconciledPos[i][2] )
			|| ( body->height != reconciledHeight[i] ))
		{
			runBody[i] = NULL;
			continue;
		}
		TVector3<fixed_t> pos;
		fixed_t height;
		unlagged_RunPlace( i, playerTics[i], ahead[i], pos, height );
		if (( pos[0] != body->x ) || ( pos[1] != body->y ) || ( pos[2] != body->z ))
			body->SetOrigin( pos[0], pos[1], pos[2] );
		body->height = height;
		reconciledPos[i] = pos;
		reconciledHeight[i] = height;
	}
	movingBodies = false;
}

void UNLAGGED_RunEnd( )
{
	UNLAGGED_RemoveReconciliationBlocker( );
	UNLAGGED_Restore( reconciledPlayer->mo );
	missileRun = false;
}

// Restore everything that has been shifted
// back in time by UNLAGGED_Reconcile
void UNLAGGED_Restore( AActor *actor )
{
	if (( clientShooter.body != NULL ) && ( reconciliationBlockers == 0 ))
		unlagged_RestoreClient( );

	//Only do anything if the game is currently reconciled
	// [BB] Since reconciledGame can only be true if all necessary checks in UNLAGGED_Reconcile were passed,
	// we don't need to check anything but reconciledGame here.
	// [Spleen] Also need to check for any reconciliationBlockers
	if ( !reconciledGame || ( reconciliationBlockers > 0 ) )
		return;

	//restore the sectors
	unlagged_EachShifted( []( sector_t &sector )
	{
		sector.floorplane.d = sector.floorplane.restoreD;
		sector.ceilingplane.d = sector.ceilingplane.restoreD;
	} );

	//restore the players
	movingBodies = true;
	for (int i = 0; i < MAXPLAYERS; ++i)
	{
		if (playeringame[i] && players[i].mo && !players[i].bSpectating)
		{
			// [Doruk-Aksoy] Reconcile's shooter, the same as `actor`'s within its tic, and kept when a script's shooter is gone (`actor` NULL).
			if ( players + i != reconciledPlayer )
			{
				// [AK] Always restore their height unless it changed during reconciliation (e.g. the player died).
				if ( players[i].mo->height == reconciledHeight[i] )
					players[i].mo->height = players[i].restoreHeight;

				// Do not restore this player's position if the shot resulted in his direct teleportation.
				if ( players[i].mo->x != reconciledPos[i][0] ||
					players[i].mo->y != reconciledPos[i][1] ||
					players[i].mo->z != reconciledPos[i][2] )
				{
					continue;
				}
			}
			else if ( actor == NULL || actor->x != reconciledPos[i][0]
				|| actor->y != reconciledPos[i][1] || actor->z != reconcilledZ )
			{
				continue;
			}

			players[i].mo->SetOrigin( players[i].restorePos[0], players[i].restorePos[1], players[i].restorePos[2] );
			players[i].mo->floorz = players[i].restoreFloorZ;
			players[i].mo->ceilingz = players[i].restoreCeilingZ;
		}
	}
	movingBodies = false;

	reconciledGame = false;
}


// Record the positions of just one player
// in order to be able to reconcile them later
void UNLAGGED_RecordPlayer( player_t *player )
{
	// [BB] Sanity check.
	if ( player == NULL )
		return;

	//Only do anything if it's on a server
	if (NETWORK_GetState() != NETSTATE_SERVER)
		return;

	//find the index
	const int unlaggedIndex = gametic % UNLAGGEDTICS;

	//record the player
	player->unlaggedPos[unlaggedIndex][0] = player->mo->x;
	player->unlaggedPos[unlaggedIndex][1] = player->mo->y;
	player->unlaggedPos[unlaggedIndex][2] = player->mo->z;
	player->unlaggedHeight[unlaggedIndex] = player->mo->height;
}


// Reset the reconciliation buffers of a player
// Should be called when a player is spawned
void UNLAGGED_ResetPlayer( player_t *player )
{
	// [BB] Sanity check.
	if ( player == NULL )
		return;

	// [Kaori-Chani] A spawn is a jump too, on either side.
	UNLAGGED_ForgetOwnPast( player );

	//Only do anything if it's on a server
	if (NETWORK_GetState() != NETSTATE_SERVER)
		return;

	for (int unlaggedIndex = 0; unlaggedIndex < UNLAGGEDTICS; ++unlaggedIndex)
	{
		player->unlaggedPos[unlaggedIndex][0] = player->mo->x;
		player->unlaggedPos[unlaggedIndex][1] = player->mo->y;
		player->unlaggedPos[unlaggedIndex][2] = player->mo->z;
		player->unlaggedHeight[unlaggedIndex] = player->mo->height;
	}
	// [Kaori-Chani] The snapshots' places too, so a shot rewinds to the slots' until the next one.
	zx::netsnapshot::ForgetPlayerPast( static_cast<int>( player - players ));
}


// Record the positions of the sectors
void UNLAGGED_RecordSectors( )
{
	//Only do anything if it's on a server
	if (NETWORK_GetState() != NETSTATE_SERVER)
		return;

	//find the index
	const int unlaggedIndex = gametic % UNLAGGEDTICS;

	// [Kaori-Chani] And which stand elsewhere in any slot, all of a new map's to begin with.
	static int lastIndex = 0;
	if ( movedLeft.Size( ) != static_cast<unsigned int>( numsectors ))
	{
		movedLeft.Resize( numsectors );
		for ( int i = 0; i < numsectors; ++i )
			movedLeft[i] = UNLAGGEDTICS;
	}
	movedSectors.Clear( );

	//record the sectors
	for (int i = 0; i < numsectors; ++i)
	{
		secplane_t &floor = sectors[i].floorplane, &ceiling = sectors[i].ceilingplane;
		if (( floor.d != floor.unlaggedD[lastIndex] )
			|| ( ceiling.d != ceiling.unlaggedD[lastIndex] ))
			movedLeft[i] = UNLAGGEDTICS;
		if ( movedLeft[i] > 0 )
		{
			--movedLeft[i];
			movedSectors.Push( i );
		}
		floor.unlaggedD[unlaggedIndex] = floor.d;
		ceiling.unlaggedD[unlaggedIndex] = ceiling.d;
	}
	lastIndex = unlaggedIndex;
}

bool UNLAGGED_DrawRailClientside ( AActor *attacker )
{
	if ( ( attacker == NULL ) || ( attacker->player == NULL ) )
		return false;

	// [BB] Rails are only client side when unlagged is on.
	if ( ( zadmflags & ZADF_NOUNLAGGED ) || ( ( attacker->player->userinfo.GetClientFlags() & CLIENTFLAGS_UNLAGGED ) == 0 ) )
		return false;

	// [BB] A client should only draw rails for its own player.
	if ( ( NETWORK_GetState() != NETSTATE_SERVER ) && ( ( attacker->player - players ) != consoleplayer ) )
		return false;

	return true;
}

// [BB] If reconciliation moved the actor we hit, this function calculates the offset.
void UNLAGGED_GetHitOffset ( const AActor *attacker, const FTraceResults &trace, TVector3<fixed_t> &hitOffset )
{
	hitOffset.Zero();

	// [Kaori-Chani] A client's own shot, whose puff goes where the player it hit is on its screen.
	if (( clientShooter.body != NULL ) && ( attacker == clientShooter.body )
		&& ( trace.HitType == TRACE_HitActor ))
	{
		fixed_t by[3] = { 0, 0, 0 };
		zx::netsnapshot::RewoundOffset( trace.Actor, by );
		for ( int a = 0; a < 3; ++a )
			hitOffset[a] = by[a];
		return;
	}

	// [BB] The game is not reconciled, so no offset. If the attacker is unknown, we can't calculate the offset.
	if ( ( reconciledGame == false ) || ( attacker == NULL ) )
		return;

	// [BB] No reconciliation no offset.
	// [Kaori-Chani] The shooter Reconcile rewound for has one on this very tic too.
	if (( attacker->player != reconciledPlayer )
		&& ( UNLAGGED_Gametic( attacker->player ) == gametic ))
		return;

	if ( ( trace.HitType == TRACE_HitActor ) && trace.Actor && trace.Actor->player )
	{
		const player_t *hitPlayer = trace.Actor->player;
		hitOffset = hitPlayer->restorePos - reconciledPos[hitPlayer - players];
	}
}

bool UNLAGGED_IsReconciled ( )
{
  return reconciledGame;
}

void UNLAGGED_AddReconciliationBlocker ( )
{
	reconciliationBlockers++;
}

void UNLAGGED_RemoveReconciliationBlocker ( )
{
	if ( reconciliationBlockers == 0 )
		I_Error("UNLAGGED_RemoveReconciliationBlocker called when reconciliationBlockers == 0");
	else
		reconciliationBlockers--;
}

void UNLAGGED_SpawnDebugActors ( )
{
	const PClass *pType = PClass::FindClass( "UnlaggedDebugActor" );
	if ( pType == NULL )
		I_FatalError( "To spawn unlagged debug actors a DECORATE actor called \"UnlaggedDebugActor\" needs to be defined!\n" );

	// [BB] Since there is no function that lets the server instruct a client to spawn an actor
	// of a certain type at a specified position without actually having such an actor at that
	// position (and I don't feel like adding such a thing just for this debug function) we
	// create and move a dummy actor here.
	AActor *pActor = Spawn( pType, 0, 0, 0, NO_REPLACE );
	if ( pActor )
	{
		for ( ULONG ulPlayer = 0; ulPlayer < MAXPLAYERS; ++ulPlayer )
		{
			if ( SERVER_IsValidClient( ulPlayer ) == false )
				continue;

			const int unlaggedGametic = UNLAGGED_Gametic( &players[ulPlayer] );
			const int drawnTic = UNLAGGED_DrawnTic( &players[ulPlayer] );

			if (( unlaggedGametic == gametic ) && ( drawnTic < 0 ))
				continue;

			for ( ULONG ulIdx = 0; ulIdx < MAXPLAYERS; ++ulIdx )
			{
				if ( ( ulPlayer == ulIdx ) || ( PLAYER_IsValidPlayerWithMo ( ulIdx ) == false )
					|| players[ulIdx].bSpectating )
					continue;

				TVector3<fixed_t> pos;
				fixed_t height;
				unlagged_PlaceAt( players[ulIdx], unlaggedGametic, &players[ulPlayer], pos,
					height );
				pActor->x = pos[0];
				pActor->y = pos[1];
				pActor->z = pos[2];

				SERVERCOMMANDS_SpawnThingNoNetID( pActor, ulPlayer, SVCF_ONLYTHISCLIENT );
			}
		}
		// [BB] Get rid ot the dummy actor.
		pActor->Destroy();
	}
}
