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
//		Ticker.
//
//-----------------------------------------------------------------------------


#include "p_local.h"
#include "p_effect.h"
#include "c_console.h"
#include "s_sound.h"
#include "doomstat.h"
#include "sbar.h"
#include "r_data/r_interpolate.h"
#include "i_sound.h"
#include "g_level.h"
// [BB] New #includes.
#include "g_game.h"
#include "team.h"
#include "network.h"
#include "sv_commands.h"
#include "cl_demo.h"
#include "cl_main.h"
#include "astar.h"
#include "botpath.h"
#include "features/smart-chase/smartchase.h"
#include "features/telemetry/telemetry.h"
#include "features/gameloop/computation/tickerpause_compute.h"   // [rc4l] ComputeMenuPausesTicker
#include "features/net-session/computation/movebuffer_compute.h"
#include "features/net-snapshot/ghostactor.h"   // [Kaori-Chani] the client census scope
#include "features/sticky/sticky.h"   // [MGOOOOOO] the end-of-tic pass
#include "features/tic-pain/ticpain.h"	// [Doruk-Aksoy] EndOfTic
#include "features/effects/effects.h"	// [Doruk-Aksoy] FUA_EFFECT records ticked after the thinkers
#include "features/acs-shaders/acsshaders.h"	// [Doruk-Aksoy] zx::acsshaders::FollowServerClock
#include "features/acs-keyinput/keyinput.h"	// [Doruk-Aksoy] zx::keyinput::TakeForTic

extern gamestate_t wipegamestate;

//==========================================================================
//
// P_CheckTickerPaused
//
// Returns true if the ticker should be paused. In that cause, it also
// pauses sound effects and possibly music. If the ticker should not be
// paused, then it returns false but does not unpause anything.
//
//==========================================================================

// [rc4l] features/gameloop: whether a menu or the console pauses the tic, asked without pausing the sound.
static bool P_MenuPausesTicker ()
{
	const bool menuPauses = menuactive != MENU_Off && menuactive != MENU_OnNoPause;
	const bool consoleDown = ConsoleState == c_down || ConsoleState == c_falling;
	// [rc4l] Nothing pauses, so the live player is left unread, as a frame beside a tic asks this too.
	if (!menuPauses && !consoleDown)
		return false;
	const zx::gameloop::TickerPauseIn in = { NETWORK_GetState( ) == NETSTATE_CLIENT, gamestate == GS_TITLELEVEL, menuPauses, consoleDown,
		demoplayback || demorecording || CLIENTDEMO_IsPlaying( ) || CLIENTDEMO_IsRecording( ), players[consoleplayer].viewz == 1,
		wipegamestate != gamestate };
	return zx::gameloop::ComputeMenuPausesTicker (in);
}

bool P_TickerPausedNow ()
{
	return CLIENTDEMO_IsPaused( ) || P_MenuPausesTicker ();
}

bool P_CheckTickerPaused ()
{
	// [BB] A paused demo always pauses the ticker.
	if ( CLIENTDEMO_IsPaused( ) )
		return true;

	// pause if in menu or console and at least one tic has been run
	if (P_MenuPausesTicker ())
	{
		S_PauseSound (!(level.flags2 & LEVEL2_PAUSE_MUSIC_IN_MENUS), false);
		return true;
	}
	return false;
}

//
// P_Ticker
//
// [rc4l] features/gameloop: r_NoInterpolate as the tic leaves it, which the handoff gives the renderer, since the tic may run beside a frame.
bool p_NoInterpolate = true;

void P_Ticker (void)
{
	int i;
	ULONG	ulIdx;

	// [BC] Don't run this if the server is lagging.
	if ( NETWORK_InClientMode() )
	{
		if (( CLIENT_GetServerLagging( ) == true ) ||
			( players[consoleplayer].mo == NULL ))
		{
			return;
		}
	}

	// [BC] Server doesn't need any of this.
	if ( NETWORK_GetState( ) != NETSTATE_SERVER )
	{
		interpolator.UpdateInterpolations ();
		p_NoInterpolate = true;

		if (!demoplayback)
		{
			// This is a separate slot from the wipe in D_Display(), because this
			// is delayed slightly due to latency. (Even on a singleplayer game!)
	//		GSnd->SetSfxPaused(!!playerswiping, 2);
		}

		// [BB] Allow the free spectate player to move even if the demo is paused.
		// [AK] Also do this if we're using the free chasecam.
		if ( CLIENTDEMO_IsPaused() && CLIENTDEMO_ShouldLetFreeSpectatorThink() )
			CLIENTDEMO_FreeSpectatorPlayerThink( true );

		// run the tic
		if (paused || P_CheckTickerPaused())
		{
			// [AK] We don't want to disable interpolation in offline games if the
			// console is being lowered and is supposed to be interpolated.
			if (C_ShouldForceInterpolation())
				p_NoInterpolate = false;

			return;
		}

		// [Doruk-Aksoy] features/acs-keyinput: this tic's scripts see the keys pressed since the last one that ran.
		zx::keyinput::TakeForTic();
	}

	P_NewPspriteTick();

	// [BC] Server doesn't need any of this.
	if ( NETWORK_GetState( ) != NETSTATE_SERVER )
	{
/*		// [BB] ST doesn't do this.
		// [RH] Frozen mode is only changed every 4 tics, to make it work with A_Tracer().
		if ((level.time & 3) == 0)
		{
			if (bglobal.changefreeze)
			{
				bglobal.freeze ^= 1;
				bglobal.changefreeze = 0;
			}
		}
*/
		// [BC] Do a quick check to see if anyone has the freeze time power. If they do,
		// then don't resume the sound, since one of the effects of that power is to shut
		// off the music.
		for (i = 0; i < MAXPLAYERS; i++ )
		{
			if (playeringame[i] && players[i].timefreezer != 0)
				break;
		}

		// [BB] If the freeze command was executed from the console, the sound needs to
		// be resumed. In this case, the music isn't paused. The other check is only meant
		// not to resume the music.
		// [BB] Don't resume the sound while we are skipping. This is important when skipping
		// while the demo is paused.
		if ( ( ( i == MAXPLAYERS ) || ( S_IsMusicPaused () == false ) ) && ( CLIENTDEMO_IsSkipping() == false ) )
			S_ResumeSound (false);

		P_ResetSightCounters (false);
		P_ResetSpawnCounters (); // [BC]

		// Since things will be moving, it's okay to interpolate them in the renderer.
		p_NoInterpolate = false;

		// [Doruk-Aksoy] Ported from uzdoom@f787056198: freeze mode holds each particle in P_ThinkParticles, so an SPF_NOTIMEFREEZE one moves on.
		P_ThinkParticles ();	// [RH] make the particles think
	}

	// Predict the console player's position.
	if ( NETWORK_InClientMode() )
	{
		if (( CLIENT_GetServerLagging( ) == false ) && ( CLIENT_GetClientLagging( ) == false ))
			CLIENT_PREDICT_PlayerPredict( );
	}

	if (( botdebug_showcosts ) && ( players[consoleplayer].camera ))
	{
		POS_t	Position;

		Position.x = players[consoleplayer].camera->x;
		Position.y = players[consoleplayer].camera->y;
		ASTAR_ShowCosts( Position );
	}

	if (( NETWORK_GetState( ) != NETSTATE_SERVER ) && ( players[consoleplayer].camera ))
	{
		if ( botdebug_walktest > 0 )
		{
			char				szString[256];
			ULONG				ulTextColor;
			fixed_t				DestX;
			fixed_t				DestY;
			ULONG				ulFlags;
			DHUDMessageFadeOut	*pMsg;

			DestX = players[consoleplayer].camera->x + ( botdebug_walktest * finecosine[players[consoleplayer].camera->angle >> ANGLETOFINESHIFT] );
			DestY = players[consoleplayer].camera->y + ( botdebug_walktest * finesine[players[consoleplayer].camera->angle >> ANGLETOFINESHIFT] );

			szString[0] = 0;
			ulFlags = BOTPATH_TryWalk( players[consoleplayer].camera, players[consoleplayer].camera->x, players[consoleplayer].camera->y, players[consoleplayer].camera->z, DestX, DestY );
			if ( ulFlags > 0 )
			{
				bool	bNeedMark;

				bNeedMark = false;
				if ( ulFlags & BOTPATH_OBSTRUCTED )
				{
					if ( bNeedMark )
						sprintf( szString + strlen ( szString ), " " );
					
					sprintf( szString + strlen ( szString ), "OBSTRUCTED" );
					bNeedMark = true;
				}
				if ( ulFlags & BOTPATH_STAIRS )
				{
					if ( bNeedMark )
						sprintf( szString + strlen ( szString ), " " );
					
					sprintf( szString + strlen ( szString ), "STAIRS" );
					bNeedMark = true;
				}
				if ( ulFlags & BOTPATH_JUMPABLELEDGE )
				{
					if ( bNeedMark )
						sprintf( szString + strlen ( szString ), " " );
					
					sprintf( szString + strlen ( szString ), "JUMPABLELEDGE" );
					bNeedMark = true;
				}
				if ( ulFlags & BOTPATH_DAMAGINGSECTOR )
				{
					if ( bNeedMark )
						sprintf( szString + strlen ( szString ), " " );
					
					sprintf( szString + strlen ( szString ), "DAMAGINGSECTOR" );
					bNeedMark = true;
				}
				if ( ulFlags & BOTPATH_DROPOFF )
				{
					if ( bNeedMark )
						sprintf( szString + strlen ( szString ), " " );
					
					sprintf( szString + strlen ( szString ), "DROPOFF" );
					bNeedMark = true;
				}
				if ( ulFlags & BOTPATH_TELEPORT )
				{
					if ( bNeedMark )
						sprintf( szString + strlen ( szString ), " " );
					
					sprintf( szString + strlen ( szString ), "TELEPORT" );
					bNeedMark = true;
				}
				if ( ulFlags & BOTPATH_DOOR )
				{
					if ( bNeedMark )
						sprintf( szString + strlen ( szString ), " " );
					
					sprintf( szString + strlen ( szString ), "DOOR" );
					bNeedMark = true;
				}

				ulTextColor = CR_RED;
			}
			else
			{
				ulTextColor = CR_GREEN;
				sprintf( szString, "ALL CLEAR!" );
			}

			pMsg = new DHUDMessageFadeOut( SmallFont, szString,
				1.5f,
				0.9f,
				0,
				0,
				(EColorRange)ulTextColor,
				0.f,
				0.35f );

			StatusBar->AttachMessage( pMsg, MAKE_ID('O','B','S','T') );
		}

		if ( botdebug_obstructiontest > 0 )
		{
			char				szString[64];
			ULONG				ulTextColor;
			DHUDMessageFadeOut	*pMsg;

			if ( BOTS_IsPathObstructed( (int)botdebug_obstructiontest, players[consoleplayer].camera ))
			{
				ulTextColor = CR_RED;
				sprintf( szString, "PATH OBSTRUCTED!" );
			}
			else
			{
				ulTextColor = CR_GREEN;
				sprintf( szString, "ALL CLEAR!" );
			}

			pMsg = new DHUDMessageFadeOut( SmallFont, szString,
				1.5f,
				0.9f,
				0,
				0,
				(EColorRange)ulTextColor,
				0.f,
				0.35f );

			StatusBar->AttachMessage( pMsg, MAKE_ID('O','B','S','T') );
		}
	}

	// [Leo] The player ticking process for the server is now "linear" because we must call P_PlayerThink for
	// everyone before ticking (and therefore moving) the mobjs so that clients can get a chance to hit someone.
	// [BB] Process up to two movement commands for each client.
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
	{
		bool alreadyExecutedMoveCMD[MAXPLAYERS] = { false };

		for ( unsigned int i = 0; i < 2; i++ )
		{
			for ( unsigned int j = 0; j < MAXPLAYERS; j++ )
			{
				if ( SERVER_IsValidClient( j ) == false )
					continue;

				CLIENT_s *client = SERVER_GetClient( j );

				// [AK] If one movement command has been executed for this player, then only
				// execute a second command if there's still more than one command left, or
				// if the server has received their commands consistently enough that it's
				// safe to empty their buffer now.
				// [rc4l] Ported from zandronum@7feaf8fe410797036f3f6037a74863c51515790a: the rule is features/net-session's ComputeRunsSecondMoveCmd.
				if ( alreadyExecutedMoveCMD[j] )
				{
					unsigned int numMoveCMDs = 0;

					for ( unsigned int k = 0; k < client->bufferedCMDs.Size( ); k++ )
					{
						if ( client->bufferedCMDs[k]->isMoveCmd( ))
							numMoveCMDs++;
					}

					if ( zx::net::ComputeRunsSecondMoveCmd( numMoveCMDs, client->numConsistentMoveCmdArrivals, TICRATE ) == false )
						continue;
				}

				while ( client->bufferedCMDs.Size( ) != 0 )
				{
					// Process only one movement command.
					const bool isMoveCMD = client->bufferedCMDs[0]->isMoveCmd( );
					client->bufferedCMDs[0]->process( j );
					client->bufferedCMDs.Delete( 0 );

					if ( isMoveCMD )
					{
						alreadyExecutedMoveCMD[j] = true;
						break;
					}
				}
			}
		}
	}

	for ( ulIdx = 0; ulIdx < MAXPLAYERS; ulIdx++ )
	{
		// Increment individual player time.
		if (( NETWORK_InClientMode( ) == false ) && ( playeringame[ulIdx] ))
			PLAYER_SetTime( &players[ulIdx], players[ulIdx].ulTime + 1 );

		// Clients "think" every time we process a movement command.
		// [BB] The server has to think for lagging clients, otherwise they aren't affected by things like sector damage.
		if (( NETWORK_GetState( ) == NETSTATE_SERVER ) && ( players[ulIdx].bIsBot == false ) && !( players[ulIdx].statuses & PLAYERSTATUS_LAGGING ))
			continue;

		// [BB] Assume lagging players are not pressing any buttons.
		if (( NETWORK_GetState( ) == NETSTATE_SERVER ) && ( players[ulIdx].bIsBot == false ) && ( players[ulIdx].statuses & PLAYERSTATUS_LAGGING ))
			memset( &(players[ulIdx].cmd), 0, sizeof( ticcmd_t ));

		// Console player thinking is handled by player prediction.
		if (( static_cast<signed> (ulIdx) == consoleplayer ) &&
			NETWORK_InClientMode() )
		{
			continue;
		}

		if ( playeringame[ulIdx] )
			P_PlayerThink( &players[ulIdx] );
	}

	// [BB] If we are playing a demo in free spectate mode, we also need to let the special free
	// spectator player think. That's necessary to move this player and thus to move the camera.
	// [AK] Also do this if we're using the free chasecam.
	if ( CLIENTDEMO_IsPlaying() && CLIENTDEMO_ShouldLetFreeSpectatorThink() )
		CLIENTDEMO_FreeSpectatorPlayerThink();

	// [BB] The server has no status bar.
	if ( NETWORK_GetState( ) != NETSTATE_SERVER )
		StatusBar->Tick ();		// [RH] moved this here
	level.Tick ();			// [RH] let the level tick

	// [BB] Some things like AMovingCamera rely on the AActor tid in the PostBeginPlay functions,
	// which are called by DThinker::RunThinkers (). The client only knows these tids once the
	// server send him a full update, i.e. CLIENT_GetConnectionState() == CTS_ACTIVE.
	// I have no idea if this has unwanted side effects. Has to be checked.
	if(( NETWORK_GetState( ) != NETSTATE_CLIENT ) || (CLIENT_GetConnectionState() == CTS_ACTIVE))
	{
		P_ClearEffectRegistry ();	// [rc4l] actors re-register during their Tick below
		// [Kaori-Chani] features/net-snapshot: scripts that waited for their activator's mirror
		// start here, before the thinkers run and ahead of the tic's end scan.
		zx::netsnapshot::RunEarlyCalls( );
		zx::netsnapshot::SolidAhead( );	// [Kaori-Chani] those a long frame walks up to
		zx::smartchase::Tick ();	// [Doruk-Aksoy] features/smart-chase
		{
			ZX_ZONE ("sim/thinkers"); // [rc4l] actors, scripts and lights in features/telemetry, which perf.ticprof reads too
			// [Kaori-Chani] features/net-snapshot: the thinkers' share of a tic, for the client's
			// ghostframe line, which reads it against the ghost frame's own cost.
			const zx::netsnapshot::CensusScope think( zx::netsnapshot::SNAPCENSUS_THINKERS );
			DThinker::RunThinkers ();
		}
		// [Doruk-Aksoy] features/tic-pain: each actor with a PainThreshold is judged once on all the damage the tic dealt it.
		zx::ticpain::EndOfTic ();
		// [Doruk-Aksoy] features/effects: every FUA_EFFECT record's tic, after the thinkers that spawned them.
		zx::effects::Tick ();
		// [MGOOOOOO] features/sticky: each stuck actor on its host where every mover left it, whatever order they thought in.
		zx::sticky::EndOfTic ();
	}

	// Don't do this stuff while in freeze mode.
	if ( !(level.flags2 & LEVEL2_FROZEN) )
	{
		for ( ulIdx = 0; ulIdx < MAXPLAYERS; ulIdx++ )
		{
			if (( playeringame[ulIdx] ) && ( players[ulIdx].pSkullBot ))
			{
				// Also, if they have an enemy, and can see it, update their known enemy position.
				if (( players[ulIdx].pSkullBot->m_ulPlayerEnemy != MAXPLAYERS ) && ( P_CheckSight( players[ulIdx].mo, players[players[ulIdx].pSkullBot->m_ulPlayerEnemy].mo, SF_SEEPASTBLOCKEVERYTHING )))
					players[ulIdx].pSkullBot->SetEnemyPosition( players[players[ulIdx].pSkullBot->m_ulPlayerEnemy].mo->x, players[players[ulIdx].pSkullBot->m_ulPlayerEnemy].mo->y, players[players[ulIdx].pSkullBot->m_ulPlayerEnemy].mo->z );

				// Now that all the players have moved to their final location for this tick,
				// we can properly aim at them.
				players[ulIdx].pSkullBot->HandleAiming( );
			}
		}

		{
			ZX_ZONE ("sim/specials"); // [rc4l] in features/telemetry, which perf.ticprof reads too
			P_UpdateSpecials ();
		}

		if ( NETWORK_GetState( ) != NETSTATE_SERVER )
		{
			// [Kaori-Chani] features/net-snapshot: the mirrors, which never tick and so never
			// register themselves, added to this tic's registry before the effects run.
			zx::netsnapshot::RegisterMirrorEffects( );
			{
				ZX_ZONE ("sim/effects"); // [rc4l] in features/telemetry, which perf.ticprof reads too
				// [Kaori-Chani] features/net-snapshot: the particle effects' share, which the
				// mirrors add to by carrying effects of their own.
				const zx::netsnapshot::CensusScope fx( zx::netsnapshot::SNAPCENSUS_EFFECTS );
				P_RunEffects ();	// [RH] Run particle effects
			}
		}
	}

	// for par times
	level.time++;
	level.maptime++;
	level.totaltime++;

	// [Doruk-Aksoy] features/acs-shaders: a client's shaders make up the tics it lost against the server.
	zx::acsshaders::FollowServerClock( );

	// Tick the team module. The handles returning dropped flags/skulls.
	if ( teamgame )
	{
		if ( NETWORK_InClientMode() == false )
		{
			TEAM_Tick( );
		}
	}
}
