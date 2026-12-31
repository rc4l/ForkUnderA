//-----------------------------------------------------------------------------
//
// Skulltag Source
// Copyright (C) 2003 Brad Carney
// Copyright (C) 2007-2012 Skulltag Development Team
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
// Filename: sv_commands.cpp
//
// Description: Contains a set of functions that correspond to each message a server
// can send out. Each functions handles the send out of each message.
//
//-----------------------------------------------------------------------------

#include "chat.h"
#include "cooperative.h"
#include "deathmatch.h"
#include "doomtype.h"
#include "duel.h"
#include "g_game.h"
#include "gamemode.h"
#include "gi.h"
#include "invasion.h"
#include "joinqueue.h"
#include "lastmanstanding.h"
#include "network.h"
#include "p_local.h"
#include "p_spec.h"
#include "p_terrain.h"
#include "features/trnslate/computation/trnslate_compute.h"   // [Doruk-Aksoy] ComputeWriteTranslationRange
#include "features/acs-parity/computation/acsparity_compute.h"   // [Doruk-Aksoy] ParticleSpawn
#include "r_state.h"
#include "sbar.h"
#include "sv_commands.h"
#include "features/net-snapshot/capture.h"   // [Kaori-Chani] what the snapshot carries instead
#include "features/net-snapshot/computation/modeltext_compute.h"   // [Kaori-Chani] model text
#include "features/net-protocol/lineflags.h"
#include "features/net-replication/statechange.h"   // [MGOOOOOO] FlagsTold, SizeTold
#include "features/net-replication/statesounds.h"   // [MGOOOOOO] StateSoundScope
#include "features/portals/portals.h"   // [Doruk-Aksoy] P_LinePortalDestination
#include "features/skywire/computation/sky_wire_compute.h"
#include "features/hitboxviz/hitboxviz.h"
#include "features/quake-movement/quakemove.h"
#include "sv_main.h"
#include "team.h"
#include "survival.h"
#include "vectors.h"
#include "v_palette.h"
#include "r_data/r_translate.h"
#include "domination.h"
#include "p_acs.h"
#include "templates.h"
#include "a_movingcamera.h"
#include "po_man.h"
#include "i_system.h"
#include "r_data/colormaps.h"
#include "network_enums.h"
#include "decallib.h"
#include "network/netcommand.h"
#include "network/servercommands.h"
#include "maprotation.h"
#include "voicechat.h"
#include "d_netinf.h"
#include "callvote.h"
#include "features/damage-taken/damagetaken.h"
#include "features/net-session/computation/joinupdate_compute.h"
#include "features/sound-amplify/computation/sound_amplify_compute.h"   // [Doruk-Aksoy] a sound command's volume byte
#include "d_dehacked.h"	// [Doruk-Aksoy] DEH_FrameNumber, for frames sent by DeHackEd number
#include "features/mbf21/computation/dehframes_compute.h"
#include "computation/psprite_overlay_compute.h"	// [Doruk-Aksoy] whose state line an overlay command takes
#include "features/hudmsg-layers/hudlayers.h"   // [Doruk-Aksoy] a HudMessage's layer bits
#include "features/decorate-uzdoom/computation/weaponparams_compute.h"	// [Doruk-Aksoy] ComputeRailgunExtended
#include "features/burrow/burrow.h"   // [MGOOOOOO] the burrow properties SetThingProperty carries
#include "features/sticky/sticky.h"   // [MGOOOOOO] FuaThingStick's WireStick, and StickHostAlpha on SetThingProperty
#include "features/attach-light/computation/attachlight_compute.h"	// [Doruk-Aksoy] FuaThingUserLight's UserLight
#include "features/view-fog/computation/viewfog_compute.h"	// [Doruk-Aksoy] FuaSetViewFog's FogWire
#include "features/reverse-gravity/reversegravity.h"	// [MGOOOOOO] Reversed, the reverse gravity gate
#include "features/actor-refs/netrefs.h"	// [Doruk-Aksoy] SendPlayerBody
#include "features/portals/portals.h"	// [Doruk-Aksoy] P_GetDefaultSkybox

CVAR (Bool, sv_showwarnings, false, CVAR_GLOBALCONFIG|CVAR_ARCHIVE)

EXTERN_CVAR( Float, sv_aircontrol )
EXTERN_CVAR( Bool, sv_unlimited_pickup )

//*****************************************************************************
//	FUNCTIONS

// [BB] Check if the actor has a valid net ID. Returns true if it does, returns false and prints a warning if not.
bool EnsureActorHasNetID( const AActor *pActor )
{
	if ( pActor == NULL )
		return false;

	if ( pActor->NetID == 0 )
	{
		// [Kaori-Chani] features/net-snapshot: a routed cosmetic has no NetID by design, so the
		// warning would fire for every one of them (fua_snap_cosmetic_events 2).
		if ( zx::netsnapshot::CosmeticRouted( pActor ))
			return false;
		if ( sv_showwarnings && !( pActor->NetworkFlags & NETFL_SERVERSIDEONLY ) )
			Printf ( "Warning: Actor %s doesn't have a netID and therefore can't be manipulated online!\n", pActor->GetClass()->TypeName.GetChars() );
		return false;
	}
	else
		return true;
}

//*****************************************************************************
//
// [BB] Check if the actor already was updated during this tic, and alters ulBits accorindly.
void RemoveUnnecessaryPositionUpdateFlags( AActor *pActor, ULONG &ulBits )
{
	const ZxNetDelta &sent = pActor->NetDelta( );
	if ( (sent.lastNetXUpdateTic == gametic) && (pActor->lastX == pActor->x) )
		ulBits  &= ~CM_X;
	if ( (sent.lastNetYUpdateTic == gametic) && (pActor->lastY == pActor->y) )
		ulBits  &= ~CM_Y;
	if ( (sent.lastNetZUpdateTic == gametic) && (pActor->lastZ == pActor->z) )
		ulBits  &= ~CM_Z;
	if ( (sent.lastNetVelXUpdateTic == gametic) && (sent.lastVelx == pActor->velx) )
		ulBits  &= ~CM_VELX;
	if ( (sent.lastNetVelYUpdateTic == gametic) && (sent.lastVely == pActor->vely) )
		ulBits  &= ~CM_VELY;
	if ( (sent.lastNetVelZUpdateTic == gametic) && (sent.lastVelz == pActor->velz) )
		ulBits  &= ~CM_VELZ;
	if ( (sent.lastNetMovedirUpdateTic == gametic) && (sent.lastMovedir == pActor->movedir) )
		ulBits  &= ~CM_MOVEDIR;
}

//*****************************************************************************
//
// [BB] Mark the actor as updated according to ulBits.
void ActorNetPositionUpdated( AActor *pActor, ULONG &ulBits )
{
	// [Doruk-Aksoy] features/actor-layout: the sent motion's block is made only for an actor a MoveThing goes out for.
	if (( ulBits & ( CM_X|CM_Y|CM_Z|CM_VELX|CM_VELY|CM_VELZ|CM_MOVEDIR )) == 0 )
		return;
	ZxNetDelta &sent = pActor->NetDeltaW( );
	if ( ulBits & CM_X )
	{
		sent.lastNetXUpdateTic = gametic;
		pActor->lastX = pActor->x;
	}
	if ( ulBits & CM_Y )
	{
		sent.lastNetYUpdateTic = gametic;
		pActor->lastY = pActor->y;
	}
	if ( ulBits & CM_Z )
	{
		sent.lastNetZUpdateTic = gametic;
		pActor->lastZ = pActor->z;
	}
	if ( ulBits & CM_VELX )
	{
		sent.lastNetVelXUpdateTic = gametic;
		sent.lastVelx = pActor->velx;
	}
	if ( ulBits & CM_VELY )
	{
		sent.lastNetVelYUpdateTic = gametic;
		sent.lastVely = pActor->vely;
	}
	if ( ulBits & CM_VELZ )
	{
		sent.lastNetVelZUpdateTic = gametic;
		sent.lastVelz = pActor->velz;
	}
	if ( ulBits & CM_MOVEDIR )
	{
		sent.lastNetMovedirUpdateTic = gametic;
		sent.lastMovedir = pActor->movedir;
	}
}
//*****************************************************************************
//
// [BB/WS] Tell clients to re-use their last updated position. This saves a lot of bandwidth.
void CheckPositionReuse( AActor *pActor, ULONG &ulBits )
{
	if ( ulBits & CM_X && pActor->lastX == pActor->x )
	{
		ulBits &= ~CM_X;
		ulBits |= CM_REUSE_X;
	}
	if ( ulBits & CM_Y && pActor->lastY == pActor->y )
	{
		ulBits &= ~CM_Y;
		ulBits |= CM_REUSE_Y;
	}
	if ( ulBits & CM_Z && pActor->lastZ == pActor->z )
	{
		ulBits &= ~CM_Z;
		ulBits |= CM_REUSE_Z;
	}
}

//*****************************************************************************
//
// [AK] Checks if two players are teammates.
bool PlayersAreTeammates( const unsigned int playerOne, const unsigned int playerTwo )
{
	const bool playerOneSpectating = PLAYER_IsTrueSpectator( &players[playerOne] );
	const bool playerTwoSpectating = PLAYER_IsTrueSpectator( &players[playerTwo] );

	// If either player is not on a team, return false.
	if ((( players[playerOne].bOnTeam == false ) || ( players[playerTwo].bOnTeam == false )) && (( playerOneSpectating == false ) || ( playerTwoSpectating == false )))
		return false;

	// If the players are not on the same team, return false.
	if (( players[playerOne].Team != players[playerTwo].Team ) && (( playerOneSpectating != playerTwoSpectating ) || ( playerTwoSpectating == false )))
		return false;

	return true;
}

//*****************************************************************************
//
// [AK] Sends a private message sent to/from the server to all in-game RCON clients.
void SendPrivateMessageToRCONClients( ServerCommands::PlayerSay &command, ULONG ulPlayer, bool bServerSent )
{
	command.SetPlayerNumber( ulPlayer );
	command.SetMode( bServerSent ? CHATMODE_PRIVATE_RCON_SEND : CHATMODE_PRIVATE_RCON_RECEIVE );

	for ( ULONG ulIdx = 0; ulIdx < MAXPLAYERS; ulIdx++ )
	{
		if ( SERVER_IsValidClient( ulIdx ) == false )
			continue;

		// [AK] Also ignore the player who sent/received the message.
		if (( ulIdx != ulPlayer ) && ( SERVER_GetClient( ulIdx )->bRCONAccess ))
			command.sendCommandToClients( ulIdx, SVCF_ONLYTHISCLIENT );
	}
}

//*****************************************************************************
//
void SERVERCOMMANDS_Ping( unsigned int time )
{
	ServerCommands::Ping command;
	command.SetTime( time );
	command.sendCommandToClients();
}

//*****************************************************************************
//
void SERVERCOMMANDS_Nothing( ULONG ulPlayer, bool bReliable )
{
	if ( SERVER_IsValidClient( ulPlayer ) == false )
		return;

	NetCommand command( SVC_NOTHING );
	command.setUnreliable( bReliable == false );
	command.sendCommandToOneClient( ulPlayer );
}

//*****************************************************************************
//
void SERVERCOMMANDS_BeginSnapshot( ULONG ulPlayer )
{
	if ( SERVER_IsValidClient( ulPlayer ) == false )
		return;

	ServerCommands::BeginSnapshot().sendCommandToClients( ulPlayer, SVCF_ONLYTHISCLIENT );
}

//*****************************************************************************
//
void SERVERCOMMANDS_EndSnapshot( ULONG ulPlayer )
{
	if ( SERVER_IsValidClient( ulPlayer ) == false )
		return;

	ServerCommands::EndSnapshot().sendCommandToClients( ulPlayer, SVCF_ONLYTHISCLIENT );
}

//*****************************************************************************
//*****************************************************************************
//
void SERVERCOMMANDS_SpawnPlayer( ULONG ulPlayer, LONG lPlayerState, ULONG ulPlayerExtra, ServerCommandFlags flags, bool bMorph )
{
	if ( PLAYER_IsValidPlayer( ulPlayer ) == false )
		return;

	// [Doruk-Aksoy] features/actor-refs: the body count first, which net refs to this body carry.
	zx::actorrefs::SendPlayerBody( static_cast<int>( ulPlayer ), ulPlayerExtra, flags );

	ServerCommands::SpawnPlayer command;
	command.SetPlayer( &players[ulPlayer] );
	command.SetPriorState( lPlayerState );
	command.SetIsBot( players[ulPlayer].bIsBot );
	command.SetIsSpectating( players[ulPlayer].bSpectating );
	command.SetIsDeadSpectator( players[ulPlayer].bDeadSpectator );
	command.SetIsMorphed( bMorph );
	command.SetNetid( players[ulPlayer].mo->NetID );
	command.SetAngle( players[ulPlayer].mo->angle );
	command.SetX( players[ulPlayer].mo->x );
	command.SetY( players[ulPlayer].mo->y );
	command.SetZ( players[ulPlayer].mo->z );
	command.SetPlayerClass( players[ulPlayer].CurrentPlayerClass );
	// command.addByte( players[ulPlayer].userinfo.GetPlayerClassNum() );
	command.SetMorphedClass( players[ulPlayer].mo ? players[ulPlayer].mo->GetClass() : NULL );
	command.SetMorphStyle( players[ulPlayer].MorphStyle );
	command.sendCommandToClients( ulPlayerExtra, flags );

	// [BB]: If the player still has any cheats activated from the last level, tell
	// him about it. Not doing this leads for example to jerky movement on client side
	// in case of NOCLIP.
	// We don't have to tell about CF_NOTARGET, since it's only used on the server.
	if( players[ulPlayer].cheats && players[ulPlayer].cheats != CF_NOTARGET )
		SERVERCOMMANDS_SetPlayerCheats( ulPlayer, ulPlayer, SVCF_ONLYTHISCLIENT );
}

//*****************************************************************************
//
void SERVERCOMMANDS_MovePlayer( ULONG ulPlayer, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	ULONG ulPlayerFlags = 0;

	if ( PLAYER_IsValidPlayerWithMo( ulPlayer ) == false )
		return;

	// [BB] Check if ulPlayer is pressing any attack buttons.
	if ( players[ulPlayer].cmd.ucmd.buttons & BT_ATTACK )
		ulPlayerFlags |= PLAYER_ATTACK;
	if ( players[ulPlayer].cmd.ucmd.buttons & BT_ALTATTACK )
		ulPlayerFlags |= PLAYER_ALTATTACK;

	// [AK] Check if the player is crouching.
	if ( players[ulPlayer].crouchdir >= 0 )
		ulPlayerFlags |= PLAYER_CROUCHING;

	// [rc4l] features/quake-movement: Quake friction runs AFTER the move, so by the time this
	// command is built mo->vel* has already been damped this tic. Clients damp it again on receipt,
	// so send the pre-friction value the client is expected to start from. Same fields, same byte
	// count -- only the value differs, and only for Quake-movement pawns. Resolved before the
	// SENDVEL flags below, because those decide whether the value travels at all: deriving them
	// from the post-friction velocity could clear a component the pre-friction value still has.
	const bool bQuakeMovement = zx::quakemove::UsesQuakeMovement( players[ulPlayer].mo );
	const fixed_t velx = bQuakeMovement ? players[ulPlayer].ServerXYZVel[0] : players[ulPlayer].mo->velx;
	const fixed_t vely = bQuakeMovement ? players[ulPlayer].ServerXYZVel[1] : players[ulPlayer].mo->vely;
	const fixed_t velz = bQuakeMovement ? players[ulPlayer].ServerXYZVel[2] : players[ulPlayer].mo->velz;

	// [AK] Ideally, we should only need to send the player's velocity if it's not zero.
	// Otherwise, the client can set the velocity to zero by themselves.
	if ( velx )
		ulPlayerFlags |= PLAYER_SENDVELX;
	if ( vely )
		ulPlayerFlags |= PLAYER_SENDVELY;
	if ( velz )
		ulPlayerFlags |= PLAYER_SENDVELZ;

	// [AK] Check if the player is standing on a moving lift. This tells clients to clamp the player onto
	// the floor of whatever sector they end up in, making them not appeary jittery on lifts moving downward.
	// [MGOOOOOO] features/reverse-gravity: a reversed player's lift is a moving ceiling.
	const AActor *liftMo = players[ulPlayer].mo;
	const bool liftRev = zx::reversegravity::Reversed( liftMo );
	if ( zx::reversegravity::ComputeOnMovingGround( liftRev, zx::reversegravity::GroundGap( liftRev, liftMo ).Raw( ),
		( liftMo->floorsector != NULL ) && ( liftMo->floorsector->floordata != NULL ), ( liftMo->ceilingsector != NULL ) && ( liftMo->ceilingsector->ceilingdata != NULL )))
		ulPlayerFlags |= PLAYER_ONLIFT;

	ServerCommands::MovePlayer fullCommand;
	fullCommand.SetPlayer ( &players[ulPlayer] );
	fullCommand.SetFlags( ulPlayerFlags | PLAYER_VISIBLE );
	fullCommand.SetX( players[ulPlayer].mo->x );
	fullCommand.SetY( players[ulPlayer].mo->y );
	fullCommand.SetZ( players[ulPlayer].mo->z );
	fullCommand.SetAngle( players[ulPlayer].mo->angle );
	fullCommand.SetVelx( velx );
	fullCommand.SetVely( vely );
	fullCommand.SetVelz( velz );

	ServerCommands::MovePlayer stubCommand = fullCommand;
	stubCommand.SetFlags( ulPlayerFlags );

	for ( ClientIterator it ( ulPlayerExtra, flags ); it.notAtEnd(); ++it )
	{
		if ( SERVER_IsPlayerVisible( *it, ulPlayer ))
			fullCommand.sendCommandToClients( *it, SVCF_ONLYTHISCLIENT );
		else
			stubCommand.sendCommandToClients( *it, SVCF_ONLYTHISCLIENT );
	}
}

//*****************************************************************************
//
void SERVERCOMMANDS_DamagePlayer( ULONG ulPlayer )
{
	ULONG		ulArmorPoints;
	AInventory	*pArmor;
	PalEntry	painFlash;
	bool		bSendDamageType = false;

	if ( PLAYER_IsValidPlayer( ulPlayer ) == false )
		return;

	// Determine how much armor the damaged player now has, so we can send that information.
	if ( players[ulPlayer].mo == NULL )
		ulArmorPoints = 0;
	else
	{
		// Search the player's inventory for armor.
		pArmor = players[ulPlayer].mo->FindInventory< ABasicArmor >( );

		// If the player doesn't possess any armor, then his armor points are 0.
		ulArmorPoints = ( pArmor != NULL ) ? pArmor->Amount : 0;

		// [AK] Check if the player's class has a special pain flash for the damage type they just
		// received. If it does, then we'll also send the damage type under a different command so
		// that the pain flash appears properly on the client's screen.
		if ( players[ulPlayer].mo->GetClass( )->ActorInfo->GetPainFlash( players[ulPlayer].mo->DamageTypeReceived, &painFlash ))
			bSendDamageType = true;
	}

	ServerCommands::DamagePlayer fullCommand;
	fullCommand.SetPlayer( &players[ulPlayer] );
	fullCommand.SetHealth( players[ulPlayer].health );
	fullCommand.SetArmor( ulArmorPoints );
	fullCommand.SetAttacker( players[ulPlayer].attacker );

	for ( ClientIterator it; it.notAtEnd(); ++it )
	{
		// [EP] Send the updated health and armor of the player who's being damaged to this client
		// only if this client is allowed to know.
		if ( SERVER_IsPlayerAllowedToKnowHealth( *it, ulPlayer ))
		{
			// [AK] If we're going to send the damage type, make sure that this client is watching the
			// player. Otherwise, they don't need to know the damage type.
			if (( bSendDamageType ) && ( SERVER_GetClient( *it )->ulDisplayPlayer == ulPlayer ))
				SERVERCOMMANDS_DamagePlayerWithType( ulPlayer, ulArmorPoints, *it );
			else
				fullCommand.sendCommandToClients( *it, SVCF_ONLYTHISCLIENT );
		}
	}
}

//*****************************************************************************
//
void SERVERCOMMANDS_DamagePlayerWithType( ULONG ulPlayer, ULONG ulArmorPoints, ULONG ulPlayerExtra )
{
	ServerCommands::DamagePlayerWithType command;
	command.SetPlayer( &players[ulPlayer] );
	command.SetHealth( players[ulPlayer].health );
	command.SetArmor( ulArmorPoints );
	command.SetDamageType( players[ulPlayer].mo->DamageTypeReceived.GetChars() );
	command.SetAttacker( players[ulPlayer].attacker );

	command.sendCommandToClients( ulPlayerExtra, SVCF_ONLYTHISCLIENT );
}

//*****************************************************************************
//
void SERVERCOMMANDS_FuaDamageTaken( ULONG ulPlayer, const zx::damagetaken::Report &report )
{
	ServerCommands::FuaDamageTaken command;
	command.SetMapTime( report.mapTime );
	command.SetDamage( report.damage );
	command.SetArmorAbsorbed( report.armorAbsorbed );
	command.SetHealthLost( report.healthLost );
	command.SetAttackerPlayer( report.attackerPlayer );
	command.SetAttackerClass( report.attackerClass );
	command.SetWeaponClass( report.weaponClass );
	command.SetDamageType( report.damageType );
	command.SetLethal( report.lethal );

	command.sendCommandToClients( ulPlayer, SVCF_ONLYTHISCLIENT );
}

//*****************************************************************************
//
// [Doruk-Aksoy] ACS SetMusicVolume's factor, to every client or, with SVCF_ONLYTHISCLIENT, a joiner.
void SERVERCOMMANDS_FuaSoundVolume( AActor *pActor, int channel, float volume, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( EnsureActorHasNetID( pActor ) == false )
		return;

	ServerCommands::FuaSoundVolume command;
	command.SetActor( pActor );
	command.SetChannel( channel );
	command.SetVolume( ComputeSoundVolumeToWire( volume ));
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
// [Doruk-Aksoy] features/decorate-uzdoom: A_SoundPitch on an actor's channel, to every client or, with SVCF_ONLYTHISCLIENT, a joiner.
void SERVERCOMMANDS_FuaSoundPitch( AActor *pActor, int channel, int pitch, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( EnsureActorHasNetID( pActor ) == false )
		return;

	ServerCommands::FuaSoundPitch command;
	command.SetActor( pActor );
	command.SetChannel( channel );
	command.SetPitch( pitch );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
// [Doruk-Aksoy] features/decorate-uzdoom: an actor sound that starts startTime seconds in, which SoundActor cannot carry.
void SERVERCOMMANDS_FuaSoundActorAt( AActor *pActor, int channel, const char *pszSound, float fVolume, float fAttenuation, int pitch, float startTime, bool bIfNotPlaying, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( EnsureActorHasNetID( pActor ) == false )
		return;

	zx::netreplication::StateSoundScope::Told( pActor, channel, pszSound );
	ServerCommands::FuaSoundActorAt command;
	command.SetActor( pActor );
	command.SetChannel( channel );
	command.SetSound( pszSound );
	command.SetVolume( ComputeSoundVolumeToWire( fVolume ));
	command.SetAttenuation( NETWORK_AttenuationFloatToInt( fAttenuation ));
	command.SetPitch( pitch );
	command.SetStartTime( startTime );
	command.SetIfNotPlaying( bIfNotPlaying );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
// [MGOOOOOO] features/burrow: a missile's burrow, the run the server follows, so a client's copy follows the same tunnel.
void SERVERCOMMANDS_FuaThingBurrow( AActor *pActor, const zx::burrow::WireRun &run, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( EnsureActorHasNetID( pActor ) == false )
		return;

	ServerCommands::FuaThingBurrow command;
	command.SetActor( pActor );
	command.SetX( run.x );
	command.SetY( run.y );
	command.SetZ( run.z );
	command.SetVelX( run.vx );
	command.SetVelY( run.vy );
	command.SetVelZ( run.vz );
	command.SetGravity( run.gravity );
	command.SetOutcome( run.outcome );
	command.SetFaces( run.faces );
	command.SetSides( run.sides );
	command.SetUEntry( run.uEntry );
	command.SetUIn( run.uIn );
	command.SetUOutStart( run.uOutStart );
	command.SetUOut( run.uOut );
	command.SetUExit( run.uExit );
	command.SetTIn( run.tIn );
	command.SetTOutStart( run.tOutStart );
	command.SetTOut( run.tOut );
	command.SetT( run.t );
	command.SetFlags( run.flags );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
// [MGOOOOOO] features/sticky: an actor's stick or release, the server's word, which a client's copy follows from its own copy of the host.
void SERVERCOMMANDS_FuaThingStick( AActor *pActor, const zx::sticky::WireStick &stick, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( EnsureActorHasNetID( pActor ) == false )
		return;

	ServerCommands::FuaThingStick command;
	command.SetActor( pActor );
	command.SetAnchor( stick.anchor );
	command.SetStuckTo( stick.stuckTo );
	command.SetFlags( stick.flags );
	command.SetRef( stick.ref );
	command.SetLine( stick.line );
	command.SetOffsetX( stick.ox );
	command.SetOffsetY( stick.oy );
	command.SetOffsetZ( stick.oz );
	command.SetAngle( static_cast<int>( stick.angle ));
	command.SetTics( stick.tics );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
// [Doruk-Aksoy] features/attach-light: a light DECORATE attached by id, its GLDEFS name or its own type, colour, sizes and flags.
void SERVERCOMMANDS_FuaThingUserLight( AActor *pActor, const zx::attachlight::UserLight &light, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Doruk-Aksoy] features/net-snapshot: not sent for an actor the snapshot carries instead, as SetThingViewAngles.
	if ( zx::netsnapshot::SuppressesLegacy( pActor, SNAPLEGACY_EXISTENCE ))
		return;

	if ( EnsureActorHasNetID( pActor ) == false )
		return;

	ServerCommands::FuaThingUserLight command;
	command.SetActor( pActor );
	command.SetId( FName( ENamedName( light.id )).GetChars( ));
	command.SetDef( light.def != NAME_None ? FName( ENamedName( light.def )).GetChars( ) : "" );
	command.SetType( light.type );
	command.SetColor( static_cast<int>( light.color ));
	command.SetRadius1( light.radius1 );
	command.SetRadius2( light.radius2 );
	command.SetFlags( light.flags );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
// [Doruk-Aksoy] features/attach-light: A_RemoveLight's id.
void SERVERCOMMANDS_FuaRemoveThingUserLight( AActor *pActor, const char *id, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( zx::netsnapshot::SuppressesLegacy( pActor, SNAPLEGACY_EXISTENCE ))
		return;

	if ( EnsureActorHasNetID( pActor ) == false )
		return;

	ServerCommands::FuaRemoveThingUserLight command;
	command.SetActor( pActor );
	command.SetId( id );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

// [Kaori-Chani] features/net-snapshot: a sector's skyboxes by net id and its no-skybox bits.
void SERVERCOMMANDS_FuaSectorSkybox( sector_t *pSector, unsigned short ceiling,
	unsigned short floor, bool noCeiling, bool noFloor, ULONG ulPlayerExtra,
	ServerCommandFlags flags )
{
	ServerCommands::FuaSectorSkybox command;
	command.SetSector( pSector );
	command.SetCeiling( ceiling );
	command.SetFloor( floor );
	command.SetNoCeiling( noCeiling );
	command.SetNoFloor( noFloor );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
// [Doruk-Aksoy] features/change-model: an actor's changed models as their text, to every client or, with SVCF_ONLYTHISCLIENT, a joiner.
void SERVERCOMMANDS_FuaThingModelData( AActor *pActor, const char *data, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: at level 3 too, where a mirror draws its own models,
	// but not for a routed cosmetic, whose client copy changes its own.
	if (( pActor != NULL ) && ( zx::netsnapshot::ComputeModelTextSends( pActor->NetID != 0,
		zx::netsnapshot::CosmeticRouted( pActor )) == false ))
		return;

	if ( EnsureActorHasNetID( pActor ) == false )
		return;

	ServerCommands::FuaThingModelData command;
	command.SetActor( pActor );
	command.SetData( data );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
// [Doruk-Aksoy] features/change-model: the same for an item a player carries, by its player and class.
void SERVERCOMMANDS_FuaPlayerItemModelData( ULONG ulPlayer, const PClass *item, const char *data, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayer( ulPlayer ) == false )
		return;

	ServerCommands::FuaPlayerItemModelData command;
	command.SetPlayer( &players[ulPlayer] );
	command.SetItem( item );
	command.SetData( data );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
// [Doruk-Aksoy] features/acs-player-fields: a pawn's field by its place in the table, to every client or, with SVCF_ONLYTHISCLIENT, a joiner.
void SERVERCOMMANDS_FuaSetPlayerField( AActor *pActor, int field, int element, int value, const char *text, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( EnsureActorHasNetID( pActor ) == false )
		return;

	ServerCommands::FuaSetPlayerField command;
	command.SetActor( pActor );
	command.SetField( field );
	command.SetElement( element );
	command.SetValue( value );
	command.SetText( text );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetThingSpriteFrame( AActor *pActor, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: not sent for an actor the snapshot carries instead,
	// whose props carry the copied sprite.
	if ( zx::netsnapshot::SuppressesLegacySprite( pActor, ( flags & SVCF_ONLYTHISCLIENT ) == 0 ))
		return;

	if ( EnsureActorHasNetID( pActor ) == false )
		return;

	ServerCommands::SetThingSpriteFrame command;
	command.SetActor( pActor );
	command.SetSprite( pActor->sprite );
	command.SetFrame( pActor->frame );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
// [Doruk-Aksoy] A thing's view angles, which A_SetViewAngle, A_SetViewPitch and A_SetViewRoll set.
void SERVERCOMMANDS_SetThingViewAngles( AActor *pActor, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Doruk-Aksoy] features/net-snapshot: not sent for an actor the snapshot carries instead.
	if ( zx::netsnapshot::SuppressesLegacy( pActor, SNAPLEGACY_EXISTENCE ))
		return;

	if ( EnsureActorHasNetID( pActor ) == false )
		return;

	ServerCommands::SetThingViewAngles command;
	command.SetActor( pActor );
	command.SetYaw( pActor->Ext().ViewYaw );
	command.SetPitch( pActor->Ext().ViewPitch );
	command.SetRoll( pActor->Ext().ViewRoll );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_FuaSetMusicVolume( float volume, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	ServerCommands::FuaSetMusicVolume command;
	command.SetVolume( volume );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
// [Doruk-Aksoy] features/acs-shaders: a post-process shader on or off, to every client or, with SVCF_ONLYTHISCLIENT, one.
void SERVERCOMMANDS_FuaSetShaderEnabled( const char *shader, bool own, bool enabled, int remainingTics, int elapsedTics, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	ServerCommands::FuaSetShaderEnabled command;
	command.SetShader( shader );
	command.SetOwn( own );
	command.SetEnabled( enabled );
	command.SetDuration( remainingTics );
	command.SetElapsed( elapsedTics );
	command.SetServerTic( gametic );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
// [Doruk-Aksoy] features/view-fog: a whole view fog, to every client or, with SVCF_ONLYTHISCLIENT, one.
void SERVERCOMMANDS_FuaSetViewFog( bool own, const zx::viewfog::FogWire &wire, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	ServerCommands::FuaSetViewFog command;
	command.SetOwn( own );
	command.SetState( wire.state );
	command.SetRgb( (int)wire.rgb );
	command.SetStart( wire.start );
	command.SetEnd( wire.end );
	command.SetToVscale( wire.toVscale );
	command.SetFadeLeft( wire.fadeLeft );
	command.SetFade( wire.fade );
	command.SetVscale( wire.shape.vscale );
	command.SetCentre( wire.shape.centre );
	command.SetTid( wire.shape.tid );
	command.SetCurve( wire.shape.curve );
	command.SetAmplitude( wire.shape.amplitude );
	command.SetScale( wire.shape.scale );
	command.SetSpeed( wire.shape.speed );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
// [Doruk-Aksoy] features/acs-shaders: one uniform of a post-process shader, kind 0 an int and 1 to 4 that many floats.
void SERVERCOMMANDS_FuaSetShaderUniform( const char *shader, const char *uniform, bool own, int kind, const double values[4], ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	ServerCommands::FuaSetShaderUniform command;
	command.SetShader( shader );
	command.SetUniform( uniform );
	command.SetOwn( own );
	command.SetKind( kind );
	command.SetIntValue( kind == 0 ? int( values[0] ) : 0 );
	command.SetX( float( values[0] ));
	command.SetY( float( values[1] ));
	command.SetZ( float( values[2] ));
	command.SetW( float( values[3] ));
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_FuaSetActorMaterial( AActor *actor, const char *material, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: not sent for an actor the snapshot carries instead.
	if ( zx::netsnapshot::SuppressesLegacy( actor, SNAPLEGACY_EXISTENCE ))
		return;

	if ( !EnsureActorHasNetID( actor ) )
		return;

	ServerCommands::FuaSetActorMaterial command;
	command.SetActor( actor );
	command.SetMaterial( material );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_FuaSetActorUniform( AActor *actor, int uniform, int kind, const double values[4], ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: not sent for an actor the snapshot carries instead.
	if ( zx::netsnapshot::SuppressesLegacy( actor, SNAPLEGACY_EXISTENCE ))
		return;

	if ( !EnsureActorHasNetID( actor ) )
		return;

	ServerCommands::FuaSetActorUniform command;
	command.SetActor( actor );
	command.SetUniform( uniform );
	command.SetKind( kind );
	command.SetIntValue( kind == 0 ? int( values[0] ) : 0 );
	command.SetX( float( values[0] ));
	command.SetY( float( values[1] ));
	command.SetZ( float( values[2] ));
	command.SetW( float( values[3] ));
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_KillPlayer( ULONG ulPlayer, AActor *pSource, AActor *pInflictor, FName MOD )
{
	if ( PLAYER_IsValidPlayer( ulPlayer ) == false )
		return;

	const PClass *weaponType = NULL;

	// [TP] FIXME: Wouldn't it be miles easier to find find the killing player with pSource->player?
	for ( ULONG ulIdx = 0; ulIdx < MAXPLAYERS; ulIdx++ )
	{
		if (( playeringame[ulIdx] == false ) ||
			( players[ulIdx].mo == NULL ))
		{
			continue;
		}

		if ( players[ulIdx].mo == pSource )
		{
			if ( players[ulIdx].ReadyWeapon != NULL )
				weaponType = players[ulIdx].ReadyWeapon->GetClass();
			break;
		}
	}

	ServerCommands::KillPlayer command;
	command.SetPlayer( &players[ulPlayer] );
	command.SetSource( pSource );
	command.SetInflictor( pInflictor );
	// [BB] We only send the health as short, so make sure that it doesn't exceed the corresponding range.
	command.SetHealth( clamp ( players[ulPlayer].mo->health, SHRT_MIN, SHRT_MAX ));
	command.SetMOD( MOD.GetChars() );
	command.SetDamageType( players[ulPlayer].mo->DamageType.GetChars() );
	command.SetWeaponType( weaponType );
	command.sendCommandToClients();
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetPlayerHealth( ULONG ulPlayer, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayer( ulPlayer ) == false )
		return;

	ServerCommands::SetPlayerHealth command;
	command.SetPlayer( &players[ulPlayer] );
	command.SetHealth( players[ulPlayer].health );

	for ( ClientIterator it ( ulPlayerExtra, flags ); it.notAtEnd(); ++it )
	{
		if ( SERVER_IsPlayerAllowedToKnowHealth( *it, ulPlayer ))
			command.sendCommandToClients( *it, SVCF_ONLYTHISCLIENT );
	}
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetPlayerArmor( ULONG ulPlayer, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayerWithMo( ulPlayer ) == false )
		return;

	AInventory *pArmor = players[ulPlayer].mo->FindInventory< ABasicArmor >( );

	if ( pArmor == NULL )
		return;

	ServerCommands::SetPlayerArmor command;
	command.SetPlayer( &players[ulPlayer] );
	command.SetArmorAmount( pArmor->Amount );
	command.SetArmorIcon( pArmor->Icon.isValid() ? TexMan( pArmor->Icon )->Name : "" );

	for ( ClientIterator it ( ulPlayerExtra, flags ); it.notAtEnd(); ++it )
	{
		if ( SERVER_IsPlayerAllowedToKnowHealth( *it, ulPlayer ))
			command.sendCommandToClients( *it, SVCF_ONLYTHISCLIENT );
	}
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetPlayerHealthAndMaxHealthBonus( ULONG ulPlayer, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayerWithMo( ulPlayer ) == false )
		return;

	// [BB] Workaround to set max health bonus for the player on the client(s).
	if ( players[ulPlayer].MaxHealthBonus > 0 ) {
		AInventory *pInventory = Spawn<AMaxHealth>(0,0,0, NO_REPLACE);
		if ( pInventory )
		{
			pInventory->Amount = players[ulPlayer].MaxHealthBonus;
			pInventory->MaxAmount = pInventory->Amount + players[ulPlayer].mo->Ext().StartHealth; // [RK] Set the current max health.
			SERVERCOMMANDS_GiveInventory( ulPlayer, pInventory, ulPlayerExtra, flags, true ); // [RK] Send extra value
			pInventory->Destroy ();
			pInventory = NULL;
		}
	}
	SERVERCOMMANDS_SetPlayerHealth( ulPlayer, ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetPlayerArmorAndMaxArmorBonus( ULONG ulPlayer, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayerWithMo( ulPlayer ) == false )
		return;

	// [BB] Workaround to set max armor bonus for the player on the client(s).
	ABasicArmor *pArmor = players[ulPlayer].mo->FindInventory<ABasicArmor>( );

	if ( pArmor && ( pArmor->BonusCount > 0 ) )
	{
		AInventory *pInventory = static_cast<AInventory*> ( Spawn( PClass::FindClass( "MaxArmorBonus" ), 0,0,0, NO_REPLACE) );
		if ( pInventory )
		{
			pInventory->Amount = pArmor->BonusCount;
			pInventory->MaxAmount = pArmor->MaxAmount; // [RK] Set the current BonusMax ammount.
			SERVERCOMMANDS_GiveInventory( ulPlayer, pInventory, ulPlayerExtra, flags, true ); // [RK] Send extra value
			pInventory->Destroy ();
			pInventory = NULL;
		}
	}
	SERVERCOMMANDS_SetPlayerArmor( ulPlayer, ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetPlayerState( ULONG ulPlayer, PLAYERSTATE_e ulState, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayer( ulPlayer ) == false )
		return;

	ServerCommands::SetPlayerState command;
	command.SetPlayer( &players[ulPlayer] );
	command.SetState( ulState );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetAllPlayerUserInfo( ULONG ulPlayer, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayer( ulPlayer ) == false )
		return;

	userinfo_t &userinfo = players[ulPlayer].userinfo;
	userinfo_t::Iterator iterator ( userinfo );
	std::set<FName> cvarNames;

	for ( userinfo_t::Pair *pair; iterator.NextPair( pair ); )
		cvarNames.insert( pair->Key );

	SERVERCOMMANDS_SetPlayerUserInfo( ulPlayer, cvarNames, ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetPlayerUserInfo( ULONG ulPlayer, const std::set<FName> &names, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if (( PLAYER_IsValidPlayer( ulPlayer ) == false ) || ( names.size() == 0 ))
		return;

	ServerCommands::SetPlayerUserInfo command;
	command.SetPlayer( &players[ulPlayer] );

	for ( FName name : names )
	{
		FBaseCVar **cvarPointer = players[ulPlayer].userinfo.CheckKey( name );
		FBaseCVar *cvar = cvarPointer ? *cvarPointer : nullptr;

		if ( cvar )
		{
			ServerCommands::CVar element;
			element.name = name;
			// [BB] Skin needs special treatment, so that the clients can use skins the server doesn't have.
			if ( name == NAME_Skin )
				element.value = SERVER_GetClient( ulPlayer )->skinName;
			else
				element.value = cvar->GetGenericRep( CVAR_String ).String;

			command.PushToCvars( element );

			// [BB] The new element won't fit in a single packet. Send what we have so far
			// and put the new command into the next packet.
			if ( static_cast<ULONG>( command.BuildNetCommand().calcSize() ) + PACKET_HEADER_SIZE >= SERVER_GetMaxPacketSize( ) )
			{
				command.PopFromCvars( element );
				command.sendCommandToClients( ulPlayerExtra, flags );
				command.ClearCvars();
				command.PushToCvars( element );
			}
		}
	}

	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetPlayerCountry( ULONG ulPlayer, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	ServerCommands::SetPlayerCountry command;
	command.SetPlayer( &players[ulPlayer] );

	// [AK] Set the country to "N/A" if the player so wishes.
	if ( SERVER_GetClient( ulPlayer )->bWantHideCountry )
		command.SetCountry( 0 );
	else
		command.SetCountry( players[ulPlayer].ulCountryIndex );

	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetPlayerAccountName( ULONG ulPlayer, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	ServerCommands::SetPlayerAccountName command;
	command.SetPlayer( &players[ulPlayer] );
	command.SetAccountName( SERVER_GetClient( ulPlayer )->GetAccountName() );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
void SERVERCOMMANDS_SetPlayerACSSkin( const unsigned int player, const unsigned int playerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayer( player ) == false )
		return;

	ServerCommands::SetPlayerACSSkin command;
	command.SetPlayer( &players[player] );
	command.SetSkinName( players[player].ACSSkin );
	command.SetOverrideWeaponSkin( players[player].ACSSkinOverridesWeaponSkin );
	command.sendCommandToClients( playerExtra, flags );
}

//*****************************************************************************
// [Doruk-Aksoy] features/acs-parity: the sound class a script gave the player.
void SERVERCOMMANDS_SetPlayerSoundClass( const unsigned int player, const unsigned int playerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayer( player ) == false )
		return;

	ServerCommands::SetPlayerSoundClass command;
	command.SetPlayer( &players[player] );
	command.SetSoundClass( players[player].SoundClass );
	command.sendCommandToClients( playerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetPlayerFrags( ULONG ulPlayer, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayer( ulPlayer ) == false )
		return;

	ServerCommands::SetPlayerFrags command;
	command.SetPlayer( &players[ulPlayer] );
	command.SetFragCount( players[ulPlayer].fragcount );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetPlayerPoints( ULONG ulPlayer, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayer( ulPlayer ) == false )
		return;

	ServerCommands::SetPlayerPoints command;
	command.SetPlayer( &players[ulPlayer] );
	command.SetPointCount( players[ulPlayer].lPointCount );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetPlayerWins( ULONG ulPlayer, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayer( ulPlayer ) == false )
		return;

	ServerCommands::SetPlayerWins command;
	command.SetPlayer( &players[ulPlayer] );
	command.SetWins( players[ulPlayer].ulWins );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetPlayerDeaths( ULONG ulPlayer, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayer( ulPlayer ) == false )
		return;

	ServerCommands::SetPlayerDeaths command;
	command.SetPlayer( &players[ulPlayer] );
	command.SetDeaths( players[ulPlayer].ulDeathCount );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetPlayerKillCount( ULONG ulPlayer, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayer( ulPlayer ) == false )
		return;

	ServerCommands::SetPlayerKillCount command;
	command.SetPlayer( &players[ulPlayer] );
	command.SetKillCount( players[ulPlayer].killcount );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetPlayerStatus( const unsigned int player, const unsigned int playerExtra, ServerCommandFlags flags )
{
	ServerCommands::SetPlayerStatus command;
	command.SetPlayer( &players[player] );
	command.SetStatuses( players[player].statuses );
	command.sendCommandToClients( playerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetPlayerTeam( ULONG ulPlayer, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayer( ulPlayer ) == false )
		return;

	ServerCommands::SetPlayerTeam command;
	command.SetPlayer( &players[ulPlayer] );

	if ( players[ulPlayer].bOnTeam == false )
		command.SetTeam( teams.Size( ));
	else
		command.SetTeam( players[ulPlayer].Team );

	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetPlayerCamera( ULONG ulPlayer, AActor *camera, bool bRevertPlease )
{
	if ( SERVER_IsValidClient( ulPlayer ) == false )
		return;

	ServerCommands::SetPlayerCamera command;
	command.SetCamera( camera );
	command.SetRevertPlease( bRevertPlease );
	command.sendCommandToClients( ulPlayer, SVCF_ONLYTHISCLIENT );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetPlayerPoisonCount( ULONG ulPlayer, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayer( ulPlayer ) == false )
		return;

	NetCommand command( SVC_SETPLAYERPOISONCOUNT );
	command.addByte( ulPlayer );
	command.addShort( players[ulPlayer].poisoncount );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetPlayerAmmoCapacity( ULONG ulPlayer, AInventory *pAmmo, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if (( PLAYER_IsValidPlayer( ulPlayer ) == false ) ||
		( pAmmo == NULL ) ||
		( pAmmo->GetClass()->IsDescendantOf (RUNTIME_CLASS(AAmmo)) == false ))
	{
		return;
	}

	NetCommand command( SVC_SETPLAYERAMMOCAPACITY );
	command.addByte( ulPlayer );
	command.addShort( pAmmo->GetClass( )->getActorNetworkIndex() );
	command.addLong( pAmmo->MaxAmount );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetPlayerCheats( ULONG ulPlayer, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayer( ulPlayer ) == false )
		return;

	NetCommand command( SVC_SETPLAYERCHEATS );
	command.addByte( ulPlayer );
	command.addLong( players[ulPlayer].cheats );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetPlayerPendingWeapon( ULONG ulPlayer, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayer( ulPlayer ) == false )
		return;

	if (( players[ulPlayer].PendingWeapon == WP_NOCHANGE ) ||
		( players[ulPlayer].PendingWeapon == NULL ))
	{
		return;
	}

	// Only send this info to spectators.
	// [BB] Or if this is a COOP game.
	// [BB] Everybody needs to know this. Otherwise the Railgun sound is broken and spying in demos doesn't work properly.
	ServerCommands::SetPlayerPendingWeapon command;
	command.SetPlayer( &players[ulPlayer] );
	command.SetWeaponType( players[ulPlayer].PendingWeapon->GetClass() );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
/* [BB] Does not work with the latest ZDoom changes. Check if it's still necessary.
void SERVERCOMMANDS_SetPlayerPieces( ULONG ulPlayer, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayer( ulPlayer ) == false )
		return;

	NetCommand command( SVC_SETPLAYERPIECES );
	command.addByte( ulPlayer );
	command.addByte( players[ulPlayer].pieces );
	command.sendCommandToClients( ulPlayerExtra, flags );
}
*/

//*****************************************************************************
//
void SERVERCOMMANDS_SetPlayerPSprite( ULONG ulPlayer, FState *pState, LONG lPosition, ULONG ulPlayerExtra, ServerCommandFlags flags, FState *pFrom )
{
	if ( PLAYER_IsValidPlayer( ulPlayer ) == false )
		return;

	const PClass *stateOwner = FState::StaticFindStateOwner( pState );
	const bool owned = stateOwner && stateOwner->ActorInfo && stateOwner->ActorInfo->OwnsState( pState );
	// [Doruk-Aksoy] An overlay may run the player class's own states, which UZDoom's player pawn calls with or without a weapon up.
	const player_t &player = players[ulPlayer];
	const PSpriteLine line = ComputePSpriteLine( P_IsReservedPSpriteLayer( lPosition ),
		owned && player.ReadyWeapon != NULL && player.ReadyWeapon->GetClass()->IsDescendantOf( stateOwner ),
		owned && player.mo != NULL && player.mo->GetClass()->IsDescendantOf( stateOwner ));
	if ( player.ReadyWeapon == NULL && line != kPSpriteLinePawn )
		return;

	// [Kaori-Chani] features/net-snapshot: a jump numbered into the player's records, if they go.
	WORD fromState, toState;
	BYTE number;
	if ( pFrom != NULL && ( lPosition == ps_weapon || lPosition == ps_flash ) &&
		zx::netsnapshot::WeaponJumpTold( ulPlayer, pFrom, pState, fromState, toState, number ))
	{
		ServerCommands::FuaPlayerWeaponJump command;
		command.SetPlayer( &players[ulPlayer] );
		command.SetWeapon( player.ReadyWeapon->GetClass() );
		command.SetFromState( fromState );
		command.SetToState( toState );
		command.SetPosition( lPosition == ps_flash ? 1 : 0 );
		command.SetNumber( number );
		command.sendCommandToClients( ulPlayerExtra, flags );
		return;
	}

	const int dehFrame = DEH_FrameNumber( pState );
	// [Doruk-Aksoy] features/mbf21: a frame the client would refuse by class (unowned, or not the weapon's or the player's line) goes by its DeHackEd number.
	const zx::mbf21::FrameWire wire = zx::mbf21::ComputeFrameWire( owned, line != kPSpriteLineNone, dehFrame >= 0 );

	if ( wire == zx::mbf21::kFrameWireClassOffset && !P_IsReservedPSpriteLayer( lPosition ))
	{
		// [Doruk-Aksoy] An overlay's layer id, which the byte position cannot hold.
		ServerCommands::FuaSetPlayerPSpriteLayer command;
		command.SetPlayer( &players[ulPlayer] );
		command.SetStateOwner( stateOwner );
		command.SetOffset( pState - stateOwner->ActorInfo->OwnedStates );
		command.SetLayer( lPosition );
		// [Doruk-Aksoy] The state that jumped, when the target's owner holds it, so a client behind the server can walk its layer there first.
		const bool fromOwned = pFrom != NULL && stateOwner->ActorInfo->OwnsState( pFrom );
		command.SetFromOffset( fromOwned ? static_cast<int>( pFrom - stateOwner->ActorInfo->OwnedStates ) : -1 );
		command.sendCommandToClients( ulPlayerExtra, flags );
	}
	else if ( wire == zx::mbf21::kFrameWireClassOffset )
	{
		ServerCommands::SetPlayerPSprite command;
		command.SetPlayer( &players[ulPlayer] );
		command.SetStateOwner( stateOwner );
		command.SetOffset( pState - stateOwner->ActorInfo->OwnedStates );
		// [overlay] The wire 'position' field is a byte, but ps_flash is now a large layer id.
		// Only the two reserved weapon layers are replicated, so encode them compactly (0/1).
		command.SetPosition( lPosition == ps_flash ? 1 : 0 );
		command.sendCommandToClients( ulPlayerExtra, flags );
	}
	else if ( wire == zx::mbf21::kFrameWireDehNumber && !P_IsReservedPSpriteLayer( lPosition ))
	{
		// [Doruk-Aksoy] An overlay's frame by DeHackEd number has no command, as DeHackEd makes no overlays.
	}
	else if ( wire == zx::mbf21::kFrameWireDehNumber )
	{
		ServerCommands::SetPlayerPSpriteDeh command;
		command.SetPlayer( &players[ulPlayer] );
		command.SetFrame( dehFrame );
		command.SetPosition( lPosition == ps_flash ? 1 : 0 );
		command.sendCommandToClients( ulPlayerExtra, flags );
	}
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetPlayerBlend( ULONG ulPlayer, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayer( ulPlayer ) == false )
		return;

	ServerCommands::SetPlayerBlend command;
	command.SetPlayer( &players[ulPlayer] );
	command.SetBlendR( players[ulPlayer].BlendR );
	command.SetBlendG( players[ulPlayer].BlendG );
	command.SetBlendB( players[ulPlayer].BlendB );
	command.SetBlendA( players[ulPlayer].BlendA );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetPlayerMaxHealth( ULONG ulPlayer, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayer( ulPlayer ) == false || players[ulPlayer].mo == NULL )
		return;

	ServerCommands::SetPlayerMaxHealth command;
	command.SetPlayer( &players[ulPlayer] );
	command.SetMaxHealth( players[ulPlayer].mo->MaxHealth );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetPlayerLivesLeft( ULONG ulPlayer, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayer( ulPlayer ) == false )
		return;

	ServerCommands::SetPlayerLivesLeft command;
	command.SetPlayer( &players[ulPlayer] );
	command.SetLivesLeft( players[ulPlayer].ulLivesLeft );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetPlayerViewHeight( ULONG ulPlayer, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayerWithMo( ulPlayer ) == false )
		return;

	NetCommand command( SVC2_SETPLAYERVIEWHEIGHT );
	command.addByte( ulPlayer );
	command.addLong( (SDWORD)(players[ulPlayer].mo->ViewHeight) );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SyncPlayerAmmoAmount( ULONG ulPlayer, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayerWithMo( ulPlayer ) == false )
		return;

	AInventory *pInventory = NULL;

	for ( pInventory = players[ulPlayer].mo->Inventory; pInventory != NULL; pInventory = pInventory->Inventory )
	{
		if ( pInventory->IsKindOf( RUNTIME_CLASS( AAmmo )) == false )
			continue;

		SERVERCOMMANDS_GiveInventory( ulPlayer, pInventory, ulPlayerExtra, flags );
	}
}

//*****************************************************************************
//
void SERVERCOMMANDS_UpdatePlayerPing( ULONG ulPlayer, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayer( ulPlayer ) == false )
		return;

	CLIENT_s *const client = SERVER_GetClient( ulPlayer );
	unsigned int connectionStrength = 4;

	// [AK] Update the client's connection strength according to how many packets
	// they missed since the last ping update. The levels work as follows:
	//
	// 10 or more = severe (red, one bar)
	// 7-9 = high (orange, two bars)
	// 4-6 = moderate (yellow, three bars)
	// 0-3 = low (green, four bars)
	//
	// If they're lagging, then always set their connection strength to lowest.
	if ( players[ulPlayer].statuses & PLAYERSTATUS_LAGGING )
	{
		connectionStrength = 1;
	}
	else if ( client->numMissingPackets > 0 )
	{
		const unsigned int packetLossLevels[3] = { 10, 7, 4 };

		for ( unsigned int i = 0; i < 3; i++ )
		{
			if ( client->numMissingPackets >= packetLossLevels[i] )
			{
				connectionStrength = i + 1;
				break;
			}
		}

		// [AK] Reset the counter.
		client->numMissingPackets = 0;
	}

	ServerCommands::UpdatePlayerPing command;
	command.SetPlayer( &players[ulPlayer] );
	command.SetPing( players[ulPlayer].ulPing );
	command.SetConnectionStrength( connectionStrength );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_UpdatePlayerExtraData( ULONG ulPlayer, ULONG ulDisplayPlayer )
{
	if (( SERVER_IsValidClient( ulPlayer ) == false ) || ( PLAYER_IsValidPlayer( ulDisplayPlayer ) == false ))
		return;

	ServerCommands::UpdatePlayerExtraData command;
	command.SetPlayer( &players[ulDisplayPlayer] );
	command.SetPitch( (int)(players[ulDisplayPlayer].mo->pitch) );
	command.SetWaterLevel( players[ulDisplayPlayer].mo->waterlevel );
	command.SetButtons( players[ulDisplayPlayer].cmd.ucmd.buttons );
	command.SetViewZ( (int)(players[ulDisplayPlayer].viewz) );
	command.SetBob( (int)(players[ulDisplayPlayer].bob) );
	command.SetRoll( players[ulDisplayPlayer].mo->roll );	// [rc4l]
	command.sendCommandToClients( ulPlayer, SVCF_ONLYTHISCLIENT );
}

//*****************************************************************************
//
void SERVERCOMMANDS_UpdatePlayerTime( ULONG ulPlayer, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayer( ulPlayer ) == false )
		return;

	ServerCommands::UpdatePlayerTime command;
	command.SetPlayer( &players[ulPlayer] );
	command.SetTime(( players[ulPlayer].ulTime / ( TICRATE * 60 )));
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_MoveLocalPlayer( ULONG ulPlayer )
{
	if ( SERVER_IsValidClient( ulPlayer ) == false || players[ulPlayer].mo == NULL )
		return;

	// [Kaori-Chani] features/net-snapshot: the local block carries this, at its only recipient.
	if ( zx::netsnapshot::SuppressesLegacyLocal( ulPlayer ))
		return;

	ServerCommands::MoveLocalPlayer command;
	command.SetClientTicOnServerEnd( SERVER_GetClient( ulPlayer )->ulClientGameTic );
	command.SetLatestServerGametic( gametic );
	command.SetX( players[ulPlayer].mo->x );
	command.SetY( players[ulPlayer].mo->y );
	command.SetZ( players[ulPlayer].mo->z );
	command.SetVelx( players[ulPlayer].mo->velx );
	command.SetVely( players[ulPlayer].mo->vely );
	command.SetVelz( players[ulPlayer].mo->velz );
	command.sendCommandToClients( ulPlayer, SVCF_ONLYTHISCLIENT );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetLocalPlayerJumpTics( ULONG ulPlayer )
{
	if ( SERVER_IsValidClient( ulPlayer ) == false )
		return;

	// [Kaori-Chani] features/net-snapshot: the local block carries this, at its only recipient.
	if ( zx::netsnapshot::SuppressesLegacyLocal( ulPlayer ))
		return;

	ServerCommands::SetLocalPlayerJumpTics command;
	command.SetClientTicOnServerEnd( SERVER_GetClient( ulPlayer )->ulClientGameTic );
	command.SetJumpTics( players[ulPlayer].jumpTics );
	command.sendCommandToClients( ulPlayer, SVCF_ONLYTHISCLIENT );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetLocalPlayerRespawnDelayTime( unsigned int player )
{
	if ( PLAYER_IsValidPlayer( player ) == false )
		return;

	ServerCommands::SetLocalPlayerRespawnDelayTime command;
	command.SetRespawnDelayTics( players[player].respawn_time - level.time );
	command.SetSpawnTelefragged( players[player].bSpawnTelefragged );
	command.sendCommandToClients( player, SVCF_ONLYTHISCLIENT );
}

//*****************************************************************************
//
void SERVERCOMMANDS_DisconnectPlayer( ULONG ulPlayer, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayer( ulPlayer ) == false )
		return;

	ServerCommands::DisconnectPlayer command;
	command.SetPlayer( &players[ulPlayer] );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetConsolePlayer( ULONG ulPlayer )
{
	if ( SERVER_IsValidClient( ulPlayer ) == false )
		return;

	ServerCommands::SetConsolePlayer command;
	command.SetPlayerNumber( ulPlayer );
	command.sendCommandToClients( ulPlayer, SVCF_ONLYTHISCLIENT );
}

//*****************************************************************************
//
void SERVERCOMMANDS_ConsolePlayerKicked( ULONG ulPlayer )
{
	if ( SERVER_IsValidClient( ulPlayer ) == false )
		return;

	ServerCommands::ConsolePlayerKicked command;
	command.sendCommandToClients( ulPlayer, SVCF_ONLYTHISCLIENT );
}

//*****************************************************************************
//
void SERVERCOMMANDS_GivePlayerMedal( const unsigned int player, const unsigned int medal, const bool silent, const unsigned int playerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayer( player ) == false )
		return;

	ServerCommands::GivePlayerMedal command;
	command.SetPlayer( &players[player] );
	command.SetMedal( medal );
	command.SetSilent( silent );
	command.sendCommandToClients( playerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SyncPlayerMedalCounts( const unsigned int playerExtra, ServerCommandFlags flags )
{
	for ( unsigned int i = 0; i < MAXPLAYERS; i++ )
	{
		// [AK] Ignore players that don't exist.
		if ( PLAYER_IsValidPlayer( i ) == false )
			continue;

		TArray<MEDAL_t *> medalList;
		MEDAL_RetrieveAwardedMedals( i, medalList );

		// [AK] Don't send a command if this player hasn't earned any medals yet.
		if ( medalList.Size( ) == 0 )
			continue;

		ServerCommands::SyncPlayerMedalCounts command;
		command.SetPlayer( i );

		for ( unsigned int j = 0; j < medalList.Size( ); j++ )
		{
			ServerCommands::Medal medal;
			medal.index = MEDAL_GetMedalIndex( medalList[j]->name );
			medal.count = medalList[j]->awardedCount[i];

			command.PushToMedals( medal );

			// [AK] If this entry won't fit into a single packet, send out what we
			// already have and then send another packet containing this entry and more.
			if ( static_cast<unsigned>( command.BuildNetCommand( ).calcSize( ) + PACKET_HEADER_SIZE ) >= SERVER_GetMaxPacketSize( ))
			{
				command.PopFromMedals( medal );
				command.sendCommandToClients( playerExtra, flags );
				command.ClearMedals( );
				command.PushToMedals( medal );
			}
		}

		command.sendCommandToClients( playerExtra, flags );
	}
}


//*****************************************************************************
//
void SERVERCOMMANDS_ResetAllPlayersFragcount( ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	ServerCommands::ResetAllPlayersFragcount().sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_PlayerIsSpectator( ULONG ulPlayer, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayer( ulPlayer ) == false )
		return;

	ServerCommands::PlayerIsSpectator command;
	command.SetPlayer( &players[ulPlayer] );
	command.SetDeadSpectator( players[ulPlayer].bDeadSpectator );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_PlayerSay( ULONG ulPlayer, const char *pszString, ULONG ulMode, bool bForbidChatToPlayers, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ulPlayer != MAXPLAYERS && PLAYER_IsValidPlayer( ulPlayer ) == false )
		return;

	ServerCommands::PlayerSay command;
	command.SetPlayerNumber( ulPlayer );
	command.SetMode( ulMode );
	command.SetMessage( pszString );

	for ( ClientIterator it ( ulPlayerExtra, flags ); it.notAtEnd(); ++it )
	{
		// Don't allow the chat message to be broadcasted to this player.
		if (( bForbidChatToPlayers ) && ( players[*it].bSpectating == false ))
			continue;

		// The player is sending a message to his teammates.
		if ( ulMode == CHATMODE_TEAM )
		{
			// [AK] Skip if we're not in a team mode, or if this player isn't a teammate.
			if ((( GAMEMODE_GetCurrentFlags( ) & GMF_PLAYERSONTEAMS ) == false ) || ( PlayersAreTeammates( ulPlayer, *it ) == false ))
				continue;
		}

		command.sendCommandToClients( *it, SVCF_ONLYTHISCLIENT );
	}
}

//*****************************************************************************
//
void SERVERCOMMANDS_PrivateSay( ULONG ulSender, ULONG ulReceiver, const char *pszString, bool bForbidChatToPlayers, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ulSender != MAXPLAYERS )
	{
		if ( PLAYER_IsValidPlayer( ulSender ) == false )
			return;

		// [AK] Spectators cannot send private messages to the server or non-spectators when the chat is restricted.
		if (( bForbidChatToPlayers ) && (( ulReceiver == MAXPLAYERS ) || ( players[ulReceiver].bSpectating == false )))
		{
			SERVER_PrintfPlayer( ulSender, "You can't send any private messages to %s right now.\n",
				( ulReceiver == MAXPLAYERS ) ? "the server" : players[ulReceiver].userinfo.GetName() );
			return;
		}
	}

	ServerCommands::PlayerSay command;
	command.SetMessage( pszString );

	// [AK] First send the command to the player receiving the message.
	if ( ulReceiver != MAXPLAYERS )
	{
		// [AK] Don't send the command if the sender is supposed to be ignoring the player who receives the message.
		if (( ulSender != MAXPLAYERS ) && ( SERVER_GetPlayerIgnoreTic( ulSender, SERVER_GetClient( ulReceiver )->Address, false ) != 0 ))
		{
			SERVER_PrintfPlayer( ulSender, "You have ignored %s on your end, so you can't send any private messages to them.\n",
				players[ulReceiver].userinfo.GetName() );
			return;
		}

		// [AK] Don't send the command to the receiver if they're supposed to be ignoring the player who sent the
		// message. We'll still send the command back to the sender so they can't know if they've been ignored.
		if (( ulSender == MAXPLAYERS ) || ( SERVER_GetPlayerIgnoreTic( ulReceiver, SERVER_GetClient( ulSender )->Address, false ) == 0 ))
		{
			command.SetPlayerNumber( ulSender );
			command.SetMode( CHATMODE_PRIVATE_RECEIVE );
			command.sendCommandToClients( ulReceiver, SVCF_ONLYTHISCLIENT );
		}
	}
	else
	{
		// [AK] Tell in-game RCON clients that the server received a private message from somebody.
		SendPrivateMessageToRCONClients( command, ulSender, false );
	}

	// [AK] Next, send the command back to the player who sent the message.
	if ( ulSender != MAXPLAYERS )
	{
		command.SetPlayerNumber( ulReceiver );
		command.SetMode( CHATMODE_PRIVATE_SEND );
		command.sendCommandToClients( ulSender, SVCF_ONLYTHISCLIENT );
	}
	else
	{
		// [AK] Tell in-game RCON clients that the server sent a private message to somebody.
		SendPrivateMessageToRCONClients( command, ulReceiver, true );
	}
}

//*****************************************************************************
//
void SERVERCOMMANDS_PlayerVoIPAudioPacket( ULONG player, unsigned int frame, unsigned char *data, unsigned int length, ULONG playerExtra, ServerCommandFlags flags )
{
	if (( sv_allowvoicechat == VOICECHAT_OFF ) || ( PLAYER_IsValidPlayer( player ) == false ) || ( data == nullptr ) || ( length == 0 ))
		return;

	// [AK] Potentially prevent spectators from talking to active players during LMS games.
	const bool forbidVoiceChatToPlayers = GAMEMODE_IsClientForbiddenToChatToPlayers( player, true );
	const int transmitFilter = players[player].userinfo.GetVoiceTransmitFilter( );

	BufferParameter audio( data, length );
	ServerCommands::PlayerVoIPAudioPacket command;
	command.SetPlayerNumber( player );
	command.SetFrame( frame );
	command.SetAudio( audio );

	for ( ClientIterator it( playerExtra, flags ); it.notAtEnd( ); ++it )
	{
		// [AK] Don't broadcast to the same player that sent the VoIP packet,
		// or any players that don't want to receive VoIP packets.
		if (( *it == player ) || ( players[*it].userinfo.GetVoiceEnable( ) == VOICEMODE_OFF ))
			continue;

		// [AK] Don't broadcast to any live players if they're forbidden.
		if (( forbidVoiceChatToPlayers ) && ( players[*it].bSpectating == false ))
			continue;

		const int listenFilter = players[*it].userinfo.GetVoiceListenFilter( );

		// [AK] Don't broadcast to any player that aren't teammates if required.
		if (( GAMEMODE_GetCurrentFlags( ) & GMF_PLAYERSONTEAMS ) &&
			(( sv_allowvoicechat == VOICECHAT_TEAMMATESONLY ) ||
			( transmitFilter == VOICEFILTER_TEAMMATESONLY ) ||
			( listenFilter == VOICEFILTER_TEAMMATESONLY )))
		{
			if ( PlayersAreTeammates( player, *it ) == false )
				continue;
		}

		// [AK] ...or to live players if the sender is a spectator and vice versa.
		if (( sv_allowvoicechat == VOICECHAT_PLAYERS_OR_SPECTATORS_ONLY ) ||
			( transmitFilter == VOICEFILTER_PLAYERS_OR_SPECTATORS_ONLY ) ||
			( listenFilter == VOICEFILTER_PLAYERS_OR_SPECTATORS_ONLY ))
		{
			if ( players[player].bSpectating != players[*it].bSpectating )
				continue;
		}

		// [AK] Don't broadcast to anyone that ignored this player's voice.
		if ( SERVER_GetPlayerIgnoreTic( *it, SERVER_GetClient( player )->Address, true ) != 0 )
			continue;

		command.sendCommandToClients( *it, SVCF_ONLYTHISCLIENT );
	}
}

//*****************************************************************************
//
void SERVERCOMMANDS_PlayerTaunt( ULONG ulPlayer, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayer( ulPlayer ) == false )
		return;

	ServerCommands::PlayerTaunt command;
	command.SetPlayer( &players[ulPlayer] );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_PlayerUseInventory( ULONG ulPlayer, AInventory *pItem, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if (( PLAYER_IsValidPlayer( ulPlayer ) == false ) ||
		( pItem == NULL ))
	{
		return;
	}

	ServerCommands::PlayerUseInventory command;
	command.SetPlayer( &players[ulPlayer] );
	command.SetItemType( pItem->GetClass() );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_PlayerDropInventory( ULONG ulPlayer, AInventory *pItem, int amount, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if (( PLAYER_IsValidPlayer( ulPlayer ) == false ) ||
		( pItem == NULL ))
	{
		return;
	}

	ServerCommands::PlayerDropInventory command;
	command.SetPlayer( &players[ulPlayer] );
	command.SetItemType( pItem->GetClass() );
	command.SetAmount( amount );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
// [rc4l] Ported from zandronum@6107a231590b339460158bf55adcc8f1f92cf806.
void SERVERCOMMANDS_PlayerSetSelectedInventory( const unsigned int player, const AInventory *item, const bool showInventoryBar, const unsigned int playerExtra, ServerCommandFlags flags )
{
	if (( PLAYER_IsValidPlayer( player ) == false ) ||
		( item == nullptr ))
	{
		return;
	}

	ServerCommands::PlayerSetSelectedInventory command;
	command.SetPlayer( &players[player] );
	command.SetItemType( item->GetClass() );
	command.SetShowInventoryBar( showInventoryBar );
	command.sendCommandToClients( playerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_PotentiallySendPlayerCommRule( const unsigned int player )
{
	const NETADDRESS_s address = SERVER_GetClient( player )->Address;

	for ( ClientIterator it; it.notAtEnd( ); ++it )
	{
		SERVER_GetClient( *it )->UpdateCommRules( );

		std::list<ClientCommRule> &list = SERVER_GetClient( *it )->commRules;

		for ( std::list<ClientCommRule>::iterator i = list.begin( ); i != list.end( ); i++ )
		{
			if ( i->address.CompareNoPort( address ))
			{
				ServerCommands::SendPlayerCommRule command;
				command.SetPlayer( &players[player] );
				command.SetIgnoreChat( i->ignoreChat );
				command.SetIgnoreVoice( i->ignoreVoice );
				command.SetSendVoIPChannelVolume( i->VoIPChannelVolume != 1.0f );
				command.SetIgnoreChatTicks( i->ignoreChat ? SERVER_GetPlayerIgnoreTic( *it, address, false ) : 0 );
				command.SetIgnoreVoiceTicks( i->ignoreVoice ? SERVER_GetPlayerIgnoreTic( *it, address, true ) : 0 );
				command.SetVoIPChannelVolume( i->VoIPChannelVolume );
				command.sendCommandToClients( *it, SVCF_ONLYTHISCLIENT );

				break;
			}
		}
	}
}

//*****************************************************************************
//
void SERVERCOMMANDS_IgnoreLocalPlayer( const unsigned int player, const bool ignore, const bool doVoice, const int ticks, const char *reason )
{
	if ( PLAYER_IsValidPlayer( player ) == false )
		return;

	ServerCommands::IgnoreLocalPlayer command;
	command.SetPlayer( &players[player] );
	command.SetIgnore( ignore );
	command.SetDoVoice( doVoice );
	command.SetTicks( ticks );
	command.SetReason( reason );
	command.sendCommandToClients( player, SVCF_ONLYTHISCLIENT );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SpawnThing( AActor *pActor, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( pActor == NULL )
		return;

	// [Kaori-Chani] features/net-snapshot: not sent for an actor the snapshot carries instead.
	if ( zx::netsnapshot::SuppressesLegacy( pActor, SNAPLEGACY_EXISTENCE ))
		return;

	// [rc4l] features/net-session: a thing whole units would move (a dropped clip sat a unit off on every client) spawns exactly.
	if ( zx::netsession::ComputeSpawnRoundsPosition( pActor->x.Raw(), pActor->y.Raw(), pActor->z.Raw() ))
		SERVERCOMMANDS_SpawnThingExact( pActor, ulPlayerExtra, flags );
	// If the actor doesn't have a network ID, it's better to send it ID-less.
	else if ( pActor->NetID == 0 )
		SERVERCOMMANDS_SpawnThingNoNetID( pActor, ulPlayerExtra, flags );
	else
	{
		ServerCommands::SpawnThing command;
		command.SetType( pActor->GetClass() );
		command.SetX( pActor->x );
		command.SetY( pActor->y );
		command.SetZ( pActor->z );
		command.SetId( pActor->NetID );
		command.sendCommandToClients( ulPlayerExtra, flags );
	}

	if (( pActor->NetID != 0 ) && ( pActor->STFlags & STFL_LEVELSPAWNED ))
	{
		SERVERCOMMANDS_SetThingFlags( pActor, FLAGSET_FLAGS, ulPlayerExtra, flags );
	}
}

//*****************************************************************************
//
void SERVERCOMMANDS_SpawnThingNoNetID( AActor *pActor, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( pActor == NULL )
		return;

	// [Kaori-Chani] features/net-snapshot: a routed cosmetic reaches clients as an event, so this
	// command would have each one spawned twice.
	if ( zx::netsnapshot::CosmeticRouted( pActor ))
		return;

	if ( pActor->NetworkFlags & NETFL_SERVERSIDEONLY )
		return;

	ServerCommands::SpawnThingNoNetID command;
	command.SetType( pActor->GetClass() );
	command.SetX( pActor->x );
	command.SetY( pActor->y );
	command.SetZ( pActor->z );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SpawnThingExact( AActor *pActor, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( pActor == NULL )
		return;

	// [Kaori-Chani] features/net-snapshot: not sent for an actor the snapshot carries instead.
	if ( zx::netsnapshot::SuppressesLegacy( pActor, SNAPLEGACY_EXISTENCE ))
		return;

	// If the actor doesn't have a network ID, it's better to send it ID-less.
	if ( pActor->NetID == 0 )
	{
		SERVERCOMMANDS_SpawnThingExactNoNetID( pActor, ulPlayerExtra, flags );
		return;
	}

	ServerCommands::SpawnThingExact command;
	command.SetType( pActor->GetClass() );
	command.SetX( pActor->x );
	command.SetY( pActor->y );
	command.SetZ( pActor->z );
	command.SetId( pActor->NetID );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SpawnThingExactNoNetID( AActor *pActor, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( pActor == NULL )
		return;

	if ( pActor->NetworkFlags & NETFL_SERVERSIDEONLY )
		return;

	ServerCommands::SpawnThingExactNoNetID command;
	command.SetType( pActor->GetClass() );
	command.SetX( pActor->x );
	command.SetY( pActor->y );
	command.SetZ( pActor->z );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_LevelSpawnThing( AActor *pActor, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( pActor == NULL )
		return;

	// [Kaori-Chani] features/net-snapshot: not sent for an actor the snapshot carries instead.
	if ( zx::netsnapshot::SuppressesLegacy( pActor, SNAPLEGACY_EXISTENCE ))
		return;

	// If the actor doesn't have a network ID, it's better to send it ID-less.
	if ( pActor->NetID == 0 )
	{
		SERVERCOMMANDS_LevelSpawnThingNoNetID( pActor, ulPlayerExtra, flags );
		return;
	}

	ServerCommands::LevelSpawnThing command;
	command.SetType( pActor->GetClass() );
	command.SetX( pActor->x );
	command.SetY( pActor->y );
	command.SetZ( pActor->z );
	command.SetId( pActor->NetID );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_LevelSpawnThingNoNetID( AActor *pActor, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( pActor == NULL )
		return;

	if ( pActor->NetworkFlags & NETFL_SERVERSIDEONLY )
		return;

	ServerCommands::LevelSpawnThingNoNetID command;
	command.SetType( pActor->GetClass() );
	command.SetX( pActor->x );
	command.SetY( pActor->y );
	command.SetZ( pActor->z );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

/*
 * [TP] Compares actor position data to a previous state and calls SERVERCOMMANDS_MoveThing to send appropriate updates.
 */
void SERVERCOMMANDS_MoveThingIfChanged( AActor *actor, const MoveThingData &oldData, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: the snapshot carries this actor's motion instead.
	if ( zx::netsnapshot::SuppressesLegacy( actor, SNAPLEGACY_MOTION ))
		return;

	if ( EnsureActorHasNetID( actor ) )
	{
		ULONG bits = 0;

		if ( actor->x != oldData.x )
			bits |= CM_X;

		if ( actor->y != oldData.y )
			bits |= CM_Y;

		if ( actor->z != oldData.z )
			bits |= CM_Z;

		if ( actor->velx != oldData.velx )
			bits |= CM_VELX;

		if ( actor->vely != oldData.vely )
			bits |= CM_VELY;

		if ( actor->velz != oldData.velz )
			bits |= CM_VELZ;

		if ( actor->angle != oldData.angle )
			bits |= CM_ANGLE;

		if ( actor->pitch != oldData.pitch )
			bits |= CM_PITCH;

		if ( actor->movedir != oldData.movedir )
			bits |= CM_MOVEDIR;

		if ( bits != 0 )
			SERVERCOMMANDS_MoveThing( actor, bits, ulPlayerExtra, flags );
	}
}

//*****************************************************************************
//
void SERVERCOMMANDS_MoveThing( AActor *actor, ULONG bits, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: the snapshot carries this actor's motion instead.
	if ( zx::netsnapshot::SuppressesLegacy( actor, SNAPLEGACY_MOTION ))
		return;

	if ( !EnsureActorHasNetID (actor) )
		return;

	// [BB] Only skip updates, if sent to all players.
	if ( flags == 0 )
		RemoveUnnecessaryPositionUpdateFlags ( actor, bits );
	else // [WS] This will inform clients not to set their lastX/Y/Z with the new position.
		bits |= CM_NOLAST;

	// [WS] Check to see if the position can be re-used by the client.
	CheckPositionReuse( actor, bits );

	// Nothing to update.
	if ( bits == 0 )
		return;

	ServerCommands::MoveThing command;
	command.SetActor( actor );
	command.SetBits( bits );
	command.SetNewX( actor->x );
	command.SetNewY( actor->y );
	command.SetNewZ( actor->z );
	command.SetLastX( actor->lastX );
	command.SetLastY( actor->lastY );
	command.SetLastZ( actor->lastZ );
	command.SetAngle( actor->angle );
	command.SetVelX( actor->velx );
	command.SetVelY( actor->vely );
	command.SetVelZ( actor->velz );
	command.SetPitch( (int)(actor->pitch) );
	command.SetMovedir( actor->movedir );
	command.sendCommandToClients( ulPlayerExtra, flags );

	// [BB] Only mark something as updated, if it the update was sent to all players.
	if ( flags == 0 )
		ActorNetPositionUpdated ( actor, bits );
}

//*****************************************************************************
//
// [Doruk-Aksoy] With `trim` off every coordinate in `bits` goes out exactly, neither left out as already sent nor sent as the client's last one to reuse.
static void MoveThingExactCommand( AActor *actor, ULONG bits, ULONG ulPlayerExtra, ServerCommandFlags flags, bool trim )
{
	if ( !EnsureActorHasNetID (actor) )
		return;

	// [BB] Only skip updates, if sent to all players.
	if ( flags == 0 )
	{
		if ( trim )
			RemoveUnnecessaryPositionUpdateFlags ( actor, bits );
	}
	else // [WS] This will inform clients not to set their lastX/Y/Z with the new position.
		bits |= CM_NOLAST;

	// [WS] Check to see if the position can be re-used by the client.
	if ( trim )
		CheckPositionReuse( actor, bits );

	// Nothing to update.
	if ( bits == 0 )
		return;

	ServerCommands::MoveThingExact command;
	command.SetActor( actor );
	command.SetBits( bits );
	command.SetNewX( actor->x );
	command.SetNewY( actor->y );
	command.SetNewZ( actor->z );
	command.SetLastX( actor->lastX );
	command.SetLastY( actor->lastY );
	command.SetLastZ( actor->lastZ );
	command.SetAngle( actor->angle );
	command.SetVelX( actor->velx );
	command.SetVelY( actor->vely );
	command.SetVelZ( actor->velz );
	command.SetPitch( (int)(actor->pitch) );
	command.SetMovedir( actor->movedir );
	command.sendCommandToClients( ulPlayerExtra, flags );

	// [BB] Only mark something as updated, if it the update was sent to all players.
	if ( flags == 0 )
		ActorNetPositionUpdated ( actor, bits );
}

//*****************************************************************************
//
void SERVERCOMMANDS_MoveThingExact( AActor *actor, ULONG bits, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: the snapshot carries this actor's motion instead.
	if ( zx::netsnapshot::SuppressesLegacy( actor, SNAPLEGACY_MOTION ))
		return;

	MoveThingExactCommand( actor, bits, ulPlayerExtra, flags, true );
}

//*****************************************************************************
//
// [Doruk-Aksoy] A death's place: a client walks a monster itself between updates and keeps a walking update's rounded coordinates as its last, so one left out or reused put a corpse a unit, or a step of narrow stairs, from the server's.
void SERVERCOMMANDS_MoveThingExactWhole( AActor *actor, ULONG bits )
{
	// [Kaori-Chani] features/net-snapshot: not sent for an actor the snapshot carries instead.
	if ( zx::netsnapshot::SuppressesLegacy( actor, SNAPLEGACY_EXISTENCE ))
		return;

	MoveThingExactCommand( actor, bits, MAXPLAYERS, 0, false );
}

//*****************************************************************************
//
// [Doruk-Aksoy] A missile's spawn angle and velocity go wherever its SpawnThing goes, so below snapshot level 3 a client's legacy copy holds them exactly; anything else keeps the motion rule, as effects spawn by the hundred.
void SERVERCOMMANDS_MoveThingExactAtSpawn( AActor *actor, ULONG bits )
{
	if ( zx::netsnapshot::SuppressesLegacy( actor, ( actor->flags & MF_MISSILE ) ? SNAPLEGACY_EXISTENCE : SNAPLEGACY_MOTION ))
		return;

	MoveThingExactCommand( actor, bits, MAXPLAYERS, 0, true );
}

//*****************************************************************************
//
void SERVERCOMMANDS_KillThing( AActor *pActor, AActor *pSource, AActor *pInflictor )
{
	// [Kaori-Chani] features/net-snapshot: the snapshot carries this actor's animation instead.
	if ( zx::netsnapshot::SuppressesLegacyAnim( pActor ))
		return;

	if ( !EnsureActorHasNetID (pActor) )
		return;

	ServerCommands::KillThing command;
	command.SetVictim( pActor );
	command.SetSource( pSource );
	command.SetInflictor( pInflictor );
	command.SetDamageType( pActor->DamageType.GetChars() );
	command.SetHealth( pActor->health );
	command.sendCommandToClients();
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetThingState( AActor *pActor, NetworkActorState state, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: the snapshot carries this actor's animation instead.
	if ( zx::netsnapshot::SuppressesLegacyAnim( pActor ))
		return;

	if ( !EnsureActorHasNetID (pActor) )
		return;

	ServerCommands::SetThingState command;
	command.SetActor( pActor );
	command.SetState( state );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetThingTarget( AActor *pActor )
{
	// [Kaori-Chani] features/net-snapshot: not sent for an actor the snapshot carries instead.
	if ( zx::netsnapshot::SuppressesLegacy( pActor, SNAPLEGACY_EXISTENCE ))
		return;

	if ( !EnsureActorHasNetID (pActor) || !EnsureActorHasNetID(pActor->target) )
		return;

	ServerCommands::SetThingTarget command;
	command.SetActor( pActor );
	command.SetTarget( pActor->target );
	command.sendCommandToClients();
}

//*****************************************************************************
//
void SERVERCOMMANDS_DestroyThing( AActor *pActor )
{
	// [Kaori-Chani] features/net-snapshot: not sent for an actor the snapshot carries instead.
	if ( zx::netsnapshot::SuppressesLegacy( pActor, SNAPLEGACY_EXISTENCE ))
		return;

	if ( !EnsureActorHasNetID (pActor) )
		return;

	ServerCommands::DestroyThing command;
	command.SetActor( pActor );
	command.sendCommandToClients();
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetThingAngle( AActor *pActor, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: the snapshot carries this actor's motion instead.
	if ( zx::netsnapshot::SuppressesLegacy( pActor, SNAPLEGACY_MOTION ))
		return;

	if ( !EnsureActorHasNetID (pActor) )
		return;

	ServerCommands::SetThingAngle command;
	command.SetActor( pActor );
	command.SetAngle( pActor->angle );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetThingAngleExact( AActor *pActor, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: the snapshot carries this actor's motion instead.
	if ( zx::netsnapshot::SuppressesLegacy( pActor, SNAPLEGACY_MOTION ))
		return;

	if ( !EnsureActorHasNetID (pActor) )
		return;

	ServerCommands::SetThingAngleExact command;
	command.SetActor( pActor );
	command.SetAngle( pActor->angle );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetThingWaterLevel( AActor *pActor, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: not sent for an actor the snapshot carries instead.
	if ( zx::netsnapshot::SuppressesLegacy( pActor, SNAPLEGACY_EXISTENCE ))
		return;

	if ( !EnsureActorHasNetID (pActor) )
		return;

	ServerCommands::SetThingWaterLevel command;
	command.SetActor( pActor );
	command.SetWaterlevel( pActor->waterlevel );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetThingFlags( AActor *pActor, FlagSet flagset, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: not sent for an actor the snapshot carries instead.
	if ( zx::netsnapshot::SuppressesLegacy( pActor, SNAPLEGACY_EXISTENCE ))
		return;

	if ( !EnsureActorHasNetID (pActor) )
		return;

	int actorFlags;

	switch ( flagset )
	{
		case FLAGSET_FLAGS:		actorFlags = pActor->flags; break;
		case FLAGSET_FLAGS2:	actorFlags = pActor->flags2; break;
		case FLAGSET_FLAGS3:	actorFlags = pActor->flags3; break;
		case FLAGSET_FLAGS4:	actorFlags = pActor->flags4; break;
		case FLAGSET_FLAGS5:	actorFlags = pActor->flags5; break;
		case FLAGSET_FLAGS6:	actorFlags = pActor->flags6; break;
		case FLAGSET_FLAGS7:	actorFlags = pActor->flags7; break;
		// [MGOOOOOO] flags8 (MBF21) had no case here, so it never replicated; flags9 is ZandroX's.
		case FLAGSET_FLAGS8:	actorFlags = pActor->flags8; break;
		case FLAGSET_FLAGS9:	actorFlags = pActor->flags9; break;
		case FLAGSET_MVFLAGS:	actorFlags = pActor->mvFlags; break;
		case FLAGSET_FUAFLAGS:	actorFlags = pActor->fua_flags; break;
		case FLAGSET_RENDERFLAGS:	actorFlags = pActor->renderflags; break;
		case FLAGSET_BOUNCEFLAGS:	actorFlags = pActor->BounceFlags; break;
		case FLAGSET_RENDERFLAGS2:	actorFlags = pActor->renderflags2; break;
		case FLAGSET_FLAGSST:	actorFlags = pActor->STFlags; break;
		default: return;
	}

	ServerCommands::SetThingFlags command;
	command.SetActor( pActor );
	command.SetFlagset( flagset );
	command.SetFlags( actorFlags );
	command.sendCommandToClients( ulPlayerExtra, flags );
	if ( ulPlayerExtra == MAXPLAYERS )
		zx::netreplication::StateChangeScope::FlagsTold( pActor, flagset );
}

//*****************************************************************************
//
void SERVERCOMMANDS_UpdateThingFlagsNotAtDefaults( AActor *pActor, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( pActor->flags != pActor->GetDefault( )->flags )
	{
		SERVERCOMMANDS_SetThingFlags( pActor, FLAGSET_FLAGS, ulPlayerExtra, flags );
	}
	if ( pActor->flags2 != pActor->GetDefault( )->flags2 )
	{
		SERVERCOMMANDS_SetThingFlags( pActor, FLAGSET_FLAGS2, ulPlayerExtra, flags );
	}
	if ( pActor->flags3 != pActor->GetDefault( )->flags3 )
	{
		SERVERCOMMANDS_SetThingFlags( pActor, FLAGSET_FLAGS3, ulPlayerExtra, flags );
	}
	if ( pActor->flags4 != pActor->GetDefault( )->flags4 )
	{
		SERVERCOMMANDS_SetThingFlags( pActor, FLAGSET_FLAGS4, ulPlayerExtra, flags );
	}
	if ( pActor->flags5 != pActor->GetDefault( )->flags5 )
	{
		SERVERCOMMANDS_SetThingFlags( pActor, FLAGSET_FLAGS5, ulPlayerExtra, flags );
	}
	if ( pActor->flags6 != pActor->GetDefault( )->flags6 )
	{
		SERVERCOMMANDS_SetThingFlags( pActor, FLAGSET_FLAGS6, ulPlayerExtra, flags );
	}
	if ( pActor->flags7 != pActor->GetDefault( )->flags7 )
	{
		SERVERCOMMANDS_SetThingFlags( pActor, FLAGSET_FLAGS7, ulPlayerExtra, flags );
	}
	// [MGOOOOOO] flags8/flags9 are authored from DECORATE and nothing in the engine writes them,
	// so these comparisons are false unless a mod actually changed one -- no extra late-join
	// traffic in practice, but a mod that does change them now stays in sync.
	if ( pActor->flags8 != pActor->GetDefault( )->flags8 )
	{
		SERVERCOMMANDS_SetThingFlags( pActor, FLAGSET_FLAGS8, ulPlayerExtra, flags );
	}
	if ( pActor->flags9 != pActor->GetDefault( )->flags9 )
	{
		SERVERCOMMANDS_SetThingFlags( pActor, FLAGSET_FLAGS9, ulPlayerExtra, flags );
	}
	// [rc4l] Same reasoning as flags8/flags9: mvFlags comes from DECORATE and the engine never writes
	// it, so this is false unless a mod changed one at runtime.
	if ( pActor->mvFlags != pActor->GetDefault( )->mvFlags )
	{
		SERVERCOMMANDS_SetThingFlags( pActor, FLAGSET_MVFLAGS, ulPlayerExtra, flags );
	}
	if ( pActor->fua_flags != pActor->GetDefault( )->fua_flags )
	{
		SERVERCOMMANDS_SetThingFlags( pActor, FLAGSET_FUAFLAGS, ulPlayerExtra, flags );
	}
	// [Doruk-Aksoy] A joiner gets render and bounce flags a state changed; a player body's are the client's to keep.
	if ( pActor->player == NULL && pActor->renderflags != pActor->GetDefault( )->renderflags )
	{
		SERVERCOMMANDS_SetThingFlags( pActor, FLAGSET_RENDERFLAGS, ulPlayerExtra, flags );
	}
	if ( pActor->BounceFlags != pActor->GetDefault( )->BounceFlags )
	{
		SERVERCOMMANDS_SetThingFlags( pActor, FLAGSET_BOUNCEFLAGS, ulPlayerExtra, flags );
	}
	// [Doruk-Aksoy] No renderflags2 bit is a client's own, so a player body's go too.
	if ( pActor->renderflags2 != pActor->GetDefault( )->renderflags2 )
	{
		SERVERCOMMANDS_SetThingFlags( pActor, FLAGSET_RENDERFLAGS2, ulPlayerExtra, flags );
	}
	// [BB] STFlags is intentionally left out here.
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetThingArguments( AActor *pActor, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: not sent for an actor the snapshot carries instead,
	// whose props re-send its args for a change sent to everyone.
	if ( zx::netsnapshot::SuppressesLegacyArgs( pActor, ( flags & SVCF_ONLYTHISCLIENT ) == 0 ))
		return;

	if ( !EnsureActorHasNetID (pActor) )
		return;

	ServerCommands::SetThingArguments command;
	command.SetActor( pActor );
	command.SetArg0( pActor->args[0] );
	command.SetArg1( pActor->args[1] );
	command.SetArg2( pActor->args[2] );
	command.SetArg3( pActor->args[3] );
	command.SetArg4( pActor->args[4] );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetThingTranslation( AActor *pActor, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: not sent for an actor the snapshot carries instead.
	if ( zx::netsnapshot::SuppressesLegacy( pActor, SNAPLEGACY_EXISTENCE ))
		return;

	if ( !EnsureActorHasNetID (pActor) )
		return;

	ServerCommands::SetThingTranslation command;
	command.SetActor( pActor );
	command.SetTranslation( pActor->Translation );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetThingProperty( AActor *pActor, ULONG ulProperty, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: not sent for an actor the snapshot carries instead,
	// whose props carry an alpha sent to everyone exactly.
	if ( zx::netsnapshot::SuppressesLegacyProperty( pActor, ulProperty,
		( flags & SVCF_ONLYTHISCLIENT ) == 0 ))
		return;

	if ( !EnsureActorHasNetID (pActor) )
		return;

	int value = 0;

	// Set one of the actor's properties, depending on what was read in.
	switch ( ulProperty )
	{
	case APROP_Speed:
		value = (int)(pActor->Speed);
		break;

	case APROP_Alpha:
		value = (int)(pActor->alpha);
		break;

	case APROP_RenderStyle:
		value = pActor->RenderStyle.AsDWORD;
		break;

	case APROP_JumpZ:
		if ( pActor->IsKindOf( RUNTIME_CLASS( APlayerPawn )))
			value = (int)(static_cast<APlayerPawn *>( pActor )->JumpZ);
		break;

	case APROP_StencilColor:
		value = pActor->Ext().fillcolor;
		break;

	case APROP_Friction:
		value = (int)(pActor->Friction);
		break;

	// [Doruk-Aksoy] features/acs-parity.
	case APROP_MaxStepHeight:
		value = (int)(pActor->MaxStepHeight);
		break;

	case APROP_MaxDropOffHeight:
		value = (int)(pActor->MaxDropOffHeight);
		break;

	// [Doruk-Aksoy] features/thru-bits.
	case APROP_FUA_ThruBits:
		value = static_cast<int>( pActor->ThruBits );
		break;

	case APROP_FUA_BounceFactor:
		value = static_cast<int>( pActor->Ext().bouncefactor.Raw() );
		break;

	case APROP_FUA_WallBounceFactor:
		value = static_cast<int>( pActor->Ext().wallbouncefactor.Raw() );
		break;

	// [MGOOOOOO] features/burrow.
	case APROP_FUA_BurrowDistance:
	case APROP_FUA_BurrowEnterTime:
	case APROP_FUA_BurrowExitTime:
	case APROP_FUA_BurrowCount:
		value = zx::burrow::GetProperty( pActor, ulProperty );
		break;

	// [MGOOOOOO] features/sticky.
	case APROP_FUA_StickHostAlpha:
		value = zx::sticky::HostAlpha( pActor );
		break;

	// [rc4l] features/quake-movement.
	case APROP_MvType:
		if ( pActor->IsKindOf( RUNTIME_CLASS( APlayerPawn )))
			value = static_cast<APlayerPawn *>( pActor )->MvType;
		break;

	// [rc4l] Ported from zandronum@f6f2e6ee1991123e36a712985f37df73bf1e1ace.
	case APROP_RejumpDelay:
		if ( pActor->IsKindOf( RUNTIME_CLASS( APlayerPawn )))
			value = static_cast<APlayerPawn *>( pActor )->RejumpDelay;
		break;

	default:
		return;
	}

	ServerCommands::SetThingProperty command;
	command.SetActor( pActor );
	command.SetProperty( ulProperty );
	command.SetValue( value );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetThingStringProperty( AActor *pActor, ULONG ulProperty, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: not sent for an actor the snapshot carries instead.
	if ( zx::netsnapshot::SuppressesLegacy( pActor, SNAPLEGACY_EXISTENCE ))
		return;

	if ( !EnsureActorHasNetID (pActor) )
		return;

	const char *value;

	// Set one of the actor's properties, depending on what was read in.
	switch ( ulProperty )
	{
	case APROP_Species:
		value = pActor->GetSpecies( );
		break;

	case APROP_NameTag:
		value = pActor->GetTag( );
		break;

	default:
		return;
	}

	ServerCommands::SetThingStringProperty command;
	command.SetActor( pActor );
	command.SetProperty( ulProperty );
	command.SetValue( value );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetThingSound( AActor *pActor, ULONG ulSound, const char *pszSound, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: not sent for an actor the snapshot carries instead.
	if ( zx::netsnapshot::SuppressesLegacy( pActor, SNAPLEGACY_EXISTENCE) )
		return;

	if ( !EnsureActorHasNetID (pActor) )
		return;

	ServerCommands::SetThingSound command;
	command.SetActor( pActor );
	command.SetSoundType( ulSound );
	command.SetSound( pszSound );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetThingSpawnPoint( AActor *pActor, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: not sent for an actor the snapshot carries instead.
	if ( zx::netsnapshot::SuppressesLegacy( pActor, SNAPLEGACY_EXISTENCE ))
		return;

	if ( !EnsureActorHasNetID (pActor) )
		return;

	ServerCommands::SetThingSpawnPoint command;
	command.SetActor( pActor );
	command.SetSpawnPointX( pActor->SpawnPoint[0] );
	command.SetSpawnPointY( pActor->SpawnPoint[1] );
	command.SetSpawnPointZ( pActor->SpawnPoint[2] );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetThingSpecial( AActor *pActor, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: not sent for an actor the snapshot carries instead,
	// whose props carry the special a send to everyone sets.
	// [MGOOOOOO] A joiner's too where the props are all that tells it, as a sector action's is.
	if ( zx::netsnapshot::SuppressesLegacyMember( pActor, SNAP_PROPSM_SPECIAL,
		(( flags & SVCF_ONLYTHISCLIENT ) == 0 ) || zx::netsnapshot::SuppressesLegacy( pActor, SNAPLEGACY_EXISTENCE )))
		return;

	if ( !EnsureActorHasNetID (pActor) )
		return;

	NetCommand command( SVC2_SETTHINGSPECIAL );
	command.addShort( pActor->NetID );
	command.addShort( pActor->special );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetThingSpecial1( AActor *pActor, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: not sent for an actor the snapshot carries instead.
	if ( zx::netsnapshot::SuppressesLegacy( pActor, SNAPLEGACY_EXISTENCE ))
		return;

	if ( !EnsureActorHasNetID (pActor) )
		return;

	ServerCommands::SetThingSpecial1 command;
	command.SetActor( pActor );
	command.SetSpecial1( pActor->special1 );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetThingSpecial2( AActor *pActor, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: not sent for an actor the snapshot carries instead.
	if ( zx::netsnapshot::SuppressesLegacy( pActor, SNAPLEGACY_EXISTENCE ))
		return;

	if ( !EnsureActorHasNetID (pActor) )
		return;

	ServerCommands::SetThingSpecial2 command;
	command.SetActor( pActor );
	command.SetSpecial2( pActor->special2 );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetThingTics( AActor *pActor, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: not sent for an actor the snapshot carries instead.
	if ( zx::netsnapshot::SuppressesLegacy( pActor, SNAPLEGACY_EXISTENCE ))
		return;

	if ( !EnsureActorHasNetID (pActor) )
		return;

	ServerCommands::SetThingTics command;
	command.SetActor( pActor );
	command.SetTics( pActor->tics );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetThingReactionTime( AActor *pActor, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: not sent for an actor the snapshot carries instead,
	// whose props carry the reaction time a send to everyone sets.
	if ( zx::netsnapshot::SuppressesLegacyMember( pActor, SNAP_PROPSM_REACTION,
		( flags & SVCF_ONLYTHISCLIENT ) == 0 ))
		return;

	if ( !EnsureActorHasNetID (pActor) )
		return;

	ServerCommands::SetThingReactionTime command;
	command.SetActor( pActor );
	command.SetReactiontime( pActor->reactiontime );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetThingTID( AActor *pActor, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: not sent for an actor the snapshot carries instead.
	if ( zx::netsnapshot::SuppressesLegacy( pActor, SNAPLEGACY_EXISTENCE ))
		return;

	if ( !EnsureActorHasNetID (pActor) )
		return;

	ServerCommands::SetThingTID command;
	command.SetActor( pActor );
	command.SetTid( pActor->tid );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetThingGravity( AActor *pActor, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: not sent for an actor the snapshot carries instead.
	if ( zx::netsnapshot::SuppressesLegacy( pActor, SNAPLEGACY_EXISTENCE ))
		return;

	if ( !EnsureActorHasNetID (pActor) )
		return;

	ServerCommands::SetThingGravity command;
	command.SetActor( pActor );
	command.SetGravity( (int)(pActor->gravity) );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetThingFrame( AActor *pActor, FState *pState, ULONG ulPlayerExtra, ServerCommandFlags flags, bool bCallStateFunction )
{
	// [Kaori-Chani] features/net-snapshot: the snapshot carries this actor's animation instead.
	if ( zx::netsnapshot::SuppressesLegacyAnim( pActor ))
		return;

	if ( !EnsureActorHasNetID (pActor) || (pState == NULL) )
		return;

	// [BB] Special handling of certain states. This perhaps is not necessary
	// but at least saves a little net traffic.
	if ( bCallStateFunction
		 && (ulPlayerExtra == MAXPLAYERS)
		 && (flags == 0)
		)
	{
		if ( pState == pActor->MeleeState )
		{
			SERVERCOMMANDS_SetThingState( pActor, STATE_MELEE );
			return;
		}
		else if ( pState == pActor->MissileState )
		{
			SERVERCOMMANDS_SetThingState( pActor, STATE_MISSILE );
			return;
		}
		else if ( pState == pActor->FindState( NAME_Wound ))
		{
			SERVERCOMMANDS_SetThingState( pActor, STATE_WOUND );
			return;
		}
		else if ( pState == pActor->FindState( NAME_Pain ))
		{
			SERVERCOMMANDS_SetThingState( pActor, STATE_PAIN );
			return;
		}
	}

	const PClass *stateOwner = FState::StaticFindStateOwner( pState );
	const bool owned = stateOwner && stateOwner->ActorInfo && stateOwner->ActorInfo->OwnsState( pState );
	const int dehFrame = DEH_FrameNumber( pState );
	// [Doruk-Aksoy] features/mbf21: a frame the client would refuse by class (unowned, or from a class the thing does not descend from) goes by its DeHackEd number.
	const zx::mbf21::FrameWire wire = zx::mbf21::ComputeFrameWire( owned,
		owned && pActor->GetClass()->IsDescendantOf( stateOwner ), dehFrame >= 0 );

	if ( wire == zx::mbf21::kFrameWireDehNumber )
	{
		ServerCommands::SetThingFrameDeh command;
		command.SetActor( pActor );
		command.SetFrame( dehFrame );
		command.SetCallStateFunction( bCallStateFunction );
		command.sendCommandToClients( ulPlayerExtra, flags );
	}
	else if ( wire == zx::mbf21::kFrameWireClassOffset )
	{
		int offset = pState - stateOwner->ActorInfo->OwnedStates;

		if ( bCallStateFunction )
		{
			ServerCommands::SetThingFrame command;
			command.SetActor( pActor );
			command.SetStateOwner( stateOwner );
			command.SetOffset( offset );
			command.sendCommandToClients( ulPlayerExtra, flags );
		}
		else
		{
			ServerCommands::SetThingFrameNF command;
			command.SetActor( pActor );
			command.SetStateOwner( stateOwner );
			command.SetOffset( offset );
			command.sendCommandToClients( ulPlayerExtra, flags );
		}
	}
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetWeaponAmmoGive( AActor *pActor, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( !EnsureActorHasNetID (pActor) )
		return;

	if ( pActor->IsKindOf( RUNTIME_CLASS( AWeapon )) == false )
		return;

	ServerCommands::SetWeaponAmmoGive command;
	command.SetWeapon( static_cast<AWeapon *>( pActor ) );
	command.SetAmmoGive1( static_cast<AWeapon *>( pActor )->AmmoGive1 );
	command.SetAmmoGive2( static_cast<AWeapon *>( pActor )->AmmoGive2 );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_ThingIsCorpse( AActor *pActor, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: the snapshot carries this actor's animation instead.
	if ( zx::netsnapshot::SuppressesLegacyAnim( pActor ))
		return;

	if ( !EnsureActorHasNetID (pActor) )
		return;

	ServerCommands::ThingIsCorpse command;
	command.SetActor( pActor );
	command.SetIsMonster( pActor->CountsAsKill() );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_HideThing( AActor *pActor, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: not sent for an actor the snapshot carries instead.
	if ( zx::netsnapshot::SuppressesLegacy( pActor, SNAPLEGACY_EXISTENCE ))
		return;

	// [BB] The client will call HideIndefinitely on the actor, which only is possible on AInventory and descendants.
	if ( !EnsureActorHasNetID (pActor) || !(pActor->IsKindOf( RUNTIME_CLASS( AInventory ))) )
		return;

	ServerCommands::HideThing command;
	command.SetItem( static_cast<AInventory*>( pActor ) );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_TeleportThing( AActor *pActor, bool bSourceFog, bool bDestFog, bool bTeleZoom, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: not sent for an actor the snapshot carries instead.
	if ( zx::netsnapshot::SuppressesLegacy( pActor, SNAPLEGACY_EXISTENCE ))
		return;

	if ( !EnsureActorHasNetID (pActor) )
		return;

	ServerCommands::TeleportThing command;
	command.SetActor( pActor );
	command.SetX( pActor->x );
	command.SetY( pActor->y );
	command.SetZ( pActor->z );
	command.SetMomx( pActor->velx );
	command.SetMomy( pActor->vely );
	command.SetMomz( pActor->velz );
	command.SetReactiontime( pActor->reactiontime );
	command.SetAngle( pActor->angle );
	command.SetSourcefog( bSourceFog );
	command.SetDestfog( bDestFog );
	command.SetTeleportzoom( bTeleZoom );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_ThingActivate( AActor *pActor, AActor *pActivator, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( !EnsureActorHasNetID (pActor) )
		return;

	// [Kaori-Chani] features/net-snapshot: not sent for an actor the snapshot carries instead.
	if ( zx::netsnapshot::SuppressesLegacy( pActor, SNAPLEGACY_EXISTENCE ))
		return;

	ServerCommands::ThingActivate command;
	command.SetActor( pActor );
	command.SetActivator( pActivator );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_ThingDeactivate( AActor *pActor, AActor *pActivator, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( !EnsureActorHasNetID (pActor) )
		return;

	// [Kaori-Chani] features/net-snapshot: not sent for an actor the snapshot carries instead.
	if ( zx::netsnapshot::SuppressesLegacy( pActor, SNAPLEGACY_EXISTENCE ))
		return;

	ServerCommands::ThingDeactivate command;
	command.SetActor( pActor );
	command.SetActivator( pActivator );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_RespawnDoomThing( AActor *pActor, bool bFog, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: not sent for an actor the snapshot carries instead.
	if ( zx::netsnapshot::SuppressesLegacy( pActor, SNAPLEGACY_EXISTENCE ))
		return;

	if ( !EnsureActorHasNetID (pActor) )
		return;

	ServerCommands::RespawnDoomThing command;
	command.SetActor( pActor );
	command.SetFog( bFog );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_RespawnRavenThing( AActor *pActor, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: the snapshot carries this actor's animation instead.
	if ( zx::netsnapshot::SuppressesLegacyAnim( pActor ))
		return;

	if ( !EnsureActorHasNetID (pActor) )
		return;

	ServerCommands::RespawnRavenThing command;
	command.SetActor( pActor );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//*****************************************************************************
//
void SERVERCOMMANDS_SpawnBlood( fixed_t x, fixed_t y, fixed_t z, angle_t dir, int damage, AActor *originator, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( originator == NULL )
		return;

	ServerCommands::SpawnBlood command;
	command.SetX( x );
	command.SetY( y );
	command.SetZ( z );
	command.SetDir( dir );
	command.SetDamage( damage );
	command.SetOriginator( originator );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SpawnBloodSplatter( fixed_t x, fixed_t y, fixed_t z, AActor *originator, bool isBloodSplatter2, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( originator == NULL )
		return;

	if ( isBloodSplatter2 == false )
	{
		ServerCommands::SpawnBloodSplatter command;
		command.SetX( x );
		command.SetY( y );
		command.SetZ( z );
		command.SetOriginator( originator );
		command.sendCommandToClients( ulPlayerExtra, flags );
	}
	else
	{
		ServerCommands::SpawnBloodSplatter2 command;
		command.SetX( x );
		command.SetY( y );
		command.SetZ( z );
		command.SetOriginator( originator );
		command.sendCommandToClients( ulPlayerExtra, flags );
	}
}

//*****************************************************************************
// SpawnPuff is essentially SpawnThing that is treated a bit differently
// by the client. It differs a lot from SpawnPuffNoNetID.
void SERVERCOMMANDS_SpawnPuff( AActor *pActor, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: not sent for an actor the snapshot carries instead.
	if ( zx::netsnapshot::SuppressesLegacy( pActor, SNAPLEGACY_EXISTENCE ))
		return;

	if ( pActor == NULL )
		return;

	// If the actor doesn't have a network ID, it's better to send it ID-less.
	if ( pActor->NetID == 0 )
	{
		ULONG ulState = STATE_SPAWN;
		if ( pActor->state == pActor->MeleeState )
			ulState = STATE_MELEE;
		else if ( pActor->state == pActor->FindState( NAME_Crash ) )
			ulState = STATE_CRASH;
		else if ( pActor->state == pActor->FindState( NAME_Death, NAME_Extreme, true ) )
			ulState = STATE_XDEATH;
		bool bSendTranslation = pActor->Translation != 0;
		SERVERCOMMANDS_SpawnPuffNoNetID( pActor, ulState, bSendTranslation, ulPlayerExtra, flags );
		return;
	}

	ServerCommands::SpawnPuff command;
	command.SetX( pActor->x );
	command.SetY( pActor->y );
	command.SetZ( pActor->z );
	command.SetPufftype( pActor->GetClass( ) );
	command.SetId( pActor->NetID );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SpawnPuffNoNetID( AActor *pActor, ULONG ulState, bool bSendTranslation, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( pActor == NULL )
		return;

	// [AK] If the puff is serversided only, don't tell the clients to spawn it.
	if ( pActor->NetworkFlags & NETFL_SERVERSIDEONLY )
		return;

	ServerCommands::SpawnPuffNoNetID command;
	command.SetX( pActor->x );
	command.SetY( pActor->y );
	command.SetZ( pActor->z );
	command.SetPufftype( pActor->GetClass() );
	command.SetStateid( ulState );
	command.SetReceiveTranslation( !!bSendTranslation );
	command.SetTranslation( pActor->Translation );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//*****************************************************************************
//
void SERVERCOMMANDS_Print( const char *pszString, ULONG ulPrintLevel, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	ServerCommands::Print command;
	command.SetPrintlevel( ulPrintLevel );
	command.SetMessage( pszString );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_PrintMid( const char *pszString, bool bBold, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	ServerCommands::PrintMid command;
	command.SetMessage( pszString );
	command.SetBold( bBold );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_PrintMOTD( const char *pszString, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	ServerCommands::PrintMOTD command;
	command.SetMotd( pszString );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_PrintHUDMessage( const char *pszString, float fX, float fY, LONG lHUDWidth, LONG lHUDHeight, LONG lType, LONG lColor, float fHoldTime, float fInTime, float fOutTime, const char *pszFont, LONG lID, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	ServerCommands::PrintHUDMessage command;
	command.SetMessage( pszString );
	command.SetX( fX );
	command.SetY( fY );
	command.SetColor( lColor );
	command.SetHoldTime( fHoldTime );
	command.SetId( lID );

	// [AK] We'll send the in and out times if they're needed.
	command.SetInTime( fInTime );
	command.SetOutTime( fOutTime );

	// [AK] Send the HUD size if it's non-zero.
	if (( lHUDWidth != 0 ) || ( lHUDHeight != 0 ))
		lType |= HUDMESSAGE_SEND_HUDSIZE;
	command.SetHudWidth( lHUDWidth );
	command.SetHudHeight( lHUDHeight );

	// [AK] Send the name of the font if it isn't SMALLFONT.
	if ( stricmp( pszFont, "SmallFont" ) != 0 )
		lType |= HUDMESSAGE_SEND_FONT;
	command.SetFontName( pszFont );

	// [AK] Initialize all unused members.
	command.SetClipRectLeft( 0 );
	command.SetClipRectTop( 0 );
	command.SetClipRectWidth( 0 );
	command.SetClipRectHeight( 0 );
	command.SetClipRectHandleAspect( true );
	command.SetWrapWidth( 0 );
	command.SetAlpha( 0 );

	command.SetType( lType );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_PrintACSHUDMessage( DLevelScript *pScript, const char *pszString, float fX, float fY, LONG lType, LONG lColor, float fHoldTime, float fInTime, float fOutTime, fixed_t Alpha, LONG lID, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	ServerCommands::PrintHUDMessage command;
	command.SetMessage( pszString );
	command.SetX( fX );
	command.SetY( fY );
	command.SetColor( lColor );
	command.SetHoldTime( fHoldTime );
	command.SetId( lID );

	// [AK] Send the HUD message type and also indicate that it's from ACS.
	LONG lNewType = (( lType & HUDMESSAGETYPE_MASK ) | HUDMESSAGE_ACS );

	// [AK] We'll send the in and out times if they're needed.
	command.SetInTime( fInTime );
	command.SetOutTime( fOutTime );

	// [AK] Send the HUD size if it's non-zero.
	if (( pScript->hudwidth != 0 ) || ( pScript->hudheight != 0 ))
		lNewType |= HUDMESSAGE_SEND_HUDSIZE;
	command.SetHudWidth( pScript->hudwidth );
	command.SetHudHeight( pScript->hudheight );

	// [AK] Send the clipping rectangle and wrap width if necessary.
	if (( pScript->ClipRectWidth != 0 ) || ( pScript->ClipRectHeight != 0 ))
		lNewType |= HUDMESSAGE_SEND_CLIPRECT;
	command.SetClipRectLeft( pScript->ClipRectLeft );
	command.SetClipRectTop( pScript->ClipRectTop );
	command.SetClipRectWidth( pScript->ClipRectWidth );
	command.SetClipRectHeight( pScript->ClipRectHeight );
	command.SetClipRectHandleAspect( pScript->HandleAspect );

	// [AK] Send the wrap width if it's non-zero.
	if ( pScript->WrapWidth != 0 )
		lNewType |= HUDMESSAGE_SEND_WRAPWIDTH;
	command.SetWrapWidth( pScript->WrapWidth );

	// [AK] Send the name of the font if it isn't SMALLFONT.
	if ( pScript->activefont != SmallFont )
		lNewType |= HUDMESSAGE_SEND_FONT;
	command.SetFontName( pScript->activefontname.GetChars( ));

	// [AK] Send the alpha only if we need to.
	if (( lType & HUDMSG_ALPHA ) && ( Alpha < 65536 ))
		lNewType |= HUDMESSAGE_NET_ALPHA;
	command.SetAlpha( Alpha );

	// [AK] Shift the bits of the layer and visibility flags so they match the
	// HUDMESSAGE_NET_LAYERMASK and HUDMESSAGE_NET_VISIBLEMASK bit masks.
	lNewType |= zx::hudlayers::ComputeHudNetLayerBits( lType );
	lNewType |= (( lType & HUDMSG_VISIBILITY_MASK ) >> 3 );

	// [AK] Convert any remaining ACS HUD message flags that may be used, so
	// all of the flags can fit into a single short which we'll send.
	if ( lType & HUDMSG_LOG )
		lNewType |= HUDMESSAGE_NET_LOG;
	if ( lType & HUDMSG_ADDBLEND )
		lNewType |= HUDMESSAGE_NET_ADDBLEND;
	if ( lType & HUDMSG_NOWRAP )
		lNewType |= HUDMESSAGE_NET_NOWRAP;

	command.SetType( lNewType );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_PrintTeamScoresMessage( unsigned int team, unsigned int scorer, unsigned int assister, unsigned int numPoints, unsigned int playerExtra, ServerCommandFlags flags )
{
	if (( TEAM_CheckIfValid( team ) == false ) || ( PLAYER_IsValidPlayer( scorer ) == false ) || ( numPoints == 0 ))
		return;

	ServerCommands::PrintTeamScoresMessage command;
	command.SetTeam( team );
	command.SetScorer( scorer );
	command.SetAssister( assister );
	command.SetNumPoints( numPoints );
	command.sendCommandToClients( playerExtra, flags );
}

//*****************************************************************************
//*****************************************************************************
//
void SERVERCOMMANDS_SetGameMode( ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	NetCommand command( SVC_SETGAMEMODE );
	command.addByte( GAMEMODE_GetCurrentMode( ));
	command.addByte( instagib );
	command.addByte( buckshot );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetGameSkill( ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	NetCommand command( SVC_SETGAMESKILL );
	command.addByte( gameskill );
	command.addByte( botskill );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetGameDMFlags( ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	NetCommand command ( SVC_SETGAMEDMFLAGS );
	command.addLong ( dmflags );
	command.addLong ( dmflags2 );
	command.addLong ( compatflags );
	command.addLong ( compatflags2 );
	command.addLong ( zacompatflags );
	command.addLong ( zadmflags );
	command.addLong ( sv_forbidvoteflags );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetGameModeLimits( ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	NetCommand command ( SVC_SETGAMEMODELIMITS );
	command.addShort( fraglimit );
	command.addFloat( timelimit );
	command.addShort( pointlimit );
	command.addByte( duellimit );
	command.addByte( winlimit );
	command.addByte( wavelimit );
	command.addByte( sv_cheats );
	command.addByte( sv_fastweapons );
	command.addByte( sv_maxlives );
	command.addByte( sv_maxteams );
	// [BB] The value of sv_gravity is irrelevant when sv_gravity hasn't been changed since the map start
	// and the map has a custom gravity value in MAPINFO. level.gravity always contains the used gravity value,
	// so we just send this one instead of sv_gravity.
	command.addFloat( level.gravity );
	// [BB] sv_aircontrol needs to be handled similarly to sv_gravity.
	command.addFloat( static_cast<float>(level.aircontrol) / 65536.f );
	// [WS] Send in sv_coop_damagefactor.
	command.addFloat( sv_coop_damagefactor );
	// [WS] Send in alwaysapplydmflags.
	command.addBit( alwaysapplydmflags );
	// [AK] Send sv_unlimited_pickup.
	command.addBit( sv_unlimited_pickup );
	// [TP] Send sv_limitcommands
	command.addBit( sv_limitcommands );
	// [AK] Send sv_respawninsurvivalinvasion.
	command.addBit( sv_respawninsurvivalinvasion );
	// [rc4l] Ported from zandronum@f5b68175b468f0fdfb7119369fa10d5ba87f2464: send sv_requireskulltoscore.
	command.addBit( sv_requireskulltoscore );
	// [AM] Send lobby map.
	command.addString( lobby );
	// [AK] Send sv_allowprivatechat.
	command.addByte( sv_allowprivatechat );
	// [AK] Send sv_allowvoicechat.
	command.addByte( sv_allowvoicechat );
	// [AK] Send sv_proximityvoicechat.
	command.addByte( sv_proximityvoicechat );
	// [AK] Send the min proximity voice chat rolloff distance.
	command.addFloat( sv_minproximityrolloffdist );
	// [AK] Send the max proximity voice chat rolloff distance.
	command.addFloat( sv_maxproximityrolloffdist );
	// [AK] Send sv_respawndelaytime.
	command.addFloat( sv_respawndelaytime );
	// [TRSR] Send sv_nocallvote.
	command.addByte( sv_nocallvote );
	// [RK] Send in the minimum FOV.
	command.addFloat( sv_minfov );
	// [RK] Send in the maximum FOV.
	command.addFloat( sv_maxfov );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetGameEndLevelDelay( ULONG ulEndLevelDelay, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	NetCommand command( SVC_SETGAMEENDLEVELDELAY );
	command.addShort( ulEndLevelDelay );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetGameModeState( ULONG ulState, ULONG ulCountdownTicks, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	NetCommand command( SVC_SETGAMEMODESTATE );
	command.addByte( ulState );
	command.addShort( ulCountdownTicks );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetDuelNumDuels( ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	NetCommand command( SVC_SETDUELNUMDUELS );
	command.addByte( DUEL_GetNumDuels( ));
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetLMSSpectatorSettings( ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	NetCommand command( SVC_SETLMSSPECTATORSETTINGS );
	command.addLong( lmsspectatorsettings );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetLMSAllowedWeapons( ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	NetCommand command( SVC_SETLMSALLOWEDWEAPONS );
	command.addLong( lmsallowedweapons );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetInvasionNumMonstersLeft( ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	NetCommand command( SVC_SETINVASIONNUMMONSTERSLEFT );
	command.addShort( INVASION_GetNumMonstersLeft( ));
	command.addShort( INVASION_GetNumArchVilesLeft( ));
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetInvasionWave( ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	NetCommand command( SVC_SETINVASIONWAVE );
	command.addByte( INVASION_GetCurrentWave( ));
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetSimpleCTFSTMode( ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	NetCommand command( SVC_SETSIMPLECTFSTMODE );
	command.addByte( !!TEAM_GetSimpleCTFSTMode( ));
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_DoPossessionArtifactPickedUp( ULONG ulPlayer, ULONG ulTicks, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayer( ulPlayer ) == false )
		return;

	NetCommand command( SVC_DOPOSSESSIONARTIFACTPICKEDUP );
	command.addByte( ulPlayer );
	command.addShort( ulTicks );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_DoPossessionArtifactDropped( ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	NetCommand command( SVC_DOPOSSESSIONARTIFACTDROPPED );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_DoGameModeFight( ULONG ulCurrentWave, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	NetCommand command( SVC_DOGAMEMODEFIGHT );
	command.addByte( ulCurrentWave );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_DoGameModeCountdown( ULONG ulTicks, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	NetCommand command( SVC_DOGAMEMODECOUNTDOWN );
	command.addShort( ulTicks );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_DoGameModeWinSequence( ULONG ulWinner, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	NetCommand command( SVC_DOGAMEMODEWINSEQUENCE );
	command.addByte( ulWinner );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetDominationPointOwner( ULONG ulPoint, unsigned int team, bool broadcast, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	ServerCommands::SetDominationPointOwner command;
	command.SetPoint( ulPoint );
	command.SetTeam( team );
	command.SetBroadcast( broadcast );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetDominationPointState( ULONG ulPoint, DPOINT_s state, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	ServerCommands::SetDominationPointState command;
	command.SetPoint( ulPoint );
	command.SetDisabled( state.disabled );

	// [TRSR] This serves to initialize the contesters even with an empty list.
	command.PushToContesters( 0 );
	command.ClearContesters();
	for ( std::set<int>::iterator it = state.contesting.begin(); it != state.contesting.end(); ++it )
	{
		command.PushToContesters( *it );
	}

	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetTeamScore( ULONG ulTeam, ULONG ulType, bool bAnnounce, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( TEAM_CheckIfValid( ulTeam ) == false )
		return;

	LONG lScore = 0;

	switch ( ulType )
	{
		case TEAMSCORE_FRAGS:
			lScore = TEAM_GetFragCount( ulTeam );
			break;

		case TEAMSCORE_POINTS:
			lScore = TEAM_GetPointCount( ulTeam );
			break;
		
		case TEAMSCORE_WINS:
			lScore = TEAM_GetWinCount( ulTeam );
			break;
	}

	NetCommand command( SVC_SETTEAMSCORE );
	command.addByte( ulTeam );
	command.addBit( bAnnounce );
	command.addShortByte( ulType, 5 );
	command.addVariable( lScore );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetTeamReturnTicks( ULONG ulTeam, ULONG ulReturnTicks, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [BB] Allow teams.Size( ) here, this handles the white flag.
	if (( TEAM_CheckIfValid ( ulTeam ) == false ) && ( ulTeam != teams.Size() ))
		return;

	NetCommand command( SVC_SETTEAMRETURNTICKS );
	command.addByte( ulTeam );
	command.addShort( ulReturnTicks );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_TeamItemReturned( unsigned int player, unsigned int team, unsigned int playerExtra, ServerCommandFlags flags )
{
	if (( player != MAXPLAYERS ) && ( PLAYER_IsValidPlayer( player ) == false ))
		return;

	// [BB] Allow teams.Size( ) here, this handles the white flag.
	if (( TEAM_CheckIfValid ( team ) == false ) && ( team != teams.Size() ))
		return;

	NetCommand command( SVC_TEAMITEMRETURNED );
	command.addByte( player );
	command.addByte( team );
	command.sendCommandToClients( playerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_TeamItemDropped( unsigned int player, unsigned int team, unsigned int playerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayer( player ) == false )
		return;

	NetCommand command( SVC_TEAMITEMDROPPED );
	command.addByte( player );
	command.addByte( team );
	command.sendCommandToClients( playerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SpawnMissile( AActor *pMissile, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( pMissile == NULL )
		return;

	// [Kaori-Chani] features/net-snapshot: not sent for an actor the snapshot carries instead.
	if ( zx::netsnapshot::SuppressesLegacy( pMissile, SNAPLEGACY_EXISTENCE ))
		return;

	// [AK] If the missile is serversided only, don't tell the clients to spawn it.
	if ( pMissile->NetworkFlags & NETFL_SERVERSIDEONLY )
		return;

	ServerCommands::SpawnMissile command;
	command.SetX( pMissile->x );
	command.SetY( pMissile->y );
	command.SetZ( pMissile->z );
	command.SetVelX( pMissile->velx );
	command.SetVelY( pMissile->vely );
	command.SetVelZ( pMissile->velz );
	command.SetMissileType( pMissile->GetClass() );
	command.SetNetID( pMissile->NetID );

	if ( pMissile->target )
		command.SetTargetNetID( pMissile->target->NetID );
	else
		command.SetTargetNetID( 0 );

	command.sendCommandToClients( ulPlayerExtra, flags );

	// [BB] It's possible that the angle can't be derived from the velocity
	// of the missle. In this case the correct angle has to be told to the clients.
 	if( pMissile->angle != R_PointToAngle2( 0, 0, pMissile->velx, pMissile->vely ))
		SERVERCOMMANDS_SetThingAngle( pMissile, ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SpawnMissileExact( AActor *pMissile, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( pMissile == NULL )
		return;

	// [Kaori-Chani] features/net-snapshot: not sent for an actor the snapshot carries instead.
	if ( zx::netsnapshot::SuppressesLegacy( pMissile, SNAPLEGACY_EXISTENCE ))
		return;

	// [AK] If the missile is serversided only, don't tell the clients to spawn it.
	if ( pMissile->NetworkFlags & NETFL_SERVERSIDEONLY )
		return;

	ServerCommands::SpawnMissileExact command;
	command.SetX( pMissile->x );
	command.SetY( pMissile->y );
	command.SetZ( pMissile->z );
	command.SetVelX( pMissile->velx );
	command.SetVelY( pMissile->vely );
	command.SetVelZ( pMissile->velz );
	command.SetMissileType( pMissile->GetClass() );
	command.SetNetID( pMissile->NetID );

	if ( pMissile->target )
		command.SetTargetNetID( pMissile->target->NetID );
	else
		command.SetTargetNetID( 0 );

	command.sendCommandToClients( ulPlayerExtra, flags );

	// [BB] It's possible that the angle can't be derived from the velocity
	// of the missle. In this case the correct angle has to be told to the clients.
 	if( pMissile->angle != R_PointToAngle2( 0, 0, pMissile->velx, pMissile->vely ) )
		SERVERCOMMANDS_SetThingAngleExact( pMissile, ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_MissileExplode( AActor *pMissile, line_t *pLine, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: the snapshot carries this actor's animation instead.
	if ( zx::netsnapshot::SuppressesLegacyAnim( pMissile ))
		return;

	if ( !EnsureActorHasNetID (pMissile) )
		return;

	ServerCommands::MissileExplode command;
	command.SetMissile( pMissile );

	if ( pLine != NULL )
		command.SetLineId( pLine - lines );
	else
		command.SetLineId( -1 );

	command.SetX( pMissile->x );
	command.SetY( pMissile->y );
	command.SetZ( pMissile->z );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//*****************************************************************************
//
void SERVERCOMMANDS_WeaponSound( ULONG ulPlayer, const char *pszSound, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayer( ulPlayer ) == false )
		return;

	zx::netreplication::StateSoundScope::Told( players[ulPlayer].mo, CHAN_WEAPON, pszSound );
	ServerCommands::WeaponSound command;
	command.SetPlayer( &players[ulPlayer] );
	command.SetSound( pszSound );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_WeaponChange( ULONG ulPlayer, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayer( ulPlayer ) == false || players[ulPlayer].ReadyWeapon == NULL )
		return;

	ServerCommands::WeaponChange command;
	command.SetPlayer( &players[ulPlayer] );
	command.SetWeaponType( players[ulPlayer].ReadyWeapon->GetClass() );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_WeaponRailgun( AActor *source, const FVector3 &start, const FVector3 &end, int color1, int color2, float maxDiff, int railFlags, angle_t angleOffset, const PClass *spawnClass, int duration, float sparsity, float drift, int spiralOffset, bool hitSurface, const PClass *puffClass, unsigned int playerExtra, ServerCommandFlags flags )
{
	// Evidently, to draw a railgun trail, there must be a source actor.
	if ( !EnsureActorHasNetID (source) )
		return;

	ServerCommands::WeaponRailgun command;
	command.SetSource( source );
	command.SetStart( start );
	command.SetEnd( end );
	command.SetColor1( color1 );
	command.SetColor2( color2 );
	command.SetMaxDiff( maxDiff );
	command.SetAngleOffset( angleOffset );
	command.SetSpawnClass( spawnClass );
	command.SetDuration( duration );
	command.SetSparsity( sparsity );
	command.SetDrift( drift );
	command.SetSpiralOffset( spiralOffset );
	command.SetFlags( railFlags );
	// [rc4l] Ported from zandronum@a8d26c5591fafdaa655603fc42e1198ecf860d5b: where the rail stopped and, when its puff marks, the puff's class.
	command.SetHitSurface( hitSurface );
	command.SetUsePuffDecal( puffClass != nullptr );
	command.SetPuffClass( puffClass );

	// [TP] Recent ZDoom versions have added more railgun parameters. Add these parameters to the command
	// only if they're not at defaults.
	command.SetExtended( ComputeRailgunExtended( angleOffset, spawnClass != nullptr, duration, sparsity, drift, spiralOffset ));

	command.sendCommandToClients( playerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetWeaponZoomFactor( const unsigned int player, const float zoom, const int zoomFlags, const unsigned int playerExtra, ServerCommandFlags flags )
{
	if (( PLAYER_IsValidPlayer( player ) == false ) || ( players[player].ReadyWeapon == nullptr ))
		return;

	ServerCommands::SetWeaponZoomFactor command;
	command.SetPlayer( &players[player] );
	command.SetZoom( zoom );
	command.SetFlags( zoomFlags );
	command.sendCommandToClients( playerExtra, flags );
}

//*****************************************************************************
//*****************************************************************************
//
void SERVERCOMMANDS_SetSectorFloorPlane( ULONG ulSector, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ulSector >= (ULONG)numsectors )
		return;

	// [Kaori-Chani] features/net-snapshot: a write every client is sent folds into a GONE pending
	// on its plane, so a late GONE cannot undo it.
	zx::netsnapshot::FoldPlaneWrite( ulSector, false, ulPlayerExtra, flags );

	ServerCommands::SetSectorFloorPlane command;
	command.SetSector( &sectors[ulSector] );
	command.SetHeight( sectors[ulSector].floorplane.d );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetSectorCeilingPlane( ULONG ulSector, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ulSector >= (ULONG)numsectors )
		return;

	// [Kaori-Chani] features/net-snapshot: a write every client is sent folds into a GONE pending
	// on its plane, so a late GONE cannot undo it.
	zx::netsnapshot::FoldPlaneWrite( ulSector, true, ulPlayerExtra, flags );

	ServerCommands::SetSectorCeilingPlane command;
	command.SetSector( &sectors[ulSector] );
	command.SetHeight( sectors[ulSector].ceilingplane.d );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetSectorFloorPlaneSlope( ULONG ulSector, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ulSector >= (ULONG)numsectors )
		return;

	ServerCommands::SetSectorFloorPlaneSlope command;
	command.SetSector( &sectors[ulSector] );
	command.SetA( sectors[ulSector].floorplane.a );
	command.SetB( sectors[ulSector].floorplane.b );
	command.SetC( sectors[ulSector].floorplane.c );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetSectorCeilingPlaneSlope( ULONG ulSector, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ulSector >= (ULONG)numsectors )
		return;

	ServerCommands::SetSectorCeilingPlaneSlope command;
	command.SetSector( &sectors[ulSector] );
	command.SetA( sectors[ulSector].ceilingplane.a );
	command.SetB( sectors[ulSector].ceilingplane.b );
	command.SetC( sectors[ulSector].ceilingplane.c );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetSectorLightLevel( ULONG ulSector, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ulSector >= (ULONG)numsectors )
		return;

	ServerCommands::SetSectorLightLevel command;
	command.SetSector( &sectors[ulSector] );
	command.SetLightLevel( sectors[ulSector].lightlevel );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetSectorColor( ULONG ulSector, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ulSector >= (ULONG)numsectors )
		return;

	ServerCommands::SetSectorColor command;
	command.SetSector( &sectors[ulSector] );
	command.SetRed( sectors[ulSector].ColorMap->Color.r );
	command.SetGreen( sectors[ulSector].ColorMap->Color.g );
	command.SetBlue( sectors[ulSector].ColorMap->Color.b );
	command.SetDesaturate( sectors[ulSector].ColorMap->Desaturate );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetSectorColorByTag( ULONG ulTag, ULONG ulRed, ULONG ulGreen, ULONG ulBlue, ULONG ulDesaturate, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	ServerCommands::SetSectorColorByTag command;
	command.SetTag( ulTag );
	command.SetRed( ulRed );
	command.SetGreen( ulGreen );
	command.SetBlue( ulBlue );
	command.SetDesaturate( ulDesaturate );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetSectorFade( ULONG ulSector, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ulSector >= (ULONG)numsectors )
		return;

	ServerCommands::SetSectorFade command;
	command.SetSector( &sectors[ulSector] );
	command.SetRed( sectors[ulSector].ColorMap->Fade.r );
	command.SetGreen( sectors[ulSector].ColorMap->Fade.g );
	command.SetBlue( sectors[ulSector].ColorMap->Fade.b );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetSectorFadeByTag( ULONG ulTag, ULONG ulRed, ULONG ulGreen, ULONG ulBlue, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	ServerCommands::SetSectorFadeByTag command;
	command.SetTag( ulTag );
	command.SetRed( ulRed );
	command.SetGreen( ulGreen );
	command.SetBlue( ulBlue );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetSectorFlat( ULONG ulSector, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ulSector >= (ULONG)numsectors )
		return;

	ServerCommands::SetSectorFlat command;
	command.SetSector( &sectors[ulSector] );
	command.SetCeilingFlatName( TexMan( sectors[ulSector].GetTexture( sector_t::ceiling ))->Name );
	command.SetFloorFlatName( TexMan( sectors[ulSector].GetTexture( sector_t::floor ))->Name );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetSectorPanning( ULONG ulSector, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ulSector >= (ULONG)numsectors )
		return;

	ServerCommands::SetSectorPanning command;
	command.SetSector( &sectors[ulSector] );
	command.SetCeilingXOffset( sectors[ulSector].GetXOffset( sector_t::ceiling ));
	command.SetCeilingYOffset( sectors[ulSector].GetYOffset( sector_t::ceiling, false ));
	command.SetFloorXOffset( sectors[ulSector].GetXOffset( sector_t::floor ));
	command.SetFloorYOffset( sectors[ulSector].GetYOffset( sector_t::floor, false ));
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetSectorRotation( ULONG ulSector, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ulSector >= (ULONG)numsectors )
		return;

	ServerCommands::SetSectorRotation command;
	command.SetSector( &sectors[ulSector] );
	command.SetCeilingRotation( sectors[ulSector].GetAngle( sector_t::ceiling, false ) / ANGLE_1 );
	command.SetFloorRotation( sectors[ulSector].GetAngle( sector_t::floor, false ) / ANGLE_1 );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetSectorRotationByTag( ULONG ulTag, LONG lFloorRot, LONG lCeilingRot, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	ServerCommands::SetSectorRotationByTag command;
	command.SetTag( ulTag );
	command.SetCeilingRotation( lCeilingRot );
	command.SetFloorRotation( lFloorRot );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetSectorScale( ULONG ulSector, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ulSector >= (ULONG)numsectors )
		return;

	ServerCommands::SetSectorScale command;
	command.SetSector( &sectors[ulSector] );
	command.SetCeilingXScale( sectors[ulSector].GetXScale( sector_t::ceiling ) );
	command.SetCeilingYScale( sectors[ulSector].GetYScale( sector_t::ceiling ) );
	command.SetFloorXScale( sectors[ulSector].GetXScale( sector_t::floor ) );
	command.SetFloorYScale( sectors[ulSector].GetYScale( sector_t::floor ) );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetSectorSpecial( ULONG ulSector, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ulSector >= (ULONG)numsectors )
		return;

	ServerCommands::SetSectorSpecial command;
	command.SetSector( &sectors[ulSector] );
	command.SetSpecial( sectors[ulSector].special );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetSectorFriction( ULONG ulSector, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ulSector >= (ULONG)numsectors )
		return;

	ServerCommands::SetSectorFriction command;
	command.SetSector( &sectors[ulSector] );
	command.SetFriction( sectors[ulSector].friction );
	command.SetMoveFactor( sectors[ulSector].movefactor );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetSectorAngleYOffset( ULONG ulSector, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ulSector >= (ULONG)numsectors )
		return;

	ServerCommands::SetSectorAngleYOffset command;
	command.SetSector( &sectors[ulSector] );
	command.SetCeilingBaseAngle( sectors[ulSector].planes[sector_t::ceiling].xform.base_angle );
	command.SetCeilingBaseYOffset( sectors[ulSector].planes[sector_t::ceiling].xform.base_yoffs );
	command.SetFloorBaseAngle( sectors[ulSector].planes[sector_t::floor].xform.base_angle );
	command.SetFloorBaseYOffset( sectors[ulSector].planes[sector_t::floor].xform.base_yoffs );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetSectorGravity( ULONG ulSector, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ulSector >= (ULONG)numsectors )
		return;

	ServerCommands::SetSectorGravity command;
	command.SetSector( &sectors[ulSector] );
	command.SetGravity( sectors[ulSector].gravity );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
// [Doruk-Aksoy] features/acs-parity: a server script's particle, which the client makes itself.
void SERVERCOMMANDS_SpawnParticle( const zx::acsparity::ParticleSpawn &particle, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	ServerCommands::SpawnParticle command;
	command.SetColor( particle.color );
	command.SetBright( particle.bright ? 1 : 0 );
	command.SetTtl( particle.ttl );
	command.SetAlpha( particle.alpha );
	command.SetFadestep( particle.fadestep );
	command.SetSize( particle.size );
	command.SetSizestep( particle.sizestep );
	command.SetX( particle.pos[0] );
	command.SetY( particle.pos[1] );
	command.SetZ( particle.pos[2] );
	command.SetVelX( particle.vel[0] );
	command.SetVelY( particle.vel[1] );
	command.SetVelZ( particle.vel[2] );
	command.SetAccX( particle.acc[0] );
	command.SetAccY( particle.acc[1] );
	command.SetAccZ( particle.acc[2] );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
// [Doruk-Aksoy] features/acs-parity: each plane's own terrain by name, None for its flat's.
void SERVERCOMMANDS_SetSectorTerrain( ULONG ulSector, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ulSector >= (ULONG)numsectors )
		return;

	const sector_t &sec = sectors[ulSector];
	const auto nameOf = []( int terrain ) { return terrain >= 0 && terrain < (int)Terrains.Size( ) ? Terrains[terrain].Name : FName( NAME_None ); };
	ServerCommands::SetSectorTerrain command;
	command.SetSector( &sectors[ulSector] );
	command.SetFloorTerrain( nameOf( sec.terrainnum[sector_t::floor] ));
	command.SetCeilingTerrain( nameOf( sec.terrainnum[sector_t::ceiling] ));
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
// [Doruk-Aksoy] features/sector-glow: each plane's own glow colour and height.
void SERVERCOMMANDS_SetSectorGlow( ULONG ulSector, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ulSector >= (ULONG)numsectors )
		return;

	const sector_t &sec = sectors[ulSector];
	ServerCommands::SetSectorGlow command;
	command.SetSector( &sectors[ulSector] );
	command.SetFloorColor( (int)sec.planes[sector_t::floor].GlowColor );
	command.SetFloorHeight( sec.planes[sector_t::floor].GlowHeight );
	command.SetCeilingColor( (int)sec.planes[sector_t::ceiling].GlowColor );
	command.SetCeilingHeight( sec.planes[sector_t::ceiling].GlowHeight );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
// [Doruk-Aksoy] features/fog-density: a sector's own fog density.
void SERVERCOMMANDS_SetSectorFogDensity( ULONG ulSector, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ulSector >= (ULONG)numsectors )
		return;

	ServerCommands::SetSectorFogDensity command;
	command.SetSector( &sectors[ulSector] );
	command.SetDensity( sectors[ulSector].FogDensity );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
// [Doruk-Aksoy] features/destructible: each part of a sector's health.
void SERVERCOMMANDS_SetSectorHealth( ULONG ulSector, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ulSector >= (ULONG)numsectors )
		return;

	ServerCommands::SetSectorHealth command;
	command.SetSector( &sectors[ulSector] );
	command.SetFloor( sectors[ulSector].healthfloor );
	command.SetCeiling( sectors[ulSector].healthceiling );
	command.SetPart3d( sectors[ulSector].health3d );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
// [Doruk-Aksoy] features/destructible: a line's health.
void SERVERCOMMANDS_SetLineHealth( ULONG ulLine, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ulLine >= (ULONG)numlines )
		return;

	ServerCommands::SetLineHealth command;
	command.SetLine( &lines[ulLine] );
	command.SetHealth( lines[ulLine].health );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
// [Doruk-Aksoy] features/portals: the line a line's portal leads to now, NULL for nowhere.
void SERVERCOMMANDS_SetLinePortalTarget( ULONG ulLine, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ulLine >= (ULONG)numlines )
		return;

	const int destination = P_LinePortalDestination( &lines[ulLine] );
	ServerCommands::FuaSetLinePortalTarget command;
	command.SetLine( &lines[ulLine] );
	command.SetDestination( destination >= 0 ? &lines[destination] : NULL );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
// [Doruk-Aksoy] features/sector-damage: a sector's own damage fields, which a client's damage tint reads.
void SERVERCOMMANDS_SetSectorDamage( ULONG ulSector, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ulSector >= (ULONG)numsectors )
		return;

	const sectordamage_t &d = sectors[ulSector].damage;
	ServerCommands::SetSectorDamage command;
	command.SetSector( &sectors[ulSector] );
	command.SetAmount( d.amount );
	command.SetType( d.type );
	command.SetInterval( d.interval );
	command.SetLeak( d.leak );
	command.SetFlags( (int)d.flags );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetSectorReflection( ULONG ulSector, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ulSector >= (ULONG)numsectors )
		return;

	ServerCommands::SetSectorReflection command;
	command.SetSector( &sectors[ulSector] );
	command.SetCeilingReflection( sectors[ulSector].reflect[sector_t::ceiling] );
	command.SetFloorReflection( sectors[ulSector].reflect[sector_t::floor] );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_StopSectorLightEffect( ULONG ulSector, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ulSector >= (ULONG)numsectors )
		return;

	ServerCommands::StopSectorLightEffect command;
	command.SetSector( &sectors[ulSector] );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_DestroyAllSectorMovers( ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	ServerCommands::DestroyAllSectorMovers().sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//*****************************************************************************
//
void SERVERCOMMANDS_DoSectorLightFireFlicker( ULONG ulSector, LONG lMaxLight, LONG lMinLight, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ulSector >= (ULONG)numsectors )
		return;

	ServerCommands::DoSectorLightFireFlicker command;
	command.SetSector( &sectors[ulSector] );
	command.SetMaxLight( lMaxLight );
	command.SetMinLight( lMinLight );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_DoSectorLightFlicker( ULONG ulSector, LONG lMaxLight, LONG lMinLight, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ulSector >= (ULONG)numsectors )
		return;

	// [Kaori-Chani] Stock built a fire flicker, so a client ran one where the server flickered.
	ServerCommands::DoSectorLightFlicker command;
	command.SetSector( &sectors[ulSector] );
	command.SetMaxLight( lMaxLight );
	command.SetMinLight( lMinLight );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_DoSectorLightLightFlash( ULONG ulSector, LONG lMaxLight, LONG lMinLight, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ulSector >= (ULONG)numsectors )
		return;

	ServerCommands::DoSectorLightLightFlash command;
	command.SetSector( &sectors[ulSector] );
	command.SetMaxLight( lMaxLight );
	command.SetMinLight( lMinLight );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_DoSectorLightStrobe( ULONG ulSector, LONG lDarkTime, LONG lBrightTime, LONG lMaxLight, LONG lMinLight, LONG lCount, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ulSector >= (ULONG)numsectors )
		return;

	ServerCommands::DoSectorLightStrobe command;
	command.SetSector( &sectors[ulSector] );
	command.SetDarkTime( lDarkTime );
	command.SetBrightTime( lBrightTime );
	command.SetMaxLight( lMaxLight );
	command.SetMinLight( lMinLight );
	command.SetCount( lCount );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_DoSectorLightGlow( ULONG ulSector, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ulSector >= (ULONG)numsectors )
		return;

	ServerCommands::DoSectorLightGlow command;
	command.SetSector( &sectors[ulSector] );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_DoSectorLightGlow2( ULONG ulSector, LONG lStart, LONG lEnd, LONG lTics, LONG lMaxTics, bool bOneShot, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ulSector >= (ULONG)numsectors )
		return;

	ServerCommands::DoSectorLightGlow2 command;
	command.SetSector( &sectors[ulSector] );
	command.SetStartLight( lStart );
	command.SetEndLight( lEnd );
	command.SetTics( lTics );
	command.SetMaxTics( lMaxTics );
	command.SetOneShot( bOneShot );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_DoSectorLightPhased( ULONG ulSector, LONG lBaseLevel, LONG lPhase, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ulSector >= (ULONG)numsectors )
		return;

	ServerCommands::DoSectorLightPhased command;
	command.SetSector( &sectors[ulSector] );
	command.SetBaseLevel( lBaseLevel );
	command.SetPhase( lPhase );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//*****************************************************************************
//
// [Doruk-Aksoy] features/line-specials: the colour a line's automap draws it in, Line_SetAutomapStyle's.
void SERVERCOMMANDS_SetLineAutomapStyle( ULONG ulLine, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ulLine >= (ULONG)numlines )
		return;

	ServerCommands::SetLineAutomapStyle command;
	command.SetLine( &lines[ulLine] );
	command.SetStyle( lines[ulLine].automapstyle );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
// [Doruk-Aksoy] features/line-specials: Line_SetAutomapFlags marking a line mapped or not, as one change each client makes to its own.
void SERVERCOMMANDS_SetLineMapped( ULONG ulLine, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ulLine >= (ULONG)numlines )
		return;

	ServerCommands::SetLineMapped command;
	command.SetLine( &lines[ulLine] );
	command.SetMapped( ( lines[ulLine].flags & ML_MAPPED ) ? 1 : 0 );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetLineAlpha( ULONG ulLine, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ulLine >= (ULONG)numlines )
		return;

	ServerCommands::SetLineAlpha command;
	command.SetLine( &lines[ulLine] );
	command.SetAlpha( lines[ulLine].Alpha );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetLineTexture( ULONG ulLine, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ulLine >= (ULONG)numlines )
		return;

	SERVERCOMMANDS_SetLineTextureParts( ulLine, lines[ulLine].TexChangeFlags, ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetLineTextureParts( ULONG ulLine, ULONG ulParts, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ulLine >= (ULONG)numlines )
		return;

	ServerCommands::SetLineTexture command;
	command.SetLine( &lines[ulLine] );

	// [rc4l] Bit side * 3 + position, TEXCHANGE_*'s order, for each texture sent.
	for ( int side = 0; side < 2; side++ )
	{
		if ( lines[ulLine].sidedef[side] == NULL )
			continue;

		for ( int position = side_t::top; position <= side_t::bottom; position++ )
		{
			if (( ulParts & ( 1 << ( side * 3 + position ))) == 0 )
				continue;

			const FTextureID texture = lines[ulLine].sidedef[side]->GetTexture( position );
			command.SetTextureName( texture.isValid() ? TexMan[texture]->Name : "-" );
			command.SetSide( side );
			command.SetPosition( position );
			command.sendCommandToClients( ulPlayerExtra, flags );
		}
	}
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetLineTextureByID( ULONG ulLineID, ULONG ulSide, ULONG ulPosition, const char *pszTexName, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ulSide > 1 )
		SERVER_PrintWarning( "SERVERCOMMANDS_SetLineTextureByID: invalid side: %lu!\n", ulSide );

	ServerCommands::SetLineTextureByID command;
	command.SetLineID( ulLineID );
	command.SetTextureName( pszTexName );
	command.SetSide( !!ulSide );
	command.SetPosition( ulPosition );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetLineTextureOffset( ULONG ulLine, ULONG ulSide, ULONG ulPosition, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if (( ulLine >= (ULONG)numlines ) || ( lines[ulLine].sidedef[ulSide] == NULL ))
		return;

	if ( ulSide > 1 )
		SERVER_PrintWarning( "SERVERCOMMANDS_SetLineTextureOffset: invalid side: %lu!\n", ulSide );

	ServerCommands::SetLineTextureOffset command;
	command.SetLine( &lines[ulLine] );
	command.SetXOffset( lines[ulLine].sidedef[!!ulSide]->textures[ulPosition].xoffset );
	command.SetYOffset( lines[ulLine].sidedef[!!ulSide]->textures[ulPosition].yoffset );
	command.SetSide( !!ulSide );
	command.SetPosition( ulPosition );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetLineTextureOffsetByID( ULONG ulLineID, fixed_t XOffset, fixed_t YOffset, ULONG ulSide, ULONG ulFlags, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ulSide > 1 )
		SERVER_PrintWarning( "SERVERCOMMANDS_SetLineTextureOffsetByID: invalid side: %lu!\n", ulSide );

	ServerCommands::SetLineTextureOffsetByID command;
	command.SetLineID( ulLineID );
	command.SetXOffset( XOffset );
	command.SetYOffset( YOffset );
	command.SetSide( !!ulSide );
	command.SetFlags( ulFlags );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetLineTextureScale( ULONG ulLine, ULONG ulSide, ULONG ulPosition, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if (( ulLine >= (ULONG)numlines ) || ( lines[ulLine].sidedef[ulSide] == NULL ))
		return;

	if ( ulSide > 1 )
		SERVER_PrintWarning( "SERVERCOMMANDS_SetLineTextureScale: invalid side: %lu!\n", ulSide );

	ServerCommands::SetLineTextureScale command;
	command.SetLine( &lines[ulLine] );
	command.SetXScale( lines[ulLine].sidedef[!!ulSide]->textures[ulPosition].xscale );
	command.SetYScale( lines[ulLine].sidedef[!!ulSide]->textures[ulPosition].yscale );
	command.SetSide( !!ulSide );
	command.SetPosition( ulPosition );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetLineTextureScaleByID( ULONG ulLineID, fixed_t XScale, fixed_t YScale, ULONG ulSide, ULONG ulFlags, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ulSide > 1 )
		SERVER_PrintWarning( "SERVERCOMMANDS_SetLineTextureScaleByID: invalid side: %lu!\n", ulSide );

	ServerCommands::SetLineTextureScaleByID command;
	command.SetLineID( ulLineID );
	command.SetXScale( XScale );
	command.SetYScale( YScale );
	command.SetSide( !!ulSide );
	command.SetFlags( ulFlags );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetSomeLineFlags( ULONG ulLine, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ulLine >= (ULONG)numlines )
		return;

	ServerCommands::SetSomeLineFlags command;
	command.SetLine( &lines[ulLine] );
	command.SetBlockFlags( lines[ulLine].flags & zx::netprotocol::kClientLineFlags );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//*****************************************************************************
//
void SERVERCOMMANDS_ACSScriptExecute( int ScriptNum, AActor *pActivator, LONG lLineIdx, int levelnum, bool bBackSide, const int *args, int argcount, bool bAlways, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ACS_ExistsScript( ScriptNum ) == false )
		return;

	if (( argcount < 3 ) || ( argcount > 4 ))
	{
		SERVER_PrintWarning( "SERVERCOMMANDS_ACSScriptExecute: invalid argcount: %d!\n", argcount );
		return;
	}

	int netid = NETWORK_ACSScriptToNetID( ScriptNum );

	if ( netid == NO_SCRIPT_NETID )
	{
		// [TP] This shouldn't happen
		if ( sv_showwarnings )
		{
			Printf( "SERVERCOMMANDS_ACSScriptExecute: Failed to find a netid for script %s!\n",
				FName( ENamedName( -ScriptNum )).GetChars() );
		}
		return;
	}

	int arg3 = ( argcount == 4 ) ? args[3] : 0;

	ServerCommands::ACSScriptExecute command;
	command.SetNetid( netid );
	command.SetActivator( pActivator );
	command.SetLineid( lLineIdx );
	command.SetLevelnum( levelnum );
	command.SetArg0( args[0] );
	command.SetArg1( args[1] );
	command.SetArg2( args[2] );
	command.SetArg3( arg3 );
	command.SetAlways( bAlways );
	command.SetBackSide( bBackSide );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_ACSSendString( int ScriptNum, AActor *pActivator, const char *pszString, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	int netid = NETWORK_ACSScriptToNetID( ScriptNum );

	if ( netid == NO_SCRIPT_NETID )
	{
		// [AK] This shouldn't happen.
		if ( sv_showwarnings )
		{
			Printf( "SERVERCOMMANDS_ACSSendString: Failed to find a netid for script %s!\n",
				FName( ENamedName( -ScriptNum )).GetChars() );
		}
		return;
	}

	ServerCommands::ACSSendString command;
	command.SetNetid( netid );
	command.SetActivator( pActivator );
	command.SetString( pszString );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//*****************************************************************************
//
void SERVERCOMMANDS_SetSideFlags( ULONG ulSide, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ulSide >= (ULONG)numsides )
		return;

	ServerCommands::SetSideFlags command;
	command.SetSide( &sides[ulSide] );
	command.SetFlags( sides[ulSide].Flags );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//*****************************************************************************
//
void SERVERCOMMANDS_Sound( LONG lChannel, const char *pszSound, float fVolume, float fAttenuation, ULONG ulPlayerExtra, ServerCommandFlags flags, int pitch, float startTime )
{
	ServerCommands::Sound command;
	command.SetChannel( lChannel );
	command.SetSound( pszSound );
	command.SetVolume( ComputeSoundVolumeToWire( fVolume ) );
	command.SetAttenuation( NETWORK_AttenuationFloatToInt ( fAttenuation ) );
	command.SetPitch( pitch );	// [rc4l] -1 = default
	command.SetStartTime( startTime );	// [Doruk-Aksoy] uzdoom@b7e1a35e6f: a local sound started partway in
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SoundActor( AActor *pActor, LONG lChannel, const char *pszSound, float fVolume, float fAttenuation, ULONG ulPlayerExtra, ServerCommandFlags flags, bool bRespectActorPlayingSomething, int pitch )
{
	if ( pActor == NULL )
		return;

	// [BB] If the actor doesn't have a NetID, we have to instruct the clients differently how to play the sound.
	if ( pActor->NetID == 0 )
	{
		// [Kaori-Chani] features/net-snapshot: a routed cosmetic's own action sound is its client
		// copy's to play, so sending it as a point would play it twice.
		if ( zx::netsnapshot::CosmeticMutesSound( pActor ))
			return;
		SERVERCOMMANDS_SoundPoint((LONG)( pActor->x),(LONG)( pActor->y),(LONG)( pActor->z), lChannel, pszSound, fVolume, fAttenuation, ulPlayerExtra, flags, pitch );
		return;
	}

	zx::netreplication::StateSoundScope::Told( pActor, lChannel, pszSound );
	ServerCommands::SoundActor normalCommand;
	ServerCommands::SoundActorIfNotPlaying commandIfNotPlaying;
	ServerCommands::SoundActor &command = bRespectActorPlayingSomething ? commandIfNotPlaying : normalCommand;
	command.SetActor( pActor );
	command.SetChannel( lChannel );
	command.SetSound( pszSound );
	command.SetVolume( ComputeSoundVolumeToWire( fVolume ) );
	command.SetAttenuation( NETWORK_AttenuationFloatToInt ( fAttenuation ));
	command.SetPitch( pitch );	// [rc4l] -1 = default (client computes its own); >=0 = explicit
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SoundSector( sector_t *sector, int channel, const char *sound, float volume, float attenuation, ULONG ulPlayerExtra, ServerCommandFlags flags, int pitch )
{
	if ( sector == NULL )
		return;

	ServerCommands::SoundSector command;
	command.SetSector( sector );
	command.SetChannel( channel );
	command.SetSound( sound );
	command.SetVolume( ComputeSoundVolumeToWire( volume ) );
	command.SetAttenuation( NETWORK_AttenuationFloatToInt ( attenuation ));
	command.SetPitch( pitch );	// [rc4l] -1 = default
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SoundPoint( LONG lX, LONG lY, LONG lZ, LONG lChannel, const char *pszSound, float fVolume, float fAttenuation, ULONG ulPlayerExtra, ServerCommandFlags flags, int pitch )
{
	ServerCommands::SoundPoint command;
	command.SetX( lX );
	command.SetY( lY );
	command.SetZ( lZ );
	command.SetChannel( lChannel );
	command.SetSound( pszSound );
	command.SetVolume( ComputeSoundVolumeToWire( fVolume ) );
	command.SetAttenuation( NETWORK_AttenuationFloatToInt ( fAttenuation ) );
	command.SetPitch( pitch );	// [rc4l] -1 = default
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_AnnouncerSound( const char *pszSound, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	ServerCommands::AnnouncerSound command;
	command.SetSound( pszSound );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_StopSound( AActor *pActor, LONG lChannel, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [AK] The actor must have a NetID so we can tell clients to stop the sound on their channel.
	if ( EnsureActorHasNetID( pActor ) == false )
		return;

	// [Doruk-Aksoy] A negative channel stops every channel (UZDoom's StopSound), which the byte on the wire cannot say, so each goes out.
	if ( lChannel < 0 )
	{
		for ( LONG lSlot = 0; lSlot < 8; lSlot++ )
			SERVERCOMMANDS_StopSound( pActor, lSlot, ulPlayerExtra, flags );
		return;
	}

	ServerCommands::StopSound command;
	command.SetActor( pActor );
	command.SetChannel( lChannel & 0xFF );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
// [SB]
void SERVERCOMMANDS_StopOriginlessSound( LONG lChannel, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	ServerCommands::StopOriginlessSound command;
	command.SetChannel( lChannel & 0xFF );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//*****************************************************************************
//
void SERVERCOMMANDS_StartSectorSequence( sector_t *pSector, const int Channel, const char *pszSequence, const int Modenum, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( pSector == NULL )
		return;

	ServerCommands::StartSectorSequence command;
	command.SetSector( pSector );
	command.SetChannel( Channel );
	command.SetSequence( pszSequence );
	command.SetModeNum( Modenum );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_StopSectorSequence( sector_t *pSector, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( pSector == NULL )
		return;

	ServerCommands::StopSectorSequence command;
	command.SetSector( pSector );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//*****************************************************************************
//
void SERVERCOMMANDS_CallVote( ULONG ulPlayer, FString Command, FString Parameters, FString Reason, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayer( ulPlayer ) == false )
		return;

	NetCommand command ( SVC_CALLVOTE );
	command.addByte ( ulPlayer );
	command.addString ( Command.GetChars() );
	command.addString ( Parameters.GetChars() );
	command.addString ( Reason.GetChars() );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_PlayerVote( ULONG ulPlayer, bool bVoteYes, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayer( ulPlayer ) == false )
		return;

	NetCommand command ( SVC_PLAYERVOTE );
	command.addByte ( ulPlayer );
	command.addByte ( bVoteYes );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_VoteEnded( bool bVotePassed, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	NetCommand command ( SVC_VOTEENDED );
	command.addByte ( bVotePassed );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_ClearVote( ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	NetCommand command( SVC2_CLEARVOTE );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//*****************************************************************************
//
void SERVERCOMMANDS_MapLoad( ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	ServerCommands::MapLoad command;
	command.SetMapName( level.MapName.GetChars() );
	command.SetCurrentPosition( MAPROTATION_GetCurrentPosition() );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_MapNew( const char *pszMapName, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	ServerCommands::MapNew command;
	command.SetMapName( pszMapName );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_MapExit( const int position, const char *nextMap, const int changeFlags, unsigned int playerExtra, ServerCommandFlags flags )
{
	if ( nextMap == nullptr )
		return;

	ServerCommands::MapExit command;
	command.SetPosition( position );
	command.SetNextMap( nextMap );
	command.SetChangeFlags( changeFlags );
	command.sendCommandToClients( playerExtra, flags );

	// [BB] The clients who are authenticated, but still didn't finish loading
	// the map are not covered by the code above and need special treatment.
	for ( ULONG ulIdx = 0; ulIdx < MAXPLAYERS; ulIdx++ )
	{
		if ( SERVER_GetClient( ulIdx )->State == CLS_AUTHENTICATED )
			SERVER_GetClient( ulIdx )->State = CLS_AUTHENTICATED_BUT_OUTDATED_MAP;
	}
}

//*****************************************************************************
//
void SERVERCOMMANDS_MapAuthenticate( const char *pszMapName, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	ServerCommands::MapAuthenticate command;
	command.SetMapName( pszMapName );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SecretFound( AActor *actor, BYTE secretFlags, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	ServerCommands::SecretFound command;
	command.SetActor( actor );
	command.SetSecretFlags( (BYTE)secretFlags );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SecretMarkSectorFound( sector_t *sector, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	ServerCommands::SecretMarkSectorFound command;
	command.SetSector( sector );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetMapTime( ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	ServerCommands::SetMapTime command;
	command.SetTime( level.time );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetMapNumKilledMonsters( ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	ServerCommands::SetMapNumKilledMonsters command;
	command.SetKilledMonsters( level.killed_monsters );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetMapNumFoundItems( ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	ServerCommands::SetMapNumFoundItems command;
	command.SetFoundItems( level.found_items );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetMapNumFoundSecrets( ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	ServerCommands::SetMapNumFoundSecrets command;
	command.SetFoundSecrets( level.found_secrets );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetMapNumTotalMonsters( ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	ServerCommands::SetMapNumTotalMonsters command;
	command.SetTotalMonsters( level.total_monsters );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetMapNumTotalItems( ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	ServerCommands::SetMapNumTotalItems command;
	command.SetTotalItems( level.total_items );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetMapNumTotalSecrets( ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	ServerCommands::SetMapNumTotalSecrets command;
	command.SetTotalSecrets( level.total_secrets );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetMapMusic( const char *pszMusic, int track, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	ServerCommands::SetMapMusic command;
	command.SetMusic( pszMusic );
	command.SetOrder( track );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetMapSky( ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [rc4l] The sky goes on the wire BY NAME, but the level only holds resolved texture ids since
	// uzdoom@65e8563cf -- so materialise the name here, at the one place that needs it, rather than
	// keeping a second copy of the sky in FLevelLocals.
	//
	// The name is sent WHOLE. It used to be cut to eight characters, which was never a chosen rule:
	// FTexture::Name was char[9] and the name arrived pre-bounded. uzdoom@59885b856 made that field
	// an FString, and the static_assert that used to sit here -- sizeof(FTexture::Name) == 9 --
	// broke the build so the change could not pass unnoticed. See features/skywire for why sending
	// the full name is the right answer rather than re-imposing the old limit by hand.
	const FTexture *pSky1 = TexMan[level.skytexture1];
	const FTexture *pSky2 = TexMan[level.skytexture2];

	ServerCommands::SetMapSky command;
	command.SetSky1( zx::SkyNameForWire( pSky1 ? pSky1->Name.GetChars() : nullptr ) );
	command.SetSky2( zx::SkyNameForWire( pSky2 ? pSky2->Name.GetChars() : nullptr ) );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetMapSkyScrollSpeed( bool isSky1, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	ServerCommands::SetMapSkyScrollSpeed command;
	command.SetIsSky1( isSky1 );
	command.SetValue( isSky1 ? level.skyspeed1 : level.skyspeed2 );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//*****************************************************************************
//
void SERVERCOMMANDS_GiveInventory( ULONG ulPlayer, AInventory *pInventory, ULONG ulPlayerExtra, ServerCommandFlags flags, bool bExtraValue )
{
	if ( PLAYER_IsValidPlayer( ulPlayer ) == false )
		return;

	if ( pInventory == NULL )
		return;

	if ( pInventory->NetworkFlags & NETFL_SERVERSIDEONLY )
		return;

	// [RK] Determine which command we're going to prepare based on bExtraValue.
	std::unique_ptr<NetCommand> pCommand ( bExtraValue ? new NetCommand ( SVC2_GIVEINVENTORYEXTRA ) : new NetCommand ( SVC_GIVEINVENTORY ));

	pCommand->addByte ( ulPlayer );
	pCommand->addShort (  pInventory->GetClass()->getActorNetworkIndex() );
	pCommand->addLong ( pInventory->Amount );

	if ( bExtraValue )
		pCommand->addLong(pInventory->MaxAmount);

	pCommand->sendCommandToClients ( ulPlayerExtra, flags );

	// [BB] Clients don't know that a BackpackItem may be depleted. In this case we have to resync the ammo count.
	if ( pInventory->IsKindOf (RUNTIME_CLASS(ABackpackItem)) && static_cast<ABackpackItem*> ( pInventory )->bDepleted )
		SERVERCOMMANDS_SyncPlayerAmmoAmount( ulPlayer, ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_GiveInventoryNotOverwritingAmount( AActor *pReceiver, AInventory *pItem )
{
	if( (pItem == NULL) || (pReceiver == NULL) || (pReceiver->player == NULL) )
		return;
	
	// [BB] Since SERVERCOMMANDS_GiveInventory overwrites the item amount
	// of the client with pItem->Amount, we have have to set this to the
	// correct amount the player has.
	AInventory *pInventory = NULL;
	if( pReceiver->player && pReceiver->player->mo )
		pInventory = pReceiver->player->mo->FindInventory( pItem->GetClass() );
	if ( pInventory != NULL )
		pItem->Amount = pInventory->Amount;

	SERVERCOMMANDS_GiveInventory( ULONG( pReceiver->player - players ), pItem );
	// [BB] The armor display amount has to be updated separately.
	if( pItem->GetClass()->IsDescendantOf (RUNTIME_CLASS(AArmor)))
		SERVERCOMMANDS_SetPlayerArmor( ULONG( pReceiver->player - players ));
}
//*****************************************************************************
//
void SERVERCOMMANDS_TakeInventory( ULONG ulPlayer, const PClass *inventoryClass, ULONG ulAmount, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayer( ulPlayer ) == false )
		return;

	if ( inventoryClass == NULL || ( GetDefaultByType ( inventoryClass )->NetworkFlags & NETFL_SERVERSIDEONLY ) )
		return;

	NetCommand command ( SVC_TAKEINVENTORY );
	command.addByte ( ulPlayer );
	command.addShort ( inventoryClass->getActorNetworkIndex() );
	command.addLong ( ulAmount );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_GivePowerup( ULONG ulPlayer, APowerup *pPowerup, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayer( ulPlayer ) == false )
		return;

	if ( pPowerup == NULL )
		return;

	NetCommand command ( SVC_GIVEPOWERUP );
	command.addByte( ulPlayer );
	command.addShort( pPowerup->GetClass( )->getActorNetworkIndex() );
	// Can we have multiple amounts of a powerup? Probably not, but I'll be safe for now.
	command.addShort( pPowerup->Amount );
	command.addByte( pPowerup->IsActiveRune() );

	if ( pPowerup->IsActiveRune() == false )
		command.addShort( pPowerup->EffectTics );

	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
// [WS]
void SERVERCOMMANDS_SetPowerupBlendColor( ULONG ulPlayer, APowerup *pPowerup, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayer( ulPlayer ) == false )
		return;

	if ( pPowerup == NULL )
		return;

	NetCommand command( SVC2_SETPOWERUPBLENDCOLOR );
	command.addByte( ulPlayer );
	command.addShort( pPowerup->GetClass( )->getActorNetworkIndex() );
	command.addLong( pPowerup->BlendColor );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
// [Dusk]
void SERVERCOMMANDS_GiveWeaponHolder( ULONG ulPlayer, AWeaponHolder *pHolder, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayer( ulPlayer ) == false )
		return;

	if ( pHolder == NULL )
		return;

	if ( pHolder->NetworkFlags & NETFL_SERVERSIDEONLY )
		return;

	ServerCommands::GiveWeaponHolder command;
	command.SetPlayer( &players[ulPlayer] );
	command.SetPieceMask( pHolder->PieceMask );
	command.SetPieceWeapon( pHolder->PieceWeapon );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_DoInventoryPickup( ULONG ulPlayer, const char *pszClassName, const char *pszPickupMessage, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayer( ulPlayer ) == false )
		return;

	NetCommand command ( SVC_DOINVENTORYPICKUP );
	command.addByte ( ulPlayer );
	command.addString ( pszClassName );
	command.addString ( pszPickupMessage );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_DestroyAllInventory( ULONG ulPlayer, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	NetCommand command ( SVC_DESTROYALLINVENTORY );
	command.addByte ( ulPlayer );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetInventoryIcon( ULONG ulPlayer, AInventory *pInventory, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( ( pInventory == NULL ) || ( pInventory->Icon.isValid() == false ) )
		return;

	FString iconTexName = TexMan( pInventory->Icon )->Name;

	NetCommand command ( SVC2_SETINVENTORYICON );
	command.addByte ( ulPlayer );
	command.addShort ( pInventory->GetClass()->getActorNetworkIndex() );
	command.addString ( iconTexName.GetChars() );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
// [Dusk]
void SERVERCOMMANDS_SetHexenArmorSlots( ULONG ulPlayer, AHexenArmor *hexenArmor, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayer( ulPlayer ) == false )
		return;

	if ( hexenArmor == NULL )
		return;

	ServerCommands::SetHexenArmorSlots command;
	command.SetPlayer( &players[ulPlayer] );
	command.SetSlot0( (int)(hexenArmor->Slots[0]) );
	command.SetSlot1( (int)(hexenArmor->Slots[1]) );
	command.SetSlot2( (int)(hexenArmor->Slots[2]) );
	command.SetSlot3( (int)(hexenArmor->Slots[3]) );
	command.SetSlot4( (int)(hexenArmor->Slots[4]) );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
void SERVERCOMMANDS_SyncHexenArmorSlots( ULONG ulPlayer, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayerWithMo( ulPlayer ) == false )
		return;

	AHexenArmor *aHXArmor = static_cast<AHexenArmor *>( players[ulPlayer].mo->FindInventory( RUNTIME_CLASS( AHexenArmor )));
	SERVERCOMMANDS_SetHexenArmorSlots( ulPlayer, aHXArmor, ulPlayerExtra, flags );
}

//*****************************************************************************
// [Dusk]
void SERVERCOMMANDS_SetFastChaseStrafeCount( AActor *mobj, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: not sent for an actor the snapshot carries instead.
	if ( zx::netsnapshot::SuppressesLegacy( mobj, SNAPLEGACY_EXISTENCE ))
		return;

	if ( !EnsureActorHasNetID (mobj) )
		return;

	NetCommand command( SVC2_SETFASTCHASESTRAFECOUNT );
	command.addShort( mobj->NetID );
	command.addByte( mobj->Ext().FastChaseStrafeCount );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
// [Dusk] This function is called to set an actor's health directly on the
// client. I don't expect many things to call it (it was created for the sake
// of syncing hellstaff rain health fields) so it's an extended command for now
// instead of a regular one, despite its genericness.
//
void SERVERCOMMANDS_SetThingHealth( AActor* mobj, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: not sent for an actor the snapshot carries instead.
	if ( zx::netsnapshot::SuppressesLegacy( mobj, SNAPLEGACY_EXISTENCE ))
		return;

	if ( !EnsureActorHasNetID (mobj) )
		return;

	NetCommand command( SVC2_SETTHINGHEALTH );
	command.addShort( mobj->NetID );
	// [rc4l] A long, since a joiner gets every hurt or dead actor's health now: a byte wrapped a corpse's -5 to 251 and cut a cyberdemon's 4000.
	command.addLong( mobj->health );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetThingScale( AActor* mobj, unsigned int scaleFlags, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: not sent for an actor the snapshot carries instead.
	if ( zx::netsnapshot::SuppressesLegacy( mobj, SNAPLEGACY_EXISTENCE ))
		return;

	if ( !EnsureActorHasNetID (mobj) )
		return;

	if ( scaleFlags == 0 )
		return;

	NetCommand command( SVC2_SETTHINGSCALE );
	command.addShort( mobj->NetID );
	command.addByte( scaleFlags );
	if ( scaleFlags & ACTORSCALE_X )
		command.addLong( (SDWORD)(mobj->scaleX) );
	if ( scaleFlags & ACTORSCALE_Y )
		command.addLong( (SDWORD)(mobj->scaleY) );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
// [rc4l] Sprite orientation -- roll now, SpriteAngle/SpriteRotation later through the same flag
// byte. Deliberately its own command rather than a CM_ bit on MoveThing: those flags are a full 16
// bits, so a 17th would cost two bytes on every position update in the game to carry something a
// script sets occasionally. AproxAngle (2 bytes) rather than a full Angle (4) because this is a
// billboard tilt -- 16 bits of arc is far finer than the eye can resolve on a sprite.
void SERVERCOMMANDS_SetThingSpriteOrientation( AActor *mobj, unsigned int orientFlags, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: not sent for an actor the snapshot carries instead.
	if ( zx::netsnapshot::SuppressesLegacy( mobj, SNAPLEGACY_EXISTENCE ))
		return;

	if ( !EnsureActorHasNetID( mobj ) )
		return;

	if ( orientFlags == 0 )
		return;

	ServerCommands::SetThingSpriteOrientation command;
	command.SetActor( mobj );
	command.SetOrientflags( orientFlags );
	// [Kaori-Chani] Every field whatever the flags, as the generated check wants all of them and warns
	// on each send otherwise, while the build still writes only the flagged ones.
	command.SetRoll( mobj->roll );
	command.SetOffsetx( mobj->Ext().SpriteOffsetX );
	command.SetOffsety( mobj->Ext().SpriteOffsetY );
	command.SetSpriteangle( mobj->Ext().SpriteAngle );
	command.SetSpriterotation( mobj->Ext().SpriteRotation );
	command.SetVisiblestartangle( mobj->Ext().VisibleStartAngle );
	command.SetVisibleendangle( mobj->Ext().VisibleEndAngle );
	command.SetVisiblestartpitch( mobj->Ext().VisibleStartPitch );
	command.SetVisibleendpitch( mobj->Ext().VisibleEndPitch );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
// [RK]
void SERVERCOMMANDS_SetThingFloorClip( AActor* mobj, unsigned int playerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: not sent for an actor the snapshot carries instead.
	if ( zx::netsnapshot::SuppressesLegacy( mobj, SNAPLEGACY_EXISTENCE ))
		return;

	if ( !EnsureActorHasNetID (mobj) )
		return;

	ServerCommands::SetThingFloorClip command;
	command.SetActor( mobj );
	command.SetFloorclip( mobj->floorclip );
	command.sendCommandToClients( playerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_UpdateThingScaleNotAtDefault( AActor* pActor, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [BB] Sanity check.
	if ( pActor == NULL )
		return;

	unsigned int scaleFlags = 0;
	if ( pActor->scaleX != pActor->GetDefault()->scaleX )
		scaleFlags |= ACTORSCALE_X;
	if ( pActor->scaleY != pActor->GetDefault()->scaleY )
		scaleFlags |= ACTORSCALE_Y;

	if ( scaleFlags != 0 )
		SERVERCOMMANDS_SetThingScale( pActor, scaleFlags, ulPlayerExtra, flags  );
}

//*****************************************************************************
//
// [ZandroX] Tells clients about a runtime radius/height change.
//
void SERVERCOMMANDS_SetThingSize( AActor* pActor, unsigned int sizeFlags, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [MGOOOOOO] The attack box's bits go out only while the hitbox overlay's debug feed is on, since the server alone decides hits.
	if ( !zx::hitboxviz::ServerDebugActive( ))
		sizeFlags &= ~( ACTORSIZE_HITRADIUS | ACTORSIZE_HITHEIGHT | ACTORSIZE_HITSIDES );

	// [MGOOOOOO] Nothing left to send gives the actor no net id.
	if ( sizeFlags == 0 )
		return;

	// [Kaori-Chani] features/net-snapshot: not sent for an actor the snapshot carries instead.
	if ( zx::netsnapshot::SuppressesLegacy( pActor, SNAPLEGACY_EXISTENCE ))
		return;

	if ( !EnsureActorHasNetID( pActor ) )
		return;

	// [ZandroX] For a player pawn the live height is re-derived from the base
	// standing height (FullHeight) every tic, so send FullHeight instead - that
	// is what the client's crouch recompute needs.
	fixed_t heightToSend = pActor->height;
	if ( pActor->player != NULL && pActor->player->mo == pActor )
		heightToSend = static_cast<APlayerPawn *>( pActor )->FullHeight;

	NetCommand command( SVC2_SETTHINGSIZE );
	command.addShort( pActor->NetID );
	command.addByte( sizeFlags );
	if ( sizeFlags & ACTORSIZE_RADIUS )
		command.addLong( (SDWORD)( pActor->radius ) );
	if ( sizeFlags & ACTORSIZE_HEIGHT )
		command.addLong( (SDWORD)( heightToSend ) );
	// [MGOOOOOO] Attack extent, debug-only (see network.h ActorSizeFlag). Sent raw: unlike height,
	// it is not re-derived per tic on the client, and GetAttackHeight applies the crouch scaling
	// there from the physical height it already has.
	if ( sizeFlags & ACTORSIZE_HITRADIUS )
		command.addLong( (SDWORD)( pActor->projectilepassradius ) );
	if ( sizeFlags & ACTORSIZE_HITHEIGHT )
		command.addLong( (SDWORD)( pActor->projectilepassheight ) );
	// [MGOOOOOO] features/hitshape: debug-only, as the extent is.
	if ( sizeFlags & ACTORSIZE_HITSIDES )
		command.addByte( pActor->GetAttackSides( ));
	command.sendCommandToClients( ulPlayerExtra, flags );
	if ( ulPlayerExtra == MAXPLAYERS )
		zx::netreplication::StateChangeScope::SizeTold( pActor, sizeFlags );
}

//*****************************************************************************
//
// [ZandroX] Debug: tells clients the damage region of an explosion so the hitbox overlay can draw
// it. The server is the only machine that runs P_RadiusAttack (A_Explode returns early in client
// mode), so without this a client could only guess at where and how big a blast was.
//
void SERVERCOMMANDS_DebugExplosion( fixed_t x, fixed_t y, fixed_t z, int distance, int fulldamagedistance, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	ServerCommands::DebugExplosion command;
	command.SetX( x );
	command.SetY( y );
	command.SetZ( z );
	command.SetDistance( distance );
	command.SetFulldamagedistance( fulldamagedistance );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
// [ZandroX] Sends the current size to a (joining) client if it differs from the
// class default, so late joiners see runtime-resized actors correctly.
//
void SERVERCOMMANDS_UpdateThingSizeNotAtDefault( AActor* pActor, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [ZandroX] Sanity check.
	if ( pActor == NULL )
		return;

	// [ZandroX] Compare against the class defaults. For a player compare the base
	// standing height (FullHeight) so a merely-crouching player isn't flagged.
	fixed_t baseHeight = pActor->height;
	if ( pActor->player != NULL && pActor->player->mo == pActor )
		baseHeight = static_cast<APlayerPawn *>( pActor )->FullHeight;

	unsigned int sizeFlags = 0;
	if ( pActor->radius != pActor->GetDefault()->radius )
		sizeFlags |= ACTORSIZE_RADIUS;
	if ( baseHeight != pActor->GetDefault()->height )
		sizeFlags |= ACTORSIZE_HEIGHT;

	// [MGOOOOOO] Debug-only: carry the attack extent too, so a client connecting *after* a
	// SetHitSize still draws the right attack box instead of the class default.

	// [MGOOOOOO] SERVERCOMMANDS_SetThingSize drops these bits while the debug feed is off.
	if ( pActor->projectilepassradius != pActor->GetDefault()->projectilepassradius )
		sizeFlags |= ACTORSIZE_HITRADIUS;
	if ( pActor->projectilepassheight != pActor->GetDefault()->projectilepassheight )
		sizeFlags |= ACTORSIZE_HITHEIGHT;
	if ( pActor->GetAttackSides( ) != pActor->GetDefault()->GetAttackSides( ))
		sizeFlags |= ACTORSIZE_HITSIDES;

	if ( sizeFlags != 0 )
		SERVERCOMMANDS_SetThingSize( pActor, sizeFlags, ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_FlashStealthMonster( AActor* pActor, SBYTE direction, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: not sent for an actor the snapshot carries instead.
	if( zx::netsnapshot::SuppressesLegacy( pActor, SNAPLEGACY_EXISTENCE ))
		return;

	if ( EnsureActorHasNetID( pActor ) == false )
		return;

	NetCommand command ( SVC2_FLASHSTEALTHMONSTER );
	command.addShort( pActor->NetID );
	command.addByte( direction );
	command.sendCommandToClients();
}

//*****************************************************************************
//
void SERVERCOMMANDS_StopAllSoundsOnThing( AActor *pActor, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( EnsureActorHasNetID( pActor ) == false )
		return;

	NetCommand command ( SVC2_STOPALLSOUNDSONTHING );
	command.addShort( pActor->NetID );
	command.sendCommandToClients();
}

//*****************************************************************************
//
void SERVERCOMMANDS_FullUpdateCompleted( ULONG ulClient )
{
	ServerCommands::FullUpdateCompleted().sendCommandToClients( ulClient, SVCF_ONLYTHISCLIENT );
}

//*****************************************************************************
//
void SERVERCOMMANDS_ResetMap( ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	NetCommand command( SVC2_RESETMAP );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetIgnoreWeaponSelect( ULONG ulClient, const bool bIgnoreWeaponSelect )
{
	NetCommand command ( SVC2_SETIGNOREWEAPONSELECT );
	command.addByte ( bIgnoreWeaponSelect );
	command.sendCommandToOneClient( ulClient );
}

//*****************************************************************************
//
void SERVERCOMMANDS_ClearConsoleplayerWeapon( ULONG ulClient )
{
	NetCommand command ( SVC2_CLEARCONSOLEPLAYERWEAPON );
	command.sendCommandToOneClient( ulClient );
}

//*****************************************************************************
//
void SERVERCOMMANDS_Lightning( ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	NetCommand command ( SVC2_LIGHTNING );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_CancelFade( const ULONG ulPlayer, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	NetCommand command ( SVC2_CANCELFADE );
	command.addByte ( ulPlayer );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_PlayBounceSound( const AActor *pActor, const bool bOnfloor, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: the bounce's own sound already goes as a sound event.
	if ( zx::netsnapshot::SoundEventsCarry( pActor ))
		return;

	if ( !EnsureActorHasNetID (pActor) )
		return;

	NetCommand command ( SVC2_PLAYBOUNCESOUND );
	command.addShort ( pActor->NetID );
	command.addByte ( bOnfloor );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//*****************************************************************************
//
void SERVERCOMMANDS_DoDoor( sector_t *pSector, DDoor::EVlDoor type, LONG lSpeed, LONG lDirection, LONG lLightTag, LONG lID, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: the records carry this class under the gate.
	if ( zx::netsnapshot::MoverServerStops( SNAPMV_DOOR ))
		return;

	LONG	lSectorID;

	lSectorID = LONG( pSector - sectors );
	if (( lSectorID < 0 ) || ( lSectorID >= numsectors ))
		return;

	// Since we still want to send direction as a byte, but -1 can't be represented in byte
	// form, adjust the value into something that can be represented.
	lDirection = SERVER_AdjustDoorDirection( lDirection );
	if ( lDirection == INT_MIN )
		return;

	NetCommand command ( SVC_DODOOR );
	command.addLong ( lSectorID );
	command.addByte ( (BYTE)type );
	command.addLong ( lSpeed );
	command.addByte ( lDirection );
	command.addShort ( lLightTag );
	command.addShort ( lID );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_DestroyDoor( LONG lID, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: the records carry this class under the gate.
	if ( zx::netsnapshot::MoverServerStops( SNAPMV_DOOR ))
		return;

	NetCommand command ( SVC_DESTROYDOOR );
	command.addShort ( lID );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_ChangeDoorDirection( LONG lID, LONG lDirection, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: the records carry this class under the gate.
	if ( zx::netsnapshot::MoverServerStops( SNAPMV_DOOR ))
		return;

	// Since we still want to send direction as a byte, but -1 can't be represented in byte
	// form, adjust the value into something that can be represented.
	lDirection = SERVER_AdjustDoorDirection( lDirection );
	if ( lDirection == INT_MIN )
		return;

	NetCommand command ( SVC_CHANGEDOORDIRECTION );
	command.addShort ( lID );
	command.addByte ( lDirection );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
// [Kaori-Chani] features/net-snapshot: keyed on the sector, a gated client having no
// door of its own until a record reaches it.
void SERVERCOMMANDS_DoorSound( sector_t *pSector, int choice, bool bCheckSequence, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	NetCommand command ( SVC2_DOORSOUND );
	command.addLong ( pSector - sectors );
	command.addByte (( choice & 3 ) | ( bCheckSequence ? 4 : 0 ));
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
// [Kaori-Chani] features/net-snapshot: keyed on the sector, for the classes whose own sound
// command is keyed on the mover a gated client does not have yet.
void SERVERCOMMANDS_MoverSound( sector_t *pSector, int packed, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	LONG lSectorID = LONG( pSector - sectors );
	if (( lSectorID < 0 ) || ( lSectorID >= numsectors ))
		return;

	NetCommand command ( SVC2_MOVERSOUND );
	command.addLong ( lSectorID );
	command.addByte ( packed );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
// [Kaori-Chani] features/net-snapshot: keyed on the sector, a gated client having no floor of
// its own until a record makes it.
void SERVERCOMMANDS_FloorSound( sector_t *pSector, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	LONG lSectorID = LONG( pSector - sectors );
	if (( lSectorID < 0 ) || ( lSectorID >= numsectors ))
		return;

	NetCommand command ( SVC2_FLOORSOUND );
	command.addLong ( lSectorID );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_DoFloor( DFloor::EFloor Type, sector_t *pSector, LONG lDirection, LONG lSpeed, LONG lFloorDestDist, LONG Crush, bool Hexencrush, LONG lID, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: the records carry this class under the gate.
	if ( zx::netsnapshot::MoverServerStops( SNAPMV_FLOOR ))
		return;

	LONG	lSectorID;

	lSectorID = LONG( pSector - sectors );
	if (( lSectorID < 0 ) || ( lSectorID >= numsectors ))
		return;

	// Since we still want to send direction as a byte, but -1 can't be represented in byte
	// form, adjust the value into something that can be represented.
	lDirection = SERVER_AdjustFloorDirection( lDirection );
	if ( lDirection == INT_MIN )
		return;

	NetCommand command ( SVC_DOFLOOR );
	command.addByte ( (ULONG)Type );
	command.addLong ( lSectorID );
	command.addByte ( lDirection );
	command.addLong ( lSpeed );
	command.addLong ( lFloorDestDist );
	command.addByte ( clamp<LONG>(Crush,-128,127) );
	command.addByte ( Hexencrush );
	command.addShort ( lID );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_DestroyFloor( LONG lID, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: the records carry this class under the gate.
	if ( zx::netsnapshot::MoverServerStops( SNAPMV_FLOOR ))
		return;

	NetCommand command ( SVC_DESTROYFLOOR );
	command.addShort ( lID );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_ChangeFloorDirection( LONG lID, LONG lDirection, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: the records carry this class under the gate.
	if ( zx::netsnapshot::MoverServerStops( SNAPMV_FLOOR ))
		return;

	// Since we still want to send direction as a byte, but -1 can't be represented in byte
	// form, adjust the value into something that can be represented.
	lDirection = SERVER_AdjustFloorDirection( lDirection );
	if ( lDirection == INT_MIN )
		return;

	NetCommand command ( SVC_CHANGEFLOORDIRECTION );
	command.addShort ( lID );
	command.addByte ( lDirection );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_ChangeFloorType( LONG lID, DFloor::EFloor Type, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: the records carry this class under the gate.
	if ( zx::netsnapshot::MoverServerStops( SNAPMV_FLOOR ))
		return;

	NetCommand command ( SVC_CHANGEFLOORTYPE );
	command.addShort ( lID );
	command.addByte ( (ULONG)Type );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_ChangeFloorDestDist( LONG lID, LONG lFloorDestDist, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: the records carry this class under the gate.
	if ( zx::netsnapshot::MoverServerStops( SNAPMV_FLOOR ))
		return;

	NetCommand command ( SVC_CHANGEFLOORDESTDIST );
	command.addShort ( lID );
	command.addLong ( lFloorDestDist );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_StartFloorSound( LONG lID, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	NetCommand command ( SVC_STARTFLOORSOUND );
	command.addShort ( lID );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_BuildStair( DFloor::EFloor Type, sector_t *pSector, int Direction, fixed_t Speed, fixed_t FloorDestDist, int Crush, bool Hexencrush, int ResetCount, int Delay, int PauseTime, int StepTime, int PerStepTime, int ID, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: the records carry this class under the gate.
	if ( zx::netsnapshot::MoverServerStops( SNAPMV_FLOOR ))
		return;

	int		SectorID;

	SectorID = int( pSector - sectors );
	if (( SectorID < 0 ) || ( SectorID >= numsectors ))
		return;

	NetCommand command ( SVC2_BUILDSTAIR );
	command.addByte ( (int)Type );
	command.addLong ( SectorID );
	command.addByte ( clamp(Direction,-128,127) );
	command.addLong ( (SDWORD)(Speed) );
	command.addLong ( (SDWORD)(FloorDestDist) );
	command.addByte ( clamp(Crush,-128,127) );
	command.addByte ( Hexencrush );
	command.addLong ( ResetCount );
	command.addLong ( Delay );
	command.addLong ( PauseTime );
	command.addLong ( StepTime );
	command.addLong ( PerStepTime );
	command.addShort ( ID );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//*****************************************************************************
//
void SERVERCOMMANDS_DoCeiling( DCeiling::ECeiling Type, sector_t *pSector, LONG lDirection, LONG lBottomHeight, LONG lTopHeight, LONG lSpeed, LONG lCrush, bool Hexencrush, LONG lSilent, LONG lID, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: the records carry this class under the gate.
	if ( zx::netsnapshot::MoverServerStops( SNAPMV_CEILING ))
		return;

	LONG	lSectorID;

	lSectorID = LONG( pSector - sectors );
	if (( lSectorID < 0 ) || ( lSectorID >= numsectors ))
		return;

	// Since we still want to send direction as a byte, but -1 can't be represented in byte
	// form, adjust the value into something that can be represented.
	lDirection = SERVER_AdjustCeilingDirection( lDirection );
	if ( lDirection == INT_MIN )
		return;

	NetCommand command ( SVC_DOCEILING );
	command.addByte ( (ULONG)Type );
	command.addLong ( lSectorID );
	command.addByte ( lDirection );
	command.addLong ( lBottomHeight );
	command.addLong ( lTopHeight );
	command.addLong ( lSpeed );
	command.addByte ( clamp<LONG>(lCrush,-128,127) );
	command.addByte ( Hexencrush );
	command.addShort ( lSilent );
	command.addShort ( lID );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_DestroyCeiling( LONG lID, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: the records carry this class under the gate.
	if ( zx::netsnapshot::MoverServerStops( SNAPMV_CEILING ))
		return;

	NetCommand command ( SVC_DESTROYCEILING );
	command.addShort ( lID );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_ChangeCeilingDirection( LONG lID, LONG lDirection, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: the records carry this class under the gate.
	if ( zx::netsnapshot::MoverServerStops( SNAPMV_CEILING ))
		return;

	// Since we still want to send direction as a byte, but -1 can't be represented in byte
	// form, adjust the value into something that can be represented.
	lDirection = SERVER_AdjustCeilingDirection( lDirection );
	if ( lDirection == INT_MIN )
		return;

	NetCommand command ( SVC_CHANGECEILINGDIRECTION );
	command.addShort ( lID );
	command.addByte ( lDirection );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_ChangeCeilingSpeed( LONG lID, LONG lSpeed, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: the records carry this class under the gate.
	if ( zx::netsnapshot::MoverServerStops( SNAPMV_CEILING ))
		return;

	NetCommand command ( SVC_CHANGECEILINGSPEED );
	command.addShort ( lID );
	command.addLong ( lSpeed );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_PlayCeilingSound( LONG lID, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	NetCommand command ( SVC_PLAYCEILINGSOUND );
	command.addShort ( lID );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//*****************************************************************************
//
void SERVERCOMMANDS_DoPlat( DPlat::EPlatType Type, sector_t *pSector, DPlat::EPlatState Status, LONG lHigh, LONG lLow, LONG lSpeed, LONG lID, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: the records carry this class under the gate.
	if ( zx::netsnapshot::MoverServerStops( SNAPMV_PLAT ))
		return;

	LONG	lSectorID;

	lSectorID = LONG( pSector - sectors );
	if (( lSectorID < 0 ) || ( lSectorID >= numsectors ))
		return;

	NetCommand command ( SVC_DOPLAT );
	command.addByte ( (ULONG)Type );
	command.addLong ( lSectorID );
	command.addByte ( (ULONG)Status );
	command.addLong ( lHigh );
	command.addLong ( lLow );
	command.addLong ( lSpeed );
	command.addShort ( lID );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_DestroyPlat( LONG lID, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: the records carry this class under the gate.
	if ( zx::netsnapshot::MoverServerStops( SNAPMV_PLAT ))
		return;

	NetCommand command ( SVC_DESTROYPLAT );
	command.addShort ( lID );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_ChangePlatStatus( LONG lID, DPlat::EPlatState Status, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: the records carry this class under the gate.
	if ( zx::netsnapshot::MoverServerStops( SNAPMV_PLAT ))
		return;

	NetCommand command ( SVC_CHANGEPLATSTATUS );
	command.addShort ( lID );
	command.addByte ( (ULONG)Status );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_PlayPlatSound( LONG lID, LONG lSound, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	NetCommand command ( SVC_PLAYPLATSOUND );
	command.addShort ( lID );
	command.addByte ( lSound );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//*****************************************************************************
//
void SERVERCOMMANDS_DoElevator( DElevator::EElevator Type, sector_t *pSector, LONG lSpeed, LONG lDirection, LONG lFloorDestDist, LONG lCeilingDestDist, LONG lID, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: the records carry this class under the gate.
	if ( zx::netsnapshot::MoverServerStops( SNAPMV_ELEVATOR ))
		return;

	LONG	lSectorID;

	lSectorID = LONG( pSector - sectors );
	if (( lSectorID < 0 ) || ( lSectorID >= numsectors ))
		return;

	// Since we still want to send direction as a byte, but -1 can't be represented in byte
	// form, adjust the value into something that can be represented.
	lDirection = SERVER_AdjustElevatorDirection( lDirection );
	if ( lDirection == INT_MIN )
		return;

	NetCommand command ( SVC_DOELEVATOR );
	command.addByte ( Type );
	command.addLong ( lSectorID );
	command.addLong ( lSpeed );
	command.addByte ( lDirection );
	command.addLong ( lFloorDestDist );
	command.addLong ( lCeilingDestDist );
	command.addShort ( lID );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_DestroyElevator( LONG lID, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: the records carry this class under the gate.
	if ( zx::netsnapshot::MoverServerStops( SNAPMV_ELEVATOR ))
		return;

	NetCommand command ( SVC_DESTROYELEVATOR );
	command.addShort ( lID );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_StartElevatorSound( LONG lID, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	NetCommand command ( SVC_STARTELEVATORSOUND );
	command.addShort ( lID );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//*****************************************************************************
//
void SERVERCOMMANDS_DoPillar( DPillar::EPillar Type, sector_t *pSector, LONG lFloorSpeed, LONG lCeilingSpeed, LONG lFloorTarget, LONG lCeilingTarget, LONG Crush, bool Hexencrush, LONG lID, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: the records carry this class under the gate.
	if ( zx::netsnapshot::MoverServerStops( SNAPMV_PILLAR ))
		return;

	LONG	lSectorID;

	lSectorID = LONG( pSector - sectors );
	if (( lSectorID < 0 ) || ( lSectorID >= numsectors ))
		return;

	NetCommand command ( SVC_DOPILLAR );
	command.addByte ( Type );
	command.addLong ( lSectorID );
	command.addLong ( lFloorSpeed );
	command.addLong ( lCeilingSpeed );
	command.addLong ( lFloorTarget );
	command.addLong ( lCeilingTarget );
	command.addByte ( clamp<LONG>(Crush,-128,127) );
	command.addByte ( Hexencrush );
	command.addShort ( lID );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_DestroyPillar( LONG lID, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: the records carry this class under the gate.
	if ( zx::netsnapshot::MoverServerStops( SNAPMV_PILLAR ))
		return;

	NetCommand command ( SVC_DESTROYPILLAR );
	command.addShort ( lID );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//*****************************************************************************
//
void SERVERCOMMANDS_DoWaggle( bool bCeiling, sector_t *pSector, LONG lOriginalDistance, LONG lAccumulator, LONG lAccelerationDelta, LONG lTargetScale, LONG lScale, LONG lScaleDelta, LONG lTicker, LONG lState, LONG lID, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	LONG	lSectorID;

	lSectorID = LONG( pSector - sectors );
	if (( lSectorID < 0 ) || ( lSectorID >= numsectors ))
		return;

	NetCommand command ( SVC_DOWAGGLE );
	command.addByte ( !!bCeiling );
	command.addLong ( lSectorID );
	command.addLong ( lOriginalDistance );
	command.addLong ( lAccumulator );
	command.addLong ( lAccelerationDelta );
	command.addLong ( lTargetScale );
	command.addLong ( lScale );
	command.addLong ( lScaleDelta );
	command.addLong ( lTicker );
	command.addByte ( lState );
	command.addShort ( lID );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_DestroyWaggle( LONG lID, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	NetCommand command ( SVC_DESTROYWAGGLE );
	command.addShort ( lID );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_UpdateWaggle( LONG lID, LONG lAccumulator, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	NetCommand command( SVC_UPDATEWAGGLE );
	command.setUnreliable( true );
	command.addShort( lID );
	command.addLong( lAccumulator );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//*****************************************************************************
//
void SERVERCOMMANDS_DoRotatePoly( LONG lSpeed, LONG lPolyNum, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: the records carry this class under the gate.
	if ( zx::netsnapshot::MoverServerStops( SNAPMV_POLY ))
		return;

	NetCommand command ( SVC_DOROTATEPOLY );
	command.addLong ( lSpeed );
	command.addShort ( lPolyNum );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_DestroyRotatePoly( LONG lPolyNum, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: the records carry this class under the gate.
	if ( zx::netsnapshot::MoverServerStops( SNAPMV_POLY ))
		return;

	NetCommand command ( SVC_DESTROYROTATEPOLY );
	command.addShort ( lPolyNum );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//*****************************************************************************
//
void SERVERCOMMANDS_DoMovePoly( LONG lXSpeed, LONG lYSpeed, LONG lPolyNum, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: the records carry this class under the gate.
	if ( zx::netsnapshot::MoverServerStops( SNAPMV_POLY ))
		return;

	NetCommand command ( SVC_DOMOVEPOLY );
	command.addLong ( lXSpeed );
	command.addLong ( lYSpeed );
	command.addShort ( lPolyNum );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_DestroyMovePoly( LONG lPolyNum, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: the records carry this class under the gate.
	if ( zx::netsnapshot::MoverServerStops( SNAPMV_POLY ))
		return;

	NetCommand command ( SVC_DESTROYMOVEPOLY );
	command.addShort ( lPolyNum );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//*****************************************************************************
//
void SERVERCOMMANDS_DoPolyDoor( LONG lType, LONG lXSpeed, LONG lYSpeed, LONG lSpeed, LONG lPolyNum, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: the records carry this class under the gate.
	if ( zx::netsnapshot::MoverServerStops( SNAPMV_POLY ))
		return;

	NetCommand command ( SVC_DOPOLYDOOR );
	command.addByte ( lType );
	command.addLong ( lXSpeed );
	command.addLong ( lYSpeed );
	command.addLong ( lSpeed );
	command.addShort ( lPolyNum );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_DestroyPolyDoor( LONG lPolyNum, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: the records carry this class under the gate.
	if ( zx::netsnapshot::MoverServerStops( SNAPMV_POLY ))
		return;

	NetCommand command ( SVC_DESTROYPOLYDOOR );
	command.addShort ( lPolyNum );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetPolyDoorSpeedPosition( LONG lPolyNum, LONG lXSpeed, LONG lYSpeed, LONG lX, LONG lY, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: the records carry this class under the gate.
	if ( zx::netsnapshot::MoverServerStops( SNAPMV_POLY ))
		return;

	NetCommand command ( SVC_SETPOLYDOORSPEEDPOSITION );
	command.addShort ( lPolyNum );
	command.addLong ( lXSpeed );
	command.addLong ( lYSpeed );
	command.addLong ( lX );
	command.addLong ( lY );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetPolyDoorSpeedRotation( LONG lPolyNum, LONG lSpeed, LONG lAngle, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// [Kaori-Chani] features/net-snapshot: the records carry this class under the gate.
	if ( zx::netsnapshot::MoverServerStops( SNAPMV_POLY ))
		return;

	NetCommand command ( SVC_SETPOLYDOORSPEEDROTATION );
	command.addShort ( lPolyNum );
	command.addLong ( lSpeed );
	command.addLong ( lAngle );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_PlayPolyobjSound( LONG lPolyNum, bool PolyMode, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	NetCommand command ( SVC_PLAYPOLYOBJSOUND );
	command.addShort ( lPolyNum );
	command.addByte ( PolyMode );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_StopPolyobjSound( LONG lPolyNum, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	NetCommand command ( SVC2_STOPPOLYOBJSOUND );
	command.addShort ( lPolyNum );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetPolyobjPosition( LONG lPolyNum, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	FPolyObj	*pPoly;

	pPoly = PO_GetPolyobj( lPolyNum );
	if ( pPoly == NULL )
		return;

	NetCommand command ( SVC_SETPOLYOBJPOSITION );
	command.addShort ( lPolyNum );
	command.addLong ( (SDWORD)(pPoly->StartSpot.x) );
	command.addLong ( (SDWORD)(pPoly->StartSpot.y) );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetPolyobjRotation( LONG lPolyNum, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	FPolyObj	*pPoly;

	pPoly = PO_GetPolyobj( lPolyNum );
	if ( pPoly == NULL )
		return;

	NetCommand command ( SVC_SETPOLYOBJROTATION );
	command.addShort ( lPolyNum );
	command.addLong ( pPoly->angle );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//*****************************************************************************
//
// [rc4l] uzdoom@7050d0322..2827c13d0 -- quakes are per-axis now, so a single intensity byte can no
// longer describe one. The three axes and the QF_ flag word are appended; NETGAMEVERSION derives from
// the git revision, so a client built before this cannot connect to a server built after it.
// [Doruk-Aksoy] The sound now follows the net id, and the rest is features/quake's layout, so a client's view gets the wave speeds, falloff,
// high point and roll the old command left out.
void SERVERCOMMANDS_Earthquake( AActor *pCenter, const zx::quake::QuakeWire &quake, FSoundID Quakesound, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( !EnsureActorHasNetID (pCenter) )
		return;

	NetCommand command ( SVC_EARTHQUAKE );
	command.addShort ( pCenter->NetID );
	command.addString ( S_GetName( Quakesound ));
	struct Sink
	{
		NetCommand &c;
		void shortValue( int v ) { c.addShort( v ); }
		void longValue( int v ) { c.addLong( v ); }
		void floatValue( float v ) { c.addFloat( v ); }
	} sink = { command };
	zx::quake::ComputeWriteQuake( sink, quake );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SyncJoinQueue( ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	ServerCommands::SyncJoinQueue command;
	TArray<ServerCommands::JoinSlot> joinSlots;
	joinSlots.Reserve( JOINQUEUE_GetSize() );

	for ( unsigned int i = 0; i < JOINQUEUE_GetSize(); ++i )
	{
		joinSlots[i].player = JOINQUEUE_GetSlotAt( i ).player;
		joinSlots[i].team = JOINQUEUE_GetSlotAt( i ).team;
	}

	command.SetSlots( joinSlots );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_PushToJoinQueue( ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( JOINQUEUE_GetSize() > 0 )
	{
		const JoinSlot& slot = JOINQUEUE_GetSlotAt( JOINQUEUE_GetSize() - 1 );
		NetCommand command ( SVC2_PUSHTOJOINQUEUE );
		command.addByte( slot.player );
		command.addByte( slot.team );
		command.sendCommandToClients( ulPlayerExtra, flags );
	}
}

//*****************************************************************************
//
void SERVERCOMMANDS_RemoveFromJoinQueue( unsigned int index, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	NetCommand command ( SVC2_REMOVEFROMJOINQUEUE );
	command.addByte( index );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_DoScroller( LONG lType, LONG lXSpeed, LONG lYSpeed, LONG lAffectee, bool bAccel, LONG lControl, LONG lPos, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	ServerCommands::DoScroller command;
	command.SetType( lType );
	command.SetX( lXSpeed );
	command.SetY( lYSpeed );
	command.SetAffectee( lAffectee );
	command.SetAccel( bAccel );
	command.SetHasControl( lControl != -1 );
	command.SetHasPos( lPos != DScroller::EScrollPos::scw_all );
	command.SetSector( lControl == -1 ? nullptr : &sectors[lControl] );
	command.SetPos( lPos );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetScroller( LONG lType, LONG lXSpeed, LONG lYSpeed, LONG lTag, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	NetCommand command ( SVC_SETSCROLLER );
	command.addByte ( lType );
	command.addLong ( lXSpeed );
	command.addLong ( lYSpeed );
	command.addShort ( lTag );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetWallScroller( LONG lId, LONG lSidechoice, LONG lXSpeed, LONG lYSpeed, LONG lWhere, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	NetCommand command ( SVC_SETWALLSCROLLER );
	command.addLong ( lId );
	command.addByte ( lSidechoice );
	command.addLong ( lXSpeed );
	command.addLong ( lYSpeed );
	command.addLong ( lWhere );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_DoFlashFader( float fR1, float fG1, float fB1, float fA1, float fR2, float fG2, float fB2, float fA2, float fTime, ULONG ulPlayer, bool bTerminate, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	NetCommand command ( SVC_DOFLASHFADER );
	command.addFloat ( fR1 );
	command.addFloat ( fG1 );
	command.addFloat ( fB1 );
	command.addFloat ( fA1 );
	command.addFloat ( fR2 );
	command.addFloat ( fG2 );
	command.addFloat ( fB2 );
	command.addFloat ( fA2 );
	command.addFloat ( fTime );
	command.addByte ( ulPlayer );
	command.addByte ( bTerminate );	// [Doruk-Aksoy] A_SetBlend's fade, which ends clear.
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_GenericCheat( ULONG ulPlayer, ULONG ulCheat, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayer( ulPlayer ) == false )
		return;

	NetCommand command ( SVC_GENERICCHEAT );
	command.addByte ( ulPlayer );
	command.addByte ( ulCheat );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetCameraToTexture( AActor *pCamera, const char *pszTexture, LONG lFOV, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ((!EnsureActorHasNetID (pCamera) ) ||
		( pszTexture == NULL ))
	{
		return;
	}

	NetCommand command ( SVC_SETCAMERATOTEXTURE );
	command.addShort ( pCamera->NetID );
	command.addString ( pszTexture );
	command.addByte ( lFOV );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_CreateTranslation( ULONG ulTranslation, const zx::trnslate::TranslationRange &range, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	const bool bIsEdited = SERVER_IsTranslationEdited ( ulTranslation );

	NetCommand command ( SVC_CREATETRANSLATION );
	command.addShort ( ulTranslation );
	command.addBit ( bIsEdited );
	// [Doruk-Aksoy] The range's kind and fields in features/trnslate's one layout, which the client reads back.
	struct Sink
	{
		NetCommand &c;
		void shortByte( int v, int bits ) { c.addShortByte( v, bits ); }
		void byte( int v ) { c.addByte( v ); }
		void longValue( int v ) { c.addLong( v ); }
		void floatValue( float v ) { c.addFloat( v ); }
	} sink = { command };
	zx::trnslate::ComputeWriteTranslationRange( sink, range );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_ReplaceTextures( const char *Fromname, const char *Toname, int iTexFlags, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	ServerCommands::ReplaceTextures command;
	command.SetFromTexture( Fromname );
	command.SetToTexture( Toname );
	command.SetTextureFlags( iTexFlags );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetSectorLink( ULONG ulSector, int iArg1, int iArg2, int iArg3, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	ServerCommands::SetSectorLink command;
	command.SetSector( &sectors[ulSector] );
	command.SetTag( iArg1 );
	command.SetCeiling( iArg2 );
	command.SetMoveType( iArg3 );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_DoPusher( ULONG ulType, line_t *pLine, int iMagnitude, int iAngle, AActor *pSource, int iAffectee, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	const int iLineNum = pLine ? static_cast<ULONG>( pLine - lines ) : -1;
	const unsigned short sourceNetID = pSource ? pSource->NetID : 0;

	NetCommand command ( SVC_DOPUSHER );
	command.addByte ( ulType );
	command.addLong ( iLineNum );
	command.addLong ( iMagnitude );
	command.addLong ( iAngle );
	command.addShort ( sourceNetID );
	command.addLong ( iAffectee );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_AdjustPusher( int iTag, int iMagnitude, int iAngle, ULONG ulType, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	NetCommand command ( SVC_ADJUSTPUSHER );
	command.addShort ( iTag );
	command.addLong ( iMagnitude );
	command.addLong ( iAngle );
	command.addByte ( ulType );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}


//*****************************************************************************
// [Dusk]
void SERVERCOMMANDS_SetPlayerHazardCount ( ULONG ulPlayer, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayer( ulPlayer ) == false )
		return;

	NetCommand command ( SVC2_SETPLAYERHAZARDCOUNT );
	command.addByte ( ulPlayer );
	command.addShort ( players[ulPlayer].hazardcount );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
// [EP] All the clients must change their own mugshot state.
void SERVERCOMMANDS_SetMugShotState ( const char *statename, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	NetCommand command( SVC2_SETMUGSHOTSTATE );
	command.addString( statename );
	command.sendCommandToClients( ulPlayerExtra, flags );	// [Doruk-Aksoy] To the players viewing from the activator, as UZDoom's.
}

//*****************************************************************************
// [Dusk] Used in map resets to move a 3d midtexture moves without sector it's attached to.
void SERVERCOMMANDS_Scroll3dMidtexture ( sector_t* sector, fixed_t move, bool ceiling, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	NetCommand command ( SVC2_SCROLL3DMIDTEX );
	// [rc4l] A long, where a byte scrolled sector index % 256 on a map with more sectors.
	command.addLong ( sector - sectors );
	command.addLong ( (SDWORD)(move) );
	command.addByte ( ceiling );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
void SERVERCOMMANDS_SetPlayerLogNumber ( const ULONG ulPlayer, const int Arg0, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayer( ulPlayer ) == false )
		return;

	NetCommand command ( SVC2_SETPLAYERLOGNUMBER );
	command.addByte ( ulPlayer );
	command.addShort ( Arg0 );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetCVar( const FBaseCVar &CVar, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	NetCommand command( SVC2_SETCVAR );
	command.addString( CVar.GetName() );
	command.addString( CVar.GetGenericRep (CVAR_String).String );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
void SERVERCOMMANDS_SyncCVarToAdmins( const FBaseCVar &CVar )
{
	for ( ClientIterator it; it.notAtEnd(); ++it )
	{
		if ( SERVER_GetClient( *it )->bRCONAccess )
			SERVERCOMMANDS_SetCVar( CVar, *it, SVCF_ONLYTHISCLIENT );
	}
}

//*****************************************************************************
//
void SERVERCOMMANDS_SetDefaultSkybox( ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	NetCommand command( SVC2_SETDEFAULTSKYBOX );
	command.addShort( ( P_GetDefaultSkybox() != NULL ) ? P_GetDefaultSkybox()->NetID : 0 );	// [Doruk-Aksoy] features/portals: slot 0
	command.sendCommandToClients( ulPlayerExtra, flags );
}
 //*****************************************************************************
void SERVERCOMMANDS_ShootDecal ( const FDecalTemplate* tpl, AActor* actor, fixed_t z, angle_t angle, fixed_t tracedist,
	bool permanent, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( EnsureActorHasNetID( actor ) == false )
		return;

	NetCommand command ( SVC2_SHOOTDECAL );
	command.addName( tpl->GetName() );
	command.addShort( actor->NetID );
	command.addShort( (int)(z >> FRACBITS) );
	command.addShort( angle >> FRACBITS );
	command.addLong( (SDWORD)(tracedist) );
	command.addByte( permanent );
	command.sendCommandToClients ( ulPlayerExtra, flags );
}

//*****************************************************************************
// [TP]
void SERVERCOMMANDS_RCONAccess( int client )
{
	if ( SERVER_IsValidClient( client ) == false )
		return;

	NetCommand command ( SVC2_RCONACCESS );
	command.addByte ( SERVER_GetClient( client )->bRCONAccess );
	command.sendCommandToOneClient( client );
}

//*****************************************************************************
// [AK]
void SERVERCOMMANDS_SyncMapRotation( ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	ULONG numEntries = MAPROTATION_GetNumEntries();

	// [AK] Don't bother sending the command if there's no map list.
	if ( numEntries == 0 )
		return;

	ServerCommands::SyncMapRotation command;
	command.SetCurrentPosition( MAPROTATION_GetCurrentPosition() );

	for ( unsigned int i = 0; i < numEntries; i++ )
	{
		ServerCommands::MapRotationEntry entry;
		entry.name = MAPROTATION_GetMap( i )->MapName;
		entry.isUsed = MAPROTATION_IsUsed( i );
		entry.minPlayers = MAPROTATION_GetPlayerLimits( i, false );
		entry.maxPlayers = MAPROTATION_GetPlayerLimits( i, true );

		command.PushToEntries( entry );

		// [AK] If the latest entry won't fit into a single packet, remove it from the list and send out
		// what we already have. We'll then send another packet containing this entry and more.
		if ( static_cast<ULONG>( command.BuildNetCommand().calcSize() ) + PACKET_HEADER_SIZE >= SERVER_GetMaxPacketSize() )
		{
			command.PopFromEntries( entry );
			command.sendCommandToClients( ulPlayerExtra, flags );
			command.ClearEntries();
			command.PushToEntries( entry );
		}
	}

	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
// [AK]
void SERVERCOMMANDS_AddToMapRotation( const char *pszMapName, int position, ULONG ulMinPlayers, ULONG ulMaxPlayers, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if (( pszMapName == NULL ) || ( FindLevelByName( pszMapName ) == NULL ))
		return;

	NetCommand command ( SVC2_UPDATEMAPROTATION );
	command.addByte( UPDATE_MAPROTATION_ADDMAP );
	command.addString( pszMapName );
	command.addShort( position );
	command.addByte( ulMinPlayers );
	command.addByte( ulMaxPlayers );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
// [AK]
void SERVERCOMMANDS_DelFromMapRotation( const char *pszMapName, bool bClear, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	NetCommand command ( SVC2_UPDATEMAPROTATION );
	command.addByte( bClear ? UPDATE_MAPROTATION_CLEAR : UPDATE_MAPROTATION_DELMAP );

	// [AK] We should only send a map name if we're not clearing the map list.
	if ( bClear == false )
	{
		if (( pszMapName == NULL ) || ( FindLevelByName( pszMapName ) == NULL ))
			return;

		command.addString( pszMapName );
	}

	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
// [AK]
void SERVERCOMMANDS_ResetMapRotation( ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	NetCommand command ( SVC2_UPDATEMAPROTATION );
	command.addByte( UPDATE_MAPROTATION_RESET );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
// [AK]
void SERVERCOMMANDS_SetNextMapPosition( unsigned int playerExtra, ServerCommandFlags flags )
{
	NetCommand command( SVC2_UPDATEMAPROTATION );
	command.addByte( UPDATE_MAPROTATION_SETNEXTPOSITION );
	command.addShort( MAPROTATION_GetNextPosition( ));
	command.addBit( MAPROTATION_ShouldNextMapIgnoreLimits( ));
	command.sendCommandToClients( playerExtra, flags );
}

//*****************************************************************************
// [AK]
// [rc4l] Ported from zandronum@f522876fe386925f508425afceb41474914d4c24: the entry's position and its used status.
// [rc4l] maprotation_wire_nettest.cpp's golden bytes hold these values.
static_assert( UPDATE_MAPROTATION_SETNEXTPOSITION == 4 && UPDATE_MAPROTATION_SETUSEDSTATUS == 5, "map rotation update types moved" );
void SERVERCOMMANDS_SetMapUsedStatus( unsigned int position, unsigned int playerExtra, ServerCommandFlags flags )
{
	if ( position >= MAPROTATION_GetNumEntries( ))
		return;

	NetCommand command( SVC2_UPDATEMAPROTATION );
	command.addByte( UPDATE_MAPROTATION_SETUSEDSTATUS );
	command.addShort( position );
	command.addBit( MAPROTATION_IsUsed( position ));
	command.sendCommandToClients( playerExtra, flags );
}

//*****************************************************************************
// [AK]
void SERVERCOMMANDS_SetCustomPlayerValue( PlayerData &Data, ULONG ulPlayer, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if ( PLAYER_IsValidPlayer( ulPlayer ) == false )
		return;

	ServerCommands::SetCustomPlayerValue command;
	command.SetIndex( Data.GetIndex( ));
	command.SetPlayer( ulPlayer );
	command.SetValue( Data.GetValue( ulPlayer ).ToString( ));
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
// [AK]
void SERVERCOMMANDS_ResetCustomPlayerValue( PlayerData &Data, ULONG ulPlayer, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	if (( ulPlayer != MAXPLAYERS ) && ( PLAYER_IsValidPlayer( ulPlayer ) == false ))
		return;

	ServerCommands::ResetCustomPlayerValue command;
	command.SetIndex( Data.GetIndex( ));
	command.SetPlayer( ulPlayer );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
// [AK]
void SERVERCOMMANDS_OpenMenu( const unsigned int player, const char *menuName )
{
	if (( PLAYER_IsValidPlayer( player ) == false ) || ( menuName == nullptr ) || ( strlen( menuName ) == 0 ))
		return;

	ServerCommands::OpenMenu command;
	command.SetMenu( menuName );
	command.sendCommandToClients( player, SVCF_ONLYTHISCLIENT );
}

//*****************************************************************************
// [AK]
void SERVERCOMMANDS_CloseMenu( const unsigned int player )
{
	ServerCommands::CloseMenu command;
	command.sendCommandToClients( player, SVCF_ONLYTHISCLIENT );
}

//*****************************************************************************
// [SB]
void SERVERCOMMANDS_StartConversation( AActor *npc, ULONG player, int nodenum, bool facetalker, bool saveangle )
{
	if ( !EnsureActorHasNetID( npc ) || !PLAYER_IsValidPlayerWithMo( player ) )
		return;

	ServerCommands::StartConversation command;
	command.SetNpc( npc );
	command.SetPlayer( &players[player] );
	command.SetNode( nodenum );
	command.SetFacetalker( facetalker );
	command.SetSaveangle( saveangle );
	command.sendCommandToClients();
}

//*****************************************************************************
// [SB]
void SERVERCOMMANDS_ConversationReply( ULONG player, int nodenum, int replynum )
{
	if ( !PLAYER_IsValidPlayerWithMo( player ) )
		return;

	ServerCommands::ConversationReply command;
	command.SetPlayer( &players[player] );
	command.SetNode( nodenum );
	command.SetReply( replynum );
	command.sendCommandToClients();
}

//*****************************************************************************
// [SB]
void SERVERCOMMANDS_EndConversation( ULONG player )
{
	if ( !PLAYER_IsValidPlayerWithMo( player ) )
		return;

	ServerCommands::EndConversation command;
	command.SetPlayer( &players[player] );
	command.sendCommandToClients();
}

//*****************************************************************************
void APathFollower::SyncWithClient ( const ULONG ulClient )
{
	if ( !EnsureActorHasNetID (this) )
		return;

	NetCommand command( SVC2_SYNCPATHFOLLOWER );
	command.addShort( this->NetID );
	command.addShort( this->CurrNode ? this->CurrNode->NetID : 0 );
	command.addShort( this->PrevNode ? this->PrevNode->NetID : 0 );
	command.addFloat( this->Time );
	command.sendCommandToOneClient( ulClient );
}

//*****************************************************************************
//
// [Kaori-Chani] features/net-snapshot: the reset count is the last one DestroyAllSectorMovers
// carried, so a client joining while that send is deferred waits for it.
void SERVERCOMMANDS_SnapJoin( ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	// A gate-off server sends the legacy protocol and nothing else.
	if ( zx::netsnapshot::GateOn( ) == false )
		return;

	ServerCommands::SnapJoin command;
	command.SetMapStamp( zx::netsnapshot::MapStamp( ));
	command.SetResetCount( zx::netsnapshot::MapResetCountSent( ));
	const SnapFrame &frame = zx::netsnapshot::ServerMapFrame( );
	command.SetOriginX( frame.origin[0] );
	command.SetOriginY( frame.origin[1] );
	command.SetOriginZ( frame.origin[2] );
	command.SetWidthX( frame.width[0] );
	command.SetWidthY( frame.width[1] );
	command.SetWidthZ( frame.width[2] );
	command.SetWidthSector( frame.indexBytes );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
// [Kaori-Chani] features/net-snapshot: tells the clients whether the legacy mover state commands
// have stopped, frame carrying the record floor of a mid-session gate-off and 0 otherwise.
void SERVERCOMMANDS_SnapMoverGate( bool bLegacyOff, int frame, ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	ServerCommands::SnapMoverGate command;
	command.SetLegacyOff( bLegacyOff );
	command.SetFrame( frame );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
// [Kaori-Chani] features/net-snapshot: the module decides whether to send it at all.
void SERVERCOMMANDS_SnapMapReset( int resetCount, ULONG ulPlayerExtra,
	ServerCommandFlags flags )
{
	ServerCommands::SnapMapReset command;
	command.SetResetCount( resetCount );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
// [Kaori-Chani] features/net-snapshot: the module decides the chunk and whether to send
// at all; this only puts it on the wire.
void SERVERCOMMANDS_SnapSpecialState( int firstScroller,
	const TArray<struct ServerCommands::SnapScrollerState> &scrollers,
	int firstPusher,
	const TArray<struct ServerCommands::SnapPusherState> &pushers,
	ULONG ulPlayerExtra, ServerCommandFlags flags )
{
	ServerCommands::SnapSpecialState command;
	command.SetFirstScroller( firstScroller );
	command.SetScrollers( scrollers );
	command.SetFirstPusher( firstPusher );
	command.SetPushers( pushers );
	command.sendCommandToClients( ulPlayerExtra, flags );
}

//*****************************************************************************
//
// [Kaori-Chani] features/net-snapshot: a body that held the id reserved for its player has moved
// to newID, told before anything else refers to it.
//
void SERVERCOMMANDS_SetThingNetID( unsigned short oldID, unsigned short newID )
{
	ServerCommands::SetThingNetID command;
	command.SetOldID( oldID );
	command.SetNewID( newID );
	command.sendCommandToClients();
}
