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
// Filename: cl_main.cpp
//
// Description: Contains variables and routines related to the client portion
// of the program.
//
//-----------------------------------------------------------------------------

#include "networkheaders.h"
#include "mcp_bridge.h" // [rc4l] MCP_NetProf_Recv (no-op when the bridge is off)
#include "features/destructible/destructible.h"	// [Doruk-Aksoy] ApplySectorHealth, ApplyLineHealth
#include "features/line-specials/computation/automap_compute.h"	// [Doruk-Aksoy] automap styles

// [AK] Including "networkheaders.h" in Windows also includes <wingdi.h> which
// already defines OPAQUE. We need this constant for SVC2_FLASHSTEALTHMONSTER,
// so we must undefine it here.
#if defined( _WIN32 ) && defined( OPAQUE )
#undef OPAQUE
#endif // _WIN32 && OPAQUE

#include <cstdint>
#include <memory>
#include "a_action.h"
#include "a_sharedglobal.h"
#include "a_doomglobal.h"
#include "announcer.h"
#include "features/server-browser/browser.h"
#include "features/trnslate/trnslate.h"   // [Doruk-Aksoy] AddTranslationRange
#include "features/trnslate/computation/trnslate_compute.h"   // [Doruk-Aksoy] ComputeReadTranslationRange
#include "features/acs-parity/computation/acsparity_compute.h"   // [Doruk-Aksoy] ParticleSpawn
#include "features/server-hosting/zx_punchclient.h"
#include "features/continue/zx_continue.h"
#include "features/server-browser/computation/reconnect_compute.h"
#include "features/server-browser/computation/replyrouting_compute.h"
#include "features/server-browser/zx_joinserver.h" // [rc4l] a failed join lands in the browser
#include "features/server-hosting/zx_hosting.h" // [rc4l] admin on a server we started ourselves
#include "features/server-hosting/zx_reachprobe.h" // [rc4l] the cookie leg lands on this socket
#include "cl_commands.h"
#include "cl_demo.h"
#include "cl_statistics.h"
#include "features/fixed64/computation/angle_interp_compute.h"
#include "features/hitboxviz/hitboxviz.h"
#include "features/damage-taken/damagetaken.h"
#include "cooperative.h"
#include "doomerrors.h"
#include "doomtype.h"
#include "doomstat.h"
#include "d_player.h"
#include "g_game.h"
#include "gamemode.h"
#include "d_net.h"
#include "p_local.h"
#include "features/portals/portalcross.h"	// [Doruk-Aksoy] things made and put beside an actor through an interactive portal
#include "s_sound.h"
#include "gi.h"
#include "i_net.h"
#include "i_system.h"
#include "c_dispatch.h"
#include "st_stuff.h"
#include "m_argv.h"
#include "m_cheat.h"
#include "cl_main.h"
#include "unlagged.h"	// [Kaori-Chani] UNLAGGED_ForgetOwnPast
#include "features/identity/zx_identitynet.h"
#include "features/join-admission/joinadmission.h"
#include "p_effect.h"
#include "p_terrain.h"
#include "p_lnspec.h"
#include "possession.h"
#include "c_console.h"
#include "s_sndseq.h"
#include "version.h"
#include "p_acs.h"
#include "p_enemy.h"
#include "survival.h"
#include "v_palette.h"
#include "v_video.h"
#include "w_wad.h"
#include "deathmatch.h"
#include "duel.h"
#include "team.h"
#include "chat.h"
#include "announcer.h"
#include "network.h"
#include "sv_main.h"
#include "sbar.h"
#include "m_random.h"
#include "templates.h"
#include "stats.h"
#include "lastmanstanding.h"
#include "scoreboard.h"
#include "joinqueue.h"
#include "callvote.h"
#include "invasion.h"
#include "r_sky.h"
#include "r_data/r_translate.h"
#include "domination.h"
#include "p_3dmidtex.h"
#include "a_lightning.h"
#include "a_movingcamera.h"
#include "d_netinf.h"
#include "po_man.h"
#include "r_data/colormaps.h"
#include "r_main.h"
#include "network_enums.h"
#include "decallib.h"
#include "network/servercommands.h"
#include "am_map.h"
#include "menu/menu.h"
#include "v_text.h"
#include "maprotation.h"
#include "p_conversation.h"
#include "st_hud.h"
#include "voicechat.h"
#include "gameconfigfile.h"
#include "wi_stuff.h"

#include "features/fov-interp/fovcvar.h"
#include "features/save-settings/computation/cvarsave_compute.h"   // [MobiusU9B] ComputeMirrorsToOwnCVar
#include "features/decals/decals.h"   // [rc4l] ShootMark, the server's script decal
#include "features/latency/latency.h"   // [rc4l] latency/ counters
#include "features/net-protocol/lineflags.h"   // [rc4l] the line flags a server sends
#include "features/net-client/netclient.h"   // [rc4l] the packets applied, for the render copy
#include "features/sound-overlap/computation/sound_overlap_compute.h"	// [MGOOOOOO] ComputeNoStopSound
#include "features/net-client/computation/parseclock_compute.h"   // [Doruk-Aksoy] ComputePongTime
#include "features/net-client/rejoin.h"   // [rc4l] a player the map command sent back comes back playing
#include "features/reverse-gravity/reversegravity.h"	// [MGOOOOOO] Reversed, the reverse gravity gate
#include "features/net-webrtc/zx_webrtc.h"   // [rc4l] a browser's connection to the server it left is closed
#include "features/net-client/computation/packetheader_compute.h"   // [rc4l] a stray packet dropped, not stored
#include "features/net-client/computation/copypacket_compute.h"   // [Doruk-Aksoy] a packet of sounds alone takes no fill
#include "features/telemetry/telemetry.h"   // [Doruk-Aksoy] ZX_COUNT of the packets that took no fill
#include "features/net-client/computation/movedrain_compute.h"   // [rc4l] the move buffers' drain
#include "features/handoff/seam.h"   // [rc4l] ZX_SEAM, where the netcode runs
#include "features/sound-amplify/computation/sound_amplify_compute.h"   // [Doruk-Aksoy] a sound command's volume byte
#include "features/decorate-uzdoom/computation/actionparams_compute.h"   // [Doruk-Aksoy] A_SoundPitch's and startTime's wire values
#include "features/acs-setmusicvolume/computation/musicvolume_compute.h"   // [Doruk-Aksoy] FuaSetMusicVolume's factor
#include "features/burrow/burrow.h"   // [MGOOOOOO] FuaThingBurrow's run
#include "features/sticky/sticky.h"   // [MGOOOOOO] FuaThingStick's stick
#include "features/attach-light/attachlight.h"   // [Doruk-Aksoy] FuaThingUserLight's light
#include "features/change-model/changemodel.h"   // [Doruk-Aksoy] FuaThingModelData's and FuaPlayerItemModelData's models
#include "features/attach-light/computation/attachlight_compute.h"
#include "features/acs-shaders/acsshaders.h"   // [Doruk-Aksoy] FuaSetShaderEnabled and FuaSetShaderUniform
#include "features/view-fog/viewfog.h"   // [Doruk-Aksoy] FuaSetViewFog
#include "features/actormaterials/actormaterials.h"   // [Doruk-Aksoy] FuaSetActorMaterial and FuaSetActorUniform
#include "features/net-client/computation/serverfloor_compute.h"   // [Doruk-Aksoy] ComputeServerHeldFloorZ
#include "features/net-replication/computation/actorstate_compute.h"   // [Doruk-Aksoy] ComputeClientAppliedFlags
#include "features/dev-mode/devmode.h"   // [rc4l] the server's sv_cheats opens or closes the dev-mode gate
#include "features/net-protocol/testfaults.h"   // [Kaori-Chani] DropReceivedPacketForTest
#include "features/net-snapshot/apply.h"   // [Kaori-Chani] the client's side of the snapshot
#include "features/net-snapshot/localpred.h"   // [Kaori-Chani] the local block and its census
#include "features/net-snapshot/entities.h"   // [Kaori-Chani] the map frame and the stamps
#include "features/net-snapshot/ghostactor.h"   // [Kaori-Chani] the ghost table
#include "features/net-snapshot/computation/watchplay_compute.h"   // [Kaori-Chani] SnapWatchView
#include "features/net-snapshot/movers.h"   // [Kaori-Chani] MoverSetServerGate, for SnapMoverGate
#include "features/net-snapshot/capture.h"   // [Kaori-Chani] TracePlaneWrite
#include "features/net-snapshot/polyobj.h"   // [Kaori-Chani] OwnsPoly, PolyCountSuppressed
#include "features/blockmap-filter/cellarrays.h"   // [Doruk-Aksoy] zx::cells::Refresh
#include "d_dehacked.h"   // [Doruk-Aksoy] DEH_FrameByNumber, for frames sent by DeHackEd number
#include "features/acs-parity/computation/acsolder_compute.h"   // [Doruk-Aksoy] ComputeHudLogColour
#include "features/hudmsg-layers/hudlayers.h"   // [Doruk-Aksoy] the HudMessage layer a server's type names
#include "features/decorate-uzdoom/mugshot.h"   // [Doruk-Aksoy] the mugshot state a server sends
#include "features/acs-player-fields/playerfields.h"   // [Doruk-Aksoy] a pawn field a server sends
#include "features/actor-refs/actorrefs.h"	// [Doruk-Aksoy] GivenTid
#include "features/actor-refs/netrefs.h"	// [Doruk-Aksoy] TakeNetRefs, TakePlayerBody
#include "features/actor-refs/computation/netrefs_compute.h"	// [Doruk-Aksoy] ComputeNetRefsFromWire, ComputeLineFromWire
#include "computation/psprite_overlay_compute.h"   // [Doruk-Aksoy] whose state line an overlay command takes
#include "features/wadreload/zx_wadreload.h"   // [Doruk-Aksoy] a typed connect restarts to leave the stock extras behind
#include "features/portals/portals.h"   // [Doruk-Aksoy] P_SetLinePortalDestination

// [rc4l] fov-interp: the player's chosen FOV, restored on respawn.
EXTERN_CVAR (Float, fov)

//*****************************************************************************
//	MISC CRAP THAT SHOULDN'T BE HERE BUT HAS TO BE BECAUSE OF SLOPPY CODING

//void	ChangeSpy (bool forward);
int		D_PlayerClassToInt (const char *classname);
bool	P_OldAdjustFloorCeil (AActor *thing);
void	ClientObituary (AActor *self, AActor *inflictor, AActor *attacker, int dmgflags, FName MeansOfDeath);
void	P_CrouchMove(player_t * player, int direction);
extern	bool	SpawningMapThing;
extern FILE *Logfile;
void	D_ErrorCleanup ();
extern bool FriendlyFire;
extern const AInventory *SendItemUse;
DECLARE_ACTION(A_RestoreSpecialPosition)

EXTERN_CVAR( Bool, telezoom )
EXTERN_CVAR( Bool, sv_cheats )
EXTERN_CVAR( Int, cl_bloodtype )
EXTERN_CVAR( Int, cl_pufftype )
EXTERN_CVAR( String, playerclass )
EXTERN_CVAR( Int, am_cheat )
EXTERN_CVAR( Bool, cl_oldfreelooklimit )
EXTERN_CVAR( Float, turbo )
EXTERN_CVAR( Float, sv_gravity )
EXTERN_CVAR( Float, sv_aircontrol )
EXTERN_CVAR( Int, cl_ticsperupdate )
EXTERN_CVAR( String, name )
EXTERN_CVAR( Bool, cl_telespy )
EXTERN_CVAR( Bool, sv_unlimited_pickup )

//*****************************************************************************
//	STRUCTURES

// [rc4l] Ported from zandronum@93c67c50fda92df93907d9fe1cf67e12857f8e89, zandronum@43098555ff613adecf40bd1708a218298af6e5ed, zandronum@d04a70a98f3cc11f9ba6e05b61f5a35b4b016c06 and zandronum@1c0614e08d1053a084be625d57777a84cb138173: each player's movement commands of one kind held until a tic runs them, which CLIENT_TickCommandBuffers drains by ComputeMoveDrainOrder.
struct CommandBuffer
{
	TArray<std::shared_ptr<ServerCommands::BaseServerCommand>> cmds;
	unsigned int numConsistentArrivals;
	int lastArrivalTick;

	// [AK] A toggle for when buffered commands need to be executed.
	static bool executeBufferedCMDs;

	CommandBuffer( void ) { Reset( ); }

	// [rc4l] Holds the command when ComputeBuffersCommand says it waits, and says whether it did.
	template <class Command>
	bool BufferIfNecessary( const Command &command )
	{
		const bool mustBuffer = zx::netclient::ComputeBuffersCommand( executeBufferedCMDs, CLIENT_UsingCommandBuffers( ));

		if ( mustBuffer )
		{
			cmds.Push( std::make_shared<Command>( command ));
			lastArrivalTick = gametic;
		}

		return mustBuffer;
	}

	void Reset( void )
	{
		cmds.Clear( );
		numConsistentArrivals = 0;
		lastArrivalTick = 0;
	}
};

bool CommandBuffer::executeBufferedCMDs = false;

//*****************************************************************************
//	CONSOLE COMMANDS/VARIABLES

#ifdef	_DEBUG
CVAR( Bool, cl_emulatepacketloss, false, 0 )
#endif
// [BB]
CVAR( Bool, cl_connectsound, true, CVAR_ARCHIVE )
CVAR( Bool, cl_showwarnings, false, CVAR_ARCHIVE )

// [Leo] Show how many packets we missed when we experience packet loss.
CVAR( Bool, cl_showpacketloss, false, CVAR_ARCHIVE )

// [AK] Prevents the server's settings from being discard when the client disconnects.
CVAR( Bool, cl_keepserversettings, false, CVAR_ARCHIVE | CVAR_DEBUGONLY )

// [JS] Always makes us ready when we are in intermission.
CVAR( Bool, cl_autoready, false, CVAR_ARCHIVE )

// [AK] Buffers incoming commands that control a player's movement, so that they move more smoothly.
// [rc4l] A dev-mode A/B switch, where upstream's debug-only flag leaves a release build unable to turn it off.
CUSTOM_CVAR( Bool, cl_buffercommands, true, CVAR_NOSETBYACS | CVAR_FUA_DEV_MODE )
{
	if ( self == false )
		CLIENT_ResetAllCommandBuffers( );

	// [AK] Mark if the command buffers are being used while recording a demo.
	if (( NETWORK_GetState( ) == NETSTATE_CLIENT ) && ( CLIENTDEMO_IsRecording( )))
		CLIENTDEMO_WriteUseCommandBuffer( self );
}


// [AK] Restores the old mouse behaviour from Skulltag.
CVAR( Bool, cl_useskulltagmouse, false, CVAR_GLOBALCONFIG | CVAR_ARCHIVE )

// [AK] Let the user send backup copies of old commands, in case of packet loss.
CUSTOM_CVAR( Int, cl_backupcommands, 0, CVAR_ARCHIVE )
{
	if ( self < 0 )
		self = 0;

	if ( self > MAX_BACKUP_COMMANDS - 1 )
		self = MAX_BACKUP_COMMANDS - 1;

	CLIENT_ClearBackupCommands( );
}

//*****************************************************************************
//	PROTOTYPES

// Player functions.
// [BB] Does not work with the latest ZDoom changes. Check if it's still necessary.
//static	void	client_SetPlayerPieces( BYTESTREAM_s *pByteStream );

// Game commands.
static	void	client_SetGameMode( BYTESTREAM_s *pByteStream );
static	void	client_SetGameSkill( BYTESTREAM_s *pByteStream );
static	void	client_SetGameDMFlags( BYTESTREAM_s *pByteStream );
static	void	client_SetGameModeLimits( BYTESTREAM_s *pByteStream );
static	void	client_SetGameEndLevelDelay( BYTESTREAM_s *pByteStream );
static	void	client_SetGameModeState( BYTESTREAM_s *pByteStream );
static	void	client_SetDuelNumDuels( BYTESTREAM_s *pByteStream );
static	void	client_SetLMSSpectatorSettings( BYTESTREAM_s *pByteStream );
static	void	client_SetLMSAllowedWeapons( BYTESTREAM_s *pByteStream );
static	void	client_SetInvasionNumMonstersLeft( BYTESTREAM_s *pByteStream );
static	void	client_SetInvasionWave( BYTESTREAM_s *pByteStream );
static	void	client_SetSimpleCTFSTMode( BYTESTREAM_s *pByteStream );
static	void	client_DoPossessionArtifactPickedUp( BYTESTREAM_s *pByteStream );
static	void	client_DoPossessionArtifactDropped( BYTESTREAM_s *pByteStream );
static	void	client_DoGameModeFight( BYTESTREAM_s *pByteStream );
static	void	client_DoGameModeCountdown( BYTESTREAM_s *pByteStream );
static	void	client_DoGameModeWinSequence( BYTESTREAM_s *pByteStream );

// Team commands.
static	void	client_SetTeamScore( BYTESTREAM_s *pByteStream );
static	void	client_SetTeamReturnTicks( BYTESTREAM_s *pByteStream );
static	void	client_TeamItemReturned( BYTESTREAM_s *byteStream );
static	void	client_TeamItemDropped( BYTESTREAM_s *byteStream );

// Vote commands.
static	void	client_CallVote( BYTESTREAM_s *pByteStream );
static	void	client_PlayerVote( BYTESTREAM_s *pByteStream );
static	void	client_VoteEnded( BYTESTREAM_s *pByteStream );
static	void	client_ClearVote( BYTESTREAM_s *pByteStream );

// Inventory commands.
static	void	client_GiveInventory( BYTESTREAM_s *pByteStream, bool bUseExtra = false );
static	void	client_TakeInventory( BYTESTREAM_s *pByteStream );
static	void	client_GivePowerup( BYTESTREAM_s *pByteStream );
static	void	client_DoInventoryPickup( BYTESTREAM_s *pByteStream );
static	void	client_DestroyAllInventory( BYTESTREAM_s *pByteStream );
static	void	client_SetInventoryIcon( BYTESTREAM_s *pByteStream );

// Door commands.
static	void	client_DoDoor( BYTESTREAM_s *pByteStream );
static	void	client_DestroyDoor( BYTESTREAM_s *pByteStream );
static	void	client_ChangeDoorDirection( BYTESTREAM_s *pByteStream );

// Floor commands.
static	void	client_DoFloor( BYTESTREAM_s *pByteStream );
static	void	client_DestroyFloor( BYTESTREAM_s *pByteStream );
static	void	client_ChangeFloorDirection( BYTESTREAM_s *pByteStream );
static	void	client_ChangeFloorType( BYTESTREAM_s *pByteStream );
static	void	client_ChangeFloorDestDist( BYTESTREAM_s *pByteStream );
static	void	client_StartFloorSound( BYTESTREAM_s *pByteStream );
static	void	client_BuildStair( BYTESTREAM_s *pByteStream );

// Ceiling commands.
static	void	client_DoCeiling( BYTESTREAM_s *pByteStream );
static	void	client_DestroyCeiling( BYTESTREAM_s *pByteStream );
static	void	client_ChangeCeilingDirection( BYTESTREAM_s *pByteStream );
static	void	client_ChangeCeilingSpeed( BYTESTREAM_s *pByteStream );
static	void	client_PlayCeilingSound( BYTESTREAM_s *pByteStream );

// Plat commands.
static	void	client_DoPlat( BYTESTREAM_s *pByteStream );
static	void	client_DestroyPlat( BYTESTREAM_s *pByteStream );
static	void	client_ChangePlatStatus( BYTESTREAM_s *pByteStream );
static	void	client_PlayPlatSound( BYTESTREAM_s *pByteStream );

// Elevator commands.
static	void	client_DoElevator( BYTESTREAM_s *pByteStream );
static	void	client_DestroyElevator( BYTESTREAM_s *pByteStream );
static	void	client_StartElevatorSound( BYTESTREAM_s *pByteStream );

// Pillar commands.
static	void	client_DoPillar( BYTESTREAM_s *pByteStream );
static	void	client_DestroyPillar( BYTESTREAM_s *pByteStream );

// Waggle commands.
static	void	client_DoWaggle( BYTESTREAM_s *pByteStream );
static	void	client_DestroyWaggle( BYTESTREAM_s *pByteStream );
static	void	client_UpdateWaggle( BYTESTREAM_s *pByteStream );

// Rotate poly commands.
static	void	client_DoRotatePoly( BYTESTREAM_s *pByteStream );
static	void	client_DestroyRotatePoly( BYTESTREAM_s *pByteStream );

// Move poly commands.
static	void	client_DoMovePoly( BYTESTREAM_s *pByteStream );
static	void	client_DestroyMovePoly( BYTESTREAM_s *pByteStream );

// Poly door commands.
static	void	client_DoPolyDoor( BYTESTREAM_s *pByteStream );
static	void	client_DestroyPolyDoor( BYTESTREAM_s *pByteStream );
static	void	client_SetPolyDoorSpeedPosition( BYTESTREAM_s *pByteStream );
static  void	client_SetPolyDoorSpeedRotation( BYTESTREAM_s *pByteStream );

// Generic polyobject commands.
static	void	client_PlayPolyobjSound( BYTESTREAM_s *pByteStream );
static	void	client_StopPolyobjSound( BYTESTREAM_s *pByteStream );
static	void	client_SetPolyobjPosition( BYTESTREAM_s *pByteStream );
static	void	client_SetPolyobjRotation( BYTESTREAM_s *pByteStream );

// Miscellaneous commands.
static	void	client_EarthQuake( BYTESTREAM_s *pByteStream );
static	void	client_SetScroller( BYTESTREAM_s *pByteStream );
static	void	client_SetWallScroller( BYTESTREAM_s *pByteStream );
static	void	client_DoFlashFader( BYTESTREAM_s *pByteStream );
static	void	client_GenericCheat( BYTESTREAM_s *pByteStream );
static	void	client_SetCameraToTexture( BYTESTREAM_s *pByteStream );
static	void	client_CreateTranslation( BYTESTREAM_s *pByteStream );
static	void	client_DoPusher( BYTESTREAM_s *pByteStream );
static	void	client_AdjustPusher( BYTESTREAM_s *pByteStream );

//*****************************************************************************
//	VARIABLES

// Local network buffer for the client.
static	NETBUFFER_s			g_LocalBuffer;

// The address of the server we're connected to or trying to connect to.
static	NETADDRESS_s		g_AddressServer;

// The address of the last server we tried to connect to/we're connected to.
static	NETADDRESS_s		g_AddressLastConnected;

// Last time we heard from the server.
static	ULONG				g_ulLastServerTick;

// State of the client's connection to the server.
static	CONNECTIONSTATE_e	g_ConnectionState;

// Have we heard from the server recently?
static	bool				g_bServerLagging;

// What's the time of the last message the server got from us?
static	bool				g_bClientLagging;

// [BB] Are we currently receiving a full update?
static	bool				g_bFullUpdateIncomplete = false;

// [BB] Time we received the end of the last full update from the server.
static ULONG				g_ulEndFullUpdateTic = 0;

// [AK] The time when we first entered the game.
static	ULONG				g_ulFirstSpawnedTic = 0;

// Used for item respawning client-side.
static	FRandom				g_RestorePositionSeed( "ClientRestorePos" );

// Is it okay to send user info, or is that currently disabled?
static	bool				g_bAllowSendingOfUserInfo = true;

// The name of the map we need to authenticate.
static	char				g_szMapName[9];

// Last console player update tick.
static	ULONG				g_ulLastConsolePlayerUpdateTick;

// This is how many ticks left before we try again to connect to the server,
// request a snapshot, etc.
static	ULONG				g_ulRetryTicks;

// The "message of the day" string. Display it when we're done receiving
// our snapshot.
static	FString				g_MOTD;

// Is the client module parsing a packet?
static	bool				g_bIsParsingPacket;

// This contains the last PACKET_BUFFER_SIZE packets we've received.
static	PACKETBUFFER_s		g_ReceivedPacketBuffer;

// This is the start position of each packet within that buffer.
static	LONG				g_lPacketBeginning[PACKET_BUFFER_SIZE];

// This is the sequences of the last PACKET_BUFFER_SIZE packets we've received.
static	LONG				g_lPacketSequence[PACKET_BUFFER_SIZE];

// This is the  size of the last PACKET_BUFFER_SIZE packets we've received.
static	LONG				g_lPacketSize[PACKET_BUFFER_SIZE];

// This is the index of the incoming packet.
// [rc4l] Wide enough for every slot, where a BYTE wrapped at 256 and the ring kept an eighth of what it holds.
static	ULONG				g_ulPacketNum;

// This is the current position in the received packet buffer.
static	LONG				g_lCurrentPosition;

// This is the sequence of the last packet we parsed.
static	LONG				g_lLastParsedSequence;

// This is the highest sequence of any packet we've received.
static	LONG				g_lHighestReceivedSequence;

// [Kaori-Chani] Each stored packet's arrival, and whether an earlier one was missing then.
static	unsigned int		g_ulPacketArrivalMS[PACKET_BUFFER_SIZE];
static	bool				g_bPacketWaits[PACKET_BUFFER_SIZE];

// [Kaori-Chani] The slot CLIENT_GetNextPacket last returned.
static	ULONG				g_ulNextPacketSlot;

// [Kaori-Chani] The hold report's window, and the reliable packet being parsed: whether it
// waited for an earlier one, and how long.
static	zx::netclient::ReliableHoldWindow	g_ReliableHolds;
static	bool				g_bParsingReliable = false;
// [Doruk-Aksoy] Whether CLIENT_EndTick leaves its packet for CLIENT_SendTicPacket, as a threaded client's take-back does.
static	bool				g_bTicSendHeld = false;
static	bool				g_bParseWaited = false;
static	unsigned int		g_ulParseWaitedMS = 0;

// [Kaori-Chani] The drain starts parsing the packet in g_ulNextPacketSlot, which the report times.
static void client_BeginReliableParse( void )
{
	g_bParseWaited = g_bPacketWaits[g_ulNextPacketSlot];
	g_ulParseWaitedMS = zx::netclient::ComputeWaitedMS( g_bParseWaited,
		g_ulPacketArrivalMS[g_ulNextPacketSlot], zx::netclient::ParseClockMS( ));
	g_bParsingReliable = true;
	zx::netclient::ComputeNotePacketParsed( g_ReliableHolds, g_bParseWaited, g_ulParseWaitedMS );
}

// [Kaori-Chani] A sound command parsed, which the report counts when a reliable packet carries it.
static void client_NoteHeldSound( zx::netclient::HeldSoundKind kind )
{
	zx::netclient::ComputeNoteHeldSound( g_ReliableHolds, kind, g_bParsingReliable,
		g_bParseWaited, g_ulParseWaitedMS );
}

// Delay for sending a request missing packets.
static	LONG				g_lMissingPacketTicks;

// [Kaori-Chani] features/net-snapshot: the reliable sequence the server has announced, and how
// many tail requests have gone out since the count was last read.
static	LONG				g_lAnnouncedSequence = -1;
// [Kaori-Chani] The previous call's announcement, which the check acts on: a tic's grace
// for a packet that is merely reordered.
static	LONG				g_lAnnouncedReady = -1;
static	unsigned int		g_ulTailRequested = 0;
// [Kaori-Chani] Sequences past the announced one that a tail request may ask for at once.
#define	SNAP_TAIL_WINDOW	64

// Debugging variables.
static	LONG				g_lLastCmd;

// [CK] The most up-to-date server gametic.
static	int					g_lLatestServerGametic = 0;

// Offset from the server gametic caused by cl_ticsperupdate.
static	int					g_ServerGameticOffset;

// [TP] Client's understanding of the account names of players.
static FString				g_PlayerAccountNames[MAXPLAYERS];

// [TP] Do we have RCON access to the server?
static	bool				g_HasRCONAccess = false;

// [AK] We are in the process of gaining RCON access to the server.
static  bool				g_GainingRCONAccess = false;

// [AK] A collection of all buffered commands that handle a player's movement.
static	CommandBuffer		g_BufferedMoveCMDs[MAXPLAYERS];
static	CommandBuffer		g_BufferedExtraDataCMDs[MAXPLAYERS];

//*****************************************************************************
//	FUNCTIONS

//*****************************************************************************
//
void CLIENT_ClearAllPlayers( void )
{
	for ( ULONG ulIdx = 0; ulIdx < MAXPLAYERS; ++ulIdx )
	{
		playeringame[ulIdx] = false;

		// Zero out all the player information.
		PLAYER_ResetPlayerData( &players[ulIdx] );

		// [AK] Clear out saved chat messages from the players.
		CHAT_ClearChatMessages( ulIdx );

		// [AK] Delete this player's VoIP channel if it exists.
		VOIPController::GetInstance( ).RemoveVoIPChannel( ulIdx );
	}

	// [AK] Reset all command buffers.
	CLIENT_ResetAllCommandBuffers( );

	// [AK] Also clear out saved chat messages from the server.
	CHAT_ClearChatMessages( MAXPLAYERS );
}

//*****************************************************************************
//
void CLIENT_ResetAllCommandBuffers( void )
{
	for ( unsigned int i = 0; i < MAXPLAYERS; i++ )
		CLIENT_ResetPlayerCommandBuffers( i );
}

//*****************************************************************************
//
void CLIENT_ResetPlayerCommandBuffers( unsigned int player )
{
	if ( player < MAXPLAYERS )
	{
		g_BufferedMoveCMDs[player].Reset( );
		g_BufferedExtraDataCMDs[player].Reset( );
	}
}

//*****************************************************************************
//
// [rc4l] Runs up to two of each playing player's buffered commands of one kind, in ComputeMoveDrainOrder's order.
static void client_DrainCommandBuffers( CommandBuffer ( &buffers )[MAXPLAYERS] )
{
	std::vector<zx::netclient::MoveDrainPlayer> drain( MAXPLAYERS, zx::netclient::MoveDrainPlayer{ false, 0, 0 } );

	// [AK] Check if we received each player's command during this tick to see if they're arriving consistently on our end.
	for ( unsigned int i = 0; i < MAXPLAYERS; i++ )
	{
		if (( playeringame[i] == false ) || ( players[i].bSpectating ))
			continue;

		CommandBuffer &buffer = buffers[i];
		buffer.numConsistentArrivals = zx::netclient::ComputeConsistentArrivals( buffer.numConsistentArrivals, buffer.lastArrivalTick, gametic );
		drain[i] = zx::netclient::MoveDrainPlayer{ true, buffer.cmds.Size( ), buffer.numConsistentArrivals };
	}

	// [AK] We may execute up to two commands per player, per tick.
	for ( int player : zx::netclient::ComputeMoveDrainOrder( drain, TICRATE ))
	{
		buffers[player].cmds[0]->Execute( );
		buffers[player].cmds.Delete( 0 );
	}
}

//*****************************************************************************
//
void CLIENT_LimitProtectedCVARs( void )
{
	if ( turbo > 100.f )
		turbo = 100.f;
}

//*****************************************************************************
//
static void client_ResetValuesOnConnection( void )
{
	UCVarValue Val;

	// [Doruk-Aksoy] features/join-admission: the last server's cookie is none of this one's.
	zx::joinadmission::ClientForgetCookie( );

	// [AK] Reset the map rotation before we connect to the server.
	MAPROTATION_Construct( );

	// Make sure cheats are off.
	Val.Bool = false;
	sv_cheats.ForceSet( Val, CVAR_Bool );
	zx::devmode::Refresh();
	am_cheat = 0;

	// Make sure our visibility is normal.
	R_SetVisibility( 8.0f );

	// [Kaori-Chani] features/net-snapshot: a new server may count map stamps and resets from 1
	// again.
	zx::netsnapshot::ResetMapStamp( );
	zx::netsnapshot::MoverForgetResetCount( );
}

//*****************************************************************************
//
void CLIENT_Construct( void )
{
	const char	*pszPort;
	const char	*pszIPAddress;
	const char	*pszDemoName;
	USHORT		usPort;

	// Start off as being disconnected.
	g_ConnectionState = CTS_DISCONNECTED;
	g_ulRetryTicks = 0;

	// Check if the user wants to use an alternate port for the server.
	pszPort = Args->CheckValue( "-port" );
    if ( pszPort )
    {
       usPort = atoi( pszPort );
       Printf( PRINT_HIGH, "Connecting using alternate port %i.\n", usPort );
    }
	else 
	   usPort = DEFAULT_CLIENT_PORT;

	// Set up a socket and network message buffer.
	NETWORK_Construct( usPort, true );

	// [rc4l] A restart (wad_reload) constructs the client again without destructing it, so the buffer the last start made is freed first.
	g_LocalBuffer.Free( );
	g_LocalBuffer.Init( MAX_UDP_PACKET * 8, BUFFERTYPE_WRITE );

	// Initialize the stored packets buffer.
	g_ReceivedPacketBuffer.lMaxSize = MAX_UDP_PACKET * PACKET_BUFFER_SIZE;
	memset( g_ReceivedPacketBuffer.abData, 0, MAX_UDP_PACKET * PACKET_BUFFER_SIZE );

	// Connect to a server right off the bat.
    pszIPAddress = Args->CheckValue( "-connect" );
    if ( pszIPAddress )
    {
		// Convert the given IP string into our server address.
		g_AddressServer.LoadFromString( pszIPAddress );

		// If the user didn't specify a port, use the default one.
		if ( g_AddressServer.usPort == 0 )
			g_AddressServer.SetPort( DEFAULT_SERVER_PORT );

		// If we try to reconnect, use this address.
		g_AddressLastConnected = g_AddressServer;

		// Put us in a "connection attempt" state.
		g_ConnectionState = CTS_ATTEMPTINGCONNECTION;

		// Put the game in client mode.
		NETWORK_SetState( NETSTATE_CLIENT );

		client_ResetValuesOnConnection();

		CLIENT_ClearAllPlayers();

		// [rc4l] A link's connect fails back into the server browser and asks to play when it lands.
		if ( const char *pszLink = Args->CheckValue( "-joinlink" ))
			zx::NoteLinkJoinStarted( pszLink );

		// If we've elected to record a demo, begin that process now.
		pszDemoName = Args->CheckValue( "-record" );
		if ( pszDemoName )
			CLIENTDEMO_BeginRecording( pszDemoName );
    }
	// User didn't specify an IP to connect to, so don't try to connect to anything.
	else
		g_ConnectionState = CTS_DISCONNECTED;

	g_MOTD = "";
	g_bIsParsingPacket = false;

	// Call CLIENT_Destruct() when Skulltag closes.
	atterm( CLIENT_Destruct );
}

//*****************************************************************************
//
void CLIENT_Destruct( void )
{
	// [BC] Tell the server we're leaving the game.
	if ( NETWORK_GetState( ) == NETSTATE_CLIENT )
		CLIENT_QuitNetworkGame( NULL );

	// Free our local buffer.
	g_LocalBuffer.Free();
}

//*****************************************************************************
//
void CLIENT_Tick( void )
{
	// Determine what to do based on our connection state.
	switch ( g_ConnectionState )
	{
	// Just chillin' at the full console. Nothing to do.
	case CTS_DISCONNECTED:

		break;
	// At the fullconsole, attempting to connect to a server.
	case CTS_ATTEMPTINGCONNECTION:

		// If we're not connected to a server, and have an IP specified, try to connect.
		if ( g_AddressServer.IsSet() )
			CLIENT_AttemptConnection( );
		break;
	// A connection has been established with the server; now authenticate the level.
	case CTS_ATTEMPTINGAUTHENTICATION:

		CLIENT_AttemptAuthentication( g_szMapName );
		break;
	// The level has been authenticated. Request level data and send user info.
	case CTS_REQUESTINGSNAPSHOT:

		// Send data request and userinfo.
		CLIENT_RequestSnapshot( );
		break;

	// [BB] We started receiving the snapshot. Make sure that we don't wait
	// for it forever to finish, if the packet with the end of the snapshot
	// was dropped and the server had no reason to send more packets.
	case CTS_RECEIVINGSNAPSHOT:
		if ( g_ulRetryTicks )
		{
			g_ulRetryTicks--;
			break;
		}

		g_ulRetryTicks = GAMESTATE_RESEND_TIME;

		// [BB] This will cause the server to send another reliable packet.
		// This way, we notice whether we are missing the latest packets
		// from the server.
		CLIENTCOMMANDS_SetStatus( );

		break;

	case CTS_ACTIVE:

		// [AK] Execute any buffered commands, if possible.
		CLIENT_TickCommandBuffers( );
		// [MGOOOOOO] features/net-snapshot: and where the packets just read have everyone else.
		zx::netsnapshot::PlaceCopies( );
		break;

	default:

		break;
	}
}

//*****************************************************************************
//
// [rc4l] Whether moves wait in the buffers, by ComputeUsesCommandBuffers, where upstream repeats the rule at each caller.
bool CLIENT_UsingCommandBuffers( void )
{
	return zx::netclient::ComputeUsesCommandBuffers( CLIENTDEMO_IsPlaying( ), CLIENTDEMO_IsUsingCommandBuffers( ), cl_buffercommands );
}

//*****************************************************************************
//
void CLIENT_TickCommandBuffers( void )
{
	// [Kaori-Chani] features/net-snapshot: the players' records, played by the same rule.
	zx::netsnapshot::PlayTic( CLIENT_UsingCommandBuffers( ) && ( gamestate == GS_LEVEL ));

	// [AK] This should only work while in a level.
	if (( CLIENT_UsingCommandBuffers( )) && ( gamestate == GS_LEVEL ))
	{
		CommandBuffer::executeBufferedCMDs = true;

		for ( unsigned int i = 0; i < MAXPLAYERS; i++ )
		{
			if (( playeringame[i] == false ) || ( players[i].bSpectating ))
				continue;

			// [AK] Save their current position and angle now to ensure
			// the best possible smoothness during interpolation.
			if ( players[i].mo != nullptr )
			{
				players[i].mo->PrevX = players[i].mo->x;
				players[i].mo->PrevY = players[i].mo->y;
				players[i].mo->PrevZ = players[i].mo->z;
				players[i].mo->PrevAngle = players[i].mo->angle;
			}
		}

		// [Kaori-Chani] features/net-snapshot: and where this tic shows those played by records.
		zx::netsnapshot::PlacePlayed( );

		client_DrainCommandBuffers( g_BufferedMoveCMDs );
		client_DrainCommandBuffers( g_BufferedExtraDataCMDs );

		CommandBuffer::executeBufferedCMDs = false;
	}
}

//*****************************************************************************
//
void CLIENT_EndTick( void )
{
	// Take in account cl_ticsperupdate the next time we send a movement command.
	if ( g_ServerGameticOffset < cl_ticsperupdate - 1 )
		g_ServerGameticOffset++;

	// [TP] Do we want to change our weapon or use an item or something like that?
	if ( SendItemUse )
	{
		// Why did ZDoom make SendItemUse const? That's just stupid.
		AInventory* item = const_cast<AInventory*>( SendItemUse );

		if ( item == (AInventory*)1 )
			CLIENTCOMMANDS_RequestInventoryUseAll();
		else if ( SendItemUse->IsKindOf( RUNTIME_CLASS( AWeapon ) ) )
			players[consoleplayer].mo->UseInventory( item );
		else
			CLIENTCOMMANDS_RequestInventoryUse( item );

		SendItemUse = NULL;
	}

	// [Doruk-Aksoy] A threaded client's take-back holds it for the next tic's start, so the take-back parse's acks ride it.
	if ( g_bTicSendHeld == false )
		CLIENT_SendTicPacket( );
}

//*****************************************************************************
//
void CLIENT_HoldTicSend( bool bHold )
{
	g_bTicSendHeld = bHold;
}

//*****************************************************************************
//
void CLIENT_SendTicPacket( void )
{
	// If there's any data in our packet, send it to the server.
	if ( g_LocalBuffer.CalcSize() > 0 )
		CLIENT_SendServerPacket( );
}

//*****************************************************************************
//*****************************************************************************
//
CONNECTIONSTATE_e CLIENT_GetConnectionState( void )
{
	return ( g_ConnectionState );
}

//*****************************************************************************
//
void CLIENT_SetConnectionState( CONNECTIONSTATE_e State )
{
	UCVarValue	Val;

	g_ConnectionState = State;
	switch ( g_ConnectionState )
	{
	case CTS_RECEIVINGSNAPSHOT:

		Val.Bool = false;
		cooperative.ForceSet( Val, CVAR_Bool );
		survival.ForceSet( Val, CVAR_Bool );
		invasion.ForceSet( Val, CVAR_Bool );

		deathmatch.ForceSet( Val, CVAR_Bool );
		teamplay.ForceSet( Val, CVAR_Bool );
		duel.ForceSet( Val, CVAR_Bool );
		terminator.ForceSet( Val, CVAR_Bool );
		lastmanstanding.ForceSet( Val, CVAR_Bool );
		teamlms.ForceSet( Val, CVAR_Bool );
		possession.ForceSet( Val, CVAR_Bool );
		teampossession.ForceSet( Val, CVAR_Bool );
		domination.ForceSet( Val, CVAR_Bool );

		teamgame.ForceSet( Val, CVAR_Bool );
		ctf.ForceSet( Val, CVAR_Bool );
		oneflagctf.ForceSet( Val, CVAR_Bool );
		skulltag.ForceSet( Val, CVAR_Bool );

		sv_cheats.ForceSet( Val, CVAR_Bool );
		zx::devmode::Refresh();

		Val.Int = false;
		dmflags.ForceSet( Val, CVAR_Int );
		dmflags2.ForceSet( Val, CVAR_Int );
		compatflags.ForceSet( Val, CVAR_Int );

		gameskill.ForceSet( Val, CVAR_Int );
		botskill.ForceSet( Val, CVAR_Int );

		fraglimit.ForceSet( Val, CVAR_Int );
		timelimit.ForceSet( Val, CVAR_Int );
		pointlimit.ForceSet( Val, CVAR_Int );
		duellimit.ForceSet( Val, CVAR_Int );
		winlimit.ForceSet( Val, CVAR_Int );
		wavelimit.ForceSet( Val, CVAR_Int );
		break;
	default:
		break;
	}
}

//*****************************************************************************
//
NETBUFFER_s *CLIENT_GetLocalBuffer( void )
{
	return ( &g_LocalBuffer );
}

//*****************************************************************************
//
ULONG CLIENT_GetLastServerTick( void )
{
	return ( g_ulLastServerTick );
}

//*****************************************************************************
//
void CLIENT_SetLastServerTick( ULONG ulTick )
{
	g_ulLastServerTick = ulTick;
}

//*****************************************************************************
//
ULONG CLIENT_GetLastConsolePlayerUpdateTick( void )
{
	return ( g_ulLastConsolePlayerUpdateTick );
}

//*****************************************************************************
//
void CLIENT_SetLastConsolePlayerUpdateTick( ULONG ulTick )
{
	g_ulLastConsolePlayerUpdateTick = ulTick;
}

//*****************************************************************************
//
bool CLIENT_GetServerLagging( void )
{
	return ( g_bServerLagging );
}

//*****************************************************************************
//
void CLIENT_SetServerLagging( bool bLagging )
{
	g_bServerLagging = bLagging;
}

//*****************************************************************************
//
bool CLIENT_GetClientLagging( void )
{
	return ( g_bClientLagging );
}

//*****************************************************************************
//
void CLIENT_SetClientLagging( bool bLagging )
{
	g_bClientLagging = bLagging;
}

//*****************************************************************************
//
NETADDRESS_s CLIENT_GetServerAddress( void )
{
	return ( g_AddressServer );
}

//*****************************************************************************
//
void CLIENT_SetServerAddress( NETADDRESS_s Address )
{
	g_AddressServer = Address;
}

//*****************************************************************************
//
bool CLIENT_GetAllowSendingOfUserInfo( void )
{
	return ( g_bAllowSendingOfUserInfo );
}

//*****************************************************************************
//
void CLIENT_SetAllowSendingOfUserInfo( bool bAllow )
{
	g_bAllowSendingOfUserInfo = bAllow;
}

//*****************************************************************************
//
// [CK] Get the latest gametic the server sent us (this can be zero if none is
// received).
int CLIENT_GetLatestServerGametic( void )
{
	return ( g_lLatestServerGametic );
}

//*****************************************************************************
// [CK] Set the latest gametic the server sent us. Negative numbers not allowed.
void CLIENT_SetLatestServerGametic( int latestServerGametic )
{
	if ( latestServerGametic >= 0 )
	{
		g_lLatestServerGametic = latestServerGametic;
		g_ServerGameticOffset = 0;
	}
}

//*****************************************************************************
//
int CLIENT_GetServerGameticOffset( void )
{
	return g_ServerGameticOffset;
}

//*****************************************************************************
//
bool CLIENT_GetFullUpdateIncomplete ( void )
{
	return g_bFullUpdateIncomplete;
}

//*****************************************************************************
//
unsigned int CLIENT_GetEndFullUpdateTic( void )
{
	return g_ulEndFullUpdateTic;
}

//*****************************************************************************
//
const FString &CLIENT_GetPlayerAccountName( int player )
{
	static FString empty;

	if ( static_cast<unsigned>( player ) < countof( g_PlayerAccountNames ))
		return g_PlayerAccountNames[player];
	else
		return empty;
}

//*****************************************************************************
//
void CLIENT_SendServerPacket( void )
{
	// [KI] Ported from zandronum@173f74aa07b893e0c6451f6947ae20f45eb733c2: the send statistic moved into NETWORK_LaunchPacket, which knows the wire size too.
	// Launch the packet, and clear out the buffer.
	// [AK] For the sake of reverse-compatibility with servers running older
	// versions that don't support ZStd compression, always use Huffman encoding
	// when sending out packets upon connecting to a server.
	// [KI] Ported from zandronum@32ff6e13bd13b4c843ef76e9ed1974a214154935: the connect packet itself, which carries the dictionary id, goes as Huffman.
	NETWORK_LaunchPacket( &g_LocalBuffer, g_AddressServer, CLIENT_GetConnectionState( ) != CTS_ATTEMPTINGCONNECTION );
	g_LocalBuffer.Clear();
}

//*****************************************************************************
//*****************************************************************************
//
void CLIENT_AttemptConnection( void )
{

	ULONG	ulIdx;

	if ( g_ulRetryTicks )
	{
		g_ulRetryTicks--;
		return;
	}

	g_ulRetryTicks = CONNECTION_RESEND_TIME;
	Printf( "Connecting to %s\n", g_AddressServer.ToString() );

	// Reset a bunch of stuff.
	g_LocalBuffer.Clear();
	memset( g_ReceivedPacketBuffer.abData, 0, MAX_UDP_PACKET * 32 );
	for ( ulIdx = 0; ulIdx < PACKET_BUFFER_SIZE; ulIdx++ )
	{
		g_lPacketBeginning[ulIdx] = 0;
		g_lPacketSequence[ulIdx] = -1;
		g_lPacketSize[ulIdx] = 0;
	}

	g_bServerLagging = false;
	g_bClientLagging = false;

	g_ulPacketNum = 0;
	g_lCurrentPosition = 0;
	g_lLastParsedSequence = -1;
	g_lHighestReceivedSequence = -1;
	// [Kaori-Chani] With them: a new connection's announcement comes from its own stream.
	g_lAnnouncedSequence = g_lAnnouncedReady = -1;

	g_lMissingPacketTicks = 0;

	// [CK] Reset this here since we plan on connecting to a new server
	CLIENT_SetLatestServerGametic( 0 );

	 // Send connection signal to the server.
	g_LocalBuffer.ByteStream.WriteByte( CLCC_ATTEMPTCONNECTION );
	g_LocalBuffer.ByteStream.WriteString( DOTVERSIONSTR );
	g_LocalBuffer.ByteStream.WriteString( cl_password );
	// [rc4l] features/net-client: a player the map command sent back asks to play again.
	g_LocalBuffer.ByteStream.WriteByte( zx::netclient::ConnectFlags( cl_connect_flags ));
	// [rc4l] The whole revision, where its low byte let one mismatched build in 256 through to misread the wire.
	g_LocalBuffer.ByteStream.WriteLong( GetRevisionNumber( ));
	g_LocalBuffer.ByteStream.WriteString( g_lumpsAuthenticationChecksum.GetChars() );
	// [KI] Ported from zandronum@65c18dca9d3cd2a2f9624dc90daa56991ecac303: the dictionary id the server must match, one long grown onto the connect packet, which the version refusal gates for older peers.
	g_LocalBuffer.ByteStream.WriteLong( static_cast<int>( NETWORK_GetZstdDictId() ) );

	// [Doruk-Aksoy] features/join-admission: the cookie the server gave this address, empty until it has.
	zx::joinadmission::ClientWriteCookie( &g_LocalBuffer.ByteStream );

	// [rc4l] Anonymous accounts: the same nonce on every retry, so the answer we get back is one
	// we can still check.
	CLIENT_FuaAuthWriteHello( &g_LocalBuffer.ByteStream );
}

//*****************************************************************************
//
void CLIENT_AttemptAuthentication( char *pszMapName )
{
	if ( g_ulRetryTicks )
	{
		g_ulRetryTicks--;
		return;
	}

	g_ulRetryTicks = CONNECTION_RESEND_TIME;
	Printf( "Authenticating level...\n" );

	memset( g_lPacketSequence, -1, sizeof(g_lPacketSequence) );
	g_ulPacketNum = 0;

	g_LocalBuffer.ByteStream.WriteByte( CLCC_ATTEMPTAUTHENTICATION );

	// Send a checksum of our verticies, linedefs, sidedefs, and sectors.
	CLIENT_AuthenticateLevel( pszMapName );

	// [rc4l] Anonymous accounts: and who we are, which the server judges before it commits a slot.
	CLIENT_FuaAuthWriteProof( &g_LocalBuffer.ByteStream );

	// Make sure all players are gone from the level.
	CLIENT_ClearAllPlayers();
}

//*****************************************************************************
//
void CLIENT_RequestSnapshot( void )
{
	if ( g_ulRetryTicks )
	{
		g_ulRetryTicks--;
		return;
	}

	g_ulRetryTicks = GAMESTATE_RESEND_TIME;
	Printf( "Requesting snapshot...\n" );

	memset( g_lPacketSequence, -1, sizeof (g_lPacketSequence) );
	g_ulPacketNum = 0;

	// Send them a message to get data from the server, along with our userinfo.
	g_LocalBuffer.ByteStream.WriteByte( CLCC_REQUESTSNAPSHOT );
	CLIENTCOMMANDS_SendAllUserInfo();

	// Make sure all players are gone from the level.
	CLIENT_ClearAllPlayers();

	// [BB] Clear the value of the FriendlyFire bool defined in p_interaction.cpp. This is pretty hackish,
	// but prevents the clients from needing to call P_DamageMobj.
	FriendlyFire = false;
}

//*****************************************************************************
//
// [Kaori-Chani] features/net-snapshot's fua_dev_requestsnapshot: as SVCC_MAPLOAD asks, at once
// rather than after a countdown.
void CLIENT_RequestSnapshotNow( void )
{
	g_ulRetryTicks = 0;
	CLIENT_SetConnectionState( CTS_REQUESTINGSNAPSHOT );
	CLIENT_RequestSnapshot( );
}

//*****************************************************************************
//
bool CLIENT_GetNextPacket( void )
{
	ULONG	ulIdx;

	// Find the next packet in the sequence.
	for ( ulIdx = 0; ulIdx < PACKET_BUFFER_SIZE; ulIdx++ )
	{
		// Found it!
		if ( g_lPacketSequence[ulIdx] == ( g_lLastParsedSequence + 1 ))
		{
			g_ulNextPacketSlot = ulIdx;
			memset( NETWORK_GetNetworkMessageBuffer( )->pbData, -1, MAX_UDP_PACKET );
			memcpy( NETWORK_GetNetworkMessageBuffer( )->pbData, g_ReceivedPacketBuffer.abData + g_lPacketBeginning[ulIdx], g_lPacketSize[ulIdx] );
			NETWORK_GetNetworkMessageBuffer( )->ulCurrentSize = g_lPacketSize[ulIdx];
			NETWORK_GetNetworkMessageBuffer( )->ByteStream.pbStream = NETWORK_GetNetworkMessageBuffer( )->pbData;
			NETWORK_GetNetworkMessageBuffer( )->ByteStream.pbStreamEnd = NETWORK_GetNetworkMessageBuffer( )->ByteStream.pbStream + g_lPacketSize[ulIdx];

			return ( true );
		}
	}

	// We didn't find it!
	return ( false );
}

//*****************************************************************************
//
void CLIENT_GetPackets( void )
{
	LONG lSize;
#ifdef	_DEBUG
	static	ULONG	s_ulEmulatingPacketLoss = 0;
#endif
	while (( lSize = NETWORK_GetPackets( )) > 0 )
	{
		BYTESTREAM_s	*pByteStream;

		pByteStream = &NETWORK_GetNetworkMessageBuffer( )->ByteStream;

		// If we're a client and receiving a message from the server...
		// [rc4l] A launcher reply from the server we are PLAYING on arrives from the same address as
		// its game traffic, so without this it went to the game parser, which has no idea what it is.
		// The browser then waited out its timeout and reported the server the player was standing on
		// as "did not respond".
		//
		// Gated on an outstanding query rather than on the command alone: the command is read out of a
		// packet that has not been authenticated as a launcher reply yet, and a game packet is free to
		// begin with any bytes at all. Having asked this exact address a question we have not had an
		// answer to is what makes the reading meaningful.
		bool bLauncherReply = false;
		{
			const bool bAwaiting = BROWSER_IsAwaitingReplyFrom( NETWORK_GetFromAddress( ));

			BYTE *const pSavedStream = pByteStream->pbStream;
			const LONG lPeeked = bAwaiting ? pByteStream->ReadLong( ) : 0;

			// Put it back either way; whoever handles this packet reads from the start.
			pByteStream->pbStream = pSavedStream;

			const zx::LauncherCommands commands = {
				SERVER_LAUNCHER_CHALLENGE, SERVER_LAUNCHER_CHALLENGE_SEGMENTED, SERVER_LAUNCHER_IGNORING };
			bLauncherReply = zx::ShouldRouteToBrowser( bAwaiting, lPeeked, commands );
		}

		if ( bLauncherReply == false
			&& NETWORK_GetState() == NETSTATE_CLIENT
			&& NETWORK_GetFromAddress().Compare( CLIENT_GetServerAddress() ))
		{
			// [Doruk-Aksoy] Everything this datagram's parse times reads its arrival, which a take-back parse comes up to a tic after.
			const zx::netclient::SocketParseScope parseClock( NETWORK_GetArrivalMS( ));
			// [KI] Ported from zandronum@173f74aa07b893e0c6451f6947ae20f45eb733c2: the receive statistic moved into the transport's decode, which knows the wire size and the encoding.
#ifdef	_DEBUG
			// Emulate packet loss for debugging.
			if (( cl_emulatepacketloss ) && gamestate == GS_LEVEL )
			{
				if ( s_ulEmulatingPacketLoss )
				{
					--s_ulEmulatingPacketLoss;
					break;
				}

				// Should activate once every two/three seconds or so.
				if ( M_Random( ) < 4 )
				{
					// This should give a range anywhere from 1 to 128 ticks.
					s_ulEmulatingPacketLoss = ( M_Random( ) / 4 );
				}

				//if (( M_Random( ) < 170 ) && gamestate == GS_LEVEL )
				//	break;
			}
#endif
			// We've gotten a packet! Now figure out what it's saying.
			if ( CLIENT_ReadPacketHeader( pByteStream ))
			{
				CLIENT_ParsePacket( pByteStream, false );
			}
			else
			{
				while ( CLIENT_GetNextPacket( ))
				{
					pByteStream = &NETWORK_GetNetworkMessageBuffer( )->ByteStream;

					// Parse this packet.
					client_BeginReliableParse( );
					CLIENT_ParsePacket( pByteStream, true );
					g_bParsingReliable = false;

					// Don't continue parsing if we've exited the network game.
					if ( CLIENT_GetConnectionState( ) == CTS_DISCONNECTED )
						break;
				}
				// [Kaori-Chani] A hold runs while a received packet still waits for an earlier one.
				zx::netclient::ComputeNoteWaiting( g_ReliableHolds, zx::netclient::ParseClockMS( ),
					g_lHighestReceivedSequence > g_lLastParsedSequence );
			}

			// We've heard from the server; don't time out!
			CLIENT_SetLastServerTick( gametic );
			CLIENT_SetServerLagging( false );
		}
		else
		{
			const char		*pszPrefix1 = "127.0.0.1";
			const char		*pszPrefix2 = "10.";
			const char		*pszPrefix3 = "172.16.";
			const char		*pszPrefix4 = "192.168.";
			const char		*pszAddressBuf;
			NETADDRESS_s	AddressFrom = NETWORK_GetFromAddress( );
			LONG			lCommand;
			const char		*pszServerRegistryPort;
			bool			bFromServerRegistry = BROWSER_IsServerRegistryAddress( AddressFrom );

			// Allow the user to specify which port the server registry is on.
			pszServerRegistryPort = Args->CheckValue( "-serverregistryport" );
			const USHORT usServerRegistryPort = NETWORK_ntohs( pszServerRegistryPort ? atoi( pszServerRegistryPort ) : DEFAULT_SERVERREGISTRY_PORT );

			// [MGOOOOOO] The name is looked up only for a packet from the registry's port, as a lookup holds up the game until the name server answers.
			if (( bFromServerRegistry == false ) && ( AddressFrom.usPort == usServerRegistryPort ))
			{
				NETADDRESS_s ServerRegistryAddress ( fua_serverregistry_host );
				ServerRegistryAddress.usPort = usServerRegistryPort;
				pszAddressBuf = AddressFrom.ToString();

				// Skulltag is receiving a message from something on the LAN.
				if (( strncmp( pszAddressBuf, pszPrefix1, 9 ) == 0 ) || 
					( strncmp( pszAddressBuf, pszPrefix2, 3 ) == 0 ) ||
					( strncmp( pszAddressBuf, pszPrefix3, 7 ) == 0 ) ||
					( strncmp( pszAddressBuf, pszPrefix4, 8 ) == 0 ))
				{
					AddressFrom = ServerRegistryAddress;
				}

				bFromServerRegistry = AddressFrom.Compare( ServerRegistryAddress );
			}

			// If we're receiving info from the server registry...
			//
			// [rc4l] Either the announce target above, or any registry the BROWSER queries. Those are
			// two different settings: fua_serverregistry_host is where a server announces, and
			// cl_fua_serverregistry_list is where this client asks. Only the first was checked here,
			// so pointing them at different hosts, which every local-registry test does, meant we
			// sent to one registry and discarded its answer. The reachability cookie never arrived
			// and INTERNET stayed white with nothing on screen to say why.
			if ( bFromServerRegistry )
			{
				lCommand = pByteStream->ReadLong();
				switch ( lCommand )
				{
				case SRSC_BEGINSERVERLISTPART:
					{
						ULONG ulPacketNum = pByteStream->ReadByte();

						// Get the list of servers.
						bool bLastPartReceived = BROWSER_GetServerList( pByteStream );

						// [BB] We received the final part of the server list, now query the servers.
						if ( bLastPartReceived )
						{
							// Now, query all the servers on the list.
							BROWSER_QueryAllServers( );

							// [rc4l] Re-check what is already listed instead of blanking it. This
							// used to deactivate every row, so the whole list vanished the instant
							// the registry answered and only refilled as each server replied. Rows
							// now stay up while they are verified and drop on their own timeout.
							BROWSER_RefreshListedServers( );
						}
					}
					break;

				// [rc4l] Each of the three below is a definitive answer -- the query arrived and was
				// refused -- so the outstanding request ends here. Leaving it open made the retry
				// clock keep firing at a registry that had already said no, which in the
				// REQUESTIGNORED case is what puts us on its flood queue.
				case SRSC_REQUESTIGNORED:

					BROWSER_ServerRegistryRefusedQuery( zx::RegistryStatus::Throttled );
					Printf( "Refresh request ignored. Please wait 10 seconds before refreshing the list again.\n" );
					break;

				case SRSC_IPISBANNED:

					BROWSER_ServerRegistryRefusedQuery( zx::RegistryStatus::Banned );
					Printf( "You are banned from the server registry.\n" );
					break;

				// [rc4l] The cookie leg of a reachability test. It arrives here because the request
				// went out on this socket -- deliberately NOT the socket bound to the port under
				// test, so that this exchange cannot open a NAT mapping for that port and make an
				// unforwarded port look open. See features/server-hosting/zx_reachprobe.h.
				case SRSC_REACHCOOKIE:
					{
						// [rc4l] COPIED, not held. BYTESTREAM_s::ReadString returns a pointer into one
						// static buffer that every call reuses, so reading the second string rewrites
						// what the first pointer is looking at. Holding both meant echoing the public
						// IP back as the cookie, which the registry then rejected -- a rejection that
						// looks exactly like a closed port from the outside.
						const FString cookie = pByteStream->ReadString( );
						const FString seenAs = pByteStream->ReadString( );

						zx::ReachProbeSetPublicIp( seenAs.GetChars( ));
						zx::ReachProbeCookieArrived( cookie.GetChars( ));
					}
					break;

				// [rc4l] The registry answering a punch request: either the cookie leg, or a verdict.
				//
				// One message for both because they are the same conversation, and the marker in the
				// first slot says which. Negative can never be a verdict, since PunchVerdict counts
				// up from zero.
				case SRSC_PUNCHRESULT:
					{
						const int marker = pByteStream->ReadLong( );

						if ( marker == SERVERREGISTRY_PUNCH_COOKIE )
						{
							// COPIED rather than held, for the reason spelled out on SRSC_REACHCOOKIE
							// above: ReadString hands back a pointer into one shared static buffer.
							const FString cookie = pByteStream->ReadString( );
							zx::PunchCookieArrived( AddressFrom, cookie.GetChars( ));
						}
						else
						{
							zx::PunchResultArrived( marker );
						}
					}
					break;

				case SRSC_WRONGVERSION:

					BROWSER_ServerRegistryRefusedQuery( zx::RegistryStatus::Version );
					Printf( "The server registry is using a different version of the launcher-to-server-registry protocol.\n" );
					break;

				default:

					Printf( "Unknown command from server registry: %d\n", static_cast<int> (lCommand) );
					break;
				}
			}
			// Perhaps it's a message from a server we're queried.
			else
			{
				lCommand = pByteStream->ReadLong();
				if ( lCommand == SERVER_LAUNCHER_CHALLENGE )
					BROWSER_ParseServerQuery( pByteStream, false );
				// [rc4l] A reply too big for one datagram, arriving in numbered pieces.
				else if ( lCommand == SERVER_LAUNCHER_CHALLENGE_SEGMENTED )
					BROWSER_ParseServerQuerySegment( pByteStream, false );
				// [rc4l] A server the registry punched on our behalf, knocking. Under carrier NAT
				// its packets arrive from a DIFFERENT port than the registry listed -- the knock's
				// source is the only endpoint of that server that actually works, so the browser
				// re-aims its waiting slot there. Not gated on the sending address: the whole point
				// is that we could not have predicted it.
				else if ( lCommand == SERVERREGISTRY_PUNCH )
					BROWSER_PunchKnockFrom( NETWORK_GetFromAddress( ));
				// [rc4l] It answered, so it is there. Keep the row rather than letting the refresh
				// that just deactivated everything take it away. See BROWSER_ServerSaidItIsIgnoringUs
				// for why your own server trips this every single time.
				else if ( lCommand == SERVER_LAUNCHER_IGNORING )
					BROWSER_ServerSaidItIsIgnoringUs( NETWORK_GetFromAddress( ));
				//else
				//	Printf( "Unknown network message from %s.\n", g_AddressFrom.ToString() );
			}
		}
	}
}

//*****************************************************************************
//
void CLIENT_CheckForMissingPackets( void )
{
	LONG	lIdx;
	LONG	lIdx2;

	// [Kaori-Chani] Promoted ahead of the throttle, so the check acts on the previous
	// call's announcement: a tic's grace for a reordered packet.
	const LONG lAnnounced = g_lAnnouncedReady;
	g_lAnnouncedReady = g_lAnnouncedSequence;

	// We already told the server we're missing packets a little bit ago. No need
	// to do it again.
	if ( g_lMissingPacketTicks > 0 )
	{
		g_lMissingPacketTicks--;
		return;
	}

	// [Kaori-Chani] An announcement extends the range: a lost tail reveals nothing on its
	// own, no later packet having arrived to leave a gap.
	const LONG lNewest = ( lAnnounced > g_lHighestReceivedSequence )
		? lAnnounced : g_lHighestReceivedSequence;
	const LONG lLastWanted = ( lAnnounced > g_lHighestReceivedSequence )
		? lAnnounced : ( g_lHighestReceivedSequence - 1 );

	if ( g_lLastParsedSequence != lNewest )
	{
		// If we've missed more than PACKET_BUFFER_SIZE packets, there's no hope that we can recover from this
		// since the server only backs up PACKET_BUFFER_SIZE of our packets. We have to end the game.
		if (( lNewest - g_lLastParsedSequence ) >= PACKET_BUFFER_SIZE )
		{
			FString quitMessage;
			// [rc4l] With the two sequences, so a log says whether the server ran ahead or the client never parsed its first packet.
			quitMessage.Format ( "CLIENT_CheckForMissingPackets: Missing more than %d packets"
				" (last parsed %d, highest received %d, announced %d). Unable to recover.",
				PACKET_BUFFER_SIZE, static_cast<int>( g_lLastParsedSequence ),
				static_cast<int>( g_lHighestReceivedSequence ), static_cast<int>( lAnnounced ));
			CLIENT_QuitNetworkGame( quitMessage.GetChars() );
			return;
		}

		g_LocalBuffer.ByteStream.WriteByte( CLC_MISSINGPACKET );

		// Now, go through and figure out what packets we're missing. Request these from the server.
		for ( lIdx = g_lLastParsedSequence + 1; lIdx <= lLastWanted; lIdx++ )
		{
			for ( lIdx2 = 0; lIdx2 < PACKET_BUFFER_SIZE; lIdx2++ )
			{
				// We've found this packet! No need to tell the server we're missing it.
				if ( g_lPacketSequence[lIdx2] == lIdx )
				{
					if ( debugfile )
						fprintf( debugfile, "We have packet %d.\n", static_cast<int> (lIdx) );

					break;
				}
			}

			// If we didn't find the packet, tell the server we're missing it.
			if ( lIdx2 == PACKET_BUFFER_SIZE )
			{
				if ( debugfile )
					fprintf( debugfile, "Missing packet %d.\n", static_cast<int> (lIdx) );

				g_LocalBuffer.ByteStream.WriteLong( lIdx );
				// [Kaori-Chani] Past what arrived: only an announcement asks for this.
				if ( lIdx > g_lHighestReceivedSequence )
					++g_ulTailRequested;
				CLIENTSTATISTICS_AddToMissingPacketsRequested ( 1 );

				// [Leo] Print how many packets we missed.
				// [AK] This should only appear after the client is fully connected.
				if (( cl_showpacketloss ) && ( StatusBar != nullptr ) && ( CLIENT_GetConnectionState( ) == CTS_ACTIVE ))
				{
					FString message;
					message.Format( "Client missed %d packets.", static_cast<int>( g_lHighestReceivedSequence - g_lLastParsedSequence ));

					DHUDMessageFadeOut *msg = new DHUDMessageFadeOut( SmallFont, message, 1.5f, 0.9f, 0, 0, CR_GREEN, 2.f, 0.35f );
					StatusBar->AttachMessage( msg, MAKE_ID( 'P', 'C', 'K', 'T' ));
				}
			}
		}

		// When we're done, write -1 to indicate that we're finished.
		g_LocalBuffer.ByteStream.WriteLong( -1 );
	}

	// Don't send out a request for the missing packets for another 1/4 second.
	g_lMissingPacketTicks = ( TICRATE / 4 );
}

//*****************************************************************************
//
bool CLIENT_ReadPacketHeader( BYTESTREAM_s *pByteStream )
{
	LONG	lIdx;
	LONG	lCommand;
	LONG	lSequence;

	// Read in the command. Since it's the first one in the packet, it should be
	// SVC_HEADER or SVC_UNRELIABLEPACKET.
	lCommand = pByteStream->ReadByte();

	// If this is an unreliable packet, just break out of here and begin parsing it. There's no
	// need to store it.
	const zx::netclient::PacketHeaderKind kind = zx::netclient::ComputePacketHeaderKind( lCommand, SVC_HEADER, SVC_UNRELIABLEPACKET );
	if ( kind == zx::netclient::kPacketUnreliable )
		return ( true );
	// [rc4l] A packet with neither header carries no sequence; reading one from its body set the highest sequence to garbage, which ends the game as 2048 packets missing.
	if ( kind == zx::netclient::kPacketStray )
	{
		Printf( "CLIENT_ReadPacketHeader: WARNING! Expected SVC_HEADER or SVC_UNRELIABLEPACKET, got %d in a %d-byte packet; dropped it\n",
			static_cast<int>( lCommand ), static_cast<int>( NETWORK_GetNetworkMessageBuffer( )->CalcSize( )));
		return ( false );
	}

	// Read in the sequence. This is the # of the packet the server has sent us.
	lSequence = pByteStream->ReadLong();

	// Check to see if we've already received this packet. If so, skip it.
	for ( lIdx = 0; lIdx < PACKET_BUFFER_SIZE; lIdx++ )
	{
		if ( g_lPacketSequence[lIdx] == lSequence )
			return ( false );
	}

	// [Kaori-Chani] features/net-protocol: thrown away before it is recorded, so the client
	// sees the loss a wire would have caused and nothing later reveals it.
	if ( zx::netprotocol::DropReceivedPacketForTest( ))
	{
		Printf( "CLIENT_ReadPacketHeader: dropped packet %d for a test\n",
			static_cast<int>( lSequence ));
		return ( false );
	}

	// The end of the buffer has been reached.
	if (( g_lCurrentPosition + ( NETWORK_GetNetworkMessageBuffer( )->CalcSize())) >= g_ReceivedPacketBuffer.lMaxSize )
		g_lCurrentPosition = 0;

	// [rc4l] A slot whose bytes this packet overwrites holds it no longer, so it is forgotten and asked for again if it was still awaited.
	for ( lIdx = 0; lIdx < PACKET_BUFFER_SIZE; lIdx++ )
	{
		if (( lIdx != static_cast<LONG>( g_ulPacketNum )) && ( g_lPacketSequence[lIdx] != -1 ) && zx::netclient::ComputeOverwritesSlot( g_lPacketBeginning[lIdx],
			g_lPacketSize[lIdx], g_lCurrentPosition, NETWORK_GetNetworkMessageBuffer( )->CalcSize()))
		{
			g_lPacketSequence[lIdx] = -1;
		}
	}

	// Save a bunch of information about this incoming packet.
	// [Kaori-Chani] Its arrival too, and whether it waits for an earlier one, for the hold report.
	g_ulPacketArrivalMS[g_ulPacketNum] = zx::netclient::ParseClockMS( );
	g_bPacketWaits[g_ulPacketNum] = zx::netclient::ComputeReliableWaits( lSequence,
		g_lLastParsedSequence );
	g_lPacketBeginning[g_ulPacketNum] = g_lCurrentPosition;
	g_lPacketSize[g_ulPacketNum] = NETWORK_GetNetworkMessageBuffer( )->CalcSize();
	g_lPacketSequence[g_ulPacketNum] = lSequence;

	// Save the received packet.
	memcpy( g_ReceivedPacketBuffer.abData + g_lPacketBeginning[g_ulPacketNum], NETWORK_GetNetworkMessageBuffer( )->ByteStream.pbStream, NETWORK_GetNetworkMessageBuffer( )->CalcSize());
	g_lCurrentPosition += NETWORK_GetNetworkMessageBuffer( )->CalcSize();

	// [rc4l] A jump this big is a server whose sequence restarted or ran on without us, which ends the game once it passes PACKET_BUFFER_SIZE.
	if ( lSequence > g_lHighestReceivedSequence + 256 )
		Printf( "CLIENT_ReadPacketHeader: WARNING! sequence jumped from %d to %d (last parsed %d)\n", static_cast<int>( g_lHighestReceivedSequence ),
			static_cast<int>( lSequence ), static_cast<int>( g_lLastParsedSequence ));
	if ( lSequence > g_lHighestReceivedSequence )
		g_lHighestReceivedSequence = lSequence;

	g_ulPacketNum = zx::netclient::ComputeNextPacketSlot( g_ulPacketNum, PACKET_BUFFER_SIZE );

	return ( false );
}

//*****************************************************************************
//
void CLIENT_ParsePacket( BYTESTREAM_s *pByteStream, bool bSequencedPacket )
{
	ZX_SEAM( "net/parse", Main );
	LONG	lCommand;

	// [rc4l] features/latency: a server packet applied, which the next frame to end draws.
	zx::latency::NotePacketApplied();
	// [Doruk-Aksoy] Whether this packet is counted for the render copy yet, which a packet of sounds alone never is.
	bool bCopyNoted = false;

	// We're currently parsing a packet.
	g_bIsParsingPacket = true;

	while ( 1 )
	{  
		// [BB] Processing this command will possibly make use write additional client-side demo
		// commands to our demo stream. We have to make sure that all the commands end up in the
		// demo stream exactly in the order they are processed. We should write the command we
		// are parsing to the demo stream right now, but unfortunately we don't know the size
		// of the command. Thus, we memorize where this command started, process the command,
		// check the new position of the processed stream to determine the command size
		// and then insert the commend into the demo stream before any additional client-side
		// demo commands we wrote while processing the command.

		// [BB] Memorize where the current server command started.
		BYTESTREAM_s commandAsStream;
		commandAsStream.pbStream = pByteStream->pbStream;
		commandAsStream.pbStreamEnd = pByteStream->pbStream;

		// [BB] Memorize the current position in our demo stream.
		CLIENTDEMO_MarkCurrentPosition();
		lCommand = pByteStream->ReadByte();

		// [TP] Reset the bit reading buffer.
		pByteStream->bitBuffer = NULL;
		pByteStream->bitShift = -1;

		// End of message.
		if ( lCommand == -1 )
			break;

		// Option to print commands for debugging purposes.
		if ( cl_showcommands )
			CLIENT_PrintCommand( lCommand );

		// [rc4l] And the render copy takes it, which no longer refills every frame.
		// [Doruk-Aksoy] Noted before its first command that may change the copy, so a snapshot client's lone sound packet ahead of a tic's chunks takes no fill.
		if (( bCopyNoted == false ) && zx::netclient::ComputeCommandChangesCopy( lCommand, pByteStream->pbStream, pByteStream->pbStreamEnd ))
		{
			zx::netclient::NoteCopyPacket( );
			bCopyNoted = true;
		}

		// Process this command.
		CLIENT_ProcessCommand( lCommand, pByteStream );

		// [rc4l] Per-command RECEIVE bandwidth accounting for the MCP net profiler. One seam; the byte
		// span (command byte + payload) is exactly what the demo path below already measures. No-op off.
		MCP_NetProf_Recv( (int)lCommand, (int)( pByteStream->pbStream - commandAsStream.pbStream ) );

		g_lLastCmd = lCommand;

		// [BB] If we're recording a demo, write the contents of this command at the position
		// our demo was at when we started to process the server command.
		if ( CLIENTDEMO_IsRecording( ) )
		{
			// [BB] Since we just processed the server command, this command ends where we are now.
			commandAsStream.pbStreamEnd = pByteStream->pbStream;
			CLIENTDEMO_InsertPacketAtMarkedPosition( &commandAsStream );
		}

	}

	// All done!
	g_bIsParsingPacket = false;
	// [Doruk-Aksoy] The packets that took no fill of their own, sounds alone, which should be most a crowded snapshot map's tics split.
	ZX_COUNT( "copy/packets_unfilled", "packets", bCopyNoted ? 0 : 1 );

	if ( debugfile )
	{
		if ( bSequencedPacket )
			fprintf( debugfile, "End parsing packet %d.\n", static_cast<int> (g_lLastParsedSequence + 1) );
		else
			fprintf( debugfile, "End parsing packet.\n" );
	}

	if ( bSequencedPacket )
		g_lLastParsedSequence++;
}

//*****************************************************************************
//
void CLIENT_ProcessCommand( LONG lCommand, BYTESTREAM_s *pByteStream )
{
	char	szString[128];

	if ( CLIENT_ParseServerCommand( static_cast<SVC>( lCommand ), pByteStream ))
		return;

	switch ( lCommand )
	{
	case SVCC_AUTHENTICATE:

		// Print a status message.
		Printf( "Connected!\n" );

		// Read in the map name we now need to authenticate.
		strncpy( g_szMapName, pByteStream->ReadString(), 8 );
		g_szMapName[8] = 0;

		// [CK] Use the server's gametic to start at a reasonable number
		CLIENT_SetLatestServerGametic( pByteStream->ReadLong() );

		// [rc4l] Anonymous accounts: the server proves itself here, and we walk away rather than
		// name an account to something that cannot.
		if ( CLIENT_FuaAuthReadChallenge( pByteStream, CLIENTDEMO_IsPlaying( )) == false )
		{
			CLIENT_QuitNetworkGame( "This server could not prove its identity." );
			return;
		}

		// [BB] If we don't have the map, something went horribly wrong.
		if ( P_CheckIfMapExists( g_szMapName ) == false )
			I_Error ( "SVCC_AUTHENTICATE: Unknown map: %s\n", g_szMapName );

		// The next step is the authenticate the level.
		if ( CLIENTDEMO_IsPlaying( ) == false )
		{
			g_ulRetryTicks = 0;
			CLIENT_SetConnectionState( CTS_ATTEMPTINGAUTHENTICATION );
			CLIENT_AttemptAuthentication( g_szMapName );
		}
		// [BB] Make sure there is no old player information left. This is possible if
		// the demo shows a "map" map change.
		else
			CLIENT_ClearAllPlayers();
		break;
	case SVCC_MAPLOAD:
		{
			// [BB] We are about to change the map, so if we are playing a demo right now
			// and wanted to skip the current map, we are done with it now.
			CLIENTDEMO_SetSkippingToNextMap ( false );

			// [BB] Setting the game mode is necessary to decide whether 3D floors should be spawned or not.
			GAMEMODE_SetCurrentMode ( static_cast<GAMEMODE_e>(pByteStream->ReadByte()) );

			// Print a status message.
			Printf( "Level authenticated!\n" );

			// Check to see if we have the map.
			if ( P_CheckIfMapExists( g_szMapName ))
			{
				// [Kaori-Chani] features/net-snapshot: no ghost survives a map change, even
				// with no level up.
				zx::netsnapshot::LevelUnloaded( );

				// Start new level.
				G_InitNew( g_szMapName, false );

				// [BB] We'll receive a full update for the new map from the server.
				g_bFullUpdateIncomplete = true;

				// For right now, the view is not active.
				viewactive = false;

				g_ulLastConsolePlayerUpdateTick = 0;
			}
			// [BB] If we don't have the map, something went horribly wrong.
			else
				I_Error ( "SVCC_MAPLOAD: Unknown map: %s\n", g_szMapName );

			// Now that we've loaded the map, request a snapshot from the server.
			if ( CLIENTDEMO_IsPlaying( ) == false )
			{
				g_ulRetryTicks = 0;
				CLIENT_SetConnectionState( CTS_REQUESTINGSNAPSHOT );
				CLIENT_RequestSnapshot( );
			}
		}
		break;
	case SVCC_ERROR:
		{
			FString	szErrorString;
			ULONG	ulErrorCode;

			// Read in the error code.
			ulErrorCode = pByteStream->ReadByte();

			// Build the error string based on the error code.
			switch ( ulErrorCode )
			{
			case NETWORK_ERRORCODE_WRONGPASSWORD:

				szErrorString = "Incorrect password.";
				break;
			case NETWORK_ERRORCODE_WRONGVERSION:

				szErrorString.Format( "Failed connect. Your version is different.\nThis server is using version: %s\nGet a matching " FUA_NAME " build: " FUA_RELEASES_URL, pByteStream->ReadString() );
				break;
			case NETWORK_ERRORCODE_WRONGPROTOCOLVERSION:

				// [rc4l] Points at ZandroX, not zandronum.com. A protocol mismatch against a ZandroX
				// server is a ZandroX build mismatch, and zandronum.com does not publish the build the
				// player is being sent to go and find.
				szErrorString.Format( "Failed connect. Your protocol version is different.\nServer uses: %s\nYou use:     %s\nGet a matching " FUA_NAME " build: " FUA_RELEASES_URL, pByteStream->ReadString(), GetVersionStringRev() );
				break;
			case NETWORK_ERRORCODE_BANNED:

				// [TP] Is this a server registry ban?
				if ( !!pByteStream->ReadByte())
				{
					szErrorString = "Couldn't connect. " TEXTCOLOR_RED "You have been banned from " GAMENAME "'s server registry!" TEXTCOLOR_NORMAL "\n"
						"If you feel this is in error, you may contact the staff at " FORUM_URL;
				}
				else
				{
					szErrorString = "Couldn't connect. " TEXTCOLOR_RED "You have been banned from this server!" TEXTCOLOR_NORMAL;

					// [RC] Read the reason for this ban.
					const char		*pszBanReason = pByteStream->ReadString();
					if ( strlen( pszBanReason ))
						szErrorString = szErrorString + "\nReason for ban: " + pszBanReason;

					// [RC] Read the expiration date for this ban.
					time_t			tExpiration = (time_t) pByteStream->ReadLong();
					if ( tExpiration > 0 )
					{
						struct tm	*pTimeInfo;
						char		szDate[32];

						pTimeInfo = localtime( &tExpiration );
						strftime( szDate, 32, "%m/%d/%Y %H:%M", pTimeInfo);
						szErrorString = szErrorString + "\nYour ban expires on: " + szDate + " (server time)";
					}

					// [TP] Read in contact information, if any.
					FString contact = pByteStream->ReadString();
					if ( contact.IsNotEmpty() )
					{
						szErrorString.AppendFormat( "\nIf you feel this is in error, you may contact the server "
							"host at: %s", contact.GetChars() );
					}
					else
						szErrorString += "\nThis server has not provided any contact information.";
				}
				break;
			case NETWORK_ERRORCODE_SERVERISFULL:

				szErrorString = "Server is full.";
				break;
			case NETWORK_ERRORCODE_AUTHENTICATIONFAILED:
			case NETWORK_ERRORCODE_PROTECTED_LUMP_AUTHENTICATIONFAILED:
				{
					struct Wad
					{
						FString name;
						FString checksum;
					};
					struct WadDiff : public Wad
					{
						FString checksumClient;
					};

					// Server PWADs
					TArray<Wad> serverPWADs;
					const int numServerPWADs = pByteStream->ReadByte();
					for ( int i = 0; i < numServerPWADs; ++i )
					{
						Wad pwad;
						pwad.name = pByteStream->ReadString();
						pwad.checksum = pByteStream->ReadString();
						serverPWADs.Push( pwad );
					}
					// missing, incompatible and unused client PWADs
					TArray<Wad> missingPWADs;
					TArray<WadDiff> incompatiblePWADs;
					TArray<NetworkPWAD> unusedClientPWADs = *&NETWORK_GetAuthenticatedWADsList( );
					for ( unsigned int serverI = 0; serverI < serverPWADs.Size( ); ++serverI )
					{
						bool found = false;
						for ( unsigned int clientI = 0; clientI < unusedClientPWADs.Size( ); ++clientI )
						{
							if ( unusedClientPWADs[clientI].name.Compare( serverPWADs[serverI].name ) == 0 )
							{
								if ( unusedClientPWADs[clientI].checksum.Compare( serverPWADs[serverI].checksum ) != 0 )
								{
									WadDiff wadDiff;
									wadDiff.name = unusedClientPWADs[clientI].name;
									wadDiff.checksumClient = unusedClientPWADs[clientI].checksum;
									wadDiff.checksum = serverPWADs[serverI].checksum;
									incompatiblePWADs.Push( wadDiff );
								}
								unusedClientPWADs.Delete( clientI );
								found = true;
								break;
							}
						}
						if ( !found )
							missingPWADs.Push ( serverPWADs[serverI] );
					}

					szErrorString.Format( "%s authentication failed.\nPlease make sure you are using the exact same file(s) as the server, and try again.", ( ulErrorCode == NETWORK_ERRORCODE_PROTECTED_LUMP_AUTHENTICATIONFAILED ) ? "Protected lump" : "Level" );
					Printf( "The server reports %d file(s), and you have %d\n", numServerPWADs, NETWORK_GetAuthenticatedWADsList().Size() );

					// [rc4l] BOTH lists in full, not only the difference. The difference names what did
					// not line up and never says why, and the why is almost always in what did: a file
					// loaded twice, a name that matched with a different hash behind it, an order that
					// is not the order the other side used. Two lists in the log settle in one read
					// what the summary above cannot settle at all.
					Printf( "Server's list:\n" );
					for ( unsigned int i = 0; i < serverPWADs.Size( ); ++i )
						Printf( "  %s - %s\n", serverPWADs[i].name.GetChars( ), serverPWADs[i].checksum.GetChars( ));

					Printf( "Ours:\n" );
					{
						const TArray<NetworkPWAD> &ours = NETWORK_GetAuthenticatedWADsList( );
						for ( unsigned int i = 0; i < ours.Size( ); ++i )
							Printf( "  %s - %s\n", ours[i].name.GetChars( ), ours[i].checksum.GetChars( ));
					}
					if ( incompatiblePWADs.Size( ) != 0 )
					{
						Printf( "Incompatible file(s) (file name - server | client):\n" );
						for ( unsigned int i = 0; i < incompatiblePWADs.Size( ); ++i )
							Printf ( TEXTCOLOR_RED"%s - %s | %s\n", incompatiblePWADs[i].name.GetChars( ), incompatiblePWADs[i].checksum.GetChars( ), incompatiblePWADs[i].checksumClient.GetChars( ) );
					}
					if ( missingPWADs.Size( ) != 0 )
					{
						Printf( "Missing file(s):\n" );
						for ( unsigned int i = 0; i < missingPWADs.Size( ); ++i )
							Printf( TEXTCOLOR_RED"%s - %s\n", missingPWADs[i].name.GetChars( ), missingPWADs[i].checksum.GetChars( ) );
					}
					if ( unusedClientPWADs.Size( ) != 0 )
					{
						Printf( "Extra file(s) not loaded by the server:\n" );
						for ( unsigned int i = 0; i < unusedClientPWADs.Size( ); ++i )
							Printf( TEXTCOLOR_RED"%s - %s\n", unusedClientPWADs[i].name.GetChars( ), unusedClientPWADs[i].checksum.GetChars( ) );
					}
					break;
				}

			// [rc4l] Its own code rather than the level-authentication one, which would send the
			// player hunting for a file mismatch that is not there.
			case NETWORK_ERRORCODE_IDENTITYREJECTED:

				szErrorString = "The server could not confirm who you are.\nDelete your identity folder to start over with a new account.";
				break;

			// [rc4l] Answered with another account rather than a refusal, so a player whose key has
			// leaked is kept out of their account and not out of the game.
			//
			// The same numbering that gives two copies of the engine an account each, asked for one
			// more, which bounds this on its own.
			case NETWORK_ERRORCODE_IDENTITYINUSE:

				if ( zx::Identity_SwitchToSpare( ))
				{
					Printf( TEXTCOLOR_GOLD "Somebody is already playing on your account.\n"
						TEXTCOLOR_NORMAL "Joining on a new one instead. If this was not you, your key has leaked.\n" );

					CLIENT_FuaAuthReset( );
					g_ulRetryTicks = 0;
					CLIENT_SetConnectionState( CTS_ATTEMPTINGCONNECTION );
					return;
				}

				szErrorString = "Somebody is already playing on your account.\nThis machine has run out of accounts to make, which means the server refused every one.";
				break;

			case NETWORK_ERRORCODE_TOOMANYCONNECTIONSFROMIP:

				szErrorString = "Too many connections from your IP.";
				break;
			case NETWORK_ERRORCODE_USERINFOREJECTED:

				szErrorString = "The server rejected the userinfo.";
				break;
			// [KI] Ported from zandronum@1caada743db48a07d712817cef9e5439bc099512: the client names the dictionary mismatch the server refused it over.
			case NETWORK_ERRORCODE_WRONGZSTDDICTIONARY:

				szErrorString = "A different Zstandard dictionary is being used by the server.";
				break;
			// [Doruk-Aksoy] features/account-sessions: refused rather than sent to a spare account, where the player would find none of their characters.
			case NETWORK_ERRORCODE_ACCOUNTELSEWHERE:

				szErrorString = "Your account is still playing on another server that shares its saves with this one.\nLeave there first, or try again in a minute.";
				break;
			default:

				szErrorString.Format( "Unknown error code: %d!\n\nYour version may be different. Get a matching " FUA_NAME " build: " FUA_RELEASES_URL, static_cast<unsigned int> (ulErrorCode) );
				break;
			}

			CLIENT_QuitNetworkGame( szErrorString );
		}
		return;
	case SVC_NOTHING:

		break;
	/* [BB] Does not work with the latest ZDoom changes. Check if it's still necessary.
	case SVC_SETPLAYERPIECES:

		client_SetPlayerPieces( pByteStream );
		break;
	*/
	case SVC_SETGAMEMODE:

		client_SetGameMode( pByteStream );
		break;
	case SVC_SETGAMESKILL:

		client_SetGameSkill( pByteStream );
		break;
	case SVC_SETGAMEDMFLAGS:

		client_SetGameDMFlags( pByteStream );
		break;
	case SVC_SETGAMEMODELIMITS:

		client_SetGameModeLimits( pByteStream );
		break;
	case SVC_SETGAMEENDLEVELDELAY:
		
		client_SetGameEndLevelDelay( pByteStream );
		break;
	case SVC_SETGAMEMODESTATE:

		client_SetGameModeState( pByteStream );
		break;
	case SVC_SETDUELNUMDUELS:

		client_SetDuelNumDuels( pByteStream );
		break;
	case SVC_SETLMSSPECTATORSETTINGS:

		client_SetLMSSpectatorSettings( pByteStream );
		break;
	case SVC_SETLMSALLOWEDWEAPONS:

		client_SetLMSAllowedWeapons( pByteStream );
		break;
	case SVC_SETINVASIONNUMMONSTERSLEFT:

		client_SetInvasionNumMonstersLeft( pByteStream );
		break;
	case SVC_SETINVASIONWAVE:

		client_SetInvasionWave( pByteStream );
		break;
	case SVC_SETSIMPLECTFSTMODE:

		client_SetSimpleCTFSTMode( pByteStream );
		break;
	case SVC_DOPOSSESSIONARTIFACTPICKEDUP:

		client_DoPossessionArtifactPickedUp( pByteStream );
		break;
	case SVC_DOPOSSESSIONARTIFACTDROPPED:

		client_DoPossessionArtifactDropped( pByteStream );
		break;
	case SVC_DOGAMEMODEFIGHT:

		client_DoGameModeFight( pByteStream );
		break;
	case SVC_DOGAMEMODECOUNTDOWN:

		client_DoGameModeCountdown( pByteStream );
		break;
	case SVC_DOGAMEMODEWINSEQUENCE:

		client_DoGameModeWinSequence( pByteStream );
		break;
	case SVC_SETTEAMSCORE:

		client_SetTeamScore( pByteStream );
		break;
	case SVC_SETTEAMRETURNTICKS:

		client_SetTeamReturnTicks( pByteStream );
		break;
	case SVC_TEAMITEMRETURNED:

		client_TeamItemReturned( pByteStream );
		break;
	case SVC_TEAMITEMDROPPED:

		client_TeamItemDropped( pByteStream );
		break;
	case SVC_CALLVOTE:

		client_CallVote( pByteStream );
		break;
	case SVC_PLAYERVOTE:

		client_PlayerVote( pByteStream );
		break;
	case SVC_VOTEENDED:

		client_VoteEnded( pByteStream );
		break;
	case SVC_GIVEINVENTORY:

		client_GiveInventory( pByteStream );
		break;
	case SVC_TAKEINVENTORY:

		client_TakeInventory( pByteStream );
		break;
	case SVC_GIVEPOWERUP:

		client_GivePowerup( pByteStream );
		break;
	case SVC_DOINVENTORYPICKUP:

		client_DoInventoryPickup( pByteStream );
		break;
	case SVC_DESTROYALLINVENTORY:

		client_DestroyAllInventory( pByteStream );
		break;
	case SVC_DODOOR:

		client_DoDoor( pByteStream );
		break;
	case SVC_DESTROYDOOR:

		client_DestroyDoor( pByteStream );
		break;
	case SVC_CHANGEDOORDIRECTION:

		client_ChangeDoorDirection( pByteStream );
		break;
	case SVC_DOFLOOR:

		client_DoFloor( pByteStream );
		break;
	case SVC_DESTROYFLOOR:

		client_DestroyFloor( pByteStream );
		break;
	case SVC_CHANGEFLOORDIRECTION:

		client_ChangeFloorDirection( pByteStream );
		break;
	case SVC_CHANGEFLOORTYPE:

		client_ChangeFloorType( pByteStream );
		break;
	case SVC_CHANGEFLOORDESTDIST:

		client_ChangeFloorDestDist( pByteStream );
		break;
	case SVC_STARTFLOORSOUND:

		client_StartFloorSound( pByteStream );
		break;
	case SVC_DOCEILING:

		client_DoCeiling( pByteStream );
		break;
	case SVC_DESTROYCEILING:

		client_DestroyCeiling( pByteStream );
		break;
	case SVC_CHANGECEILINGDIRECTION:

		client_ChangeCeilingDirection( pByteStream );
		break;
	case SVC_CHANGECEILINGSPEED:

		client_ChangeCeilingSpeed( pByteStream );
		break;
	case SVC_PLAYCEILINGSOUND:

		client_PlayCeilingSound( pByteStream );
		break;
	case SVC_DOPLAT:

		client_DoPlat( pByteStream );
		break;
	case SVC_DESTROYPLAT:

		client_DestroyPlat( pByteStream );
		break;
	case SVC_CHANGEPLATSTATUS:

		client_ChangePlatStatus( pByteStream );
		break;
	case SVC_PLAYPLATSOUND:

		client_PlayPlatSound( pByteStream );
		break;
	case SVC_DOELEVATOR:

		client_DoElevator( pByteStream );
		break;
	case SVC_DESTROYELEVATOR:

		client_DestroyElevator( pByteStream );
		break;
	case SVC_STARTELEVATORSOUND:

		client_StartElevatorSound( pByteStream );
		break;
	case SVC_DOPILLAR:

		client_DoPillar( pByteStream );
		break;
	case SVC_DESTROYPILLAR:

		client_DestroyPillar( pByteStream );
		break;
	case SVC_DOWAGGLE:

		client_DoWaggle( pByteStream );
		break;
	case SVC_DESTROYWAGGLE:

		client_DestroyWaggle( pByteStream );
		break;
	case SVC_UPDATEWAGGLE:

		client_UpdateWaggle( pByteStream );
		break;
	case SVC_DOROTATEPOLY:

		client_DoRotatePoly( pByteStream );
		break;
	case SVC_DESTROYROTATEPOLY:

		client_DestroyRotatePoly( pByteStream );
		break;
	case SVC_DOMOVEPOLY:

		client_DoMovePoly( pByteStream );
		break;
	case SVC_DESTROYMOVEPOLY:

		client_DestroyMovePoly( pByteStream );
		break;
	case SVC_DOPOLYDOOR:

		client_DoPolyDoor( pByteStream );
		break;
	case SVC_DESTROYPOLYDOOR:

		client_DestroyPolyDoor( pByteStream );
		break;
	case SVC_SETPOLYDOORSPEEDPOSITION:

		client_SetPolyDoorSpeedPosition( pByteStream );
		break;
	case SVC_SETPOLYDOORSPEEDROTATION:

		client_SetPolyDoorSpeedRotation( pByteStream );
		break;
	case SVC_PLAYPOLYOBJSOUND:

		client_PlayPolyobjSound( pByteStream );
		break;
	case SVC_SETPOLYOBJPOSITION:

		client_SetPolyobjPosition( pByteStream );
		break;
	case SVC_SETPOLYOBJROTATION:

		client_SetPolyobjRotation( pByteStream );
		break;
	case SVC_EARTHQUAKE:

		client_EarthQuake( pByteStream );
		break;
	case SVC_SETSCROLLER:

		client_SetScroller( pByteStream );
		break;
	case SVC_SETWALLSCROLLER:

		client_SetWallScroller( pByteStream );
		break;
	case SVC_DOFLASHFADER:

		client_DoFlashFader( pByteStream );
		break;
	case SVC_GENERICCHEAT:

		client_GenericCheat( pByteStream );
		break;
	case SVC_SETCAMERATOTEXTURE:

		client_SetCameraToTexture( pByteStream );
		break;
	case SVC_CREATETRANSLATION:

		client_CreateTranslation( pByteStream );
		break;

	case SVC_DOPUSHER:

		client_DoPusher( pByteStream );
		break;

	case SVC_ADJUSTPUSHER:

		client_AdjustPusher( pByteStream );
		break;

	case SVC_EXTENDEDCOMMAND:
		{
			const LONG lExtCommand = pByteStream->ReadByte();

			if ( cl_showcommands )
				Printf( "%s\n", GetStringSVC2 ( static_cast<SVC2> ( lExtCommand ) ) );

			if ( CLIENT_ParseExtendedServerCommand( static_cast<SVC2>( lExtCommand ), pByteStream ))
				break;

			switch ( lExtCommand )
			{
			// [Doruk-Aksoy] features/join-admission: the server wants its cookie back before it takes this client in, so it is asked again at the next tic.
			case SVC2_FUACONNECTCOOKIE:

				if ( zx::joinadmission::ClientReadCookie( pByteStream, ( CLIENT_GetConnectionState( ) == CTS_ATTEMPTINGCONNECTION ) && !CLIENTDEMO_IsPlaying( )))
					g_ulRetryTicks = 0;
				break;

			// [Kaori-Chani] features/net-snapshot: the seven the module reads, each
			// gated in its own handler -- by the map stamp, or by the suppression it serves.
			case SVC2_SNAPSHOT:

				zx::netsnapshot::OnSnapshot( pByteStream );
				break;

			case SVC2_DOORSOUND:

				zx::netsnapshot::OnDoorSound( pByteStream );
				break;

			case SVC2_FLOORSOUND:

				zx::netsnapshot::OnFloorSound( pByteStream );
				break;

			case SVC2_MOVERSOUND:

				zx::netsnapshot::OnMoverSound( pByteStream );
				break;

			case SVC2_SNAPSOUNDTABLE:

				zx::netsnapshot::OnSoundTable( pByteStream );
				break;

			case SVC2_SNAPSOUND:

				zx::netsnapshot::OnSnapSound( pByteStream );
				break;

			case SVC2_SNAPCOSMETIC:

				zx::netsnapshot::CosmeticEvents( pByteStream );
				break;

			case SVC2_SETINVENTORYICON:

				client_SetInventoryIcon( pByteStream );
				break;

			case SVC2_SETIGNOREWEAPONSELECT:
				{
					const bool bIgnoreWeaponSelect = !!pByteStream->ReadByte();
					CLIENT_IgnoreWeaponSelect ( bIgnoreWeaponSelect );
				}

				break;

			case SVC2_CLEARCONSOLEPLAYERWEAPON:
				{
					PLAYER_ClearWeapon ( &players[consoleplayer] );
				}

				break;

			case SVC2_LIGHTNING:
				{
					// [Dusk] The client doesn't care about the mode given to P_ForceLightning since
					// it doesn't do the next lightning calculations anyway.
					P_ForceLightning( 0 );
				}

				break;

			case SVC2_CANCELFADE:
				{
					const ULONG ulPlayer = pByteStream->ReadByte();
					AActor *activator = NULL;
					// [BB] ( ulPlayer == MAXPLAYERS ) means that CancelFade was called with NULL as activator.
					if ( PLAYER_IsValidPlayer ( ulPlayer ) )
						activator = players[ulPlayer].mo;

					// [BB] Needed to copy the code below from the implementation of PCD_CANCELFADE.
					TThinkerIterator<DFlashFader> iterator;
					DFlashFader *fader;

					while ( (fader = iterator.Next()) )
					{
						if (activator == NULL || fader->WhoFor() == activator)
						{
							fader->Cancel ();
						}
					}
				}

				break;

			case SVC2_PLAYBOUNCESOUND:
				{
					AActor *pActor = CLIENT_FindThingByNetID( pByteStream->ReadShort() );
					const bool bOnfloor = !!pByteStream->ReadByte();
					if ( pActor )
						pActor->PlayBounceSound ( bOnfloor );
				}
				break;

			case SVC2_SETTHINGREACTIONTIME:
				{
					const unsigned short netID = pByteStream->ReadShort();
					const LONG lReactionTime = pByteStream->ReadShort();
					AActor *pActor = CLIENT_FindThingByNetID( netID );

					if ( pActor == NULL )
					{
						CLIENT_PrintWarning( "SETTHINGREACTIONTIME: Couldn't find thing: %u\n", netID );
						break;
					}
					pActor->reactiontime = lReactionTime;
				}
				break;

			// [Dusk]
			case SVC2_SETFASTCHASESTRAFECOUNT:
				{
					const unsigned short netID = pByteStream->ReadShort();
					const LONG lStrafeCount = pByteStream->ReadByte(); 
					AActor *pActor = CLIENT_FindThingByNetID( netID );

					if ( pActor == NULL )
					{
						CLIENT_PrintWarning( "SETFASTCHASESTRAFECOUNT: Couldn't find thing: %u\n", netID );
						break;
					}
					pActor->SetExt(&ZxActorExt::FastChaseStrafeCount, lStrafeCount);
				}
				break;

			case SVC2_RESETMAP:
				{
					// [EP] Clear all the HUD messages.
					if ( StatusBar )
						StatusBar->DetachAllMessages();

					GAME_ResetMap();
				}
				break;

			case SVC2_SETPOWERUPBLENDCOLOR:
				{
					// Read in the player ID.
					const ULONG ulPlayer = pByteStream->ReadByte();

					// Read in the identification of the type of item to give.
					const USHORT usActorNetworkIndex = pByteStream->ReadShort();

					// Read in the blend color of the powerup.
					const ULONG ulBlendColor = pByteStream->ReadLong();

					// Check to make sure everything is valid. If not, break out.
					if ( PLAYER_IsValidPlayerWithMo( ulPlayer ) == false ) 
						break;

					const PClass *pType = NETWORK_GetClassFromIdentification( usActorNetworkIndex );
					if ( pType == NULL )
						break;

					// If this isn't a powerup, just quit.
					if ( pType->IsDescendantOf( RUNTIME_CLASS( APowerup )) == false )
						break;

					// Try to find this object within the player's personal inventory.
					AInventory *pInventory = players[ulPlayer].mo->FindInventory( pType );

					// [WS] If the player has this powerup, set its blendcolor appropriately.
					if ( pInventory )
						static_cast<APowerup*>(pInventory)->BlendColor = ulBlendColor;
					break;
				}

			// [Dusk]
			case SVC2_SETPLAYERHAZARDCOUNT:
				{
					const ULONG ulPlayer = pByteStream->ReadByte();
					const int hz = pByteStream->ReadShort();

					if ( PLAYER_IsValidPlayer( ulPlayer ) == false )
						break;

					players[ulPlayer].hazardcount = hz;
				}
				break;

			case SVC2_SCROLL3DMIDTEX:
				{
					const int i = pByteStream->ReadLong();
					const int move = pByteStream->ReadLong();
					const bool ceiling = !!pByteStream->ReadByte();

					if ( i < 0 || i >= numsectors || !move )
						break;

					zx::netclient::NoteMapWrite( );   // [Doruk-Aksoy] voids the tic's end scan of the map
					P_Scroll3dMidtex( &sectors[i], 0, move, ceiling );
					break;
				}
			case SVC2_SETPLAYERLOGNUMBER:
				{
					const ULONG ulPlayer = pByteStream->ReadByte();
					const int arg0 = pByteStream->ReadShort();

					if ( PLAYER_IsValidPlayerWithMo( ulPlayer ) == false ) 
						break;

					if ( players[ulPlayer].mo->FindInventory(NAME_Communicator) )
						players[ulPlayer].SetLogNumber ( arg0 );
				}
				break;

			case SVC2_SETTHINGSPECIAL:
				{
					const unsigned short netID = pByteStream->ReadShort();
					const LONG lSpecial = pByteStream->ReadShort();
					AActor *pActor = CLIENT_FindThingByNetID( netID );

					if ( pActor == NULL )
					{
						CLIENT_PrintWarning( "SVC2_SETTHINGSPECIAL: Couldn't find thing: %u\n", netID );
						break;
					}
					pActor->special = lSpecial;
				}
				break;

			case SVC2_SYNCPATHFOLLOWER:
				{
					APathFollower::InitFromStream ( pByteStream );
				}
				break;

			case SVC2_SETPLAYERVIEWHEIGHT:
				{
					const ULONG ulPlayer = pByteStream->ReadByte();
					const int viewHeight = pByteStream->ReadLong();

					if ( PLAYER_IsValidPlayerWithMo( ulPlayer ) == false ) 
						break;

					players[ulPlayer].mo->ViewHeight = viewHeight;
					players[ulPlayer].viewheight = viewHeight;
				}
				break;

			case SVC2_SETTHINGHEALTH:
				{
					const unsigned short netID = pByteStream->ReadShort();
					const int health = pByteStream->ReadLong();
					AActor* mo = CLIENT_FindThingByNetID( netID );

					if ( mo == NULL )
					{
						CLIENT_PrintWarning( "SVC2_SETTHINGHEALTH: Couldn't find thing: %u\n", netID );
						break;
					}

					mo->health = health;
				}
				break;

			case SVC2_SETCVAR:
				{
					const FString cvarName = pByteStream->ReadString();
					const FString cvarValue = pByteStream->ReadString();

					// [TP] Only allow the server to set mod CVARs.
					FBaseCVar* cvar = FindCVar( cvarName, NULL );

					if (( cvar == NULL ) || (( cvar->GetFlags() & ( CVAR_MOD | CVAR_SERVERINFO | CVAR_SENSITIVESERVERSETTING )) == 0 ))
					{
						CLIENT_PrintWarning( "SVC2_SETCVAR: The server attempted to set the value of "
							"%s to \"%s\"\n", cvarName.GetChars(), cvarValue.GetChars() );
						break;
					}

					UCVarValue vval;
					vval.String = cvarValue;
					cvar->ForceSet( vval, CVAR_String );
				}
				break;

			// [EP]
			case SVC2_STOPPOLYOBJSOUND:
				client_StopPolyobjSound( pByteStream );
				break;

			// [EP]
			case SVC2_BUILDSTAIR:
				client_BuildStair( pByteStream );
				break;

			// [EP]
			case SVC2_SETMUGSHOTSTATE:
				{
					const char *statename = pByteStream->ReadString();
					zx::decorateuzdoom::SetLocalMugShotState( statename );
				}
				break;

			case SVC2_PUSHTOJOINQUEUE:
				{
					int player = pByteStream->ReadByte();
					int team = pByteStream->ReadByte();
					JOINQUEUE_AddPlayer( player, team );
				}
				break;

			case SVC2_REMOVEFROMJOINQUEUE:
				JOINQUEUE_RemovePlayerAtPosition( pByteStream->ReadByte() );
				break;

			case SVC2_SETDEFAULTSKYBOX:
				{
					unsigned short mobjNetID = pByteStream->ReadShort();
					// [Kaori-Chani] features/net-snapshot: kept by net id, so a mirror holding it
					// takes it as it enters, as no legacy copy does at level 3.
					zx::netsnapshot::TakeDefaultSkybox( mobjNetID );
				}
				break;

			case SVC2_FLASHSTEALTHMONSTER:
				{
					AActor* mobj = CLIENT_FindThingByNetID( pByteStream->ReadShort());
					SBYTE direction = pByteStream->ReadByte();

					if ( mobj && ( mobj->flags & MF_STEALTH ))
					{
						mobj->alpha = OPAQUE;
						mobj->visdir = direction;
					}
				}
				break;

			case SVC2_STOPALLSOUNDSONTHING:
				{
					// [Kaori-Chani] The id is kept, as the mirror is stopped below too.
					const unsigned short netID = pByteStream->ReadShort();
					AActor* actor = CLIENT_FindThingByNetID( netID );

					if ( actor )
					{
						S_StopAllSoundsFromActor( actor );
					}
					// [Kaori-Chani] features/net-snapshot: and its mirror's, where from level 2
					// its sounds play.
					zx::netsnapshot::StopMirrorSounds( netID );
				}
				break;

			case SVC2_SHOOTDECAL:
				{
					FName decalName = NETWORK_ReadName( pByteStream );
					AActor* actor = CLIENT_FindThingByNetID( pByteStream->ReadShort());
					fixed_t z = pByteStream->ReadShort() << FRACBITS;
					angle_t angle = pByteStream->ReadShort() << FRACBITS;
					fixed_t tracedist = pByteStream->ReadLong();
					bool permanent = !!pByteStream->ReadByte();
					const FDecalTemplate* tpl = DecalLibrary.GetDecalByName( decalName );

					if ( actor && tpl )
						zx::decals::ShootMark( tpl, actor, actor->Sector, actor->x, actor->y, z, angle, tracedist, permanent, zx::decals::kSourceScript );
				}
				break;

			// [TP]
			case SVC2_RCONACCESS:
				if ( pByteStream->ReadByte() )
				{
					if ( CLIENT_HasRCONAccess() == false && CLIENT_GainingRCONAccess() == false )
					{
						g_GainingRCONAccess = true;

						// The server will send all server setting CVars that are not at default value. So, to ensure
						// the rest are correct, we reset them now.
						// NOTE: This is done before g_HasRCONAccess is set or the client would instead tell the server
						// to reset the CVars.
						for ( FBaseCVar* cvar = CVars; cvar; cvar = cvar->GetNext() )
						{
							// [AK] Ignore all flag and mask CVars, reset their respective flagsets instead.
							if (( cvar->IsFlagCVar() ) || ( cvar->IsMaskCVar() ))
								continue;

							if ( cvar->IsServerCVar() )
								cvar->ResetToDefault();
						}

						g_GainingRCONAccess = false;
					}

					g_HasRCONAccess = true;
					M_RconAccessGranted();
				}
				else
				{
					// [AK] Close the server setup menu if we're still in it.
					if ( M_InServerSetupMenu( ))
						M_ClearMenus( );

					g_HasRCONAccess = false;
				}
				break;

			case SVC2_UPDATEMAPROTATION:
				{
					const LONG lType = pByteStream->ReadByte();

					switch ( lType )
					{
						// [AK] Add this map to the rotation using the passed name, position, and player limits.
						case UPDATE_MAPROTATION_ADDMAP:
						{
							const char *pszMapName = pByteStream->ReadString();
							int position = pByteStream->ReadShort();
							ULONG ulMinPlayers = pByteStream->ReadByte();
							ULONG ulMaxPlayers = pByteStream->ReadByte();
							MAPROTATION_AddMap( pszMapName, position, ulMinPlayers, ulMaxPlayers, true );
							break;
						}

						// [AK] Remove the map with the given name from the rotation.
						case UPDATE_MAPROTATION_DELMAP:
							MAPROTATION_DelMap( pByteStream->ReadString(), true );
							break;

						// [AK] Clear all maps from the rotation.
						case UPDATE_MAPROTATION_CLEAR:
							MAPROTATION_Construct();
							break;

						// [AK] Reset all maps in the rotation. To do this, we'll go through every entry on the list
						// and manually set their used status to false.
						case UPDATE_MAPROTATION_RESET:
						{
							ULONG ulNumEntries = MAPROTATION_GetNumEntries();
							for ( ULONG ulIdx = 0; ulIdx < ulNumEntries; ulIdx++ )
								MAPROTATION_SetUsed( ulIdx, false );
							break;
						}

						// [rc4l] Ported from zandronum@f522876fe386925f508425afceb41474914d4c24: an entry's used status reads as the next position does, a position then a bit.
						case UPDATE_MAPROTATION_SETNEXTPOSITION:
						case UPDATE_MAPROTATION_SETUSEDSTATUS:
						{
							const unsigned int position = pByteStream->ReadShort();

							if ( lType == UPDATE_MAPROTATION_SETNEXTPOSITION )
								MAPROTATION_SetNextPosition( position, pByteStream->ReadBit() );
							else
								MAPROTATION_SetUsed( position, pByteStream->ReadBit() );

							break;
						}
					}
				}
				break;

			// [RK]
			case SVC2_CLEARVOTE:

				client_ClearVote( pByteStream );
				break;

			// [RK]
			case SVC2_GIVEINVENTORYEXTRA:
				client_GiveInventory( pByteStream, true );
				break;

			default:
				sprintf( szString, "CLIENT_ParsePacket: Illegible server message: %d\nLast command: %d\n", static_cast<int> (lExtCommand), static_cast<int> (g_lLastCmd) );
				CLIENT_QuitNetworkGame( szString );
				return;
			}
		}
		break;

	default:

#ifdef _DEBUG
		sprintf( szString, "CLIENT_ParsePacket: Illegible server message: %d\nLast command: (%s)\n", static_cast<int> (lCommand), GetStringSVC ( static_cast<SVC> ( g_lLastCmd ) ) );
#else
		sprintf( szString, "CLIENT_ParsePacket: Illegible server message: %d\nLast command: %d\n", static_cast<int> (lCommand), static_cast<int> (g_lLastCmd) );
#endif
		CLIENT_QuitNetworkGame( szString );
		return;
	}
}

//*****************************************************************************
//
void CLIENT_PrintCommand( LONG lCommand )
{
	const char	*pszString;

	if ( lCommand < 0 )
		return;

	if ( lCommand < NUM_SERVERCONNECT_COMMANDS )
	{
		pszString = GetStringServerConnectionCommand( static_cast<ServerConnectionCommand>( lCommand ));
	}
	else
	{
		if (( cl_showcommands >= 2 ) && ( lCommand == SVC_MOVELOCALPLAYER ))
			return;
		if (( cl_showcommands >= 3 ) && ( lCommand == SVC_MOVEPLAYER ))
			return;
		if (( cl_showcommands >= 4 ) && ( lCommand == SVC_UPDATEPLAYEREXTRADATA ))
			return;
		if (( cl_showcommands >= 5 ) && ( lCommand == SVC_UPDATEPLAYERPING ))
			return;
		if (( cl_showcommands >= 6 ) && ( lCommand == SVC_PING ))
			return;

		if ( ( lCommand - NUM_SERVERCONNECT_COMMANDS ) < 0 )
			return;

		pszString = GetStringSVC ( static_cast<SVC> ( lCommand ) );
	}

	Printf( "%s\n", pszString );

	if ( debugfile )
		fprintf( debugfile, "%s\n", pszString );
}

//*****************************************************************************
//
void CLIENT_RestoreServerInfoCVars( void )
{
	const char *serverInfoSections[2] = { "LocalServerInfo", "LocalServerInfo.Mod" };

	// [AK] Reset all serverinfo CVars to their default values first. This is
	// in case the server synced any CVars to us that aren't archived yet.
	for ( FBaseCVar *cvar = CVars; cvar != nullptr; cvar = cvar->GetNext( ))
	{
		if ( cvar->GetFlags( ) & CVAR_SERVERINFO )
			cvar->ResetToDefault( );
	}

	// [AK] Read from both local serverinfo sections in the config file and
	// restore the values of any serverinfo CVars to whatever's saved in them.
	for ( unsigned int i = 0; i < 2; i++ )
	{
		FString section;
		const char *key, *value;
		UCVarValue val;

		section.Format( "%s.%s", gameinfo.ConfigName.GetChars( ), serverInfoSections[i] );

		if ( GameConfig->SetSection( section ))
		{
			while ( GameConfig->NextInSection( key, value ))
			{
				FBaseCVar *cvar = FindCVar( key, nullptr );

				if ( cvar != nullptr )
				{
					val.String = const_cast<char *>( value );
					cvar->SetGenericRep( val, CVAR_String );
				}
			}
		}
	}
}

//*****************************************************************************
//
// [rc4l] Which of our own hosted servers this connection is to, or 0 for somebody else's.
static unsigned g_ConnectedHostGeneration = 0;

void CLIENT_QuitNetworkGame( const char *pszString )
{
	// [rc4l] Every way of leaving a server is the same way of leaving. The gate decides whether this
	// teardown is one at all -- a join tidying up on its way in, and a reconnect, are not.
	zx::Continue_NoteLeftServer( );
	zx::netclient::ForgetRejoin( );

	if ( pszString )
		Printf( "%s\n", pszString );

	// [rc4l] Leaving a server WE are running takes it with us.
	//
	// This is the catch-all route out of a network game -- the disconnect command, a kick, a timeout,
	// joining somewhere else, going back to single player. Putting it here rather than at each of
	// those means there is no exit that can forget, which matters because the thing being forgotten
	// is a process holding a port.
	//
	// GUARDED BY GENERATION, not by "am I hosting". Stopping a server disconnects the client, but the
	// client only notices SECONDS later -- by which time the player may have started another one.
	// Asking the looser question tore that new server down; the addresses are identical, so nothing
	// but a generation can tell the two apart. Verified by doing exactly that: stop, start, and watch
	// the second server die to the first one's goodbye.
	if (( g_ConnectedHostGeneration != 0 ) && ( g_ConnectedHostGeneration == zx::HostGeneration( )))
		zx::HostStop( );

	g_ConnectedHostGeneration = 0;

	// Set the consoleplayer back to 0 and keep our userinfo to avoid desync if we ever reconnect.
	if ( consoleplayer != 0 )
	{
		players[0].userinfo.TransferFrom ( players[consoleplayer].userinfo );
		consoleplayer = 0;
	}

	// Clear out the existing players.
	CLIENT_ClearAllPlayers();

	// [Kaori-Chani] features/net-snapshot: no ghosts left, so a later connection starts from an
	// empty table, and no mover gate, so it starts as stock.
	zx::netsnapshot::LevelUnloaded( );
	zx::netsnapshot::MoverForgetServerGate( );
	// [Kaori-Chani] features/net-snapshot: and the mirroring goes off with the traffic that
	// raised it, so no mirror is drawn in single player or on a gate-off server.
	zx::netsnapshot::GhostsFromNetwork( false );

	// If we're connected in any way, send a disconnect signal.
	// [BB] But only if we are actually a client. Otherwise we can't send the signal anywhere.
	if ( ( g_ConnectionState != CTS_DISCONNECTED ) && ( NETWORK_GetState() == NETSTATE_CLIENT ) )
	{
		g_LocalBuffer.ByteStream.WriteByte( CLC_QUIT );

		// Send the server our packet.
		CLIENT_SendServerPacket( );
	}

	// [rc4l] features/net-webrtc: a browser closes its connection to the server it left, after the goodbye above has gone.
	zx::webrtc::Leave( g_AddressServer );

	// Clear out our copy of the server address.
	g_AddressServer.Clear( );
	CLIENT_SetConnectionState( CTS_DISCONNECTED );
	// [Doruk-Aksoy] What was set aside beside a tic belongs to the connection that just ended.
	NETWORK_ForgetDeferredPackets( );

	// [rc4l] If this disconnect ended a join WE started, the browser takes it from here instead of
	// leaving the player at a bare console with a stranger's WAD set loaded and one line of
	// explanation about to scroll away. Records only -- the menu is opened from JoinTick once the
	// teardown below has finished.
	zx::NoteJoinFailed( pszString );

	// Go back to the full console.
	// [BB] This is what the CCMD endgame is doing and thus should be
	// enough to handle all non-network related things.
	gameaction = ga_fullconsole;

	// [BB] If we arrive here, because a client used the map CCMD, the
	// gameaction will be ignored. So we manually stop the automap.
	if ( automapactive )
		AM_Stop ();

	g_lLastParsedSequence = -1;
	g_lHighestReceivedSequence = -1;
	// [Kaori-Chani] As on a connection: nothing announced survives the disconnect.
	g_lAnnouncedSequence = g_lAnnouncedReady = -1;

	g_lMissingPacketTicks = 0;

	// [AK] Since we disconnected, we don't have RCON access anymore.
	g_HasRCONAccess = false;

	// [rc4l] Forget the account this connection earned us, so the next server sees a fresh proof.
	CLIENT_FuaAuthReset( );

	// [AK] Close the server setup menu if we're still in it.
	if ( M_InServerSetupMenu( ))
		M_ClearMenus( );

	// [AK] Clear the map rotation when we leave the server.
	MAPROTATION_Construct( );

	// Set the network state back to single player.
	NETWORK_SetState( NETSTATE_SINGLE );

	// [BB] Reset gravity to its default, discarding the setting the server used.
	// Although this is not done for any other sv_* CVAR, it is necessary here,
	// since the server sent us level.gravity instead of its own sv_gravity value,
	// see SERVERCOMMANDS_SetGameModeLimits.
	sv_gravity.ResetToDefault();

	// [AK] We'll also restore any serverinfo CVars saved in our config and discard
	// all of the server's settings. This is especially so that the server's settings
	// don't overwrite ours if they're archived later.
	if ( cl_keepserversettings == false )
		CLIENT_RestoreServerInfoCVars( );

	// If we're recording a demo, then finish it!
	if ( CLIENTDEMO_IsRecording( ))
		CLIENTDEMO_FinishRecording( );

	// [BB] Also, if we're playing a demo, finish it
	if ( CLIENTDEMO_IsPlaying( ))
		CLIENTDEMO_FinishPlaying( );

	// [BB] If the server assigned a different name to us, reset that now.
	if ( strcmp ( static_cast<const char*>(name), players[consoleplayer].userinfo.GetName() ) != 0 )
		D_SetupUserInfo ();
}

//*****************************************************************************
//
void CLIENT_SendCmd( void )
{		
	if (( gametic < 1 ) ||
		( players[consoleplayer].mo == NULL ) ||
		(( gamestate != GS_LEVEL ) && ( gamestate != GS_INTERMISSION )))
	{
		return;
	}

	// If we're at intermission, and toggling our "ready to go" status, tell the server.
	if ( gamestate == GS_INTERMISSION )
	{
		DWORD buttons = players[consoleplayer].cmd.ucmd.buttons;
		DWORD oldButtons = players[consoleplayer].oldbuttons;

		// [AK] Also toggle our "ready to go" status if we have auto-ready enabled, but do this only once.
		if ((( players[consoleplayer].statuses & PLAYERSTATUS_READYTOGOON ) == false ) &&
			(( cl_autoready ) || (( buttons ^ oldButtons ) && ( buttons & oldButtons ) == oldButtons )))
		{
			CLIENTCOMMANDS_ReadyToGoOn( );
		}

		players[consoleplayer].oldbuttons = players[consoleplayer].cmd.ucmd.buttons;
		return;
	}

	// [MGOOOOOO] features/net-snapshot: where we look from, by which the server culls our sounds and effects.
	zx::netsnapshot::TellView( );

	// Don't send movement information if we're spectating!
	if ( players[consoleplayer].bSpectating )
	{
		if (( gametic % ( TICRATE * 2 )) == 0 )
		{
			// Send the gametic.
			CLIENTCOMMANDS_SpectateInfo( );
		}

		return;
	}

	// Send the move header and the gametic.
	CLIENTCOMMANDS_ClientMove( );

	// [AK] If we had recently sent out a weapon select command, try sending out backup copies of
	// it in case it doesn't reach the server. Only do this a few times.
	if ( cl_backupcommands > 0 )
		CLIENTCOMMANDS_SendBackupWeaponSelect( );
}

//*****************************************************************************
//
void CLIENT_WaitForServer( void )
{
	if ( players[consoleplayer].bSpectating )
	{
		// If the last time we heard from the server exceeds five seconds, we're lagging!
		if ((( gametic - CLIENTDEMO_GetGameticOffset( ) - g_ulLastServerTick ) >= ( TICRATE * 5 )) &&
			(( gametic - CLIENTDEMO_GetGameticOffset( )) > ( TICRATE * 5 )))
		{
			g_bServerLagging = true;
		}
	}
	else
	{
		// If the last time we heard from the server exceeds one second, we're lagging!
		if ((( gametic - CLIENTDEMO_GetGameticOffset( ) - g_ulLastServerTick ) >= TICRATE ) &&
			(( gametic - CLIENTDEMO_GetGameticOffset( )) > TICRATE ))
		{
			g_bServerLagging = true;
		}
	}
}

//*****************************************************************************
//
void CLIENT_AuthenticateLevel( const char *pszMapName )
{
	// [BB] Check if the wads contain the map at all. If not, don't send any checksums.
	MapData *map = P_OpenMapData( pszMapName, false );

	if ( map )
	{
		BYTE checksum[16];
		map->GetChecksum( checksum );
		g_LocalBuffer.ByteStream.WriteBuffer( checksum, sizeof checksum );
		delete map;
	}
	else
	{
		Printf( "CLIENT_AuthenticateLevel: Map %s not found!\n", pszMapName );
	}
}

//*****************************************************************************
//
// [MGOOOOOO] Draws the particles this client's options ask of a puff or blood the server made; true where they take its place.
bool CLIENT_DrawnAsParticles( const PClass *pType, fixed_t X, fixed_t Y, fixed_t Z )
{
	// Handle sprite/particle display options.
	if ( stricmp( pType->TypeName.GetChars( ), "blood" ) == 0 )
	{
		if ( cl_bloodtype >= 1 )
		{
			angle_t	Angle;

			Angle = ( M_Random( ) - 128 ) << 24;
			P_DrawSplash2( 32, X, Y, Z, Angle, 2, 0 );
		}

		// Just do particles.
		if ( cl_bloodtype == 2 )
			return true;
	}

	if ( stricmp( pType->TypeName.GetChars( ), "BulletPuff" ) == 0 )
	{
		if ( cl_pufftype )
		{
			angle_t	Angle;

			Angle = ( M_Random( ) - 128 ) << 24;
			P_DrawSplash2( 32, X, Y, Z, Angle, 1, 1 );
			return true;
		}
	}
	return false;
}

//*****************************************************************************
//
AActor *CLIENT_SpawnThing( const PClass *pType, fixed_t X, fixed_t Y, fixed_t Z, unsigned short netID, BYTE spawnFlags )
{
	AActor			*pActor;

	// Only spawn actors if we're actually in a level.
	if ( gamestate != GS_LEVEL )
		return ( NULL );

	if ( pType == NULL )
		return NULL;

	// Potentially print the name, position, and network ID of the thing spawning.
	if ( cl_showspawnnames )
		Printf( "Name: %s: (%d, %d, %d), %u\n", pType->TypeName.GetChars( ), X >> FRACBITS, Y >> FRACBITS, Z >> FRACBITS, netID );

	// If there's already an actor with the network ID of the thing we're spawning, kill it!
	pActor = CLIENT_FindThingByNetID( netID );
	if ( pActor )
	{
#ifdef	_DEBUG
		if ( pActor == players[consoleplayer].mo )
		{
			Printf( "CLIENT_SpawnThing: WARNING! Tried to delete console player's body! netID = %u\n", netID );
			return NULL;
		}
#endif
		pActor->Destroy( );
	}

	if ( CLIENT_DrawnAsParticles( pType, X, Y, Z ))
		return ( NULL );

	bool levelThing = ((spawnFlags & SPAWNFLAG_LEVELTHING) != 0);

	// Now that all checks have been done, spawn the actor.
	pActor = AActor::StaticSpawn( pType, X, Y, Z, NO_REPLACE, levelThing );
	if ( pActor )
	{
		// [BB] Calling StaticSpawn with "levelThing == true" will prevent
		// BeginPlay from being called on pActor, so we have to do this manually.
		// [EP] Don't forget to drop the DROPPED flag if it wasn't present. See the comment in AActor::LevelSpawned for the reason.
		if ( levelThing ) {
			pActor->BeginPlay ();
			zx::cells::Refresh (pActor);	// [Doruk-Aksoy] features/blockmap-filter: BeginPlay may resize what it linked
			if (!(pActor->GetDefault()->flags & MF_DROPPED))
			{
				pActor->flags &= ~MF_DROPPED;
			}
		}

		pActor->NetID = netID;
		g_ActorNetIDList.useID( netID, pActor );

		// [rc4l] Adapted from zandronum@4c658ffc6887bed07f7f9bf31add527be90ef2c6: StaticSpawn already set the spawn point, its height above the floor, which an absolute Z here broke.

		// [Zalewa] Bullet puffs don't do 3D floor checks server-side.
		if (!(spawnFlags & SPAWNFLAG_PUFF))
		{
			// [BB] The "Spawn" call apparently doesn't properly take into account 3D floors,
			// so we have to explicitly adjust the floor again.
			P_FindFloorCeiling ( pActor, FFCF_SAMESECTOR | FFCF_ONLY3DFLOORS | FFCF_3DRESTRICT );
		}

		// [Doruk-Aksoy] A spawn reads only the floor under the centre, so a monster the server holds across narrow steps, sent to a late joiner, fell below them; its floor is the box's, never above the server's height.
		// [Doruk-Aksoy] After the 3D-floor pass above, which set the floor under the centre again and undid this when it ran first.
		if (( pActor->flags & ( MF_NOGRAVITY | MF_MISSILE | MF_NOBLOCKMAP )) == 0 )
		{
			const fixed_t oldceilingz = pActor->ceilingz;
			P_FindFloorCeiling( pActor );
			pActor->floorz = fixed_t::FromRaw( zx::netclient::ComputeServerHeldFloorZ( pActor->floorz.Raw( ), pActor->z.Raw( ), false ));
			if ( pActor->ceilingz < pActor->z + pActor->height )
				pActor->ceilingz = oldceilingz;
		}

		// [BB] The current position of the actor comes straight from the server, so it's safe
		// to assume that it's correct and thus a valid value for the last updated position.
		pActor->lastX = X;
		pActor->lastY = Y;
		pActor->lastZ = Z;

		// Whenever blood spawns, its velz is always 2 * FRACUNIT.
		if ( stricmp( pType->TypeName.GetChars( ), "blood" ) == 0 )
			pActor->velz = FRACUNIT*2;

		// Allow for client-side body removal in invasion mode.
		if ( invasion )
			pActor->SetExt(&ZxActorExt::InvasionWave, INVASION_GetCurrentWave( ));
	}
	else
		CLIENT_PrintWarning( "CLIENT_SpawnThing: Failed to spawn actor %s with id %u\n", pType->TypeName.GetChars( ), netID );

	// [MGOOOOOO] features/net-snapshot: none for a thing a mirror drew and took away before its command came.
	return ( zx::netsnapshot::TakeLateCopy( pActor ));
}

//*****************************************************************************
//
void CLIENT_SpawnMissile( const PClass *pType, fixed_t X, fixed_t Y, fixed_t Z, fixed_t VelX, fixed_t VelY, fixed_t VelZ, unsigned short netID, unsigned short targetNetID )
{
	AActor				*pActor;

	// Only spawn missiles if we're actually in a level.
	if ( gamestate != GS_LEVEL )
		return;

	if ( pType == NULL )
		return;

	// Potentially print the name, position, and network ID of the thing spawning.
	if ( cl_showspawnnames )
		Printf( "Name: %s: (%d, %d, %d), %u\n", pType->TypeName.GetChars( ), X >> FRACBITS, Y >> FRACBITS, Z >> FRACBITS, netID );

	// If there's already an actor with the network ID of the thing we're spawning, kill it!
	pActor = CLIENT_FindThingByNetID( netID );
	if ( pActor )
	{
		pActor->Destroy( );
	}

	// Now that all checks have been done, spawn the actor.
	pActor = Spawn( pType, X, Y, Z, NO_REPLACE );
	if ( pActor == NULL )
	{
		CLIENT_PrintWarning( "CLIENT_SpawnMissile: Failed to spawn missile: %u\n", netID );
		return;
	}

	// Set the thing's velocity.
	pActor->velx = VelX;
	pActor->vely = VelY;
	pActor->velz = VelZ;

	// Derive the thing's angle from its velocity.
	pActor->angle = R_PointToAngle2( 0, 0, VelX, VelY );

	pActor->NetID = netID;
	g_ActorNetIDList.useID( netID, pActor );

	// [RK] Moved this up since we need the target before we play the sound.
	pActor->target = CLIENT_FindThingByNetID( targetNetID );

	// [rc4l] features/net-snapshot: the missile's launch sound, or its shooter's under MF_SPAWNSOUNDSOURCE, unless the server sends it.
	zx::netsnapshot::PlayLaunchSound( pActor );

	// [MGOOOOOO] As in CLIENT_SpawnThing, a missile already over is heard launch and not seen again.
	zx::netsnapshot::TakeLateCopy( pActor );
}

//*****************************************************************************
//
void CLIENT_MoveThing( AActor *pActor, fixed_t X, fixed_t Y, fixed_t Z )
{
	if (( pActor == NULL ) || ( gamestate != GS_LEVEL ))
		return;

	pActor->SetOrigin( X, Y, Z );

	// [BB] SetOrigin doesn't set the actor's floorz value properly, so we need to correct this.
	if ( ( pActor->flags & MF_NOBLOCKMAP ) == false )
	{
		// [BB] Unfortunately, P_OldAdjustFloorCeil messes up the floorz value under some circumstances.
		// Save the old value, so that we can restore it if necessary.
		// [EP] It seems it messes also with the ceilingz value.
		fixed_t oldceilingz = pActor->ceilingz;
		const fixed_t oldfloorz = pActor->floorz;	// [MGOOOOOO] features/reverse-gravity: a reversed actor's head plane, kept as the ceiling is
		const bool positionGood = P_OldAdjustFloorCeil( pActor );
		// [Doruk-Aksoy] P_CheckPosition stops at the first actor this one touches, before it reads a line, so the floor is read from the map's lines alone.
		if ( zx::netclient::ComputeRereadFloorFromLines( positionGood, NETWORK_IsConsolePlayer( pActor )))
			P_FindFloorCeiling( pActor );
		// [MGOOOOOO] features/reverse-gravity: a reversed actor's ground is its ceiling, held as the floor is below.
		if ( zx::reversegravity::Reversed( pActor ))
		{
			const zx::reversegravity::Planes held = zx::reversegravity::ComputeReversedHeldPlanes( NETWORK_IsConsolePlayer( pActor ), pActor->z.Raw( ), pActor->height.Raw( ),
				{ pActor->floorz.Raw( ), pActor->ceilingz.Raw( ) }, { oldfloorz.Raw( ), oldceilingz.Raw( ) } );
			pActor->floorz = fixed_t::FromRaw( held.floorZ );
			pActor->ceilingz = fixed_t::FromRaw( held.ceilingZ );
			return;
		}
		// [Doruk-Aksoy] A box floor above the server's height becomes that height, not the floor under the centre SetOrigin left, which gravity dropped a monster spanning narrow steps to.
		pActor->floorz = fixed_t::FromRaw( zx::netclient::ComputeServerHeldFloorZ( pActor->floorz.Raw( ), pActor->z.Raw( ), NETWORK_IsConsolePlayer( pActor ) ));
		// [BB] An actor can't be below its floorz, if the value is correct.
		// In this case, P_OldAdjustFloorCeil apparently didn't work, so revert to the old value.
		// [BB] But don't do this for the console player, it messes up the prediction.
		// [EP] Ditto for ceilingz.
		if (( NETWORK_IsConsolePlayer ( pActor ) == false ) && ( pActor->ceilingz < pActor->z + pActor->height ))
			pActor->ceilingz = oldceilingz;
	}
}

//*****************************************************************************
//
void CLIENT_AdjustPredictionToServerSideConsolePlayerMove( fixed_t X, fixed_t Y, fixed_t Z )
{
	CLIENT_PREDICT_SetPosition( X, Y, Z );
	CLIENT_PREDICT_PlayerTeleported( );
	// [Kaori-Chani] A spawn, a teleport or a script's move: no shot starts from before it.
	UNLAGGED_ForgetOwnPast( &players[consoleplayer] );
}

//*****************************************************************************
//
// [WS] These are specials checks for client-side actors of whether or not they are
// allowed to move through other actors/walls/ceilings/floors.
bool CLIENT_CanClipMovement( AActor *pActor )
{
	// [WS] If it's not a client, of course clip its movement.
	if ( NETWORK_InClientMode() == false )
		return true;

	// [Dusk] Clients clip missiles the server has no control over.
	if ( NETWORK_IsActorClientHandled ( pActor ) )
		return true;

	// [BB] The client needs to clip its own movement for the prediction.
	if ( pActor->player == &players[consoleplayer] )
		return true;

	// [WS] Non-bouncing client missiles do not get their movement clipped.
	// [AK] Don't clip the missile's movement if it also can't climb up steps.
	if ( pActor->flags & MF_MISSILE && !pActor->BounceFlags && ( pActor->flags6 & MF6_STEPMISSILE ) == false )
		return false;

	return true;
}

//*****************************************************************************
bool CLIENT_HasRCONAccess()
{
	return g_HasRCONAccess;
}

//*****************************************************************************
bool CLIENT_GainingRCONAccess()
{
	return g_GainingRCONAccess;
}

//*****************************************************************************
//
AActor *CLIENT_FindThingByNetID( unsigned short netID )
{
    return ( g_ActorNetIDList.findPointerByID( netID ));
}

//*****************************************************************************
//
void CLIENT_RestoreSpecialPosition( AActor *pActor )
{
	CALL_ACTION(A_RestoreSpecialPosition, pActor);
}

//*****************************************************************************
//
void CLIENT_RestoreSpecialDoomThing( AActor *pActor, bool bFog )
{
	// [Kaori-Chani] features/net-snapshot: a copy behind a mirror is answered there, the
	// record drawing the item while this copy stays hidden.
	if ( zx::netsnapshot::RespawnBehindMirror( pActor, bFog ))
		return;

	// Change an actor that's been put into a hidden for respawning back to its spawn state
	// (respawning it). The reason we need to duplicate this function (this same code basically
	// exists in A_RestoreSpecialDoomThing( )) is because normally, when items are touched and
	// we want to respawn them, we put them into a hidden state, with the first frame being 1050
	// ticks long. Once that frame is finished, it calls A_ResotoreSpecialDoomThing and Position.
	// We don't want that to happen on the client end, because we don't want items to respawn on
	// the client end. However, there really is no good way to do that. If we don't call the
	// function while in client mode, items won't respawn at all. We could do it with external
	// variables, but that's just not clean. We could just not tick actors, but we definitely 
	// don't want that. Anyway, the solution we're going to use here is to break out of restore
	// special doomthing( ) if we're in client mode to avoid client-side respawning, and just
	// call a different function all together when the server wants us to respawn an item that
	// does basically the same thing.

	// Make the item visible and touchable again.
	pActor->renderflags &= ~RF_INVISIBLE;
	pActor->flags |= MF_SPECIAL;

	if (( pActor->GetDefault( )->flags & MF_NOGRAVITY ) == false )
		pActor->flags &= ~MF_NOGRAVITY;

	// Should this item even respawn?
	// [BB] You can call DoRespawn only on AInventory and descendants.
	if ( !(pActor->IsKindOf( RUNTIME_CLASS( AInventory ))) )
		return;
	if ( static_cast<AInventory *>( pActor )->DoRespawn( ))
	{
		// Put the actor back to its spawn state.
		pActor->SetState( pActor->SpawnState );

		// Play the spawn sound, and make a little fog.
		if ( bFog )
		{
			S_Sound( pActor, CHAN_VOICE, "misc/spawn", 1, ATTN_IDLE );
			Spawn( "ItemFog", pActor->x, pActor->y, pActor->z, ALLOW_REPLACE );
		}
	}
}

//*****************************************************************************
//
AInventory *CLIENT_FindPlayerInventory( ULONG ulPlayer, const PClass *pType )
{
	AInventory		*pInventory;

	// Try to find this object within the player's personal inventory.
	pInventory = players[ulPlayer].mo->FindInventory( pType );

	// If the player doesn't have this type, give it to him.
	if ( pInventory == NULL )
		pInventory = players[ulPlayer].mo->GiveInventoryType( pType );

	// If he still doesn't have the object after trying to give it to him... then YIKES!
	if ( pInventory == NULL )
		CLIENT_PrintWarning( "CLIENT_FindPlayerInventory: Failed to give inventory type, %s!\n", pType->TypeName.GetChars( ));

	return ( pInventory );
}

//*****************************************************************************
//
AInventory *CLIENT_FindPlayerInventory( ULONG ulPlayer, const char *pszName )
{
	const PClass	*pType;

	pType = PClass::FindClass( pszName );
	if ( pType == NULL )
		return ( NULL );

	return ( CLIENT_FindPlayerInventory( ulPlayer, pType ));
}

//*****************************************************************************
//
/* [BB] Causes major problems with Archviles at the moment, therefore deactivated.
void CLIENT_RemoveMonsterCorpses( void )
{
	AActor	*pActor;
	ULONG	ulMonsterCorpseCount;

	// Allow infinite corpses.
	if ( cl_maxmonstercorpses == 0 )
		return;

	// Initialize the number of corpses.
	ulMonsterCorpseCount = 0;

	TThinkerIterator<AActor> iterator;
	while (( pActor = iterator.Next( )))
	{
		if (( pActor->IsKindOf( RUNTIME_CLASS( APlayerPawn )) == true ) ||
			!( pActor->flags & MF_CORPSE ))
		{
			continue;
		}

		ulMonsterCorpseCount++;
		if ( ulMonsterCorpseCount >= cl_maxmonstercorpses )
		{
			pActor->Destroy( );
		}
	}
}
*/

//*****************************************************************************
//
sector_t *CLIENT_FindSectorByID( ULONG ulID )
{
	if ( ulID >= static_cast<ULONG>(numsectors) )
		return ( NULL );

	zx::netclient::NoteMapWrite( );   // [Doruk-Aksoy] the spec's commands that name one write it, all but a sector's sounds
	sectors[ulID].NoteChanged( );   // [Doruk-Aksoy] features/gamecopy: so a client's fill compares it, a sound's lookup costing one compare
	return ( &sectors[ulID] );
}

//*****************************************************************************
//
line_t *CLIENT_FindLineByID( ULONG lineID )
{
	if ( lineID >= static_cast<ULONG>( numlines ) )
		return ( NULL );

	zx::netclient::NoteMapWrite( );   // [Doruk-Aksoy] the spec's commands that name one write it, all but a sector's sounds
	lines[lineID].NoteChanged( );   // [Doruk-Aksoy] features/gamecopy: so a client's fill compares it
	return ( &lines[lineID] );
}

//*****************************************************************************
//
side_t *CLIENT_FindSideByID( ULONG sideID )
{
	if ( sideID >= static_cast<ULONG>( numsides ) )
		return ( NULL );

	zx::netclient::NoteMapWrite( );   // [Doruk-Aksoy] the spec's commands that name one write it, all but a sector's sounds
	return ( &sides[sideID] );
}

//*****************************************************************************
//
bool CLIENT_IsParsingPacket( void )
{
	return ( g_bIsParsingPacket );
}

//*****************************************************************************
//
void CLIENT_ResetConsolePlayerCamera( void )
{
	// [rc4l] Ported from zandronum@8082d083b3c4b1994c59097964cd274fd2f0bf3f: no teleport to a spied player when the console player has no body yet.
	AActor *oldCamera = players[consoleplayer].camera;

	// [AK] Check if we were looking through another player's eyes.
	if (( players[consoleplayer].mo != nullptr ) && ( oldCamera != nullptr ) && ( oldCamera->player != nullptr ))
	{
		// [AK] Teleport to the player's body if we want to.
		if (( cl_telespy ) && ( players[consoleplayer].bSpectating ))
		{
			P_TeleportMove( players[consoleplayer].mo, oldCamera->x, oldCamera->y, oldCamera->z, false );
			players[consoleplayer].mo->angle = oldCamera->angle;
			players[consoleplayer].mo->pitch = oldCamera->pitch;
		}
	}

	players[consoleplayer].camera = players[consoleplayer].mo;
	if ( players[consoleplayer].camera != NULL )
		S_UpdateSounds( players[consoleplayer].camera );
	if ( StatusBar != NULL )
		StatusBar->AttachToPlayer( &players[consoleplayer] );
}

//*****************************************************************************
//
void PLAYER_ResetPlayerData( player_t *pPlayer )
{
	pPlayer->mo = NULL;
	pPlayer->playerstate = 0;
	pPlayer->cls = 0;
	pPlayer->DesiredFOV = 0;
	pPlayer->FOV = 0;
	pPlayer->viewz = 0;
	pPlayer->viewheight = 0;
	pPlayer->deltaviewheight = 0;
	pPlayer->bob = 0;
	pPlayer->velx = 0;
	pPlayer->vely = 0;
	pPlayer->centering = 0;
	pPlayer->turnticks = 0;
	pPlayer->oldbuttons = 0;
	pPlayer->attackdown = 0;
	pPlayer->health = 0;
	pPlayer->inventorytics = 0;
	pPlayer->CurrentPlayerClass = 0;
	pPlayer->backpack = 0;
	pPlayer->fragcount = 0;
	pPlayer->ReadyWeapon = 0;
	pPlayer->PendingWeapon = 0;
	pPlayer->cheats = 0;
	pPlayer->refire = 0;
	pPlayer->killcount = 0;
	pPlayer->itemcount = 0;
	pPlayer->secretcount = 0;
	pPlayer->damagecount = 0;
	pPlayer->bonuscount = 0;
	pPlayer->hazardcount = 0;
	pPlayer->poisoncount = 0;
	pPlayer->poisoner = 0;
	pPlayer->attacker = 0;
	pPlayer->extralight = 0;
	pPlayer->morphTics = 0;
	pPlayer->PremorphWeapon = 0;
	pPlayer->chickenPeck = 0;
	pPlayer->jumpTics = 0;
	pPlayer->respawn_time = 0;
	pPlayer->camera = 0;
	pPlayer->air_finished = 0;
	pPlayer->BlendR = 0;
	pPlayer->BlendG = 0;
	pPlayer->BlendB = 0;
	pPlayer->BlendA = 0;
// 		pPlayer->LogText(),
	pPlayer->crouching = 0;
	pPlayer->crouchdir = 0;
	pPlayer->crouchfactor = 0;
	pPlayer->crouchoffset = 0;
	pPlayer->crouchviewdelta = 0;
	pPlayer->bOnTeam = 0;
	pPlayer->Team = 0;
	pPlayer->lPointCount = 0;
	pPlayer->ulDeathCount = 0;
	pPlayer->lastRespawnTick = 0;
	PLAYER_ResetSpecialCounters ( pPlayer );
	pPlayer->statuses = 0;
	pPlayer->bSpectating = 0;
	pPlayer->ignoreChat.Reset( );
	pPlayer->ignoreVoice.Reset( );
	pPlayer->bDeadSpectator = 0;
	pPlayer->ulLivesLeft = 0;
	pPlayer->bStruckPlayer = 0;
	pPlayer->pIcon = 0;
	pPlayer->MaxHealthBonus = 0;
	pPlayer->ulWins = 0;
	pPlayer->pSkullBot = 0;
	pPlayer->bIsBot = 0;
	pPlayer->ulPing = 0;
	pPlayer->ulPingAverages = 0;
	pPlayer->connectionStrength = 0;
	pPlayer->ulCountryIndex = 0;
	pPlayer->pCorpse = NULL;
	pPlayer->OldPendingWeapon = 0;
	pPlayer->bSpawnTelefragged = 0;
	pPlayer->ulTime = 0;

	memset( &pPlayer->cmd, 0, sizeof( pPlayer->cmd ));
	if (( pPlayer - players ) != consoleplayer )
	{
		pPlayer->userinfo.Reset();
	}
	else
	{
		CLIENT_PREDICT_Construct();
	}
	// [overlay] Drop overlays and deactivate the reserved layers.
	pPlayer->psprites.ResetToReserved();

	// [AK] Clear the player's medals.
	MEDAL_ResetPlayerMedals( static_cast<ULONG>( pPlayer - players ), true );
}

//*****************************************************************************
//
LONG CLIENT_AdjustDoorDirection( LONG lDirection )
{
	lDirection -= 1;

	// Not a valid door direction.
	if (( lDirection < -1 ) || ( lDirection > 2 ))
		return ( INT_MAX );

	return ( lDirection );
}

//*****************************************************************************
//
LONG CLIENT_AdjustFloorDirection( LONG lDirection )
{
	lDirection -= 1;

	// Not a valid door direction.
	if (( lDirection < -1 ) || ( lDirection > 1 ))
		return ( INT_MAX );

	return ( lDirection );
}

//*****************************************************************************
//
LONG CLIENT_AdjustCeilingDirection( LONG lDirection )
{
	lDirection -= 1;

	// Not a valid door direction.
	if (( lDirection < -1 ) || ( lDirection > 1 ))
		return ( INT_MAX );

	return ( lDirection );
}

//*****************************************************************************
//
LONG CLIENT_AdjustElevatorDirection( LONG lDirection )
{
	lDirection -= 1;

	// Not a valid door direction.
	if (( lDirection < -1 ) || ( lDirection > 1 ))
		return ( INT_MAX );

	return ( lDirection );
}

//*****************************************************************************
//
void CLIENT_LogHUDMessage( const char *pszString, LONG lColor )
{
	static const char	szBar[] = TEXTCOLOR_ORANGE "\n\35\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36"
"\36\36\36\36\36\36\36\36\36\36\36\36\37" TEXTCOLOR_NORMAL "\n";
	static const char	szLogBar[] = "\n<------------------------------->\n";
	char				acLogColor[3];

	acLogColor[0] = '\x1c';
	acLogColor[1] = zx::acsparity::ComputeHudLogColour( lColor, NUM_TEXT_COLORS, CR_UNTRANSLATED );	// [Doruk-Aksoy] Every text colour, as UZDoom.
	acLogColor[2] = '\0';

	AddToConsole( -1, szBar );
	AddToConsole( -1, acLogColor );
	AddToConsole( -1, pszString );
	AddToConsole( -1, szBar );

	// If we have a log file open, log it too.
	if ( Logfile )
	{
		fputs( szLogBar, Logfile );
		fputs( pszString, Logfile );
		fputs( szLogBar, Logfile );
		fflush( Logfile );
	}
}

//*****************************************************************************
//
void CLIENT_UpdatePendingWeapon( const player_t *pPlayer )
{
	// [BB] Only the client needs to do this.
	if ( NETWORK_GetState( ) != NETSTATE_CLIENT )
		return;

	// [BB] Invalid argument, nothing to do.
	if ( pPlayer == NULL )
		return;

	// [BB] The current PendingWeapon is invalid.
	if ( ( pPlayer->PendingWeapon == WP_NOCHANGE ) || ( pPlayer->PendingWeapon == NULL ) )
		return;

	// [BB] A client only needs to handle its own weapon changes.
	if ( static_cast<LONG>( pPlayer - players ) == consoleplayer )
	{
		CLIENTCOMMANDS_WeaponSelect( pPlayer->PendingWeapon->GetClass( ));

		if ( CLIENTDEMO_IsRecording( ))
			CLIENTDEMO_WriteLocalCommand( CLD_LCMD_INVUSE, pPlayer->PendingWeapon->GetClass( )->TypeName.GetChars( ) );
	}
}

//*****************************************************************************
//
void CLIENT_SetActorToLastDeathStateFrame ( AActor *pActor )
{
	FState	*pDeadState = pActor->FindState( NAME_Death );
	FState	*pBaseState = NULL;

	do
	{
		pBaseState = pDeadState;
		if ( pBaseState != NULL )
		{
			pActor->SetState( pBaseState, true );
			pDeadState = pBaseState->GetNextState( );
		}
	} while (( pDeadState != NULL ) && ( pDeadState == pBaseState + 1 ) && ( pBaseState->GetTics() != -1 ) );
	// [BB] The "pBaseState->GetTics() != -1" check prevents jumping over frames with ininite duration.
	// This matters if the death state is not ended by "Stop".
}

//*****************************************************************************
//
// [TP] For the code generator -- turns an actor net ID into an actor class
// - subclass is the subclass the actor must be an instance of (AActor * if no specific specialization)
// - allowNull is true of the result value is allowed to be NULL
// - commandName is the name of the command, used in warnings
// - parameterName is the name of the parameter, used in warnings
// - actor is a reference to the desired actor pointer.
//
// 'actor' MUST be either NULL or an instance of the provided subclass!
//
bool CLIENT_ReadActorFromNetID( unsigned short netID, const PClass *subclass, bool allowNull, AActor *&actor,
								const char *commandName, const char *parameterName )
{
	actor = CLIENT_FindThingByNetID( netID );

	// [Kaori-Chani] features/net-snapshot: an id with no legacy actor may still have a mirror,
	// which a few commands can use; the module decides which, and counts how each resolved.
	zx::netsnapshot::ResolveThroughMirror( netID, subclass, actor, commandName );

	if ( actor && ( actor->IsKindOf( subclass ) == false ))
	{
		if ( allowNull == false )
		{
			CLIENT_PrintWarning( "%s: %s (%s) does not derive from %s\n",
				commandName, parameterName, actor->GetClass()->TypeName.GetChars(), subclass->TypeName.GetChars() );
			return false;
		}
		actor = NULL;
	}

	if (( actor == NULL ) && ( allowNull == false ))
	{
		CLIENT_PrintWarning( "%s: couldn't find %s: %u\n", commandName, parameterName, netID );
		return false;
	}

	return true;
}

//*****************************************************************************
//*****************************************************************************
//
void ServerCommands::Header::Execute()
{
	// This is the # of the packet the server has sent us.
    // This function shouldn't ever be called since the packet header is parsed seperately.
}
//*****************************************************************************
//
/*
static void client_ResetSequence( BYTESTREAM_s *pByteStream )
{
//	Printf( "SEQUENCE RESET! g_lLastParsedSequence = %d\n", g_lLastParsedSequence );
	g_lLastParsedSequence = g_lHighestReceivedSequence - 2;
}
*/
//*****************************************************************************
//
void ServerCommands::Ping::Execute()
{
	// We send the time back to the server, so that it can tell how many milliseconds passed since it sent the
	// ping message to us.
	// [Doruk-Aksoy] Advanced by how long the datagram waited here, as a threaded client parses it up to a tic after it arrived.
	CLIENTCOMMANDS_Pong( zx::netclient::ComputePongTime( time, zx::netclient::ParseClockMS( ), I_MSTime( )));
}

//*****************************************************************************
//
void ServerCommands::BeginSnapshot::Execute()
{
	zx::netclient::NoteMapWrite( );   // [Doruk-Aksoy] voids the tic's end scan of the map
	// Display in the console that we're receiving a snapshot.
	Printf( "Receiving snapshot...\n" );

	// [Kaori-Chani] features/net-snapshot: this update re-sends them all, so a repeated one
	// would double them.
	zx::netsnapshot::SpecialClearForFullUpdate( );

	// Set the client connection state to receiving a snapshot. This disables things like
	// announcer sounds.
	CLIENT_SetConnectionState( CTS_RECEIVINGSNAPSHOT );
	// [BB] If we don't receive the full snapshot in time, we need to request what's missing eventually.
	g_ulRetryTicks = GAMESTATE_RESEND_TIME;
}

//*****************************************************************************
//
void ServerCommands::EndSnapshot::Execute()
{
	// We're all done! Set the new client connection state to active.
	CLIENT_SetConnectionState( CTS_ACTIVE );
	zx::netclient::ForgetRejoin( );

	// [rc4l] Remember this server, whichever way we got here.
	//
	// Hooked at the moment the connection COMPLETES rather than at either place that starts one:
	// the browser's join had its own hook and the console's connect had none, so typing an address
	// left nothing to come back to. Every route ends here, and ending here also means we never
	// record a server we failed to reach.
	zx::Continue_NoteJoined( );

	// [rc4l] Anonymous accounts: open the identity exchange now that we are a client the server
	// will take commands from. Doing it during the level check was too early, and the hello was

	// Display in the console that we have the snapshot now.
	Printf( "Snapshot received.\n" );

	// Hide the console.
	C_HideConsole( );

	// Make the view active.
	viewactive = true;

	// Clear the notify strings.
	C_FlushDisplay( );

	// Now that we've received the snapshot, create the status bar.
	if ( StatusBar != NULL )
	{
		StatusBar->Destroy();
		StatusBar = NULL;
	}

	StatusBar = CreateStatusBar ();
	/*  [BB] Moved to CreateStatusBar()
	switch ( gameinfo.gametype )
	{
	case GAME_Doom:

		StatusBar = CreateDoomStatusBar( );
		break;
	case GAME_Heretic:

		StatusBar = CreateHereticStatusBar( );
		break;
	case GAME_Hexen:

		StatusBar = CreateHexenStatusBar( );
		break;
	case GAME_Strife:

		StatusBar = CreateStrifeStatusBar( );
		break;
	default:

		StatusBar = new FBaseStatusBar( 0 );
		break;
	}
	*/

	if ( StatusBar )
	{
		StatusBar->AttachToPlayer( &players[consoleplayer] );
		StatusBar->NewGame( );
	}

	// [AK] Reset the scoreboard.
	SCOREBOARD_Reset( );

	// [rc4l] If this is a server WE started, take administrator rights on it now.
	//
	// A player who launched a process should not be typing a password back to it. The secret was
	// generated at spawn, handed to the child on its command line, and never written down; presenting
	// it here is the last step of a handshake that began before the server existed.
	//
	// Bound to the ADDRESS WE STARTED, not to "is this loopback" -- see HostOwnsAddress. Keyed the
	// loose way, anyone who pointed a client at any local server would be handed admin on it.
	if ( zx::HostOwnsAddress( g_AddressServer.ToString( )))
	{
		CLIENTCOMMANDS_ChangeRCONStatus( true, zx::HostRconSecret( ));
		Printf( "You are the administrator of this server. Use rcon <command>.\n" );

		// Remembered so that leaving THIS connection stops THIS server, and a goodbye from an
		// earlier one cannot take down a later one. See CLIENT_QuitNetworkGame.
		g_ConnectedHostGeneration = zx::HostGeneration( );
	}

	// Display the message of the day.
	C_MOTDPrint( g_MOTD );
}

//*****************************************************************************
//
void ServerCommands::FullUpdateCompleted::Execute()
{
	// [BB] The server doesn't send any info with this packet, it's just there to allow us
	// keeping track of the current time so that we don't think we are lagging immediately after receiving a full update.
	g_ulEndFullUpdateTic = gametic;
	g_bFullUpdateIncomplete = false;
	g_bClientLagging = false;
	// [BB] Tell the server that we received the full update.
	CLIENTCOMMANDS_FullUpdateReceived();
}

//*****************************************************************************
//
void ServerCommands::SpawnPlayer::Execute()
{
	ULONG					ulPlayer = player - players;
	player_t				*pPlayer = player;
	APlayerPawn				*pActor;
	bool					bWasWatchingPlayer;
	bool					hadNoMorphLimitations = false;
	AActor					*pCameraActor;
	APlayerPawn				*pOldActor;

	if ( gamestate != GS_LEVEL )
	{
		CLIENT_PrintWarning( "SpawnPlayer: not in a level\n" );
		return;
	}

	AActor *pOldNetActor = g_ActorNetIDList.findPointerByID ( netid );

	// If there's already an actor with this net ID, kill it!
	if ( pOldNetActor != NULL )
	{
		pOldNetActor->Destroy( );
		g_ActorNetIDList.freeID ( netid );
	}

	// [BB] Potentially print the player number, position, and network ID of the player spawning.
	if ( cl_showspawnnames )
		Printf( "Player %d body: (%d, %d, %d), %u\n", static_cast<int>(ulPlayer), x >> FRACBITS, y >> FRACBITS, z >> FRACBITS, netid );

	// [AK] When this player respawns, any saved commands in their buffers are
	// now obsolete, so they must be removed.
	g_BufferedMoveCMDs[ulPlayer].cmds.Clear( );
	g_BufferedExtraDataCMDs[ulPlayer].cmds.Clear( );
	// [Kaori-Chani] features/net-snapshot: and so are a client script's looks on their last body.
	zx::netsnapshot::ForgetScriptLooks( ulPlayer );

	// [BB] Remember if we were already ignoring WeaponSelect commands. If so, the server
	// told us to ignore them and we need to continue to do so after spawning the player.
	const bool bSavedIgnoreWeaponSelect = CLIENT_GetIgnoreWeaponSelect ();
	// [BB] Don't let the client send the server WeaponSelect commands for all weapons that
	// are temporarily selected while getting the inventory. 
	CLIENT_IgnoreWeaponSelect ( true );

	if ( ulPlayer == static_cast<ULONG>( consoleplayer ))
	{
		// [AK] Keep track of the tic when we (re)entered the game.
		if (( priorState == PST_ENTER ) || ( priorState == PST_ENTERNOINVENTORY ) ||
			( priorState == PST_REBORN ) || ( priorState == PST_REBORNNOINVENTORY ))
		{
			g_ulFirstSpawnedTic = gametic;
			// [AK] Any backup commands we have saved are now invalid, so remove them.
			CLIENT_ClearBackupCommands( );
		}
	}
	else
	{
		// [BB] Possibly play a connect sound.
		if (( cl_connectsound ) && ( playeringame[ulPlayer] == false ) && ( isSpectating ) && ( CLIENT_GetConnectionState( ) != CTS_RECEIVINGSNAPSHOT ))
			S_Sound( CHAN_AUTO | CHAN_UI, "zandronum/connect", 1.f, ATTN_NONE );
	}

	// This player is now in the game!
	playeringame[ulPlayer] = true;
	pPlayer = &players[ulPlayer];

	// Kill the player's old icon if necessary.
	if ( pPlayer->pIcon )
	{
		pPlayer->pIcon->Destroy( );
		pPlayer->pIcon = NULL;
	}

	// If the console player is being respawned, and watching another player in demo
	// mode, allow the player to continue watching that player.
	// [AK] And also if the console player just became a dead spectator.
	if ((( pPlayer - players ) == consoleplayer ) &&
		( pPlayer->camera ) &&
		( pPlayer->camera != pPlayer->mo ) &&
		( CLIENTDEMO_IsPlaying( ) || isDeadSpectator ))
	{
		pCameraActor = pPlayer->camera;
	}
	else
		pCameraActor = NULL;

	// First, disassociate the player's corpse.
	bWasWatchingPlayer = false;
	pOldActor = pPlayer->mo;
	if ( pOldActor )
	{
		// If the player's old body is not in a death state, put the body into the last
		// frame of its death state.
		if ( pOldActor->health > 0 )
		{
			A_Unblock( pOldActor, true, true );

			// Put him in the last frame of his death state.
			CLIENT_SetActorToLastDeathStateFrame ( pOldActor );
		}

		// Check to see if the console player is spectating through this player's eyes.
		// If so, we need to reattach his camera to it when the player respawns.
		// [MGOOOOOO] features/net-snapshot: or through the head their body let go of.
		if ( pOldActor->CheckLocalView( consoleplayer ) || ( zx::netsnapshot::PlayerSeenFrom( players[consoleplayer].camera ) == static_cast<int>( ulPlayer )))
			bWasWatchingPlayer = true;

		// [AK] Check if the player's old body had NOMORPHLIMITATIONS enabled.
		// This is only relevant when the player is unmorphing.
		if ( pOldActor->PlayerFlags & PPF_NOMORPHLIMITATIONS )
			hadNoMorphLimitations = true;

		if (( priorState == PST_REBORN ) ||
			( priorState == PST_REBORNNOINVENTORY ) ||
			( priorState == PST_ENTER ) ||
			( priorState == PST_ENTERNOINVENTORY ) || isDeadSpectator)
		{
			// [BB] This will eventually free the player's body's network ID.
			G_QueueBody (pOldActor);
			pOldActor->player = NULL;
			pOldActor->id = -1;
			// [MGOOOOOO] features/net-snapshot: its mirror keeps the skin it wears.
			zx::netsnapshot::NoteBodyLeft( pOldActor );
		}
		else
		{
			pOldActor->Destroy( );
			pOldActor->player = NULL;
			pOldActor = NULL;
		}
	}

	// [BB] We may not filter coop inventory if the player changed the player class.
	// Thus we need to keep track of the old class.
	// [rc4l] Ported from zandronum@51c804da8b73f39759d9f89da4141ba38ce7e22d: the old class is an int, as the class number is.
	const int oldPlayerClass = pPlayer->CurrentPlayerClass;

	// Set up the player class.
	pPlayer->CurrentPlayerClass = clamp<int>( playerClass, 0, PlayerClasses.Size() -1 );
	pPlayer->cls = PlayerClasses[pPlayer->CurrentPlayerClass].Type;

	if ( isMorphed )
	{
		// [BB] We'll be casting the spawned body to APlayerPawn, so we must check
		// if the desired class is valid.
		if ( morphedClass && morphedClass->IsDescendantOf( RUNTIME_CLASS( APlayerPawn ) ) )
			pPlayer->cls = morphedClass;
	}

	// Spawn the body.
	pActor = static_cast<APlayerPawn *>( Spawn( pPlayer->cls, x, y, z, NO_REPLACE ));

	// [BB] If the player was morphed or unmorphed, we to substitute all pointers
	// to the old body to the new one. Otherwise (among other things) CLIENTSIDE
	// scripts will lose track of the player body as activator.
	if (pPlayer->mo && ( priorState == PST_LIVE ) && ( isMorphed != ( pPlayer->morphTics != 0 ) ) )
		DObject::StaticPointerSubstitution (pPlayer->mo, pActor);

	pPlayer->mo = pActor;
	pActor->player = pPlayer;
	pPlayer->playerstate = PST_LIVE;

	// If we were watching through this player's eyes, reattach the camera.
	if ( bWasWatchingPlayer )
		players[consoleplayer].camera = pPlayer->mo;
	zx::netsnapshot::TakeHead( ulPlayer, 0 );	// [MGOOOOOO] a new body is looked from itself

	// Set the network ID.
	pPlayer->mo->NetID = netid;
	g_ActorNetIDList.useID ( netid, pPlayer->mo );

	// Set the spectator variables [after G_PlayerReborn so our data doesn't get lost] [BB] Why?.
	// [BB] To properly handle that true spectators don't get default inventory, we need to set this
	// before calling G_PlayerReborn (which in turn calls GiveDefaultInventory).
	pPlayer->bSpectating = isSpectating;
	pPlayer->bDeadSpectator = isDeadSpectator;

	if (( priorState == PST_REBORN ) ||
		( priorState == PST_REBORNNOINVENTORY ) ||
		( priorState == PST_ENTER ) ||
		( priorState == PST_ENTERNOINVENTORY ) || isDeadSpectator)
	{
		G_PlayerReborn( pPlayer - players );
	}
	// [BB] The player possibly changed the player class, so we have to correct the health (usually done in G_PlayerReborn).
	else if ( priorState == PST_LIVE )
		pPlayer->health = pPlayer->mo->GetDefault ()->health;

	// Give all cards in death match mode.
	if ( deathmatch )
		pPlayer->mo->GiveDeathmatchInventory( );
	// [BC] Don't filter coop inventory in teamgame mode.
	// Special inventory handling for respawning in coop.
	// [BB] Also don't do so if the player changed the player class.
	else if (( teamgame == false ) &&
			 ( priorState == PST_REBORN ) &&
			 ( oldPlayerClass == pPlayer->CurrentPlayerClass ) &&
			 ( pOldActor ))
	{
		pPlayer->mo->FilterCoopRespawnInventory( pOldActor );
	}

	// Also, destroy all of the old actor's inventory.
	if ( pOldActor )
		pOldActor->DestroyAllInventory( );

	// If this is the console player, and he's spawned as a regular player, he's definitely not
	// in line anymore!
	if ((( pPlayer - players ) == consoleplayer ) && ( pPlayer->bSpectating == false ))
		JOINQUEUE_RemovePlayerFromQueue( consoleplayer );

	// Set the player's bot status.
	pPlayer->bIsBot = isBot;

	// [AK] If this player is a bot, set their country index to LAN.
	if ( pPlayer->bIsBot )
		pPlayer->ulCountryIndex = COUNTRYINDEX_LAN;

	// [BB] If this if not "our" player, clear the weapon selected from the inventory and wait for
	// the server to tell us the selected weapon.
	if ( ( ( pPlayer - players ) != consoleplayer ) && ( pPlayer->bIsBot == false ) )
		PLAYER_ClearWeapon ( pPlayer );

	// [GRB] Reset skin
	pPlayer->userinfo.SkinNumChanged ( R_FindSkin (skins[pPlayer->userinfo.GetSkin()].name, pPlayer->CurrentPlayerClass) );

	// [WS] Don't set custom skin color when the player is morphed.
	// [BB] In team games (where we assume that all players are on a team), we allow the team color for morphed players.
	if (!(pActor->flags2 & MF2_DONTTRANSLATE) && ( !isMorphed || ( GAMEMODE_GetCurrentFlags() & GMF_PLAYERSONTEAMS )))
	{
		// [RH] Be sure the player has the right translation
		R_BuildPlayerTranslation ( ulPlayer );

		// [RH] set color translations for player sprites
		pActor->Translation = TRANSLATION( TRANSLATION_Players, ulPlayer );
	}
	pActor->angle = angle;
	pActor->pitch = fixed_t::FromUnsignedBits(pActor->roll = 0);
	pActor->health = pPlayer->health;
	pActor->SetExt(&ZxActorExt::FixedColormap, NOFIXEDCOLORMAP);

	//Added by MC: Identification (number in the players[MAXPLAYERS] array)
	pActor->id = ulPlayer;

	// [rc4l] fov-interp: keep our own FOV across a respawn; see p_mobj.cpp.
	pPlayer->DesiredFOV = pPlayer->FOV = FOV_OnSpawn (static_cast<ULONG> (consoleplayer) == ulPlayer);
	// If the console player was watching another player in demo mode, continue to follow
	// that other player.
	// [AK] And also if the console player just became a dead spectator.
	if ( pCameraActor )
		pPlayer->camera = pCameraActor;
	else
		pPlayer->camera = pActor;
	pPlayer->refire = 0;
	pPlayer->damagecount = 0;
	pPlayer->bonuscount = 0;
	// [BB] Remember if the player was morphed.
	const bool bPlayerWasMorphed = ( pPlayer->morphTics != 0 );
	pPlayer->morphTics = 0;
	pPlayer->extralight = 0;
	pPlayer->MorphedPlayerClass = NULL;
	pPlayer->fixedcolormap = NOFIXEDCOLORMAP;
	pPlayer->fixedlightlevel = -1;
	pPlayer->viewheight = pPlayer->mo->ViewHeight;

	pPlayer->attacker = NULL;
	pPlayer->BlendR = pPlayer->BlendG = pPlayer->BlendB = pPlayer->BlendA = 0.f;
	pPlayer->mo->ResetAirSupply(false);
	pPlayer->cheats = 0;
	pPlayer->Uncrouch( );

	// killough 10/98: initialize bobbing to 0.
	pPlayer->velx = 0;
	pPlayer->vely = 0;
/*
	// If the console player is being respawned, place the camera back in his own body.
	if ( ulPlayer == consoleplayer )
		players[consoleplayer].camera = players[consoleplayer].mo;
*/
	// setup gun psprite
	P_SetupPsprites (pPlayer, false);

	// [Kaori-Chani] features/net-snapshot: no record from before a player's spawn plays.
	zx::netsnapshot::PlayerMoved( pPlayer );

	// If this console player is looking through this player's eyes, attach the status
	// bar to this player.
	if (( StatusBar ) && ( players[ulPlayer].mo->CheckLocalView( consoleplayer )))
		StatusBar->AttachToPlayer( pPlayer );
/*
	if (( StatusBar ) &&
		( players[consoleplayer].camera ) &&
		( players[consoleplayer].camera->player ))
	{
		StatusBar->AttachToPlayer( players[consoleplayer].camera->player );
	}
*/
	// If the player is a spectator, set some properties.
	if ( pPlayer->bSpectating )
	{
		// [BB] Set a bunch of stuff, e.g. make the player unshootable, etc.
		PLAYER_SetDefaultSpectatorValues ( pPlayer );

		// Don't lag anymore if we're a spectator.
		if ( ulPlayer == static_cast<ULONG>(consoleplayer) )
			g_bClientLagging = false;
	}
	// [BB] Don't spawn fog when receiving a snapshot.
	// [AK] Don't spawn fog if ZADF_NO_SPAWN_TELEFOG is enabled.
	// [WS] Don't spawn fog when a player is morphing. The server will tell us.
	else if ( CLIENT_GetConnectionState() != CTS_RECEIVINGSNAPSHOT && !( zadmflags & ZADF_NO_SPAWN_TELEFOG ) && !isMorphed && !bPlayerWasMorphed )
	{
		// Spawn the respawn fog.
		unsigned an = pActor->angle >> ANGLETOFINESHIFT;
		// [CK] Don't spawn fog for facing west spawners online, if compatflag is on.
		if (!(pActor->angle == ANGLE_180 && (zacompatflags & ZACOMPATF_SILENT_WEST_SPAWNS)))
			P_SpawnBeside(pActor, "TeleportFog", pActor->x + 20 * finecosine[an],
				pActor->y + 20 * finesine[an],
				pActor->z + TELEFOGHEIGHT, ALLOW_REPLACE );
	}

	// [BB] If the player is reborn, we have to substitute all pointers
	// to the old body to the new one. Otherwise (among other things) CLIENTSIDE
	// ENTER scripts stop working after the corresponding player is respawned.
	if (priorState == PST_REBORN || priorState == PST_REBORNNOINVENTORY)
	{
		if ( pOldActor != NULL )
		{
			// [MGOOOOOO] features/sticky: what is stuck to the old body stays on the corpse.
			zx::sticky::RespawnScope fuaRespawn;
			DObject::StaticPointerSubstitution (pOldActor, pPlayer->mo);
			// PointerSubstitution() will also affect the bodyque, so undo that now.
			for (int ii=0; ii < BODYQUESIZE; ++ii)
				if (bodyque[ii] == pPlayer->mo)
					bodyque[ii] = pOldActor;
		}
	}

	if ( isMorphed )
	{
		// [BB] Bring up the weapon of the morphed class.
		pPlayer->mo->ActivateMorphWeapon();
		// [BB] This marks the player as morphed. The client doesn't need to know the real
		// morph time since the server handles the timing of the unmorphing.
		pPlayer->morphTics = -1;
		// [EP] Still, assign the current class pointer, because it's used by the status bar
		pPlayer->MorphedPlayerClass = morphedClass;
		// [EP] Set the morph style, too.
		pPlayer->MorphStyle = morphStyle;

		// [AK] Set the morphed class's score icon to the orignial class's too.
		// Don't do this if the morphed class has NOMORPHLIMITATIONS enabled.
		if (( pPlayer->mo->PlayerFlags & PPF_NOMORPHLIMITATIONS ) == false )
			pPlayer->mo->ScoreIcon = static_cast<APlayerPawn *>( GetDefaultByType( PlayerClasses[oldPlayerClass].Type ))->ScoreIcon;
		// [AK] If the aforementioned flag's enabled, set the reaction time to zero too.
		else
			pPlayer->mo->reactiontime = 0;
	}
	else
	{
		pPlayer->morphTics = 0;

		// [BB] If the player was just unmorphed, we need to set reactiontime to the same value P_UndoPlayerMorph uses.
		// [EP] The morph style, too.
		// [AK] The reaction time should be zero when unmorphing from a class with NOMORPHLIMITATIONS enabled.
		if ( bPlayerWasMorphed )
		{
			pPlayer->mo->reactiontime = hadNoMorphLimitations ? 0 : 18;
			pPlayer->MorphStyle = 0;
		}
	}

	// [RH] Set player sprite based on skin
	// [RK] Handle this in a helper function.
	// [AK] This must be called after the player's morph properties are set.
	PLAYER_SetSpriteToSkin( pPlayer );

	// If this is the consoleplayer, set the prediction origin and velocity.
	if ( ulPlayer == static_cast<ULONG>(consoleplayer) )
	{
		CLIENT_AdjustPredictionToServerSideConsolePlayerMove( pPlayer->mo->x, pPlayer->mo->y, pPlayer->mo->z );
		CLIENT_PREDICT_SetVelocity( 0, 0, 0 );
	}

	// [BB] Now that we have our inventory, tell the server the weapon we selected from it.
	// [BB] Only do this if the server didn't tell us to ignore the WeaponSelect commands.
	if ( bSavedIgnoreWeaponSelect == false ) {
		CLIENT_IgnoreWeaponSelect ( false );
		if ((( pPlayer - players ) == consoleplayer ) && ( pPlayer->ReadyWeapon ) )
		{
			CLIENTCOMMANDS_WeaponSelect( pPlayer->ReadyWeapon->GetClass( ));

			if ( CLIENTDEMO_IsRecording( ))
				CLIENTDEMO_WriteLocalCommand( CLD_LCMD_INVUSE, pPlayer->ReadyWeapon->GetClass( )->TypeName.GetChars( ) );
			// [BB] When playing a demo, we will bring up what we recorded with CLD_LCMD_INVUSE.
			else if ( CLIENTDEMO_IsPlaying() )
				PLAYER_ClearWeapon ( pPlayer );
		}
	}

	// [AK] Reset the player's time upon joining the game.
	if ( priorState == PST_ENTER )
		pPlayer->ulTime = 0;

	// [TP] If we're overriding colors, rebuild translations now.
	// If we just joined the game, rebuild all translations,
	// otherwise recoloring the player in question is sufficient.
	if ( D_ShouldOverridePlayerColors() )
	{
		bool joinedgame = ( ulPlayer == static_cast<ULONG>( consoleplayer ))
			&& ( priorState == PST_ENTER || priorState == PST_ENTERNOINVENTORY );
		D_UpdatePlayerColors( joinedgame ? MAXPLAYERS : ulPlayer );
	}

	// Refresh the HUD because this is potentially a new player.
	HUD_ShouldRefreshBeforeRendering( );
}

//*****************************************************************************
//
void ServerCommands::MovePlayer::Execute()
{
	// Check to make sure everything is valid. If not, break out.
	if ( gamestate != GS_LEVEL )
	{
		CLIENT_PrintWarning( "MovePlayer: not in a level\n" );
		return;
	}

	// [AK] If the command buffers are currently being used, save this command
	// into the player's buffer to be executed later.
	if ( g_BufferedMoveCMDs[player - players].BufferIfNecessary<ServerCommands::MovePlayer>( *this ))
		return;

	// If we're not allowed to know the player's location, then just make him invisible.
	if ( IsVisible() == false )
	{
		player->mo->renderflags |= RF_INVISIBLE;

		// Don't move the player since the server didn't send any useful position information.
		return;
	}
	else
		player->mo->renderflags &= ~RF_INVISIBLE;

	// [MGOOOOOO] features/reverse-gravity: the server's z is for the crouch this command steps to, not the one the body has now.
	player->crouchdir = ( flags & PLAYER_CROUCHING ) ? 1 : -1;
	const fixed_t bodyZ = zx::reversegravity::ServerZ( player->mo, z, fixed_t::FromRaw( zx::reversegravity::ComputeCrouchStep(
		player->crouchfactor.Raw( ), ( player->mo->CrouchChangeSpeed * player->crouchdir ).Raw( ), player->mo->CrouchScale.Raw( ), FRACUNIT.Raw( ))));

	// Set the player's XYZ position.
	// [BB] But don't just set the position, but also properly set floorz and ceilingz, etc.
	CLIENT_MoveThing( player->mo, x, y, bodyZ );

	// [AK] Did the server tell us this player is supposed to be on a moving lift? If so, move
	// them to the floor of whatever sector they're in.
	if ( flags & PLAYER_ONLIFT )
	{
		// [AK] When the player is standing on the edge of a moving lift, their floorz might be
		// messed up and lower than it actually is, so we have to fix it.
		player->mo->floorz = player->mo->Sector->floorplane.ZatPoint( player->mo->x, player->mo->y );
		player->mo->ceilingz = player->mo->Sector->ceilingplane.ZatPoint( player->mo->x, player->mo->y );
		P_FindFloorCeiling( player->mo, false );

		// [MGOOOOOO] features/reverse-gravity: a reversed player's lift is its ceiling.
		player->mo->z = zx::reversegravity::RestZ( zx::reversegravity::Reversed( player->mo ), player->mo, player->mo->floorz, player->mo->ceilingz );
	}

	// [AK] Calculate how much this player's angle changed.
	// [rc4l] Reinterpret the wrapping angle_t difference as a signed int32 first (as p_user.cpp does):
	// a right turn is a small negative delta, but fixed_t(unsigned) would zero-extend it to ~4.2e9.
	player->mo->AngleDelta = fixed_t(zx::AngleAsSignedFixed(angle - player->mo->angle));

	// Set the player's angle.
	player->mo->angle = angle;

	// Set the player's XYZ momentum.
	// [AK] Check if the server sent us this player's velocity on each axis.
	player->mo->velx = IsMovingX() ? velx : 0;
	player->mo->vely = IsMovingY() ? vely : 0;
	player->mo->velz = IsMovingZ() ? velz : 0;

	// Is the player crouching?
	// [MGOOOOOO] By P_PlayerThink's own tests: head room is down to its floor for a reversed player, and a class crouches to its CrouchScale.
	if (( player->crouchdir == 1 ) &&
		( player->crouchfactor < FRACUNIT ) &&
		( zx::reversegravity::HeadRoom( zx::reversegravity::Reversed( player->mo ), player->mo, player->mo->z, player->mo->floorz, player->mo->ceilingz ) > player->mo->height ))
	{
		P_CrouchMove( player, 1 );
	}
	else if (( player->crouchdir == -1 ) &&
		( player->crouchfactor > player->mo->CrouchScale ))
	{
		P_CrouchMove( player, -1 );
	}
	// [MGOOOOOO] features/reverse-gravity: a step refused leaves the server's z for the crouch it kept.
	if (( flags & PLAYER_ONLIFT ) == 0 )
		player->mo->z += zx::reversegravity::ServerZ( player->mo, z, player->crouchfactor ) - bodyZ;

	// [BB] Set whether the player is attacking or not.
	// Check: Is it a good idea to only do this, when the player is visible?
	if ( flags & PLAYER_ATTACK )
		player->cmd.ucmd.buttons |= BT_ATTACK;
	else
		player->cmd.ucmd.buttons &= ~BT_ATTACK;

	if ( flags & PLAYER_ALTATTACK )
		player->cmd.ucmd.buttons |= BT_ALTATTACK;
	else
		player->cmd.ucmd.buttons &= ~BT_ALTATTACK;
}

//*****************************************************************************
//
static void client_DamagePlayer( player_t *player, int health, int armor, AActor *attacker )
{
	// Level not loaded, ignore...
	if ( gamestate != GS_LEVEL )
		return;

	// Calculate the amount of damage being taken based on the old health value, and the
	// new health value.
	int damage = player->health - health;

	// Do the damage.
//	P_DamageMobj( players[ulPlayer].mo, NULL, NULL, lDamage, 0, 0 );

	// Set the new health value.
	player->mo->health = player->health = health;

	ABasicArmor *basicArmor = player->mo->FindInventory<ABasicArmor>( );
	if ( basicArmor )
		basicArmor->Amount = armor;

	// [BB] Set the inflictor of the damage (necessary to let the HUD mugshot look in direction of the inflictor).
	player->attacker = attacker;

	// [AK] In case blood_fade_usemaxhealth is enabled and we want to scale the intensity
	// of the blood based on the player's max health, we scale the incoming damage using
	// the max health. By default, the damagecount is based on a max health of 100.
	PLAYER_ScaleDamageCountWithMaxHealth( player, damage );

	// Set the damagecount, for blood on the screen.
	player->damagecount += damage;
	if ( player->damagecount > 100 )
		player->damagecount = 100;
	if ( player->damagecount < 0 )
		player->damagecount = 0;

	if ( player->mo->CheckLocalView( consoleplayer ))
	{
		if ( damage > 100 )
			damage = 100;

		I_Tactile( 40,10,40 + damage * 2 );
	}
}

//*****************************************************************************
//
void ServerCommands::DamagePlayer::Execute()
{
	// [AK] No damage type was sent to us, revert the player's DamageTypeReceived to "none".
	player->mo->DamageTypeReceived = "None";

	client_DamagePlayer( player, health, armor, attacker );
}

//*****************************************************************************
//
void ServerCommands::DamagePlayerWithType::Execute()
{
	// [AK] Set the player's DamageTypeReceived to whatever was sent to us.
	player->mo->DamageTypeReceived = damageType;

	client_DamagePlayer( player, health, armor, attacker );
}

//*****************************************************************************
//
void ServerCommands::FuaDamageTaken::Execute()
{
	// [MobiusU9B] Same guard as client_DamagePlayer: a roll that arrives between levels has nowhere to belong.
	if ( gamestate != GS_LEVEL )
		return;

	zx::damagetaken::Report report;
	report.mapTime = mapTime;
	report.damage = damage;
	report.armorAbsorbed = armorAbsorbed;
	report.healthLost = healthLost;
	report.attackerPlayer = static_cast<ULONG>( attackerPlayer );
	report.attackerClass = attackerClass;
	report.weaponClass = weaponClass;
	report.damageType = damageType.GetChars( );
	report.lethal = lethal;
	zx::damagetaken::OnServerReport( report );
}

//*****************************************************************************
//
void ServerCommands::KillPlayer::Execute()
{
	// [AK] Check if this player's killer was another valid player.
	const ULONG ulSourcePlayer = (( source ) && ( source->player ) && ( source->player->mo == source )) ? source->player - players : MAXPLAYERS;

	// Set the player's new health.
	player->health = player->mo->health = health;

	// Set the player's damage type.
	player->mo->DamageType = damageType;

	// Kill the player.
	player->mo->Die( source, inflictor, 0 );

	// [BB] Set the attacker, necessary to let the death view follow the killer.
	player->attacker = source;

	// If health on the status bar is less than 0%, make it 0%.
	if ( player->health <= 0 )
		player->health = 0;

	// [AK] Try to draw a large frag message if the player (was) fragged (by) another player.
	HUD_PrepareToDrawFragMessage( player, source, MOD );

	// [BB] Temporarily change the ReadyWeapon of ulSourcePlayer to the one the server told us.
	AWeapon *pSavedReadyWeapon = ( ulSourcePlayer < MAXPLAYERS ) ? players[ulSourcePlayer].ReadyWeapon : NULL;

	if ( ulSourcePlayer < MAXPLAYERS )
	{
		if ( weaponType == NULL )
			players[ulSourcePlayer].ReadyWeapon = NULL;
		else if ( players[ulSourcePlayer].mo )
		{
			AWeapon *weapon = static_cast<AWeapon *>( players[ulSourcePlayer].mo->FindInventory( weaponType ));
			if ( weapon == NULL )
				weapon = static_cast<AWeapon *>( players[ulSourcePlayer].mo->GiveInventoryType( weaponType ));

			if ( weapon )
				players[ulSourcePlayer].ReadyWeapon = weapon;
		}
	}

	// Finally, print the obituary string.
	ClientObituary( player->mo, inflictor, source, ( ulSourcePlayer < MAXPLAYERS ) ? DMG_PLAYERATTACK : 0, MOD );

	// [BB] Restore the weapon the player actually is using now.
	if ( ( ulSourcePlayer < MAXPLAYERS ) && ( players[ulSourcePlayer].ReadyWeapon != pSavedReadyWeapon ) )
		players[ulSourcePlayer].ReadyWeapon = pSavedReadyWeapon;
/*
	if ( ulSourcePlayer < MAXPLAYERS )
		ClientObituary( players[ulPlayer].mo, pInflictor, players[ulSourcePlayer].mo, MOD );
	else
		ClientObituary( players[ulPlayer].mo, pInflictor, NULL, MOD );
*/

	// Refresh the HUD, since this could affect the number of players left in an LMS game.
	HUD_ShouldRefreshBeforeRendering( );
}

//*****************************************************************************
//
void ServerCommands::SetPlayerHealth::Execute()
{
	player->health = health;
	if ( player->mo )
		player->mo->health = health;
}

//*****************************************************************************
//
void ServerCommands::SetPlayerArmor::Execute()
{
	AInventory *pArmor = player->mo->FindInventory<ABasicArmor>();
	if ( pArmor != NULL )
	{
		pArmor->Amount = armorAmount;
		pArmor->Icon = TexMan.GetTexture( armorIcon, 0 );
	}
}

//*****************************************************************************
//
void ServerCommands::SetPlayerState::Execute()
{
	// If the player is dead, then we shouldn't have to update his state.
	if ( player->mo->health <= 0 )
		return;

	// Finally, change the player's state to whatever the server told us it was.
	switch( static_cast<PLAYERSTATE_e>( state ))
	{
	case STATE_PLAYER_IDLE:
		player->mo->PlayIdle( );
		break;

	case STATE_PLAYER_SEE:
		player->mo->SetState( player->mo->SpawnState );
		player->mo->PlayRunning( );
		break;

	case STATE_PLAYER_ATTACK:
	case STATE_PLAYER_ATTACK_ALTFIRE:
		player->mo->PlayAttacking( );
		// [BB] This partially fixes the problem that attack animations are not displayed in demos
		// if you are spying a player that you didn't spy when recording the demo. Still has problems
		// with A_ReFire.
		//
		// [BB] This is also needed to update the ammo count of the other players in coop game modes.
		//
		// [BB] It's necessary at all, because the server only informs a client about the cmd.ucmd.buttons
		// value (containing the information if a player uses BT_ATTACK or BT_ALTATTACK) of the player
		// who's eyes the client is spying through.
		// [BB] SERVERCOMMANDS_MovePlayer/client_MovePlayer now informs a client about BT_ATTACK or BT_ALTATTACK
		// of every player. This hopefully properly fixes these problems once and for all.
		/*
		if ( ( CLIENTDEMO_IsPlaying( ) || ( ( GAMEMODE_GetCurrentFlags() & GMF_COOPERATIVE ) && static_cast<signed> (ulPlayer) != consoleplayer ) )
				&& players[ulPlayer].ReadyWeapon )
		{
			if ( ulState == STATE_PLAYER_ATTACK )
				P_SetPsprite (&players[ulPlayer], ps_weapon, players[ulPlayer].ReadyWeapon->GetAtkState(!!players[ulPlayer].refire));
			else
				P_SetPsprite (&players[ulPlayer], ps_weapon, players[ulPlayer].ReadyWeapon->GetAltAtkState(!!players[ulPlayer].refire));

		}
		*/
		break;

	case STATE_PLAYER_ATTACK2:
		player->mo->PlayAttacking2( );
		break;

	default:
		CLIENT_PrintWarning( "client_SetPlayerState: Unknown state: %d\n", state );
		break;
	}
}

//*****************************************************************************
//
void ServerCommands::SetPlayerUserInfo::Execute()
{
	for ( unsigned int i = 0; i < cvars.Size(); ++i )
	{
		FName name = cvars[i].name;
		FString value = cvars[i].value;

		// Player's name.
		if ( name == NAME_Name )
			player->userinfo.NameChanged ( value );
		// Other info.
		else if ( name == NAME_Gender )
			player->userinfo.GenderNumChanged ( value.ToLong() );
		else if (( name == NAME_Color ) || ( name == NAME_ColorSet ))
		{
			if ( name == NAME_Color )
				player->userinfo.ColorChanged ( value );
			else
				player->userinfo.ColorSetChanged ( value.ToLong() );

			// [AK] Update the status bar so that the new color appears right away.
			if (( StatusBar != nullptr ) && ( StatusBar->GetPlayer( ) == player - players ))
				StatusBar->AttachToPlayer( player );
		}
		else if ( name == NAME_RailColor )
			player->userinfo.RailColorChanged ( value.ToLong() );
		// Make sure the skin is valid.
		else if ( name == NAME_Skin )
		{
			player->userinfo.SkinNumChanged ( R_FindSkin( value, player->CurrentPlayerClass ) );

			// [RK] Handle skins in a helper function.
			PLAYER_SetSpriteToSkin( player );
		}
		// Read in the player's handicap.
		else if ( name == NAME_Handicap )
			player->userinfo.HandicapChanged ( value.ToLong() );
		else if ( name == NAME_CL_TicsPerUpdate )
			player->userinfo.TicsPerUpdateChanged ( value.ToLong() );
		else if ( name == NAME_CL_ConnectionType )
			player->userinfo.ConnectionTypeChanged ( value.ToLong() );
		// [CK] We do compressed bitfields now.
		else if ( name == NAME_CL_ClientFlags )
			player->userinfo.ClientFlagsChanged ( value.ToLong() );
		else if ( name == NAME_Voice_Enable )
			player->userinfo.VoiceEnableChanged ( value.ToLong() );
		else if ( name == NAME_Voice_ListenFilter )
			player->userinfo.VoiceListenFilterChanged ( value.ToLong() );
		else if ( name == NAME_Voice_TransmitFilter )
			player->userinfo.VoiceTransmitFilterChanged ( value.ToLong() );
		else
		{
			FBaseCVar **cvarPointer = player->userinfo.CheckKey( name );
			FBaseCVar *cvar = cvarPointer ? *cvarPointer : nullptr;

			if ( cvar )
			{
				UCVarValue cvarValue;
				cvarValue.String = value;
				cvar->SetGenericRep( cvarValue, CVAR_String );
			}

			// [MobiusU9B] A server script's value for your own mod user cvar also goes into your own cvar, the one your ini saves, without sending it back.
			FBaseCVar *own = FindCVar( name.GetChars( ), NULL );
			if (( own != NULL ) && zx::ComputeMirrorsToOwnCVar( player == &players[consoleplayer], CLIENTDEMO_IsPlaying( ),
				( own->GetFlags( ) & ( CVAR_MOD | CVAR_USERINFO )) == ( CVAR_MOD | CVAR_USERINFO ), ( own->GetFlags( ) & CVAR_IGNORE ) != 0,
				own->GetGenericRep( CVAR_String ).String, value.GetChars( )))
			{
				UCVarValue ownValue;
				ownValue.String = value.GetChars( );
				own->ForceSet( ownValue, CVAR_String, true );
			}
		}
	}

	// Build translation tables, always gotta do this!
	R_BuildPlayerTranslation( player - players );
}

//*****************************************************************************
//
void ServerCommands::SetPlayerCountry::Execute()
{
	players[player - players].ulCountryIndex = country;
}

//*****************************************************************************
//
void ServerCommands::SetPlayerAccountName::Execute()
{
	g_PlayerAccountNames[player - players] = accountName;
}

//*****************************************************************************
//
void ServerCommands::SetPlayerFrags::Execute()
{
	PLAYER_SetFragcount( player, fragCount, true, false );
}

//*****************************************************************************
//
void ServerCommands::SetPlayerPoints::Execute()
{
	PLAYER_SetPoints( player, pointCount );
}

//*****************************************************************************
//
void ServerCommands::SetPlayerWins::Execute()
{
	PLAYER_SetWins( player, wins );
}

//*****************************************************************************
//
void ServerCommands::SetPlayerDeaths::Execute()
{
	PLAYER_SetDeaths( player, deaths );
}

//*****************************************************************************
//
void ServerCommands::SetPlayerKillCount::Execute()
{
	PLAYER_SetKills( player, killCount );
}

//*****************************************************************************
//
void ServerCommands::SetPlayerStatus::Execute()
{
	const bool isTalking = !!( player->statuses & PLAYERSTATUS_TALKING );

	player->statuses = statuses;

	// [AK] The server doesn't keep track of a player's "talking" status, so we
	// must ensure that this status can't be changed here.
	PLAYER_SetStatus( player, PLAYERSTATUS_TALKING, isTalking );
}

//*****************************************************************************
//
void ServerCommands::SetPlayerTeam::Execute()
{
	PLAYER_SetTeam( player, team, false );
}

//*****************************************************************************
//
void ServerCommands::SetPlayerCamera::Execute()
{
	// [Kaori-Chani] features/net-snapshot: a camera whose mirror hasn't entered yet is waited for,
	// and this runs again with it, or with none, unless a later camera command came first.
	if ( zx::netsnapshot::DeferUntilMirror( [copy = *this]( AActor *pActor ) mutable
		{ copy.SetCamera( pActor ); copy.Execute( ); }, zx::netsnapshot::kSnapEarlyKeyCamera ))
		return;

	AActor *oldcamera = players[consoleplayer].camera;

	if ( camera == NULL )
	{
		players[consoleplayer].camera = players[consoleplayer].mo;
		players[consoleplayer].cheats &= ~CF_REVERTPLEASE;
		if (oldcamera != players[consoleplayer].camera)
			R_ClearPastViewer (players[consoleplayer].camera);

		// [AK] Change to our HUD if we've switched back to our view.
		G_FinishChangeSpy( consoleplayer, true );
		return;
	}

	// Finally, change the player's camera.
	players[consoleplayer].camera = camera;
	if ( revertPlease == false )
		players[consoleplayer].cheats &= ~CF_REVERTPLEASE;
	else
		players[consoleplayer].cheats |= CF_REVERTPLEASE;

	if (oldcamera != players[consoleplayer].camera)
		R_ClearPastViewer (players[consoleplayer].camera);

	// [AK] Change the HUD to match the player that we should be looking through.
	if ( players[consoleplayer].camera->player )
		G_FinishChangeSpy( static_cast<int>( players[consoleplayer].camera->player - players ), true );
	else
		G_FinishChangeSpy( consoleplayer, true );
}

//*****************************************************************************
//
void ServerCommands::SetPlayerPoisonCount::Execute()
{
	player->poisoncount = poisonCount;
}

//*****************************************************************************
//
void ServerCommands::SetPlayerAmmoCapacity::Execute()
{
	// [BB] Remember whether we already had this ammo.
	const bool hadAmmo = ( player->mo->FindInventory( ammoType ) != NULL );
	AInventory *pAmmo = CLIENT_FindPlayerInventory( player - players, ammoType );

	if ( pAmmo == NULL )
		return;

	if ( !(pAmmo->GetClass()->IsDescendantOf (RUNTIME_CLASS(AAmmo))) )
		return;

	// [BB] If we didn't have this kind of ammo yet, CLIENT_FindPlayerInventory gave it to us.
	// In this case make sure that the amount is zero.
	if ( hadAmmo == false )
		pAmmo->Amount = 0;

	// Set the new maximum amount of the inventory object.
	pAmmo->MaxAmount = maxAmount;

	// Since an item displayed on the HUD may have been given, refresh the HUD.
	HUD_ShouldRefreshBeforeRendering( );
}

//*****************************************************************************
//
void ServerCommands::SetPlayerCheats::Execute()
{
	// [TP] If we're setting the cheats of the consoleplayer and we're spectating, don't let this command modify the noclip cheats.
	if ( player == &players[consoleplayer] && player->bSpectating )
		cheats = ( cheats & ~( CF_NOCLIP | CF_NOCLIP2 )) | ( player->cheats & ( CF_NOCLIP | CF_NOCLIP2 ));

	player->cheats = cheats;
}

//*****************************************************************************
//
void ServerCommands::SetPlayerPendingWeapon::Execute()
{
	// If we dont have this weapon already, we do now!
	AWeapon *weapon = static_cast<AWeapon *>( player->mo->FindInventory( weaponType ));
	if ( weapon == NULL )
		weapon = static_cast<AWeapon *>( player->mo->GiveInventoryType( weaponType ));

	// If he still doesn't have the object after trying to give it to him... then YIKES!
	if ( weapon == NULL )
	{
		CLIENT_PrintWarning( "client_SetPlayerPendingWeapon: Failed to give inventory type, %s!\n",
							 weaponType->TypeName.GetChars() );
		return;
	}

	player->PendingWeapon = weapon;
	// [Kaori-Chani] features/net-snapshot: weapon records from before this are old at its raise.
	zx::netsnapshot::NoteWeaponSwitch( player );
}

//*****************************************************************************
//
/* [BB] Does not work with the latest ZDoom changes. Check if it's still necessary.
static void client_SetPlayerPieces( BYTESTREAM_s *pByteStream )
{
	ULONG			ulPlayer;
	ULONG			ulPieces;

	// Read in the player.
	ulPlayer = pByteStream->ReadByte();

	// Read in the player's pieces.
	ulPieces = pByteStream->ReadByte();

	// If the player doesn't exist, get out!
	if ( playeringame[ulPlayer] == false )
		return;

	players[ulPlayer].pieces = ulPieces;
}
*/

//*****************************************************************************
//
// [Doruk-Aksoy] The weapon's or, on an overlay, the player class's state a psprite command names, NULL (with a warning) when this client cannot take it; SetPlayerPSprite's and FuaSetPlayerPSpriteLayer's.
static FState *client_PSpriteState( player_t *player, const PClass *stateOwner, int offset, const char *command, int layer, PSpriteLine *line = NULL )
{
	// Not in a level; nothing to do (shouldn't happen!)
	if ( gamestate != GS_LEVEL )
		return NULL;

	if ( stateOwner->ActorInfo == NULL )
		return NULL;

	const PSpriteLine taken = ComputePSpriteLine( P_IsReservedPSpriteLayer( layer ),
		player->ReadyWeapon != NULL && player->ReadyWeapon->GetClass()->IsDescendantOf( stateOwner ),
		player->mo != NULL && player->mo->GetClass()->IsDescendantOf( stateOwner ));
	if ( player->ReadyWeapon == NULL && taken != kPSpriteLinePawn )
		return NULL;
	if ( line != NULL )
		*line = taken;

	FState *pNewState = stateOwner->ActorInfo->OwnedStates + offset;

	// [BB] The offset is only guaranteed to work if the actor owns the state.
	if ( stateOwner->ActorInfo->OwnsState( pNewState ) == false )
	{
		CLIENT_PrintWarning( "%s: %s does not own its state at offset %d\n",
		                     command, stateOwner->TypeName.GetChars(), offset );
		return NULL;
	}
	// [BB] Don't switch to a state belonging to a completely unrelated actor.
	if ( taken == kPSpriteLineNone )
	{
		CLIENT_PrintWarning( "%s: %s is not a descendant of %s\n",
		                     command, player->ReadyWeapon->GetClass()->TypeName.GetChars(), stateOwner->TypeName.GetChars() );
		return NULL;
	}
	return pNewState;
}

//*****************************************************************************
//
void ServerCommands::SetPlayerPSprite::Execute()
{
	// [overlay] Decode the compact wire position back into a reserved layer id.
	const int layer = position == 1 ? ps_flash : ps_weapon;
	FState *pNewState = client_PSpriteState( player, stateOwner, offset, "SetPlayerPSprite", layer );
	if ( pNewState != NULL )
		P_SetPsprite( player, layer, pNewState );
}

//*****************************************************************************
//
// [Doruk-Aksoy] A jump on one of the player's overlay layers.
void ServerCommands::FuaSetPlayerPSpriteLayer::Execute()
{
	PSpriteLine line = kPSpriteLineNone;
	FState *pNewState = client_PSpriteState( player, stateOwner, offset, "FuaSetPlayerPSpriteLayer", layer, &line );
	if ( pNewState == NULL )
		return;
	// [Doruk-Aksoy] A layer this client has not made yet takes its owner from the state's line, as the server's A_Overlay did.
	pspdef_t *psp = player->psprites.Find( layer );
	if ( psp == NULL )
		player->psprites[layer].pawnOwned = line == kPSpriteLinePawn;
	// [Doruk-Aksoy] A client behind the server walks its layer to the state that jumped, running the frames between as the server did, before it jumps.
	FState *pFrom = fromOffset >= 0 ? stateOwner->ActorInfo->OwnedStates + fromOffset : NULL;
	if ( pFrom != NULL && stateOwner->ActorInfo->OwnsState( pFrom ))
	{
		const auto next = []( const FState *s ) { return s->GetNextState(); };
		for ( int i = 0; i < 64 && psp != NULL && psp->state != NULL && ComputeStepsToState( psp->state, pFrom, next, 64 ) > 0; i++ )
		{
			P_SetPsprite( player, layer, psp->state->GetNextState() );
			psp = player->psprites.Find( layer );
		}
	}
	P_SetPsprite( player, layer, pNewState );
}

//*****************************************************************************
//
void ServerCommands::SetPlayerBlend::Execute()
{
	player->BlendR = blendR;
	player->BlendG = blendG;
	player->BlendB = blendB;
	player->BlendA = blendA;
}

//*****************************************************************************
//
void ServerCommands::SetPlayerMaxHealth::Execute()
{
	player->mo->MaxHealth = maxHealth;
}

//*****************************************************************************
//
void ServerCommands::SetPlayerLivesLeft::Execute()
{
	PLAYER_SetLivesLeft( player, livesLeft );
}

//*****************************************************************************
//
void ServerCommands::SetPlayerACSSkin::Execute()
{
	player->ACSSkin = skinName;
	player->ACSSkinOverridesWeaponSkin = overrideWeaponSkin;
}

//*****************************************************************************
// [Doruk-Aksoy] features/acs-parity: the sound class a server script gave a player.
void ServerCommands::SetPlayerSoundClass::Execute()
{
	player->SoundClass = soundClass;
}

//*****************************************************************************
//
void ServerCommands::UpdatePlayerPing::Execute()
{
	player->ulPing = ping;
	player->connectionStrength = connectionStrength;
}

//*****************************************************************************
//
void ServerCommands::UpdatePlayerExtraData::Execute()
{
	// [Kaori-Chani] features/net-snapshot: a watched player's view waits for their record.
	const zx::netsnapshot::SnapWatchView view = { pitch, viewZ, bob, roll, waterLevel, buttons };
	if ( zx::netsnapshot::TakeWatchedView( player, view ))
		return;

	// [AK] If the command buffers are currently being used, save this command
	// into the player's buffer to be executed later.
	if ( g_BufferedExtraDataCMDs[player - players].BufferIfNecessary<ServerCommands::UpdatePlayerExtraData>( *this ))
		return;

	CLIENT_ApplyWatchedView( player, view );
}

//*****************************************************************************
//
// [Kaori-Chani] features/net-snapshot: what UpdatePlayerExtraData sets, for a view held till the
// record it goes with is played, too.
void CLIENT_ApplyWatchedView( player_t *player, const zx::netsnapshot::SnapWatchView &view )
{
	int pitch = view.pitch;

	// [BB] If the spectated player uses the GL renderer and we are using software,
	// the viewangle has to be limited.	We don't care about cl_disallowfullpitch here.
	if ( !currentrenderer )
	{
		// [BB] The user can restore ZDoom's freelook limit.
		const fixed_t pitchLimit = -ANGLE_1*( cl_oldfreelooklimit ? 32 : 56 );
		if (pitch < pitchLimit)
			pitch = (int)(pitchLimit);
		if (pitch > ANGLE_1*56)
			pitch = ANGLE_1*56;
	}

	// [AK] Calculate how much this player's pitch changed.
	player->mo->PitchDelta = pitch - player->mo->pitch;

	player->mo->pitch = pitch;
	player->mo->waterlevel = view.waterLevel;
	// [BB] The attack buttons are now already set in *_MovePlayer, so additionally setting
	// them here is obsolete. I don't want to change this before 97D2 final though.
	player->cmd.ucmd.buttons = view.buttons;
	player->viewz = view.viewZ;
	player->bob = view.bob;
	// [rc4l] View roll of the player being watched. PrevRoll follows so the camera does not sweep
	// to the new tilt from a stale one -- the same reasoning as the sprite-orientation handler.
	player->mo->PrevRoll = player->mo->roll = view.roll;
}

//*****************************************************************************
//
void ServerCommands::UpdatePlayerTime::Execute()
{
	PLAYER_SetTime( player, time * ( TICRATE * 60 ));
}

//*****************************************************************************
//
// [Kaori-Chani] features/net-snapshot: one local block applied where the command it
// replaces is applied, since two of the side effects read file statics here.
int CLIENT_ApplyLocalBlock( const SnapLocalState &st, int gameTic )
{
	player_t *pPlayer = &players[consoleplayer];
	if ( pPlayer->mo == NULL )
		return CLIENTLOCAL_NOPAWN;

	// The ordering guard, on the frame's own game tic, which a reordered payload can
	// really trip; see the module's README.
	if ( CLIENT_GetLatestServerGametic( ) > gameTic )
		return CLIENTLOCAL_OUTOFORDER;

	CLIENT_SetLatestServerGametic( gameTic );
	CLIENT_SetLastConsolePlayerUpdateTick( st.clientTic );

	LONG lOffsettedTic = gametic - CLIENTDEMO_GetGameticOffset( );
	if (( lOffsettedTic - (LONG)st.clientTic >= TICRATE ) &&
		( lOffsettedTic - (LONG)g_ulFirstSpawnedTic >= TICRATE ) &&
		( gametic + CLIENTDEMO_GetGameticOffset( ) - (LONG)g_ulEndFullUpdateTic > TICRATE ))
	{
		g_bClientLagging = true;
	}
	else
	{
		g_bClientLagging = false;
	}

	if ( pPlayer->playerstate == PST_DEAD )
		return CLIENTLOCAL_DEAD;

	// No spectator branch, unlike the command above: a block for a spectator is never
	// sent, so this reports the claim rather than ignoring it.
	if ( pPlayer->bSpectating )
		return CLIENTLOCAL_SPECTATOR;

	CLIENT_PREDICT_SetPosition( st.x, st.y, st.z );
	// [Kaori-Chani] features/net-snapshot: a periodic correction, as the command's is.
	zx::netsnapshot::LocalPredArrival( );
	CLIENT_PREDICT_SetVelocity( st.velx, st.vely, st.velz );
	CLIENT_PREDICT_SetJumpTics( (int)st.jumpTics );
	return CLIENTLOCAL_APPLIED;
}

//*****************************************************************************
//
void ServerCommands::MoveLocalPlayer::Execute()
{
	player_t *pPlayer = &players[consoleplayer];

	// No player object to update.
	if ( pPlayer->mo == NULL )
		return;

	// [AK] If the command buffers are currently being used, save this command
	// into the local player's buffer to be executed later.
	if ( g_BufferedMoveCMDs[consoleplayer].BufferIfNecessary<ServerCommands::MoveLocalPlayer>( *this ))
		return;

	// [BB] If the server already sent us our position for a later tic,
	// the current update is outdated and we have to ignore it completely.
	// This happens if packets from the unreliable buffer arrive in the wrong order.
	if ( CLIENT_GetLatestServerGametic ( ) > latestServerGametic )
		return;

	// [BB] Update the latest server tic.
	CLIENT_SetLatestServerGametic( latestServerGametic );

	// "ulClientTicOnServerEnd" is the gametic of the last time we sent a movement command.
	CLIENT_SetLastConsolePlayerUpdateTick( clientTicOnServerEnd );

	LONG lOffsettedTic = gametic - CLIENTDEMO_GetGameticOffset( );
	// If the last time the server heard from us exceeds one second, the client is lagging!
	// [BB] But don't think we are lagging immediately after receiving a full update.
	// [AK] Also don't think we are lagging if we just joined the game.
	if (( lOffsettedTic - clientTicOnServerEnd >= TICRATE ) &&
		( lOffsettedTic - g_ulFirstSpawnedTic >= TICRATE ) &&
		( gametic + CLIENTDEMO_GetGameticOffset( ) - g_ulEndFullUpdateTic > TICRATE ))
	{
		g_bClientLagging = true;
	}
	else
	{
		g_bClientLagging = false;
	}

	// If the player is dead, simply ignore this (remember, this could be parsed from an
	// out-of-order packet, since it's sent unreliably)!
	if ( pPlayer->playerstate == PST_DEAD )
		return;

	// Now that everything's check out, update stuff.
	if ( pPlayer->bSpectating == false )
	{
		CLIENT_PREDICT_SetPosition( x, y, z );
		// [Kaori-Chani] features/net-snapshot: the periodic correction's arrival, which the
		// census keys its gaps on.
		zx::netsnapshot::LocalPredArrival( );
		CLIENT_PREDICT_SetVelocity( velx, vely, velz );
	}
	else
	{
		// [BB] Calling CLIENT_MoveThing instead of setting the x,y,z position directly should make
		// sure that the spectator body doesn't get stuck.
		CLIENT_MoveThing ( pPlayer->mo, x, y, z );

		pPlayer->mo->velx = velx;
		pPlayer->mo->vely = vely;
		pPlayer->mo->velz = velz;
	}
}

//*****************************************************************************
//
void ServerCommands::SetLocalPlayerJumpTics::Execute()
{
	player_t *pPlayer = &players[consoleplayer];

	// Older update, ignore.
	if ( clientTicOnServerEnd < CLIENT_GetLastConsolePlayerUpdateTick( ))
		return;

	// "ulClientTicOnServerEnd" is the gametic of the last time we sent a movement command.
	CLIENT_SetLastConsolePlayerUpdateTick( clientTicOnServerEnd );

	// Now that everything's check out, update stuff.
	CLIENT_PREDICT_SetJumpTics( jumpTics );
}

//*****************************************************************************
//
void ServerCommands::SetLocalPlayerRespawnDelayTime::Execute()
{
	const float respawnDelayTime = static_cast<float>( respawnDelayTics ) / TICRATE;

	// [AK] HUD_SetRespawnTimeLeft needs to know if the local player was spawn
	// telefragged or not, so set the member to the value the server sent.
	players[consoleplayer].bSpawnTelefragged = spawnTelefragged;
	HUD_SetRespawnTimeLeft( respawnDelayTime );

	// [AK] Disable this now, it's no longer needed.
	players[consoleplayer].bSpawnTelefragged = false;
}

//*****************************************************************************
//
void ServerCommands::DisconnectPlayer::Execute()
{
	const unsigned int playerIndex = static_cast<unsigned>( player - players );

	if ( player->mo != nullptr )
	{
		// If we were a spectator and looking through this player's eyes, revert them.
		if ( player->mo->CheckLocalView( consoleplayer ))
		{
			CLIENT_ResetConsolePlayerCamera( );
		}

		// Create a little disconnect particle effect thingamabobber!
		// [BB] Only do this if a non-spectator disconnects.
		if ( player->bSpectating == false )
		{
			P_DisconnectEffect( player->mo );

			// [BB] Stop all CLIENTSIDE scripts of the player that are still running.
			if ( !( zacompatflags & ZACOMPATF_DONT_STOP_PLAYER_SCRIPTS_ON_DISCONNECT ) )
				FBehavior::StaticStopMyScripts( player->mo );
		}

		// [rc4l] Ported from zandronum@2272850a66fbce3b1a1d74e1a6a687e2a2b18177: a disconnecting player's body falls silent.
		// [AK] Stop any sounds from this actor before destroying it.
		S_StopAllSoundsFromActor( player->mo );

		// Destroy the actor associated with the player.
		player->mo->Destroy( );
		player->mo = nullptr;
	}

	playeringame[playerIndex] = false;

	// [Kaori-Chani] The slot's next player holds none of this one's buttons.
	zx::netsnapshot::ForgetPlayerWeapon( playerIndex );

	// [AK] Clear all the saved chat messages this player said.
	CHAT_ClearChatMessages( playerIndex );

	// [AK] Reset this player's custom values to their default values.
	PLAYER_ResetCustomValues( playerIndex );

	// Zero out all the player information.
	PLAYER_ResetPlayerData( player );

	// [AK] Delete this player's VoIP channel if it exists.
	VOIPController::GetInstance( ).RemoveVoIPChannel( playerIndex );

	// [AK] Reset this player's command buffers.
	CLIENT_ResetPlayerCommandBuffers( playerIndex );

	// Refresh the HUD because this affects the number of players in the game.
	HUD_ShouldRefreshBeforeRendering( );
}

//*****************************************************************************
//
void ServerCommands::SecretFound::Execute()
{
	const bool allowclient = true;
	P_GiveSecret( actor, !!(secretFlags & SECRETFOUND_MESSAGE), secretFlags & SECRETFOUND_SOUND, allowclient );
}

//*****************************************************************************
//
void ServerCommands::SecretMarkSectorFound::Execute()
{
	sector->special &= ~SECRET_MASK;
}

//*****************************************************************************
//
void ServerCommands::SetConsolePlayer::Execute()
{
	// If this index is invalid, break out.
	// [TP] playerNumber < 0 could happen if the packet is too short. However, the code generator
	// should already ward against executing truncated commands. But let's add a check anyway...
	if (( playerNumber < 0 ) || ( playerNumber >= MAXPLAYERS ))
		return;

	// [AK] Save a copy of our old name, in case the server assigned a different
	// name to us. When we apply our local userinfo to the new player slot via
	// D_SetupUserInfo, we must restore the overridden name.
	FString oldName = players[consoleplayer].userinfo.GetName( );

	// In a client demo, don't lose the userinfo we gave to our console player.
	if ( CLIENTDEMO_IsPlaying() && ( playerNumber != consoleplayer ))
	{
		players[playerNumber].userinfo.TransferFrom( players[consoleplayer].userinfo );
		players[consoleplayer].userinfo.Reset();
	}

	// Otherwise, since it's valid, set our local player index to this.
	consoleplayer = playerNumber;

	// Finally, apply our local userinfo to this player slot.
	D_SetupUserInfo( );

	if ( strcmp( name.GetGenericRep( CVAR_String ).String, oldName.GetChars( )) != 0 )
		players[consoleplayer].userinfo.NameChanged( oldName.GetChars( ));
}

//*****************************************************************************
//
void ServerCommands::ConsolePlayerKicked::Execute()
{
	// Set the connection state to "disconnected" before calling CLIENT_QuitNetworkGame( ),
	// so that we don't send a disconnect signal to the server.
	CLIENT_SetConnectionState( CTS_DISCONNECTED );

	// End the network game.
	CLIENT_QuitNetworkGame( "You have been kicked from the server.\n" );
}

//*****************************************************************************
//
void ServerCommands::GivePlayerMedal::Execute()
{
	MEDAL_GiveMedal( player - players, medal, silent );
}

//*****************************************************************************
//
void ServerCommands::SyncPlayerMedalCounts::Execute()
{
	for ( unsigned int i = 0; i < medals.Size( ); i++ )
		MEDAL_SetMedalAwardedCount( player, medals[i].index, medals[i].count );
}

//*****************************************************************************
//
void ServerCommands::ResetAllPlayersFragcount::Execute()
{
	// This function pretty much takes care of everything we need to do!
	PLAYER_ResetAllPlayersFragcount( );
}

//*****************************************************************************
//
void ServerCommands::PlayerIsSpectator::Execute()
{
	// [BB] If the player turns into a true spectator, create the disconnect particle effect.
	// Note: We have to do this before the player is actually turned into a spectator, because
	// the tiny height of a spectator's body would alter the effect.
	if ( ( deadSpectator == false ) && player->mo )
		P_DisconnectEffect( player->mo );

	// Make the player a spectator.
	PLAYER_SetSpectator( player, false, deadSpectator );

	// If we were a spectator and looking through this player's eyes, revert them.
	if ( player->mo && player->mo->CheckLocalView( consoleplayer ))
	{
		CLIENT_ResetConsolePlayerCamera();
	}

	// Don't lag anymore if we're a spectator.
	if ( player == &players[consoleplayer] )
		g_bClientLagging = false;

	// [AK] Reset this player's command buffers.
	CLIENT_ResetPlayerCommandBuffers( player - players );

	// [EP] Refresh the HUD, since this could affect the number of players left in a dead spectators game.
	HUD_ShouldRefreshBeforeRendering( );
}

//*****************************************************************************
//
void ServerCommands::PlayerSay::Execute()
{
	// If playerNumber == MAXPLAYERS, that means the server is talking.
	if ( playerNumber != MAXPLAYERS )
	{
		// If this is an invalid player, break out.
		if ( PLAYER_IsValidPlayer( playerNumber ) == false )
			return;
	}

	// Finally, print out the chat string.
	CHAT_PrintChatString( playerNumber, mode, message );
}

//*****************************************************************************
//
void ServerCommands::PlayerVoIPAudioPacket::Execute()
{
	VOIPController::GetInstance( ).ReceiveAudioPacket( playerNumber, frame, audio.data, audio.size );
}

//*****************************************************************************
//
void ServerCommands::PlayerTaunt::Execute()
{
	// Don't taunt if we're not in a level!
	if ( gamestate != GS_LEVEL )
		return;

	if (( player->bSpectating ) ||
		( player->health <= 0 ) ||
		( player->mo == NULL ) ||
		( zacompatflags & ZACOMPATF_DISABLETAUNTS ))
	{
		return;
	}

	// Play the taunt sound!
	if ( cl_taunts )
		S_Sound( player->mo, CHAN_VOICE | CHAN_TOLD, "*taunt", 1, ATTN_NORM );
}

//*****************************************************************************
//
void ServerCommands::PlayerUseInventory::Execute()
{
	// Try to find this object within the player's personal inventory.
	AInventory *item = player->mo->FindInventory( itemType );

	// If the player doesn't have this type, give it to him.
	if ( item == NULL )
		item = player->mo->GiveInventoryType( itemType );

	// If he still doesn't have the object after trying to give it to him... then YIKES!
	if ( item == NULL )
	{
		CLIENT_PrintWarning( "client_PlayerUseInventory: Failed to give inventory type, %s!\n", itemType->TypeName.GetChars() );
		return;
	}

	// Finally, use the item.
	const bool success = player->mo->UseInventory( item );

	// [BB] The server only instructs the client to use the item, if the use was successful.
	// So using it on the client also should be successful. If it is not, something went wrong,
	// e.g. the use has a A_JumpIfHealthLower(100,"Success") check and a successful use heals the
	// player such that the check will fail after the item was used. Since the server informs the
	// client about the effects of the use before it tells the client to use the item, the use
	// on the client will fail. In this case at least reduce the inventory amount according to a
	// successful use.
	if ( ( success == false ) && !( dmflags2 & DF2_INFINITE_INVENTORY ) )
	{
		if (--item->Amount <= 0 && !(item->ItemFlags & IF_KEEPDEPLETED))
		{
			item->Destroy ();
		}
	}
}

//*****************************************************************************
//
void ServerCommands::PlayerSetSelectedInventory::Execute()
{
	// [rc4l] Ported from zandronum@6107a231590b339460158bf55adcc8f1f92cf806: PLAYER_SetSelectedInventory gives up on an item the client doesn't think it holds.
	PLAYER_SetSelectedInventory( player, player->mo->FindInventory( itemType ), showInventoryBar );
}

//*****************************************************************************
//
void ServerCommands::PlayerDropInventory::Execute()
{
	// Try to find this object within the player's personal inventory.
	AInventory *item = player->mo->FindInventory( itemType );

	// If the player doesn't have this type, give it to him.
	if ( item == NULL )
		item = player->mo->GiveInventoryType( itemType );

	// If he still doesn't have the object after trying to give it to him... then YIKES!
	if ( item == NULL )
	{
		CLIENT_PrintWarning( "client_PlayerDropInventory: Failed to give inventory type, %s!\n", itemType->TypeName.GetChars() );
		return;
	}

	// Finally, drop the item.
	player->mo->DropInventory( item, amount );
}

//*****************************************************************************
//
void ServerCommands::GiveWeaponHolder::Execute()
{
	AWeaponHolder *holder = player->mo->FindInventory<AWeaponHolder>();

	if ( holder == NULL )
		holder = static_cast<AWeaponHolder *>( player->mo->GiveInventoryType( RUNTIME_CLASS( AWeaponHolder ) ) );

	if ( holder == NULL )
	{
		CLIENT_PrintWarning( "GiveWeaponHolder: Failed to give AWeaponHolder!\n" );
		return;
	}

	// Set the special fields. This is why this function exists in the first place.
	holder->PieceMask = pieceMask;
	holder->PieceWeapon = pieceWeapon;
}

//*****************************************************************************
//
void ServerCommands::SetHexenArmorSlots::Execute()
{
	AHexenArmor *hexenArmor = player->mo->FindInventory<AHexenArmor>();

	if ( hexenArmor )
	{
		hexenArmor->Slots[0] = slot0;
		hexenArmor->Slots[1] = slot1;
		hexenArmor->Slots[2] = slot2;
		hexenArmor->Slots[3] = slot3;
		hexenArmor->Slots[4] = slot4;
	}
	else
	{
		CLIENT_PrintWarning( "SetHexenArmorSlots: Player %td does not have HexenArmor!\n", player - players );
	}
}

//*****************************************************************************
//
void ServerCommands::SendPlayerCommRule::Execute()
{
	// [AK] Set the player's VoIP channel volume if it was sent.
	if ( sendVoIPChannelVolume )
		VOIPController::GetInstance( ).SetChannelVolume( player - players, clamp<float>( VoIPChannelVolume, 0.0f, 2.0f ), false );

	// [AK] Ignore the player's chat messages or voice, if necessary.
	if (( ignoreChat ) || ( ignoreVoice ))
	{
		const int gender = player->userinfo.GetGender( );
		FString message;

		message.Format( "%s's ", player->userinfo.GetName( ));

		if ( ignoreChat )
		{
			player->ignoreChat( true, ignoreChatTicks, nullptr );
			message += "chat messages";
		}

		if ( ignoreVoice )
		{
			player->ignoreVoice( true, ignoreVoiceTicks, nullptr );

			if ( ignoreChat )
				message += " and ";

			message += "voice";
		}

		message.AppendFormat( " will be ignored, because you're muting %s IP.\n", gender == GENDER_MALE ? "his" : ( gender == GENDER_FEMALE ? "her" : "its" ));
		Printf( "%s\n", message.GetChars( ));
	}
}

//*****************************************************************************
//
void ServerCommands::IgnoreLocalPlayer::Execute()
{
	if ( ignore )
		CHAT_IgnorePlayer( player - players, doVoice, ticks, reason );
	else
		CHAT_UnignorePlayer( player - players, doVoice );
}

//*****************************************************************************
//
void ServerCommands::OpenMenu::Execute()
{
	// [AK] We shouldn't trust that the server sent us a valid name for the
	// menu. We must double-check to make sure we can open it.
	if ( M_IsValidMenu( menu ) == false )
		return;

	M_StartControlPanel( true );
	M_SetMenu( menu, -1 );
}

//*****************************************************************************
//
void ServerCommands::CloseMenu::Execute()
{
	M_ClearMenus( );
}

//*****************************************************************************
//
void ServerCommands::SpawnThing::Execute()
{
	CLIENT_SpawnThing( type, x, y, z, id, 0 );
}

//*****************************************************************************
//
void ServerCommands::SpawnThingNoNetID::Execute()
{
	CLIENT_SpawnThing( type, x, y, z, 0 );
}

//*****************************************************************************
//
void ServerCommands::SpawnThingExact::Execute()
{
	CLIENT_SpawnThing( type, x, y, z, id );
}

//*****************************************************************************
//
void ServerCommands::SpawnThingExactNoNetID::Execute()
{
	CLIENT_SpawnThing( type, x, y, z, 0 );
}

//*****************************************************************************
//
void ServerCommands::LevelSpawnThing::Execute()
{
	CLIENT_SpawnThing( type, x, y, z, id, SPAWNFLAG_LEVELTHING );
}

//*****************************************************************************
//
void ServerCommands::LevelSpawnThingNoNetID::Execute()
{
	CLIENT_SpawnThing( type, x, y, z, 0, SPAWNFLAG_LEVELTHING );
}

//*****************************************************************************
//
void ServerCommands::MoveThing::Execute()
{
	if (( actor == NULL ) || gamestate != GS_LEVEL )
		return;

	fixed_t x = ContainsNewX() ? newX : actor->x;
	fixed_t y = ContainsNewY() ? newY : actor->y;
	fixed_t z = ContainsNewZ() ? newZ : actor->z;

	if ( ContainsNewX() && (( bits & CM_NOLAST ) == 0 ))
		actor->lastX = x;
	if ( ContainsNewY() && (( bits & CM_NOLAST ) == 0 ))
		actor->lastY = y;
	if ( ContainsNewZ() && (( bits & CM_NOLAST ) == 0 ))
		actor->lastZ = z;

	// Read in the last position data.
	if ( ContainsLastX() )
		actor->lastX = lastX;
	if ( ContainsLastY() )
		actor->lastY = lastY;
	if ( ContainsLastZ() )
		actor->lastZ = lastZ;

	// [WS] Clients will reuse their last updated position.
	if ( bits & CM_REUSE_X )
		x = actor->lastX;
	if ( bits & CM_REUSE_Y )
		y = actor->lastY;
	if ( bits & CM_REUSE_Z )
		z = actor->lastZ;

	// Update the thing's position.
	if ( bits & ( CM_X|CM_Y|CM_Z|CM_REUSE_X|CM_REUSE_Y|CM_REUSE_Z ))
		CLIENT_MoveThing( actor, x, y, z );

	// Read in the angle data.
	if ( ContainsAngle() )
		actor->angle = angle;

	// Read in the momentum data.
	if ( ContainsVelX() )
		actor->velx = velX;
	if ( ContainsVelY() )
		actor->vely = velY;
	if ( ContainsVelZ() )
		actor->velz = velZ;

	// [TP] If this is a player that's being moved around, and his velocity becomes zero,
	// we need to stop his bobbing as well.
	if ( actor->player && ( actor->velx == 0 ) && ( actor->vely == 0 ))
		actor->player->velx = actor->player->vely = 0;

	// Read in the pitch data.
	if ( ContainsPitch() )
		actor->pitch = pitch;

	// Read in the movedir data.
	if ( ContainsMovedir() )
		actor->movedir = movedir;

	// If the server is moving us, don't let our prediction get messed up.
	if ( actor == players[consoleplayer].mo )
		CLIENT_AdjustPredictionToServerSideConsolePlayerMove( x, y, z );
}

//*****************************************************************************
//
void ServerCommands::MoveThingExact::Execute()
{
	if (( actor == NULL ) || gamestate != GS_LEVEL )
		return;

	fixed_t x = ContainsNewX() ? newX : actor->x;
	fixed_t y = ContainsNewY() ? newY : actor->y;
	fixed_t z = ContainsNewZ() ? newZ : actor->z;

	// Read in the position data.
	if ( ContainsNewX() && (( bits & CM_NOLAST ) == 0 ))
		actor->lastX = x;
	if ( ContainsNewY() && (( bits & CM_NOLAST ) == 0 ))
		actor->lastY = y;
	if ( ContainsNewZ() && (( bits & CM_NOLAST ) == 0 ))
		actor->lastZ = z;

	// Read in the last position data.
	if ( ContainsLastX() )
		actor->lastX = lastX;
	if ( ContainsLastY() )
		actor->lastY = lastY;
	if ( ContainsLastZ() )
		actor->lastZ = lastZ;

	// [WS] Clients will reuse their last updated position.
	if ( bits & CM_REUSE_X )
		x = actor->lastX;
	if ( bits & CM_REUSE_Y )
		y = actor->lastY;
	if ( bits & CM_REUSE_Z )
		z = actor->lastZ;

	// Update the thing's position.
	if ( bits & ( CM_X|CM_Y|CM_Z|CM_REUSE_X|CM_REUSE_Y|CM_REUSE_Z ))
		CLIENT_MoveThing( actor, x, y, z );

	// Read in the angle data.
	if ( ContainsAngle() )
		actor->angle = angle;

	// Read in the momentum data.
	if ( ContainsVelX() )
		actor->velx = velX;
	if ( ContainsVelY() )
		actor->vely = velY;
	if ( ContainsVelZ() )
		actor->velz = velZ;

	// [TP] If this is a player that's being moved around, and his velocity becomes zero,
	// we need to stop his bobbing as well.
	if ( actor->player && ( actor->velx == 0 ) && ( actor->vely == 0 ))
		actor->player->velx = actor->player->vely = 0;

	// Read in the pitch data.
	if ( ContainsPitch() )
		actor->pitch = pitch;

	// Read in the movedir data.
	if ( ContainsMovedir() )
		actor->movedir = movedir;
}

//*****************************************************************************
//
void ServerCommands::KillThing::Execute()
{
	// Level not loaded; ingore.
	if ( gamestate != GS_LEVEL )
		return;

	// Set the thing's health. This should enable the proper death state to play.
	victim->health = health;

	// Set the thing's damage type.
	victim->DamageType = damageType;

	// Kill the thing.
	victim->Die( source, inflictor );
}

//*****************************************************************************
//
void ServerCommands::SetThingState::Execute()
{
	FState *newState = NULL;

	switch ( state )
	{
	case STATE_SEE:

		newState = actor->Cls().SeeState;
		break;
	case STATE_SPAWN:

		newState = actor->SpawnState;
		break;
	case STATE_PAIN:

		newState = actor->FindState(NAME_Pain);
		break;
	case STATE_MELEE:

		newState = actor->MeleeState;
		break;
	case STATE_MISSILE:

		newState = actor->MissileState;
		break;
	case STATE_DEATH:

		newState = actor->FindState(NAME_Death);
		break;
	case STATE_XDEATH:

		newState = actor->FindState(NAME_XDeath);
		break;
	case STATE_RAISE:

		// When an actor raises, we need to do a whole bunch of other stuff.
		P_Thing_Raise( actor, true );
		return;
	case STATE_HEAL:
	case STATE_ARCHVILE_HEAL:

		// [BB] The monster count is increased when STATE_RAISE is set, so
		// don't do it here.
		if ( actor->FindState(NAME_Heal) )
		{
			newState = actor->FindState(NAME_Heal);
		}
		else if ( state == STATE_ARCHVILE_HEAL )
		{
			const PClass *archvile = PClass::FindClass("Archvile");
			if (archvile != NULL)
			{
				newState = archvile->ActorInfo->FindState(NAME_Heal);
			}
		}
		break;

	case STATE_IDLE:

		actor->SetIdle();
		return;

	// [Dusk]
	case STATE_WOUND:

		newState = actor->FindState( NAME_Wound );
		break;
	default:

		CLIENT_PrintWarning( "client_SetThingState: Unknown state: %d\n", state );
		return;
	}

	// [BB] We don't allow pNewState == NULL here. This function should set a state
	// not destroy the thing, which happens if you call SetState with NULL as argument.
	if ( newState )
		actor->SetState( newState );
}

//*****************************************************************************
//
void ServerCommands::SetThingTarget::Execute()
{
	actor->target = target;
}

//*****************************************************************************
//
// [MGOOOOOO] The actor whose own view leaves this one out (MASTERNOSEE).
void ServerCommands::FuaSetThingMaster::Execute()
{
	actor->master = master;
}

//*****************************************************************************
//
void ServerCommands::DestroyThing::Execute()
{
	// [BB] If we spied the actor we are supposed to destory, reset our camera.
	if ( actor->CheckLocalView( consoleplayer ) )
		CLIENT_ResetConsolePlayerCamera( );

	// [BB] If we are destroying a player's body here, we must NULL the corresponding pointer.
	if ( actor->player && ( actor->player->mo == actor ) )
	{
		// [BB] We also have to stop all its associated CLIENTSIDE scripts. Otherwise
		// they would get disassociated and continue to run even if the player disconnects later.
		if ( !( zacompatflags & ZACOMPATF_DONT_STOP_PLAYER_SCRIPTS_ON_DISCONNECT ) )
			FBehavior::StaticStopMyScripts ( actor->player->mo );

		actor->player->mo = NULL;
	}

	// Destroy the thing.
	actor->Destroy( );
}

//*****************************************************************************
//
void ServerCommands::SetThingAngle::Execute()
{
	actor->angle = angle;
}

//*****************************************************************************
//
void ServerCommands::SetThingAngleExact::Execute()
{
	actor->angle = angle;
}

//*****************************************************************************
//
void ServerCommands::SetThingWaterLevel::Execute()
{
	actor->waterlevel = waterlevel;
}

//*****************************************************************************
//
void ServerCommands::SetThingFlags::Execute()
{
	switch ( static_cast<FlagSet>( flagset ))
	{
	case FLAGSET_FLAGS:
		{
			// [BB/EP] Before changing MF_NOBLOCKMAP and MF_NOSECTOR, we have to unlink the actor from all blocks.
			const bool relinkActor = ( ( flags & ( MF_NOBLOCKMAP | MF_NOSECTOR ) ) ^ ( actor->flags & ( MF_NOBLOCKMAP | MF_NOSECTOR ) ) ) != 0;
			// [BB] Unlink based on the old flags.
			if ( relinkActor )
				actor->UnlinkFromWorld ();

			actor->flags = ActorFlags::FromInt (flags);

			// [BB] Link based on the new flags.
			if ( relinkActor )
				actor->LinkToWorld ();
		}
		break;
	case FLAGSET_FLAGS2:

		actor->flags2 = ActorFlags2::FromInt (flags);
		break;
	case FLAGSET_FLAGS3:

		actor->flags3 = ActorFlags3::FromInt (flags);
		break;
	case FLAGSET_FLAGS4:

		actor->flags4 = ActorFlags4::FromInt (flags);
		break;
	case FLAGSET_FLAGS5:

		actor->flags5 = ActorFlags5::FromInt (flags);
		break;
	case FLAGSET_FLAGS6:

		actor->flags6 = ActorFlags6::FromInt (flags);
		break;
	case FLAGSET_FLAGS7:

		actor->flags7 = ActorFlags7::FromInt (flags);
		break;
	// [MGOOOOOO] flags8 (MBF21) and flags9 (ZandroX's own word, see actor.h MF9_*).
	case FLAGSET_FLAGS8:

		actor->flags8 = ActorFlags8::FromInt (flags);
		break;
	case FLAGSET_FLAGS9:

		actor->flags9 = ActorFlags9::FromInt (flags);
		break;
	// [rc4l] Movement-model flags (see actor.h MV_*).
	case FLAGSET_MVFLAGS:

		actor->mvFlags = flags;
		break;
	// [Doruk-Aksoy] ZandroX's own flags (see actor.h FUAF_*).
	case FLAGSET_FUAFLAGS:
		{
			const DWORD oldFuaFlags = actor->fua_flags;
			actor->fua_flags = flags;
			// [MGOOOOOO] features/reverse-gravity: a turn of its gravity drops what it stood on, as on the server.
			zx::reversegravity::FuaFlagsChanged( actor, oldFuaFlags );
		}
		break;
	// [Doruk-Aksoy] Render and bounce flags a server state changed; a player body keeps its own RF_INVISIBLE, which the client sets.
	case FLAGSET_RENDERFLAGS:

		actor->renderflags = ActorRenderFlags::FromInt (zx::netreplication::ComputeClientAppliedFlags (actor->renderflags, flags, actor->player ? RF_INVISIBLE : 0));
		break;
	case FLAGSET_BOUNCEFLAGS:

		actor->BounceFlags = flags;
		break;
	case FLAGSET_RENDERFLAGS2:

		actor->renderflags2 = ActorRenderFlags2::FromInt (flags);
		break;
	case FLAGSET_FLAGSST:

		actor->STFlags = flags;
		break;
	default:
		CLIENT_PrintWarning( "client_SetThingFlags: Received an unknown flagset value: %d\n", static_cast<int>( flagset ) );
		break;
	}
}

//*****************************************************************************
//
void ServerCommands::SetThingArguments::Execute()
{
	actor->args[0] = arg0;
	actor->args[1] = arg1;
	actor->args[2] = arg2;
	actor->args[3] = arg3;
	actor->args[4] = arg4;

	// Gross hack for invisible bridges, since they set their height/radius
	// based on their args the instant they're spawned.
	// [WS] Added check for CustomBridge
	if (( actor->IsKindOf( PClass::FindClass( "InvisibleBridge" ) )) ||
		( actor->IsKindOf( PClass::FindClass( "AmbientSound" ) )) ||
		( actor->IsKindOf( PClass::FindClass( "CustomBridge" ) )))
	{
		actor->BeginPlay( );
	}
}

//*****************************************************************************
//
void ServerCommands::SetThingTranslation::Execute()
{
	actor->Translation = translation;
}

//*****************************************************************************
//
void ServerCommands::SetThingProperty::Execute()
{
	// Set one of the actor's properties, depending on what was read in.
	switch ( property )
	{
	case APROP_Speed:
		actor->Speed = value;
		break;

	case APROP_Alpha:
		actor->alpha = value;
		break;

	case APROP_RenderStyle:
		actor->RenderStyle.AsDWORD = value;
		break;

	case APROP_JumpZ:
		if ( actor->IsKindOf( RUNTIME_CLASS( APlayerPawn )))
			static_cast<APlayerPawn *>( actor )->JumpZ = value;
		break;

	case APROP_StencilColor:
		// [AK] We can't use DWORD as an unsigned int here, so split the value into its RGB components.
		actor->SetShade(( value >> 16 ) & 0xFF, ( value >> 8 ) & 0xFF, value & 0xFF );
		break;

	case APROP_Friction:
		actor->Friction = value;
		break;

	// [Doruk-Aksoy] features/acs-parity: P_TryMove reads both, for the pawn this client predicts and the monsters it walks.
	case APROP_MaxStepHeight:
		actor->MaxStepHeight = value;
		break;

	case APROP_MaxDropOffHeight:
		actor->MaxDropOffHeight = value;
		break;

	// [Doruk-Aksoy] features/thru-bits: the client collides its own pawn and missiles with the server's groups.
	case APROP_FUA_ThruBits:
		actor->ThruBits = static_cast<DWORD>( value );
		break;

	// [Doruk-Aksoy] The client bounces its own copy of a missile with the server's factors.
	case APROP_FUA_BounceFactor:
		actor->SetExt( &ZxActorExt::bouncefactor, fixed_t::FromRaw( value ));
		break;

	case APROP_FUA_WallBounceFactor:
		actor->SetExt( &ZxActorExt::wallbouncefactor, fixed_t::FromRaw( value ));
		break;

	// [MGOOOOOO] features/burrow: the client burrows its own copy of a bouncer on the server's properties.
	case APROP_FUA_BurrowDistance:
	case APROP_FUA_BurrowEnterTime:
	case APROP_FUA_BurrowExitTime:
	case APROP_FUA_BurrowCount:
		zx::burrow::SetProperty( actor, property, value );
		break;

	// [MGOOOOOO] features/sticky: the client draws it for its own view at the server's StickHostAlpha.
	case APROP_FUA_StickHostAlpha:
		zx::sticky::SetHostAlpha( actor, value );
		break;

	// [rc4l] features/quake-movement. Range-checked on receipt too: the server is trusted, but a
	// value outside the enum would put local prediction on a movement model that doesn't exist.
	case APROP_MvType:
		if ( actor->IsKindOf( RUNTIME_CLASS( APlayerPawn )) && ( value == MVTYPE_DOOM || value == MVTYPE_QUAKE ))
			static_cast<APlayerPawn *>( actor )->MvType = value;
		break;

	// [rc4l] Ported from zandronum@f6f2e6ee1991123e36a712985f37df73bf1e1ace.
	case APROP_RejumpDelay:
		if ( actor->IsKindOf( RUNTIME_CLASS( APlayerPawn )))
			static_cast<APlayerPawn *>( actor )->RejumpDelay = value;
		break;

	default:
		CLIENT_PrintWarning( "client_SetThingProperty: Unknown property, %d!\n", static_cast<unsigned int> (property) );
		return;
	}
}

//*****************************************************************************
//
void ServerCommands::SetThingStringProperty::Execute()
{
	// Set one of the actor's properties, depending on what was read in.
	switch ( property )
	{
	case APROP_Species:
		actor->Species = value;
		break;

	case APROP_NameTag:
		actor->SetTag( value );
		break;

	default:
		CLIENT_PrintWarning( "client_SetThingStringProperty: Unknown property, %d!\n", static_cast<unsigned int> (property) );
		return;
	}
}

//*****************************************************************************
//
void ServerCommands::SetThingSound::Execute()
{
	// Set one of the actor's sounds, depending on what was read in.
	switch ( soundType )
	{
	case ACTORSOUND_SEESOUND:
		actor->SetExt(&ZxActorExt::SeeSound, sound);
		break;

	case ACTORSOUND_ATTACKSOUND:
		actor->SetExt(&ZxActorExt::AttackSound, sound);
		break;

	case ACTORSOUND_PAINSOUND:
		actor->SetExt(&ZxActorExt::PainSound, sound);
		break;

	case ACTORSOUND_DEATHSOUND:
		actor->SetExt(&ZxActorExt::DeathSound, sound);
		break;

	case ACTORSOUND_ACTIVESOUND:
		actor->SetExt(&ZxActorExt::ActiveSound, sound);
		break;

	default:
		CLIENT_PrintWarning( "client_SetThingSound: Unknown sound, %d!\n", static_cast<unsigned int> (soundType) );
		return;
	}
}

//*****************************************************************************
//
void ServerCommands::SetThingSpawnPoint::Execute()
{
	actor->SpawnPoint[0] = spawnPointX;
	actor->SpawnPoint[1] = spawnPointY;
	actor->SpawnPoint[2] = spawnPointZ;
}

//*****************************************************************************
//
void ServerCommands::SetThingSpecial1::Execute()
{
	actor->special1 = special1;
}

//*****************************************************************************
//
void ServerCommands::SetThingSpecial2::Execute()
{
	actor->special2 = special2;
}

//*****************************************************************************
//
void ServerCommands::SetThingTics::Execute()
{
	actor->tics = tics;
}

//*****************************************************************************
//
void ServerCommands::SetThingTID::Execute()
{
	// [BB] Set the tid, but be careful doing so (cf. FUNC(LS_Thing_ChangeTID)).
	if (!(actor->ObjectFlags & OF_EuthanizeMe))
	{
		actor->RemoveFromHash();
		actor->tid = zx::actorrefs::GivenTid (tid, "SetThingTID");
		actor->AddToHash();
	}
}

//*****************************************************************************
//
void ServerCommands::SetThingReactionTime::Execute()
{
	actor->reactiontime = reactiontime;
}

//*****************************************************************************
//
void ServerCommands::SetThingGravity::Execute()
{
	actor->gravity = gravity;
}

//*****************************************************************************
//
// [Doruk-Aksoy] A thing put on a frame the server sent, by class and offset or by DeHackEd number.
static void client_EnterThingFrame( AActor *pActor, FState *state, bool bCallStateFunction )
{
	// [BB] Workaround for actors whose spawn state has NoDelay. Make them execute the
	// spawn state function before jumping to the new state.
	if ( (pActor->ObjectFlags & OF_JustSpawned) && pActor->state && pActor->state->GetNoDelay() )
	{
		pActor->PostBeginPlay();
		pActor->Tick();
	}

	pActor->SetState( state, ( bCallStateFunction == false ));
}

//*****************************************************************************
//
static void client_SetThingFrame( AActor* pActor, const PClass *stateOwner, int offset, bool bCallStateFunction )
{
	// Not in a level; nothing to do (shouldn't happen!)
	if ( gamestate != GS_LEVEL )
		return;

	// [BB] While skipping to the next map, DThinker::RunThinkers is not called, which seems to invalidate
	// the arguments of this command. Since we don't need to update the actors anyway, just skip this.
	if ( CLIENTDEMO_IsSkippingToNextMap() == true )
		return;

	if ( stateOwner->ActorInfo == NULL )
		return;

	FState *state = stateOwner->ActorInfo->OwnedStates + offset;

	// [BB] The offset is only guaranteed to work if the actor owns the state.
	if ( stateOwner->ActorInfo->OwnsState( state ) == false )
	{
		CLIENT_PrintWarning( "client_SetThingFrame: %s does not own its state at offset %d\n",
		                     stateOwner->TypeName.GetChars(), offset );
		return;
	}
	// [BB] Don't switch to a state belonging to a completely unrelated actor.
	else if ( pActor->GetClass()->IsDescendantOf ( stateOwner ) == false )
	{
		CLIENT_PrintWarning( "client_SetThingFrame: %s is not a descendant of %s\n",
		                     pActor->GetClass()->TypeName.GetChars(), stateOwner->TypeName.GetChars() );
	}
	else
	{
		client_EnterThingFrame( pActor, state, bCallStateFunction );
	}
}

//*****************************************************************************
//
void ServerCommands::SetThingFrame::Execute()
{
	client_SetThingFrame( actor, stateOwner, offset, true );
}

//*****************************************************************************
//
void ServerCommands::SetThingFrameNF::Execute()
{
	client_SetThingFrame( actor, stateOwner, offset, false );
}

//*****************************************************************************
//
// [Doruk-Aksoy] features/mbf21: a frame by its DeHackEd number, which this client numbered from the same patches.
void ServerCommands::SetThingFrameDeh::Execute()
{
	if (( gamestate != GS_LEVEL ) || CLIENTDEMO_IsSkippingToNextMap() )
		return;

	FState *state = DEH_FrameByNumber( frame );
	if ( state == NULL )
	{
		CLIENT_PrintWarning( "SetThingFrameDeh: no DeHackEd frame %d\n", frame );
		return;
	}
	client_EnterThingFrame( actor, state, callStateFunction );
}

//*****************************************************************************
//
// [Doruk-Aksoy] features/mbf21: a weapon or flash layer frame by its DeHackEd number.
void ServerCommands::SetPlayerPSpriteDeh::Execute()
{
	if (( gamestate != GS_LEVEL ) || ( player->ReadyWeapon == NULL ))
		return;

	FState *state = DEH_FrameByNumber( frame );
	if ( state == NULL )
	{
		CLIENT_PrintWarning( "SetPlayerPSpriteDeh: no DeHackEd frame %d\n", frame );
		return;
	}
	P_SetPsprite( player, position == 1 ? ps_flash : ps_weapon, state );
}

//*****************************************************************************
//
// [Kaori-Chani] A jump of a player's weapon or flash, which waits for the record that includes it.
void ServerCommands::FuaPlayerWeaponJump::Execute()
{
	if ( gamestate == GS_LEVEL )
		zx::netsnapshot::OnWeaponJump( player, position == 1 ? ps_flash : ps_weapon, weapon,
			static_cast<WORD>( fromState ), static_cast<WORD>( toState ),
			static_cast<BYTE>( number ));
}

//*****************************************************************************
//
// [Doruk-Aksoy] features/decorate-uzdoom: a thing's sprite and frame as A_CopySpriteFrame left them on the server.
void ServerCommands::SetThingSpriteFrame::Execute()
{
	if (( gamestate != GS_LEVEL ) || ( static_cast<unsigned int>( sprite ) >= sprites.Size() ))
		return;

	actor->sprite = sprite;
	actor->frame = frame;
}

//*****************************************************************************
//
void ServerCommands::SetThingScale::Execute()
{
	if ( ContainsScaleX() )
		actor->scaleX = scaleX;

	if ( ContainsScaleY() )
		actor->scaleY = scaleY;
}

//*****************************************************************************
//
// [Doruk-Aksoy] The view angles A_SetViewAngle and the rest set, which a camera's view adds (features/decorate-uzdoom).
void ServerCommands::SetThingViewAngles::Execute()
{
	actor->SetExt( &ZxActorExt::ViewYaw, yaw );
	actor->SetExt( &ZxActorExt::ViewPitch, pitch );
	actor->SetExt( &ZxActorExt::ViewRoll, roll );
}

//*****************************************************************************
//
void ServerCommands::SetThingSpriteOrientation::Execute()
{
	// [rc4l] PrevRoll is set alongside roll rather than left at its old value: the client has no
	// idea how long ago the server changed this, so interpolating from a stale previous angle would
	// make the sprite sweep to its new orientation instead of simply being there.
	if ( ContainsRoll() )
		actor->PrevRoll = actor->roll = roll;
	if ( ContainsOffset() )
	{
		actor->SetExt( &ZxActorExt::SpriteOffsetX, offsetx );
		actor->SetExt( &ZxActorExt::SpriteOffsetY, offsety );
	}
	if ( ContainsSpriteAngles() )
	{
		actor->SetExt( &ZxActorExt::SpriteAngle, spriteangle );
		actor->SetExt( &ZxActorExt::SpriteRotation, spriterotation );
	}
	if ( ContainsVisibleRotation() )
	{
		actor->SetExt( &ZxActorExt::VisibleStartAngle, visiblestartangle );
		actor->SetExt( &ZxActorExt::VisibleEndAngle, visibleendangle );
		actor->SetExt( &ZxActorExt::VisibleStartPitch, visiblestartpitch );
		actor->SetExt( &ZxActorExt::VisibleEndPitch, visibleendpitch );
	}
}

//*****************************************************************************
//
void ServerCommands::SetThingSize::Execute()
{
	// [ZandroX] Route through AActor::SetSize so the actor is relinked to the
	// world (and, for a player pawn, FullHeight is updated). Dimensions not
	// carried by this command keep their current value.
	fixed_t newradius = ContainsRadius() ? radius : actor->radius;
	fixed_t newheight = ContainsHeight() ? height : actor->height;
	actor->SetSize( newradius, newheight );

	// [MGOOOOOO] Attack extent, only ever present while the server has debug explosions enabled
	// (see network.h ActorSizeFlag). Routed through SetHitSize so the blockmap link radius, which
	// is MAX(radius, GetAttackRadius()), is recomputed.
	if ( ContainsHitradius() || ContainsHitheight() )
	{
		fixed_t newhitradius = ContainsHitradius() ? hitradius : actor->projectilepassradius;
		fixed_t newhitheight = ContainsHitheight() ? hitheight : actor->projectilepassheight;
		actor->SetHitSize( newhitradius, newhitheight );
	}

	// [MGOOOOOO] features/hitshape: the side count, present only while the server has debug explosions enabled.
	if ( ContainsHitsides() )
		actor->SetHitSides( hitsides );
}

//*****************************************************************************
//
void ServerCommands::DebugExplosion::Execute()
{
	// [ZandroX] Debug-only overlay data. The server already gates the send on sv_cheats, but check
	// again here rather than trusting the wire: a client must never be shown cheat-gated
	// information because a packet said so.
	if ( sv_cheats == false )
		return;

	zx::hitboxviz::PushBlast( x, y, z, distance, fulldamagedistance );
}

//*****************************************************************************
// [RK]
void ServerCommands::SetThingFloorClip::Execute()
{
	actor->floorclip = floorclip;
}

//*****************************************************************************
//
void ServerCommands::SetWeaponAmmoGive::Execute()
{
	weapon->AmmoGive1 = ammoGive1;
	weapon->AmmoGive2 = ammoGive2;
}

//*****************************************************************************
//
void ServerCommands::ThingIsCorpse::Execute()
{
	A_Unblock( actor, true, true );

	// Do some other stuff done in AActor::Die.
	actor->flags &= ~(MF_SHOOTABLE|MF_FLOAT|MF_SKULLFLY|MF_NOGRAVITY);
	actor->flags |= MF_CORPSE|MF_DROPOFF;
	actor->height >>= 2;

	// Set the thing to the last frame of its death state.
	CLIENT_SetActorToLastDeathStateFrame ( actor );

	if ( isMonster )
		level.killed_monsters++;

	// If this is a player, put the player in his dead state.
	if ( actor->player )
	{
		actor->player->playerstate = PST_DEAD;
		// [BB] Also set the health to 0.
		actor->player->health = actor->health = 0;
	}
}

//*****************************************************************************
//
void ServerCommands::HideThing::Execute()
{
	item->HideIndefinitely( );
}

//*****************************************************************************
//
void ServerCommands::TeleportThing::Execute()
{
	// Spawn teleport fog at the source.
	if ( sourcefog )
		Spawn<ATeleportFog>( actor->x, actor->y, actor->z + (( actor->flags & MF_MISSILE ) ? 0 : TELEFOGHEIGHT ), ALLOW_REPLACE );

	// Set the thing's new position.
	CLIENT_MoveThing( actor, x, y, z );

	// [AK] Don't interpolate the thing to their new position.
	actor->PrevX = x;
	actor->PrevY = y;
	actor->PrevZ = z;

	// Spawn a teleport fog at the destination.
	if ( destfog )
	{
		// Spawn the fog slightly in front of the thing's destination.
		angle_t fineangle = angle >> ANGLETOFINESHIFT;

		P_SpawnBeside( actor, RUNTIME_CLASS( ATeleportFog ), actor->x + ( 20 * finecosine[fineangle] ),
			actor->y + ( 20 * finesine[fineangle] ),
			actor->z + (( actor->flags & MF_MISSILE ) ? 0 : TELEFOGHEIGHT ),
			ALLOW_REPLACE );
	}

	// Set the thing's new momentum.
	actor->velx = momx;
	actor->vely = momy;
	actor->velz = momz;

	// Also, if this is a player, set his bobbing appropriately.
	if ( actor->player )
	{
		actor->player->velx = momx;
		actor->player->vely = momy;

		// [BB] If the server is teleporting us, don't let our prediction get messed up.
		if ( actor == players[consoleplayer].mo )
			CLIENT_AdjustPredictionToServerSideConsolePlayerMove( x, y, z );

		// [Kaori-Chani] features/net-snapshot: a player stays here till a newer record.
		zx::netsnapshot::PlayerMoved( actor->player );
	}

	// Reset the thing's new reaction time.
	actor->reactiontime = reactiontime;

	// Set the thing's new angle.
	actor->angle = angle;

	// User variable to do a weird zoom thingy when you teleport.
	if (( teleportzoom ) && ( telezoom ) && ( actor->player ))
		actor->player->FOV = MIN( 175.f, actor->player->DesiredFOV + 45.f );
}

//*****************************************************************************
//
void ServerCommands::ThingActivate::Execute()
{
	const zx::netsnapshot::CopyActsScope acts( actor );
	actor->Activate( activator );
}

//*****************************************************************************
//
void ServerCommands::ThingDeactivate::Execute()
{
	const zx::netsnapshot::CopyActsScope acts( actor );
	actor->Deactivate( activator );
}

//*****************************************************************************
//
void ServerCommands::RespawnDoomThing::Execute()
{
	// Nothing to do if the level isn't loaded!
	if ( gamestate != GS_LEVEL )
		return;

	CLIENT_RestoreSpecialPosition( actor );
	CLIENT_RestoreSpecialDoomThing( actor, fog );
}

//*****************************************************************************
//
void ServerCommands::RespawnRavenThing::Execute()
{
	// Nothing to do if the level isn't loaded!
	if ( gamestate != GS_LEVEL )
		return;

	actor->renderflags &= ~RF_INVISIBLE;
	S_Sound( actor, CHAN_VOICE, "misc/spawn", 1, ATTN_IDLE );

	actor->SetState( RUNTIME_CLASS ( AInventory )->ActorInfo->FindState("HideSpecial") + 3 );
}

//*****************************************************************************
//
void ServerCommands::SpawnBlood::Execute()
{
	P_SpawnBlood( x, y, z, dir, damage, originator );
}

//*****************************************************************************
//
void ServerCommands::SpawnBloodSplatter::Execute()
{
	P_BloodSplatter( x, y, z, originator );
}

//*****************************************************************************
//
void ServerCommands::SpawnBloodSplatter2::Execute()
{
	P_BloodSplatter2( x, y, z, originator );
}

//*****************************************************************************
//
void ServerCommands::SpawnPuff::Execute()
{
	// [Kaori-Chani] features/net-snapshot: paired with the shooter's predicted puff it doubles.
	zx::netsnapshot::NoteServerPuff( CLIENT_SpawnThing( pufftype, x, y, z, id, SPAWNFLAG_PUFF ));
}

//*****************************************************************************
//
void ServerCommands::SpawnPuffNoNetID::Execute()
{
	AActor *puff = CLIENT_SpawnThing( pufftype, x, y, z, 0, SPAWNFLAG_PUFF );

	if ( puff == NULL )
		return;
	// [Kaori-Chani] features/net-snapshot: paired with the shooter's predicted puff it doubles.
	zx::netsnapshot::NoteServerPuff( puff );

	// [BB] If we are supposed to set the translation, set it, if we sucessfully spawned the actor.
	if ( ContainsTranslation() )
	{
		puff->Translation = translation;
	}

	// Put the puff in the proper state.
	FState *state;
	switch ( stateid )
	{
	case STATE_CRASH:

		state = puff->FindState( NAME_Crash );
		if ( state )
			puff->SetState( state );
		break;
	case STATE_MELEE:

		state = puff->MeleeState;
		if ( state )
			puff->SetState( state );
		break;
	case STATE_XDEATH:

		state = puff->FindState( NAME_Death, NAME_Extreme, true );
		if ( state )
			puff->SetState( state );
		break;
	}
}

//*****************************************************************************
//
void ServerCommands::Print::Execute()
{
	Printf( printlevel, "%s", message.GetChars() );
}

//*****************************************************************************
//
void ServerCommands::PrintMid::Execute()
{
	if ( bold )
		C_MidPrintBold( SmallFont, message );
	else
		C_MidPrint( SmallFont, message );
}

//*****************************************************************************
//
void ServerCommands::PrintMOTD::Execute()
{
	// Read in the MOTD, and display it later.
	g_MOTD = motd;
	// [BB] Some cleaning of the string since we can't trust the server.
	V_RemoveTrailingCrapFromFString ( g_MOTD );
	// [AK] Add pretty colors/formatting!
	g_MOTD = strbin1( g_MOTD.GetChars( ));
}

//*****************************************************************************
//
void ServerCommands::PrintHUDMessage::Execute()
{
	// We cannot create the message if there's no status bar to attach it to.
	if ( StatusBar == NULL )
		return;

	// [BB] We can't create the message if the font doesn't exist.
	FFont *font = V_GetFont( fontName.IsNotEmpty() ? fontName : "SmallFont" );
	if ( font == NULL )
		return;

	DHUDMessage *hudMessage;

	// [AK] Set the width and height of the HUD to zero if they weren't sent to us.
	if (( type & HUDMESSAGE_SEND_HUDSIZE ) == false )
		hudWidth = hudHeight = 0;

	// Create the message.
	switch ( type & HUDMESSAGETYPE_MASK )
	{
		default:
			hudMessage = new DHUDMessage( font, message, x, y, hudWidth, hudHeight, (EColorRange)color, holdTime );
			break;

		case HUDMESSAGETYPE_FADEOUT:
			hudMessage = new DHUDMessageFadeOut( font, message, x, y, hudWidth, hudHeight, (EColorRange)color, holdTime, outTime );
			break;

		case HUDMESSAGETYPE_TYPEONFADEOUT:
			hudMessage = new DHUDMessageTypeOnFadeOut( font, message, x, y, hudWidth, hudHeight, (EColorRange)color, inTime, holdTime, outTime );
			break;

		case HUDMESSAGETYPE_FADEINOUT:
			hudMessage = new DHUDMessageFadeInOut( font, message, x, y, hudWidth, hudHeight, (EColorRange)color, holdTime, inTime, outTime );
			break;
	}

	// [AK] Extra stuff to do if this is supposed to be an ACS HUD message.
	if ( type & HUDMESSAGE_ACS )
	{
		// [AK] Disable the clipping rectangle if it wasn't sent to us.
		if (( type & HUDMESSAGE_SEND_CLIPRECT ) == false )
		{
			clipRectLeft = clipRectTop = clipRectWidth = clipRectHeight = 0;
			clipRectHandleAspect = true;
		}

		hudMessage->SetClipRect( clipRectLeft, clipRectTop, clipRectWidth, clipRectHeight, clipRectHandleAspect );

		// [AK] Only set the wrap width if it was sent to us.
		if (( type & HUDMESSAGE_SEND_WRAPWIDTH ) && ( wrapWidth != 0 ))
			hudMessage->SetWrapWidth( wrapWidth );

		hudMessage->SetVisibility(( type & HUDMESSAGE_NET_VISIBLEMASK ) >> HUDMESSAGE_NET_VISIBLESHIFT );

		if ( type & HUDMESSAGE_NET_NOWRAP ) 
			hudMessage->SetNoWrap( true );

		if ( type & HUDMESSAGE_NET_ALPHA ) 
			hudMessage->SetAlpha( alpha );

		if ( type & HUDMESSAGE_NET_ADDBLEND ) 
			hudMessage->SetRenderStyle( STYLE_Add );
	}

	// Now attach the message.
	StatusBar->AttachMessage( hudMessage, id, zx::hudlayers::ComputeHudLayerOfNetType( type ));

	// Log the message if desired.
	if ( type & HUDMESSAGE_NET_LOG ) 
		CLIENT_LogHUDMessage( message, color );
}

//*****************************************************************************
//
void ServerCommands::PrintTeamScoresMessage::Execute( )
{
	if ( TEAM_CheckIfValid( team ) == false )
		return;

	// [AK] The assist player of a team isn't synced with the clients, so just
	// temporarily set it to the assister that was passed with this command.
	const unsigned int oldAssister = TEAM_GetAssistPlayer( team );
	TEAM_SetAssistPlayer( team, assister );

	TEAM_PrintScoresMessage( team, scorer, numPoints );
	TEAM_SetAssistPlayer( team, oldAssister );
}

//*****************************************************************************
//
static void client_SetGameMode( BYTESTREAM_s *pByteStream )
{
	UCVarValue	Value;

	GAMEMODE_SetCurrentMode ( static_cast<GAMEMODE_e> ( pByteStream->ReadByte() ) );

	// [BB] The client doesn't necessarily know the game mode in P_SetupLevel, so we have to call this here.
	if ( domination )
		DOMINATION_Init();

	Value.Bool = !!pByteStream->ReadByte();
	instagib.ForceSet( Value, CVAR_Bool );

	Value.Bool = !!pByteStream->ReadByte();
	buckshot.ForceSet( Value, CVAR_Bool );
}

//*****************************************************************************
//
static void client_SetGameSkill( BYTESTREAM_s *pByteStream )
{
	UCVarValue	Value;

	// Read in the gameskill setting, and set gameskill to this setting.
	Value.Int = clamp<int>( pByteStream->ReadByte(), 0, AllSkills.Size() - 1);
	gameskill.ForceSet( Value, CVAR_Int );

	// Do the same for botskill.
	Value.Int = pByteStream->ReadByte();
	botskill.ForceSet( Value, CVAR_Int );
}

//*****************************************************************************
//
static void client_SetGameDMFlags( BYTESTREAM_s *pByteStream )
{
	UCVarValue	Value;

	// Read in the dmflags value, and set it to this value.
	Value.Int = pByteStream->ReadLong();
	dmflags.ForceSet( Value, CVAR_Int );

	// Do the same for dmflags2.
	Value.Int = pByteStream->ReadLong();
	dmflags2.ForceSet( Value, CVAR_Int );

	// ... and compatflags.
	Value.Int = pByteStream->ReadLong();
	compatflags.ForceSet( Value, CVAR_Int );

	// ... and compatflags.
	Value.Int = pByteStream->ReadLong();
	compatflags2.ForceSet( Value, CVAR_Int );

	// [BB] ... and zacompatflags.
	Value.Int = pByteStream->ReadLong();
	zacompatflags.ForceSet( Value, CVAR_Int );

	// [BB] ... and zadmflags.
	Value.Int = pByteStream->ReadLong();
	zadmflags.ForceSet( Value, CVAR_Int );

	// [TRSR] ... and sv_forbidvoteflags.
	Value.Int = pByteStream->ReadLong();
	sv_forbidvoteflags.ForceSet( Value, CVAR_Int );
}

//*****************************************************************************
//
static void client_SetGameModeLimits( BYTESTREAM_s *pByteStream )
{
	UCVarValue	Value;

	// Read in, and set the value for fraglimit.
	Value.Int = pByteStream->ReadShort();
	fraglimit.ForceSet( Value, CVAR_Int );

	// Read in, and set the value for timelimit.
	Value.Float = pByteStream->ReadFloat();
	timelimit.ForceSet( Value, CVAR_Float );

	// Read in, and set the value for pointlimit.
	Value.Int = pByteStream->ReadShort();
	pointlimit.ForceSet( Value, CVAR_Int );

	// Read in, and set the value for duellimit.
	Value.Int = pByteStream->ReadByte();
	duellimit.ForceSet( Value, CVAR_Int );

	// Read in, and set the value for winlimit.
	Value.Int = pByteStream->ReadByte();
	winlimit.ForceSet( Value, CVAR_Int );

	// Read in, and set the value for wavelimit.
	Value.Int = pByteStream->ReadByte();
	wavelimit.ForceSet( Value, CVAR_Int );

	// Read in, and set the value for sv_cheats.
	Value.Int = pByteStream->ReadByte();
	sv_cheats.ForceSet( Value, CVAR_Int );
	// [rc4l] The server's answer opens or closes the dev-mode gate.
	zx::devmode::Refresh();
	// [BB] This ensures that am_cheat respects the sv_cheats value we just set.
	am_cheat.Callback();
	// [TP] Same for turbo
	turbo.Callback();

	// Read in, and set the value for sv_fastweapons.
	Value.Int = pByteStream->ReadByte();
	sv_fastweapons.ForceSet( Value, CVAR_Int );

	// Read in, and set the value for sv_maxlives.
	Value.Int = pByteStream->ReadByte();
	sv_maxlives.ForceSet( Value, CVAR_Int );

	// Read in, and set the value for sv_maxteams.
	Value.Int = pByteStream->ReadByte();
	sv_maxteams.ForceSet( Value, CVAR_Int );

	// [BB] Read in, and set the value for sv_gravity.
	Value.Float = pByteStream->ReadFloat();
	sv_gravity.ForceSet( Value, CVAR_Float );

	// [BB] Read in, and set the value for sv_aircontrol.
	Value.Float = pByteStream->ReadFloat();
	sv_aircontrol.ForceSet( Value, CVAR_Float );

	// [WS] Read in, and set the value for sv_coop_damagefactor.
	Value.Float = pByteStream->ReadFloat();
	sv_coop_damagefactor.ForceSet( Value, CVAR_Float );

	// [WS] Read in, and set the value for alwaysapplydmflags.
	Value.Bool = pByteStream->ReadBit();
	alwaysapplydmflags.ForceSet( Value, CVAR_Bool );

	// [AK] Read in, and set the value for sv_unlimited_pickup.
	Value.Bool = pByteStream->ReadBit();
	sv_unlimited_pickup.ForceSet( Value, CVAR_Bool );

	// [TP] Yea.
	Value.Bool = pByteStream->ReadBit();
	sv_limitcommands.ForceSet( Value, CVAR_Bool );

	// [AK] Read in, and set the value for sv_respawninsurvivalinvasion.
	Value.Bool = pByteStream->ReadBit();
	sv_respawninsurvivalinvasion.ForceSet( Value, CVAR_Bool );

	// [rc4l] Ported from zandronum@f5b68175b468f0fdfb7119369fa10d5ba87f2464: read in, and set the value for sv_requireskulltoscore.
	Value.Bool = pByteStream->ReadBit();
	sv_requireskulltoscore.ForceSet( Value, CVAR_Bool );

	// [AM] Read in, and set the value for lobby.
	Value.String = const_cast<char*>( pByteStream->ReadString());
	lobby.ForceSet( Value, CVAR_String );

	// [AK] Read in, and set the value for sv_allowprivatechat.
	Value.Int = pByteStream->ReadByte();
	sv_allowprivatechat.ForceSet( Value, CVAR_Int );

	// [AK] Read in, and set the value for sv_allowvoicechat.
	Value.Int = pByteStream->ReadByte();
	sv_allowvoicechat.ForceSet( Value, CVAR_Int );

	// [AK] Read in, and set the value for sv_proximityvoicechat.
	Value.Bool = !!pByteStream->ReadByte();
	sv_proximityvoicechat.ForceSet( Value, CVAR_Bool );

	// [AK] Read in, and set the value for sv_minproximityrolloffdist.
	Value.Float = pByteStream->ReadFloat();
	sv_minproximityrolloffdist.ForceSet( Value, CVAR_Float );

	// [AK] Read in, and set the value for sv_maxproximityrolloffdist.
	Value.Float = pByteStream->ReadFloat();
	sv_maxproximityrolloffdist.ForceSet( Value, CVAR_Float );

	// [AK] Read in, and set the value for sv_respawndelaytime.
	Value.Float = pByteStream->ReadFloat();
	sv_respawndelaytime.ForceSet( Value, CVAR_Float );

	// [TRSR] Read in, and set the value for sv_nocallvote.
	Value.Int = pByteStream->ReadByte();
	sv_nocallvote.ForceSet( Value, CVAR_Int );

	// [RK] Read in, and set the value for sv_minfov.
	Value.Float = pByteStream->ReadFloat();
	sv_minfov.ForceSet( Value, CVAR_Float );

	// [RK] Read in, and set the value for sv_maxfov.
	Value.Float = pByteStream->ReadFloat();
	sv_maxfov.ForceSet( Value, CVAR_Float );
}

//*****************************************************************************
//
static void client_SetGameEndLevelDelay( BYTESTREAM_s *pByteStream )
{
	ULONG	ulDelay;

	ulDelay = pByteStream->ReadShort();

	GAME_SetEndLevelDelay( ulDelay );
}

//*****************************************************************************
//
static void client_SetGameModeState( BYTESTREAM_s *pByteStream )
{
	ULONG	ulModeState;
	ULONG	ulCountdownTicks;

	ulModeState = pByteStream->ReadByte();
	ulCountdownTicks = pByteStream->ReadShort();

	if ( duel )
	{
		DUEL_SetState( (DUELSTATE_e)ulModeState );
		DUEL_SetCountdownTicks( ulCountdownTicks );
	}
	else if ( lastmanstanding || teamlms )
	{
		LASTMANSTANDING_SetState( (LMSSTATE_e)ulModeState );
		LASTMANSTANDING_SetCountdownTicks( ulCountdownTicks );
	}
	else if ( possession || teampossession )
	{
		POSSESSION_SetState( (PSNSTATE_e)ulModeState );
		if ( (PSNSTATE_e)ulModeState == PSNS_ARTIFACTHELD )
			POSSESSION_SetArtifactHoldTicks( ulCountdownTicks );
		else
			POSSESSION_SetCountdownTicks( ulCountdownTicks );
	}
	else if ( survival )
	{
		SURVIVAL_SetState( (SURVIVALSTATE_e)ulModeState );
		SURVIVAL_SetCountdownTicks( ulCountdownTicks );
	}
	else if ( invasion )
	{
		INVASION_SetState( (INVASIONSTATE_e)ulModeState );
		INVASION_SetCountdownTicks( ulCountdownTicks );
	}
}

//*****************************************************************************
//
static void client_SetDuelNumDuels( BYTESTREAM_s *pByteStream )
{
	ULONG	ulNumDuels;

	// Read in the number of duels that have occured.
	ulNumDuels = pByteStream->ReadByte();

	DUEL_SetNumDuels( ulNumDuels );
}

//*****************************************************************************
//
static void client_SetLMSSpectatorSettings( BYTESTREAM_s *pByteStream )
{
	UCVarValue	Value;

	Value.Int = pByteStream->ReadLong();
	lmsspectatorsettings.ForceSet( Value, CVAR_Int );
}

//*****************************************************************************
//
static void client_SetLMSAllowedWeapons( BYTESTREAM_s *pByteStream )
{
	UCVarValue	Value;

	Value.Int = pByteStream->ReadLong();
	lmsallowedweapons.ForceSet( Value, CVAR_Int );
}

//*****************************************************************************
//
static void client_SetInvasionNumMonstersLeft( BYTESTREAM_s *pByteStream )
{
	ULONG	ulNumMonstersLeft;
	ULONG	ulNumArchVilesLeft;

	// Read in the number of monsters left.
	ulNumMonstersLeft = pByteStream->ReadShort();

	// Read in the number of arch-viles left.
	ulNumArchVilesLeft = pByteStream->ReadShort();

	// Set the number of monsters/archies left.
	INVASION_SetNumMonstersLeft( ulNumMonstersLeft );
	INVASION_SetNumArchVilesLeft( ulNumArchVilesLeft );
}

//*****************************************************************************
//
static void client_SetInvasionWave( BYTESTREAM_s *pByteStream )
{
	ULONG	ulWave;

	// Read in the current wave we're on.
	ulWave = pByteStream->ReadByte();

	// Set the current wave in the invasion module.
	INVASION_SetCurrentWave( ulWave );
}

//*****************************************************************************
//
static void client_SetSimpleCTFSTMode( BYTESTREAM_s *pByteStream )
{
	bool	bSimpleCTFST;

	// Read in whether or not we're in the simple version of these game modes.
	bSimpleCTFST = !!pByteStream->ReadByte();

	// Set the simple CTF/ST mode.
	TEAM_SetSimpleCTFSTMode( bSimpleCTFST );
}

//*****************************************************************************
//
static void client_DoPossessionArtifactPickedUp( BYTESTREAM_s *pByteStream )
{
	ULONG	ulPlayer;
	ULONG	ulTicks;

	// Read in the player who picked up the possession artifact.
	ulPlayer = pByteStream->ReadByte();

	// Read in how many ticks remain until the player potentially scores a point.
	ulTicks = pByteStream->ReadShort();

	// If this is an invalid player, break out.
	if ( PLAYER_IsValidPlayer( ulPlayer ) == false )
		return;

	// If we're not playing possession, there's no need to do this.
	if (( possession == false ) && ( teampossession == false ))
		return;

	// Finally, call the function that handles the picking up of the artifact.
	POSSESSION_ArtifactPickedUp( &players[ulPlayer], ulTicks );
}

//*****************************************************************************
//
static void client_DoPossessionArtifactDropped( BYTESTREAM_s *pByteStream )
{
	// If we're not playing possession, there's no need to do this.
	if (( possession == false ) && ( teampossession == false ))
		return;

	// Simply call this function.
	POSSESSION_ArtifactDropped( );
}

//*****************************************************************************
//
static void client_DoGameModeFight( BYTESTREAM_s *pByteStream )
{
	ULONG	ulWave;

	// What wave are we starting? (invasion only).
	ulWave = pByteStream->ReadByte();

	// Play fight sound, and draw gfx.
	if ( duel )
		DUEL_DoFight( );
	else if ( lastmanstanding || teamlms )
		LASTMANSTANDING_DoFight( );
	else if ( possession || teampossession )
		POSSESSION_DoFight( );
	else if ( survival )
		SURVIVAL_DoFight( );
	else if ( invasion )
		INVASION_BeginWave( ulWave );
}

//*****************************************************************************
//
static void client_DoGameModeCountdown( BYTESTREAM_s *pByteStream )
{
	ULONG	ulTicks;

	ulTicks = pByteStream->ReadShort();

	// Begin the countdown.
	if ( duel )
	{
		DUEL_StartCountdown( ulTicks );
	}
	else if ( lastmanstanding || teamlms )
	{
		LASTMANSTANDING_StartCountdown( ulTicks );
	}
	else if ( possession || teampossession )
	{
		POSSESSION_StartCountdown( ulTicks );
	}
	else if ( survival )
	{
		SURVIVAL_StartCountdown( ulTicks );
	}
	else if ( invasion )
	{
		if ( INVASION_GetCurrentWave( ) == 0 )
			INVASION_StartFirstCountdown( ulTicks );
		else
			INVASION_StartCountdown( ulTicks );
	}
}

//*****************************************************************************
//
static void client_DoGameModeWinSequence( BYTESTREAM_s *pByteStream )
{
	ULONG	ulWinner;

	ulWinner = pByteStream->ReadByte();

	// Begin the win sequence.
	if ( duel )
		DUEL_DoWinSequence( ulWinner );
	else if ( lastmanstanding || teamlms )
	{
		if ( lastmanstanding && ( ulWinner == static_cast<ULONG>(consoleplayer) ))
			ANNOUNCER_PlayEntry( cl_announcer, "YouWin" );
		else if ( teamlms && players[consoleplayer].bOnTeam && ( ulWinner == players[consoleplayer].Team ))
			ANNOUNCER_PlayEntry( cl_announcer, "YouWin" );

		LASTMANSTANDING_DoWinSequence( ulWinner );
	}
//	else if ( possession || teampossession )
//		POSSESSION_DoWinSequence( ulWinner );
	else if ( invasion )
		INVASION_DoWaveComplete( );
}

//*****************************************************************************
//
static void client_SetTeamScore( BYTESTREAM_s *pByteStream )
{
	// Read in the team having its score updated.
	ULONG ulTeam = pByteStream->ReadByte();

	// Should it be announced?
	bool bAnnounce = !!pByteStream->ReadBit();

	// Read in the team's new score.
	ULONG ulType = pByteStream->ReadShortByte( 5 );
	LONG lScore = pByteStream->ReadVariable();

	// Don't announce the score change if we're receiving a snapshot of the level!
	if ( g_ConnectionState != CTS_ACTIVE )
		bAnnounce = false;

	switch ( ulType )
	{
		case TEAMSCORE_FRAGS:
			TEAM_SetFragCount( ulTeam, lScore, bAnnounce );
			break;

		case TEAMSCORE_POINTS:
			TEAM_SetPointCount( ulTeam, lScore, bAnnounce );
			break;
		
		case TEAMSCORE_WINS:
			TEAM_SetWinCount( ulTeam, lScore, bAnnounce );
			break;
	}

	HUD_ShouldRefreshBeforeRendering( );
}

//*****************************************************************************
//
static void client_SetTeamReturnTicks( BYTESTREAM_s *pByteStream )
{
	ULONG	ulTeam;
	ULONG	ulTicks;

	// Read in the team having its return ticks altered.
	ulTeam = pByteStream->ReadByte();

	// Read in the return ticks value.
	ulTicks = pByteStream->ReadShort();

	// Finally, set the return ticks for the given team.
	TEAM_SetReturnTicks( ulTeam, ulTicks );
}

//*****************************************************************************
//
static void client_TeamItemReturned( BYTESTREAM_s *byteStream )
{
	// Read in the team that the item has been returned for.
	// [AK] Read in the player that returned the item first.
	const unsigned int player = byteStream->ReadByte( );
	const unsigned int team = byteStream->ReadByte( );

	// Finally, just call this function that does all the dirty work.
	TEAM_ExecuteReturnRoutine( team, PLAYER_IsValidPlayer( player ) ? players[player].mo : nullptr );
}

//*****************************************************************************
//
static void client_TeamItemDropped( BYTESTREAM_s *byteStream )
{
	// Read in the player that dropped the item.
	const unsigned int player = byteStream->ReadByte( );
	const unsigned int team = byteStream->ReadByte( );

	// Finally, just call this function that does all the dirty work.
	ATeamItem::Drop( &players[player], team );
}

//*****************************************************************************
//
void ServerCommands::SpawnMissile::Execute()
{
	CLIENT_SpawnMissile( missileType, x, y, z, velX, velY, velZ, netID, targetNetID );
}

//*****************************************************************************
//
void ServerCommands::SpawnMissileExact::Execute()
{
	CLIENT_SpawnMissile( missileType, x, y, z, velX, velY, velZ, netID, targetNetID );
}

//*****************************************************************************
//
// [MGOOOOOO] features/decals: a missile's mark, whose explosion the snapshot shows.
void ServerCommands::FuaMissileMark::Execute()
{
	const short travel[3] = { static_cast<short>( flat ? travelX : 0 ), static_cast<short>( flat ? travelY : 0 ), static_cast<short>( flat ? travelZ : 0 ) };
	if ( gamestate == GS_LEVEL )
		zx::decals::MarkTold( missileType, index, x, y, z, flat, flat && ceiling, flat && anchorCeiling, travel );
}

//*****************************************************************************
//
void ServerCommands::MissileExplode::Execute()
{
	line_t *line;

	zx::netclient::NoteMapWrite( );   // [Doruk-Aksoy] voids the tic's end scan of the map
	if ( lineId >= 0 && lineId < numlines )
		line = &lines[lineId];
	else
		line = NULL;

	// Move the new actor to the position.
	CLIENT_MoveThing( missile, x, y, z );

	// Blow it up!
	// [BB] Only if it's not already in its death state.
	if ( missile->InState ( NAME_Death ) == false )
		P_ExplodeMissile( missile, line, NULL );
}

//*****************************************************************************
//
void ServerCommands::WeaponSound::Execute()
{
	client_NoteHeldSound( zx::netclient::kHeldOneShot );
	// Don't play the sound if the console player is spying through this player's eyes.
	if ( player->mo->CheckLocalView( consoleplayer ) )
		return;

	S_Sound( player->mo, CHAN_WEAPON | CHAN_TOLD, sound, 1, ATTN_NORM );
}

//*****************************************************************************
//
void ServerCommands::WeaponChange::Execute()
{
	// If we dont have this weapon already, we do now!
	AWeapon *weapon = static_cast<AWeapon *>( player->mo->FindInventory( weaponType ));
	if ( weapon == NULL )
		weapon = static_cast<AWeapon *>( player->mo->GiveInventoryType( weaponType ));

	// If he still doesn't have the object after trying to give it to him... then YIKES!
	if ( weapon == NULL )
	{
		CLIENT_PrintWarning( "client_WeaponChange: Failed to give inventory type, %s!\n", weaponType->TypeName.GetChars() );
		return;
	}

	// [Kaori-Chani] features/net-snapshot: and here, where the raise comes at once.
	zx::netsnapshot::NoteWeaponSwitch( player );

	// Bring the weapon up if necessary.
	if ( ( player->ReadyWeapon != weapon ) || ( ( player->PendingWeapon != WP_NOCHANGE ) && ( player->PendingWeapon != weapon ) ) )
		player->PendingWeapon = weapon;

	// Confirm to the server that this is the weapon we're using.
	CLIENT_UpdatePendingWeapon( player );

	// [BB] Ensure that the weapon is brought up. Note: Needs to be done after calling
	// CLIENT_UpdatePendingWeapon because P_BringUpWeapon clears PendingWeapon to WP_NOCHANGE.
	P_BringUpWeapon( player );
}

//*****************************************************************************
//
void ServerCommands::WeaponRailgun::Execute()
{
	// If this is not an extended railgun command, we'll need to assume some defaults.
	if ( CheckExtended() == false )
	{
		angleOffset = 0;
		spawnClass = nullptr;
		duration = 0;
		sparsity = 1.0f;
		drift = 1.0f;
		spiralOffset = 270;
	}

	angle_t angle = source->angle + angleOffset;
	// [Kaori-Chani] features/net-snapshot: whose sound and decal, as the ready one may be behind.
	const PClass *weapon = zx::netsnapshot::ShotWeaponClass( source->player );
	TArray<FRailSegment> trail;
	const FRailSegment straight = { start, end };
	trail.Push( straight );
	P_DrawRailTrail( source, trail, color1, color2, maxDiff, flags, spawnClass, angle,
		duration, sparsity, drift, spiralOffset, weapon );

	// [rc4l] Ported from zandronum@a8d26c5591fafdaa655603fc42e1198ecf860d5b: a rail this client did not predict marks where it stopped.
	if ( hitSurface )
		zx::decals::MarkRailEnd( source, start, end, usePuffDecal ? puffClass : weapon );
}

//*****************************************************************************
//
void ServerCommands::SetWeaponZoomFactor::Execute()
{
	P_SetPlayerWeaponZoomFactor( player, zoom, flags );
}

//*****************************************************************************
//
// [MGOOOOOO] The 3D midtextures a plane carries, moved with a height the server wrote, as its own mover moved them there; a joiner's full update and a reset send their offsets whole after it.
static void client_Carry3dMidtex( sector_t *sector, fixed_t move, bool ceiling )
{
	const extsector_t::midtex::plane &plane = ceiling ? sector->e->Midtex.Ceiling : sector->e->Midtex.Floor;
	if (( move == 0 ) || ( plane.AttachedLines.Size( ) == 0 ) || ( g_ConnectionState != CTS_ACTIVE ))
		return;

	zx::netclient::NoteMapWrite( );
	P_Scroll3dMidtex( sector, 0, move, ceiling );
}

//*****************************************************************************
//
void ServerCommands::SetSectorFloorPlane::Execute()
{
	// [Kaori-Chani] features/net-snapshot: a plane a record owns, or one linked to it, is
	// corrected there, and this absolute write would undo it.
	if ( zx::netsnapshot::MoverSkipsPlaneWrite( sector, false, height ))
		return;

	// Calculate the change in floor height.
	fixed_t delta = height - sector->floorplane.d;

	// Store the original height position.
	fixed_t lastPos = sector->floorplane.d;

	// Change the height.
	sector->floorplane.ChangeHeight( -delta );

	// Call this to update various actor's within the sector.
	P_ChangeSector( sector, false,(int)( -delta), 0, false );

	// Finally, adjust textures.
	sector->SetPlaneTexZ(sector_t::floor, sector->GetPlaneTexZ(sector_t::floor) + sector->floorplane.HeightDiff( lastPos ) );
	client_Carry3dMidtex( sector, -delta, false );

	// [Kaori-Chani] features/net-snapshot: traced before the writes below, so a propagated
	// one logs after its cause.
	zx::netsnapshot::TracePlaneWrite( sector, sector_t::floor, "SetSectorFloorPlane",
		lastPos, sector->floorplane.d );

	// [BB] We also need to move any linked sectors.
	// [Kaori-Chani] features/net-snapshot: not during a map reset, where the server writes
	// each driven sector itself.
	if ( zx::netsnapshot::MoverInReset( ) == false )
		P_MoveLinkedSectors(sector, false, -delta, false, "cmd");
}

//*****************************************************************************
//
void ServerCommands::SetSectorCeilingPlane::Execute()
{
	// [Kaori-Chani] features/net-snapshot: as in SetSectorFloorPlane.
	if ( zx::netsnapshot::MoverSkipsPlaneWrite( sector, true, height ))
		return;

	// Calculate the change in ceiling height.
	fixed_t delta = height - sector->ceilingplane.d;

	// Store the original height position.
	fixed_t lastPos = sector->ceilingplane.d;

	// Change the height.
	sector->ceilingplane.ChangeHeight( delta );

	// Call this to update various actors within the sector.
	// [rc4l] Ported from zandronum@38e71b91375ccbd4efc29c4bd2c9944b1ba09c0e: it also renews the 3D floor light lists, which copy the plane.
	P_ChangeSector( sector, false,(int)( delta), 1, false );

	// Finally, adjust textures.
	sector->SetPlaneTexZ(sector_t::ceiling, sector->GetPlaneTexZ(sector_t::ceiling) + sector->ceilingplane.HeightDiff( lastPos ) );
	client_Carry3dMidtex( sector, delta, true );

	// [Kaori-Chani] features/net-snapshot: the ceiling half of the trace above.
	zx::netsnapshot::TracePlaneWrite( sector, sector_t::ceiling, "SetSectorCeilingPlane",
		lastPos, sector->ceilingplane.d );

	// [BB] We also need to move any linked sectors.
	// [Kaori-Chani] features/net-snapshot: as in SetSectorFloorPlane.
	if ( zx::netsnapshot::MoverInReset( ) == false )
		P_MoveLinkedSectors(sector, false, delta, true, "cmd");
}

//*****************************************************************************
//
void ServerCommands::SetSectorFloorPlaneSlope::Execute()
{
	sector->floorplane.a = a;
	sector->floorplane.b = b;
	sector->floorplane.c = c;
	sector->floorplane.ic = DivScale32( 1, sector->floorplane.c );
}

//*****************************************************************************
//
void ServerCommands::SetSectorCeilingPlaneSlope::Execute()
{
	sector->ceilingplane.a = a;
	sector->ceilingplane.b = b;
	sector->ceilingplane.c = c;
	sector->ceilingplane.ic = DivScale32( 1, sector->ceilingplane.c );
}

//*****************************************************************************
//
void ServerCommands::SetSectorLightLevel::Execute()
{
	sector->lightlevel = lightLevel;
}

//*****************************************************************************
//
void ServerCommands::SetSectorColor::Execute()
{
	sector->SetColor( red, green, blue, desaturate, false, true );
}

//*****************************************************************************
//
void ServerCommands::SetSectorColorByTag::Execute()
{
	zx::netclient::NoteMapWrite( );   // [Doruk-Aksoy] voids the tic's end scan of the map
	int secnum;
	FSectorTagIterator itr( tag );

	while (( secnum = itr.Next( )) >= 0 )
		sectors[secnum].SetColor( red, green, blue, desaturate, false, true );
}

//*****************************************************************************
//
void ServerCommands::SetSectorFade::Execute()
{
	sector->SetFade( red, green, blue, false, true );
}

//*****************************************************************************
//
void ServerCommands::SetSectorFadeByTag::Execute()
{
	zx::netclient::NoteMapWrite( );   // [Doruk-Aksoy] voids the tic's end scan of the map
	int secnum;
	FSectorTagIterator itr( tag );

	while (( secnum = itr.Next( )) >= 0 )
		sectors[secnum].SetFade( red, green, blue, false, true );
}

//*****************************************************************************
//
void ServerCommands::SetSectorFlat::Execute()
{
	// Not in a level. Nothing to do!
	if ( gamestate != GS_LEVEL )
		return;

	sector->SetTexture( sector_t::ceiling, TexMan.GetTexture( ceilingFlatName, FTexture::TEX_Flat ));
	sector->SetTexture( sector_t::floor, TexMan.GetTexture( floorFlatName, FTexture::TEX_Flat ));
}

//*****************************************************************************
//
void ServerCommands::SetSectorPanning::Execute()
{
	// Finally, set the offsets.
	sector->SetXOffset( sector_t::ceiling, ceilingXOffset );
	sector->SetYOffset( sector_t::ceiling, ceilingYOffset );
	sector->SetXOffset( sector_t::floor, floorXOffset );
	sector->SetYOffset( sector_t::floor, floorYOffset );
}

//*****************************************************************************
//
void ServerCommands::SetSectorRotation::Execute()
{
	sector->SetAngle(sector_t::ceiling, ceilingRotation * ANGLE_1 );
	sector->SetAngle(sector_t::floor, floorRotation * ANGLE_1 );
}

//*****************************************************************************
//
void ServerCommands::SetSectorRotationByTag::Execute()
{
	zx::netclient::NoteMapWrite( );   // [Doruk-Aksoy] voids the tic's end scan of the map
	int secnum;
	FSectorTagIterator itr( tag );

	while (( secnum = itr.Next( )) >= 0 )
	{
		sectors[secnum].SetAngle( sector_t::floor, floorRotation * ANGLE_1 );
		sectors[secnum].SetAngle( sector_t::ceiling, ceilingRotation * ANGLE_1 );
	}
}

//*****************************************************************************
//
void ServerCommands::SetSectorScale::Execute()
{
	sector->SetXScale( sector_t::ceiling, ceilingXScale );
	sector->SetYScale( sector_t::ceiling, ceilingYScale );
	sector->SetXScale( sector_t::floor, floorXScale );
	sector->SetYScale( sector_t::floor, floorYScale );
}

//*****************************************************************************
//
void ServerCommands::SetSectorSpecial::Execute()
{
	sector->special = special;
}

//*****************************************************************************
//
void ServerCommands::SetSectorFriction::Execute()
{
	sector->friction = friction;
	sector->movefactor = moveFactor;

	// I'm not sure if we need to do this, but let's do it anyway.
	if ( friction == ORIG_FRICTION )
		sector->special &= ~FRICTION_MASK;
	else
		sector->special |= FRICTION_MASK;
}

//*****************************************************************************
//
void ServerCommands::SetSectorAngleYOffset::Execute()
{
	sector->planes[sector_t::ceiling].xform.base_angle = ceilingBaseAngle;
	sector->planes[sector_t::ceiling].xform.base_yoffs = ceilingBaseYOffset;
	sector->planes[sector_t::floor].xform.base_angle = floorBaseAngle;
	sector->planes[sector_t::floor].xform.base_yoffs = floorBaseYOffset;
}

//*****************************************************************************
//
void ServerCommands::SetSectorGravity::Execute()
{
	sector->gravity = gravity;
}

//*****************************************************************************
// [Doruk-Aksoy] features/acs-parity: a particle a server script spawned near this client.
void ServerCommands::SpawnParticle::Execute()
{
	zx::acsparity::ParticleSpawn particle;
	particle.spawn = true;
	particle.color = color & 0xFFFFFF;
	particle.bright = bright != 0;
	particle.ttl = ttl;
	particle.alpha = alpha;
	particle.fadestep = fadestep;
	particle.size = size;
	particle.sizestep = sizestep;
	const int32_t fields[9] = { x, y, z, velX, velY, velZ, accX, accY, accZ };
	for ( int k = 0; k < 3; k++ )
	{
		particle.pos[k] = fields[k];
		particle.vel[k] = fields[3 + k];
		particle.acc[k] = fields[6 + k];
	}
	P_SpawnAcsParticle( particle );
}

//*****************************************************************************
// [Doruk-Aksoy] features/acs-parity: a plane's terrain a server script or the map gave it, a name this client's TERRAIN lumps lack giving its flat's.
void ServerCommands::SetSectorTerrain::Execute()
{
	sector->terrainnum[sector_t::floor] = P_FindTerrain( floorTerrain );
	sector->terrainnum[sector_t::ceiling] = P_FindTerrain( ceilingTerrain );
}

//*****************************************************************************
// [Doruk-Aksoy] features/sector-glow: each plane's own glow from the server.
void ServerCommands::SetSectorGlow::Execute()
{
	sector->planes[sector_t::floor].GlowColor = (DWORD)floorColor;
	sector->planes[sector_t::floor].GlowHeight = floorHeight;
	sector->planes[sector_t::ceiling].GlowColor = (DWORD)ceilingColor;
	sector->planes[sector_t::ceiling].GlowHeight = ceilingHeight;
	sector->fua_dirty++;	// [Doruk-Aksoy] the wall caches re-bake its walls' glow
}

//*****************************************************************************
// [Doruk-Aksoy] features/fog-density: a sector's own fog density from the server.
void ServerCommands::SetSectorFogDensity::Execute()
{
	sector->FogDensity = density;
}

//*****************************************************************************
// [Doruk-Aksoy] features/destructible: a sector's health from the server, its groups following.
void ServerCommands::SetSectorHealth::Execute()
{
	zx::destructible::ApplySectorHealth( sector, floor, ceiling, part3d );
}

//*****************************************************************************
// [Doruk-Aksoy] features/destructible: a line's health from the server, its group following.
void ServerCommands::SetLineHealth::Execute()
{
	zx::destructible::ApplyLineHealth( line, health );
}

//*****************************************************************************
// [Doruk-Aksoy] features/portals: the line a line's portal leads to now, from the server's Line_SetPortalTarget.
void ServerCommands::FuaSetLinePortalTarget::Execute()
{
	P_SetLinePortalDestination( line, destination );
}

//*****************************************************************************
// [Doruk-Aksoy] features/sector-damage: a sector's own damage from its server, for this client's damage tint.
void ServerCommands::SetSectorDamage::Execute()
{
	sector->damage.amount = amount;
	sector->damage.type = type;
	sector->damage.interval = (short)interval;
	sector->damage.leak = (short)leak;
	sector->damage.flags = (unsigned)flags;
}

//*****************************************************************************
//
void ServerCommands::SetSectorReflection::Execute()
{
	sector->reflect[sector_t::ceiling] = ceilingReflection;
	sector->reflect[sector_t::floor] = floorReflection;
}

//*****************************************************************************
//
void ServerCommands::StopSectorLightEffect::Execute()
{
	TThinkerIterator<DLighting>		Iterator;
	DLighting						*pEffect;

	while (( pEffect = Iterator.Next( )) != NULL )
	{
		if ( pEffect->GetSector( ) == sector )
		{
			pEffect->Destroy( );
			return;
		}
	}
}

//*****************************************************************************
//
void ServerCommands::DestroyAllSectorMovers::Execute()
{
	zx::netclient::NoteMapWrite( );   // [Doruk-Aksoy] voids the tic's end scan of the map
	// [Kaori-Chani] features/net-snapshot: the reset's writes are done, so the window the
	// client opened at G_ResetMap closes here, ahead of the teardown below.
	zx::netsnapshot::MoverResetEnd( );

	// [Kaori-Chani] features/net-snapshot: the module's teardown in place of the loop that
	// was here, which stops both channels before either Destroy; see DestroySectorMovers.
	zx::netsnapshot::DestroySectorMovers( );
}

//*****************************************************************************
//
void ServerCommands::SetSectorLink::Execute()
{
	P_AddSectorLinks( sector, tag, ceiling, moveType );
}

//*****************************************************************************
//
void ServerCommands::DoSectorLightFireFlicker::Execute()
{
	new DFireFlicker( sector, maxLight, minLight );
}

//*****************************************************************************
//
void ServerCommands::DoSectorLightFlicker::Execute()
{
	new DFlicker( sector, maxLight, minLight );
}

//*****************************************************************************
//
void ServerCommands::DoSectorLightLightFlash::Execute()
{
	new DLightFlash( sector, minLight, maxLight );
}

//*****************************************************************************
//
void ServerCommands::DoSectorLightStrobe::Execute()
{
	DStrobe *strobe = new DStrobe( sector, maxLight, minLight, brightTime, darkTime );
	strobe->SetCount( count );
}

//*****************************************************************************
//
void ServerCommands::DoSectorLightGlow::Execute()
{
	new DGlow( sector );
}

//*****************************************************************************
//
void ServerCommands::DoSectorLightGlow2::Execute()
{
	// Create the light effect.
	DGlow2 *glow2 = new DGlow2( sector, startLight, endLight, maxTics, oneShot );
	glow2->SetTics( tics );
}

//*****************************************************************************
//
void ServerCommands::DoSectorLightPhased::Execute()
{
	new DPhased( sector, baseLevel, phase );
}

//*****************************************************************************
//
void ServerCommands::SetLineAlpha::Execute()
{
	line->Alpha = alpha;
}

//*****************************************************************************
// [Doruk-Aksoy] features/line-specials: a line's automap style from its server, one past UZDoom's styles drawing the line's kind.
void ServerCommands::SetLineAutomapStyle::Execute()
{
	line->automapstyle = zx::linespecials::ComputeAutomapStyleKnown( style ) ? (BYTE)style : 0;
}

//*****************************************************************************
// [Doruk-Aksoy] features/line-specials: the server's Line_SetAutomapFlags marking a line mapped or not, after which this client maps it as it sees it.
void ServerCommands::SetLineMapped::Execute()
{
	if ( mapped )
		line->flags |= ML_MAPPED;
	else
		line->flags &= ~ML_MAPPED;
}

//*****************************************************************************
//
static void client_SetLineTextureHelper ( line_t *pLine, ULONG ulSide, ULONG ulPosition, FTextureID texture )
{
	if ( pLine->sidedef[ulSide] == NULL )
		return;

	side_t *pSide = pLine->sidedef[ulSide];

	switch ( ulPosition )
	{
	case 0 /*TEXTURE_TOP*/:

		pSide->SetTexture(side_t::top, texture);
		break;
	case 1 /*TEXTURE_MIDDLE*/:

		pSide->SetTexture(side_t::mid, texture);
		break;
	case 2 /*TEXTURE_BOTTOM*/:

		pSide->SetTexture(side_t::bottom, texture);
		break;
	default:

		break;
	}
}
//*****************************************************************************
//
void ServerCommands::SetLineTexture::Execute()
{
	FTextureID texture = TexMan.GetTexture( textureName, FTexture::TEX_Wall, FTextureManager::TEXMAN_Overridable );

	if ( texture.Exists() )
		client_SetLineTextureHelper( line, side, position, texture );
	else
		CLIENT_PrintWarning( "SetLineTexture: unknown texture: %s\n", textureName.GetChars() );
}

//*****************************************************************************
//
void ServerCommands::SetLineTextureByID::Execute()
{
	FTextureID texture = TexMan.GetTexture( textureName, FTexture::TEX_Wall, FTextureManager::TEXMAN_Overridable );

	if ( texture.Exists() )
	{
		int linenum;
		FLineIdIterator itr( lineID );

		zx::netclient::NoteMapWrite( );   // [Doruk-Aksoy] voids the tic's end scan of the map
		while (( linenum = itr.Next( )) >= 0 )
			client_SetLineTextureHelper( &lines[linenum], side, position, texture );
	}
	else
		CLIENT_PrintWarning( "SetLineTextureByID: unknown texture: %s\n", textureName.GetChars() );
}

//*****************************************************************************
//
void ServerCommands::SetLineTextureOffset::Execute()
{
	if ( line->sidedef[side] == NULL )
		return;

	// [Doruk-Aksoy] Through the setters, which tell the render copy, since a client's fill compares only the sides noted.
	line->sidedef[side]->SetTextureXOffset( position, XOffset );

	// [Kaori-Chani] features/net-snapshot: not y on an owned plane's 3D midtexture, which
	// records move; x applies either way.
	if (( position == side_t::mid ) && zx::netsnapshot::MoverSkipsMidtexY( line ))
		return;

	line->sidedef[side]->SetTextureYOffset( position, YOffset );
}

//*****************************************************************************
//
void ServerCommands::SetLineTextureOffsetByID::Execute()
{
	zx::netclient::NoteMapWrite( );   // [Doruk-Aksoy] voids the tic's end scan of the map
	P_ExecuteSpecial( Line_SetTextureOffset, NULL, NULL, false, lineID,(int)( XOffset),(int)( YOffset), side, flags );
}

//*****************************************************************************
//
void ServerCommands::SetLineTextureScale::Execute()
{
	if ( line->sidedef[side] == NULL )
		return;

	// [Doruk-Aksoy] Through the setters, as the offsets are; a server's scale is never 0, which they would make 1.
	line->sidedef[side]->SetTextureXScale( position, XScale );
	line->sidedef[side]->SetTextureYScale( position, YScale );
}

//*****************************************************************************
//
void ServerCommands::SetLineTextureScaleByID::Execute()
{
	zx::netclient::NoteMapWrite( );   // [Doruk-Aksoy] voids the tic's end scan of the map
	P_ExecuteSpecial( Line_SetTextureScale, NULL, NULL, false, lineID,(int)( XScale),(int)( YScale), side, flags );
}

//*****************************************************************************
//
void ServerCommands::SetSomeLineFlags::Execute()
{
	// [rc4l] The same flags the server sends, replaced whole.
	line->flags &= ~zx::netprotocol::kClientLineFlags;
	line->flags |= ( blockFlags & zx::netprotocol::kClientLineFlags );
}

//*****************************************************************************
//
void ServerCommands::SetSideFlags::Execute()
{
	side->Flags = flags;
	side->NoteChanged( );	// [Doruk-Aksoy] a side has no flags setter, so the render copy is told here
}

//*****************************************************************************
//
// [Doruk-Aksoy] The start ACSScriptExecute and FuaACSScriptExecuteRefs share, named in its warning by `command`.
static void client_StartSentScript( AActor *activator, int netid, int levelnum, int lineid, int *args, bool backSide, bool always, const char *command )
{
	// [TP] Resolve the script netid into a script number
	int scriptNum = NETWORK_ACSScriptFromNetID( netid );

	// [TP] Make a name out of the levelnum
	FString mapname;
	level_info_t *levelinfo;
	if ( levelnum == 0 )
	{
		mapname = level.MapName;
	}
	else if (( levelinfo = FindLevelByNum ( levelnum )))
	{
		mapname = levelinfo->MapName;
	}
	else
	{
		CLIENT_PrintWarning( "client_%s: Couldn't find map by levelnum: %d\n", command, levelnum );
		return;
	}

	line_t* line;
	// [Kaori-Chani] Below 0 is no line, as the senders write it; line 0 is a line.
	if (( lineid < 0 ) || ( lineid >= numlines ))
		line = NULL;
	else
		line = &lines[lineid];
	zx::netclient::NoteMapWrite( );   // [Doruk-Aksoy] voids the tic's end scan of the map

	P_StartScript( activator, line, scriptNum, mapname, args, 4, ( backSide ? ACS_BACKSIDE : 0 ) | ( always ? ACS_ALWAYS : 0 ) );
}

//*****************************************************************************
//
void ServerCommands::ACSScriptExecute::Execute()
{
	// [Kaori-Chani] features/net-snapshot: an activator whose mirror hasn't entered yet is waited
	// for, and this runs again with it.
	if ( zx::netsnapshot::DeferUntilMirror( [copy = *this]( AActor *pActor ) mutable
		{ copy.SetActivator( pActor ); copy.Execute( ); } ))
		return;

	int args[4] = { arg0, arg1, arg2, arg3 };
	client_StartSentScript( activator, netid, levelnum, lineid, args, backSide, always, "ACSScriptExecute" );
}

//*****************************************************************************
//
void ServerCommands::FuaACSScriptExecuteRefs::Execute()
{
	// [Doruk-Aksoy] features/actor-refs: as ACSScriptExecute, waiting too for a ref argument's mirror yet to enter.
	const int mask = zx::actorrefs::ComputeRefMaskOf( ref0, ref1, ref2, ref3 );
	const int fields[4] = { arg0, arg1, arg2, arg3 };
	const int gens[4] = { gen0, gen1, gen2, gen3 };
	int sent[4];
	zx::actorrefs::ComputeNetRefsFromWire( fields, gens, mask, sent );
	if ( zx::netsnapshot::DeferUntilReady( activator, [sent, mask]( ) { return zx::actorrefs::NetRefsReady( sent, mask ); },
		[copy = *this]( AActor *pActor ) mutable { copy.SetActivator( pActor ); copy.Execute( ); } ))
		return;

	int args[4];
	zx::actorrefs::TakeNetRefs( sent, mask, args );
	client_StartSentScript( activator, netid, 0, zx::actorrefs::ComputeLineFromWire( line ), args, backSide, true, "FuaACSScriptExecuteRefs" );
}

//*****************************************************************************
//
// [MGOOOOOO] features/net-snapshot: what a dead player looks from once their body let go of them.
void ServerCommands::FuaPlayerHead::Execute()
{
	zx::netsnapshot::TakeHead( player, netID );
}

//*****************************************************************************
//
void ServerCommands::FuaPlayerBody::Execute()
{
	zx::actorrefs::TakePlayerBody( player, generation );
}

//*****************************************************************************
//
void ServerCommands::FuaThingEnded::Execute()
{
	const fixed_t at[3] = { x, y, z };
	zx::netsnapshot::TakeEnded( (WORD)netID, type, (WORD)tic, at, still, states );
}

//*****************************************************************************
//
void ServerCommands::ACSSendString::Execute()
{
	// [Kaori-Chani] features/net-snapshot: an activator whose mirror hasn't entered yet is waited
	// for, and this runs again with it.
	if ( zx::netsnapshot::DeferUntilMirror( [copy = *this]( AActor *pActor ) mutable
		{ copy.SetActivator( pActor ); copy.Execute( ); } ))
		return;

	// [AK] Resolve the script netid into a script number
	int scriptNum = NETWORK_ACSScriptFromNetID( netid );

	// [AK] Add the string to the ACS string table.
	int args[4] = { GlobalACSStrings.AddString( string ), 0, 0, 0 };

	P_StartScript( activator, NULL, scriptNum, NULL, args, 4, ACS_ALWAYS );
}

//*****************************************************************************
//
void ServerCommands::Sound::Execute()
{
	client_NoteHeldSound( zx::netclient::ComputeStartSoundKind( channel, CHAN_LOOP ));
	// [Doruk-Aksoy] Not capped at 1 here, so S_StartSound applies the sound's own limit ($fua_allow_amplify).
	// [rc4l] pitch: -1 means the server left it default, so the client computes its own.
	S_Sound( channel, sound, ComputeSoundVolumeFromWire( volume ), NETWORK_AttenuationIntToFloat ( attenuation ), false, pitch, startTime );
}

//*****************************************************************************
//
void ServerCommands::SoundActor::Execute()
{
	client_NoteHeldSound( zx::netclient::ComputeStartSoundKind( channel, CHAN_LOOP ));
	// [Kaori-Chani] features/net-snapshot: no actor here, as a level-3 mirror still to enter, keeps
	// a loop for it.
	if ( actor == NULL )
	{
		zx::netsnapshot::KeepSoundStart( "SoundActor", channel, sound.GetChars( ),
			ComputeSoundVolumeFromWire( volume ), NETWORK_AttenuationIntToFloat( attenuation ),
			pitch );
		return;
	}

	// [Doruk-Aksoy] Not capped at 1 here, so S_StartSound applies the sound's own limit ($fua_allow_amplify).
	// [rc4l] pitch: -1 means the server left it default, so the client computes its own.
	S_Sound( actor, channel | CHAN_TOLD, sound, ComputeSoundVolumeFromWire( volume ), NETWORK_AttenuationIntToFloat ( attenuation ), false, pitch );
}

//*****************************************************************************
//
void ServerCommands::SoundActorIfNotPlaying::Execute()
{
	client_NoteHeldSound( zx::netclient::ComputeStartSoundKind( channel, CHAN_LOOP ));
	// [Kaori-Chani] features/net-snapshot: as SoundActor's, a loop kept for a mirror yet to enter.
	if ( actor == NULL )
	{
		zx::netsnapshot::KeepSoundStart( "SoundActorIfNotPlaying", channel, sound.GetChars( ),
			ComputeSoundVolumeFromWire( volume ), NETWORK_AttenuationIntToFloat( attenuation ),
			pitch );
		return;
	}

	// [BB] Check whether the actor is already playing something.
	// Note: The checking may not include CHAN_LOOP.
	// [Doruk-Aksoy] The slot alone, since a flag left in (CHAN_OVERLAP or any other) never matches a playing sound's channel.
	if ( S_IsActorPlayingSomething (actor, channel & 7, ComputeNoStopSound( channel, S_FindSound ( sound ))))
		return;

	// [Doruk-Aksoy] Not capped at 1 here, so S_StartSound applies the sound's own limit ($fua_allow_amplify).
	// [rc4l] pitch: -1 means the server left it default, so the client computes its own.
	S_Sound( actor, channel | CHAN_TOLD, sound, ComputeSoundVolumeFromWire( volume ), NETWORK_AttenuationIntToFloat ( attenuation ), false, pitch );
}

//*****************************************************************************
//
void ServerCommands::SoundSector::Execute()
{
	client_NoteHeldSound( zx::netclient::ComputeStartSoundKind( channel, CHAN_LOOP ));
	// [Doruk-Aksoy] Not capped at 1 here, so S_StartSound applies the sound's own limit ($fua_allow_amplify).
	// [rc4l] pitch: -1 means the server left it default, so the client computes its own.
	S_Sound( sector, channel, sound, ComputeSoundVolumeFromWire( volume ), NETWORK_AttenuationIntToFloat ( attenuation ), pitch );
}

//*****************************************************************************
//
void ServerCommands::SoundPoint::Execute()
{
	client_NoteHeldSound( zx::netclient::ComputeStartSoundKind( channel, CHAN_LOOP ));
	// Finally, play the sound.
	// [Doruk-Aksoy] Not capped at 1 here, so S_StartSound applies the sound's own limit ($fua_allow_amplify).
	// [rc4l] pitch: -1 means the server left it default, so the client computes its own.
	S_Sound( x, y, z, channel, S_FindSound(sound), ComputeSoundVolumeFromWire( volume ), NETWORK_AttenuationIntToFloat ( attenuation ), false, pitch );
}

//*****************************************************************************
//
void ServerCommands::AnnouncerSound::Execute()
{
	ANNOUNCER_PlayEntry( cl_announcer, sound );
}

//*****************************************************************************
//
void ServerCommands::StopSound::Execute()
{
	client_NoteHeldSound( zx::netclient::kHeldStop );
	// [Kaori-Chani] features/net-snapshot: no actor here stops the loop kept for its mirror.
	if ( actor == NULL )
	{
		zx::netsnapshot::KeepSoundStop( "StopSound", channel );
		return;
	}

	S_StopToldSound( actor, channel );
}

//*****************************************************************************
//
void ServerCommands::StopOriginlessSound::Execute()
{
	client_NoteHeldSound( zx::netclient::kHeldStop );
	S_StopSound( channel );
}

//*****************************************************************************
//
void ServerCommands::StartSectorSequence::Execute()
{
	SN_StartSequence( sector, channel, sequence.GetChars(), modeNum );
}

//*****************************************************************************
//
void ServerCommands::StopSectorSequence::Execute()
{
	// [BB] We don't know which channel is supposed to stop, so just stop floor and ceiling for now.
	SN_StopSequence( sector, CHAN_CEILING );
	SN_StopSequence( sector, CHAN_FLOOR );
}

//*****************************************************************************
//
static void client_CallVote( BYTESTREAM_s *pByteStream )
{
	FString		command;
	FString		parameters;
	FString		reason;
	ULONG		ulVoteCaller;

	// Read in the vote starter.
	ulVoteCaller = pByteStream->ReadByte();

	// Read in the command.
	command = pByteStream->ReadString();

	// Read in the parameters.
	parameters = pByteStream->ReadString();
	
	// Read in the reason.
	reason = pByteStream->ReadString();

	// Begin the vote!
	CALLVOTE_BeginVote( command, parameters, reason, ulVoteCaller );
}

//*****************************************************************************
//
static void client_PlayerVote( BYTESTREAM_s *pByteStream )
{
	ULONG	ulPlayer;
	bool	bYes;

	// Read in the player making the vote.
	ulPlayer = pByteStream->ReadByte();

	// Did the player vote yes?
	bYes = !!pByteStream->ReadByte();

	if ( bYes )
		CALLVOTE_VoteYes( ulPlayer );
	else
		CALLVOTE_VoteNo( ulPlayer );
}

//*****************************************************************************
//
static void client_VoteEnded( BYTESTREAM_s *pByteStream )
{
	bool	bPassed;

	// Did the vote pass?
	bPassed = !!pByteStream->ReadByte();

	CALLVOTE_EndVote( bPassed );
}

//*****************************************************************************
//
static void client_ClearVote( BYTESTREAM_s* pByteStream )
{
	CALLVOTE_ClearVote();
}

//*****************************************************************************
//
void ServerCommands::MapLoad::Execute()
{
	// [BB] We are about to change the map, so if we are playing a demo right now
	// and wanted to skip the current map, we are done with it now.
	CLIENTDEMO_SetSkippingToNextMap ( false );

	// Check to see if we have the map.
	if ( P_CheckIfMapExists( mapName ))
	{
		// [Kaori-Chani] features/net-snapshot: as in the level-authentication handler above.
		zx::netsnapshot::LevelUnloaded( );

		// Start new level.
		G_InitNew( mapName, false );

		// [AK] Set the current position of the map rotation.
		MAPROTATION_SetCurrentPosition( currentPosition );
		MAPROTATION_SetUsed( currentPosition );

		// [AK] Reset all command buffers.
		CLIENT_ResetAllCommandBuffers( );

		// [BB] We'll receive a full update for the new map from the server.
		g_bFullUpdateIncomplete = true;

		// [BB] viewactive is set in G_InitNew
		// For right now, the view is not active.
		//viewactive = false;
	}
	else
		CLIENT_PrintWarning( "client_MapLoad: Unknown map: %s\n", mapName.GetChars() );
}

//*****************************************************************************
//
void ServerCommands::MapNew::Execute()
{
	// [BB] We are about to change the map, so if we are playing a demo right now
	// and wanted to skip the current map, we are done with it now.
	if ( CLIENTDEMO_IsSkippingToNextMap() == true )
	{
		// [BB] All the skipping seems to mess up the information which player is in game.
		// Clearing everything will take care of this.
		CLIENT_ClearAllPlayers();
		CLIENTDEMO_SetSkippingToNextMap ( false );
	}

	// [AK] We're reconnecting so we don't have RCON access anymore.
	g_HasRCONAccess = false;

	// [rc4l] features/net-client: whether we come back playing, read while the player list still says.
	zx::netclient::NoteMapNew( );

	// [AK] Close the server setup menu if we're still in it.
	if ( M_InServerSetupMenu( ))
		M_ClearMenus( );

	// [AK] Reset the map rotation before reconnecting to the server.
	MAPROTATION_Construct( );

	// Clear out our local buffer.
	g_LocalBuffer.Clear();

	// [AK] Reset all command buffers.
	CLIENT_ResetAllCommandBuffers( );

	// [rc4l] Adapted from zandronum@ec468bdf82d3843c98a8bad8940ebfdad350080a: the reconnect is a new connection, so it earns its account with a fresh challenge.
	CLIENT_FuaAuthReset( );

	// Back to the full console.
	gameaction = ga_fullconsole;

	// Also, the view is no longer active.
	viewactive = false;

	Printf( "Connecting to %s\n%s\n", g_AddressServer.ToString(), mapName.GetChars() );

	// Update the connection state, and begin trying to reconnect.
	CLIENT_SetConnectionState( CTS_ATTEMPTINGCONNECTION );
	CLIENT_AttemptConnection( );
}

//*****************************************************************************
//
void ServerCommands::MapExit::Execute()
{
	// [BB] We are about to change the map, so if we are playing a demo right now
	// and wanted to skip the current map, we are done with it now.
	CLIENTDEMO_SetSkippingToNextMap ( false );

	// [AK] Display the next level on the scoreboard.
	SCOREBOARD_SetNextLevel( nextMap );

	if (( gamestate == GS_FULLCONSOLE ) || ( gamestate == GS_INTERMISSION ))
	{
		// [AK] Reset the stopwatch, if on the intermission screen.
		if ( gamestate == GS_INTERMISSION )
			WI_ResetStopWatch( );

		return;
	}

	G_ChangeLevel( nextMap, position, changeFlags );
}

//*****************************************************************************
//
void ServerCommands::MapAuthenticate::Execute()
{
	// Nothing to do in demo mode.
	if ( CLIENTDEMO_IsPlaying( ))
		return;

	g_LocalBuffer.ByteStream.WriteByte( CLC_AUTHENTICATELEVEL );

	// [BB] Send the name of the map we are authenticating, this allows the
	// server to check whether we try to authenticate the correct map.
	g_LocalBuffer.ByteStream.WriteString( mapName );

	// Send a checksum of our verticies, linedefs, sidedefs, and sectors.
	CLIENT_AuthenticateLevel( mapName );
}

//*****************************************************************************
//
void ServerCommands::SetMapTime::Execute()
{
	level.time = time;
}

//*****************************************************************************
//
void ServerCommands::SetMapNumKilledMonsters::Execute()
{
	level.killed_monsters = killedMonsters;
}

//*****************************************************************************
//
void ServerCommands::SetMapNumFoundItems::Execute()
{
	level.found_items = foundItems;
}

//*****************************************************************************
//
void ServerCommands::SetMapNumFoundSecrets::Execute()
{
	level.found_secrets = foundSecrets;
}

//*****************************************************************************
//
void ServerCommands::SetMapNumTotalMonsters::Execute()
{
	level.total_monsters = totalMonsters;
}

//*****************************************************************************
//
void ServerCommands::SetMapNumTotalItems::Execute()
{
	level.total_items = totalItems;
}

//*****************************************************************************
//
void ServerCommands::SetMapNumTotalSecrets::Execute()
{
	level.total_secrets = totalSecrets;
}

//*****************************************************************************
//
void ServerCommands::SetMapMusic::Execute()
{
	S_ChangeMusic( music, order );
}

//*****************************************************************************
//
void ServerCommands::FuaSoundVolume::Execute()
{
	client_NoteHeldSound( zx::netclient::kHeldLevel );
	// [Kaori-Chani] features/net-snapshot: no actor here sets the kept loop's volume instead.
	if ( actor == NULL )
	{
		zx::netsnapshot::KeepSoundVolume( "FuaSoundVolume", channel,
			ComputeSoundVolumeFromWire( volume ));
		return;
	}

	// [Doruk-Aksoy] ACS SoundVolume, run on the server: the sounds this client plays on the actor's channel take the new volume.
	S_ChangeSoundVolume( actor, channel, ComputeSoundVolumeFromWire( volume ));
}

//*****************************************************************************
//
void ServerCommands::FuaSoundPitch::Execute()
{
	client_NoteHeldSound( zx::netclient::kHeldLevel );
	// [Kaori-Chani] features/net-snapshot: no actor here sets the kept loop's pitch, as the
	// server's record holds it.
	if ( actor == NULL )
	{
		zx::netsnapshot::KeepSoundPitch( "FuaSoundPitch", channel, pitch );
		return;
	}

	// [Doruk-Aksoy] A_SoundPitch, run on the server: the sounds this client plays on the actor's channel take the new pitch.
	S_ChangeSoundPitch( actor, channel, ComputeChannelPitchFromWire( pitch ));
}

//*****************************************************************************
//
void ServerCommands::FuaSoundActorAt::Execute()
{
	client_NoteHeldSound( zx::netclient::ComputeStartSoundKind( channel, CHAN_LOOP ));
	// [MGOOOOOO] features/net-snapshot: as SoundActor's, a loop kept for a mirror yet to enter, which plays it from its start as a later joiner does.
	if ( actor == NULL )
	{
		zx::netsnapshot::KeepSoundStart( "FuaSoundActorAt", channel, sound.GetChars( ),
			ComputeSoundVolumeFromWire( volume ), NETWORK_AttenuationIntToFloat( attenuation ), pitch );
		return;
	}
	// [Doruk-Aksoy] As SoundActor and SoundActorIfNotPlaying, but started startTime seconds in.
	if ( ifNotPlaying && S_IsActorPlayingSomething( actor, channel & 7, ComputeNoStopSound( channel, S_FindSound( sound ))))
		return;
	S_Sound( actor, channel | CHAN_TOLD, sound, ComputeSoundVolumeFromWire( volume ), NETWORK_AttenuationIntToFloat( attenuation ), false, pitch, ComputeStartTimeFromWire( startTime ));
}

//*****************************************************************************
//
void ServerCommands::FuaThingBurrow::Execute()
{
	// [MGOOOOOO] features/burrow: the server's burrow for this missile, which the client's copy follows from here.
	zx::burrow::WireRun run;
	run.x = x; run.y = y; run.z = z;
	run.vx = velX; run.vy = velY; run.vz = velZ;
	run.gravity = gravity;
	run.outcome = outcome; run.faces = faces; run.sides = sides;
	run.uEntry = uEntry; run.uIn = uIn; run.uOutStart = uOutStart; run.uOut = uOut; run.uExit = uExit;
	run.tIn = tIn; run.tOutStart = tOutStart; run.tOut = tOut; run.t = t;
	run.flags = flags;
	const zx::netsnapshot::CopyActsScope acts( actor );
	zx::burrow::ApplyFromServer( actor, run );
}

//*****************************************************************************
//
void ServerCommands::FuaThingStick::Execute()
{
	// [MGOOOOOO] features/sticky: the server's stick (or release) for this actor, which the client's copy rides on its own copy of the host.
	zx::sticky::WireStick stick;
	stick.anchor = anchor; stick.stuckTo = stuckTo; stick.flags = flags;
	stick.ref = ref; stick.line = line;
	stick.ox = offsetX; stick.oy = offsetY; stick.oz = offsetZ;
	stick.angle = static_cast<uint32_t>( angle ); stick.tics = tics;
	const zx::netsnapshot::CopyActsScope acts( actor );
	zx::sticky::ApplyFromServer( actor, stick );
}

//*****************************************************************************
//
// [Doruk-Aksoy] features/attach-light: a light the server's DECORATE attached by id, which this actor and its mirror draw.
void ServerCommands::FuaThingUserLight::Execute()
{
	zx::attachlight::UserLight light;
	light.id = FName( id.GetChars( )).GetIndex( );
	light.def = def.Len( ) > 0 ? FName( def.GetChars( )).GetIndex( ) : int( NAME_None );
	light.type = type;
	light.color = static_cast<unsigned>( color );
	light.radius1 = radius1;
	light.radius2 = radius2;
	light.flags = flags;
	zx::attachlight::TakeFromServer( actor, light );
}

//*****************************************************************************
//
void ServerCommands::FuaRemoveThingUserLight::Execute()
{
	zx::attachlight::RemoveFromServer( actor, FName( id.GetChars( )));
}

//*****************************************************************************
//
void ServerCommands::FuaSectorSkybox::Execute()
{
	// [Kaori-Chani] features/net-snapshot: kept by net id, so a viewpoint's mirror that enters
	// later takes its planes.
	zx::netsnapshot::TakeSectorSkybox( sector, ceiling, floor, noCeiling, noFloor );
}

//*****************************************************************************
//
void ServerCommands::FuaThingModelData::Execute()
{
	// [Kaori-Chani] features/net-snapshot: kept by net id for a mirror yet to enter, and taken by a
	// mirror already here as well as by its legacy copy, since at level 3 there is none behind it.
	AActor *pMirror = zx::netsnapshot::KeepModelText( data.GetChars( ));
	zx::changemodel::TakeFromServer( actor, data.GetChars( ));
	if ( pMirror != actor )
		zx::changemodel::TakeFromServer( pMirror, data.GetChars( ));
}

//*****************************************************************************
// [Kaori-Chani] features/net-snapshot's: an entering mirror takes the model text kept for its id.
//
void CLIENT_TakeModelText( AActor *pActor, const char *text )
{
	zx::changemodel::TakeFromServer( pActor, text );
}

//*****************************************************************************
//
void ServerCommands::FuaPlayerItemModelData::Execute()
{
	zx::changemodel::TakeFromServer( player->mo->FindInventory( item ), data.GetChars( ));
}

//*****************************************************************************
//
void ServerCommands::FuaSetPlayerField::Execute()
{
	// [Doruk-Aksoy] features/acs-player-fields: a server script's write to a pawn's field; a field the command never sends is refused.
	if ( zx::playerfields::Apply( actor, field, element, value, text.GetChars() ) == false )
		CLIENT_PrintWarning( "FuaSetPlayerField: field %d element %d not taken\n", field, element );
}

//*****************************************************************************
//
void ServerCommands::FuaSetMusicVolume::Execute()
{
	// [Doruk-Aksoy] ACS SetMusicVolume, run on the server, kept to a factor the music can play at.
	level.SetMusicVolume( ComputeNetMusicVolume( volume ));
}

//*****************************************************************************
//
void ServerCommands::FuaSetShaderEnabled::Execute()
{
	// [Doruk-Aksoy] features/acs-shaders: what a server's script did to a post-process shader, only the level's state changing here.
	zx::acsshaders::ApplyShaderEnabled( shader.GetChars(), own, { enabled, duration, elapsed, serverTic } );
}

//*****************************************************************************
//
void ServerCommands::FuaSetViewFog::Execute()
{
	// [Doruk-Aksoy] features/view-fog: a whole fog a server's script set, everyone's or this client's own, faded here over the tics the server's fade has left.
	zx::viewfog::FogWire wire;
	wire.state = state;
	wire.rgb = (unsigned)rgb;
	wire.start = start;
	wire.end = end;
	wire.toVscale = toVscale;
	wire.fadeLeft = fadeLeft;
	wire.fade = fade;
	wire.shape.vscale = vscale;
	wire.shape.centre = centre;
	wire.shape.tid = tid;
	wire.shape.curve = curve;
	wire.shape.amplitude = amplitude;
	wire.shape.scale = scale;
	wire.shape.speed = speed;
	zx::viewfog::ApplyViewFogWire( own, wire );
}

//*****************************************************************************
//
void ServerCommands::FuaSetShaderUniform::Execute()
{
	const zx::acsshaders::UniformValue value = { kind, { kind == 0 ? double( intValue ) : double( x ), double( y ), double( z ), double( w ) } };
	zx::acsshaders::ApplyShaderUniform( shader.GetChars(), uniform.GetChars(), own, value );
}

//*****************************************************************************
//
void ServerCommands::FuaSetActorMaterial::Execute()
{
	// [Doruk-Aksoy] features/actormaterials: a server's script gave this actor a GLDEFS fua_Material, or took it away.
	zx::actormaterials::ApplyActorMaterial( actor, material.GetChars() );
}

//*****************************************************************************
//
void ServerCommands::FuaSetActorUniform::Execute()
{
	const zx::acsshaders::UniformValue value = { kind, { kind == 0 ? double( intValue ) : double( x ), double( y ), double( z ), double( w ) } };
	zx::actormaterials::ApplyActorUniform( actor, uniform, value );
}

//*****************************************************************************
//
void ServerCommands::SetMapSky::Execute()
{
	// [rc4l] uzdoom@65e8563cf replaced the sky name buffers with resolved FTextureIDs, which is what
	// R_InitSkyMap consumes. The wire still carries the sky BY NAME -- that contract is unchanged --
	// so the client resolves the received name once and stores the id, exactly as G_InitLevelLocals
	// does for a normal map start. This handler has no upstream counterpart.
	level.skytexture1 = TexMan.GetTexture( sky1, FTexture::TEX_Wall, FTextureManager::TEXMAN_Overridable );
	sky1texture = level.skytexture1;

	level.skytexture2 = TexMan.GetTexture( sky2, FTexture::TEX_Wall, FTextureManager::TEXMAN_Overridable );
	sky2texture = level.skytexture2;

	// Set some other sky properties.
	R_InitSkyMap( );
}

//*****************************************************************************
//
void ServerCommands::SetMapSkyScrollSpeed::Execute()
{
	if ( isSky1 )
		level.skyspeed1 = value;
	else
		level.skyspeed2 = value;
}

//*****************************************************************************
//
static void client_GiveInventory( BYTESTREAM_s *pByteStream, bool bUseExtra )
{
	const PClass	*pType;
	ULONG			ulPlayer;
	USHORT			usActorNetworkIndex;
	LONG			lAmount;
	LONG			lMaxAmount = 0; // [RK]
	AInventory		*pInventory;

	// Read in the player ID.
	ulPlayer = pByteStream->ReadByte();

	// Read in the identification of the type of item to give.
	usActorNetworkIndex = pByteStream->ReadShort();

	// Read in the amount of this inventory type the player has.
	lAmount = pByteStream->ReadLong();

	// [RK] Read in the extra info of this item if it's there.
	if ( bUseExtra )
		lMaxAmount = pByteStream->ReadLong();

	// Check to make sure everything is valid. If not, break out.
	if (( PLAYER_IsValidPlayer( ulPlayer ) == false ) || ( players[ulPlayer].mo == NULL ))
		return;

	pType = NETWORK_GetClassFromIdentification( usActorNetworkIndex );
	if ( pType == NULL )
		return;

	// [BB] If pType is not derived from AInventory, the cast below will fail.
	if ( !(pType->IsDescendantOf( RUNTIME_CLASS( AInventory ))) )
		return;

	// [BB] Keep track of whether the player had a weapon.
	const bool playerHadNoWeapon = ( ( players[ulPlayer].ReadyWeapon == NULL ) &&  ( players[ulPlayer].PendingWeapon == WP_NOCHANGE ) );

	// Try to give the player the item.
	pInventory = static_cast<AInventory *>( Spawn( pType, 0, 0, 0, NO_REPLACE ));
	if ( pInventory != NULL )
	{
		if ( lAmount > 0 )
		{
			if ( pType->IsDescendantOf( RUNTIME_CLASS( ABasicArmorPickup )))
			{
				if ( static_cast<ABasicArmorPickup*>( pInventory )->SaveAmount != 0 )
					static_cast<ABasicArmorPickup*>( pInventory )->SaveAmount *= lAmount;
				else
					static_cast<ABasicArmorPickup*>( pInventory )->SaveAmount *= lAmount;
			}
			else if ( pType->IsDescendantOf( RUNTIME_CLASS( ABasicArmorBonus )))
			{
				static_cast<ABasicArmorBonus*>( pInventory )->SaveAmount *= lAmount;
				static_cast<ABasicArmorBonus*>( pInventory )->BonusCount *= lAmount;

				// [RK] If we read in BonusMax, apply it.
				if ( lMaxAmount != 0 )
					static_cast<ABasicArmorBonus*>( pInventory )->BonusMax *= lMaxAmount;
			}
			else if ( pType->IsDescendantOf( RUNTIME_CLASS( AHealth ) ) )
			{
				// [RK] If we read in MaxAmount, apply it.
				if ( lMaxAmount != 0 )
					pInventory->MaxAmount = lMaxAmount;

				if ( pInventory->MaxAmount > 0 )
					pInventory->Amount = MIN( lAmount, (LONG)pInventory->MaxAmount );
				else
					pInventory->Amount = lAmount;
			}
			else
				pInventory->Amount = lAmount;
		}
		if ( pInventory->CallTryPickup( players[ulPlayer].mo ) == false )
		{
			pInventory->Destroy( );
			pInventory = NULL;
		}
	}

	if ( pInventory == NULL )
	{
		// If he still doesn't have the object after trying to give it to him... then YIKES!
		if ( ( pType->IsDescendantOf( RUNTIME_CLASS( ABasicArmorPickup ) ) == false ) 
			 && ( pType->IsDescendantOf( RUNTIME_CLASS( ABasicArmorBonus ) ) == false )
			 && ( pType->IsDescendantOf( RUNTIME_CLASS( AHealth ) ) == false )
			 && ( players[ulPlayer].mo->FindInventory( pType ) == NULL ) )
			CLIENT_PrintWarning( "client_GiveInventory: Failed to give inventory type, %s!\n", NETWORK_GetClassNameFromIdentification( usActorNetworkIndex ));
		return;
	}

	// Don't count this towards the level statistics.
	if ( pInventory->flags & MF_COUNTITEM )
	{
		pInventory->flags &= ~MF_COUNTITEM;
		level.total_items--;
	}

	// Set the new amount of the inventory object.
	pInventory = players[ulPlayer].mo->FindInventory( pType );
	if ( pInventory )
		pInventory->Amount = lAmount;

	// [BC] For some weird reason, the KDIZD new pistol has the amount of 0 when
	// picked up, so we can't actually destroy items when the amount is 0 or less.
	// Doesn't seem to make any sense, but whatever.
/*
	if ( pInventory->Amount <= 0 )
	{
		// We can't actually destroy ammo, since it's vital for weapons.
		if ( pInventory->ItemFlags & IF_KEEPDEPLETED )
			pInventory->Amount = 0;
		// But, we can destroy everything else.
		else
			pInventory->Destroy( );
	}
*/
	// [BB] Prevent the client from trying to switch to a different weapon while morphed.
	// [geNia] unless +NOMORPHLIMITATIONS is used
	if ( players[ulPlayer].morphTics && !( players[ulPlayer].mo && (players[ulPlayer].mo->PlayerFlags & PPF_NOMORPHLIMITATIONS) ) )
		players[ulPlayer].PendingWeapon = WP_NOCHANGE;

	// Since an item displayed on the HUD may have been given, refresh the HUD.
	HUD_ShouldRefreshBeforeRendering( );

	// [BB] If this is not "our" player and this player didn't have a weapon before, we assume
	// that he was just spawned and didn't tell the server yet which weapon he selected. In this
	// case make sure that this pickup doesn't cause him to bring up a weapon and wait for the
	// server to tell us which weapon the player uses.
	if ( playerHadNoWeapon  && ( players[ulPlayer].bIsBot == false )&& ( ulPlayer != (ULONG)consoleplayer ) )
		PLAYER_ClearWeapon ( &players[ulPlayer] );
}

//*****************************************************************************
//
static void client_TakeInventory( BYTESTREAM_s *pByteStream )
{
	const PClass	*pType;
	ULONG			ulPlayer;
	USHORT			actorNetworkIndex;
	LONG			lAmount;
	AInventory		*pInventory;

	// Read in the player ID.
	ulPlayer = pByteStream->ReadByte();

	// Read in the identification of the type of item to take away.
	actorNetworkIndex = pByteStream->ReadShort();

	// Read in the new amount of this inventory type the player has.
	lAmount = pByteStream->ReadLong();

	// Check to make sure everything is valid. If not, break out.
	if (( PLAYER_IsValidPlayer( ulPlayer ) == false ) || ( players[ulPlayer].mo == NULL ))
		return;

	pType = NETWORK_GetClassFromIdentification( actorNetworkIndex );
	if ( pType == NULL )
		return;

	if ( pType->IsDescendantOf( RUNTIME_CLASS( AInventory )) == false )
		return;

	// Try to find this object within the player's personal inventory.
	pInventory = players[ulPlayer].mo->FindInventory( pType );

	// [TP] If we're trying to set the item amount to 0, then destroy the item if the player has it.
	if ( lAmount <= 0 )
	{
		// [Doruk-Aksoy] As the server's TakeInventory runs it out, so HexenArmor's slots empty here too.
		if ( pInventory )
			pInventory->DepleteOrDestroy( );
	}
	else if ( lAmount > 0 )
	{
		// If the player doesn't have this type, give it to him.
		if ( pInventory == NULL )
			pInventory = players[ulPlayer].mo->GiveInventoryType( pType );

		// If he still doesn't have the object after trying to give it to him... then YIKES!
		if ( pInventory == NULL )
		{
			CLIENT_PrintWarning( "client_TakeInventory: Failed to give inventory type, %s!\n", pType->TypeName.GetChars());
			return;
		}

		// Set the new amount of the inventory object.
		pInventory->Amount = lAmount;
	}

	// Since an item displayed on the HUD may have been taken away, refresh the HUD.
	HUD_ShouldRefreshBeforeRendering( );
}

//*****************************************************************************
//
static void client_GivePowerup( BYTESTREAM_s *pByteStream )
{
	const PClass	*pType;
	ULONG			ulPlayer;
	USHORT			usActorNetworkIndex;
	LONG			lAmount;
	LONG			lEffectTics;
	AInventory		*pInventory;

	// Read in the player ID.
	ulPlayer = pByteStream->ReadByte();

	// Read in the identification of the type of item to give.
	usActorNetworkIndex = pByteStream->ReadShort();

	// Read in the amount of this inventory type the player has.
	lAmount = pByteStream->ReadShort();

	// [TP]
	bool isRune = !!pByteStream->ReadByte();

	// Read in the amount of time left on this powerup.
	lEffectTics = ( isRune == false ) ? pByteStream->ReadShort() : 0;

	// Check to make sure everything is valid. If not, break out.
	if (( PLAYER_IsValidPlayer( ulPlayer ) == false ) || ( players[ulPlayer].mo == NULL ))
		return;

	pType = NETWORK_GetClassFromIdentification( usActorNetworkIndex );
	if ( pType == NULL )
		return;

	// If this isn't a powerup, just quit.
	if ( pType->IsDescendantOf( RUNTIME_CLASS( APowerup )) == false )
		return;

	// Try to find this object within the player's personal inventory.
	pInventory = players[ulPlayer].mo->FindInventory( pType );

	// If the player doesn't have this type, give it to him.
	if ( pInventory == NULL )
		pInventory = players[ulPlayer].mo->GiveInventoryType( pType );

	// If he still doesn't have the object after trying to give it to him... then YIKES!
	if ( pInventory == NULL )
	{
		CLIENT_PrintWarning( "client_TakeInventory: Failed to give inventory type, %s!\n", NETWORK_GetClassNameFromIdentification( usActorNetworkIndex ));
		return;
	}

	// Set the new amount of the inventory object.
	pInventory->Amount = lAmount;
	if ( pInventory->Amount <= 0 )
	{
		pInventory->Destroy( );
		pInventory = NULL;
	}

	if ( pInventory )
	{
		static_cast<APowerup *>( pInventory )->EffectTics = lEffectTics;

		// [TP]
		if ( isRune )
			pInventory->Owner->SetExt(&ZxActorExt::Rune, static_cast<APowerup *>( pInventory ));
	}

	// Since an item displayed on the HUD may have been given, refresh the HUD.
	HUD_ShouldRefreshBeforeRendering( );
}

//*****************************************************************************
//
static void client_DoInventoryPickup( BYTESTREAM_s *pByteStream )
{
	ULONG			ulPlayer;
	FString			szClassName;
	FString			pszPickupMessage;
	AInventory		*pInventory;

	static LONG			s_lLastMessageTic = 0;
	static FString		s_szLastMessage;

	// Read in the player ID.
	ulPlayer = pByteStream->ReadByte();

	// Read in the class name of the item.
	szClassName = pByteStream->ReadString();

	// Read in the pickup message.
	pszPickupMessage = pByteStream->ReadString();

	// Check to make sure everything is valid. If not, break out.
	if (( PLAYER_IsValidPlayer( ulPlayer ) == false ) || ( players[ulPlayer].mo == NULL ))
		return;

	// If the player doesn't have this inventory item, break out.
	pInventory = static_cast<AInventory *>( Spawn( PClass::FindClass( szClassName ), 0, 0, 0, NO_REPLACE ));
	if ( pInventory == NULL )
		return;

	// Don't count this towards the level statistics.
	if ( pInventory->flags & MF_COUNTITEM )
	{
		// [BB] The server doesn't tell us about itemcount updates,
		// so try to keep track of this locally.
		players[ulPlayer].itemcount++;

		pInventory->flags &= ~MF_COUNTITEM;
		level.total_items--;
	}

	// Print out the pickup message.
	if (( players[ulPlayer].mo->CheckLocalView( consoleplayer )) &&
		(( s_lLastMessageTic != gametic ) || ( s_szLastMessage.CompareNoCase( pszPickupMessage ) != 0 )))
	{
		s_lLastMessageTic = gametic;
		s_szLastMessage = pszPickupMessage;

		// This code is from PrintPickupMessage().
		if ( pszPickupMessage.IsNotEmpty( ) )
		{
			if ( pszPickupMessage[0] == '$' )
				pszPickupMessage = GStrings( pszPickupMessage.GetChars( ) + 1 );

			Printf( PRINT_LOW, "%s\n", pszPickupMessage.GetChars( ) );
		}

		StatusBar->FlashCrosshair( );
	}

	// Play the inventory pickup sound and blend the screen.
	pInventory->PlayPickupSound( players[ulPlayer].mo );
	if (( pInventory->ItemFlags & IF_NOSCREENFLASH ) == false )
	{
		players[ulPlayer].bonuscount = BONUSADD;
	}

	// Play the announcer pickup entry as well.
	if ( players[ulPlayer].mo->CheckLocalView( consoleplayer ) && cl_announcepickups )
		ANNOUNCER_PlayEntry( cl_announcer, pInventory->PickupAnnouncerEntry( ));

	// Finally, destroy the temporarily spawned inventory item.
	pInventory->Destroy( );
}

//*****************************************************************************
//
static void client_DestroyAllInventory( BYTESTREAM_s *pByteStream )
{
	ULONG			ulPlayer;

	// Read in the player ID.
	ulPlayer = pByteStream->ReadByte();

	// Check to make sure everything is valid. If not, break out.
	if (( PLAYER_IsValidPlayer( ulPlayer ) == false ) || ( players[ulPlayer].mo == NULL ))
		return;

	// Finally, destroy the player's inventory.
	// [BB] Be careful here, we may not use mo->DestroyAllInventory( ), otherwise
	// AHexenArmor messes up.
	players[ulPlayer].mo->ClearInventory();
}

//*****************************************************************************
//
static void client_SetInventoryIcon( BYTESTREAM_s *pByteStream )
{
	const ULONG ulPlayer = pByteStream->ReadByte();
	const USHORT usActorNetworkIndex = pByteStream->ReadShort();
	const FString iconTexName = pByteStream->ReadString();

	// Check to make sure everything is valid. If not, break out.
	if (( PLAYER_IsValidPlayer( ulPlayer ) == false ) || ( players[ulPlayer].mo == NULL ))
		return;

	const PClass *pType = NETWORK_GetClassFromIdentification( usActorNetworkIndex );
	if ( pType == NULL )
		return;

	AInventory *pInventory = players[ulPlayer].mo->FindInventory( pType );

	if ( pInventory )
		pInventory->Icon = TexMan.GetTexture( iconTexName, 0 );
}

//*****************************************************************************
//
static void client_DoDoor( BYTESTREAM_s *pByteStream )
{
	LONG			lSectorID;
	sector_t		*pSector;
	BYTE			type;
	LONG			lSpeed;
	LONG			lDirection;
	LONG			lLightTag;
	LONG			lDoorID;
	DDoor			*pDoor;

	// Read in the sector ID.
	lSectorID = pByteStream->ReadLong();

	// Read in the door type.
	type = pByteStream->ReadByte();

	// Read in the speed.
	lSpeed = pByteStream->ReadLong();

	// Read in the direction.
	lDirection = pByteStream->ReadByte();

	// Read in the delay.
	lLightTag = pByteStream->ReadShort();

	// Read in the door ID.
	lDoorID = pByteStream->ReadShort();

	// [Kaori-Chani] features/net-snapshot: a record makes the door; this command builds it
	// with delay 0, so it cannot carry the wait.
	if ( zx::netsnapshot::MoverLegacyStandsAside( SNAPMV_DOOR ))
		return;

	// Make sure the sector ID is valid.
	if (( lSectorID >= 0 ) && ( lSectorID < numsectors ))
		pSector = &sectors[lSectorID];
	else
		return;
	zx::netclient::NoteMapWrite( );   // [Doruk-Aksoy] voids the tic's end scan of the map

	// Since we still want to receive direction as a byte, but -1 can't be represented in byte
	// form, adjust the value into something that can be represented.
	lDirection = CLIENT_AdjustDoorDirection( lDirection );
	if ( lDirection == INT_MAX )
		return;

	// If door already has a thinker, we can't spawn a new door on it.
	if ( pSector->ceilingdata )
	{
		CLIENT_PrintWarning( "client_DoDoor: WARNING! Door's sector already has a ceiling mover attached to it!\n" );
		return;
	}

	// [MGOOOOOO] Without its opening sound when it only waits, as the timed doors a map reset builds again do.
	const bool bSilent = ( g_ConnectionState != CTS_ACTIVE ) || ( lDirection == 0 ) || ( lDirection == 2 );

	// Create the new door.
	if ( (pDoor = new DDoor( pSector, (DDoor::EVlDoor)type, lSpeed, 0, lLightTag, bSilent )) )
	{
		pDoor->SetID( lDoorID );
		// [Kaori-Chani] features/net-snapshot: legacy-made, so a mover gate-on drops it.
		zx::netsnapshot::MoverMadeByLegacy( pDoor );
		pDoor->SetDirection( lDirection );
	}
}

//*****************************************************************************
//
static void client_DestroyDoor( BYTESTREAM_s *pByteStream )
{
	DDoor	*pDoor;
	LONG	lDoorID;

	// Read in the door ID.
	lDoorID = pByteStream->ReadShort();

	// [Kaori-Chani] features/net-snapshot: a GONE record ends the door.
	if ( zx::netsnapshot::MoverLegacyStandsAside( SNAPMV_DOOR ))
		return;

	pDoor = P_GetDoorByID( lDoorID );
	if ( pDoor == NULL )
	{
		CLIENT_PrintWarning( "client_DestroyDoor: Couldn't find door with ID: %ld!\n", lDoorID );
		return;
	}

	pDoor->Destroy( );
}

//*****************************************************************************
//
static void client_ChangeDoorDirection( BYTESTREAM_s *pByteStream )
{
	DDoor	*pDoor;
	LONG	lDoorID;
	LONG	lDirection;

	// Read in the door ID.
	lDoorID = pByteStream->ReadShort();

	// Read in the new direction the door should move in.
	lDirection = pByteStream->ReadByte();

	// [Kaori-Chani] features/net-snapshot: the direction rides the door's record; the sound
	// arrives as SVC2_DOORSOUND, which OnDoorSound plays only while these are suppressed.
	if ( zx::netsnapshot::MoverLegacyStandsAside( SNAPMV_DOOR ))
		return;

	// Since we still want to receive direction as a byte, but -1 can't be represented in byte
	// form, adjust the value into something that can be represented.
	lDirection = CLIENT_AdjustDoorDirection( lDirection );
	if ( lDirection == INT_MAX )
		return;

	pDoor = P_GetDoorByID( lDoorID );
	if ( pDoor == NULL )
	{
		CLIENT_PrintWarning( "client_ChangeDoorDirection: Couldn't find door with ID: %ld!\n", lDoorID );
		return;
	}

	pDoor->SetDirection( lDirection );

	// Don't play a sound if the door is now motionless!
	if ( lDirection != 0 )
		pDoor->DoorSound( lDirection == 1 );
}

//*****************************************************************************
//
static void client_DoFloor( BYTESTREAM_s *pByteStream )
{
	LONG			lType;
	LONG			lDirection;
	LONG			FloorDestDist;
	LONG			lSpeed;
	LONG			lSectorID;
	LONG			Crush;
	bool			Hexencrush;
	LONG			lFloorID;
	sector_t		*pSector;
	DFloor			*pFloor;

	// Read in the type of floor.
	lType = pByteStream->ReadByte();

	// Read in the sector ID.
	lSectorID = pByteStream->ReadLong();

	// Read in the direction of the floor.
	lDirection = pByteStream->ReadByte();

	// Read in the speed of the floor.
	lSpeed = pByteStream->ReadLong();

	// Read in the floor's destination height.
	FloorDestDist = pByteStream->ReadLong();

	// Read in the floor's crush.
	Crush = static_cast<SBYTE>( pByteStream->ReadByte() );

	// Read in the floor's crush type.
	Hexencrush = !!pByteStream->ReadByte();

	// Read in the floor's network ID.
	lFloorID = pByteStream->ReadShort();

	// [Kaori-Chani] features/net-snapshot: a record makes the floor, and carries the
	// m_OrgDist a stair needs, which this command has no field for.
	if ( zx::netsnapshot::MoverLegacyStandsAside( SNAPMV_FLOOR ))
		return;

	// Since we still want to receive direction as a byte, but -1 can't be represented in byte
	// form, adjust the value into something that can be represented.
	lDirection = CLIENT_AdjustFloorDirection( lDirection );
	if ( lDirection == INT_MAX )
		return;

	// Invalid sector.
	if (( lSectorID >= numsectors ) || ( lSectorID < 0 ))
		return;

	pSector = &sectors[lSectorID];
	zx::netclient::NoteMapWrite( );   // [Doruk-Aksoy] voids the tic's end scan of the map

	// If the sector already has activity, don't override it.
	if ( pSector->floordata )
		return;

	pFloor = new DFloor( pSector );
	// [Kaori-Chani] features/net-snapshot: legacy-made, so a mover gate-on drops it.
	zx::netsnapshot::MoverMadeByLegacy( pFloor );
	pFloor->SetType( (DFloor::EFloor)lType );
	pFloor->SetCrush( Crush );
	pFloor->SetHexencrush( Hexencrush );
	pFloor->SetDirection( lDirection );
	pFloor->SetFloorDestDist( FloorDestDist );
	pFloor->SetSpeed( lSpeed );
	pFloor->SetID( lFloorID );
	pFloor->StopInterpolationIfInstant( );   // [MGOOOOOO] as where the server made it, or its jump is drawn sliding
}

//*****************************************************************************
//
static void client_DestroyFloor( BYTESTREAM_s *pByteStream )
{
	DFloor		*pFloor;
	LONG		lFloorID;

	// Read in the floor ID.
	lFloorID = pByteStream->ReadShort();

	// [Kaori-Chani] features/net-snapshot: a GONE record ends the floor; the server sends
	// StopSectorSequence beside this command, so the sound below is covered.
	if ( zx::netsnapshot::MoverLegacyStandsAside( SNAPMV_FLOOR ))
		return;

	pFloor = P_GetFloorByID( lFloorID );
	if ( pFloor == NULL )
	{
		CLIENT_PrintWarning( "client_ChangeFloorType: Couldn't find floor with ID: %ld!\n", lFloorID );
		return;
	}

	SN_StopSequence( pFloor->GetSector( ), CHAN_FLOOR );
	pFloor->Destroy( );
}

//*****************************************************************************
//
static void client_ChangeFloorDirection( BYTESTREAM_s *pByteStream )
{
	DFloor		*pFloor;
	LONG		lFloorID;
	LONG		lDirection;

	// Read in the floor ID.
	lFloorID = pByteStream->ReadShort();

	// Read in the new floor direction.
	lDirection = pByteStream->ReadByte();

	// [Kaori-Chani] features/net-snapshot: the direction rides the floor's record.
	if ( zx::netsnapshot::MoverLegacyStandsAside( SNAPMV_FLOOR ))
		return;

	// Since we still want to receive direction as a byte, but -1 can't be represented in byte
	// form, adjust the value into something that can be represented.
	lDirection = CLIENT_AdjustFloorDirection( lDirection );
	if ( lDirection == INT_MAX )
		return;

	pFloor = P_GetFloorByID( lFloorID );
	if ( pFloor == NULL )
	{
		CLIENT_PrintWarning( "client_ChangeFloorType: Couldn't find floor with ID: %ld!\n", lFloorID );
		return;
	}

	pFloor->SetDirection( lDirection );
}

//*****************************************************************************
//
static void client_ChangeFloorType( BYTESTREAM_s *pByteStream )
{
	DFloor		*pFloor;
	LONG		lFloorID;
	LONG		lType;

	// Read in the floor ID.
	lFloorID = pByteStream->ReadShort();

	// Read in the new type of floor this is.
	lType = pByteStream->ReadByte();

	// [Kaori-Chani] features/net-snapshot: the type rides the floor's record.
	if ( zx::netsnapshot::MoverLegacyStandsAside( SNAPMV_FLOOR ))
		return;

	pFloor = P_GetFloorByID( lFloorID );
	if ( pFloor == NULL )
	{
		CLIENT_PrintWarning( "client_ChangeFloorType: Couldn't find ceiling with ID: %ld!\n", lFloorID );
		return;
	}

	pFloor->SetType( (DFloor::EFloor)lType );
}

//*****************************************************************************
//
static void client_ChangeFloorDestDist( BYTESTREAM_s *pByteStream )
{
	DFloor		*pFloor;
	LONG		lFloorID;
	fixed_t		DestDist;

	// Read in the floor ID.
	lFloorID = pByteStream->ReadShort();

	// Read in the new floor destination distance.
	DestDist = pByteStream->ReadLong();

	// [Kaori-Chani] features/net-snapshot: the destination rides the floor's record.
	if ( zx::netsnapshot::MoverLegacyStandsAside( SNAPMV_FLOOR ))
		return;

	pFloor = P_GetFloorByID( lFloorID );
	if ( pFloor == NULL )
	{
		CLIENT_PrintWarning( "client_ChangeFloorType: Couldn't find floor with ID: %ld!\n", lFloorID );
		return;
	}

	pFloor->SetFloorDestDist( DestDist );
}

//*****************************************************************************
//
static void client_StartFloorSound( BYTESTREAM_s *pByteStream )
{
	DFloor		*pFloor;
	LONG		lFloorID;

	// Read in the floor ID.
	lFloorID = pByteStream->ReadShort();

	pFloor = P_GetFloorByID( lFloorID );
	if ( pFloor == NULL )
	{
		CLIENT_PrintWarning( "client_StartFloorSound: Couldn't find floor with ID: %ld!\n", lFloorID );
		return;
	}

	// Finally, start playing the floor's sound sequence.
	pFloor->StartFloorSound( );
}

//*****************************************************************************
//
static void client_BuildStair( BYTESTREAM_s *pByteStream )
{
	// Read in the type of floor.
	int Type = pByteStream->ReadByte();

	// Read in the sector ID.
	int SectorID = pByteStream->ReadLong();

	// Read in the direction of the floor.
	int Direction = static_cast<SBYTE>( pByteStream->ReadByte() );

	// Read in the speed of the floor.
	fixed_t Speed = pByteStream->ReadLong();

	// Read in the floor's destination height.
	fixed_t FloorDestDist = pByteStream->ReadLong();

	// Read in the floor's crush.
	int Crush = static_cast<SBYTE>( pByteStream->ReadByte() );

	// Read in the floor's crush type.
	bool Hexencrush = !!pByteStream->ReadByte();

	// Read in the floor's reset count.
	int ResetCount = pByteStream->ReadLong();

	// Read in the floor's delay time.
	int Delay = pByteStream->ReadLong();

	// Read in the floor's pause time.
	int PauseTime = pByteStream->ReadLong();

	// Read in the floor's step time.
	int StepTime = pByteStream->ReadLong();

	// Read in the floor's per step time.
	int PerStepTime = pByteStream->ReadLong();

	// Read in the floor's network ID.
	int FloorID = pByteStream->ReadShort();

	// [Kaori-Chani] features/net-snapshot: a record makes the stair as well, under
	// SNAPMVF_STAIR, the shape that carries m_OrgDist.
	if ( zx::netsnapshot::MoverLegacyStandsAside( SNAPMV_FLOOR ))
		return;

	// Invalid sector.
	if (( SectorID >= numsectors ) || ( SectorID < 0 ))
		return;

	sector_t *sector = &sectors[SectorID];
	zx::netclient::NoteMapWrite( );   // [Doruk-Aksoy] voids the tic's end scan of the map

	// If the sector already has activity, don't override it.
	if ( sector->floordata )
		return;

	DFloor *floor = new DFloor( sector );
	// [Kaori-Chani] features/net-snapshot: legacy-made, so a mover gate-on drops it.
	zx::netsnapshot::MoverMadeByLegacy( floor );
	floor->SetType( (DFloor::EFloor)Type );
	floor->SetCrush( Crush );
	floor->SetHexencrush( Hexencrush );
	floor->SetDirection( Direction );
	floor->SetFloorDestDist( FloorDestDist );
	floor->SetSpeed( Speed );
	floor->SetResetCount( ResetCount );
	floor->SetDelay( Delay );
	floor->SetPauseTime( PauseTime );
	floor->SetStepTime( StepTime );
	floor->SetPerStepTime( PerStepTime );
	floor->SetID( FloorID );
}

//*****************************************************************************
//
static void client_DoCeiling( BYTESTREAM_s *pByteStream )
{
	LONG			lType;
	fixed_t			BottomHeight;
	fixed_t			TopHeight;
	LONG			lSpeed;
	LONG			lCrush;
	bool			Hexencrush;
	LONG			lSilent;
	LONG			lDirection;
	LONG			lSectorID;
	LONG			lCeilingID;
	sector_t		*pSector;
	DCeiling		*pCeiling;

	// Read in the type of ceiling this is.
	lType = pByteStream->ReadByte();

	// Read in the sector this ceiling is attached to.
	lSectorID = pByteStream->ReadLong();

	// Read in the direction this ceiling is moving in.
	lDirection = pByteStream->ReadByte();

	// Read in the lowest distance the ceiling can travel before it stops.
	BottomHeight = pByteStream->ReadLong();

	// Read in the highest distance the ceiling can travel before it stops.
	TopHeight = pByteStream->ReadLong();

	// Read in the speed of the ceiling.
	lSpeed = pByteStream->ReadLong();

	// Does this ceiling damage those who get squashed by it?
	lCrush = static_cast<SBYTE>( pByteStream->ReadByte() );

	// Is this ceiling crush Hexen style?
	Hexencrush = !!pByteStream->ReadByte();

	// Does this ceiling make noise?
	lSilent = pByteStream->ReadShort();

	// Read in the network ID of the ceiling.
	lCeilingID = pByteStream->ReadShort();

	// [Kaori-Chani] features/net-snapshot: a record makes the ceiling, and carries the
	// crush fields this command cannot.
	if ( zx::netsnapshot::MoverLegacyStandsAside( SNAPMV_CEILING ))
		return;

	// Since we still want to receive direction as a byte, but -1 can't be represented in byte
	// form, adjust the value into something that can be represented.
	lDirection = CLIENT_AdjustCeilingDirection( lDirection );
	if ( lDirection == INT_MAX )
		return;

	// Invalid sector.
	if (( lSectorID >= numsectors ) || ( lSectorID < 0 ))
		return;

	pSector = &sectors[lSectorID];
	zx::netclient::NoteMapWrite( );   // [Doruk-Aksoy] voids the tic's end scan of the map

	pCeiling = new DCeiling( pSector, lSpeed, 0, lSilent );
	// [Kaori-Chani] features/net-snapshot: legacy-made, so a mover gate-on drops it.
	zx::netsnapshot::MoverMadeByLegacy( pCeiling );
	pCeiling->SetBottomHeight( BottomHeight );
	pCeiling->SetTopHeight( TopHeight );
	pCeiling->SetCrush( lCrush );
	pCeiling->SetHexencrush( Hexencrush );
	pCeiling->SetDirection( lDirection );
	pCeiling->SetID( lCeilingID );
	pCeiling->StopInterpolationIfInstant( );   // [MGOOOOOO] as the floor's
}

//*****************************************************************************
//
static void client_DestroyCeiling( BYTESTREAM_s *pByteStream )
{
	DCeiling	*pCeiling;
	LONG		lCeilingID;

	// Read in the ceiling ID.
	lCeilingID = pByteStream->ReadShort();

	// [Kaori-Chani] features/net-snapshot: a GONE record ends the ceiling; the server sends
	// StopSectorSequence beside this command, so the sound below is covered.
	if ( zx::netsnapshot::MoverLegacyStandsAside( SNAPMV_CEILING ))
		return;

	pCeiling = P_GetCeilingByID( lCeilingID );
	if ( pCeiling == NULL )
	{
		CLIENT_PrintWarning( "client_DestroyCeiling: Couldn't find ceiling with ID: %ld!\n", lCeilingID );
		return;
	}

	SN_StopSequence( pCeiling->GetSector( ), CHAN_CEILING );
	pCeiling->Destroy( );
}

//*****************************************************************************
//
static void client_ChangeCeilingDirection( BYTESTREAM_s *pByteStream )
{
	DCeiling	*pCeiling;
	LONG		lCeilingID;
	LONG		lDirection;

	// Read in the ceiling ID.
	lCeilingID = pByteStream->ReadShort();

	// Read in the new ceiling direction.
	lDirection = pByteStream->ReadByte();

	// [Kaori-Chani] features/net-snapshot: the direction rides the record, and a crusher a
	// record has reached turns on its own under MoverClientDerivesReversal.
	if ( zx::netsnapshot::MoverLegacyStandsAside( SNAPMV_CEILING ))
		return;

	// Since we still want to receive direction as a byte, but -1 can't be represented in byte
	// form, adjust the value into something that can be represented.
	lDirection = CLIENT_AdjustCeilingDirection( lDirection );
	if ( lDirection == INT_MAX )
		return;

	pCeiling = P_GetCeilingByID( lCeilingID );
	if ( pCeiling == NULL )
	{
		CLIENT_PrintWarning( "client_ChangeCeilingDirection: Couldn't find ceiling with ID: %ld!\n", lCeilingID );
		return;
	}

	// Finally, set the new ceiling direction.
	pCeiling->SetDirection( lDirection );
}

//*****************************************************************************
//
static void client_ChangeCeilingSpeed( BYTESTREAM_s *pByteStream )
{
	DCeiling	*pCeiling;
	LONG		lCeilingID;
	LONG		lSpeed;

	// Read in the ceiling ID.
	lCeilingID = pByteStream->ReadShort();

	// Read in the new ceiling speed.
	lSpeed = pByteStream->ReadLong();

	// [Kaori-Chani] features/net-snapshot: the speed rides the record, the crush slowdown
	// with it, which this command was the only carrier of.
	if ( zx::netsnapshot::MoverLegacyStandsAside( SNAPMV_CEILING ))
		return;

	pCeiling = P_GetCeilingByID( lCeilingID );
	if ( pCeiling == NULL )
	{
		CLIENT_PrintWarning( "client_ChangeCeilingSpeed: Couldn't find ceiling with ID: %ld!\n", lCeilingID );
		return;
	}

	pCeiling->SetSpeed( lSpeed );
}

//*****************************************************************************
//
static void client_PlayCeilingSound( BYTESTREAM_s *pByteStream )
{
	DCeiling	*pCeiling;
	LONG		lCeilingID;

	// Read in the ceiling ID.
	lCeilingID = pByteStream->ReadShort();

	pCeiling = P_GetCeilingByID( lCeilingID );
	if ( pCeiling == NULL )
	{
		CLIENT_PrintWarning( "client_PlayCeilingSound: Couldn't find ceiling with ID: %ld!\n", lCeilingID );
		return;
	}

	pCeiling->PlayCeilingSound( );
}

//*****************************************************************************
//
static void client_DoPlat( BYTESTREAM_s *pByteStream )
{
	LONG			lType;
	LONG			lStatus;
	fixed_t			High;
	fixed_t			Low;
	LONG			lSpeed;
	LONG			lSectorID;
	LONG			lPlatID;
	sector_t		*pSector;
	DPlat			*pPlat;

	// Read in the type of plat.
	lType = pByteStream->ReadByte();

	// Read in the sector ID.
	lSectorID = pByteStream->ReadLong();

	// Read in the plat status (moving up, down, etc.).
	lStatus = pByteStream->ReadByte();

	// Read in the high range of the plat.
	High = pByteStream->ReadLong();

	// Read in the low range of the plat.
	Low = pByteStream->ReadLong();

	// Read in the speed.
	lSpeed = pByteStream->ReadLong();

	// Read in the plat ID.
	lPlatID = pByteStream->ReadShort();

	// [Kaori-Chani] features/net-snapshot: a record makes the plat, and carries the count and
	// the wait this command sets to zero.
	if ( zx::netsnapshot::MoverLegacyStandsAside( SNAPMV_PLAT ))
		return;

	// Invalid sector.
	if (( lSectorID >= numsectors ) || ( lSectorID < 0 ))
		return;

	pSector = &sectors[lSectorID];
	zx::netclient::NoteMapWrite( );   // [Doruk-Aksoy] voids the tic's end scan of the map

	// Create the plat, and set all its attributes that were read in.
	pPlat = new DPlat( pSector );
	// [Kaori-Chani] features/net-snapshot: legacy-made, so a mover gate-on drops it.
	zx::netsnapshot::MoverMadeByLegacy( pPlat );
	pPlat->SetType( (DPlat::EPlatType)lType );
	pPlat->SetStatus( lStatus );
	pPlat->SetHigh( High );
	pPlat->SetLow( Low );
	pPlat->SetSpeed( lSpeed );
	pPlat->SetID( lPlatID );

	// Now, set other properties that don't really matter.
	pPlat->SetCrush( -1 );
	pPlat->SetTag( 0 );

	// Just set the delay to 0. The server will tell us when it should move again.
	pPlat->SetDelay( 0 );
}

//*****************************************************************************
//
static void client_DestroyPlat( BYTESTREAM_s *pByteStream )
{
	DPlat	*pPlat;
	LONG	lPlatID;

	// Read in the plat ID.
	lPlatID = pByteStream->ReadShort();

	// [Kaori-Chani] features/net-snapshot: a GONE record ends the plat.
	if ( zx::netsnapshot::MoverLegacyStandsAside( SNAPMV_PLAT ))
		return;

	pPlat = P_GetPlatByID( lPlatID );
	if ( pPlat == NULL )
	{
		CLIENT_PrintWarning( "client_DestroyPlat: Couldn't find plat with ID: %ld!\n", lPlatID );
		return;
	}

	pPlat->Destroy( );
}

//*****************************************************************************
//
static void client_ChangePlatStatus( BYTESTREAM_s *pByteStream )
{
	DPlat	*pPlat;
	LONG	lPlatID;
	LONG	lStatus;

	// Read in the plat ID.
	lPlatID = pByteStream->ReadShort();

	// Read in the direction (aka status).
	lStatus = pByteStream->ReadByte();

	// [Kaori-Chani] features/net-snapshot: the status rides the record, and a plat a record has
	// reached counts its own wait down under MoverClientSkipsWait.
	if ( zx::netsnapshot::MoverLegacyStandsAside( SNAPMV_PLAT ))
		return;

	pPlat = P_GetPlatByID( lPlatID );
	if ( pPlat == NULL )
	{
		CLIENT_PrintWarning( "client_ChangePlatStatus: Couldn't find plat with ID: %ld!\n", lPlatID );
		return;
	}

	pPlat->SetStatus( lStatus );
}

//*****************************************************************************
//
static void client_PlayPlatSound( BYTESTREAM_s *pByteStream )
{
	DPlat	*pPlat;
	LONG	lPlatID;
	LONG	lSoundType;

	// Read in the plat ID.
	lPlatID = pByteStream->ReadShort();

	// Read in the type of sound to be played.
	lSoundType = pByteStream->ReadByte();

	pPlat = P_GetPlatByID( lPlatID );
	if ( pPlat == NULL )
	{
		CLIENT_PrintWarning( "client_PlayPlatSound: Couldn't find plat with ID: %ld!\n", lPlatID );
		return;
	}

	switch ( lSoundType )
	{
	case 0:

		SN_StopSequence( pPlat->GetSector( ), CHAN_FLOOR );
		break;
	case 1:

		pPlat->PlayPlatSound( "Platform" );
		break;
	case 2:

		SN_StartSequence( pPlat->GetSector( ), CHAN_FLOOR, "Silence", 0 );
		break;
	case 3:

		pPlat->PlayPlatSound( "Floor" );
		break;
	}
}

//*****************************************************************************
//
static void client_DoElevator( BYTESTREAM_s *pByteStream )
{
	LONG			lType;
	LONG			lSectorID;
	LONG			lSpeed;
	LONG			lDirection;
	LONG			lFloorDestDist;
	LONG			lCeilingDestDist;
	LONG			lElevatorID;
	sector_t		*pSector;
	DElevator		*pElevator;

	// Read in the type of elevator.
	lType = pByteStream->ReadByte();

	// Read in the sector ID.
	lSectorID = pByteStream->ReadLong();

	// Read in the speed.
	lSpeed = pByteStream->ReadLong();

	// Read in the direction.
	lDirection = pByteStream->ReadByte();

	// Read in the floor's destination distance.
	lFloorDestDist = pByteStream->ReadLong();

	// Read in the ceiling's destination distance.
	lCeilingDestDist = pByteStream->ReadLong();

	// Read in the elevator ID.
	lElevatorID = pByteStream->ReadShort();

	// Invalid sector.
	if (( lSectorID >= numsectors ) || ( lSectorID < 0 ))
		return;

	// Since we still want to receive direction as a byte, but -1 can't be represented in byte
	// form, adjust the value into something that can be represented.
	lDirection = CLIENT_AdjustElevatorDirection( lDirection );
	if ( lDirection == INT_MAX )
		return;

	// [Kaori-Chani] features/net-snapshot: a record makes the elevator and carries every
	// attribute this command sets.
	if ( zx::netsnapshot::MoverLegacyStandsAside( SNAPMV_ELEVATOR ))
		return;

	pSector = &sectors[lSectorID];
	zx::netclient::NoteMapWrite( );   // [Doruk-Aksoy] voids the tic's end scan of the map

	// Create the elevator, and set all its attributes that were read in.
	pElevator = new DElevator( pSector );
	// [Kaori-Chani] features/net-snapshot: legacy-made, so a mover gate-on drops it.
	zx::netsnapshot::MoverMadeByLegacy( pElevator );
	pElevator->SetType( (DElevator::EElevator)lType );
	pElevator->SetSpeed( lSpeed );
	pElevator->SetDirection( lDirection );
	pElevator->SetFloorDestDist( lFloorDestDist );
	pElevator->SetCeilingDestDist( lCeilingDestDist );
	pElevator->SetID( lElevatorID );
}

//*****************************************************************************
//
static void client_DestroyElevator( BYTESTREAM_s *pByteStream )
{
	LONG		lElevatorID;
	DElevator	*pElevator;

	// Read in the elevator ID.
	lElevatorID = pByteStream->ReadShort();

	// [Kaori-Chani] features/net-snapshot: a GONE record ends the elevator.
	if ( zx::netsnapshot::MoverLegacyStandsAside( SNAPMV_ELEVATOR ))
		return;

	pElevator = P_GetElevatorByID( lElevatorID );
	if ( pElevator == NULL )
	{
		CLIENT_PrintWarning( "client_DestroyElevator: Couldn't find elevator with ID: %ld!\n", lElevatorID );
		return;
	}

	/* [BB] I think ZDoom does all this is Destroy now.
	pElevator->GetSector( )->floordata = NULL;
	pElevator->GetSector( )->ceilingdata = NULL;
	stopinterpolation( INTERP_SectorFloor, pElevator->GetSector( ));
	stopinterpolation( INTERP_SectorCeiling, pElevator->GetSector( ));
	*/

	// Finally, destroy the elevator.
	pElevator->Destroy( );
}

//*****************************************************************************
//
static void client_StartElevatorSound( BYTESTREAM_s *pByteStream )
{
	LONG		lElevatorID;
	DElevator	*pElevator;

	// Read in the elevator ID.
	lElevatorID = pByteStream->ReadShort();

	pElevator = P_GetElevatorByID( lElevatorID );
	if ( pElevator == NULL )
	{
		CLIENT_PrintWarning( "client_StartElevatorSound: Couldn't find elevator with ID: %ld!\n", lElevatorID );
		return;
	}

	// Finally, start the elevator sound.
	pElevator->StartFloorSound( );
}

//*****************************************************************************
//
static void client_DoPillar( BYTESTREAM_s *pByteStream )
{
	LONG			lType;
	LONG			lSectorID;
	LONG			lFloorSpeed;
	LONG			lCeilingSpeed;
	LONG			lFloorTarget;
	LONG			lCeilingTarget;
	LONG			Crush;
	bool			Hexencrush;
	LONG			lPillarID;
	sector_t		*pSector;
	DPillar			*pPillar;

	// Read in the type of pillar.
	lType = pByteStream->ReadByte();

	// Read in the sector ID.
	lSectorID = pByteStream->ReadLong();

	// Read in the speeds.
	lFloorSpeed = pByteStream->ReadLong();
	lCeilingSpeed = pByteStream->ReadLong();

	// Read in the targets.
	lFloorTarget = pByteStream->ReadLong();
	lCeilingTarget = pByteStream->ReadLong();

	// Read in the crush info.
	Crush = static_cast<SBYTE>( pByteStream->ReadByte() );
	Hexencrush = !!pByteStream->ReadByte();

	// Read in the pillar ID.
	lPillarID = pByteStream->ReadShort();

	// Invalid sector.
	if (( lSectorID >= numsectors ) || ( lSectorID < 0 ))
		return;

	// [Kaori-Chani] features/net-snapshot: a record makes the pillar, and the sound this
	// handler would start arrives keyed on the sector instead.
	if ( zx::netsnapshot::MoverLegacyStandsAside( SNAPMV_PILLAR ))
		return;

	pSector = &sectors[lSectorID];
	zx::netclient::NoteMapWrite( );   // [Doruk-Aksoy] voids the tic's end scan of the map

	// Create the pillar, and set all its attributes that were read in.
	pPillar = new DPillar( pSector );
	// [Kaori-Chani] features/net-snapshot: legacy-made, so a mover gate-on drops it.
	zx::netsnapshot::MoverMadeByLegacy( pPillar );
	pPillar->SetType( (DPillar::EPillar)lType );
	pPillar->SetFloorSpeed( lFloorSpeed );
	pPillar->SetCeilingSpeed( lCeilingSpeed );
	pPillar->SetFloorTarget( lFloorTarget );
	pPillar->SetCeilingTarget( lCeilingTarget );
	pPillar->SetCrush( Crush );
	pPillar->SetHexencrush( Hexencrush );
	pPillar->SetID( lPillarID );

	// Begin playing the sound sequence for the pillar.
	if ( pSector->seqType >= 0 )
		SN_StartSequence( pSector, CHAN_FLOOR, pSector->seqType, SEQ_PLATFORM, 0 );
	else
		SN_StartSequence( pSector, CHAN_FLOOR, "Floor", 0 );
}

//*****************************************************************************
//
static void client_DestroyPillar( BYTESTREAM_s *pByteStream )
{
	LONG		lPillarID;
	DPillar		*pPillar;

	// Read in the elevator ID.
	lPillarID = pByteStream->ReadShort();

	// [Kaori-Chani] features/net-snapshot: a GONE record ends the pillar.
	if ( zx::netsnapshot::MoverLegacyStandsAside( SNAPMV_PILLAR ))
		return;

	pPillar = P_GetPillarByID( lPillarID );
	if ( pPillar == NULL )
	{
		CLIENT_PrintWarning( "client_DestroyPillar: Couldn't find pillar with ID: %ld!\n", lPillarID );
		return;
	}

	// Finally, destroy the pillar.
	pPillar->Destroy( );
}

//*****************************************************************************
//
static void client_DoWaggle( BYTESTREAM_s *pByteStream )
{
	bool			bCeiling;
	LONG			lSectorID;
	LONG			lOriginalDistance;
	LONG			lAccumulator;
	LONG			lAccelerationDelta;
	LONG			lTargetScale;
	LONG			lScale;
	LONG			lScaleDelta;
	LONG			lTicker;
	LONG			lState;
	LONG			lWaggleID;
	sector_t		*pSector;
	DWaggleBase		*pWaggle;

	// Read in whether or not this is a ceiling waggle.
	bCeiling = !!pByteStream->ReadByte();

	// Read in the sector ID.
	lSectorID = pByteStream->ReadLong();

	// Read in the waggle's attributes.
	lOriginalDistance = pByteStream->ReadLong();
	lAccumulator = pByteStream->ReadLong();
	lAccelerationDelta = pByteStream->ReadLong();
	lTargetScale = pByteStream->ReadLong();
	lScale = pByteStream->ReadLong();
	lScaleDelta = pByteStream->ReadLong();
	lTicker = pByteStream->ReadLong();

	// Read in the state the waggle is in.
	lState = pByteStream->ReadByte();

	// Read in the waggle ID.
	lWaggleID = pByteStream->ReadShort();

	// Invalid sector.
	if (( lSectorID >= numsectors ) || ( lSectorID < 0 ))
		return;

	pSector = &sectors[lSectorID];
	zx::netclient::NoteMapWrite( );   // [Doruk-Aksoy] voids the tic's end scan of the map

	// [Kaori-Chani] features/net-snapshot: a snapshot-driven predecessor whose GONE this
	// command overtook, which would otherwise keep the plane.
	zx::netsnapshot::MoverEvictForWaggle( pSector, bCeiling ? sector_t::ceiling : sector_t::floor );

	// Create the waggle, and set all its attributes that were read in.
	if ( bCeiling )
		pWaggle = static_cast<DWaggleBase *>( new DCeilingWaggle( pSector ));
	else
		pWaggle = static_cast<DWaggleBase *>( new DFloorWaggle( pSector ));
	pWaggle->SetOriginalDistance( lOriginalDistance );
	pWaggle->SetAccumulator( lAccumulator );
	pWaggle->SetAccelerationDelta( lAccelerationDelta );
	pWaggle->SetTargetScale( lTargetScale );
	pWaggle->SetScale( lScale );
	pWaggle->SetScaleDelta( lScaleDelta );
	pWaggle->SetTicker( lTicker );
	pWaggle->SetState( lState );
	pWaggle->SetID( lWaggleID );
}

//*****************************************************************************
//
static void client_DestroyWaggle( BYTESTREAM_s *pByteStream )
{
	LONG			lWaggleID;
	DWaggleBase		*pWaggle;

	// Read in the waggle ID.
	lWaggleID = pByteStream->ReadShort();

	pWaggle = P_GetWaggleByID( lWaggleID );
	if ( pWaggle == NULL )
	{
		CLIENT_PrintWarning( "client_DestroyWaggle: Couldn't find waggle with ID: %ld!\n", lWaggleID );
		return;
	}

	// Finally, destroy the waggle.
	pWaggle->Destroy( );
}

//*****************************************************************************
//
static void client_UpdateWaggle( BYTESTREAM_s *pByteStream )
{
	LONG			lWaggleID;
	LONG			lAccumulator;
	DWaggleBase		*pWaggle;

	// Read in the waggle ID.
	lWaggleID = pByteStream->ReadShort();

	// Read in the waggle's accumulator.
	lAccumulator = pByteStream->ReadLong();

	pWaggle = P_GetWaggleByID( lWaggleID );
	if ( pWaggle == NULL )
	{
		CLIENT_PrintWarning( "client_DestroyWaggle: Couldn't find waggle with ID: %ld!\n", lWaggleID );
		return;
	}

	// Finally, update the waggle's accumulator.
	pWaggle->SetAccumulator( lAccumulator );
}

//*****************************************************************************
//
static void client_DoRotatePoly( BYTESTREAM_s *pByteStream )
{
	LONG			lSpeed;
	LONG			lPolyNum;
	FPolyObj		*pPoly;
	DRotatePoly		*pRotatePoly;

	// Read in the speed.
	lSpeed = pByteStream->ReadLong();

	// Read in the polyobject ID.
	lPolyNum = pByteStream->ReadShort();

	// [Kaori-Chani] features/net-snapshot: a record carries this action, and the count
	// goes through the same tripwire as the sector classes.
	if ( zx::netsnapshot::MoverLegacyStandsAside( SNAPMV_POLY ))
		return;

	// Make sure the polyobj exists before we try to work with it.
	pPoly = PO_GetPolyobj( lPolyNum );
	if ( pPoly == NULL )
	{
		CLIENT_PrintWarning( "client_DoRotatePoly: Invalid polyobj number: %ld\n", lPolyNum );
		return;
	}

	// Create the polyobject.
	pRotatePoly = new DRotatePoly( lPolyNum );
	// [Kaori-Chani] features/net-snapshot: legacy-made, so a mover gate-on drops it.
	pRotatePoly->m_SnapLegacy = true;
	pRotatePoly->SetSpeed( lSpeed );

	// Attach the new polyobject to this ID.
	pPoly->specialdata = pRotatePoly;

	// Also, start the sound sequence associated with this polyobject.
	SN_StartSequence( pPoly, pPoly->seqType, SEQ_DOOR, 0 );
}

//*****************************************************************************
//
static void client_DestroyRotatePoly( BYTESTREAM_s *pByteStream )
{
	LONG							lID;
	DRotatePoly						*pPoly;
	DRotatePoly						*pTempPoly;
	TThinkerIterator<DRotatePoly>	Iterator;

	// Read in the DRotatePoly ID.
	lID = pByteStream->ReadShort();

	// [Kaori-Chani] features/net-snapshot: a record carries this action, and the count
	// goes through the same tripwire as the sector classes.
	if ( zx::netsnapshot::MoverLegacyStandsAside( SNAPMV_POLY ))
		return;

	// Try to find the object from the ID. If it exists, destroy it.
	pPoly = NULL;
	while ( (pTempPoly = Iterator.Next( )) )
	{
		if ( pTempPoly->GetPolyObj( ) == lID )
		{
			pPoly = pTempPoly;
			break;
		}
	}

	if ( pPoly )
		pPoly->Destroy( );
}

//*****************************************************************************
//
static void client_DoMovePoly( BYTESTREAM_s *pByteStream )
{
	LONG			lXSpeed;
	LONG			lYSpeed;
	LONG			lPolyNum;
	FPolyObj		*pPoly;
	DMovePoly		*pMovePoly;

	// Read in the speed.
	lXSpeed = pByteStream->ReadLong();
	lYSpeed = pByteStream->ReadLong();

	// Read in the polyobject ID.
	lPolyNum = pByteStream->ReadShort();

	// [Kaori-Chani] features/net-snapshot: a record carries this action, and the count
	// goes through the same tripwire as the sector classes.
	if ( zx::netsnapshot::MoverLegacyStandsAside( SNAPMV_POLY ))
		return;

	// Make sure the polyobj exists before we try to work with it.
	pPoly = PO_GetPolyobj( lPolyNum );
	if ( pPoly == NULL )
	{
		CLIENT_PrintWarning( "client_DoRotatePoly: Invalid polyobj number: %ld\n", lPolyNum );
		return;
	}

	// Create the polyobject.
	pMovePoly = new DMovePoly( lPolyNum );
	// [Kaori-Chani] features/net-snapshot: legacy-made, so a mover gate-on drops it.
	pMovePoly->m_SnapLegacy = true;
	pMovePoly->SetXSpeed( lXSpeed );
	pMovePoly->SetYSpeed( lYSpeed );

	// Attach the new polyobject to this ID.
	pPoly->specialdata = pMovePoly;

	// Also, start the sound sequence associated with this polyobject.
	SN_StartSequence( pPoly, pPoly->seqType, SEQ_DOOR, 0 );
}

//*****************************************************************************
//
static void client_DestroyMovePoly( BYTESTREAM_s *pByteStream )
{
	LONG							lID;
	DMovePoly						*pPoly;
	DMovePoly						*pTempPoly;
	TThinkerIterator<DMovePoly>		Iterator;

	// Read in the DMovePoly ID.
	lID = pByteStream->ReadShort();

	// [Kaori-Chani] features/net-snapshot: a record carries this action, and the count
	// goes through the same tripwire as the sector classes.
	if ( zx::netsnapshot::MoverLegacyStandsAside( SNAPMV_POLY ))
		return;

	// Try to find the object from the ID. If it exists, destroy it.
	pPoly = NULL;
	while ( (pTempPoly = Iterator.Next( )) )
	{
		if ( pTempPoly->GetPolyObj( ) == lID )
		{
			pPoly = pTempPoly;
			break;
		}
	}

	if ( pPoly )
		pPoly->Destroy( );
}

//*****************************************************************************
//
static void client_DoPolyDoor( BYTESTREAM_s *pByteStream )
{
	LONG			lType;
	LONG			lXSpeed;
	LONG			lYSpeed;
	LONG			lSpeed;
	LONG			lPolyNum;
	FPolyObj		*pPoly;
	DPolyDoor		*pPolyDoor;

	// Read in the type of poly door (swing or slide).
	lType = pByteStream->ReadByte();

	// Read in the speed.
	lXSpeed = pByteStream->ReadLong();
	lYSpeed = pByteStream->ReadLong();
	lSpeed = pByteStream->ReadLong();

	// Read in the polyobject ID.
	lPolyNum = pByteStream->ReadShort();

	// [Kaori-Chani] features/net-snapshot: a record carries this action, and the count
	// goes through the same tripwire as the sector classes.
	if ( zx::netsnapshot::MoverLegacyStandsAside( SNAPMV_POLY ))
		return;

	// Make sure the polyobj exists before we try to work with it.
	pPoly = PO_GetPolyobj( lPolyNum );
	if ( pPoly == NULL )
	{
		CLIENT_PrintWarning( "client_DoPolyDoor: Invalid polyobj number: %ld\n", lPolyNum );
		return;
	}

	// Create the polyobject.
	pPolyDoor = new DPolyDoor( lPolyNum, (podoortype_t)lType );
	// [Kaori-Chani] features/net-snapshot: legacy-made, so a mover gate-on drops it.
	pPolyDoor->m_SnapLegacy = true;
	pPolyDoor->SetXSpeed( lXSpeed );
	pPolyDoor->SetYSpeed( lYSpeed );
	pPolyDoor->SetSpeed( lSpeed );

	// Attach the new polyobject to this ID.
	pPoly->specialdata = pPolyDoor;
}

//*****************************************************************************
//
static void client_DestroyPolyDoor( BYTESTREAM_s *pByteStream )
{
	LONG							lID;
	DPolyDoor						*pPoly;
	DPolyDoor						*pTempPoly;
	TThinkerIterator<DPolyDoor>		Iterator;

	// Read in the DPolyDoor ID.
	lID = pByteStream->ReadShort();

	// [Kaori-Chani] features/net-snapshot: a record carries this action, and the count
	// goes through the same tripwire as the sector classes.
	if ( zx::netsnapshot::MoverLegacyStandsAside( SNAPMV_POLY ))
		return;

	// Try to find the object from the ID. If it exists, destroy it.
	pPoly = NULL;
	while ( (pTempPoly = Iterator.Next( )) )
	{
		if ( pTempPoly->GetPolyObj( ) == lID )
		{
			pPoly = pTempPoly;
			break;
		}
	}

	if ( pPoly )
		pPoly->Destroy( );
}

//*****************************************************************************
//
static void client_SetPolyDoorSpeedPosition( BYTESTREAM_s *pByteStream )
{
	LONG			lPolyID;
	LONG			lXSpeed;
	LONG			lYSpeed;
	LONG			lX;
	LONG			lY;
	FPolyObj		*pPoly;
	LONG			lDeltaX;
	LONG			lDeltaY;

	// Read in the polyobject ID.
	lPolyID = pByteStream->ReadShort();

	// Read in the polyobject x/yspeed.
	lXSpeed = pByteStream->ReadLong();
	lYSpeed = pByteStream->ReadLong();

	// Read in the polyobject X/.
	lX = pByteStream->ReadLong();
	lY = pByteStream->ReadLong();

	// [Kaori-Chani] features/net-snapshot: a record carries this action, and the count
	// goes through the same tripwire as the sector classes.
	if ( zx::netsnapshot::MoverLegacyStandsAside( SNAPMV_POLY ))
		return;

	pPoly = PO_GetPolyobj( lPolyID );
	if ( pPoly == NULL )
		return;

	lDeltaX = (LONG)(lX - pPoly->StartSpot.x);
	lDeltaY = (LONG)(lY - pPoly->StartSpot.y);

	pPoly->MovePolyobj( lDeltaX, lDeltaY );
	
	if ( pPoly->specialdata == NULL )
		return;

	static_cast<DPolyDoor *>( pPoly->specialdata )->SetXSpeed( lXSpeed );
	static_cast<DPolyDoor *>( pPoly->specialdata )->SetYSpeed( lYSpeed );
}

//*****************************************************************************
//
static void client_SetPolyDoorSpeedRotation( BYTESTREAM_s *pByteStream )
{
	LONG			lPolyID;
	LONG			lSpeed;
	LONG			lAngle;
	FPolyObj		*pPoly;
	LONG			lDeltaAngle;

	// Read in the polyobject ID.
	lPolyID = pByteStream->ReadShort();

	// Read in the polyobject speed.
	lSpeed = pByteStream->ReadLong();

	// Read in the polyobject angle.
	lAngle = pByteStream->ReadLong();

	// [Kaori-Chani] features/net-snapshot: a record carries this action, and the count
	// goes through the same tripwire as the sector classes.
	if ( zx::netsnapshot::MoverLegacyStandsAside( SNAPMV_POLY ))
		return;

	pPoly = PO_GetPolyobj( lPolyID );
	if ( pPoly == NULL )
		return;

	lDeltaAngle = lAngle - pPoly->angle;

	pPoly->RotatePolyobj( lDeltaAngle );

	if ( pPoly->specialdata == NULL )
		return;

	static_cast<DPolyDoor *>( pPoly->specialdata )->SetSpeed( lSpeed );
}

//*****************************************************************************
//
static void client_PlayPolyobjSound( BYTESTREAM_s *pByteStream )
{
	LONG		lID;
	bool		PolyMode;
	FPolyObj	*pPoly;

	// Read in the polyobject ID.
	lID = pByteStream->ReadShort();

	// Read in the polyobject mode.
	PolyMode = !!pByteStream->ReadByte();

	pPoly = PO_GetPolyobj( lID );
	if ( pPoly == NULL )
		return;

	SN_StartSequence( pPoly, pPoly->seqType, SEQ_DOOR, PolyMode );
}

//*****************************************************************************
//
static void client_StopPolyobjSound( BYTESTREAM_s *pByteStream )
{
	LONG		lID;
	FPolyObj	*pPoly;

	// Read in the polyobject ID.
	lID = pByteStream->ReadShort();

	pPoly = PO_GetPolyobj( lID );
	if ( pPoly == NULL )
		return;

	SN_StopSequence( pPoly );
}

//*****************************************************************************
//
static void client_SetPolyobjPosition( BYTESTREAM_s *pByteStream )
{
	LONG			lPolyNum;
	FPolyObj		*pPoly;
	LONG			lX;
	LONG			lY;
	LONG			lDeltaX;
	LONG			lDeltaY;

	// Read in the polyobject number.
	lPolyNum = pByteStream->ReadShort();

	// Read in the XY position of the polyobj.
	lX = pByteStream->ReadLong();
	lY = pByteStream->ReadLong();

	// Get the polyobject from the index given.
	pPoly = PO_GetPolyobj( lPolyNum );
	if ( pPoly == NULL )
	{
		CLIENT_PrintWarning( "client_SetPolyobjPosition: Invalid polyobj number: %ld\n", lPolyNum );
		return;
	}

	// [Kaori-Chani] features/net-snapshot: a record writes this polyobject's axes, so
	// the legacy write stands aside and is counted apart from the mover classes.
	if ( zx::netsnapshot::OwnsPoly( pPoly ))
	{
		zx::netsnapshot::PolyCountSuppressed( );
		return;
	}

	lDeltaX = (LONG)(lX - pPoly->StartSpot.x);
	lDeltaY = (LONG)(lY - pPoly->StartSpot.y);

//	Printf( "DeltaX: %d\nDeltaY: %d\n", lDeltaX, lDeltaY );

	// Finally, set the polyobject action.
	pPoly->MovePolyobj( lDeltaX, lDeltaY );
}

//*****************************************************************************
//
static void client_SetPolyobjRotation( BYTESTREAM_s *pByteStream )
{
	LONG			lPolyNum;
	FPolyObj		*pPoly;
	LONG			lAngle;
	LONG			lDeltaAngle;

	// Read in the polyobject number.
	lPolyNum = pByteStream->ReadShort();

	// Read in the angle of the polyobj.
	lAngle = pByteStream->ReadLong();

	// Make sure the polyobj exists before we try to work with it.
	pPoly = PO_GetPolyobj( lPolyNum );
	if ( pPoly == NULL )
	{
		CLIENT_PrintWarning( "client_SetPolyobjRotation: Invalid polyobj number: %ld\n", lPolyNum );
		return;
	}

	// [Kaori-Chani] features/net-snapshot: a record writes this polyobject's axes, so
	// the legacy write stands aside and is counted apart from the mover classes.
	if ( zx::netsnapshot::OwnsPoly( pPoly ))
	{
		zx::netsnapshot::PolyCountSuppressed( );
		return;
	}

	lDeltaAngle = lAngle - pPoly->angle;

	// Finally, set the polyobject action.
	pPoly->RotatePolyobj( lDeltaAngle );
}

//*****************************************************************************
//
static void client_EarthQuake( BYTESTREAM_s *pByteStream )
{
	// Read in the center's network ID.
	unsigned short netID = pByteStream->ReadShort();

	// [BB] Read in the quake sound.
	FSoundID quakesound = pByteStream->ReadString();

	// [Doruk-Aksoy] The rest in features/quake's one layout: intensities in 256ths, the clock, radius, flags, waves, falloff, high point and roll.
	struct Source
	{
		BYTESTREAM_s &r;
		int shortValue( ) { return r.ReadShort( ); }
		int longValue( ) { return r.ReadLong( ); }
		float floatValue( ) { return r.ReadFloat( ); }
	} source = { *pByteStream };
	zx::quake::QuakeWire q;
	zx::quake::ComputeReadQuake( source, q );

	// Create the earthquake. Since this is client-side, damage is always 0.
	const auto start = [quakesound, q]( AActor *pCenter )
	{
		new DEarthquake( pCenter, q.intensity[0] / 256.0, q.intensity[1] / 256.0,
			q.intensity[2] / 256.0, q.duration, 0, q.tremorRadius, quakesound, q.flags,
			q.waveSpeed[0], q.waveSpeed[1], q.waveSpeed[2], q.falloff, q.highpoint,
			q.rollIntensity, q.rollWave, 0, 0, 0 );
	};

	// Find the actor that represents the center of the quake based on the network
	// ID sent. If we can't find the actor, then the quake has no center.
	AActor *pCenter = zx::netsnapshot::ActorForNetID( netID ); // [Kaori-Chani] or its mirror
	// [Kaori-Chani] features/net-snapshot: a centre spawned in the quake's own tic, whose mirror
	// hasn't entered yet, is waited for, and the quake started on it once found.
	if ( zx::netsnapshot::DeferUntilMirrorFor( netID, pCenter, [start]( AActor *pFound )
		{ if ( pFound != NULL ) start( pFound ); } ))
		return;
	if ( pCenter == NULL )
		return;

	start( pCenter );
}

//*****************************************************************************
//
void ServerCommands::DoScroller::Execute()
{
	int control = ContainsSector() ? (int)(sector - sectors) : -1;
	int position = ContainsPos() ? pos : DScroller::scw_all;

	// Check to make sure what we've read in is valid.
	// [BB] sc_side is allowed, too, but we need to make a different check for it.
	if (( type != DScroller::sc_floor ) && ( type != DScroller::sc_ceiling ) &&
		( type != DScroller::sc_carry ) && ( type != DScroller::sc_carry_ceiling ) && ( type != DScroller::sc_side ) )
	{
		CLIENT_PrintWarning( "client_DoScroller: Unknown type: %d!\n", static_cast<int> (type) );
		return;
	}

	if ( type == DScroller::sc_side )
	{
		if (( affectee < 0 ) || ( affectee >= numsides ))
		{
			CLIENT_PrintWarning( "client_DoScroller: Invalid side ID: %d!\n", affectee );
			return;
		}
	}
	else if (( affectee < 0 ) || ( affectee >= numsectors ))
	{
		CLIENT_PrintWarning( "client_DoScroller: Invalid sector ID: %d!\n", affectee );
		return;
	}

	// Finally, create the scroller.
	new DScroller( (DScroller::EScrollType)type, x, y, control, affectee, (int)accel, position );

	// [Kaori-Chani] features/net-snapshot: one scroller the join built, whose remaining state
	// the module's own command fills in.
	zx::netsnapshot::SpecialCountScroller( ContainsSector( ), !!accel, false );
}

//*****************************************************************************
//
// [BB] SetScroller is defined in p_lnspec.cpp.
void SetScroller (int tag, DScroller::EScrollType type, fixed_t dx, fixed_t dy);

static void client_SetScroller( BYTESTREAM_s *pByteStream )
{
	DScroller::EScrollType	Type;
	fixed_t					dX;
	fixed_t					dY;
	LONG					lTag;

	// Read in the type of scroller.
	Type = (DScroller::EScrollType)pByteStream->ReadByte();

	// Read in the X speed.
	dX = pByteStream->ReadLong();

	// Read in the Y speed.
	dY = pByteStream->ReadLong();

	// Read in the sector being scrolled.
	lTag = pByteStream->ReadShort();

	// Check to make sure what we've read in is valid.
	if (( Type != DScroller::sc_floor ) && ( Type != DScroller::sc_ceiling ) &&
		( Type != DScroller::sc_carry ) && ( Type != DScroller::sc_carry_ceiling ))
	{
		CLIENT_PrintWarning( "client_SetScroller: Unknown type: %d!\n", static_cast<int> (Type) );
		return;
	}

	// Finally, create or update the scroller.
	SetScroller (lTag, Type, dX, dY );
}

//*****************************************************************************
//
// [BB] SetWallScroller is defined in p_lnspec.cpp.
void SetWallScroller(int id, int sidechoice, fixed_t dx, fixed_t dy, int Where);

static void client_SetWallScroller( BYTESTREAM_s *pByteStream )
{
	LONG					lId;
	LONG					lSidechoice;
	fixed_t					dX;
	fixed_t					dY;
	LONG					lWhere;

	// Read in the id.
	lId = pByteStream->ReadLong();

	// Read in the side choice.
	lSidechoice = pByteStream->ReadByte();

	// Read in the X speed.
	dX = pByteStream->ReadLong();

	// Read in the Y speed.
	dY = pByteStream->ReadLong();

	// Read in where.
	lWhere = pByteStream->ReadLong();

	// Finally, create or update the scroller.
	SetWallScroller (lId, lSidechoice, dX, dY, lWhere );
}

//*****************************************************************************
//
static void client_DoFlashFader( BYTESTREAM_s *pByteStream )
{
	float	fR1;
	float	fG1;
	float	fB1;
	float	fA1;
	float	fR2;
	float	fG2;
	float	fB2;
	float	fA2;
	float	fTime;
	ULONG	ulPlayer;

	// Read in the colors, time for the flash fader and which player to apply the effect to.
	fR1 = pByteStream->ReadFloat();
	fG1 = pByteStream->ReadFloat();
	fB1 = pByteStream->ReadFloat();
	fA1 = pByteStream->ReadFloat();

	fR2 = pByteStream->ReadFloat();
	fG2 = pByteStream->ReadFloat();
	fB2 = pByteStream->ReadFloat();
	fA2 = pByteStream->ReadFloat();

	fTime = pByteStream->ReadFloat();

	ulPlayer = pByteStream->ReadByte();
	const bool bTerminate = !!pByteStream->ReadByte();	// [Doruk-Aksoy] A_SetBlend's fade, which ends clear.

	// [BB] Sanity check.
	if ( PLAYER_IsValidPlayer( ulPlayer ) == false )
		return;

	// Create the flash fader.
	if ( players[ulPlayer].mo )
		new DFlashFader( fR1, fG1, fB1, fA1, fR2, fG2, fB2, fA2, fTime, players[ulPlayer].mo, bTerminate );
}

//*****************************************************************************
//
static void client_GenericCheat( BYTESTREAM_s *pByteStream )
{
	ULONG	ulPlayer;
	ULONG	ulCheat;

	// Read in the player who's doing the cheat.
	ulPlayer = pByteStream->ReadByte();

	// Read in the cheat.
	ulCheat = pByteStream->ReadByte();

	if ( playeringame[ulPlayer] == false )
		return;

	// Finally, do the cheat.
	cht_DoCheat( &players[ulPlayer], ulCheat );
}

//*****************************************************************************
//
static void client_SetCameraToTexture( BYTESTREAM_s *pByteStream )
{
	const char	*pszTexture;
	LONG		lFOV;
	AActor		*pCamera;
	FTextureID	picNum;

	// Read in the ID of the camera.
	unsigned short netID = pByteStream->ReadShort();

	// Read in the name of the texture.
	pszTexture = pByteStream->ReadString();

	// Read in the FOV of the camera.
	lFOV = pByteStream->ReadByte();

	picNum = TexMan.CheckForTexture( pszTexture, FTexture::TEX_Wall, FTextureManager::TEXMAN_Overridable );
	if ( !picNum.Exists() )
	{
		CLIENT_PrintWarning( "client_SetCameraToTexture: %s is not a texture\n", pszTexture );
		return;
	}

	// Find the actor that represents the camera. If we can't find the actor, then
	// break out.
	// [Kaori-Chani] features/net-snapshot: or its mirror, waited for when it hasn't entered yet,
	// the last command for each texture winning.
	pCamera = zx::netsnapshot::ActorForNetID( netID );
	if ( zx::netsnapshot::DeferUntilMirrorFor( netID, pCamera, [picNum, lFOV]( AActor *pFound )
		{ if ( pFound != NULL ) FCanvasTextureInfo::Add( pFound, picNum, lFOV ); },
		zx::netsnapshot::kSnapEarlyKeyCameraTexture | (unsigned int)picNum.GetIndex( )))
		return;
	if ( pCamera == NULL )
		return;

	FCanvasTextureInfo::Add( pCamera, picNum, lFOV );
}

//*****************************************************************************
//
static void client_CreateTranslation( BYTESTREAM_s *pByteStream )
{
	FRemapTable	*pTranslation;

	// Read in which translation is being created.
	const ULONG ulIdx = pByteStream->ReadShort();

	// [AK] Read in the boolean that tell us if this translation is edited.
	const bool bIsEdited = pByteStream->ReadBit();

	// [Doruk-Aksoy] Each kind reads its own fields, and one this build doesn't know is not applied, where any unknown kind was read as a desaturation.
	struct Source
	{
		BYTESTREAM_s &s;
		int shortByte( int bits ) { return s.ReadShortByte( bits ); }
		int byte( ) { return s.ReadByte( ); }
		int longValue( ) { return s.ReadLong( ); }
		float floatValue( ) { return s.ReadFloat( ); }
	} source = { *pByteStream };
	zx::trnslate::TranslationRange range;
	if ( zx::trnslate::ComputeReadTranslationRange( source, range ) == false )
		return;

	// [BB] We need to do this check here, otherwise the client could be crashed
	// by sending a SVC_CREATETRANSLATION packet with an illegal tranlation number.
	if ( ulIdx < 1 || ulIdx > MAX_ACS_TRANSLATIONS )
	{
		return;
	}

	pTranslation = translationtables[TRANSLATION_LevelScripted].GetVal(ulIdx - 1);

	if (pTranslation == NULL)
	{
		pTranslation = new FRemapTable;
		translationtables[TRANSLATION_LevelScripted].SetVal(ulIdx - 1, pTranslation);
		// [BB] It's mandatory to initialize the translation with the identity, because the server can only send
		// "bIsEdited == false" if the client is already in the game when the translation is created.
		pTranslation->MakeIdentity();
	}

	if ( bIsEdited == false )
		pTranslation->MakeIdentity();

	zx::trnslate::AddTranslationRange( pTranslation, range );
	pTranslation->UpdateNative();
}

//*****************************************************************************
//
static void client_DoPusher( BYTESTREAM_s *pByteStream )
{
	const ULONG ulType = pByteStream->ReadByte();
	const int iLineNum = pByteStream->ReadLong();
	const int iMagnitude = pByteStream->ReadLong();
	const int iAngle = pByteStream->ReadLong();
	const unsigned short sourceNetID = pByteStream->ReadShort();
	const int iAffectee = pByteStream->ReadLong();

	line_t *pLine = ( iLineNum >= 0 && iLineNum < numlines ) ? &lines[iLineNum] : NULL;
	// [Kaori-Chani] features/net-snapshot: DPusher::Tick reads sectors + m_Affectee, so an
	// index this client cannot hold is refused here rather than dereferenced there.
	if (( iAffectee < 0 ) || ( iAffectee >= numsectors ))
	{
		CLIENT_PrintWarning( "client_DoPusher: couldn't find sector: %d\n", iAffectee );
		return;
	}
	new DPusher ( static_cast<DPusher::EPusher> ( ulType ), pLine, iMagnitude, iAngle, CLIENT_FindThingByNetID( sourceNetID ), iAffectee );

	// [Kaori-Chani] features/net-snapshot: one point pusher the join built, counted whether
	// or not its source actor is here yet.
	if ( ulType == DPusher::p_push )
		zx::netsnapshot::SpecialCountPointPusher( sourceNetID != 0 );
}

//*****************************************************************************
//
void AdjustPusher (int tag, int magnitude, int angle, DPusher::EPusher type);
static void client_AdjustPusher( BYTESTREAM_s *pByteStream )
{
	const int iTag = pByteStream->ReadShort();
	const int iMagnitude = pByteStream->ReadLong();
	const int iAngle = pByteStream->ReadLong();
	const ULONG ulType = pByteStream->ReadByte();
	AdjustPusher (iTag, iMagnitude, iAngle, static_cast<DPusher::EPusher> ( ulType ));
}

//*****************************************************************************
//
void ServerCommands::ReplaceTextures::Execute()
{
	zx::netclient::NoteMapWrite( );   // [Doruk-Aksoy] voids the tic's end scan of the map
	DLevelScript::ReplaceTextures( fromTexture, toTexture, textureFlags );
}

//*****************************************************************************
//
void APathFollower::InitFromStream ( BYTESTREAM_s *pByteStream )
{
	APathFollower *pPathFollower = static_cast<APathFollower*> ( CLIENT_FindThingByNetID( static_cast<unsigned short>( pByteStream->ReadShort() ) ) );
	const unsigned short currNodeId = static_cast<unsigned short>(pByteStream->ReadShort());
	const unsigned short prevNodeId = static_cast<unsigned short>(pByteStream->ReadShort());
	const float serverTime = pByteStream->ReadFloat();

	if ( pPathFollower )
	{
		pPathFollower->ServerCurrNodeId = currNodeId;
		pPathFollower->ServerPrevNodeId = prevNodeId;
		pPathFollower->fServerTime = serverTime;
	}
	else
	{
		CLIENT_PrintWarning( "APathFollower::InitFromStream: Couldn't find actor.\n" );
		return;
	}
}

//*****************************************************************************
//
void ServerCommands::SyncJoinQueue::Execute()
{
	JOINQUEUE_ClearList();

	for ( unsigned int i = 0; i < slots.Size(); ++i )
		JOINQUEUE_AddPlayer( slots[i].player, slots[i].team );
}

//*****************************************************************************
//
void ServerCommands::SyncMapRotation::Execute()
{
	for ( unsigned int i = 0; i < entries.Size(); i++ )
	{
		MAPROTATION_AddMap( entries[i].name, 0, entries[i].minPlayers, entries[i].maxPlayers, true );

		// [AK] Mark this map as used if we need to. It's also now the last entry on the map list.
		if ( entries[i].isUsed )
			MAPROTATION_SetUsed( MAPROTATION_GetNumEntries( ) - 1 );
	}

	// [AK] Set the current position of the map rotation.
	MAPROTATION_SetCurrentPosition( currentPosition );
}

//*****************************************************************************
//
static PlayerData *client_GetCustomPlayerData( const char *pszFunctionName, const int index )
{
	if ( pszFunctionName == NULL )
		I_Error( "client_GetCustomPlayerData: a function name is missing!" );

	// [AK] Make sure that there's actually custom data defined.
	if ( gameinfo.CustomPlayerData.CountUsed( ) == 0 )
	{
		CLIENT_PrintWarning( "ServerCommands::%s::Execute: No custom data defined.\n", pszFunctionName );
		return NULL;
	}

	TMap<FName, PlayerData>::Iterator it( gameinfo.CustomPlayerData );
	TMap<FName, PlayerData>::Pair *pair;

	while ( it.NextPair( pair ))
	{
		if ( pair->Value.GetIndex( ) == index )
			return &pair->Value;
	}

	// [AK] If we reached here, then something went wrong. Print a warning message.
	CLIENT_PrintWarning( "ServerCommands::%s::Execute: Couldn't find custom data with index %d.\n", pszFunctionName, index );
	return NULL;
}

//*****************************************************************************
//
void ServerCommands::SetCustomPlayerValue::Execute()
{
	PlayerData *pData = client_GetCustomPlayerData( "SetCustomPlayerValue", index );

	if ( pData != NULL )
	{
		PlayerValue Val;
		Val.FromString( value, pData->GetDataType( ));

		pData->SetValue( player, Val );
	}
}

//*****************************************************************************
//
void ServerCommands::ResetCustomPlayerValue::Execute( )
{
	PlayerData *pData = client_GetCustomPlayerData( "ResetCustomPlayerValue", index );

	if ( pData != NULL )
		pData->ResetToDefault( player, false );
}

//*****************************************************************************
// [SB]
void ServerCommands::StartConversation::Execute( )
{
	npc->SetExt(&ZxActorExt::Conversation, StrifeDialogues[node]);
	P_StartConversation( npc, player->mo, facetalker, saveangle );
}

//*****************************************************************************
// [SB]
void ServerCommands::ConversationReply::Execute( )
{
	P_ConversationReply( player - players, node, reply );
}

//*****************************************************************************
// [SB]
void ServerCommands::EndConversation::Execute( )
{
	P_ConversationClose( player - players );
}

//*****************************************************************************
// [TRSR]
void ServerCommands::SetDominationPointOwner::Execute()
{
	DOMINATION_SetOwnership( point, team, broadcast );
}

//*****************************************************************************
// [TRSR]
void ServerCommands::SetDominationPointState::Execute()
{
	std::set<int> contesting;
	for ( unsigned int i = 0; i < contesters.Size(); i++ )
	{
		contesting.insert( contesters[i] );
	}

	DOMINATION_SetContesting( point, contesting );
	DOMINATION_SetDisabled( point, disabled );
}

//*****************************************************************************
// [Kaori-Chani] features/net-snapshot: destroys nothing, as the movers have just been sent;
// the frame goes first, so a recording's map record carries it.
void ServerCommands::SnapJoin::Execute()
{
	zx::netsnapshot::SetMapFrame( originX, originY, originZ, widthX, widthY, widthZ,
		widthSector );
	zx::netsnapshot::AnchorMapStamp( static_cast<BYTE>( mapStamp ));
	zx::netsnapshot::MoverSetResetCount( static_cast<BYTE>( resetCount ));
}

//*****************************************************************************
//
void ServerCommands::SnapMapReset::Execute()
{
	zx::netsnapshot::MoverSetResetCount( static_cast<BYTE>( resetCount ));
}

//*****************************************************************************
//
void ServerCommands::SnapSpecialState::Execute()
{
	zx::netsnapshot::SpecialApplyJoinState( firstScroller, scrollers, firstPusher, pushers );
}

//*****************************************************************************
// [Kaori-Chani] features/net-snapshot: taken ahead of every legacy mover command under it.
void ServerCommands::SnapMoverGate::Execute()
{
	zx::netsnapshot::MoverSetServerGate( legacyOff, frame );
}

//*****************************************************************************
// [Kaori-Chani] features/net-snapshot: a body moved off the id reserved for its player, which
// takes the new id here rather than being destroyed and respawned.
void ServerCommands::SetThingNetID::Execute()
{
	AActor *pActor = g_ActorNetIDList.findPointerByID ( oldID );
	// [MGOOOOOO] Put away where the records' word of its leaving came first, as after a loss of this one.
	if (( pActor == NULL ) && ( newID != 0 ))
		pActor = zx::netsnapshot::TakeBackBody( oldID );
	if (( pActor == NULL ) || ( newID == 0 ) || ( newID == oldID ))
		return;

	AActor *pStale = g_ActorNetIDList.findPointerByID ( newID );
	if ( pStale != NULL )
	{
		// [Kaori-Chani] A player's body never goes, the server having a reserved id for it.
		if ( pStale->player != NULL )
		{
			CLIENT_PrintWarning( "SetThingNetID: refused to delete a player's body, netID = %u\n",
				static_cast<unsigned int>( newID ));
			return;
		}

		pStale->Destroy( );
		g_ActorNetIDList.freeID ( newID );
	}

	g_ActorNetIDList.freeID ( oldID );
	pActor->NetID = newID;
	g_ActorNetIDList.useID ( newID, pActor );
	zx::netsnapshot::NoteBodyMoved( newID );
}

//*****************************************************************************
//
void STACK_ARGS CLIENT_PrintWarning( const char* format, ... )
{
	if ( cl_showwarnings )
	{
		va_list args;
		va_start( args, format );
		VPrintf( PRINT_HIGH, format, args );
		va_end( args );
	}
}

//*****************************************************************************
//	CONSOLE COMMANDS

CCMD( connect )
{
	const char	*pszDemoName;

	// [AK] This function may not be used by ConsoleCommand.
	if ( ACS_IsCalledFromConsoleCommand( ))
		return;

	// Servers can't connect to other servers!
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		return;

	// No IP specified.
	if ( argv.argc( ) <= 1 )
	{
		Printf( "Usage: connect <server IP>\n" );
		return;
	}

	// Potentially disconnect from the current server.
	// [EP] Makes sense only for clients.
	// [Doruk-Aksoy] Kept so the server's map, still loaded after the quit, is not recorded as an offline game below.
	const bool bWasClient = ( NETWORK_GetState() == NETSTATE_CLIENT );
	if ( bWasClient )
		CLIENT_QuitNetworkGame( NULL );

	// Put the game in client mode.
	// [rc4l] Remember the local game BEFORE the netstate flips, because after this line we look
	// like a client and there is nothing left that says we were playing something of our own.
	zx::Continue_NoteLeavingLocalGame( bWasClient );

	// [Doruk-Aksoy] A join loads only the server's files, so files this engine added itself mean a restart onto the same set without them.
	if ( D_StockExtrasLoaded && ( zx::wadreload::RequestJoinOnCurrentSet( argv[1] ) == zx::wadreload::ReloadResult::Restarting ))
		return;

	NETWORK_SetState( NETSTATE_CLIENT );

	// [AK] Make sure the server setup menu is closed if we're connecting.
	if ( M_InServerSetupMenu( ))
		M_SetMenu( NAME_ZA_RconLoginMenu );

	client_ResetValuesOnConnection( );

	// Create a server IP from the given string.
	g_AddressServer.LoadFromString( argv[1] );

	// If the user didn't specify a port, use the default port.
	if ( g_AddressServer.usPort == 0 )
		g_AddressServer.SetPort( DEFAULT_SERVER_PORT );

	g_AddressLastConnected = g_AddressServer;

	// Put the game in the full console.
	gameaction = ga_fullconsole;

	// [rc4l] Tell the departure gate this teardown belongs to a reconnect, so it does not send the
	// player back to an offline game instead. Cleared once the attempt has been made.
	zx::Continue_NoteReconnecting( true );

	// Send out a connection signal.
	CLIENT_AttemptConnection( );

	// Update the connection state.
	CLIENT_SetConnectionState( CTS_ATTEMPTINGCONNECTION );

	zx::Continue_NoteReconnecting( false );

	// If we've elected to record a demo, begin that process now.
	pszDemoName = Args->CheckValue( "-record" );
	if (( gamestate == GS_STARTUP ) && ( pszDemoName ))
		CLIENTDEMO_BeginRecording( pszDemoName );
}

//*****************************************************************************
//
CCMD( disconnect )
{
	// [AK] This function may not be used by ConsoleCommand.
	if ( ACS_IsCalledFromConsoleCommand( ))
		return;

	// Nothing to do if we're not in client mode!
	if ( NETWORK_GetState( ) != NETSTATE_CLIENT )
		return;

	CLIENT_QuitNetworkGame ( NULL );
}

//*****************************************************************************
//
#ifdef	_DEBUG
CCMD( timeout )
{
	// Nothing to do if we're not in client mode!
	if ( NETWORK_GetState( ) != NETSTATE_CLIENT )
		return;

	// Clear out the existing players.
	CLIENT_ClearAllPlayers();

	// Clear out our copy of the server address.
	memset( &g_AddressServer, 0, sizeof( g_AddressServer ));
	CLIENT_SetConnectionState( CTS_DISCONNECTED );

	// Go back to the full console.
	gameaction = ga_fullconsole;
}
#endif
//*****************************************************************************
//
CCMD( reconnect )
{
	// [AK] This function may not be used by ConsoleCommand.
	if ( ACS_IsCalledFromConsoleCommand( ))
		return;

	// If we're in the middle of a game, we first need to disconnect from the server.
	if ( g_ConnectionState != CTS_DISCONNECTED )
		CLIENT_QuitNetworkGame( NULL );
	
	// Store the address of the server we were on.
	const zx::ReconnectAction ReconnectPlan = zx::DecideReconnect( g_AddressLastConnected.IsSet( ));

	if ( zx::ReconnectConnects( ReconnectPlan ) == false )
	{
		Printf( "Unknown IP for last server. Use \"connect <server ip>\".\n" );
		return;
	}

	// [rc4l] Ask the server's router to let us back in, exactly as joining from the browser does.
	//
	// Without this a reconnect only worked while the mapping the original join opened was still
	// alive, which is tens of seconds, so anyone who dropped from a server behind a router had to go
	// back to the browser to be introduced again. Asking cannot delay or refuse the connection
	// below; if it fails we end where the old behaviour ended.
	if ( ReconnectPlan == zx::ReconnectAction::AskThenConnect )
		zx::PunchRequestFor( g_AddressLastConnected, true );

	// Put the game in client mode.
	NETWORK_SetState( NETSTATE_CLIENT );

	// [AK] Make sure the server setup menu is closed if we're reconnecting.
	if ( M_InServerSetupMenu( ))
		M_SetMenu( NAME_ZA_RconLoginMenu );

	client_ResetValuesOnConnection( );

	// Set the address of the server we're trying to connect to to the previously connected to server.
	g_AddressServer = g_AddressLastConnected;

	// Put the game in the full console.
	gameaction = ga_fullconsole;

	// Send out a connection signal.
	CLIENT_AttemptConnection( );

	// Update the connection state.
	CLIENT_SetConnectionState( CTS_ATTEMPTINGCONNECTION );
}

//*****************************************************************************
//
CCMD( rcon )
{
	char		szString[1024];
	char		szAppend[256];

	// [AK] This function may not be used by ConsoleCommand.
	if ( ACS_IsCalledFromConsoleCommand( ))
		return;

	if ( g_ConnectionState != CTS_ACTIVE )
		return;

	if ( argv.argc( ) > 1 )
	{
		LONG	lLast;
		LONG	lIdx;
		ULONG	ulIdx2;
		bool	bHasSpace;

		memset( szString, 0, 1024 );
		memset( szAppend, 0, 256 );
		
		lLast = argv.argc( );

		// Since we don't want "rcon" to be part of our string, start at 1.
		for ( lIdx = 1; lIdx < lLast; lIdx++ )
		{
			memset( szAppend, 0, 256 );

			bHasSpace = false;
			for ( ulIdx2 = 0; ulIdx2 < strlen( argv[lIdx] ); ulIdx2++ )
			{
				if ( argv[lIdx][ulIdx2] == ' ' )
				{
					bHasSpace = true;
					break;
				}
			}

			if ( bHasSpace )
				strcat( szAppend, "\"" );
			strcat( szAppend, argv[lIdx] );
			strcat( szString, szAppend );
			if ( bHasSpace )
				strcat( szString, "\"" );
			if (( lIdx + 1 ) < lLast )
				strcat( szString, " " );
		}
	
		// Alright, enviorment is correct, the string has been built.
		// SEND IT!
		CLIENTCOMMANDS_RCONCommand( szString );
	}
	else
		Printf( "Usage: rcon <command>\n" );
}

//*****************************************************************************
//
CCMD( send_password )
{
	// [AK] This function may not be used by ConsoleCommand.
	if ( ACS_IsCalledFromConsoleCommand( ))
		return;

	if ( argv.argc( ) <= 1 )
	{
		Printf( "Usage: send_password <password>\n" );
		return;
	}

	if ( g_ConnectionState == CTS_ACTIVE )
	{
		CLIENTCOMMANDS_ChangeRCONStatus( true, argv[1] );
		M_SetLastRconAccessRequest( -1 );
	}
}

//*****************************************************************************
//
CCMD( rcon_logout )
{
	// [AK] This function may not be used by ConsoleCommand.
	if ( ACS_IsCalledFromConsoleCommand( ))
		return;

	if ( g_ConnectionState == CTS_ACTIVE )
		CLIENTCOMMANDS_ChangeRCONStatus( false, NULL );
}

//*****************************************************************************
// [Dusk] Redisplay the MOTD
CCMD( motd )
{
	C_MOTDPrint( g_MOTD );
}

//*****************************************************************************
//	CONSOLE VARIABLES

CVAR( Bool, cl_predict_players, true, CVAR_ARCHIVE )
//CVAR( Int, cl_maxmonstercorpses, 0, CVAR_ARCHIVE )
CVAR( Float, cl_motdtime, 5.0, CVAR_ARCHIVE )
CVAR( Bool, cl_taunts, true, CVAR_ARCHIVE )
CVAR( Int, cl_showcommands, 0, CVAR_ARCHIVE|CVAR_DEBUGONLY )
CVAR( Int, cl_showspawnnames, 0, CVAR_ARCHIVE )
// [BB] Don't archive the passwords! Otherwise Skulltag would always send
// the last used passwords to all servers it connects to.
CVAR( String, cl_password, "password", 0 )
CVAR( String, cl_joinpassword, "password", 0 )
CVAR( Bool, cl_hitscandecalhack, true, CVAR_ARCHIVE )

CUSTOM_CVAR( Int, cl_connect_flags, CCF_STARTASSPECTATOR, CVAR_ARCHIVE )
{
	// [AK] If CCF_HIDECOUNTRY changed, tell the server to (un)hide our country.
	if (( NETWORK_GetState( ) == NETSTATE_CLIENT ) && (( self.GetPastValue( ) ^ self ) & CCF_HIDECOUNTRY ))
		CLIENTCOMMANDS_SetWantHideInfo( HIDEINFO_COUNTRY, !!( self & CCF_HIDECOUNTRY ));
}

CVAR( Flag, cl_startasspectator, cl_connect_flags, CCF_STARTASSPECTATOR );
CVAR( Flag, cl_dontrestorefrags, cl_connect_flags, CCF_DONTRESTOREFRAGS )
CVAR( Flag, cl_hidecountry, cl_connect_flags, CCF_HIDECOUNTRY )

//*****************************************************************************
//	STATISTICS
/*
// [BC] TEMPORARY
ADD_STAT( momentum )
{
	FString	Out;

	Out.Format( "X: %3d     Y: %3d", players[consoleplayer].velx, players[consoleplayer].vely );

	return ( Out );
}
*/

//*****************************************************************************
//	[Kaori-Chani] features/net-snapshot
//
// The client side the module calls into: the counts its ghost-sound report
// prints, the sound trace, the reliable-sequence anchor and the tail-request
// count.
//*****************************************************************************

// [Kaori-Chani] Why a ghost's sound was dropped, mirrored, or played where it was asked for.
unsigned int g_ghostSndLegacy = 0, g_ghostSndMirror = 0;
unsigned int g_ghostSndLost = 0, g_ghostSndWrongClass = 0;
unsigned int g_ghostSndLostLeft = 0, g_ghostSndLostNoMirror = 0, g_ghostSndLostNoGhost = 0;
unsigned int g_ghostSndPositional = 0;
// [Kaori-Chani] The class a legacy sound named, so a count of them is a fact rather than a guess.
char g_ghostSndLegacyClass[64] = "";
// [Kaori-Chani] Sounds the client played itself: the local player's, and anyone else's.
unsigned int g_sndLocalGhost = 0, g_sndLocalOther = 0, g_sndLocalUngated = 0;

// [Kaori-Chani] A line per sound command whose name contains this.
CVAR( String, fua_csnap_soundtrace, "", CVAR_NOSETBYACS )
static bool g_sndTraceById = false;	// [Kaori-Chani] set around a sound command naming an id

static bool client_SoundTraced( const FString &sound )
{
	const char *pszFilter = fua_csnap_soundtrace;
	if (( pszFilter == NULL ) || ( *pszFilter == '\0' ))
		return false;
	FString name = sound, filter = pszFilter;
	name.ToLower( );
	filter.ToLower( );
	return name.IndexOf( filter ) >= 0;
}

static void client_TraceSound( const char *form, const FString &sound, int channel,
	const char *where, const char *result )
{
	Printf( "[snap] soundtrace tic %d: %s %s \"%s\" chan %d | %s | %s\n", gametic,
		g_sndTraceById ? "id" : "name", form, sound.GetChars( ), channel, where, result );
}

//*****************************************************************************
//
// [Kaori-Chani] One trace line for the point sound the module attached.
//
void CLIENT_TraceSoundEvent( int soundId, int channel, const char *result )
{
	if (( soundId <= 0 ) || ( static_cast<unsigned int>( soundId ) >= S_sfx.Size( )))
		return;
	const FString sound = S_sfx[soundId].name;
	if ( client_SoundTraced( sound ) == false )
		return;
	g_sndTraceById = true;
	client_TraceSound( "point", sound, channel, "attach", result );
	g_sndTraceById = false;
}

//*****************************************************************************
//
// [Kaori-Chani] The newest reliable sequence announced, as a sequence rather than the low
// word it arrives as, and never further ahead than a tail request may ask for.
//
void CLIENT_NoteReliableSequence( WORD low )
{
	const LONG anchor = g_lHighestReceivedSequence;
	const WORD wLow = static_cast<WORD>( low - static_cast<WORD>( anchor & 0xFFFF ));
	const LONG n = anchor + static_cast<SWORD>( wLow );
	if ( n <= anchor )
		g_lAnnouncedSequence = -1;
	else
		g_lAnnouncedSequence = ( n - anchor > SNAP_TAIL_WINDOW )
			? ( anchor + SNAP_TAIL_WINDOW ) : n;
}

//*****************************************************************************
//
// [Kaori-Chani] Tail requests sent since this was last read, cleared on ask.
//
unsigned int CLIENT_TailPacketsRequested( bool bReset )
{
	const unsigned int n = g_ulTailRequested;
	if ( bReset )
		g_ulTailRequested = 0;
	return n;
}

//*****************************************************************************
//
// [Kaori-Chani] The hold report's window to now, a reset starting the next.
//
void CLIENT_ReliableHoldStats( zx::netclient::ReliableHoldReport &report, bool bReset )
{
	zx::netclient::ComputeHoldReport( g_ReliableHolds, I_MSTime( ), bReset, report );
}
