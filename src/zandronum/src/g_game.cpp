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
// DESCRIPTION:  none
//
//-----------------------------------------------------------------------------



#include <string.h>
#include <errno.h>
#include "features/sector-damage/computation/sectordamage_compute.h"	// [Doruk-Aksoy] ComputeNamedSpecial
#include "features/destructible/destructible.h"	// [Doruk-Aksoy] ResetHealth
#include "features/gamecopy/level.h"   // [rc4l] the level as the copy holds it
#include "features/gamecopy/players.h"   // [rc4l] the console player as the copy holds it
#include "features/gamecopy/actors.h"   // [MGOOOOOO] the console player's body as the copy holds it
#include "features/gamecopy/gamecopy.h"   // [Doruk-Aksoy] NoteMapLoaded
#include "features/reverse-gravity/reversegravity.h"   // [MGOOOOOO] ViewTurned, a reversed player's turned controls
#include "features/handoff/gamethread.h"   // [rc4l] TicInFlight
#include "features/net-snapshot/movers.h"   // [Kaori-Chani] MoverResetBegin
#include "features/net-snapshot/polyobj.h"   // [Kaori-Chani] PolyCapture
#include "features/net-snapshot/capture.h"   // [Kaori-Chani] ResetEnd
#include "features/net-snapshot/ghostactor.h"   // [MGOOOOOO] SeenFrom, PlayerSeenFrom
#include "features/handoff/effects.h"   // [Doruk-Aksoy] QueueUI, the timed demo's quit
#include "features/timedemo/computation/timedemo_compute.h"   // [Doruk-Aksoy] ComputeTimedemoLine
#include "features/acs-shaders/acsshaders.h"   // [Doruk-Aksoy] ResetLevelShaders
#include "features/view-fog/viewfog.h"   // [Doruk-Aksoy] ResetLevelViewFog
#include "features/actormaterials/actormaterials.h"   // [Doruk-Aksoy] ResetRound
#include "features/acs-handles/acshandles.h"   // [Doruk-Aksoy] the handle table in savegames
#include "features/acs-queries/acsqueries.h"   // [Doruk-Aksoy] the next query id in savegames
#include "features/acs-random/acsrandom.h"   // [Doruk-Aksoy] the named random streams in savegames
#include "features/net-session/netrole.h"   // [Doruk-Aksoy] zx::net::IsServer
#include <stdlib.h>
#include <stdio.h>
#include <stddef.h>
#include <cstdint>
#include <time.h>
#ifdef __APPLE__
#include <CoreServices/CoreServices.h>
#endif

#include "templates.h"
#include "version.h"
#include "doomdef.h" 
#include "doomstat.h"
#include "d_protocol.h"
#include "d_netinf.h"
#include "intermission/intermission.h"
#include "m_argv.h"
#include "m_misc.h"
#include "menu/menu.h"
#include "m_random.h"
#include "m_crc32.h"
#include "i_system.h"
#include "i_input.h"
#include "p_saveg.h"
#include "p_tick.h"
#include "d_main.h"
#include "wi_stuff.h"
#include "hu_stuff.h"
#include "st_stuff.h"
#include "am_map.h"
#include "c_console.h"
#include "c_cvars.h"
#include "c_bind.h"
#include "c_dispatch.h"
#include "v_video.h"
#include "w_wad.h"
#include "p_local.h" 
#include "s_sound.h"
#include "gstrings.h"
#include "r_main.h"
#include "r_sky.h"
#include "g_game.h"
#include "za_database.h"
#include "g_level.h"
#include "features/skywire/computation/sky_wire_compute.h"
#include "features/bot-save/zx_botsave.h"
#include "features/quake-movement/quakemove.h"
#include "features/quake-movement/computation/qphysics_compute.h"
#include "sbar.h"
#include "m_swap.h"
#include "m_png.h"
#include "gi.h"
#include "a_keys.h"
#include "a_artifacts.h"
#include "r_data/r_translate.h"
#include "cmdlib.h"
#include "d_net.h"
#include "d_event.h"
#include "p_acs.h"
#include "m_joy.h"
#include "mcp_bridge.h" // synthetic analog-axis injection anchor (no-op unless FUA_MCP_BRIDGE)
#include "farchive.h"
#include "r_renderer.h"
#include "r_data/colormaps.h"
// [BB] New #includes.
#include "network.h"
#include "chat.h"
#include "deathmatch.h"
#include "duel.h"
#include "team.h"
#include "a_doomglobal.h"
#include "sv_commands.h"
#include "features/net-replication/mapstate.h"
#include "medal.h"
#include "cl_demo.h"
#include "cl_main.h"
#include "cl_statistics.h"
#include "features/server-browser/browser.h"
#include "lastmanstanding.h"
#include "campaign.h"
#include "callvote.h"
#include "cooperative.h"
#include "invasion.h"
#include "st_hud.h"
#include "survival.h"
#include "announcer.h"
#include "p_acs.h"
#include "p_effect.h"
#include "p_lnspec.h"	// [Kaori-Chani] dSector_DoorCloseIn30, dSector_DoorRaiseIn5Mins
#include "cl_commands.h"
#include "possession.h"
#include "statnums.h"
#include "domination.h"
#include "win32/g15/g15.h"
#include "features/dynlights/dynlight.h"
#include "p_3dmidtex.h"
#include "a_lightning.h"
#include "po_man.h"
#include "voicechat.h"

#include <zlib.h>

#include "g_hub.h"
#include "features/telemetry/telemetry.h"
#include "features/blockmap-filter/cellarrays.h"   // [Doruk-Aksoy] zx::cells::Refresh
#include "computation/saveversion_compute.h"   // [rc4l] ComputeSaveVersionVerdict
#include "computation/savemapwad_compute.h"   // [Doruk-Aksoy] ComputeSaveMapWadMatches
#include "computation/mapangle_compute.h"   // [rc4l] ComputeMapThingAngle
#include "features/command-safety/computation/commandsafety_compute.h" // [rc4l] ComputeOwnExtension
#include "features/latency/latency.h"   // [rc4l] latency/ counters
#include "features/aimassist/aimassist.h"   // [Doruk-Aksoy] zx::aimassist::Apply
#include "mcp_bridge.h"   // [Doruk-Aksoy] MCP_HoldsPause
#include "features/mcp-bridge/computation/mcprpc_compute.h"   // [Doruk-Aksoy] zx::mcp::ComputeTiccmdSource
#include "features/decorate-uzdoom/classprops.h"   // [Doruk-Aksoy] LookScale
#include "features/gameinfo-movespeed/computation/movespeed_compute.h"   // [Doruk-Aksoy] ComputeTierMove, ComputeTurboThreshold
#include "features/acs-keyinput/keyinput.h"   // [Doruk-Aksoy] zx::keyinput::OfferEvent
#include "features/account-sessions/accountsessions.h"
#include "features/level-exit/levelexit.h"
#include "features/portals/portals.h"

static FRandom pr_dmspawn ("DMSpawn");
static FRandom pr_pspawn ("PlayerSpawn");

const int SAVEPICWIDTH = 216;
const int SAVEPICHEIGHT = 162;

bool	G_CheckDemoStatus (void);
void	G_ReadDemoTiccmd (ticcmd_t *cmd, int player);
void	G_WriteDemoTiccmd (ticcmd_t *cmd, int player, int buf);
// [BB] Added bGiveInventory and moved the declaration to g_game.h.
//void	G_PlayerReborn (int player);

void	G_DoNewGame (void);
void	G_DoSaveGame (bool okForQuicksave, FString filename, const char *description);
void	G_DoLoadGame (void);
void	G_DoPlayDemo (void);
void	G_DoCompleted (void);
void	G_DoVictory (void);
void	G_DoWorldDone (void);
void	G_DoAutoSave ();

void STAT_Write(FILE *file);
void STAT_Read(PNGHandle *png);

FIntCVar gameskill ("skill", 2, CVAR_SERVERINFO|CVAR_LATCH);
CVAR (Bool, chasedemo, false, 0);
CVAR (Bool, storesavepic, true, CVAR_ARCHIVE|CVAR_GLOBALCONFIG)
CVAR (Bool, longsavemessages, true, CVAR_ARCHIVE|CVAR_GLOBALCONFIG)
// [rc4l] A script cannot point saves elsewhere (features/command-safety).
CVAR (String, save_dir, "", CVAR_ARCHIVE|CVAR_GLOBALCONFIG|CVAR_NOSETBYACS);
// [rc4l] uzdoom@c339bb33c: freeze the clock across a save so the world does not advance
// while the snapshot is being written.
CVAR (Bool, cl_waitforsave, true, CVAR_ARCHIVE | CVAR_GLOBALCONFIG);
EXTERN_CVAR (Float, con_midtime);

// [rc4l] LAN-discovery tracing switch, defined in features/federated-server-registry/sv_serverregistry.cpp.
EXTERN_CVAR (Bool, fua_showlandiscovery)

// [BB]
EXTERN_CVAR (Int, vid_renderer)

// [BB]
FString GetEngineString ( )
{
	FString engine;
	engine.Format ( "%s (%s)", GAMESIG, ( vid_renderer ? "GL" : "Software" ) );
	return engine;
}

//==========================================================================
//
// CVAR displaynametags
//
// Selects whether to display name tags or not when changing weapons/items
//
//==========================================================================

// [BB] Changed default to 3 to be consistent with Zandronum's 1.x behavior.
CUSTOM_CVAR (Int, displaynametags, 3, CVAR_ARCHIVE)
{
	if (self < 0 || self > 3)
	{
		self = 0;
	}
}

CVAR(Int, nametagcolor, CR_GOLD, CVAR_ARCHIVE)


gameaction_t	gameaction;
gamestate_t 	gamestate = GS_STARTUP;

int 			paused;
bool 			sendpause;				// send a pause event next tic 
bool			sendsave;				// send a save event next tic 
bool			sendturn180;			// [RH] send a 180 degree turn next tic
bool 			usergame;				// ok to save / end game
bool			insave;					// Game is saving - used to block exit commands

bool			timingdemo; 			// if true, exit with report on completion 
bool 			nodrawers;				// for comparative timing purposes 
bool 			noblit; 				// for comparative timing purposes 

bool	 		viewactive;

player_t		players[MAXPLAYERS + 1];	// [EP] Add 1 slot for the DummyPlayer
bool			playeringame[MAXPLAYERS + 1];	// [EP] Add 1 slot for the DummyPlayer

int 			consoleplayer;			// player taking events
int 			gametic;

CVAR(Bool, demo_compress, true, CVAR_ARCHIVE|CVAR_GLOBALCONFIG);
// [rc4l] uzdoom@eceb37aa6
FString			newdemoname;
FString			newdemomap;
FString			demoname;
bool 			demorecording;
bool 			demoplayback;
bool			demonew;				// [RH] Only used around G_InitNew for demos
int				demover;
BYTE*			demobuffer;
BYTE*			demo_p;
BYTE*			democompspot;
BYTE*			demobodyspot;
size_t			maxdemosize;
BYTE*			zdemformend;			// end of FORM ZDEM chunk
BYTE*			zdembodyend;			// end of ZDEM BODY chunk
bool 			singledemo; 			// quit after playing a demo from cmdline 
 
bool 			precache = true;		// if true, load all graphics at start 
 
wbstartstruct_t wminfo; 				// parms for world map / intermission 
 
short			consistancy[MAXPLAYERS][BACKUPTICS];
 
 
#define MAXPLMOVE				(forwardmove[1]) 
 
// [Doruk-Aksoy] Raised to GAMEINFO's running moves (features/gameinfo-movespeed), so a mod's faster speeds are not a turbo cheat.
#define TURBOTHRESHOLD	(zx::movespeed::ComputeTurboThreshold(normforwardmove[1], normsidemove[1]))

// [rc4l] Extended to four tiers for features/quake-movement: walk, run, crouch-walk,
// crouch-run. The first two are the historic values untouched; only a Quake pawn can select
// tiers 2-3, so stock movement never reaches the new entries.
float	 		normforwardmove[4] = {0x19, 0x32, 0xD, 0x19};	// [RH] For setting turbo from console
float	 		normsidemove[4] = {0x18, 0x28, 0xC, 0x18};		// [RH] Ditto

fixed_t			forwardmove[4], sidemove[4];
fixed_t 		angleturn[4] = {640, 1280, 320, 320};		// + slow turn
fixed_t			flyspeed[2] = {1*256, 3*256};
int				lookspeed[2] = {450, 512};

#define SLOWTURNTICS	6 

// [BB] This is a new school port, so cl_run defaults to true.
CVAR (Bool,		cl_run,			true,	CVAR_GLOBALCONFIG|CVAR_ARCHIVE)		// Always run?
CVAR (Bool,		invertmouse,	false,	CVAR_GLOBALCONFIG|CVAR_ARCHIVE)		// Invert mouse look down/up?
// [BB] This is a new school port, so freelook defaults to true.
CVAR (Bool,		freelook,		true,	CVAR_GLOBALCONFIG|CVAR_ARCHIVE)		// Always mlook?
CVAR (Bool,		lookstrafe,		false,	CVAR_GLOBALCONFIG|CVAR_ARCHIVE)		// Always strafe with mouse?
CVAR (Float,	m_pitch,		1.f,	CVAR_GLOBALCONFIG|CVAR_ARCHIVE)		// Mouse speeds
CVAR (Float,	m_yaw,			1.f,	CVAR_GLOBALCONFIG|CVAR_ARCHIVE)
CVAR (Float,	m_forward,		1.f,	CVAR_GLOBALCONFIG|CVAR_ARCHIVE)
CVAR (Float,	m_side,			2.f,	CVAR_GLOBALCONFIG|CVAR_ARCHIVE)
// [AK] Added "cl_telespy", based on a feature from ZCC.
CVAR (Bool,		cl_telespy,		false,	CVAR_GLOBALCONFIG|CVAR_ARCHIVE)
 
int 			turnheld;								// for accelerative turning 
 
// mouse values are used once 
int 			mousex;
int 			mousey; 		

FString			savegamefile;
char			savedescription[SAVESTRINGSIZE];

// [RH] Name of screenshot file to generate (usually NULL)
FString			shotfile;

AActor* 		bodyque[BODYQUESIZE]; 
int 			bodyqueslot; 

// [AK] The player that a corpse in the same slot belonged to.
player_t		*bodyquePlayer[BODYQUESIZE];

void R_ExecuteSetViewSize (void);

FString savename;
FString BackupSaveName;

bool SendLand;
const AInventory *SendItemUse, *SendItemDrop;

// [AK] The weapon the consoleplayer was using last.
PClass *LastWeaponUsed = NULL, *LastWeaponUsedRespawn = NULL;

// [AK] The weapon the consoleplayer had selected upon respawning.
PClass *LastWeaponSelected = NULL;

// [BB] Shall the map be reset as soon as possible?
static	bool	g_bResetMap = false;

// [BC] How many ticks of the end level delay remain?
static	ULONG	g_ulEndLevelDelay = 0;

// [BC] How many ticks until we announce various messages?
static	ULONG	g_ulLevelIntroTicks = 0;

// [BB]
extern SDWORD g_sdwCheckCmd;

EXTERN_CVAR (Int, team)

// [RH] Allow turbo setting anytime during game
CUSTOM_CVAR (Float, turbo, 100.f, 0)
{
	// [BB] Limit CVAR turbo on clients to 100.
	// [TP] Unless sv_cheats is true.
	if ( ( NETWORK_GetState( ) == NETSTATE_CLIENT ) && ( sv_cheats == false ) && ( self > 100.f ) )
		self = 100.f;

	if (self < 10.f)
	{
		self = 10.f;
	}
	else if (self > 255.f)
	{
		self = 255.f;
	}
	else
	{
		// [rc4l] Four tiers now (features/quake-movement); the loop keeps turbo scaling all of them.
		for (int tier = 0; tier < 4; ++tier)
		{
			forwardmove[tier] = zx::movespeed::ComputeTierMove(normforwardmove[tier], self);
			sidemove[tier] = zx::movespeed::ComputeTierMove(normsidemove[tier], self);
		}
	}
}

CCMD (turnspeeds)
{
	if (argv.argc() == 1)
	{
		Printf ("Current turn speeds: %d %d %d %d\n", angleturn[0],
			angleturn[1], angleturn[2], angleturn[3]);
	}
	else
	{
		int i;

		for (i = 1; i <= 4 && i < argv.argc(); ++i)
		{
			angleturn[i-1] = atoi (argv[i]);
		}
		if (i <= 2)
		{
			angleturn[1] = angleturn[0] * 2;
		}
		if (i <= 3)
		{
			angleturn[2] = angleturn[0] / 2;
		}
		if (i <= 4)
		{
			angleturn[3] = angleturn[2];
		}
	}
}

CCMD (slot)
{
	// [BB] The server can't do this.
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		return;

	if (argv.argc() > 1)
	{
		int slot = atoi (argv[1]);

		if (slot < NUM_WEAPON_SLOTS)
		{
			SendItemUse = players[consoleplayer].weapons.Slots[slot].PickWeapon (&players[consoleplayer], 
				!(dmflags2 & DF2_DONTCHECKAMMO));
		}
	}
}

CCMD (centerview)
{
	// [BC] Only write this byte if we're recording a demo. Otherwise, just do it!
	if ( demorecording )
		Net_WriteByte (DEM_CENTERVIEW);
	else
	{
		Net_DoCommand( DEM_CENTERVIEW, NULL, consoleplayer );

		if ( CLIENTDEMO_IsRecording( ))
			CLIENTDEMO_WriteLocalCommand( CLD_LCMD_CENTERVIEW, NULL );
	}
}

CCMD(crouch)
{
	// [BB] The clients don't use any of the DEM stuff, so emulate the crouch toggling
	// by executing "+crouch" or "-crouch".
	if ( NETWORK_GetState( ) == NETSTATE_CLIENT )
	{
		if ( Button_Crouch.bDown )
			C_DoCommand ( "-crouch" );
		else
			C_DoCommand ( "+crouch" );
		return;
	}

	Net_WriteByte(DEM_CROUCH);
}

CCMD (land)
{
	// [BB] Landing is not allowed, so don't do anything.
	if ( zacompatflags & ZACOMPATF_NO_LAND )
		return;

	SendLand = true;
}

CCMD (pause)
{
	sendpause = true;
}

CCMD (turn180)
{
	sendturn180 = true;
}

// [BB] If possible use team starts in deathmatch game modes with teams, e.g. TDM, TLMS.
CVAR( Bool, sv_useteamstartsindm, false, CVAR_SERVERINFO | CVAR_GAMEPLAYSETTING )

// [BB] In cooperative game modes players are spawned at random player starts instead of the one designated for them.
CVAR( Bool, sv_randomcoopstarts, false, CVAR_SERVERINFO | CVAR_GAMEPLAYSETTING )

CCMD (weapnext)
{
	// [BB] No weapnext while playing a demo.
	if ( CLIENTDEMO_IsPlaying( ) == true )
	{
		Printf ( "You can't use weapnext during demo playback.\n" );
		return;
	}

	// [Zandronum] No weapnext when player is spectating or not alive.
	if (( players[consoleplayer].bSpectating ) || ( players[consoleplayer].playerstate != PST_LIVE ))
		return;

	// [RK] If player is holding a hellstone, don't allow to send the command.
	if ( players[consoleplayer].cheats2 & CF2_POSSESSIONARTIFACT )
		return;

	SendItemUse = players[consoleplayer].weapons.PickNextWeapon (&players[consoleplayer]);
 	// [BC] Option to display the name of the weapon being cycled to.
 	if ((displaynametags & 2) && StatusBar && SmallFont && SendItemUse)
 	{
 		StatusBar->AttachMessage(new DHUDMessageFadeOut(SmallFont, SendItemUse->GetTag(),
			1.5f, 0.90f, 0, 0, (EColorRange)*nametagcolor, 2.f, 0.35f), MAKE_ID( 'W', 'E', 'P', 'N' ));
 	}
}

CCMD (weapprev)
{
	// [BB] No weapprev while playing a demo.
	if ( CLIENTDEMO_IsPlaying( ) == true )
	{
		Printf ( "You can't use weapprev during demo playback.\n" );
		return;
	}

	// [Zandronum] No weapprev when player is spectating or not alive.
	if (( players[consoleplayer].bSpectating ) || ( players[consoleplayer].playerstate != PST_LIVE ))
		return;

	// [RK] If player is holding a hellstone, don't allow to send the command.
	if ( players[consoleplayer].cheats2 & CF2_POSSESSIONARTIFACT )
		return;

	SendItemUse = players[consoleplayer].weapons.PickPrevWeapon (&players[consoleplayer]);
 	// [BC] Option to display the name of the weapon being cycled to.
 	if ((displaynametags & 2) && StatusBar && SmallFont && SendItemUse)
 	{
 		StatusBar->AttachMessage(new DHUDMessageFadeOut(SmallFont, SendItemUse->GetTag(),
			1.5f, 0.90f, 0, 0, (EColorRange)*nametagcolor, 2.f, 0.35f), MAKE_ID( 'W', 'E', 'P', 'N' ));
 	}
}

// [AK] Swaps the player's weapon to the one they used before if possible.
CCMD (weapswap)
{
	player_t *player = &players[consoleplayer];

	// [AK] No weaplast while playing a demo.
	if ( CLIENTDEMO_IsPlaying( ) == true )
	{
		Printf ( "You can't use weapswap during demo playback.\n" );
		return;
	}

	// [Zandronum] No weapswap when player is spectating or not alive.
	if (( player->bSpectating ) || ( player->playerstate != PST_LIVE ))
		return;

	AWeapon *swapweapon = static_cast<AWeapon *>( player->mo->FindInventory( LastWeaponUsed ));

	// [AK] If the last weapon is invalid, just switch to the next weapon instead.
	if (( swapweapon == NULL ) ||
		( swapweapon == player->ReadyWeapon ) ||
		(( cl_noammoswitch == false ) && ( swapweapon->CheckAmmo( AWeapon::EitherFire, false ) == false )))
	{
		swapweapon = player->weapons.PickNextWeapon( player );
		LastWeaponUsed = NULL;
	}

	if ( swapweapon != player->ReadyWeapon )
	{
		SendItemUse = swapweapon;

		// [AK] Option to display the name of the weapon being switched to.
 		if (( displaynametags & 2 ) && StatusBar && SmallFont )
 		{
 			StatusBar->AttachMessage( new DHUDMessageFadeOut( SmallFont, SendItemUse->GetTag( ),
				1.5f, 0.90f, 0, 0, (EColorRange)*nametagcolor, 2.f, 0.35f ), MAKE_ID( 'W', 'E', 'P', 'N' ));
 		}
	}
}

CCMD (invnext)
{
	AInventory *next;

	if (who == NULL)
		return;

	if (who->InvSel != NULL)
	{
		if ((next = who->InvSel->NextInv()) != NULL)
		{
			who->InvSel = next;
		}
		else
		{
			// Select the first item in the inventory
			if (!(who->Inventory->ItemFlags & IF_INVBAR))
			{
				who->InvSel = who->Inventory->NextInv();
			}
			else
			{
				who->InvSel = who->Inventory;
			}
		}
		if ((displaynametags & 1) && StatusBar && SmallFont && who->InvSel)
			StatusBar->AttachMessage (new DHUDMessageFadeOut (SmallFont, who->InvSel->GetTag(), 
			1.5f, 0.80f, 0, 0, (EColorRange)*nametagcolor, 2.f, 0.35f), MAKE_ID('S','I','N','V'));
	}
	who->player->inventorytics = 5*TICRATE;
}

CCMD (invprev)
{
	AInventory *item, *newitem;

	if (who == NULL)
		return;

	if (who->InvSel != NULL)
	{
		if ((item = who->InvSel->PrevInv()) != NULL)
		{
			who->InvSel = item;
		}
		else
		{
			// Select the last item in the inventory
			item = who->InvSel;
			while ((newitem = item->NextInv()) != NULL)
			{
				item = newitem;
			}
			who->InvSel = item;
		}
		if ((displaynametags & 1) && StatusBar && SmallFont && who->InvSel)
			StatusBar->AttachMessage (new DHUDMessageFadeOut (SmallFont, who->InvSel->GetTag(), 
			1.5f, 0.80f, 0, 0, (EColorRange)*nametagcolor, 2.f, 0.35f), MAKE_ID('S','I','N','V'));
	}
	who->player->inventorytics = 5*TICRATE;
}

CCMD (invuseall)
{
	SendItemUse = (const AInventory *)1;
}

CCMD (invuse)
{
	if (players[consoleplayer].inventorytics == 0)
	{
		if (players[consoleplayer].mo) SendItemUse = players[consoleplayer].mo->InvSel;
	}
	players[consoleplayer].inventorytics = 0;
}

CCMD(invquery)
{
	AInventory *inv = players[consoleplayer].mo->InvSel;
	if (inv != NULL)
	{
		Printf(PRINT_HIGH, "%s (%dx)\n", inv->GetTag(), inv->Amount);
	}
}

CCMD (use)
{
	if (argv.argc() > 1 && who != NULL)
	{
		SendItemUse = who->FindInventory (PClass::FindClass (argv[1]));
	}
}

CCMD (invdrop)
{
	// [BB/BC] If we are a client, we have to bypass the way ZDoom handles the item usage.
	if( NETWORK_GetState( ) == NETSTATE_CLIENT )
		CLIENTCOMMANDS_RequestInventoryDrop( players[consoleplayer].mo->InvSel );
	else
		if (players[consoleplayer].mo) SendItemDrop = players[consoleplayer].mo->InvSel;
}

CCMD (weapdrop)
{
	// [BB/BC] If we are a client, we have to bypass the way ZDoom handles the item usage.
	if( NETWORK_GetState( ) == NETSTATE_CLIENT )
		CLIENTCOMMANDS_RequestInventoryDrop( players[consoleplayer].ReadyWeapon );
	else
		SendItemDrop = players[consoleplayer].ReadyWeapon;
}

CCMD (drop)
{
	// [BB/BC] If we are a client, we have to bypass the way ZDoom handles the item usage.
	if( NETWORK_GetState( ) == NETSTATE_CLIENT )
	{
		if (argv.argc() > 1 && who != NULL)
		{
			CLIENTCOMMANDS_RequestInventoryDrop( who->FindInventory (PClass::FindClass (argv[1])) );
		}
	}
	else
	{
		if (argv.argc() > 1 && who != NULL)
		{
			SendItemDrop = who->FindInventory (PClass::FindClass (argv[1]));
		}
	}
}

const PClass *GetFlechetteType(AActor *other);

CCMD (useflechette)
{ // Select from one of arti_poisonbag1-3, whichever the player has
	static const ENamedName bagnames[3] =
	{
		NAME_ArtiPoisonBag1,
		NAME_ArtiPoisonBag2,
		NAME_ArtiPoisonBag3
	};

	if (who == NULL)
		return;

	const PClass *type = GetFlechetteType(who);
	if (type != NULL)
	{
		AInventory *item;
		if ( (item = who->FindInventory (type) ))
		{
			SendItemUse = item;
			return;
		}
	}

	// The default flechette could not be found. Try all 3 types then.
	for (int j = 0; j < 3; ++j)
	{
		AInventory *item;
		if ( (item = who->FindInventory (bagnames[j])) )
		{
			SendItemUse = item;
			break;
		}
	}
}

CCMD (select)
{
	// [BB] The server can't do this.
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		return;

	if (argv.argc() > 1)
	{
		AInventory *item = who->FindInventory (PClass::FindClass (argv[1]));
		if (item != NULL)
		{
			who->InvSel = item;
		}
	}
	who->player->inventorytics = 5*TICRATE;
}

static inline int joyint(double val)
{
	if (val >= 0)
	{
		return int(ceil(val));
	}
	else
	{
		return int(floor(val));
	}
}

//
// G_BuildTiccmd
// Builds a ticcmd from all of the available inputs
// or reads it from the demo buffer.
// If recording a demo, write it out
//
static bool G_ControlsTurned ();
void G_BuildTiccmd (ticcmd_t *cmd)
{
	// [rc4l] features/latency: this tic carries every input taken before it.
	zx::latency::NoteTicBuilt();
	int 		strafe;
	int 		speed;
	int 		forward;
	int 		side;
	int			fly;

	ticcmd_t	*base;

	base = I_BaseTiccmd (); 			// empty, or external driver
	*cmd = *base;

	cmd->consistancy = consistancy[consoleplayer][(maketic/ticdup)%BACKUPTICS];

	strafe = Button_Strafe.bDown;
	// [rc4l] features/quake-movement: a Quake pawn selects one of FOUR tiers (walk, run,
	// crouch-walk, crouch-run) so Player.ForwardMove/SideMove entries 3 and 4 become
	// reachable. Gated on MvType: a stock pawn keeps exactly the two tiers it always had,
	// because its crouch slowdown already comes from crouchfactor in P_MovePlayer_Doom and
	// applying a tier as well would slow it twice.
	const bool running = ( Button_Speed.bDown ^ (int)cl_run ) != 0;
	if (zx::quakemove::UsesQuakeMovement (players[consoleplayer].mo))
	{
		const bool crouching = Button_Crouch.bDown
			&& players[consoleplayer].CanCrouch() && level.IsCrouchingAllowed();
		speed = zx::quakemove::QWalkCrouchTier (running, crouching);
	}
	else
	{
		speed = running ? 1 : 0;
	}

	forward = side = fly = 0;

	// [RH] only use two stage accelerative turning on the keyboard
	//		and not the joystick, since we treat the joystick as
	//		the analog device it is.
	if (Button_Left.bDown || Button_Right.bDown)
		turnheld += ticdup;
	else
		turnheld = 0;

	// let movement keys cancel each other out
	if (strafe)
	{
		if (Button_Right.bDown)
			side += (int)(sidemove[speed]);
		if (Button_Left.bDown)
			side -= (int)(sidemove[speed]);
	}
	else
	{
		int tspeed = speed;

		if (turnheld < SLOWTURNTICS)
			tspeed += 2;		// slow turn
		
		if (Button_Right.bDown)
		{
			G_AddViewAngle ((int)(angleturn[tspeed]));
		}
		if (Button_Left.bDown)
		{
			G_AddViewAngle ((int)(-angleturn[tspeed]));
		}
	}

	if (Button_LookUp.bDown)
	{
		G_AddViewPitch (lookspeed[speed]);
	}
	if (Button_LookDown.bDown)
	{
		G_AddViewPitch (-lookspeed[speed]);
	}

	if (Button_MoveUp.bDown)
		fly += (int)(flyspeed[speed]);
	if (Button_MoveDown.bDown)
		fly -= (int)(flyspeed[speed]);

	if (Button_Klook.bDown)
	{
		if (Button_Forward.bDown)
			G_AddViewPitch (lookspeed[speed]);
		if (Button_Back.bDown)
			G_AddViewPitch (-lookspeed[speed]);
	}
	else
	{
		if (Button_Forward.bDown)
			forward += (int)(forwardmove[speed]);
		if (Button_Back.bDown)
			forward -= (int)(forwardmove[speed]);
	}

	if (Button_MoveRight.bDown)
		side += (int)(sidemove[speed]);
	if (Button_MoveLeft.bDown)
		side -= (int)(sidemove[speed]);

	// buttons
	if (Button_Attack.bDown)		cmd->ucmd.buttons |= BT_ATTACK;
	if (Button_AltAttack.bDown)		cmd->ucmd.buttons |= BT_ALTATTACK;
	if (Button_Use.bDown)			cmd->ucmd.buttons |= BT_USE;
	if (Button_Jump.bDown)			cmd->ucmd.buttons |= BT_JUMP;
	if (Button_Crouch.bDown)		cmd->ucmd.buttons |= BT_CROUCH;
	if (Button_Zoom.bDown)			cmd->ucmd.buttons |= BT_ZOOM;
	if (Button_Reload.bDown)		cmd->ucmd.buttons |= BT_RELOAD;

	if (Button_User1.bDown)			cmd->ucmd.buttons |= BT_USER1;
	if (Button_User2.bDown)			cmd->ucmd.buttons |= BT_USER2;
	if (Button_User3.bDown)			cmd->ucmd.buttons |= BT_USER3;
	if (Button_User4.bDown)			cmd->ucmd.buttons |= BT_USER4;

	// [rc4l] features/quake-movement: for a Quake pawn, BT_SPEED means "is running", not "+speed is
	// held". The Quake move tier is picked from this bit on the SERVER, which cannot see cl_run --
	// so with the default cl_run 1 and no +speed held, the bit was clear while the player was in
	// fact running, and the pawn accelerated toward walking speed. Gated on MvType so stock pawns
	// keep the vanilla meaning of the bit exactly.
	if (zx::quakemove::UsesQuakeMovement (players[consoleplayer].mo)
		? (Button_Speed.bDown ^ (int)cl_run) != 0
		: Button_Speed.bDown)		cmd->ucmd.buttons |= BT_SPEED;
	if (Button_Strafe.bDown)		cmd->ucmd.buttons |= BT_STRAFE;
	if (Button_MoveRight.bDown)		cmd->ucmd.buttons |= BT_MOVERIGHT;
	if (Button_MoveLeft.bDown)		cmd->ucmd.buttons |= BT_MOVELEFT;
	if (Button_LookDown.bDown)		cmd->ucmd.buttons |= BT_LOOKDOWN;
	if (Button_LookUp.bDown)		cmd->ucmd.buttons |= BT_LOOKUP;
	if (Button_Back.bDown)			cmd->ucmd.buttons |= BT_BACK;
	if (Button_Forward.bDown)		cmd->ucmd.buttons |= BT_FORWARD;
	if (Button_Right.bDown)			cmd->ucmd.buttons |= BT_RIGHT;
	if (Button_Left.bDown)			cmd->ucmd.buttons |= BT_LEFT;
	if (Button_MoveDown.bDown)		cmd->ucmd.buttons |= BT_MOVEDOWN;
	if (Button_MoveUp.bDown)		cmd->ucmd.buttons |= BT_MOVEUP;
	if (Button_ShowScores.bDown)	cmd->ucmd.buttons |= BT_SHOWSCORES;

	// Handle joysticks/game controllers.
	float joyaxes[NUM_JOYAXIS];

	I_GetAxes(joyaxes);
	MCP_RPC_OverrideAxes(joyaxes); // bridge synthetic sticks (no-op in release; anchor byte-identical)

	// [Leo] Clamp JOYAXIS_Side.
	joyaxes[JOYAXIS_Side] = clamp<float>(joyaxes[JOYAXIS_Side], -1.f, 1.f);

	// Remap some axes depending on button state.
	if (Button_Strafe.bDown || (Button_Mlook.bDown && lookstrafe))
	{
		joyaxes[JOYAXIS_Side] = joyaxes[JOYAXIS_Yaw];
		joyaxes[JOYAXIS_Yaw] = 0;
	}
	if (Button_Mlook.bDown)
	{
		joyaxes[JOYAXIS_Pitch] = joyaxes[JOYAXIS_Forward];
		joyaxes[JOYAXIS_Forward] = 0;
	}

	if (joyaxes[JOYAXIS_Pitch] != 0)
	{
		G_AddViewPitch(joyint(joyaxes[JOYAXIS_Pitch] * 2048));
	}
	if (joyaxes[JOYAXIS_Yaw] != 0)
	{
		G_AddViewAngle(joyint(-1280 * joyaxes[JOYAXIS_Yaw]));
	}

	side -= joyint((double)(double(sidemove[speed]) * double(joyaxes[JOYAXIS_Side])));
	forward += joyint((double)(double(joyaxes[JOYAXIS_Forward]) * double(forwardmove[speed])));
	fly += joyint(joyaxes[JOYAXIS_Up] * 2048);

	// Handle mice.
	if (!Button_Mlook.bDown && !freelook)
	{
		forward += (int)((float)mousey * m_forward);
	}

	cmd->ucmd.pitch = LocalViewPitch >> 16;

	if (SendLand)
	{
		SendLand = false;
		fly = -32768;
	}

	if (strafe || lookstrafe)
		side += (int)((float)mousex * m_side);

	mousex = mousey = 0;

	// [MGOOOOOO] features/reverse-gravity: on an upside-down view, strafing to the screen's right is the world's left.
	side = (int)zx::reversegravity::ComputeBodyAxis (G_ControlsTurned (), side);

	// Build command.
	if (forward > MAXPLMOVE)
		forward = (int)(MAXPLMOVE);
	else if (forward < -MAXPLMOVE)
		forward = (int)(-MAXPLMOVE);
	if (side > MAXPLMOVE)
		side = (int)(MAXPLMOVE);
	else if (side < -MAXPLMOVE)
		side = (int)(-MAXPLMOVE);

	cmd->ucmd.forwardmove += forward;
	cmd->ucmd.sidemove += side;
	cmd->ucmd.yaw = LocalViewAngle >> 16;
	cmd->ucmd.upmove = fly;
	LocalViewAngle = 0;
	LocalViewPitch = 0;

	// special buttons
	if (sendturn180)
	{
		sendturn180 = false;
		cmd->ucmd.buttons |= BT_TURN180;
	}
	if (sendpause)
	{
		sendpause = false;
		Net_WriteByte (DEM_PAUSE);
	}
	if (sendsave)
	{
		sendsave = false;
		Net_WriteByte (DEM_SAVEGAME);
		Net_WriteString (savegamefile);
		Net_WriteString (savedescription);
		savegamefile = "";
	}
	// [TP] Don't do this in client mode
	if ( NETWORK_InClientMode() == false )
	{
		if (SendItemUse == (const AInventory *)1)
		{
			Net_WriteByte (DEM_INVUSEALL);
			SendItemUse = NULL;
		}
		else if (SendItemUse != NULL)
		{
			Net_WriteByte (DEM_INVUSE);
			Net_WriteLong (SendItemUse->InventoryID);
			SendItemUse = NULL;
		}
	}
	if (SendItemDrop != NULL)
	{
		Net_WriteByte (DEM_INVDROP);
		Net_WriteLong (SendItemDrop->InventoryID);
		SendItemDrop = NULL;
	}

	cmd->ucmd.forwardmove <<= 8;
	cmd->ucmd.sidemove <<= 8;

	if (cmd->ucmd.sidemove > ( sidemove[1] << 8 ) || cmd->ucmd.sidemove < - ( sidemove[1] << 8 ) ) //[Hyp] Lock client's turning to zero when speed is above sr40
		cmd->ucmd.yaw = 0;

	// [BB] The client calculates a checksum of the ticcmd just built. This
	// should allow us to detect if the ticcmd is manipulated later.
	if ( NETWORK_GetState( ) == NETSTATE_CLIENT )
		g_sdwCheckCmd = NETWORK_Check ( cmd );
}

//[Graf Zahl] This really helps if the mouse update rate can't be increased!
CVAR (Bool,		smooth_mouse,	false,	CVAR_GLOBALCONFIG|CVAR_ARCHIVE)

// [rc4l] features/handoff: what turning reads of the console player, live in the handoff and from the render copy beside a running tic, where a mouse move still turns the view.
struct G_TurnPlayer { bool armed; float fovScale; float lookScale; bool spectating; bool freelook; bool turned; };
static G_TurnPlayer G_TurnPlayerNow ()
{
	G_TurnPlayer t;
	if (zx::handoff::TicInFlight ())
	{
		const zx::gamecopy::PlayerRecord *const p = zx::gamecopy::Player (consoleplayer);
		t.armed = p != NULL && p->playerstate != PST_DEAD && p->hasWeapon;
		t.fovScale = t.armed ? p->weaponFOVScale : 0.f;
		t.lookScale = t.armed && p->weaponType != NULL ? zx::decorateuzdoom::LookScale (p->weaponType) : 0.f;
		t.spectating = p != NULL && p->bSpectating;
		// [rc4l] FLevelLocals::IsFreelookAllowed on the copy's flags, dmflags being the main thread's.
		t.freelook = (dmflags & DF_NO_FREELOOK) ? false : (dmflags & DF_YES_FREELOOK) ? true : !(zx::gamecopy::Level ().flags & LEVEL_FREELOOK_NO);
		const zx::gamecopy::ActorRecord *const body = p != NULL ? zx::gamecopy::Record (p->mo) : NULL;
		t.turned = zx::reversegravity::ViewTurned (body != NULL && body->reversed);
		return t;
	}
	player_t &p = players[consoleplayer];
	t.armed = p.playerstate != PST_DEAD && p.ReadyWeapon != NULL;
	t.fovScale = t.armed ? p.ReadyWeapon->FOVScale : 0.f;
	t.lookScale = t.armed ? zx::decorateuzdoom::LookScale (p.ReadyWeapon->GetClass ()) : 0.f;
	t.spectating = p.bSpectating;
	t.freelook = level.IsFreelookAllowed ();
	t.turned = zx::reversegravity::ViewTurned (p.mo != NULL && zx::reversegravity::Reversed (p.mo));
	return t;
}

// [MGOOOOOO] features/reverse-gravity: whether the console player's turning, looking and strafing are turned to its upside-down view.
static bool G_ControlsTurned ()
{
	return G_TurnPlayerNow ().turned;
}

void G_AddViewPitch (int look, bool mouse)
{
	if (gamestate == GS_TITLELEVEL)
	{
		return;
	}
	const G_TurnPlayer turner = G_TurnPlayerNow ();
	look = zx::decorateuzdoom::ComputeLookAdjust (look << 16, turner.armed, turner.fovScale, turner.lookScale);
	// [MGOOOOOO] features/reverse-gravity: on an upside-down view, looking to the screen's top is looking down the world.
	look = (int)zx::reversegravity::ComputeBodyAxis (turner.turned, look);
	// [BB] Allow spectators to freelook no matter what. Note: This probably causes some
	// sky rendering errors in software mode.
	if (!turner.freelook && ( turner.spectating == false ) && ( CLIENTDEMO_IsInFreeSpectateMode() == false ))
	{
		LocalViewPitch = 0;
	}
	else if (look > 0)
	{
		// Avoid overflowing
		if (LocalViewPitch > INT_MAX - look)
		{
			LocalViewPitch = 0x78000000;
		}
		else
		{
			LocalViewPitch = MIN(LocalViewPitch + look, 0x78000000);
		}
	}
	else if (look < 0)
	{
		// Avoid overflowing
		if (LocalViewPitch < INT_MIN - look)
		{
			LocalViewPitch = -0x78000000;
		}
		else
		{
			LocalViewPitch = MAX(LocalViewPitch + look, -0x78000000);
		}
	}
	if (look != 0)
	{
		LocalKeyboardTurner = (!mouse || smooth_mouse);
	}
}

void G_AddViewAngle (int yaw, bool mouse)
{
	if (gamestate == GS_TITLELEVEL)
	{
		return;
	}
	const G_TurnPlayer turner = G_TurnPlayerNow ();
	yaw = zx::decorateuzdoom::ComputeLookAdjust (yaw << 16, turner.armed, turner.fovScale, turner.lookScale);
	// [MGOOOOOO] features/reverse-gravity: on an upside-down view, turning to the screen's right turns the world's left.
	yaw = (int)zx::reversegravity::ComputeBodyAxis (turner.turned, yaw);
	LocalViewAngle -= yaw;
	if (yaw != 0)
	{
		LocalKeyboardTurner = (!mouse || smooth_mouse);
	}
}

EXTERN_CVAR( Bool, sv_cheats );


// [AK] Modified SPY_CANCEL in order to fit player numbers for "spyto".
enum {
	SPY_CANCEL = -4,
	SPY_NEXT,
	SPY_PREV,
	SPY_CARRIER, // [AK]
};

// [RH] Spy mode has been separated into two console commands.
//		One goes forward; the other goes backward.
static void ChangeSpy (int changespy)
{
	// If you're not in a level, then you can't spy.
	if (gamestate != GS_LEVEL)
	{
		return;
	}

	// If not viewing through a player, return your eyes to your own head.
	// [MGOOOOOO] features/net-snapshot: a dead player's head stands for that player.
	const int seen = zx::netsnapshot::PlayerSeenFrom(players[consoleplayer].camera);
	if (seen < 0)
	{
		// When watching demos, you will just have to wait until your player
		// has done this for you, since it could desync otherwise.
		if (!demoplayback)
		{
			// [BB] The client doesn't use the DEM stuff.
			if ( NETWORK_InClientMode() )
				players[consoleplayer].camera = players[consoleplayer].mo;
			else
				Net_WriteByte(DEM_REVERTCAMERA);
		}
		return;
	}

	// We may not be allowed to spy on anyone.
	// [SP] Ignore this condition if playing demo or spectating.
	if ( (dmflags2 & DF2_DISALLOW_SPYING) && ( CLIENTDEMO_IsPlaying( ) == false ) &&
		( players[consoleplayer].bSpectating == false ))
		return;

	// [BC] Check a wide array of conditions to see if this is legal.
	if (( demoplayback == false ) && ( CLIENTDEMO_IsPlaying( ) == false ) &&
		( players[consoleplayer].bSpectating == false ) &&
		( NETWORK_GetState( ) == NETSTATE_CLIENT ) &&
		(( GAMEMODE_GetCurrentFlags( ) & ( GMF_COOPERATIVE | GMF_PLAYERSONTEAMS )) == false ) &&
		( sv_cheats == false ))
	{
		return;
	}

	// Otherwise, cycle to the next player.
	int pnum = consoleplayer;
	if (changespy != SPY_CANCEL) 
	{
		player_t *player = &players[seen];
		pnum = seen;

		// [AK] Also cycle to the next player if we're using SPY_CARRIER, and get the original player
		// we're spying on when we use this CCMD.
		int step = (( changespy == SPY_NEXT ) || ( changespy == SPY_CARRIER )) ? 1 : -1;
		int originalplayer = player - players;

		// [SP] Let's ignore special LMS settigns if we're playing a demo. Otherwise, we need to enforce
		// LMS rules for spectators using spy.
		if (( CLIENTDEMO_IsPlaying( ) == false ) && (( lmsspectatorsettings & LMS_SPF_VIEW ) == false ))
		{
			// [BC] Don't allow spynext in LMS when the spectator settings forbid it.
			if (( lastmanstanding ) || (( teamlms ) && (( players[consoleplayer].bOnTeam == false ) ||
				( PLAYER_IsTrueSpectator( &players[consoleplayer] )))))
			{
				G_FinishChangeSpy( consoleplayer, false );
				return;
			}
		}

		do
		{
			bool bFoundValidPlayer = true;

			// [AK] If we're using "spyto", switch to the player we want to spy on.
			pnum = ( changespy >= 0 ) ? changespy : ( pnum + step );
			pnum &= MAXPLAYERS-1;

			// [AK] Don't pick this player if they're invalid or spectating.
			if (( playeringame[pnum] == false ) || ( players[pnum].bSpectating ) || ( players[pnum].mo == NULL ))
				bFoundValidPlayer = false;		
			// [AK] Also don't pick them if they're not carrying any game mode items, and we want to spy on the carrier(s).
			else if (( changespy == SPY_CARRIER ) && ( GAMEMODE_IsPlayerCarryingGameModeItem( &players[pnum] ) == false ))
				bFoundValidPlayer = false;
			// [AK] Also don't pick them if they're not a teammate. 
			else if (( PLAYER_IsTrueSpectator( &players[consoleplayer] ) == false ) && ( players[pnum].mo->IsTeammate( players[consoleplayer].mo ) == false ))
			{
				if ( CLIENTDEMO_IsPlaying( ) == false )
				{
					// [AK] We're allowed to spy on enemy players in singleplayer games, but only in game modes that don't support teams.
					if (( NETWORK_GetState( ) == NETSTATE_CLIENT ) || ( GAMEMODE_GetCurrentFlags( ) & GMF_PLAYERSONTEAMS ))
					{
						// [AK] We can still spy on enemy players as a dead spectator if LMS_SPF_VIEW is enabled.
						if (( players[consoleplayer].bDeadSpectator == false ) || ( lmsspectatorsettings & LMS_SPF_VIEW ) == false )
							bFoundValidPlayer = false;
					}
				}
			}

			if ( bFoundValidPlayer )
				break;

			// [AK] We couldn't change the view using "spyto" so don't do anything.
			if ( changespy >= 0 )
				return;

		// [AK] If we're using SPY_CARRIER, return to the player we were spying on if we couldn't change the view.
		} while (( changespy != SPY_CARRIER && pnum != consoleplayer ) || ( changespy == SPY_CARRIER && pnum != originalplayer ));
	}

	// [BC] When we're all done, put the camera in the display player's body, etc.
	G_FinishChangeSpy( pnum, false );
}

// [BC] Split this out of ChangeSpy() so it can be called from within that function.
// [AK] Made this function accessible outside of g_game.cpp for LS_ChangeCamera.
void G_FinishChangeSpy (const int pnum, const bool fromLineSpecial)
{
	// [AK] Sanity check to ensure the player is valid.
	if (( PLAYER_IsValidPlayer( pnum ) == false ) || ( players[pnum].mo == nullptr ))
		return;

	// [AK] Added this pointer to make the code below more readable.
	player_t *const localPlayer = &players[consoleplayer];

	// [AK] Handling cl_telespy and changing the local player's camera should only
	// be done when this wasn't triggered by LS_ChangeCamera. The line special already
	// changes the player's camera.
	if ( fromLineSpecial == false )
	{
		if (( cl_telespy ) && ( pnum == consoleplayer ) && ( localPlayer->bSpectating ))
		{
			if (( localPlayer->camera ) && ( localPlayer->camera != localPlayer->mo ))
			{
				P_TeleportMove( localPlayer->mo, localPlayer->camera->x, localPlayer->camera->y, localPlayer->camera->z, false );

				localPlayer->mo->angle = localPlayer->camera->angle;
				localPlayer->mo->pitch = localPlayer->camera->pitch;
			}
		}

		localPlayer->camera = zx::netsnapshot::SeenFrom(pnum);	// [MGOOOOOO] their head where their body let go of them

		// [AK] Spying on another player without the line special disables this bit.
		localPlayer->cheats &= ~CF_REVERTPLEASE;
	}

	S_UpdateSounds(localPlayer->camera);
	StatusBar->AttachToPlayer (&players[pnum]);

	// [AK] If we're using the free chasecam, reset the orientation so that it's facing
	// in the same direction of whoever we're spying.
	FreeChasecam::Reset( );

	// [TP] Rebuild translations if we're overriding player colors, they
	// may very likely have changed by now.
	if ( D_ShouldOverridePlayerColors() )
		D_UpdatePlayerColors( MAXPLAYERS );

	// [BC] We really no longer need to do this since we have a message
	// that says "FOLLOWING - xxx" on the status bar.
/*
	if (demoplayback || ( NETWORK_GetState( ) != NETSTATE_SINGLE ))
	{
		StatusBar->ShowPlayerName ();
	}
*/

	// [BC] If we're a client, tell the server that we're switching our displayplayer.
	if ( NETWORK_GetState( ) == NETSTATE_CLIENT )
		CLIENTCOMMANDS_ChangeDisplayPlayer( pnum );

	// [BC] Also, refresh the HUD since the display player is changing.
	HUD_ShouldRefreshBeforeRendering( );
}

CCMD (spynext)
{
	// [BB] The server can't use this.
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
	{
		Printf ( "CCMD spynext can't be used on the server\n" );
		return;
	}

	// allow spy mode changes even during the demo
	ChangeSpy (SPY_NEXT);
}

CCMD (spyprev)
{
	// [BB] The server can't use this.
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
	{
		Printf ( "CCMD spyprev can't be used on the server\n" );
		return;
	}

	// allow spy mode changes even during the demo
	ChangeSpy (SPY_PREV);
}

CCMD (spycancel)
{
	// allow spy mode changes even during the demo
	ChangeSpy (SPY_CANCEL);
}

// [AK] Spy on a player by entering their name.
CCMD (spyto)
{
	// [BB] The server can't use this.
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
	{
		Printf ( "CCMD spyto can't be used on the server\n" );
		return;
	}

	if ( argv.argc( ) < 2 )
	{
		Printf ( "Usage: spyto <player name>\n" );
		return;
	}

	int player = SERVER_GetPlayerIndexFromName( argv[1], true, true );

	// [AK] Make sure the player exists.
	if ( player == MAXPLAYERS )
	{
		Printf( "There isn't a player named %s" TEXTCOLOR_NORMAL ".\n", argv[1] );
		return;
	}

	// allow spy mode changes even during the demo
	ChangeSpy ( player != consoleplayer ? player : static_cast<int>( SPY_CANCEL ));
}

// [AK] Spy on a player by passing their number.
CCMD (spyto_idx)
{
	int playerIndex = 0;

	// [BB] The server can't use this.
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
	{
		Printf ( "CCMD spyto_idx can't be used on the server\n" );
		return;
	}

	if ( argv.argc( ) < 2 )
	{
		Printf ( "Usage: spyto_idx <player number>\n" );
		return;
	}

	// allow spy mode changes even during the demo
	if ( argv.SafeGetNumber( 1, playerIndex ))
	{
		playerIndex = clamp<int>( playerIndex, 0, MAXPLAYERS - 1 );
		ChangeSpy ( playerIndex != consoleplayer ? playerIndex : SPY_CANCEL );
	}
}

// [AK] Spy on players carrying gamemode-specific items, particularly useful for streamers.
CCMD (spycarrier)
{
	// [BB] The server can't use this.
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
	{
		Printf ( "CCMD spycarrier can't be used on the server\n" );
		return;
	}

	// allow spy mode changes even during the demo
	ChangeSpy (SPY_CARRIER);
}

// [TP]
enum { JOINMENUKEY_Space, JOINMENUKEY_Enter };
CVAR( Int, joinmenukey, JOINMENUKEY_Space, CVAR_ARCHIVE );

int G_GetJoinMenuKey()
{
	switch ( joinmenukey )
	{
	default:
	case JOINMENUKEY_Space:
		return KEY_SPACE;

	case JOINMENUKEY_Enter:
		return KEY_ENTER;
	}
}

const char* G_DescribeJoinMenuKey()
{
	const char* names[] = { "Space", "Enter" };
	if ( static_cast<unsigned>( joinmenukey ) < countof( names ))
		return names[joinmenukey];
	else
		return names[0];
}

//
// G_Responder
// Get info needed to make ticcmd_ts for the players.
//
bool G_Responder (event_t *ev)
{
	// any other key pops up menu if in demos
	// [RH] But only if the key isn't bound to a "special" command
	// [BB] We explicitly don't check if a client side demo is played to allow binding demo_pause, etc..
	if (gameaction == ga_nothing && 
		(demoplayback || gamestate == GS_DEMOSCREEN || gamestate == GS_TITLELEVEL))
	{
		const char *cmd = Bindings.GetBind (ev->data1);

		if (ev->type == EV_KeyDown)
		{

			if (!cmd || (
				strnicmp (cmd, "menu_", 5) &&
				stricmp (cmd, "toggleconsole") &&
				stricmp (cmd, "sizeup") &&
				stricmp (cmd, "sizedown") &&
				stricmp (cmd, "togglemap") &&
				stricmp (cmd, "spynext") &&
				stricmp (cmd, "spyprev") &&
				stricmp (cmd, "chase") &&
				stricmp (cmd, "+showscores") &&
				stricmp (cmd, "bumpgamma") &&
				stricmp (cmd, "screenshot")))
			{
				M_StartControlPanel(true);
				M_SetMenu(NAME_Mainmenu, -1);
				return true;
			}
			else
			{
				return C_DoKey (ev, &Bindings, &DoubleBindings);
			}
		}
		if (cmd && cmd[0] == '+')
			return C_DoKey (ev, &Bindings, &DoubleBindings);

		return false;
	}

	// Handle chat input at the level and intermission screens.
	if ( gamestate == GS_LEVEL || gamestate == GS_INTERMISSION )
	{
		if ( CHAT_Input( ev )) 
			return ( true );

		// [RC] If the player hits the spacebar, and they aren't in the game, ask them if they'd like to join.
		// [BB] This "eats" the key, therefore we must return true here.
		if ( ( ev->type == EV_KeyDown ) && ( ev->data1 == G_GetJoinMenuKey() ) && players[consoleplayer].bSpectating )
		{
			C_DoCommand( "menu_join" );
			return true;
		}
	}

	// [Doruk-Aksoy] features/acs-keyinput: CLIENTSIDE scripts see every key, and keys they capture never reach the bindings.
	if (zx::keyinput::OfferEvent(ev))
		return true;

	if (gamestate == GS_LEVEL)
	{
		// Player function ate it.
		if ( PLAYER_Responder( ev ))
			return ( true );

		if (ST_Responder (ev))
			return true;		// status window ate it
		if (!viewactive && AM_Responder (ev, false))
			return true;		// automap ate it
	}
	else if (gamestate == GS_FINALE)
	{
		if (F_Responder (ev))
			return true;		// finale ate the event
	}

	switch (ev->type)
	{
	case EV_KeyDown:
		if (C_DoKey (ev, &Bindings, &DoubleBindings))
			return true;
		break;

	case EV_KeyUp:
		C_DoKey (ev, &Bindings, &DoubleBindings);
		break;

	// [RH] mouse buttons are sent as key up/down events
	case EV_Mouse: 
		mousex = (int)(ev->x * mouse_sensitivity);
		mousey = (int)(ev->y * mouse_sensitivity);
		break;
	}

	// [RH] If the view is active, give the automap a chance at
	// the events *last* so that any bound keys get precedence.

	if (gamestate == GS_LEVEL && viewactive)
		return AM_Responder (ev, true);

	return (ev->type == EV_KeyDown ||
			ev->type == EV_Mouse);
}


//
// G_Ticker
// Make ticcmd_ts for the players.
//
extern FTexture *Page;


// [rc4l] features/handoff: G_Ticker in two halves around the playsim's tic, which is all a game thread runs.
void G_Ticker ()
{
	const G_TickerPart part = G_TickerBegin ();
	if (part.playsim)
	{
		G_TickerPlaysim ();
	}
	G_TickerEnd (part);
}

void G_TickerPlaysim ()
{
	ZX_ZONE ("sim/pticker"); // [rc4l] the playsim's tic in features/telemetry, which perf.ticprof reads too
	P_Ticker ();
}

G_TickerPart G_TickerBegin ()
{
	int i;
	gamestate_t	oldgamestate;
	int			buf;
	ticcmd_t*	cmd;
	LONG		lSize;

	// Client's don't spawn players until instructed by the server.
	if ( NETWORK_InClientMode() == false )
	{
		// do player reborns if needed
		for (i = 0; i < MAXPLAYERS; i++)
		{
			// [BC] PST_REBORNNOINVENTORY, PST_ENTERNOINVENTORY
			if (playeringame[i] &&
				(players[i].playerstate == PST_REBORN ||
				players[i].playerstate == PST_REBORNNOINVENTORY ||
				players[i].playerstate == PST_ENTER ||
				players[i].playerstate == PST_ENTERNOINVENTORY))
			{
				G_DoReborn (i, false);
			}
		}
	}
	// [BC] Tick the client and client statistics modules.
	else if ( NETWORK_GetState( ) == NETSTATE_CLIENT )
	{
		CLIENT_Tick( );
		CLIENTSTATISTICS_Tick( );
	}

	if (ToggleFullscreen)
	{
		static char toggle_fullscreen[] = "toggle fullscreen";
		ToggleFullscreen = false;
		AddCommandString (toggle_fullscreen);
	}

	// do things to change the game state
	oldgamestate = gamestate;
	while (gameaction != ga_nothing)
	{
		if (gameaction == ga_newgame2)
		{
			gameaction = ga_newgame;
			break;
		}
		switch (gameaction)
		{
		case ga_loadlevel:
			G_DoLoadLevel (-1, false);
			break;
		// [rc4l] uzdoom@eceb37aa6: NO break -- deliberate fall-through into ga_newgame. The
		// recordmap CCMD calls G_DeferedInitNew (which sets ga_newgame) and then overwrites
		// gameaction with ga_recordgame, so the new game still has to be started here.
		// Upstream annotates this [[fallthrough]] at HEAD; we say it in words.
		case ga_recordgame:
			G_CheckDemoStatus();
			G_RecordDemo(newdemoname);
			G_BeginRecording(newdemomap);
			// fall through
		case ga_newgame2:	// Silence GCC (see above)
		case ga_newgame:
			G_DoNewGame ();
			break;
		case ga_loadgame:
		case ga_loadgamehidecon:
		case ga_autoloadgame:
			G_DoLoadGame ();
			break;
		case ga_savegame:
			G_DoSaveGame (true, savegamefile, savedescription);
			gameaction = ga_nothing;
			savegamefile = "";
			savedescription[0] = '\0';
			break;
		case ga_autosave:
			G_DoAutoSave ();
			gameaction = ga_nothing;
			break;
		case ga_loadgameplaydemo:
			G_DoLoadGame ();
			// fallthrough
		case ga_playdemo:
			G_DoPlayDemo ();
			break;
		case ga_completed:
			G_DoCompleted ();
			break;
		case ga_slideshow:
			if (gamestate == GS_LEVEL) F_StartIntermission(level.info->slideshow, FSTATE_InLevel);
			break;
		case ga_worlddone:
			G_DoWorldDone ();
			break;
		case ga_screenshot:
			M_ScreenShot (shotfile);
			shotfile = "";
			gameaction = ga_nothing;
			break;
		case ga_fullconsole:
			C_FullConsole ();
			gameaction = ga_nothing;
			break;
		case ga_togglemap:
			AM_ToggleMap ();
			gameaction = ga_nothing;
			break;
		case ga_nothing:
			break;
		}
		C_AdjustBottom ();
	}

	if (oldgamestate != gamestate)
	{
		if (oldgamestate == GS_DEMOSCREEN && Page != NULL)
		{
			Page->Unload();
			Page = NULL;
		}
		else if (oldgamestate == GS_FINALE)
		{
			F_EndFinale ();
		}
	}

	// get commands, check consistancy, and build new consistancy check
	if ( NETWORK_GetState( ) == NETSTATE_CLIENT )
		buf = gametic % CLIENT_PREDICTION_TICS;
	else
		buf = (gametic/ticdup)%BACKUPTICS;

	// If we're the client, attempt to read in packets from the server.
	if ( NETWORK_GetState( ) == NETSTATE_CLIENT )
	{
		cmd = &players[consoleplayer].cmd;
//		memcpy( cmd, &netcmds[consoleplayer][buf], sizeof( ticcmd_t ));
		memcpy( cmd, &netcmds[0][buf], sizeof( ticcmd_t ));
	}

	// [BB] If we are playing a demo in free spectate mode, hand the player's ticcmd to the free spectator player.
	// [AK] Also do this if we're using the free chasecam while playing a demo.
	if ( CLIENTDEMO_ShouldLetFreeSpectatorThink() )
		CLIENTDEMO_SetFreeSpectatorTiccmd ( &netcmds[0][buf] );

	if ( NETWORK_GetState( ) != NETSTATE_SERVER )
	{
		// [RC] Refresh the Skulltag's G15 applet.
		G15_Tick( );

		CLIENT_GetPackets( );

		while (( lSize = NETWORK_GetLANPackets( )) > 0 )
		{
			LONG			lCommand;
			BYTESTREAM_s	*pByteStream;

			pByteStream = &NETWORK_GetNetworkMessageBuffer( )->ByteStream;

			lCommand = pByteStream->ReadLong();
			if ( lCommand == SERVER_LAUNCHER_CHALLENGE )
				BROWSER_ParseServerQuery( pByteStream, true );
			// [rc4l] A LAN broadcast announce. It leaves the server's ephemeral broadcast socket, so
			// its source port is not the game port; the real game port follows the header. Patch it
			// onto the from-address, then the remainder is an ordinary challenge reply parsed as-is.
			else if ( lCommand == SERVER_LAUNCHER_LAN_CHALLENGE )
			{
				const USHORT usGamePort = pByteStream->ReadShort();
				NETWORK_OverrideFromAddressPort( usGamePort );
				// [rc4l] Hidden LAN diagnostics: silent unless fua_showlandiscovery is on. The receiving
				// half of fua_landiag -- "did an announce arrive, from where, what game port did it name".
				if ( fua_showlandiscovery )
					Printf( "[LAN] announce from %s (game port %u)\n",
						NETWORK_GetFromAddress().ToString(), usGamePort );
				BROWSER_ParseServerQuery( pByteStream, true );
			}
			// [rc4l] A reply too big for one datagram, arriving in numbered pieces.
			else if ( lCommand == SERVER_LAUNCHER_CHALLENGE_SEGMENTED )
				BROWSER_ParseServerQuerySegment( pByteStream, true );
		}

		// Now that we're done parsing the multiple packets the server has sent our way, check
		// to see if any packets are missing.
		if (( NETWORK_GetState( ) == NETSTATE_CLIENT ) && ( CLIENT_GetConnectionState( ) >= CTS_ATTEMPTINGAUTHENTICATION ))
			CLIENT_CheckForMissingPackets( );
	}

	// If we're playing back a demo, read packets and ticcmds now.
	if ( CLIENTDEMO_IsPlaying( ) )
	{
		// [BB] .. only if the demo is not currently paused.
		if ( CLIENTDEMO_IsPaused( ) == false )
		{
			CLIENTDEMO_ReadPacket( );

			// [AK] Also execute any buffered commands, if possible.
			CLIENT_TickCommandBuffers( );
		}
		// [BB] If the demo is paused, the tic offset increases.
		else
		{
			CLIENTDEMO_SetGameticOffset ( CLIENTDEMO_GetGameticOffset() + 1 );
		}
	}

	if ( NETWORK_GetState( ) == NETSTATE_CLIENT )
	{
		// Check if either us or the server is lagging.
		CLIENT_WaitForServer( );

		// If all is good, send our commands.
		if ( CLIENT_GetServerLagging( ) == false )
			CLIENT_SendCmd( );

		// If we're recording a demo, write the player's commands.
		if ( CLIENTDEMO_IsRecording( ))
			CLIENTDEMO_WriteTiccmd( &players[consoleplayer].cmd );
	}

	if (( NETWORK_InClientMode() == false ) &&
		( NETWORK_GetState( ) != NETSTATE_SERVER ))
	{
		// [RH] Include some random seeds and player stuff in the consistancy
		// check, not just the player's x position like BOOM.
		DWORD rngsum = FRandom::StaticSumSeeds ();

		for (i = 0; i < MAXPLAYERS; i++)
		{
			if (playeringame[i])
			{
				ticcmd_t *cmd = &players[i].cmd;
				ticcmd_t *newcmd = &netcmds[i][buf];

				if ((gametic % ticdup) == 0)
				{
					RunNetSpecs (i, buf);
				}
				// [Doruk-Aksoy] features/aimassist: the debug aim's turn, before the demo records the ticcmd.
				if (i == consoleplayer)
				{
					zx::aimassist::Apply (newcmd, i);
				}
				if (demorecording)
				{
					G_WriteDemoTiccmd (newcmd, i, buf);
				}
				players[i].oldbuttons = cmd->ucmd.buttons;
				// If the user alt-tabbed away, paused gets set to -1. In this case,
				// we do not want to read more demo commands until paused is no
				// longer negative.
				// [Doruk-Aksoy] features/mcp-bridge: a pause the bridge holds reads no demo commands, so the demo resumes at the one it stopped at.
				const zx::mcp::TiccmdSource source = zx::mcp::ComputeTiccmdSource(demoplayback, paused, MCP_HoldsPause());
				if (source == zx::mcp::TiccmdSource::Demo)
				{
					G_ReadDemoTiccmd (cmd, i);
				}
				else if (source == zx::mcp::TiccmdSource::Local)
				{
					memcpy (cmd, newcmd, sizeof(ticcmd_t));
				}

				// check for turbo cheats
				if (cmd->ucmd.forwardmove > TURBOTHRESHOLD &&
					!(gametic&31) && ((gametic>>5)&(MAXPLAYERS-1)) == i )
				{
					Printf ("%s is turbo!\n", players[i].userinfo.GetName());
				}
			}
		}
	}

	// [BB] Since this is now done in the block above that the server doesn't enter, we need to do it here:
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
	{
		for ( i = 0; i < MAXPLAYERS; i++ )
		{
			if ( playeringame[i] )
				players[i].oldbuttons = players[i].cmd.ucmd.buttons;
		}
	}

	// Check if the players are moving faster than they should.
	if (( NETWORK_GetState( ) == NETSTATE_SERVER ) && ( sv_cheats == false ))
	{
		for ( i = 0; i < MAXPLAYERS; i++ )
		{
			if ( playeringame[i] )
			{
				LONG		lMaxThreshold;
				ticcmd_t	*cmd = &players[i].cmd;

				lMaxThreshold = TURBOTHRESHOLD;
				if ( players[i].cheats & CF_SPEED25 )
					lMaxThreshold *= 2;

				// [BB] In case the speed of the player is increased by 50 percent, lMaxThreshold is multiplied by 4,
				// exactly like it was done with CF_SPEED before.
				if ( (players[i].mo) && (players[i].mo->Inventory) && (players[i].mo->Inventory->GetSpeedFactor() > FRACUNIT) )
				{
					float floatSpeedFactor = static_cast<float>(players[i].mo->Inventory->GetSpeedFactor())/static_cast<float>(FRACUNIT);
					lMaxThreshold = static_cast<LONG> ( lMaxThreshold * (6.*floatSpeedFactor-5.) );
				}

				// Check for turbo cheats.
				if (( cmd->ucmd.forwardmove > lMaxThreshold ) ||
					( cmd->ucmd.forwardmove < -lMaxThreshold ) ||
					( cmd->ucmd.sidemove > lMaxThreshold ) ||
					( cmd->ucmd.sidemove < -lMaxThreshold ))
				{
					// If the player was moving faster than he was allowed to, kick him!
					SERVER_KickPlayer( i, "Speed exceeds that allowed (turbo cheat)." );
				}
			}
		}
	}

	// do main actions
	G_TickerPart part = { gamestate, false };
	switch (gamestate)
	{
	case GS_LEVEL:

		// [BC] Tick these modules, but only if the ticker should run.
		if (( paused == false ) &&
			( P_CheckTickerPaused( ) == false ))
		{
			// Update some general bot stuff.
			BOTS_Tick( );

			// Tick the duel module.
			DUEL_Tick( );

			// Tick the LMS module.
			LASTMANSTANDING_Tick( );

			// Tick the possession module.
			POSSESSION_Tick( );

			// Tick the survival module.
			SURVIVAL_Tick( );

			// Tick the invasion module.
			INVASION_Tick( );

			// Tick the domination module.
			DOMINATION_Tick( );

			// [BB]
			GAMEMODE_Tick( );

			// Reset the bot cycles counter before we tick their logic.
			BOTS_ResetCyclesCounter( );

			// Tick the callvote module.
			CALLVOTE_Tick( );

			// Tick the chat module.
			CHAT_Tick( );

			// [BB] Possibly award points for the damage players dealt.
			// Is there a better place to put this?
			PLAYER_AwardDamagePointsForAllPlayers( );

			// [BB] If we are supposed to reset the map, do that now.
			if ( GAME_IsMapRestRequested() )
			{
				// [BB] Tell the clients to do their part of the map reset and do so
				// before doing the map reset on the server.
				if ( NETWORK_GetState( ) == NETSTATE_SERVER )
					SERVERCOMMANDS_ResetMap();
				else if ( NETWORK_InClientMode() == false )
				{
					// [EP] Clear all the HUD messages.
					if ( StatusBar )
						StatusBar->DetachAllMessages();	
				}

				GAME_ResetMap( );
				GAMEMODE_RespawnAllPlayers ( );
			}

			// Apply end level delay.
			if (( NETWORK_InClientMode( ) == false ) && ( g_ulEndLevelDelay ) && ( --g_ulEndLevelDelay == 0 ))
			{
				// Tell the clients about the expired end level delay.
				if ( NETWORK_GetState( ) == NETSTATE_SERVER )
					SERVERCOMMANDS_SetGameEndLevelDelay( g_ulEndLevelDelay );

				// If we're in a duel, set up the next duel.
				if ( duel )
				{
					// If the player must win all duels, and lost this one, then he's DONE!
					if (( DUEL_GetLoser( ) == static_cast<unsigned>( consoleplayer )) && ( CAMPAIGN_InCampaign( )) && ( CAMPAIGN_GetCampaignInfo( const_cast<char *>( level.MapName.GetChars() ) )->bMustWinAllDuels ))
					{
						// Tell the player he loses!
						Printf( "You lose!\n" );

						// End the level.
						G_ExitLevel( 0, false );

						// When the level loads, start the next duel.
						DUEL_SetStartNextDuelOnLevelLoad( true );
					}
					// If we've reached the duel limit, exit the level.
					else if (( duellimit > 0 ) && ( static_cast<signed>( DUEL_GetNumDuels( )) >= duellimit ))
					{
						NETWORK_Printf( "Duellimit hit.\n" );
						G_ExitLevel( 0, false );

						// When the level loads, start the next duel.
						DUEL_SetStartNextDuelOnLevelLoad( true );
					}
					else
					{
						// Send the loser back to the spectators! Doing so will automatically set up
						// the next duel.
						DUEL_SendLoserToSpectators( );
					}
				}
				else if (( lastmanstanding || teamlms ) || ( possession || teampossession ))
				{
					const bool isLastManStanding = ( lastmanstanding || teamlms );
					const FIntCVar &cvar = isLastManStanding ? winlimit : pointlimit;
					bool limitHit = false;

					if ( cvar > 0 )
					{
						if (( lastmanstanding ) || ( possession ))
						{
							for ( unsigned int i = 0; i < MAXPLAYERS; i++ )
							{
								if (( playeringame[i] == false ) || ( PLAYER_IsTrueSpectator( &players[i] )))
									continue;

								const LONG playerScore = isLastManStanding ? static_cast<LONG>( players[i].ulWins ) : players[i].lPointCount;

								if ( playerScore >= cvar )
								{
									limitHit = true;
									break;
								}
							}
						}
						else
						{
							const LONG teamScore = isLastManStanding ? TEAM_GetHighestWinCount( ) : TEAM_GetHighestPointCount( );

							if ( teamScore >= cvar )
								limitHit = true;
						}
					}

					if ( limitHit )
					{
						if ( isLastManStanding )
							NETWORK_Printf( "Winlimit hit.\n" );

						G_ExitLevel( 0, false );
					}
					else if ( isLastManStanding )
					{
						LASTMANSTANDING_SetState( LMSS_PRENEXTROUNDCOUNTDOWN );
						LASTMANSTANDING_Tick( );
					}
					else
					{
						POSSESSION_SetState( PSNS_PRENEXTROUNDCOUNTDOWN );
						POSSESSION_Tick( );
					}
				}
				else if ( survival )
				{
					SURVIVAL_RestartMission( );
					SURVIVAL_Tick( );
				}
				else if ( invasion )
				{
					INVASION_SetState( IS_WAITINGFORPLAYERS );
					INVASION_Tick( );
				}
				else
				{
					G_ExitLevel( 0, false );
				}
			}
		}

		// [BB] Don't call P_Ticker on the server if there are no players.
		// This significantly reduces CPU usage on maps with many monsters
		// (of course only as long as there are no connected clients).
		// [Doruk-Aksoy] Except for a moment after the last one leaves, for the leave scripts (features/account-sessions).
		part.playsim = ( NETWORK_GetState( ) != NETSTATE_SERVER ) || zx::accounts::PlaysimRuns( SERVER_CalcNumConnectedClients() > 0 );
		break;

	case GS_TITLELEVEL:
		part.playsim = true;
		break;

	default:
		break;
	}
	return part;
}

void G_TickerEnd (const G_TickerPart &part)
{
	switch (part.state)
	{
	case GS_LEVEL:
		AM_Ticker ();

		// Tick the medal system.
		MEDAL_Tick( );

		// [AK] Play "welcome" sounds for any game modes that have defined one.
		if (( g_ulLevelIntroTicks < TICRATE ) && ( ++g_ulLevelIntroTicks == TICRATE ))
		{
			const char *pszWelcomeSound = GAMEMODE_GetWelcomeSound( GAMEMODE_GetCurrentMode( ));

			if ( pszWelcomeSound != NULL )
				ANNOUNCER_PlayEntry( cl_announcer, pszWelcomeSound );
		}

		break;

	case GS_INTERMISSION:

		// Make sure bots are ticked during intermission.
		{
			ULONG	ulIdx;

			// Reset the bot cycles counter before we tick their logic.
			BOTS_ResetCyclesCounter( );

			for ( ulIdx = 0; ulIdx < MAXPLAYERS; ulIdx++ )
			{
				if ( playeringame[ulIdx] == false )
					continue;

				if ( players[ulIdx].pSkullBot )
					players[ulIdx].pSkullBot->Tick( );
			}
		}

		// [BB] Going to intermission automatically stops any active vote.
		if ( CALLVOTE_GetVoteState() == VOTESTATE_INVOTE )
			CALLVOTE_ClearVote();

		// [AK] Interpolation is normally disabled during intermissions, but it
		// can be enabled temporarily if the console is moving or the scoreboard
		// is being scrolled up or down.
		r_NoInterpolate = !(C_ShouldForceInterpolation() || SCOREBOARD_ShouldInterpolateOnIntermission());

		WI_Ticker ();
		break;

	case GS_FINALE:
		F_Ticker ();
		break;

	case GS_DEMOSCREEN:
		D_PageTicker ();
		break;

	case GS_STARTUP:
		if (gameaction == ga_nothing)
		{
			gamestate = GS_FULLCONSOLE;
			gameaction = ga_fullconsole;
		}
		break;

	default:
		break;
	}

	// [AK] Tick the VoIP controller.
	VOIPController::GetInstance( ).Tick( );

	// [Doruk-Aksoy] features/database: the tic's ACS database writes become durable in this server's outbox.
	DATABASE_EndTic( );

	// [BC] If any data has accumulated in our packet, send it out now.
	if ( NETWORK_GetState( ) == NETSTATE_CLIENT )
		CLIENT_EndTick( );
}


//
// PLAYER STRUCTURE FUNCTIONS
// also see P_SpawnPlayer in P_Mobj
//

//
// G_PlayerFinishLevel
// Called when a player completes a level.
//
// flags is checked for RESETINVENTORY and RESETHEALTH only.

void G_PlayerFinishLevel (int player, EFinishLevelType mode, int flags)
{
	AInventory *item, *next;
	player_t *p;

	p = &players[player];

	if (p->morphTics != 0)
	{ // Undo morph
		P_UndoPlayerMorph (p, p, 0, true);
	}

	// [BB] Under some circumstances a client may come here with p->mo == NULL.
	if ( (NETWORK_GetState() == NETSTATE_CLIENT) && (p->mo == NULL) )
		return;

	// Strip all current powers, unless moving in a hub and the power is okay to keep.
	item = p->mo->Inventory;
	while (item != NULL)
	{
		next = item->Inventory;
		if (item->IsKindOf (RUNTIME_CLASS(APowerup)))
		{
			if (deathmatch || ((mode != FINISH_SameHub || !(item->ItemFlags & IF_HUBPOWER))
				&& !(item->ItemFlags & IF_PERSISTENTPOWER))) // Keep persistent powers in non-deathmatch games
			{
				item->Destroy ();
			}
		}
		item = next;
	}
	if (p->ReadyWeapon != NULL &&
		p->ReadyWeapon->WeaponFlags&WIF_POWERED_UP &&
		p->PendingWeapon == p->ReadyWeapon->SisterWeapon)
	{
		// Unselect powered up weapons if the unpowered counterpart is pending
		p->ReadyWeapon=p->PendingWeapon;
	}
	// reset invisibility to default
	if (p->mo->GetDefault()->flags & MF_SHADOW)
	{
		p->mo->flags |= MF_SHADOW;
	}
	else
	{
		p->mo->flags &= ~MF_SHADOW;
	}
	p->mo->RenderStyle = p->mo->GetDefault()->RenderStyle;
	p->mo->alpha = p->mo->GetDefault()->alpha;
	p->extralight = 0;					// cancel gun flashes
	p->fixedcolormap = NOFIXEDCOLORMAP;	// cancel ir goggles
	p->fixedlightlevel = -1;
	p->damagecount = 0; 				// no palette changes
	p->bonuscount = 0;
	p->poisoncount = 0;
	p->inventorytics = 0;

	if (mode != FINISH_SameHub)
	{
		// Take away flight and keys (and anything else with IF_INTERHUBSTRIP set)
		item = p->mo->Inventory;
		while (item != NULL)
		{
			next = item->Inventory;
			if (item->InterHubAmount < 1)
			{
				item->Destroy ();
			}
			item = next;
		}
	}

	if (mode == FINISH_NoHub && !(level.flags2 & LEVEL2_KEEPFULLINVENTORY))
	{ // Reduce all owned (visible) inventory to defined maximum interhub amount
		for (item = p->mo->Inventory; item != NULL; item = item->Inventory)
		{
			// If the player is carrying more samples of an item than allowed, reduce amount accordingly
			if (item->ItemFlags & IF_INVBAR && item->Amount > item->InterHubAmount)
			{
				item->Amount = item->InterHubAmount;
			}
		}
	}

	// Resets player health to default if not dead.
	if ((flags & CHANGELEVEL_RESETHEALTH) && p->playerstate != PST_DEAD)
	{
		p->health = p->mo->health = p->mo->SpawnHealth();
	}

	// [BC] Reset a bunch of other Skulltag stuff.
	PLAYER_ResetSpecialCounters ( p );
	if ( p->pIcon )
	{
		p->pIcon->Destroy( );
		p->pIcon = NULL;
	}

	// Clears the entire inventory and gives back the defaults for starting a game
	// [rc4l] uzdoom@842ef86e7: a dead player must not be handed the starting inventory here -- they
	// get it on respawn instead. Doing it twice left them holding weapons their corpse never lost.
	// Pure predicate tightening on playerstate, which is already synced, so both ends still agree.
	// [rc4l] uzdoom@fc40e9723: deliberately NO health reset here. This is the whole point of that
	// commit -- MAPINFO 'resetinventory' used to imply 'resethealth' because GiveDefaultInventory()
	// healed as a side effect, so the two flags handled separately just above could not be used
	// independently. A player crossing into a resetinventory map now keeps the damage they took.
	if ((flags & CHANGELEVEL_RESETINVENTORY) && p->playerstate != PST_DEAD)
	{
		p->mo->ClearInventory();
		p->mo->GiveDefaultInventory();
	}
}

//
// G_PlayerReborn
// Called after a player dies
// almost everything is cleared and initialized
//
// [BB] Added bGiveInventory.
void G_PlayerReborn (int player, bool bGiveInventory)
{
	player_t*	p;
	int			fragcount;	// [RH] Cumulative frags
	int 		killcount;
	int 		itemcount;
	int 		secretcount;
	int			chasecam;
	// [rc4l] Ported from zandronum@9cee7e80ec2496a0ad90e0b01dc05be61c760d98: an int, as CurrentPlayerClass is.
	int			currclass;
	userinfo_t  userinfo;	// [RH] Save userinfo
	// [BB]
	//botskill_t  b_skill;	//Added by MC:
	APlayerPawn *actor;
	const PClass *cls;
	FString		log;
	bool		bOnTeam;
	int			statuses;
	bool		bSpectating;
	bool		bDeadSpectator;
	ULONG		ulLivesLeft;
	ULONG		ulTeam;
	LONG		lPointCount;
	ULONG		ulDeathCount;
	ULONG		ulConsecutiveHits;
	ULONG		ulConsecutiveRailgunHits;
	ULONG		ulDeathsWithoutFrag;
	ULONG		ulUnrewardedDamageDealt;
	CSkullBot	*pSkullBot;
	IgnoreComm	ignoreChat;
	IgnoreComm	ignoreVoice;
	ULONG		ulPing;
	ULONG		ulPingAverages;
	unsigned int connectionStrength;
	ULONG		ulCountryIndex;
	ULONG		ulWins;
	ULONG		ulTime;
	FNameNoInit	ACSSkin;
	bool		ACSSkinOverridesWeaponSkin;
	FNameNoInit	SoundClass;
	int			timefreezer;
	FName		StartingWeaponName;

	p = &players[player];

	fragcount = p->fragcount;
	killcount = p->killcount;
	itemcount = p->itemcount;
	secretcount = p->secretcount;
	currclass = p->CurrentPlayerClass;
	userinfo.TransferFrom(p->userinfo);
	actor = p->mo;
	cls = p->cls;
	log = p->LogText;
	chasecam = p->cheats & CF_CHASECAM;

	bOnTeam = p->bOnTeam;
	statuses = p->statuses;
	bSpectating = p->bSpectating;
	bDeadSpectator = p->bDeadSpectator;
	ulLivesLeft = p->ulLivesLeft;
	ulTeam = p->Team;
	lPointCount = p->lPointCount;
	ulDeathCount = p->ulDeathCount;
	ulConsecutiveHits = p->ulConsecutiveHits;
	ulConsecutiveRailgunHits = p->ulConsecutiveRailgunHits;
	ulDeathsWithoutFrag = p->ulDeathsWithoutFrag;
	ulUnrewardedDamageDealt = p->ulUnrewardedDamageDealt;
	pSkullBot = p->pSkullBot;
	ignoreChat = p->ignoreChat;
	ignoreVoice = p->ignoreVoice;
	ulPing = p->ulPing;
	ulPingAverages = p->ulPingAverages;
	connectionStrength = p->connectionStrength;
	ulCountryIndex = p->ulCountryIndex;
	ulWins = p->ulWins;
	ulTime = p->ulTime;
	ACSSkin = p->ACSSkin;
	ACSSkinOverridesWeaponSkin = p->ACSSkinOverridesWeaponSkin;
	SoundClass = p->SoundClass;
	timefreezer = p->timefreezer;
	StartingWeaponName = p->StartingWeaponName;

	// [AK] Get the weapons the player was using before they respawn.
	if ( NETWORK_GetState() != NETSTATE_SERVER )
	{
		LastWeaponUsedRespawn = LastWeaponUsed;
		if ( p->ReadyWeapon != NULL )
			LastWeaponSelected = p->ReadyWeapon->GetClass();
	}
	else if ( p->bSpectating == false )
	{
		// [AK] Reset the client's command buffer every time they spawn.
		SERVER_GetClient( player )->bufferedCMDs.Clear();
	}

	// Reset player structure to its defaults
	p->~player_t();
	::new(p) player_t;

	// [Leo] This used to reset when re-constructing player_t.
	if ( player == consoleplayer )
	{
		CLIENT_PREDICT_Construct();
	}

	p->fragcount = fragcount;
	p->killcount = killcount;
	p->itemcount = itemcount;
	p->secretcount = secretcount;
	p->CurrentPlayerClass = currclass;
	p->userinfo.TransferFrom(userinfo);
	p->mo = actor;
	p->cls = cls;
	p->LogText = log;
	p->cheats |= chasecam;

	p->oldbuttons = ~0, p->attackdown = true; p->usedown = true;	// don't do anything immediately
	p->original_oldbuttons = ~0;

	p->bOnTeam = bOnTeam;
	p->statuses = statuses;
	p->bSpectating = bSpectating;
	p->bDeadSpectator = bDeadSpectator;
	p->ulLivesLeft = ulLivesLeft;
	p->Team = ulTeam;
	p->lPointCount = lPointCount;
	p->ulDeathCount = ulDeathCount;
	// [AK] The player respawned on this gametic, so mark it.
	p->lastRespawnTick = gametic;
	p->ulConsecutiveHits = ulConsecutiveHits;
	p->ulConsecutiveRailgunHits = ulConsecutiveRailgunHits;
	p->ulDeathsWithoutFrag = ulDeathsWithoutFrag;
	p->ulUnrewardedDamageDealt = ulUnrewardedDamageDealt;
	p->pSkullBot = pSkullBot;
	p->ignoreChat = ignoreChat;
	p->ignoreVoice = ignoreVoice;
	p->ulPing = ulPing;
	p->ulPingAverages = ulPingAverages;
	p->connectionStrength = connectionStrength;
	p->ulCountryIndex = ulCountryIndex;
	p->ulWins = ulWins;
	p->ulTime = ulTime;
	p->ACSSkin = ACSSkin;
	p->ACSSkinOverridesWeaponSkin = ACSSkinOverridesWeaponSkin;
	p->SoundClass = SoundClass;
	// [BB] Players who were able to move while a APowerTimeFreezer is active,
	// should also be able to do so after being reborn.
	p->timefreezer = timefreezer;
	p->StartingWeaponName = StartingWeaponName;
	p->bIsBot = p->pSkullBot ? true : false;

	p->playerstate = PST_LIVE;

	if (gamestate != GS_TITLELEVEL)
	{
		// [rc4l] uzdoom@fc40e9723 puts the starting-health reset here, in the one caller that
		// wants it, rather than inside GiveDefaultInventory(). The [BB] else branch below was
		// already doing exactly that by hand for the no-inventory case -- it is now the same
		// call on both paths, so a reborn player gets the handicap applied either way.
		if ( actor->player )
			actor->ResetStartingHealth ();

		// [BB] Added bGiveInventory.
		if ( bGiveInventory )
			actor->GiveDefaultInventory ();

		p->ReadyWeapon = p->PendingWeapon;
	}
}

//
// G_CheckSpot	
// Returns false if the player cannot be respawned
// at the given mapthing spot  
// because something is occupying it 
//

bool G_CheckSpot (int playernum, FPlayerStart *mthing)
{
	fixed_t x;
	fixed_t y;
	fixed_t z, oldz;
	int i;

	x = mthing->x;
	y = mthing->y;
	z = mthing->z;

	if (!(level.flags & LEVEL_USEPLAYERSTARTZ))
	{
		z = 0;
	}

	z += P_PointInSector (x, y)->floorplane.ZatPoint (x, y);

	if (!players[playernum].mo)
	{ // first spawn of level, before corpses
		for (i = 0; i < playernum; i++)
			if (players[i].mo && players[i].mo->x == x && players[i].mo->y == y)
				return false;
		return true;
	}

	oldz = players[playernum].mo->z;	// [RH] Need to save corpse's z-height
	players[playernum].mo->z = z;		// [RH] Checks are now full 3-D

	// killough 4/2/98: fix bug where P_CheckPosition() uses a non-solid
	// corpse to detect collisions with other players in DM starts
	//
	// Old code:
	// if (!P_CheckPosition (players[playernum].mo, x, y))
	//    return false;

	// [EP] Spectator flags must be disabled for the position checking, too.
	ActorFlags2 oldflags2 = players[playernum].mo->flags2;
	if ( players[playernum].mo->STFlags & STFL_OBSOLETE_SPECTATOR_BODY )
		players[playernum].mo->flags2 &= ~MF2_THRUACTORS;

	players[playernum].mo->flags |=  MF_SOLID;
	i = P_CheckPosition(players[playernum].mo, x, y);
	players[playernum].mo->flags &= ~MF_SOLID;
	players[playernum].mo->z = oldz;	// [RH] Restore corpse's height

	// [EP] Restore spectator flags.
	players[playernum].mo->flags2 = oldflags2;

	if (!i)
		return false;

	return true;
}


//
// G_DeathMatchSpawnPlayer 
// Spawns a player at one of the random death match spots 
// called at level load and each death 
//

// [RH] Returns the distance of the closest player to the given mapthing
static fixed_t PlayersRangeFromSpot (FPlayerStart *spot)
{
	fixed_t closest = INT_MAX;
	fixed_t distance;
	int i;

	for (i = 0; i < MAXPLAYERS; i++)
	{
		// [Proteh] Skip spectators from the range check too
		if (!playeringame[i] || players[i].bSpectating || !players[i].mo || players[i].health <= 0)
			continue;

		distance = P_AproxDistance (players[i].mo->x - spot->x,
									players[i].mo->y - spot->y);

		if (distance < closest)
			closest = distance;
	}

	return closest;
}

// [AK] Added a helper function to reduce duplicated code.
static FPlayerStart *SelectFarthestSpotHelper (int playernum, size_t selections, TArray<FPlayerStart> &starts)
{
	fixed_t bestdistance = 0;
	FPlayerStart *bestspot = NULL;
	unsigned int i;

	for (i = 0; i < selections; i++)
	{
		fixed_t distance = PlayersRangeFromSpot (&starts[i]);

		// [AK] Did not find a valid spot.
		if ((distance == INT_MAX) || (G_CheckSpot (playernum, &starts[i]) == false))
			continue;

		if (distance > bestdistance)
		{
			bestdistance = distance;
			bestspot = &starts[i];
		}
	}

	return bestspot;
}

// [RH] Select the deathmatch spawn spot farthest from everyone.
static FPlayerStart *SelectFarthestDeathmatchSpot (int playernum, size_t selections)
{
	// [AK] Moved the code into a helper function.
	return SelectFarthestSpotHelper (playernum, selections, deathmatchstarts);
}

// [AK] Select the team spawn spot farthest from everyone.
static FPlayerStart *SelectFarthestTeamSpot (int playernum, int teamnum, size_t selections)
{
	return SelectFarthestSpotHelper (playernum, selections, teams[teamnum].TeamStarts);
}

// [AK] Added a helper function to reduce duplicated code.
static FPlayerStart *SelectRandomSpotHelper (int playernum, unsigned int selections, TArray<FPlayerStart> &starts)
{
	unsigned int i, j;

	for (j = 0; j < 20; j++)
	{
		i = pr_dmspawn() % selections;
		if (G_CheckSpot (playernum, &starts[i]) )
		{
			return &starts[i];
		}
	}

	// [RH] return a spot anyway, since we allow telefragging when a player spawns
	return &starts[i];
}

// [RH] Select a deathmatch spawn spot at random (original mechanism)
static FPlayerStart *SelectRandomDeathmatchSpot (int playernum, unsigned int selections)
{
	// [AK] Moved the code into a helper function.
	return SelectRandomSpotHelper (playernum, selections, deathmatchstarts);
}

// [AK] Select a temporary team spawn spot at random.
static FPlayerStart *SelectTemporaryTeamSpot (int playernum, unsigned int selections)
{
	return SelectRandomSpotHelper (playernum, selections, TemporaryTeamStarts);
}

// [AK] Select a team spawn spot at random.
static FPlayerStart *SelectRandomTeamSpot (int playernum, int teamnum, unsigned int selections)
{
	return SelectRandomSpotHelper (playernum, selections, teams[teamnum].TeamStarts);
}

// [AK] Select a cooperative spawn spot at random.
FPlayerStart *SelectRandomCooperativeSpot (int playernum)
{
	const unsigned int selections = AvailableCooperativeStarts.Size ();

	if (selections < 1)
		I_Error ("No cooperative starts!");

	return SelectRandomSpotHelper (playernum, selections, AvailableCooperativeStarts);
}

void G_DeathMatchSpawnPlayer (int playernum, bool clientUpdate)
{
	unsigned int selections;
	FPlayerStart *spot;

	// [BB] If sv_useteamstartsindm is true, we want to use team starts in deathmatch
	// game modes with teams, e.g. TDM, TLMS.
	if ((GAMEMODE_GetCurrentFlags () & GMF_PLAYERSONTEAMS) &&
		(players[playernum].bOnTeam) &&
		(TEAM_CheckIfValid (players[playernum].Team)) &&
		(teams[players[playernum].Team].TeamStarts.Size () >= 1) &&
		(sv_useteamstartsindm))
	{
		G_TeamgameSpawnPlayer (playernum, players[playernum].Team, clientUpdate);
		return;
	}

	selections = deathmatchstarts.Size ();
	// [RH] We can get by with just 1 deathmatch start
	if (selections < 1)
	{
		// [RK] If the mode is something like TDM or TLMS, try to use the team spawns
		// in the map and without limiting a player to using only their team color.
		if (GAMEMODE_GetCurrentFlags () & GMF_PLAYERSONTEAMS)
		{
			G_TemporaryTeamSpawnPlayer (playernum, clientUpdate);
			return;
		}

		I_Error ("No deathmatch starts!");
	}

	// At level start, none of the players have mobjs attached to them,
	// so we always use the random deathmatch spawn. During the game,
	// though, we use whatever dmflags specifies.
	// [AK] Try spawning them as far away as possible anyways, and if
	// that doesn't work, then spawn them at a random spot.
	if ((dmflags & DF_SPAWN_FARTHEST) /*&& players[playernum].mo*/)
		spot = SelectFarthestDeathmatchSpot (playernum, selections);
	else
		spot = SelectRandomDeathmatchSpot (playernum, selections);

	if (spot == NULL)
	{ // No good spot, so the player will probably get stuck.
	  // We were probably using select farthest above, and all
	  // the spots were taken.
	  /* [AK] Zandronum doesn't use this at the moment.
		spot = G_PickPlayerStart(playernum, PPS_FORCERANDOM);
		if (!G_CheckSpot(playernum, spot))
		{ // This map doesn't have enough coop spots for this player
		  // to use one.
			spot = SelectRandomDeathmatchSpot(playernum, selections);
			if (spot == NULL)
			{ // We have a player 1 start, right?
				spot = &playerstarts[0];
				if (spot == NULL)
				{ // Fine, whatever.
					spot = &deathmatchstarts[0];
				}
			}
		}
	  */

		// [AK] SelectRandomDeathmatchSpot should always return a valid spot.
		spot = SelectRandomDeathmatchSpot (playernum, selections);

		// ANOMALOUS HAPPENING!!!
		if (spot == NULL)
			I_Error ("Could not find a valid deathmatch spot! (this should not happen)");
	}
	AActor *mo = P_SpawnPlayer(spot, playernum, clientUpdate ? SPF_CLIENTUPDATE : 0);
	if (mo != NULL) P_PlayerStartStomp(mo);
}

void G_TemporaryTeamSpawnPlayer (int playernum, bool clientUpdate)
{
	const unsigned int selections = TemporaryTeamStarts.Size ();

	// If there aren't any temporary starts, just spawn them at a random team location.
	if (selections < 1)
	{
		TArray<unsigned int> availableTeamStarts;
		bool teamStartFound = false;
		int teamnum = 0;

		for (unsigned int i = 0; i < TEAM_GetNumAvailableTeams (); i++)
		{
			availableTeamStarts.Push (teams[i].TeamStarts.Size ());

			if (teams[i].TeamStarts.Size () > 0)
				teamStartFound = true;
		}

		if (teamStartFound)
		{
			do
			{
				teamnum = M_Random () % availableTeamStarts.Size ();
			} while (availableTeamStarts[teamnum] < 1);
		}
		else
		{
			I_Error ("No teamgame starts!");
		}

		G_TeamgameSpawnPlayer (playernum, teamnum, clientUpdate);
		return;
	}

	// SelectTemporaryTeamSpot should always return a valid spot. If not, we have a problem.
	FPlayerStart *spot = SelectTemporaryTeamSpot (playernum, selections);

	// ANAMOLOUS HAPPENING!!!
	if (spot == nullptr)
		I_Error ("Could not find a valid temporary spot! (this should not happen)");

	AActor *mo = P_SpawnPlayer(spot, playernum, clientUpdate ? SPF_CLIENTUPDATE : 0);
	if (mo != nullptr)
	{
		P_PlayerStartStomp(mo);
		// [BL] Say goodbye to selection room pistol-fights! I'm fed up with them!
		// [BB] Spectators have to be excluded from this (they don't have any inventory anyway).
		if (players[playernum].bSpectating == false)
		{
			players[playernum].bUnarmed = true;
			players[playernum].mo->ClearInventory ();
		}
	}
}

void G_TeamgameSpawnPlayer (int playernum, int teamnum, bool clientUpdate)
{
	const unsigned int selections = teams[teamnum].TeamStarts.Size ();
	FPlayerStart *spot = nullptr;

	if (selections < 1)
		I_Error ("No %s team starts!", TEAM_GetName (teamnum));

	// [AK] Spawn the player as far away from everyone else if sv_spawnfarthest is enabled.
	if (dmflags & DF_SPAWN_FARTHEST)
		spot = SelectFarthestTeamSpot (playernum, teamnum, selections);

	// SelectRandomTeamSpot should always return a valid spot. If not, we have a problem.
	if (spot == nullptr)
	{
		spot = SelectRandomTeamSpot (playernum, teamnum, selections);

		// ANAMOLOUS HAPPENING!!!
		if (spot == nullptr)
			I_Error ("Could not find a valid team spot! (this should not happen)");
	}

	AActor *mo = P_SpawnPlayer(spot, playernum, clientUpdate ? SPF_CLIENTUPDATE : 0);
	if (mo != nullptr) P_PlayerStartStomp(mo);
}

void G_CooperativeSpawnPlayer (int playernum, bool clientUpdate, bool tempPlayer)
{
	FPlayerStart *spot = nullptr;

	// If there's a valid start for this player, spawn him there.
	// [BB] Don't do this, if we want to randomize starts.
	if ((sv_randomcoopstarts == false) && (playerstarts[playernum].type != 0) && (G_CheckSpot (playernum, &playerstarts[playernum])))
		spot = &playerstarts[playernum];
	// Otherwise, try to find a valid cooperative start.
	else
		spot = SelectRandomCooperativeSpot (playernum);

	// ANAMOLOUS HAPPENING!!!
	if (spot == nullptr)
		I_Error ("Could not find a valid cooperative spot! (this should not happen)");

	AActor *mo = P_SpawnPlayer(spot, playernum, (tempPlayer ? SPF_TEMPPLAYER : 0) | (clientUpdate ? SPF_CLIENTUPDATE : 0));
	if (mo != nullptr) P_PlayerStartStomp(mo);
}

//
// G_PickPlayerStart
//
FPlayerStart *G_PickPlayerStart(int playernum, int flags)
{
	if ((level.flags2 & LEVEL2_RANDOMPLAYERSTARTS) || (flags & PPS_FORCERANDOM))
	{
		if (!(flags & PPS_NOBLOCKINGCHECK))
		{
			TArray<FPlayerStart *> good_starts;
			unsigned int i;

			// Find all unblocked player starts.
			for (i = 0; i < AllPlayerStarts.Size(); ++i)
			{
				if (G_CheckSpot(playernum, &AllPlayerStarts[i]))
				{
					good_starts.Push(&AllPlayerStarts[i]);
				}
			}
			if (good_starts.Size() > 0)
			{ // Pick an open spot at random.
				return good_starts[pr_pspawn(good_starts.Size())];
			}
	}
		// Pick a spot at random, whether it's open or not.
		return &AllPlayerStarts[pr_pspawn(AllPlayerStarts.Size())];
	}
	return &playerstarts[playernum];
}

//
// G_QueueBody
//
// [BB] Skulltag needs this also in cl_main.cpp.
/*static*/ void G_QueueBody (AActor *body)
{
	// flush an old corpse if needed
	int modslot = bodyqueslot%BODYQUESIZE;

	if (bodyqueslot >= BODYQUESIZE && bodyque[modslot] != NULL)
	{
		bodyque[modslot]->Destroy ();
		bodyquePlayer[modslot] = nullptr; // [AK] Nullify the player slot too.
	}
	bodyque[modslot] = body;
	bodyquePlayer[modslot] = body->player; // [AK] Queue the player that owned the corpse too.

	// Copy the player's translation, so that if they change their color later, only
	// their current body will change and not all their old corpses.
	if (GetTranslationType(body->Translation) == TRANSLATION_Players ||
		GetTranslationType(body->Translation) == TRANSLATION_PlayersExtra)
	{
		*translationtables[TRANSLATION_PlayerCorpses][modslot] = *TranslationToTable(body->Translation);
		body->Translation = TRANSLATION(TRANSLATION_PlayerCorpses,modslot);
		// [Doruk-Aksoy] features/handoff: remade in the handoff from a tic on its own thread, since a frame beside it reads the palettes.
		R_UpdateTranslationNative(TRANSLATION(TRANSLATION_PlayerCorpses,modslot));
	}

	// [AK] Apply skin's scale to actor's scale, it will be lost otherwise.
	PLAYER_ApplySkinScaleToBody( body->player, body, body->player->ReadyWeapon );

	bodyqueslot++;
}

// [AK] Only useful in A_PlayerScream and A_XScream. If this actor is a corpse, then
// this (temporarily) assigns its player pointer to whoever owned the corpse.
bool G_TransferPlayerFromCorpse (AActor *actor)
{
	if ((actor != nullptr) && (actor->player == nullptr))
	{
		for (unsigned int i = 0; i < BODYQUESIZE; i++)
		{
			if ((actor == bodyque[i]) && (playeringame[bodyquePlayer[i] - players]))
			{
				actor->player = bodyquePlayer[i];
				return true;
			}
		}
	}

	return false;
}

//
// G_DoReborn
//
void G_DoReborn (int playernum, bool freshbot)
{
	// All of this is done remotely.
	if ( NETWORK_InClientMode() )
	{
		return;
	}
	else if ((NETWORK_GetState( ) == NETSTATE_SINGLE) && !(level.flags2 & LEVEL2_ALLOWRESPAWN))
	{
		if (BackupSaveName.Len() > 0 && FileExists (BackupSaveName.GetChars()))
		{ // Load game from the last point it was saved
			savename = BackupSaveName;
			gameaction = ga_autoloadgame;
		}
		else
		{ // Reload the level from scratch
			bool indemo = demoplayback;
			BackupSaveName = "";
			G_InitNew (level.MapName, false);
			demoplayback = indemo;
//			gameaction = ga_loadlevel;
		}
	}
	else
	{
		// respawn at the start
		// first disassociate the corpse
		AActor *pOldBody = players[playernum].mo; // [BB] ST still needs the old body pointer.
		if (players[playernum].mo)
		{
			// [BB] Skulltag has its own body queue. If G_QueueBody is used, the
			// STFL_OBSOLETE_SPECTATOR_BODY code below has to be adapted.
			if ( !( players[playernum].mo->STFlags & STFL_OBSOLETE_SPECTATOR_BODY ) )
				G_QueueBody (players[playernum].mo);
			players[playernum].mo->player = NULL;
		}
		// [BB] The old body is not a corpse, but an obsolete spectator body. Remove it.
		if ( pOldBody && ( pOldBody->STFlags & STFL_OBSOLETE_SPECTATOR_BODY ) )
		{
			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
				SERVERCOMMANDS_DestroyThing( pOldBody );

			pOldBody->Destroy( );
			pOldBody = NULL;
		}

		/* [BB] ST has its own way of doing this.
		// spawn at random spot if in deathmatch
		if (deathmatch)
		{
			G_DeathMatchSpawnPlayer (playernum);
			return;
		}

		if (!(level.flags2 & LEVEL2_RANDOMPLAYERSTARTS) &&
			G_CheckSpot (playernum, &playerstarts[playernum]))
		{
			AActor *mo = P_SpawnPlayer(&playerstarts[playernum], playernum);
			if (mo != NULL) P_PlayerStartStomp(mo);
		}
		else
		{ // try to spawn at any random player's spot
			FPlayerStart *start = G_PickPlayerStart(playernum, PPS_FORCERANDOM);
			AActor *mo = P_SpawnPlayer(start, playernum);
			if (mo != NULL) P_PlayerStartStomp(mo);
		}
		*/

		GAMEMODE_SpawnPlayer( playernum );

		// If the player fired a missile before he died, update its target so he gets
		// credit if it kills someone.
		if ( pOldBody )
		{
			AActor						*pActor;
			TThinkerIterator<AActor>	Iterator;
			
			while ( (pActor = Iterator.Next( )))
			{
				if ( pActor->target == pOldBody )
					pActor->target = players[playernum].mo;
			}
		}
	}
}

//*****************************************************************************
//
// Sets default dmflags based on gamemode
//
void GAME_SetDefaultDMFlags()
{
	int flags = dmflags;
	int flags2 = dmflags2;

	if ( deathmatch )
	{
		// Don't do "spawn farthest" for duels.
		if ( duel )
			flags |= DF_WEAPONS_STAY | DF_ITEMS_RESPAWN | DF_NO_MONSTERS | DF_NO_CROUCH;
		else
			flags |= DF_SPAWN_FARTHEST | DF_WEAPONS_STAY | DF_ITEMS_RESPAWN | DF_NO_MONSTERS | DF_NO_CROUCH;

		flags2 |= DF2_YES_DOUBLEAMMO;
	}
	else if ( teamgame )
	{
		flags |= DF_WEAPONS_STAY | DF_ITEMS_RESPAWN | DF_NO_MONSTERS | DF_NO_CROUCH;
		flags2 |= DF2_YES_DOUBLEAMMO;
	}
	else
	{
		flags &= ~DF_WEAPONS_STAY | ~DF_ITEMS_RESPAWN | ~DF_NO_MONSTERS | ~DF_NO_CROUCH;
		flags2 &= ~DF2_YES_DOUBLEAMMO;
	}

	if ( dmflags != flags )
		dmflags = flags;

	if ( dmflags2 != flags2 )
		dmflags2 = flags2;
}

//*****************************************************************************
// [AK] Counts the number of a particular team item class in the level.
//
template <class TeamItem>
ULONG GAME_CountTeamItem( void )
{
	TeamItem *pItem;
	TThinkerIterator<TeamItem> iterator;
	ULONG ulCounted = 0;

	while (( pItem = iterator.Next( )))
		ulCounted++;

	return ulCounted;
}

//*****************************************************************************
// Determine is a level is a deathmatch, CTF, etc. level by items that are placed on it.
//
void GAME_CheckMode( void )
{
	ULONG						ulFlags = (ULONG)dmflags;
	ULONG						ulFlags2 = (ULONG)dmflags2;
	UCVarValue					Val;
	ULONG						ulIdx;
	bool						bPlayerStarts = false;
	bool						bTeamStarts = false;
	AActor						*pItem;
	AActor						*pNewSkull;
	cluster_info_t				*pCluster;
	TThinkerIterator<AActor>	iterator;

	// Clients can't change flags/modes!
	if ( NETWORK_InClientMode() )
	{
		return;
	}

	// By default, we're in regular CTF/ST mode.
	TEAM_SetSimpleCTFSTMode( false );

	// Also, reset the team module.
	TEAM_Reset( );

	// First, we need to count the number of real single/coop player starts.
	for ( ulIdx = 0; ulIdx < MAXPLAYERS; ulIdx++ )
	{
		if ( playerstarts[ulIdx].type > 0 )
		{
			bPlayerStarts = true;
			break;
		}
	}

	// [CW] Check whether any team starts are available.
	for ( ULONG i = 0; i < TEAM_GetNumAvailableTeams( ); i++ )
	{
		if ( teams[i].TeamStarts.Size( ) != 0 )
		{
			bTeamStarts = true;
			break;
		}
	}

	// We have deathmatch starts, but nothing else.
	if (( deathmatchstarts.Size( ) > 0 ) && 
		( TemporaryTeamStarts.Size( ) == 0 ) && !bTeamStarts && 
		 bPlayerStarts == false )
	{
		// Since we only have deathmatch starts, enable deathmatch, and disable teamgame/coop.
		Val.Bool = true;
		deathmatch.ForceSet( Val, CVAR_Bool );
		Val.Bool = false;
		teamgame.ForceSet( Val, CVAR_Bool );
	}

	// We have team starts, but nothing else.
	if ((( TemporaryTeamStarts.Size( ) > 0 ) || bTeamStarts ) &&
		( deathmatchstarts.Size( ) == 0 ) &&
		bPlayerStarts == false )
	{
		// Since we only have teamgame starts, enable teamgame, and disable deathmatch/coop.
		Val.Bool = true;
		teamgame.ForceSet( Val, CVAR_Bool );
		Val.Bool = false;
		deathmatch.ForceSet( Val, CVAR_Bool );

		// Furthermore, we can determine between a ST and CTF level by whether or not
		// there are skulls or flags placed on the level.
//		if ( oneflagctf == false )
		{
			ULONG ulNumFlags = GAME_CountTeamItem<AFlag>( );
			ULONG ulNumSkulls = GAME_CountTeamItem<ASkull>( );

			// We found flags but no skulls. Set CTF mode.
			if ( ulNumFlags && ( ulNumSkulls == 0 ))
			{
				Val.Bool = true;

				if ( oneflagctf == false )
					ctf.ForceSet( Val, CVAR_Bool );
			}

			// We found skulls but no flags. Set Skulltag mode.
			else if ( ulNumSkulls && ( ulNumFlags == 0 ))
			{
				Val.Bool = true;

				skulltag.ForceSet( Val, CVAR_Bool );
			}
			// [BB] There are domination points, but no skulls/flags. Activate domination.
			else if ( level.info->SectorInfo.Points.Size() > 0 )
			{
				Val.Bool = true;

				domination.ForceSet( Val, CVAR_Bool );
			}
		}
	}

	// We have single player starts, but nothing else.
	if ( bPlayerStarts == true &&
		( TemporaryTeamStarts.Size( ) == 0 ) && !bTeamStarts &&
		( deathmatchstarts.Size( ) == 0 ))
	{
/*
		// Ugh, this is messy... tired and don't feel like explaning why this is needed...
		if (( NETWORK_GetState( ) != NETSTATE_SINGLE ) || deathmatch || teamgame )
		{
			for ( ulIdx = 0; ulIdx < MAXPLAYERS; ulIdx++ )
			{
				if ( playeringame[ulIdx] == false )
					continue;

				AActor *mo = P_SpawnPlayer( &playerstarts[ulIdx], false, NULL );
				if (mo != NULL) P_PlayerStartStomp(mo);
			}
		}
*/
		// Since we only have single player starts, disable deathmatch and teamgame.
		Val.Bool = false;
		deathmatch.ForceSet( Val, CVAR_Bool );
		teamgame.ForceSet( Val, CVAR_Bool );

		// If invasion starts are present, load the map in invasion mode.
		if ( GenericInvasionStarts.Size( ) > 0 )
		{
			Val.Bool = true;
			invasion.ForceSet( Val, CVAR_Bool );
		}
		else
		{
			Val.Bool = false;
			invasion.ForceSet( Val, CVAR_Bool );
		}
	}

	if ( cooperative && ( GenericInvasionStarts.Size( ) == 0 ))
	{
		Val.Bool = false;
		invasion.ForceSet( Val, CVAR_Bool );
	}

	// Disallow survival mode in hubs.
	pCluster = FindClusterInfo( level.cluster );
	if (( cooperative ) &&
		( pCluster ) &&
		( pCluster->flags & CLUSTER_HUB ))
	{
		Val.Bool = false;
		survival.ForceSet( Val, CVAR_Bool );
	}

	// In a campaign, just use whatever dmflags are assigned.
	if ( sv_defaultdmflags && ( CAMPAIGN_InCampaign() == false ))
	{
		// Allow servers to use their own dmflags.
		GAME_SetDefaultDMFlags();
	}

	// If there aren't any pickup, blue return, or red return scripts, then use the
	// simplified, hardcoded version of the CTF or ST modes.
	// [BB] The loop over the teams is a tricky way to check if at least one of the
	// scripts necessary is missing and works because of the break further down.
	for ( ULONG i = 0; i < TEAM_GetNumAvailableTeams( ); i++ )
	{
		if ( ( GAMEMODE_GetCurrentFlags() & GMF_USETEAMITEM ) &&
			(( FBehavior::StaticCountTypedScripts( SCRIPT_Pickup ) == 0 ) ||
			( FBehavior::StaticCountTypedScripts( TEAM_GetReturnScriptOffset( i ) ) == 0 )) )
		{
			if ( GAMEMODE_GetCurrentFlags() & GMF_USEFLAGASTEAMITEM )
			{
				POS_t Origin;
				TEAM_SetSimpleCTFSTMode( true );

				while ( (pItem = iterator.Next( )))
				{
					for ( ULONG i = 0; i < TEAM_GetNumAvailableTeams( ); i++ )
					{
						if ( pItem->GetClass( ) == TEAM_GetItem( i ))
						{
							Origin.x = pItem->x;
							Origin.y = pItem->y;
							Origin.z = pItem->z;

							TEAM_SetTeamItemOrigin( i, Origin );
						}
					}

					if ( pItem->IsKindOf( PClass::FindClass( "WhiteFlag" )))
					{
						Origin.x = pItem->x;
						Origin.y = pItem->y;
						Origin.z = pItem->z;

						TEAM_SetTeamItemOrigin( teams.Size( ), Origin );
					}
				}
			}
			// We found skulls but no flags. Set Skulltag mode.
			else
			{
				TEAM_SetSimpleCTFSTMode( true );

				while ( (pItem = iterator.Next( )))
				{
					for ( ULONG i = 0; i < TEAM_GetNumAvailableTeams( ); i++ )
					{
						if ( pItem->GetClass( ) == TEAM_GetItem( i ))
						{
							POS_t	Origin;

							Origin.x = pItem->x;
							Origin.y = pItem->y;
							Origin.z = pItem->z;

							TEAM_SetTeamItemOrigin( i, Origin );
						}
					}

					if ( pItem->IsKindOf( PClass::FindClass( "BlueSkull" )))
					{
						POS_t	Origin;

						// Replace this skull with skulltag mode's version of the skull.
						pNewSkull = Spawn( PClass::FindClass( "BlueSkullST" ), pItem->x, pItem->y, pItem->z, NO_REPLACE );
						if ( pNewSkull )
						{
							pNewSkull->flags &= ~MF_DROPPED;

							// [BB] If we replace a map spawned item, the new item still needs to
							// be considered map spawned. Otherwise it vanishes in a map reset.
							if ( pItem->STFlags & STFL_LEVELSPAWNED )
								pNewSkull->STFlags |= STFL_LEVELSPAWNED ;
						}

						Origin.x = pItem->x;
						Origin.y = pItem->y;
						Origin.z = pItem->z;

						TEAM_SetTeamItemOrigin( 0, Origin );
						pItem->Destroy( );
					}

					if ( pItem->IsKindOf( PClass::FindClass( "RedSkull" )))
					{
						POS_t	Origin;

						// Replace this skull with skulltag mode's version of the skull.
						pNewSkull = Spawn( PClass::FindClass( "RedSkullST" ), pItem->x, pItem->y, pItem->z, NO_REPLACE );
						if ( pNewSkull )
						{
							pNewSkull->flags &= ~MF_DROPPED;

							// [BB] If we replace a map spawned item, the new item still needs to
							// be considered map spawned. Otherwise it vanishes in a map reset.
							if ( pItem->STFlags & STFL_LEVELSPAWNED )
								pNewSkull->STFlags |= STFL_LEVELSPAWNED ;
						}

						Origin.x = pItem->x;
						Origin.y = pItem->y;
						Origin.z = pItem->z;

						TEAM_SetTeamItemOrigin( 1, Origin );
						pItem->Destroy( );
					}
				}
			}

			// [BB] See comment at the "team" loop.
			break;
		}
	}

	// Reset the status bar.
	if ( NETWORK_GetState( ) != NETSTATE_SERVER )
	{
		if ( StatusBar )
		{
			StatusBar->Destroy();
			StatusBar = NULL;
		}

		if ( gamestate == GS_TITLELEVEL )
			StatusBar = new DBaseStatusBar( 0 );
		else
			StatusBar = CreateStatusBar ();
		/* [BB] Moved to CreateStatusBar()
		else if ( gameinfo.gametype == GAME_Doom )
			StatusBar = CreateDoomStatusBar( );
		else if ( gameinfo.gametype == GAME_Heretic )
			StatusBar = CreateHereticStatusBar( );
		else if ( gameinfo.gametype == GAME_Hexen )
			StatusBar = CreateHexenStatusBar( );
		else if ( gameinfo.gametype == GAME_Strife )
			StatusBar = CreateStrifeStatusBar( );
		else
			StatusBar = new FBaseStatusBar( 0 );
		*/

		StatusBar->AttachToPlayer( &players[consoleplayer] );
		StatusBar->NewGame( );
	}

	// [BB] Since we possibly just changed the game mode, make sure that players are not on a team anymore
	// if the current game mode doesn't have teams.
	if ( ( GAMEMODE_GetCurrentFlags() & GMF_PLAYERSONTEAMS ) == false )
	{
		for ( ULONG ulIdx = 0; ulIdx < MAXPLAYERS; ulIdx++ )
			PLAYER_SetTeam( &players[ulIdx], teams.Size( ), true );
	}
	// [BB] If we are using teams and the teams are supposed to be selected automatically, select the team
	// for all non-spectator players that are not on a team yet now.
	else if ( dmflags2 & DF2_NO_TEAM_SELECT ) 
	{
		for ( ULONG ulIdx = 0; ulIdx < MAXPLAYERS; ulIdx++ )
		{
			if ( playeringame[ulIdx] && ( players[ulIdx].bSpectating == false ) && ( players[ulIdx].bOnTeam == false ) )
				PLAYER_SetTeam( &players[ulIdx], TEAM_ChooseBestTeamForPlayer( ), true );
		}
	}
}

//*****************************************************************************
//
bool GAME_ZPositionMatchesOriginal( AActor *pActor )
{
	fixed_t		Space;

	// Determine the Z position to spawn this actor in.
	if ( pActor->flags & MF_SPAWNCEILING )
		return ( pActor->z == ( pActor->Sector->ceilingplane.ZatPoint( pActor->x, pActor->y ) - pActor->height - ( pActor->SpawnPoint[2] )));
	else if ( pActor->flags2 & MF2_SPAWNFLOAT )
	{
		Space = pActor->Sector->ceilingplane.ZatPoint( pActor->x, pActor->y ) - pActor->height - pActor->Sector->floorplane.ZatPoint( pActor->x, pActor->y );
		if ( Space > ( 48 * FRACUNIT ))
		{
			Space -= ( 40 * FRACUNIT );
			if (( pActor->z >= MulScale8( Space, 0 ) + ( pActor->Sector->floorplane.ZatPoint( pActor->x, pActor->y ) + 40 * FRACUNIT )) ||
				( pActor->z <= MulScale8( Space, INT_MAX ) + ( pActor->Sector->floorplane.ZatPoint( pActor->x, pActor->y ) + 40 * FRACUNIT )))
			{
				return ( true );
			}
			return ( false );
		}
		else
			return ( pActor->z == pActor->Sector->floorplane.ZatPoint( pActor->x, pActor->y ));
	}
	else
		return ( pActor->z == ( pActor->Sector->floorplane.ZatPoint( pActor->x, pActor->y ) + ( pActor->SpawnPoint[2] )));
}

//*****************************************************************************
//
bool GAME_DormantStatusMatchesOriginal( AActor *pActor )
{
	// For objects that have just spawned, assume that their dormant status is fine.
	if ( pActor->ObjectFlags & OF_JustSpawned )
		return ( true );

	if (( pActor->flags3 & MF3_ISMONSTER ) &&
		(( pActor->health > 0 ) || ( pActor->flags & MF_ICECORPSE )))
	{
		if ( pActor->flags2 & MF2_DORMANT )
			return !!( pActor->SpawnFlags & MTF_DORMANT );
		else
			return (( pActor->SpawnFlags & MTF_DORMANT ) == false );
	}

	if ( pActor->GetClass( )->IsDescendantOf( PClass::FindClass( "ParticleFountain" )))
	{
		if (( pActor->effects & ( pActor->health << FX_FOUNTAINSHIFT )) == false )
			return !!( pActor->SpawnFlags & MTF_DORMANT );
		else
			return (( pActor->SpawnFlags & MTF_DORMANT ) == false );
	}

	return ( true );
}

//*****************************************************************************
//
void GAME_BackupLineProperties ( line_t *li )
{
	li->SavedSpecial = li->special;
	li->SavedFlags = li->flags;
	li->SavedArgs[0] = li->args[0];
	li->SavedArgs[1] = li->args[1];
	li->SavedArgs[2] = li->args[2];
	li->SavedArgs[3] = li->args[3];
	li->SavedArgs[4] = li->args[4];
}

//*****************************************************************************
//
// Ugh.
void P_LoadBehavior( MapData *pMap );

void GAME_ResetScripts ( )
{
	// [AK] Reset all world and global ACS variables if ZACOMPATF_RESET_GLOBALVARS_ON_MAPRESET is on.
	if ( zacompatflags & ZACOMPATF_RESET_GLOBALVARS_ON_MAPRESET )
		P_ClearACSVars( true );

	// Unload the ACS scripts so we can reload them.
	FBehavior::StaticUnloadModules( );
	if ( DACSThinker::ActiveThinker != NULL )
	{
		// [BB] Stop and destroy all active ACS scripts.
		DACSThinker::ActiveThinker->StopAndDestroyAllScripts();
	}

	// Open the current map and load its BEHAVIOR lump.
	MapData *pMap = P_OpenMapData( level.MapName, false );
	if ( pMap == NULL )
		I_Error( "GAME_ResetMap: Unable to open map '%s'\n", level.MapName.GetChars() );
	else if ( pMap->HasBehavior )
		P_LoadBehavior( pMap );

	// Run any default scripts that needed to be run.
	FBehavior::StaticLoadDefaultModules( );

	// Restart running any open scripts on this map, since we just destroyed them all!
	// [BB] The server instructs the clients to start the CLIENTSIDE open scripts.
	if ( NETWORK_InClientMode() == false )
		FBehavior::StaticStartTypedScripts( SCRIPT_Open, NULL, false );

	delete ( pMap );
}

static void GAME_ResetActorUDMFValues(AActor *oldActor, AActor *newActor)
{
	// [BOF] Sanity check to make sure the actors exist.
	if (oldActor == nullptr || newActor == nullptr)
		return;

	// [BOF] Transfer the saved values from the old actor onto the new actor and then set those values for the new actor.
	if (newActor != oldActor)
	{
		// [Doruk-Aksoy] The saved values live off the actor now (features/actor-layout); the same fields as before are copied.
		const ZxMapResetState &from = oldActor->Saved();
		ZxMapResetState &to = newActor->SavedForWrite();
		to.savedUserVars		= from.savedUserVars;
		to.SavedPitch			= from.SavedPitch;
		to.SavedRoll			= from.SavedRoll;
		to.SavedScaleX			= from.SavedScaleX;
		to.SavedScaleY			= from.SavedScaleY;
		to.SavedRenderStyle		= from.SavedRenderStyle;
		to.SavedAlpha			= from.SavedAlpha;
		to.SavedFillColor		= from.SavedFillColor;
		to.SavedGravity			= from.SavedGravity;
		to.SavedScore			= from.SavedScore;
		to.SavedHealth			= from.SavedHealth;
		to.SavedConversation	= from.SavedConversation;
		to.SavedFloatBobPhase	= from.SavedFloatBobPhase;
		to.SavedSeeBlocks		= from.SavedSeeBlocks;
		to.SavedDiesAtSpawn		= from.SavedDiesAtSpawn;
		// [Doruk-Aksoy] features/udmf-keys: the start health a UDMF health factor gave it, which a raise heals it back to.
		newActor->SetExt(&ZxActorExt::StartHealth, oldActor->Ext().StartHealth);
	}

	newActor->ResetUserVars();

	const ZxMapResetState &saved = oldActor->Saved();
	newActor->pitch				= saved.SavedPitch;
	newActor->roll				= (angle_t)(saved.SavedRoll);
	newActor->scaleX			= saved.SavedScaleX;
	newActor->scaleY			= saved.SavedScaleY;
	newActor->RenderStyle		= saved.SavedRenderStyle;
	newActor->alpha				= saved.SavedAlpha;
	newActor->SetExt(&ZxActorExt::fillcolor, saved.SavedFillColor);
	newActor->gravity			= saved.SavedGravity;
	newActor->SetExt(&ZxActorExt::Score, saved.SavedScore);
	newActor->health			= saved.SavedHealth;
	newActor->SetExt(&ZxActorExt::Conversation, saved.SavedConversation);
	newActor->FloatBobPhase		= saved.SavedFloatBobPhase;
	newActor->SetExt(&ZxActorExt::fua_seeBlocks, saved.SavedSeeBlocks);
	// [Doruk-Aksoy] features/udmf-keys: a map's gravity 0 floats the thing again, which its class alone would not.
	if (saved.SavedGravity == 0 && newActor->GetDefault()->gravity != 0)
		newActor->flags |= MF_NOGRAVITY;
}

static void GAME_ResetActorUDMFValues(AActor *actor)
{
	GAME_ResetActorUDMFValues( actor, actor );
}

// [Doruk-Aksoy] features/udmf-keys: a respawned map thing's health once its spawn flags ran, which already hold any doublehealth, and a thing placed dead dying again.
static void GAME_FinishResetSpawn(AActor *actor)
{
	actor->health = actor->Saved().SavedHealth;
	if (actor->Saved().SavedDiesAtSpawn)
		P_DieFromSpawn(actor);
}

void DECAL_ClearDecals( void );
FPolyObj *GetPolyobjByIndex( ULONG ulPoly );

// [MGOOOOOO] The mover a map reset ends next, doors first, as a client told of a move's end takes the first move it finds and a door is one.
static DPolyAction *GAME_NextPolyAction( const FPolyObj *pPoly )
{
	for ( DPolyAction *pAction = pPoly->snapActions; pAction != NULL; pAction = pAction->m_SnapNext )
	{
		if ( pAction->IsKindOf( RUNTIME_CLASS( DPolyDoor )))
			return pAction;
	}
	return ( pPoly->specialdata != NULL ) ? pPoly->specialdata : pPoly->snapActions;
}

void GAME_ResetMap( bool bRunEnterScripts )
{
	ULONG							ulIdx;
	level_info_t					*pLevelInfo;
	bool							bSendSkyUpdate;
//	sector_t						*pSector;
//	fixed_t							Space;
	AActor							*pActor;
	AActor							*pNewActor;
	AActor							*pActorInfo;
	fixed_t							X;
	fixed_t							Y;
	fixed_t							Z;
	TThinkerIterator<AActor>		ActorIterator;
	TArray<AActor *>				untouchedActors;
	// [Kaori-Chani] features/net-snapshot: whether the default skybox moved to a new actor.
	bool							bDefaultSkyboxMoved = false;

	// Unload decals.
	DECAL_ClearDecals( );
	zx::gamecopy::NoteMapLoaded( );	// [Doruk-Aksoy] features/gamecopy: the reset rewrites the map past the setters

	// [BB] Possibly reset level time to 0.
	if ( GAMEMODE_GetCurrentFlags() & GMF_MAPRESET_RESETS_MAPTIME )
		level.time = 0;

	// [BB] The effect of MapRevealer needs to be reset manually.
	level.flags2 &= ~LEVEL2_ALLMAP;

	// [BB] If MAPINFO didn't tell us to start lightning, make sure all lightning is stopped now.
	if ( !(level.flags & LEVEL_STARTLIGHTNING) )
		P_ForceLightning( 2 );

	// [BB] Reset special stuff for the current gamemode, like control point ownership in Domination.
	GAMEMODE_ResetSpecalGamemodeStates();

	// [BB] If a PowerTimeFreezer was in effect, the sound could be paused. Make sure that it is resumed.
	S_ResumeSound( false );

	// [AK] Stop any unattached sounds that are still playing. The server doesn't need to do this.
	if ( NETWORK_GetState( ) != NETSTATE_SERVER )
		S_StopAllUnattachedSounds( );

	// [AK] Also make sure that the game isn't frozen.
	level.flags2 &= ~LEVEL2_FROZEN;

	// [Doruk-Aksoy] A round starts clean, the song at its own volume and the post-process shaders as GLDEFS has them, on the server and on each client resetting its own.
	level.SetMusicVolume( 1.f );
	if ( zx::net::IsServer( ))
		SERVER_SetMapMusicVolume( 1.f );
	zx::acsshaders::ResetLevelShaders( );
	zx::viewfog::ResetLevelViewFog( );
	zx::actormaterials::ResetRound( );
	zx::levelexit::Clear( );	// [Doruk-Aksoy] features/level-exit: the scripts waiting to resume the held exit go with the reset

	// [BB] We are going to reset the map now, so any request for a reset is fulfilled.
	g_bResetMap = false;

	// [Dusk] Clear list of keys found now.
	g_keysFound.Clear();

	// [BB] itemcount and secretcount are not synced between client and server, so just reset them here.
	for ( ULONG ulIdx = 0; ulIdx < MAXPLAYERS; ++ulIdx )
	{
		players[ulIdx].itemcount = 0;
		players[ulIdx].secretcount = 0;

		// [AK] Also reset the player's death count, except in (T)LMS.
		if (( lastmanstanding == false ) && ( teamlms == false ))
			players[ulIdx].ulDeathCount = 0;
	}

	// [BB] Destroy all lighting effects that were not spawned by the map.
	{
		TThinkerIterator<DLighting>		Iterator;
		DLighting						*pEffect;

		while (( pEffect = Iterator.Next( )) != NULL )
		{
			if ( pEffect->bNotMapSpawned == true )
			{
				pEffect->GetSector()->lightlevel = pEffect->GetSector()->SavedLightLevel;
				pEffect->Destroy( );
			}
		}
	}

	// This is all we do in client mode.
	if ( NETWORK_InClientMode() )
	{
		// [Kaori-Chani] features/net-snapshot: the server's reset writes follow, so planes it
		// owns must take them; the test is inside.
		zx::netsnapshot::MoverResetBegin( );

		// [BB] Clients still need to reset the automap.
		for ( ulIdx = 0; ulIdx < (ULONG)numlines; ulIdx++ )
			lines[ulIdx].flags &= ~ ML_MAPPED;

		// [BB] Remove all CLIENTSIDEONLY actors not spawned by the map.
		while (( pActor = ActorIterator.Next( )) != NULL )
		{
			if ( ( ( pActor->STFlags & STFL_LEVELSPAWNED ) == false ) && ( pActor->NetworkFlags & NETFL_CLIENTSIDEONLY ) )
			{
				// [BB] This caused problems on the non-client code, so until we discover what
				// exactly happnes there, just do the same workaround here.
				if( !pActor->IsKindOf( RUNTIME_CLASS( ADynamicLight ) ) )
				{
					// [AK] Stop any sounds from this actor before destroying it.
					S_StopAllSoundsFromActor( pActor );
					pActor->Destroy( );
				}

				continue;
			}

			// [BB] ALLOWCLIENTSPAWN actors spawned by the map are supposed to stay untouched. Some mods ignore
			// this restriction. To work around some problems caused by this, we reset their args. In particular,
			// this is helpful for DynamicLight tricks.
			if ( ( pActor->STFlags & STFL_LEVELSPAWNED ) && ( pActor->NetworkFlags & NETFL_ALLOWCLIENTSPAWN ) )
				for ( int i = 0; i < 5; ++i )
					pActor->args[i] = pActor->Saved().SavedArgs[i];
		}

		// [BB] Clients may be running CLIENTSIDE scripts, so we also need to reset ACS scripts on the clients.
		GAME_ResetScripts ( );
		return;
	}

	// [Kaori-Chani] features/net-snapshot: every polyobject as it stands, before the reset
	// below moves them back, so a record describes what the reset then undoes.
	for ( int i = 0; i < po_NumPolyobjs; ++i )
		zx::netsnapshot::PolyCapture( &polyobjs[i], false );

	// [BB] Reset the polyobjs.
	for ( ulIdx = 0; ulIdx <= static_cast<unsigned> (po_NumPolyobjs); ulIdx++ )
	{
		FPolyObj *pPoly = GetPolyobjByIndex( ulIdx );
		if ( pPoly == NULL )
			continue;

		// [BB] Is this object being moved?
		// [MGOOOOOO] By any mover, as one that overrides another leaves that one on its way beneath it.
		while ( DPolyAction *pPolyAction = GAME_NextPolyAction( pPoly ))
		{
			// [WS] We have a poly object door, lets destroy it.
			if ( pPolyAction->IsKindOf ( RUNTIME_CLASS( DPolyDoor ) ) )
			{
				// [WS] Tell clients to destroy the door.
				if ( NETWORK_GetState( ) == NETSTATE_SERVER )
					SERVERCOMMANDS_DestroyPolyDoor( pPolyAction->GetPolyObj() );
			}
			// [BB] We also have to destroy all other movers.
			// [EP/TP] Ensure 'DestroyMovePoly' is called on the poly movers, not on the poly rotors.
			else if ( pPolyAction->IsKindOf ( RUNTIME_CLASS( DMovePoly ) ) )
			{
				// [BB] Tell clients to destroy this mover.
				if ( NETWORK_GetState( ) == NETSTATE_SERVER )
					SERVERCOMMANDS_DestroyMovePoly( pPolyAction->GetPolyObj() );
			}
			// [EP/TP] Deal with the poly rotors, too.
			else if ( pPolyAction->IsKindOf ( RUNTIME_CLASS( DRotatePoly ) ) )
			{
				if ( NETWORK_GetState( ) == NETSTATE_SERVER )
					SERVERCOMMANDS_DestroyRotatePoly( pPolyAction->GetPolyObj() );
			}
			// [MGOOOOOO] A move to a place ends on each client as the sliding door it was told as, and where the reset puts the polyobject follows below.
			zx::netsnapshot::PolySendSlideEnd( pPolyAction );

			// [BB] Tell clients to destroy the door and stop its sound.
			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
				SERVERCOMMANDS_StopPolyobjSound( pPolyAction->GetPolyObj() );

			// [BB] Stop all sounds associated with this object.
			SN_StopSequence( pPoly );
			pPolyAction->Destroy();

			// [BB] We have destoyed the mover, so remove the pointer to it from the polyobj.
			pPoly->specialdata = NULL;
		}

		if ( pPoly->bMoved )
		{

			const LONG lDeltaX = (const LONG)(pPoly->SavedStartSpot[0] - pPoly->StartSpot.x);
			const LONG lDeltaY = (const LONG)(pPoly->SavedStartSpot[1] - pPoly->StartSpot.y);

			pPoly->MovePolyobj( lDeltaX, lDeltaY, true );
			pPoly->bMoved = false;

			// [BB] If we're the server, tell clients about this polyobj reset.
			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
				SERVERCOMMANDS_SetPolyobjPosition( pPoly->tag );
		}

		if ( pPoly->bRotated )
		{
			// [BB] AFAIK a polyobj always starts with angle 0;
			const LONG lDeltaAngle = 0 - pPoly->angle;

			pPoly->RotatePolyobj( lDeltaAngle );
			pPoly->bRotated = false;

			// [BB] If we're the server, tell clients about this polyobj reset.
			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
				SERVERCOMMANDS_SetPolyobjRotation( pPoly->tag );
		}

		// [MGOOOOOO] The record that ends a move cut short above says where the reset put the polyobject, or it would take each client's back to where it was cut.
		zx::netsnapshot::PolyCapture( pPoly, false );
	}

	// [Doruk-Aksoy] features/portals: retargeted line portals lead where the map set them up again.
	P_ResetLinePortals( zx::netreplication::TouchRetargetedLine );

	for ( ulIdx = 0; ulIdx < (ULONG)numlines; ulIdx++ )
	{
		// Reset the line's special.
		lines[ulIdx].special = lines[ulIdx].SavedSpecial;
		lines[ulIdx].args[0] = lines[ulIdx].SavedArgs[0];
		lines[ulIdx].args[1] = lines[ulIdx].SavedArgs[1];
		lines[ulIdx].args[2] = lines[ulIdx].SavedArgs[2];
		lines[ulIdx].args[3] = lines[ulIdx].SavedArgs[3];
		lines[ulIdx].args[4] = lines[ulIdx].SavedArgs[4];

		// Also, restore any changed textures.
		if ( lines[ulIdx].TexChangeFlags != 0 )
		{
			if ( lines[ulIdx].sidedef[0] != NULL )
			{
				lines[ulIdx].sidedef[0]->SetTexture(side_t::top, lines[ulIdx].sidedef[0]->textures[side_t::top].SavedTexture);
				lines[ulIdx].sidedef[0]->SetTexture(side_t::mid, lines[ulIdx].sidedef[0]->textures[side_t::mid].SavedTexture);
				lines[ulIdx].sidedef[0]->SetTexture(side_t::bottom, lines[ulIdx].sidedef[0]->textures[side_t::bottom].SavedTexture);
			}

			if ( lines[ulIdx].sidedef[1] != NULL )
			{
				lines[ulIdx].sidedef[1]->SetTexture(side_t::top, lines[ulIdx].sidedef[1]->textures[side_t::top].SavedTexture);
				lines[ulIdx].sidedef[1]->SetTexture(side_t::mid, lines[ulIdx].sidedef[1]->textures[side_t::mid].SavedTexture);
				lines[ulIdx].sidedef[1]->SetTexture(side_t::bottom, lines[ulIdx].sidedef[1]->textures[side_t::bottom].SavedTexture);
			}

			// If we're the server, tell clients about this texture change.
			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
				zx::netreplication::TouchLine( ulIdx );

			// Mark the texture as no being changed.
			lines[ulIdx].TexChangeFlags = 0;
		}

		// [AK] Check if we need to restore this line's texture offsets or scale.
		for ( int side = 0; side <= 1; side++ )
		{
			// [AK] Don't update this side if it doesn't exist.
			if ( lines[ulIdx].sidedef[side] == NULL )
				continue;

			for ( int position = side_t::top; position <= side_t::bottom; position++ )
			{
				side_t::part *texture = &lines[ulIdx].sidedef[side]->textures[position];

				// [AK] Restore the line's texture offset if they changed.
				if (( texture->xoffset != texture->SavedXOffset ) || ( texture->yoffset != texture->SavedYOffset ))
				{
					texture->xoffset = texture->SavedXOffset;
					texture->yoffset = texture->SavedYOffset;

					// [AK] If we're the server, tell clients about this offset change.
					if ( NETWORK_GetState( ) == NETSTATE_SERVER )
						SERVERCOMMANDS_SetLineTextureOffset( ulIdx, side, position );
				}

				// [AK] Restore the line's texture scale if it changed.
				if (( texture->xscale != texture->SavedXScale ) || ( texture->yscale != texture->SavedYScale ))
				{
					texture->xscale = texture->SavedXScale;
					texture->yscale = texture->SavedYScale;

					// [AK] If we're the server, tell clients about this scale change.
					if ( NETWORK_GetState( ) == NETSTATE_SERVER )
						SERVERCOMMANDS_SetLineTextureScale( ulIdx, side, position );
				}
			}

			// [Doruk-Aksoy] The offsets and scales put back above are written directly, so the render copy is told.
			lines[ulIdx].sidedef[side]->NoteChanged( );
		}

		// Restore the line's alpha if it changed.
		if ( lines[ulIdx].Alpha != lines[ulIdx].SavedAlpha )
		{
			lines[ulIdx].Alpha = lines[ulIdx].SavedAlpha;

			// If we're the server, tell clients about this alpha change.
			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
				zx::netreplication::TouchLine( ulIdx );
		}

		// Restore the line's blocking status and the ML_ADDTRANS setting.
		if ( lines[ulIdx].flags != lines[ulIdx].SavedFlags )
		{
			lines[ulIdx].flags = lines[ulIdx].SavedFlags;

			// If we're the server, tell clients about this blocking change and the ML_ADDTRANS setting.
			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
				zx::netreplication::TouchLine( ulIdx );
		}
	}

	// [Doruk-Aksoy] features/destructible: every line's, part's and group's health back to the map's.
	zx::destructible::ResetHealth( );

	// Restore sector heights, flat changes, light changes, etc.
	for ( ulIdx = 0; ulIdx < (ULONG)numsectors; ulIdx++ )
	{
/*
		if (( sectors[ulIdx].ceilingplane.a != sectors[ulIdx].SavedCeilingPlane.a ) ||
			( sectors[ulIdx].ceilingplane.b != sectors[ulIdx].SavedCeilingPlane.b ) ||
			( sectors[ulIdx].ceilingplane.c != sectors[ulIdx].SavedCeilingPlane.c ) ||
			( sectors[ulIdx].ceilingplane.ic != sectors[ulIdx].SavedCeilingPlane.ic ))
		{
			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
				SERVERCOMMANDS_SetSectorCeilingPlaneSlope( ulIdx );
		}
*/
		if ( sectors[ulIdx].bCeilingHeightChange )
		{
			sectors[ulIdx].ceilingplane = sectors[ulIdx].SavedCeilingPlane;
			sectors[ulIdx].SetPlaneTexZ(sector_t::ceiling, sectors[ulIdx].SavedCeilingTexZ);
			sectors[ulIdx].bCeilingHeightChange = false;

			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
				SERVERCOMMANDS_SetSectorCeilingPlane( ulIdx );
		}
/*
		if (( sectors[ulIdx].floorplane.a != sectors[ulIdx].floorplane.a ) ||
			( sectors[ulIdx].floorplane.b != sectors[ulIdx].floorplane.b ) ||
			( sectors[ulIdx].floorplane.c != sectors[ulIdx].floorplane.c ) ||
			( sectors[ulIdx].floorplane.ic != sectors[ulIdx].floorplane.ic ))
		{
			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
				SERVERCOMMANDS_SetSectorFloorPlaneSlope( ulIdx );
		}
*/
		if ( sectors[ulIdx].bFloorHeightChange )
		{
			sectors[ulIdx].floorplane = sectors[ulIdx].SavedFloorPlane;
			sectors[ulIdx].SetPlaneTexZ(sector_t::floor, sectors[ulIdx].SavedFloorTexZ);
			sectors[ulIdx].bFloorHeightChange = false;
			// [BB] Break any stair locks. This does not happen when the corresponding movers are destroyed.
			sectors[ulIdx].stairlock = 0;
			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
				SERVERCOMMANDS_SetSectorFloorPlane( ulIdx );
		}

		if ( sectors[ulIdx].bFlatChange )
		{
			sectors[ulIdx].SetTexture(sector_t::floor, sectors[ulIdx].SavedFloorPic);
			sectors[ulIdx].SetTexture(sector_t::ceiling, sectors[ulIdx].SavedCeilingPic);
			sectors[ulIdx].bFlatChange = false;

			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
				zx::netreplication::TouchSector( ulIdx );
		}

		if ( sectors[ulIdx].bLightChange )
		{
			sectors[ulIdx].lightlevel = sectors[ulIdx].SavedLightLevel;
			sectors[ulIdx].bLightChange = false;

			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
				SERVERCOMMANDS_SetSectorLightLevel( ulIdx );
		}

		if ( sectors[ulIdx].ColorMap != sectors[ulIdx].SavedColorMap )
		{
			sectors[ulIdx].ColorMap = sectors[ulIdx].SavedColorMap;

			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
			{
				zx::netreplication::TouchSector( ulIdx );
				zx::netreplication::TouchSector( ulIdx );
			}
		}

		if (( sectors[ulIdx].SavedFloorXOffset != sectors[ulIdx].GetXOffset(sector_t::floor) ) ||
			( sectors[ulIdx].SavedFloorYOffset != sectors[ulIdx].GetYOffset(sector_t::floor,false) ) ||
			( sectors[ulIdx].SavedCeilingXOffset != sectors[ulIdx].GetXOffset(sector_t::ceiling) ) ||
			( sectors[ulIdx].SavedCeilingYOffset != sectors[ulIdx].GetYOffset(sector_t::ceiling,false) ))
		{
			sectors[ulIdx].SetXOffset(sector_t::floor, sectors[ulIdx].SavedFloorXOffset);
			sectors[ulIdx].SetYOffset(sector_t::floor, sectors[ulIdx].SavedFloorYOffset);
			sectors[ulIdx].SetXOffset(sector_t::ceiling, sectors[ulIdx].SavedCeilingXOffset);
			sectors[ulIdx].SetYOffset(sector_t::ceiling, sectors[ulIdx].SavedCeilingYOffset);

			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
				SERVERCOMMANDS_SetSectorPanning( ulIdx );
		}

		if (( sectors[ulIdx].SavedFloorXScale != sectors[ulIdx].GetXScale(sector_t::floor) ) ||
			( sectors[ulIdx].SavedFloorYScale != sectors[ulIdx].GetYScale(sector_t::floor) ) ||
			( sectors[ulIdx].SavedCeilingXScale != sectors[ulIdx].GetXScale(sector_t::ceiling) ) ||
			( sectors[ulIdx].SavedCeilingYScale != sectors[ulIdx].GetYScale(sector_t::ceiling) ))
		{
			sectors[ulIdx].SetXScale(sector_t::floor, sectors[ulIdx].SavedFloorXScale);
			sectors[ulIdx].SetYScale(sector_t::floor, sectors[ulIdx].SavedFloorYScale);
			sectors[ulIdx].SetXScale(sector_t::ceiling, sectors[ulIdx].SavedCeilingXScale);
			sectors[ulIdx].SetYScale(sector_t::ceiling, sectors[ulIdx].SavedCeilingYScale);

			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
				zx::netreplication::TouchSector( ulIdx );
		}

		if (( sectors[ulIdx].SavedFloorAngle != sectors[ulIdx].GetAngle(sector_t::floor,false) ) ||
			( sectors[ulIdx].SavedCeilingAngle != sectors[ulIdx].GetAngle(sector_t::ceiling,false) ))
		{
			sectors[ulIdx].SetAngle(sector_t::floor, sectors[ulIdx].SavedFloorAngle);
			sectors[ulIdx].SetAngle(sector_t::ceiling, sectors[ulIdx].SavedCeilingAngle);

			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
				zx::netreplication::TouchSector( ulIdx );
		}

		if (( sectors[ulIdx].SavedBaseFloorAngle != sectors[ulIdx].planes[sector_t::floor].xform.base_angle ) ||
			( sectors[ulIdx].SavedBaseFloorYOffset != sectors[ulIdx].planes[sector_t::floor].xform.base_yoffs ) ||
			( sectors[ulIdx].SavedBaseCeilingAngle != sectors[ulIdx].planes[sector_t::ceiling].xform.base_angle ) ||
			( sectors[ulIdx].SavedBaseCeilingYOffset != sectors[ulIdx].planes[sector_t::ceiling].xform.base_yoffs ))
		{
			sectors[ulIdx].planes[sector_t::floor].xform.base_angle = sectors[ulIdx].SavedBaseFloorAngle;
			sectors[ulIdx].planes[sector_t::floor].xform.base_yoffs = sectors[ulIdx].SavedBaseFloorYOffset;
			sectors[ulIdx].planes[sector_t::ceiling].xform.base_angle = sectors[ulIdx].SavedBaseCeilingAngle;
			sectors[ulIdx].planes[sector_t::ceiling].xform.base_yoffs = sectors[ulIdx].SavedBaseCeilingYOffset;

			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
				SERVERCOMMANDS_SetSectorAngleYOffset( ulIdx );
		}

		if (( sectors[ulIdx].SavedFriction != sectors[ulIdx].friction ) ||
			( sectors[ulIdx].SavedMoveFactor != sectors[ulIdx].movefactor ))
		{
			sectors[ulIdx].friction = sectors[ulIdx].SavedFriction;
			sectors[ulIdx].movefactor = sectors[ulIdx].SavedMoveFactor;

			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
				zx::netreplication::TouchSector( ulIdx );
		}

		if ( sectors[ulIdx].SavedGravity != sectors[ulIdx].gravity )
		{
			sectors[ulIdx].gravity = sectors[ulIdx].SavedGravity;

			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
				zx::netreplication::TouchSector( ulIdx );
		}

		// [Doruk-Aksoy] A script's SetSectorTerrain gives back the map's own.
		if (( sectors[ulIdx].SavedTerrainnum[sector_t::floor] != sectors[ulIdx].terrainnum[sector_t::floor] ) ||
			( sectors[ulIdx].SavedTerrainnum[sector_t::ceiling] != sectors[ulIdx].terrainnum[sector_t::ceiling] ))
		{
			sectors[ulIdx].terrainnum[sector_t::floor] = sectors[ulIdx].SavedTerrainnum[sector_t::floor];
			sectors[ulIdx].terrainnum[sector_t::ceiling] = sectors[ulIdx].SavedTerrainnum[sector_t::ceiling];

			if ( zx::net::IsServer( ))
				zx::netreplication::TouchSector( ulIdx );
		}

		if ( sectors[ulIdx].SavedSpecial != sectors[ulIdx].special )
		{
			sectors[ulIdx].special = sectors[ulIdx].SavedSpecial;

			// [BB] If we're the server, tell clients about the special (at least necessary for secrets).
			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
				zx::netreplication::TouchSector( ulIdx );
		}

		// [Doruk-Aksoy] features/sector-damage: the damage fields back as the map began, which clients take for the damage tint.
		if ( P_SameSectorDamage( sectors[ulIdx].SavedDamage, sectors[ulIdx].damage ) == false )
		{
			sectors[ulIdx].damage = sectors[ulIdx].SavedDamage;
			zx::netreplication::TouchSector( ulIdx );
		}

		if (( sectors[ulIdx].SavedCeilingReflect != sectors[ulIdx].reflect[sector_t::ceiling] ) ||
			( sectors[ulIdx].SavedFloorReflect != sectors[ulIdx].reflect[sector_t::floor] ))
		{
			sectors[ulIdx].reflect[sector_t::ceiling] = sectors[ulIdx].SavedCeilingReflect;
			sectors[ulIdx].reflect[sector_t::floor] = sectors[ulIdx].SavedFloorReflect;

			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
				zx::netreplication::TouchSector( ulIdx );
		}

		// [MGOOOOOO] A script's SetFogDensity and SetSectorGlow give back the map's own.
		if ( sectors[ulIdx].SavedFogDensity != sectors[ulIdx].FogDensity )
		{
			sectors[ulIdx].FogDensity = sectors[ulIdx].SavedFogDensity;
			zx::netreplication::TouchSector( ulIdx );
		}

		for ( int pos = sector_t::floor; pos <= sector_t::ceiling; pos++ )
		{
			sector_t::splane &plane = sectors[ulIdx].planes[pos];
			if (( sectors[ulIdx].SavedGlowColor[pos] != plane.GlowColor ) || ( sectors[ulIdx].SavedGlowHeight[pos] != plane.GlowHeight ))
			{
				plane.GlowColor = sectors[ulIdx].SavedGlowColor[pos];
				plane.GlowHeight = sectors[ulIdx].SavedGlowHeight[pos];
				zx::netreplication::TouchSector( ulIdx );
			}
		}

		// [Dusk] Reset 3d midtextures
		// [MGOOOOOO] The loop over the lines has their offsets back already, and a client, which moves them with each plane written above, is told them after it.
		if ( sectors[ulIdx].e ) {
			const extsector_t::midtex::plane* planes[2] = {
				&(sectors[ulIdx].e->Midtex.Floor),
				&(sectors[ulIdx].e->Midtex.Ceiling)
			};

			for ( int i = 0; i <= 1; i++ ) {
				if ( !planes[i]->MoveDistance )
					continue;

				P_Settle3dMidtex( &sectors[ulIdx], !!i );
				if ( NETWORK_GetState( ) != NETSTATE_SERVER )
					continue;
				for ( unsigned int k = 0; k < planes[i]->AttachedLines.Size( ); k++ )
					for ( int side = 0; side <= 1; side++ )
						SERVERCOMMANDS_SetLineTextureOffset( ULONG( planes[i]->AttachedLines[k] - lines ), side, side_t::mid );
			}
		}
	}

	// [rc4l] Adapted from zandronum@0f08c6c87089ebe02eb64e6d4ee295caa5980cf0: each 3D-floored sector's light list is renewed once every plane is back, its own and its 3D floors'.
	for ( ulIdx = 0; ulIdx < (ULONG)numsectors; ulIdx++ )
	{
		if ( sectors[ulIdx].e && sectors[ulIdx].e->XFloor.ffloors.Size( ) )
			P_Recalculate3DFloors( &sectors[ulIdx] );
	}

	// Reset the sky properties of the map.
	pLevelInfo = level.info;//FindLevelInfo( level.MapName );
	if ( pLevelInfo )
	{
		bSendSkyUpdate = false;
		// [rc4l] uzdoom@65e8563cf: the level's sky IS the resolved texture id now, so compare ids
		// rather than names -- which is also more correct, since two names that resolve to the same
		// texture are the same sky and no longer trigger a pointless broadcast.
		FString sky2Name = pLevelInfo->SkyPic2;
		if ( sky2Name.IsEmpty() )
			sky2Name = pLevelInfo->SkyPic1;

		const FTextureID newSky1 = TexMan.GetTexture( pLevelInfo->SkyPic1, FTexture::TEX_Wall, FTextureManager::TEXMAN_Overridable );
		const FTextureID newSky2 = TexMan.GetTexture( sky2Name, FTexture::TEX_Wall, FTextureManager::TEXMAN_Overridable );

		if (( level.skytexture1 != newSky1 ) || ( level.skytexture2 != newSky2 ))
			bSendSkyUpdate = true;

		level.skytexture1 = newSky1;
		level.skytexture2 = newSky2;
		sky1texture = level.skytexture1;
		sky2texture = level.skytexture2;

		R_InitSkyMap( );

		// If we're the server, tell clients to update their sky.
		if (( bSendSkyUpdate ) && ( NETWORK_GetState( ) == NETSTATE_SERVER ))
			SERVERCOMMANDS_SetMapSky( );

		// [EP] Reset also the sky scroll speed if needed.
		if ( level.skyspeed1 != pLevelInfo->skyspeed1 ) {
			level.skyspeed1 = pLevelInfo->skyspeed1;
			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
				SERVERCOMMANDS_SetMapSkyScrollSpeed( /*isSky1 =*/ true );
		}
		if ( level.skyspeed2 != pLevelInfo->skyspeed2 ) {
			level.skyspeed2 = pLevelInfo->skyspeed2;
			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
				SERVERCOMMANDS_SetMapSkyScrollSpeed( /*isSky1 =*/ false );
		}
	}

	// Reset the number of monsters killed,  items picked up, and found secrets on the level.
	level.killed_monsters = 0;
	level.found_items = 0;
	level.found_secrets = 0;
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
	{
		SERVERCOMMANDS_SetMapNumKilledMonsters( );
		SERVERCOMMANDS_SetMapNumFoundItems( );
		SERVERCOMMANDS_SetMapNumFoundSecrets( );
	}

	// [BB] Recount the total number of monsters. We can't just adjust the old
	// level.total_monsters value, since we lost track of monsters that were not spawned
	// by the map and removed during the game, e.g. killed lost souls spawned by a pain
	// elemental.
	level.total_monsters = 0;

	// Restart the map music.
	S_ChangeMusic( level.Music.GetChars(), level.musicorder );
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
	{
		SERVER_SetMapMusic( level.Music, level.musicorder );
		SERVERCOMMANDS_SetMapMusic( level.Music, level.musicorder );
	}

	// [BB] TThinkerIterator<AActor> doesn't seem to like if we create new actors while
	// iterating. So just create a list with all current actors and then go through it.
	TArray<AActor *> existingActors;
	while (( pActor = ActorIterator.Next( )) != NULL )
		existingActors.Push ( pActor );

	// Reload the actors on this level.
	for ( unsigned int i = 0; i < existingActors.Size(); ++i )
	{
		pActor = existingActors[i];

		// Don't reload players.
		// [BB] but reload voodoo dolls.
		if ( pActor->IsKindOf( RUNTIME_CLASS( APlayerPawn )) && pActor->player && ( pActor->player->mo == pActor ) )
			continue;

		// If this object belongs to someone's inventory, and it originally spawned on the
		// level, respawn the item in its original location, but don't take it out of the
		// player's inventory.
		if (( pActor->IsKindOf( RUNTIME_CLASS( AInventory ))) && 
			( static_cast<AInventory *>( pActor )->Owner ))
		{
			if ( pActor->STFlags & STFL_LEVELSPAWNED )
			{
				// Get the default information for this actor, so we can determine how to
				// respawn it.
				pActorInfo = pActor->GetDefault( );

				// Spawn the new actor.
				X = pActor->SpawnPoint[0];
				Y = pActor->SpawnPoint[1];

				// Determine the Z point based on its flags.
				if ( pActorInfo->flags & MF_SPAWNCEILING )
					Z = ONCEILINGZ;
				else if ( pActorInfo->flags2 & MF2_SPAWNFLOAT )
					Z = FLOATRANDZ;
				else if ( pActorInfo->flags2 & MF2_FLOATBOB )
					Z = pActor->Sector->e->XFloor.ffloors.Size() > 0 ? pActor->SpawnPoint[2] : pActor->floorz + pActor->SpawnPoint[2]; // [RK] Check if on 3dfloor
				else
					Z = ONFLOORZ;

				pNewActor = AActor::StaticSpawn( RUNTIME_TYPE( pActor ), X, Y, Z, NO_REPLACE, true );

				// Adjust the Z position after it's spawned.
				if ( Z == ONFLOORZ )
					pNewActor->z += pActor->SpawnPoint[2];
				else if ( Z == ONCEILINGZ )
					pNewActor->z -= pActor->SpawnPoint[2];

				// Inherit attributes from the old actor.
				pNewActor->SpawnPoint[0] = pActor->SpawnPoint[0];
				pNewActor->SpawnPoint[1] = pActor->SpawnPoint[1];
				pNewActor->SpawnPoint[2] = pActor->SpawnPoint[2];
				pNewActor->SpawnAngle = pActor->SpawnAngle;
				pNewActor->SpawnFlags = pActor->SpawnFlags;
				P_FindFloorCeiling ( pNewActor, FFCF_SAMESECTOR | FFCF_ONLY3DFLOORS | FFCF_3DRESTRICT );
				// [rc4l] Adapted from zandronum@28e63eb130d75a770e24a34373aab26973b76e37: the spawn angle in whole degrees, through the conversion P_SpawnMapThing uses.
				pNewActor->PrevAngle = pNewActor->angle = zx::map::ComputeMapThingAngle( pNewActor->SpawnAngle );
				pNewActor->tid = pActor->Saved().SavedTID;
				pNewActor->SavedForWrite().SavedTID = pActor->Saved().SavedTID;
				pNewActor->special = pActor->Saved().SavedSpecial;
				pNewActor->SavedForWrite().SavedSpecial = pActor->Saved().SavedSpecial;
				for ( int i = 0; i < 5; ++i )
				{
					pNewActor->args[i] = pActor->Saved().SavedArgs[i];
					pNewActor->SavedForWrite().SavedArgs[i] = pActor->Saved().SavedArgs[i];
				}
				pNewActor->AddToHash( );

				pNewActor->STFlags |= STFL_LEVELSPAWNED;

				// [BOF] Restore UDMF Variables given on Map Spawn.
				GAME_ResetActorUDMFValues(pActor, pNewActor);

				// Handle the spawn flags of the item.
				pNewActor->HandleSpawnFlags( );

				pNewActor->BeginPlay ();
				zx::cells::Refresh (pNewActor);	// [Doruk-Aksoy] features/blockmap-filter: BeginPlay may resize what it linked
				if (!(pNewActor->ObjectFlags & OF_EuthanizeMe))
				{
					pNewActor->LevelSpawned ();
				}
				GAME_FinishResetSpawn( pNewActor );

				// Spawn the new actor.
				if ( NETWORK_GetState( ) == NETSTATE_SERVER )
				{
					SERVERCOMMANDS_LevelSpawnThing( pNewActor );

					// Check and see if it's important that the client know the angle of the object.
					if ( pNewActor->angle != 0 )
						SERVERCOMMANDS_SetThingAngle( pNewActor );

					// [AK] Send the actor's pitch too if it's important for the client to know it.
					if ( pNewActor->pitch != 0 )
						SERVERCOMMANDS_MoveThing( pNewActor, CM_PITCH );
				}
			}

			continue;
		}

		// Destroy any actor not present when the map loaded.
		if (( pActor->STFlags & STFL_LEVELSPAWNED ) == false )
		{
			// If this is an item, decrement the total number of item on the level.
			if ( pActor->flags & MF_COUNTITEM )
				level.total_items--;

			// If we're the server, tell clients to delete the actor.
			// [AK] Also tell them to stop all sounds on the actor.
			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
			{
				SERVERCOMMANDS_StopAllSoundsOnThing( pActor );
				SERVERCOMMANDS_DestroyThing( pActor );
			}

			// [BB] Destroying lights here will result in crashes after the countdown
			// of a duel ends in skirmish. Has to be investigated.
			if( !pActor->IsKindOf( RUNTIME_CLASS( ADynamicLight ) ) )
			{
				// [AK] Stop any sounds from this actor before destroying it.
				S_StopAllSoundsFromActor( pActor );
				pActor->Destroy( );
			}

			continue;
		}

		// Get the default information for this actor, so we can determine how to
		// respawn it.
		pActorInfo = pActor->GetDefault( );

		// This item appears to be untouched; no need to respawn it.
		// [BOF] Check saved health instead.
		if ((( pActor->STFlags & STFL_POSITIONCHANGED ) == false ) &&
			( pActor->state == pActor->InitialState ) &&
			( GAME_DormantStatusMatchesOriginal( pActor )) &&
			( pActor->health == pActor->Saved().SavedHealth ))
		{
			if ( pActor->special != pActor->Saved().SavedSpecial )
				pActor->special = pActor->Saved().SavedSpecial;

			// [Dusk] Args must be reset too
			for ( ULONG i = 0; i < 5; ++i )
				if ( pActor->args[i] != pActor->Saved().SavedArgs[i] )
					pActor->args[i] = pActor->Saved().SavedArgs[i];

			// [BOF] Restore UDMF Variables given on Map Spawn.
			GAME_ResetActorUDMFValues(pActor);

			// [BB] This is a valid monster on the map, count it.
			if ( pActor->CountsAsKill( ) && !(pActor->flags & MF_FRIENDLY) )
				level.total_monsters++;

			// [Dusk] The TID may have changed, update that.
			if ( pActor->tid != pActor->Saved().SavedTID )
			{
				pActor->RemoveFromHash();
				pActor->tid = pActor->Saved().SavedTID;
				pActor->AddToHash();
			}

			untouchedActors.Push( pActor );
			continue;
		}

		// [BB] Special handling for PointPusher/PointPuller: We can't just destroy and respawn them
		// since DPushers may store a pointer to them and rely on this pointer. Instead of
		// adjusting the DPushers to new pointers (which would need additional netcode)
		// we just move the PointPusher/PointPuller to its original location.
		if ( ( pActor->GetClass()->TypeName == NAME_PointPusher ) || ( pActor->GetClass()->TypeName == NAME_PointPuller ) )
		{
			if ( ( pActor->x != pActor->SpawnPoint[0] )
				|| ( pActor->y != pActor->SpawnPoint[1] )
				|| ( pActor->z != pActor->SpawnPoint[2] ) )
			{
				pActor->SetOrigin ( pActor->SpawnPoint[0], pActor->SpawnPoint[1], pActor->SpawnPoint[2] );

				if ( NETWORK_GetState( ) == NETSTATE_SERVER )
					SERVERCOMMANDS_MoveThingExact( pActor, CM_X|CM_Y|CM_Z );
			}

			continue;
		}

		// Spawn the new actor.
		X = pActor->SpawnPoint[0];
		Y = pActor->SpawnPoint[1];

		// Determine the Z point based on its flags.
		if ( pActorInfo->flags & MF_SPAWNCEILING )
			Z = ONCEILINGZ;
		else if ( pActorInfo->flags2 & MF2_SPAWNFLOAT )
			Z = FLOATRANDZ;
		else if ( pActorInfo->flags2 & MF2_FLOATBOB )
			Z = pActor->Sector->e->XFloor.ffloors.Size() > 0 ? pActor->SpawnPoint[2] : pActor->floorz + pActor->SpawnPoint[2]; // [RK] Check if on 3dfloor
		else
			Z = ONFLOORZ;

		pNewActor = AActor::StaticSpawn( RUNTIME_TYPE( pActor ), X, Y, Z, NO_REPLACE, true );

		// [BB] This if fixes a server crash, if ambient sounds are currently playing
		// at the end of a countdown (DUEL start countdown for example).
		if( pNewActor != NULL ){
			// Adjust the Z position after it's spawned.
			if ( Z == ONFLOORZ )
				pNewActor->z += pActor->SpawnPoint[2];
			else if ( Z == ONCEILINGZ )
				pNewActor->z -= pActor->SpawnPoint[2];

			// Inherit attributes from the old actor.
			pNewActor->SpawnPoint[0] = pActor->SpawnPoint[0];
			pNewActor->SpawnPoint[1] = pActor->SpawnPoint[1];
			pNewActor->SpawnPoint[2] = pActor->SpawnPoint[2];
			pNewActor->SpawnAngle = pActor->SpawnAngle;
			pNewActor->SpawnFlags = pActor->SpawnFlags;
			P_FindFloorCeiling ( pNewActor, FFCF_SAMESECTOR | FFCF_ONLY3DFLOORS | FFCF_3DRESTRICT );
			// [rc4l] Adapted from zandronum@28e63eb130d75a770e24a34373aab26973b76e37: the spawn angle in whole degrees, through the conversion P_SpawnMapThing uses.
			pNewActor->PrevAngle = pNewActor->angle = zx::map::ComputeMapThingAngle( pNewActor->SpawnAngle );
			pNewActor->tid = pActor->Saved().SavedTID;
			pNewActor->SavedForWrite().SavedTID = pActor->Saved().SavedTID;
			pNewActor->special = pActor->Saved().SavedSpecial;
			pNewActor->SavedForWrite().SavedSpecial = pActor->Saved().SavedSpecial;
			for ( int i = 0; i < 5; ++i )
			{
				pNewActor->args[i] = pActor->Saved().SavedArgs[i];
				pNewActor->SavedForWrite().SavedArgs[i] = pActor->Saved().SavedArgs[i];
			}
			pNewActor->AddToHash( );

			// Just do this stuff for monsters.
			if ( pActor->flags & MF_COUNTKILL )
			{
				if ( pActor->SpawnFlags & MTF_AMBUSH )
					pNewActor->flags |= MF_AMBUSH;

				pNewActor->reactiontime = 18;

				pNewActor->TIDtoHate = pActor->TIDtoHate;
				pNewActor->SetExt(&ZxActorExt::LastLookActor, pActor->Ext().LastLookActor);
				pNewActor->LastLookPlayerNumber = pActor->LastLookPlayerNumber;
				pNewActor->flags3 |= pActor->flags3 & MF3_HUNTPLAYERS;
				pNewActor->flags4 |= pActor->flags4 & MF4_NOHATEPLAYERS;
			}

			pNewActor->flags &= ~MF_DROPPED;
			pNewActor->STFlags |= STFL_LEVELSPAWNED;

			// [BOF] If the default Skybox, then transfer to new the actor.
			// [Doruk-Aksoy] features/portals: every slot showing it moves, the default's among them.
			if (pActor->IsKindOf(RUNTIME_CLASS(ASkyViewpoint)))
			{
				ASkyViewpoint *const pOldBox = static_cast<ASkyViewpoint *>( pActor );
				if (P_GetDefaultSkybox() == pOldBox)
					bDefaultSkyboxMoved = true;
				P_MoveSkybox( pOldBox, static_cast<ASkyViewpoint *>( pNewActor ) );
			}

			// [BOF] Restore UDMF Variables given on Map Spawn.
			GAME_ResetActorUDMFValues(pActor, pNewActor);

			// Handle the spawn flags of the item.
			pNewActor->HandleSpawnFlags( );

			pNewActor->BeginPlay ();
			zx::cells::Refresh (pNewActor);	// [Doruk-Aksoy] features/blockmap-filter: BeginPlay may resize what it linked
			if (!(pNewActor->ObjectFlags & OF_EuthanizeMe))
			{
				pNewActor->LevelSpawned ();
			}
			GAME_FinishResetSpawn( pNewActor );

			// [BB] Potentially adjust the default flags of this actor.
			GAMEMODE_AdjustActorSpawnFlags ( pNewActor );

			// If the old actor counts as an item, remove it from the total item count
			// since it's being deleted.
			if ( pActor->flags & MF_COUNTITEM )
				level.total_items--;
			// Same thing for the total secret count.
			if ( pActor->flags5 & MF5_COUNTSECRET )
				level.total_secrets--;

			// Remove the old actor.
			if ( ( NETWORK_GetState( ) == NETSTATE_SERVER )
				// [BB] The server doesn't tell the clients about indefinitely hidden non-inventory actors during a full update.
				&& ( ( pActor->IsKindOf( RUNTIME_CLASS( AInventory ) ) )
					|| ( pActor->state != RUNTIME_CLASS( AInventory )->ActorInfo->FindState ("HideIndefinitely") ) ) )
			{
				// [AK] Also tell the clients to stop all sounds on the old actor.
				SERVERCOMMANDS_StopAllSoundsOnThing( pActor );
				SERVERCOMMANDS_DestroyThing( pActor );
			}

			// [BB] A voodoo doll needs to stay assigned to the corresponding player.
			if ( pActor->IsKindOf( RUNTIME_CLASS( APlayerPawn )) )
				pNewActor->player = pActor->player;
			// Tell clients to spawn the new actor.
			// [BB] Voodoo dolls are not spawned on the clients.
			else if ( NETWORK_GetState( ) == NETSTATE_SERVER )
			{
				SERVERCOMMANDS_LevelSpawnThing( pNewActor );
				// [BB] The clients assume that the current Z position of the actor is SpawnPoint[2].
				// If it's not, we need to inform them about the actual SpawnPoint.
				if ( pNewActor->z != pActor->SpawnPoint[2] )
					SERVERCOMMANDS_SetThingSpawnPoint( pNewActor, MAXPLAYERS, 0 );

				// Check and see if it's important that the client know the angle of the object.
				if ( pNewActor->angle != 0 )
					SERVERCOMMANDS_SetThingAngle( pNewActor );

				// [AK] Send the actor's pitch too if it's important for the client to know it.
				if ( pNewActor->pitch != 0 )
					SERVERCOMMANDS_MoveThing( pNewActor, CM_PITCH );

				// [BB] The server reset the args of the old actor, inform the clients about this.
				if ( ( pNewActor->args[0] != 0 )
					|| ( pNewActor->args[1] != 0 )
					|| ( pNewActor->args[2] != 0 )
					|| ( pNewActor->args[3] != 0 )
					|| ( pNewActor->args[4] != 0 ) )
					SERVERCOMMANDS_SetThingArguments( pNewActor );

				// [BB] The server copied the tid from the old actor, inform the clients about this.
				if ( pActor->tid != 0 )
					SERVERCOMMANDS_SetThingTID( pNewActor );

				// [BB] Since we called AActor::HandleSpawnFlags and GAMEMODE_AdjustActorSpawnFlags, we possibly need to let the clients know about its effects.
				SERVERCOMMANDS_UpdateThingFlagsNotAtDefaults( pNewActor, MAXPLAYERS, 0 );

				// [EP] AActor::HandleSpawnFlags might have changed the actor's alpha and the RenderStyle, too. If so, inform the clients.
				if ( pNewActor->alpha != pNewActor->GetDefault()->alpha )
					SERVERCOMMANDS_SetThingProperty( pNewActor, APROP_Alpha );
				if ( pNewActor->RenderStyle.AsDWORD != pNewActor->GetDefault()->RenderStyle.AsDWORD )
					SERVERCOMMANDS_SetThingProperty( pNewActor, APROP_RenderStyle );
				// [rc4l] MTF_DOUBLEHEALTH (uzdoom@580094a7924e) changes health in HandleSpawnFlags; forward it too.
				if ( pNewActor->health != pNewActor->GetDefault()->health )
					SERVERCOMMANDS_SetThingHealth( pNewActor );
			}

			// [AK] Stop any sounds from this actor before destroying it.
			S_StopAllSoundsFromActor( pActor );
			pActor->Destroy( );
		}
	}

	// [RK] This is ran for P_Setup but we need to run it here for resets.
	if (dmflags2 & DF2_NOCOUNTENDMONST)
	{
		TThinkerIterator<AActor> it;
		AActor* mo;

		while ((mo = it.Next()))
		{
			if (mo->flags & MF_COUNTKILL)
			{
				if (zx::sectordamage::ComputeNamedSpecial (mo->Sector->special, P_UdmfSectorSpecials ()) == zx::sectordamage::kEnd)
				{
					mo->ClearCounters();
				}
			}
		}
	}

	// [BB] Restore the special gamemode actors that were not spawned by the map, e.g. terminator sphere or hellstone.
	GAMEMODE_SpawnSpecialGamemodeThings();

	// If we're the server, tell clients the new number of total items/monsters/secrets.
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
	{
		SERVERCOMMANDS_SetMapNumTotalMonsters( );
		SERVERCOMMANDS_SetMapNumTotalItems( );
		SERVERCOMMANDS_SetMapNumTotalSecrets( );
		// [Kaori-Chani] features/net-snapshot: the default skybox's new net id, since a level-3
		// client's mirror of it never takes the default itself.
		if ( bDefaultSkyboxMoved )
			zx::netsnapshot::SendDefaultSkybox( );
	}

	// Also, delete all floors, plats, etc. that are in progress.
	for ( ulIdx = 0; ulIdx < (ULONG)numsectors; ulIdx++ )
	{
		if ( sectors[ulIdx].ceilingdata )
		{
			// Stop the sound sequence (if any) associated with this sector.
			SN_StopSequence( &sectors[ulIdx], CHAN_CEILING );

			sectors[ulIdx].ceilingdata->Destroy( );
			sectors[ulIdx].ceilingdata = NULL;
		}
		if ( sectors[ulIdx].floordata )
		{
			// Stop the sound sequence (if any) associated with this sector.
			SN_StopSequence( &sectors[ulIdx], CHAN_FLOOR );

			sectors[ulIdx].floordata->Destroy( );
			sectors[ulIdx].floordata = NULL;
		}
	}

	// [Kaori-Chani] features/net-snapshot: the timed doors again, after the plane writes above
	// have cleared the movers; a gated client builds none of these and takes them by record.
	for ( ulIdx = 0; ulIdx < (ULONG)numsectors; ulIdx++ )
	{
		if ( sectors[ulIdx].SavedTimedDoor == dSector_DoorCloseIn30 )
			P_SpawnDoorCloseIn30( &sectors[ulIdx] );
		else if ( sectors[ulIdx].SavedTimedDoor == dSector_DoorRaiseIn5Mins )
			P_SpawnDoorRaiseIn5Mins( &sectors[ulIdx] );
	}

	// If we're the server, tell clients to delete all their ceiling/floor movers.
	// [Kaori-Chani] features/net-snapshot: through the module, which counts the reset and
	// sends that same command, with its count beside it while the gate is on.
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
	{
		zx::netsnapshot::ResetEnd( );

		// [MGOOOOOO] That command takes a client's own timed doors too, so the ones built again above are told after it.
		TThinkerIterator<DDoor> Doors;
		while ( DDoor *pDoor = Doors.Next( ))
			for ( ULONG ulClient = 0; ulClient < MAXPLAYERS; ulClient++ )
				if ( SERVER_IsValidClient( ulClient ))
					pDoor->UpdateToClient( ulClient );
	}

	// [BB] Reset all ACS scripts.
	GAME_ResetScripts ( );

	// [BB] Restart players' enter scripts if necessary.
	if ( bRunEnterScripts )
	{
		for ( ulIdx = 0; ulIdx < MAXPLAYERS; ulIdx++ )
		{
			if (( playeringame[ulIdx] ) &&
				( players[ulIdx].bSpectating == false ) &&
				( players[ulIdx].mo ))
			{
				FBehavior::StaticStartTypedScripts( SCRIPT_Enter, players[ulIdx].mo, true );
			}
		}
	}

	// [AK] For any actors that weren't respawned, AActor::PostBeginPlay won't
	// be executed and trigger GAMEEVENT_ACTOR_SPAWNED normally, so do it here.
	for ( unsigned int i = 0; i < untouchedActors.Size( ); i++ )
		GAMEMODE_HandleSpawnEvent( untouchedActors[i] );
}

//*****************************************************************************
//
void GAME_RequestMapReset( void )
{
	g_bResetMap = true;
}

//*****************************************************************************
//
bool GAME_IsMapRestRequested( void )
{
	return g_bResetMap;
}

//*****************************************************************************
//
AActor* GAME_SelectRandomSpotForArtifact ( const PClass *pArtifactType, const TArray<FPlayerStart> &Spots )
{
	// [BOF] Don't allow artifact to duplicate if a player is already holding it.
	if ( GAMEMODE_GetArtifactCarrier() )
		return NULL;

	if ( Spots.Size() == 0 )
		return NULL;

	AActor *pArtifact = NULL;

	// [BB] Try to select a random spot sufficiently often so that hopefully all available spots are checked at least once.
	for (unsigned int j = 0; j < 2*Spots.Size(); ++j)
	{
		const int i = pr_dmspawn() % Spots.Size();

		pArtifact = Spawn( pArtifactType, Spots[i].x, Spots[i].y, ONFLOORZ, ALLOW_REPLACE );

		// [AK] Sanity check: if the artifact didn't spawn, move onto the next spot.
		if ( pArtifact == NULL )
			continue;

		// [AK] If useplayerstartz is enabled, make sure the artifact is also on whatever 3D floor the spot is located at.
		if ( level.flags & LEVEL_USEPLAYERSTARTZ )
		{
			pArtifact->z += Spots[i].z;
			P_FindFloorCeiling( pArtifact, FFCF_SAMESECTOR | FFCF_ONLY3DFLOORS | FFCF_3DRESTRICT );
		}

		const ActorFlags spawnFlags = pArtifact->flags;
		// [BB] Ensure that the artifact is solid, otherwise P_TestMobjLocation won't complain if a player already is at the proposed position.
		pArtifact->flags |= MF_SOLID;

		if ( !P_TestMobjLocation (pArtifact) )
			pArtifact->Destroy ();
		else
		{
			// [BB] Restore the original spawn flags, possibly removing MF_SOLID if we added it.
			pArtifact->flags = spawnFlags;
			return pArtifact;
		}
	}

	// [BB] If there is no free spot, just select one and spawn the artifact there.
	const int spotNum = pr_dmspawn() % Spots.Size();
	pArtifact = Spawn( pArtifactType, Spots[spotNum].x, Spots[spotNum].y, ONFLOORZ, ALLOW_REPLACE );

	// [AK] Again, if useplayerstartz is enabled, move the artifact to whatever 3D floor the spot is located at.
	if (( pArtifact != NULL ) && ( level.flags & LEVEL_USEPLAYERSTARTZ ))
	{
		pArtifact->z += Spots[spotNum].z;
		P_FindFloorCeiling( pArtifact, FFCF_SAMESECTOR | FFCF_ONLY3DFLOORS | FFCF_3DRESTRICT );
	}

	return pArtifact;
}

//*****************************************************************************
//
void GAME_SpawnTerminatorArtifact( void )
{
	AActor		*pTerminatorBall;

	// [BB] One can't hijack SelectRandomDeathmatchSpot to find a free spot for the artifact!
	// [RC] Spawn it at a Terminator start, or a deathmatch spot
	if(TerminatorStarts.Size() > 0) 	// Use the terminator starts, if the mapper added them
		pTerminatorBall = GAME_SelectRandomSpotForArtifact( PClass::FindClass( "Terminator" ), TerminatorStarts );
	else if(deathmatchstarts.Size() > 0) // Or use a deathmatch start, if one exists
		pTerminatorBall = GAME_SelectRandomSpotForArtifact( PClass::FindClass( "Terminator" ), deathmatchstarts );
	else // Or return! Be that way!
		return;

	if ( pTerminatorBall == NULL )
		return;

	// If we're the server, tell clients to spawn the new ball.
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		SERVERCOMMANDS_SpawnThing( pTerminatorBall );
}

//*****************************************************************************
//
void GAME_SpawnPossessionArtifact( void )
{
	AActor *pPossessionStone = NULL;

	// [BB] One can't hijack SelectRandomDeathmatchSpot to find a free spot for the artifact!
	// [RC] Spawn it at a Possession start, or a deathmatch spot
	if(PossessionStarts.Size() > 0) 	// Did the mapper place possession starts? Use those
		pPossessionStone = GAME_SelectRandomSpotForArtifact( PClass::FindClass( "PossessionStone" ), PossessionStarts );
	else if(deathmatchstarts.Size() > 0) // Or use a deathmatch start, if one exists
		pPossessionStone = GAME_SelectRandomSpotForArtifact( PClass::FindClass( "PossessionStone" ), deathmatchstarts );
	else // Or return! Be that way!
		return;

	if ( pPossessionStone == NULL )
		return;

	// If we're the server, tell clients to spawn the possession stone.
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		SERVERCOMMANDS_SpawnThing( pPossessionStone );
}

//*****************************************************************************
//
void GAME_SetEndLevelDelay( ULONG ulTicks, bool bInformClients )
{
	g_ulEndLevelDelay = ulTicks;

	// [AK] When setting the end level delay to non-zero (i.e. suspending the
	// game), save the name and score of whoever won for the scoreboard, in case
	// they leave the game.
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
	{
		// Tell the clients about the end level delay.
		if ( bInformClients )
			SERVERCOMMANDS_SetGameEndLevelDelay( g_ulEndLevelDelay );
	}
	else if ( g_ulEndLevelDelay > 0 )
	{
		SCOREBOARD_SaveWinnerAndScore( );
	}
}

//*****************************************************************************
//
ULONG GAME_GetEndLevelDelay( void )
{
	return ( g_ulEndLevelDelay );
}

//*****************************************************************************
//
void GAME_SetLevelIntroTicks( USHORT usTicks )
{
	g_ulLevelIntroTicks = usTicks;
}

//*****************************************************************************
//
USHORT GAME_GetLevelIntroTicks( void )
{
	return ( static_cast<USHORT> ( g_ulLevelIntroTicks ) );
}

//*****************************************************************************
//
ULONG GAME_CountLivingAndRespawnablePlayers( void )
{
	ULONG	ulPlayers;

	ulPlayers = 0;
	for ( ULONG ulIdx = 0; ulIdx < MAXPLAYERS; ulIdx++ )
	{
		if (( playeringame[ulIdx] ) && ( players[ulIdx].bSpectating == false ) && ( PLAYER_IsAliveOrCanRespawn ( &players[ulIdx] ) == true ))
			ulPlayers++;
	}

	return ( ulPlayers );
}

//*****************************************************************************
//
ULONG GAME_CountActivePlayers( void )
{
	ULONG	ulPlayers;

	ulPlayers = 0;
	for ( ULONG ulIdx = 0; ulIdx < MAXPLAYERS; ulIdx++ )
	{
		if (( playeringame[ulIdx] ) && ( players[ulIdx].bSpectating == false ))
			ulPlayers++;
	}

	return ( ulPlayers );
}

void G_ScreenShot (char *filename)
{
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		return;

	shotfile = filename;
	gameaction = ga_screenshot;
}



//
// G_InitFromSavegame
// Can be called by the startup code or the menu task.
//
void G_LoadGame (const char* name, bool hidecon)
{
	if (name != NULL)
	{
		savename = name;
		gameaction = !hidecon ? ga_loadgame : ga_loadgamehidecon;
	}
}

static bool CheckSingleWad (char *name, bool &printRequires, bool printwarn)
{
	if (name == NULL)
	{
		return true;
	}
	if (Wads.CheckIfWadLoaded (name) < 0)
	{
		if (printwarn)
		{
			if (!printRequires)
			{
				Printf ("This savegame needs these wads:\n%s", name);
			}
			else
			{
				Printf (", %s", name);
			}
		}
		printRequires = true;
		delete[] name;
		return false;
	}
	delete[] name;
	return true;
}

// Return false if not all the needed wads have been loaded.
bool G_CheckSaveGameWads (PNGHandle *png, bool printwarn)
{
	char *text;
	bool printRequires = false;

	text = M_GetPNGText (png, "Game WAD");
	CheckSingleWad (text, printRequires, printwarn);
	text = M_GetPNGText (png, "Map WAD");
	CheckSingleWad (text, printRequires, printwarn);

	if (printRequires)
	{
		if (printwarn)
		{
			Printf ("\n");
		}
		return false;
	}

	return true;
}

// [Doruk-Aksoy] Whether the wad that supplies the save's map now is the one it was saved from, since another wad's map of that name crashed reading the save's world.
static bool CheckSaveMapWad (PNGHandle *png, const char *map)
{
	MapData *now = P_OpenMapData (map, true);
	if (now == NULL)
	{
		Printf ("This savegame's map %s is in none of the loaded files\n", map);
		return false;
	}
	const int file = Wads.GetLumpFile (now->lumpnum);
	delete now;
	// [Doruk-Aksoy] A save names no map wad for the IWAD's, the engine's own or a file: map (PutSaveWads), so neither does this.
	const char *nowWad = (file > FWadCollection::IWAD_FILENUM) ? Wads.GetWadName (file) : NULL;
	char *savedWad = M_GetPNGText (png, "Map WAD");
	const bool same = ComputeSaveMapWadMatches (savedWad, nowWad);
	if (!same)
	{
		const char *iwad = Wads.GetWadName (FWadCollection::IWAD_FILENUM);
		Printf ("This savegame's %s is from %s, but %s holds %s now\n", map, savedWad ? savedWad : iwad, nowWad ? nowWad : iwad, map);
	}
	delete[] savedWad;
	return same;
}


void G_DoLoadGame ()
{
	char sigcheck[20];
	char *text = NULL;
	char *map;
	bool hidecon;

	if (gameaction != ga_autoloadgame)
	{
		demoplayback = false;
	}
	hidecon = gameaction == ga_loadgamehidecon;
	gameaction = ga_nothing;

	FILE *stdfile = fopen (savename.GetChars(), "rb");
	if (stdfile == NULL)
	{
		Printf ("Could not read savegame '%s'\n", savename.GetChars());
		return;
	}

	PNGHandle *png = M_VerifyPNG (stdfile);
	if (png == NULL)
	{
		fclose (stdfile);
		Printf ("'%s' is not a valid (PNG) savegame\n", savename.GetChars());
		return;
	}

	SaveVersion = 0;

	// Check whether this savegame actually has been created by a compatible engine.
	// Since there are ZDoom derivates using the exact same savegame format but
	// with mutual incompatibilities this check simplifies things significantly.
	char *engine = M_GetPNGText (png, "Engine");
	// [BB] Use GetEngineString() to distinguish Software from GL saves.
	if (engine == NULL || 0 != strcmp (engine, GetEngineString() ))
	{
		// Make a special case for the message printed for old savegames that don't
		// have this information.
		if (engine == NULL)
		{
			Printf ("Savegame is from an incompatible version\n");
		}
		else
		{
			Printf ("Savegame is from another ZDoom-based engine: %s\n", engine);
			delete[] engine;
		}
		delete png;
		fclose (stdfile);
		return;
	}
	if (engine != NULL)
	{
		delete[] engine;
	}

	SaveVersion = 0;
	// [rc4l] Newer saves too, whose classes and fields this build cannot know (computation/saveversion_compute).
	int saveVerdict = kSaveVersionTooOld;
	if (!M_GetPNGText (png, "ZDoom Save Version", sigcheck, 20) ||
		0 != strncmp (sigcheck, SAVESIG, 9) ||		// ZDOOMSAVE is the first 9 chars
		(saveVerdict = ComputeSaveVersionVerdict (SaveVersion = atoi (sigcheck+9), MINSAVEVER, SAVEVER)) != kSaveVersionReadable)
	{
		delete png;
		fclose (stdfile);
		Printf ("Savegame is from an incompatible version");
		if (SaveVersion != 0)
		{
			if (saveVerdict == kSaveVersionTooNew) Printf(": %d (%d is the newest supported)", SaveVersion, SAVEVER);
			else Printf(": %d (%d is the oldest supported)", SaveVersion, MINSAVEVER);
		}
		Printf("\n");
		return;
	}

	if (!G_CheckSaveGameWads (png, true))
	{
		fclose (stdfile);
		return;
	}

	map = M_GetPNGText (png, "Current Map");
	if (map == NULL)
	{
		Printf ("Savegame is missing the current map\n");
		fclose (stdfile);
		return;
	}

	if (!CheckSaveMapWad (png, map))
	{
		delete[] map;
		delete png;
		fclose (stdfile);
		return;
	}

	// Now that it looks like we can load this save, hide the fullscreen console if it was up
	// when the game was selected from the menu.
	if (hidecon && gamestate == GS_FULLCONSOLE)
	{
		gamestate = GS_HIDECONSOLE;
	}

	// [BB] Remove all bots that are currently used. This isn't done automatically.
	BOTS_RemoveAllBots ( false );

	// Read intermission data for hubs
	G_ReadHubInfo(png);

	text = M_GetPNGText (png, "Important CVARs");
	if (text != NULL)
	{
		BYTE *vars_p = (BYTE *)text;
		C_ReadCVars (&vars_p);
		delete[] text;
		// [rc4l] uzdoom@a21f01bc5: dmflags bit 19 used to mean DF_RESPAWN_SUPER; it is now
		// DF_YES_FREELOOK and respawn-super lives in dmflags2. Migrate saves written before the move.
		if (SaveVersion <= 4514)
		{
			INTBOOL flag = dmflags & DF_YES_FREELOOK;
			dmflags = dmflags & ~DF_YES_FREELOOK;
			if (flag) dmflags2 = dmflags2 | DF2_RESPAWN_SUPER;
		}
	}

	// dearchive all the modifications
	if (M_FindPNGChunk (png, MAKE_ID('p','t','I','c')) == 8)
	{
		DWORD time[2];
		fread (&time, 8, 1, stdfile);
		time[0] = BigLong((unsigned int)time[0]);
		time[1] = BigLong((unsigned int)time[1]);
		level.time = Scale (time[1], TICRATE, time[0]);
	}
	else
	{ // No ptIc chunk so we don't know how long the user was playing
		level.time = 0;
	}

	G_ReadSnapshots (png);
	STAT_Read(png);
	zx::acsrandom::ReadStreams (png);	// [Doruk-Aksoy] features/acs-random: the named streams first, so their saved state has somewhere to go
	FRandom::StaticReadRNGState (png);
	P_ReadACSDefereds (png);
	// [Doruk-Aksoy] features/acs-handles: before the level is rebuilt, so its actors claim their slots.
	zx::acshandles::ReadTable (png);
	zx::acsqueries::ReadIds (png);	// [Doruk-Aksoy] features/acs-queries

	// load a base level
	// [rc4l] Re-occupy the slots the bots held BEFORE the matcher runs. Their data is already in
	// this file; ReadMultiplePlayers simply refuses to match into an empty slot, so without this it
	// is read past and thrown away.
	zx::BotSave_Restore( png, stdfile );

	savegamerestore = true;		// Use the player actors in the savegame
	bool demoplaybacksave = demoplayback;
	G_InitNew (map, false);
	demoplayback = demoplaybacksave;
	delete[] map;
	savegamerestore = false;
	zx::acshandles::FinishLoad ();	// [Doruk-Aksoy] the slots no actor claimed

	P_ReadACSVars(png);
	zx::levelexit::ReadHeld (png);	// [Doruk-Aksoy] features/level-exit: after G_InitNew, whose level load forgets the held exit

	// [BC] Read the invasion state, etc.
	if ( invasion )
		INVASION_ReadSaveInfo( png );

	// [BB] Restore the netstate.
	if ( ( NETWORK_GetState( ) == NETSTATE_SINGLE ) || ( NETWORK_GetState( ) == NETSTATE_SINGLE_MULTIPLAYER ) )
	{
		if (M_FindPNGChunk (png, MAKE_ID('m','p','E','m')) == 1)
		{
			BYTE multiplayerEmulation;
			fread (&multiplayerEmulation, 1, 1, stdfile);
			if ( multiplayerEmulation )
				NETWORK_SetState( NETSTATE_SINGLE_MULTIPLAYER );
			else
				NETWORK_SetState( NETSTATE_SINGLE );
		}
	}

	NextSkill = -1;
	if (M_FindPNGChunk (png, MAKE_ID('s','n','X','t')) == 1)
	{
		BYTE next;
		fread (&next, 1, 1, stdfile);
		NextSkill = next;
	}

	if (level.info->snapshot != NULL)
	{
		delete level.info->snapshot;
		level.info->snapshot = NULL;
	}

	BackupSaveName = savename;

	delete png;
	fclose (stdfile);

	demoplayback = false;
	usergame = true;
	// At this point, the GC threshold is likely a lot higher than the
	// amount of memory in use, so bring it down now by starting a
	// collection.
	GC::StartCollection();
}


//
// G_SaveGame
// Called by the menu task.
// Description is a 24 byte text string
//
void G_SaveGame (const char *filename, const char *description)
{
	// [rc4l] uzdoom@5d65b10ae -- these guards used to live in the save CCMD, so only the console
	// path was checked; anything else reaching G_SaveGame skipped them entirely.
	if (sendsave || gameaction == ga_savegame)
	{
		Printf ("A game save is still pending.\n");
	}
	else if (!usergame)
	{
		Printf ("not in a saveable game\n");
	}
	else if (gamestate != GS_LEVEL)
	{
		Printf ("not in a level\n");
	}
	// [rc4l] Zandronum has no `multiplayer` global; NETSTATE_SINGLE is the equivalent.
	else if (players[consoleplayer].health <= 0 && NETWORK_GetState( ) == NETSTATE_SINGLE)
	{
		Printf ("player is dead in a single-player game\n");
	}
	else
	{
		savegamefile = filename;
		strncpy (savedescription, description, sizeof(savedescription)-1);
		savedescription[sizeof(savedescription)-1] = '\0';
		sendsave = true;
	}
}

FString G_BuildSaveName (const char *prefix, int slot)
{
	FString name;
	FString leader;
	const char *slash = "";

	leader = Args->CheckValue ("-savedir");
	if (leader.IsEmpty())
	{
		leader = save_dir;
		if (leader.IsEmpty())
		{
			leader = M_GetSavegamesPath();
		}
	}
	size_t len = leader.Len();
	if (leader[0] != '\0' && leader[len-1] != '\\' && leader[len-1] != '/')
	{
		slash = "/";
	}
	name << leader << slash;
	name = NicePath(name);
	CreatePath(name);
	name << prefix;
	if (slot >= 0)
	{
		name.AppendFormat("%d.zds", slot);
	}
	return name;
}

CVAR (Int, autosavenum, 0, CVAR_NOSET|CVAR_ARCHIVE|CVAR_GLOBALCONFIG)
static int nextautosave = -1;
CVAR (Int, disableautosave, 0, CVAR_ARCHIVE|CVAR_GLOBALCONFIG)
CUSTOM_CVAR (Int, autosavecount, 4, CVAR_ARCHIVE|CVAR_GLOBALCONFIG)
{
	if (self < 0)
		self = 0;
	if (self > 20)
		self = 20;
}

extern void P_CalcHeight (player_t *);

void G_DoAutoSave ()
{
	char description[SAVESTRINGSIZE];
	FString file;
	// Keep up to four autosaves at a time
	UCVarValue num;
	const char *readableTime;
	int count = autosavecount != 0 ? autosavecount : 1;
	
	if (nextautosave == -1) 
	{
		nextautosave = (autosavenum + 1) % count;
	}

	num.Int = nextautosave;
	autosavenum.ForceSet (num, CVAR_Int);

	file = G_BuildSaveName ("auto", nextautosave);

	if (!(level.flags2 & LEVEL2_NOAUTOSAVEHINT))
	{
		nextautosave = (nextautosave + 1) % count;
	}
	else
	{
		// This flag can only be used once per level
		level.flags2 &= ~LEVEL2_NOAUTOSAVEHINT;
	}

	readableTime = myasctime ();
	strcpy (description, "Autosave ");
	strncpy (description+9, readableTime+4, 12);
	description[9+12] = 0;

	G_DoSaveGame (false, file, description);
}


static void PutSaveWads (FILE *file)
{
	const char *name;

	// Name of IWAD
	name = Wads.GetWadName (FWadCollection::IWAD_FILENUM);
	M_AppendPNGText (file, "Game WAD", name);

	// Name of wad the map resides in
	if (Wads.GetLumpFile (level.lumpnum) > 1)
	{
		name = Wads.GetWadName (Wads.GetLumpFile (level.lumpnum));
		M_AppendPNGText (file, "Map WAD", name);
	}
}

static void PutSaveComment (FILE *file)
{
	char comment[256];
	const char *readableTime;
	WORD len;
	int levelTime;

	// Get the current date and time
	readableTime = myasctime ();

	strncpy (comment, readableTime, 10);
	strncpy (comment+10, readableTime+19, 5);
	strncpy (comment+15, readableTime+10, 9);
	comment[24] = 0;

	M_AppendPNGText (file, "Creation Time", comment);

	// Get level name
	//strcpy (comment, level.level_name);
	mysnprintf(comment, countof(comment), "%s - %s", level.MapName.GetChars(), level.LevelName.GetChars());
	len = (WORD)strlen (comment);
	comment[len] = '\n';

	// Append elapsed time
	levelTime = level.time / TICRATE;
	mysnprintf (comment + len + 1, countof(comment) - len - 1, "time: %02d:%02d:%02d",
		levelTime/3600, (levelTime%3600)/60, levelTime%60);
	comment[len+16] = 0;

	// Write out the comment
	M_AppendPNGText (file, "Comment", comment);
}

static void PutSavePic (FILE *file, int width, int height)
{
	if (width <= 0 || height <= 0 || !storesavepic)
	{
		M_CreateDummyPNG (file);
	}
	else
	{
		Renderer->WriteSavePic(&players[consoleplayer], file, width, height);
	}
}

void G_DoSaveGame (bool okForQuicksave, FString filename, const char *description)
{
	char buf[100];

	// Do not even try, if we're not in a level. (Can happen after
	// a demo finishes playback.)
	if (lines == NULL || sectors == NULL || gamestate != GS_LEVEL)	// [rc4l] uzdoom@5d65b10ae
	{
		return;
	}

	if (demoplayback)
	{
		filename = G_BuildSaveName ("demosave.zds", -1);
	}

	// [rc4l] uzdoom@c339bb33c
	// [Doruk-Aksoy] Whether this save froze the clock, as unfreezing one that runs throws it off by the time since its last freeze.
	const bool frozeClock = cl_waitforsave;
	if (frozeClock)
		I_FreezeTime(true);

	insave = true;
	G_SnapshotLevel ();

	FILE *stdfile = fopen (filename, "wb");

	if (stdfile == NULL)
	{
		Printf ("Could not create savegame '%s'\n", filename.GetChars());
		insave = false;
		if (frozeClock)
			I_FreezeTime(false);	// [rc4l] uzdoom@c339bb33c: unfreeze on the failure path too
		return;
	}

	SaveVersion = SAVEVER;
	PutSavePic (stdfile, SAVEPICWIDTH, SAVEPICHEIGHT);
	mysnprintf(buf, countof(buf), GAMENAME " %s", GetVersionString());
	M_AppendPNGText (stdfile, "Software", buf);
	// [BB] Use GetEngineString() to distinguish Software from GL saves.
	M_AppendPNGText (stdfile, "Engine", GetEngineString() );
	M_AppendPNGText (stdfile, "ZDoom Save Version", SAVESIG);
	M_AppendPNGText (stdfile, "Title", description);
	M_AppendPNGText (stdfile, "Current Map", level.MapName);
	PutSaveWads (stdfile);
	PutSaveComment (stdfile);

	// Intermission stats for hubs
	G_WriteHubInfo(stdfile);

	{
		FString vars = C_GetMassCVarString(CVAR_SERVERINFO);
		M_AppendPNGText (stdfile, "Important CVARs", vars.GetChars());
	}

	if (level.time != 0 || level.maptime != 0)
	{
		DWORD time[2] = { DWORD(BigLong(TICRATE)), DWORD(BigLong(level.time)) };
		M_AppendPNGChunk (stdfile, MAKE_ID('p','t','I','c'), (BYTE *)&time, 8);
	}

	G_WriteSnapshots (stdfile);
	STAT_Write(stdfile);
	FRandom::StaticWriteRNGState (stdfile);
	zx::acsrandom::WriteStreams (stdfile);	// [Doruk-Aksoy] features/acs-random
	P_WriteACSDefereds (stdfile);
	zx::acshandles::WriteTable (stdfile);	// [Doruk-Aksoy] features/acs-handles
	zx::acsqueries::WriteIds (stdfile);	// [Doruk-Aksoy] features/acs-queries

	P_WriteACSVars(stdfile);
	zx::levelexit::WriteHeld (stdfile);	// [Doruk-Aksoy] features/level-exit

	// [BC] Write the invasion state, etc.
	if ( invasion )
		INVASION_WriteSaveInfo( stdfile );

	// [BB] Save the netstate.
	if ( ( NETWORK_GetState( ) == NETSTATE_SINGLE ) || ( NETWORK_GetState( ) == NETSTATE_SINGLE_MULTIPLAYER ) )
	{
		BYTE multiplayerEmulation = !!( NETWORK_GetState( ) == NETSTATE_SINGLE_MULTIPLAYER );
		M_AppendPNGChunk (stdfile, MAKE_ID('m','p','E','m'), &multiplayerEmulation, 1);
	}

	// [rc4l] The bots, so they are still here when this save is loaded. Beside mpEm deliberately:
	// same kind of Zandronum-specific state, same additive mechanism, no change to the save stream.
	zx::BotSave_Write( stdfile );

	if (NextSkill != -1)
	{
		BYTE next = NextSkill;
		M_AppendPNGChunk (stdfile, MAKE_ID('s','n','X','t'), &next, 1);
	}

	M_FinishPNG (stdfile);
	fclose (stdfile);

	M_NotifyNewSave (filename.GetChars(), description, okForQuicksave);

	// Check whether the file is ok.
	bool success = false;
	stdfile = fopen (filename.GetChars(), "rb");
	if (stdfile != NULL)
	{
		PNGHandle *pngh = M_VerifyPNG(stdfile);
		if (pngh != NULL)
		{
			success = true;
			delete pngh;
		}
		fclose(stdfile);
	}
	if (success) 
	{
		// [rc4l] A renderer that reads its picture back only later puts it in now that the save is there.
		Renderer->SaveWritten (filename.GetChars());
		if (longsavemessages) Printf ("%s (%s)\n", GStrings("GGSAVED"), filename.GetChars());
		else Printf ("%s\n", GStrings("GGSAVED"));
	}
	else Printf(PRINT_HIGH, "Save failed\n");

	BackupSaveName = filename;

	// We don't need the snapshot any longer.
	if (level.info->snapshot != NULL)
	{
		delete level.info->snapshot;
		level.info->snapshot = NULL;
	}
		
	insave = false;
	if (frozeClock)
		I_FreezeTime(false);	// [rc4l] uzdoom@c339bb33c
}




//
// DEMO RECORDING
//

void G_ReadDemoTiccmd (ticcmd_t *cmd, int player)
{
	int id = DEM_BAD;

	while (id != DEM_USERCMD && id != DEM_EMPTYUSERCMD)
	{
		if (!demorecording && demo_p >= zdembodyend)
		{
			// nothing left in the BODY chunk, so end playback.
			G_CheckDemoStatus ();
			break;
		}

		id = ReadByte (&demo_p);

		switch (id)
		{
		case DEM_STOP:
			// end of demo stream
			G_CheckDemoStatus ();
			break;

		case DEM_USERCMD:
			UnpackUserCmd (&cmd->ucmd, &cmd->ucmd, &demo_p);
			break;

		case DEM_EMPTYUSERCMD:
			// leave cmd->ucmd unchanged
			break;

		case DEM_DROPPLAYER:
			{
				BYTE i = ReadByte (&demo_p);
				if (i < MAXPLAYERS)
				{
					playeringame[i] = false;
				}
			}
			break;

		default:
			Net_DoCommand (id, &demo_p, player);
			break;
		}
	}
} 

bool stoprecording;

CCMD (stop)
{
	stoprecording = true;
}

extern BYTE *lenspot;

void G_WriteDemoTiccmd (ticcmd_t *cmd, int player, int buf)
{
	BYTE *specdata;
	int speclen;

	// Not in multiplayer.
	if ( NETWORK_GetState( ) == NETSTATE_CLIENT )
		return;

	if (stoprecording)
	{ // use "stop" console command to end demo recording
		G_CheckDemoStatus ();
		if ( NETWORK_GetState( ) != NETSTATE_CLIENT )
		{
			gameaction = ga_fullconsole;
		}
		return;
	}

	// [RH] Write any special "ticcmds" for this player to the demo
	if ((specdata = NetSpecs[player][buf].GetData (&speclen)) && gametic % ticdup == 0)
	{
		memcpy (demo_p, specdata, speclen);
		demo_p += speclen;
		NetSpecs[player][buf].SetData (NULL, 0);
	}

	// [RH] Now write out a "normal" ticcmd.
	WriteUserCmdMessage (&cmd->ucmd, &players[player].cmd.ucmd, &demo_p);

	// [RH] Bigger safety margin
	if (demo_p > demobuffer + maxdemosize - 64)
	{
		ptrdiff_t pos = demo_p - demobuffer;
		ptrdiff_t spot = lenspot - demobuffer;
		ptrdiff_t comp = democompspot - demobuffer;
		ptrdiff_t body = demobodyspot - demobuffer;
		// [RH] Allocate more space for the demo
		maxdemosize += 0x20000;
		demobuffer = (BYTE *)M_Realloc (demobuffer, maxdemosize);
		demo_p = demobuffer + pos;
		lenspot = demobuffer + spot;
		democompspot = demobuffer + comp;
		demobodyspot = demobuffer + body;
	}
}



//
// G_RecordDemo
//
void G_RecordDemo (const char* name)
{
	usergame = false;
	// [rc4l] A demo is always a .lmp, whatever extension the name carries (features/command-safety).
	demoname = zx::ComputeOwnExtension(name, {".lmp"}).c_str();
	FixPathSeperator (demoname);
	maxdemosize = 0x20000;
	demobuffer = (BYTE *)M_Malloc (maxdemosize);
	demorecording = true; 
}


// [RH] Demos are now saved as IFF FORMs. I've also removed support
//		for earlier ZDEMs since I didn't want to bother supporting
//		something that probably wasn't used much (if at all).

void G_BeginRecording (const char *startmap)
{
	int i;

	if (startmap == NULL)
	{
		startmap = level.MapName;
	}
	demo_p = demobuffer;

	WriteLong (FORM_ID, &demo_p);			// Write FORM ID
	demo_p += 4;							// Leave space for len
	WriteLong (ZDEM_ID, &demo_p);			// Write ZDEM ID

	// Write header chunk
	StartChunk (ZDHD_ID, &demo_p);
	WriteWord (DEMOGAMEVERSION, &demo_p);			// Write ZDoom version
	*demo_p++ = 2;							// Write minimum version needed to use this demo.
	*demo_p++ = 3;							// (Useful?)

	strcpy((char*)demo_p, startmap);		// Write name of map demo was recorded on.
	demo_p += strlen(startmap) + 1;
	WriteLong(rngseed, &demo_p);			// Write RNG seed
	*demo_p++ = consoleplayer;
	FinishChunk (&demo_p);

	// Write player info chunks
	for (i = 0; i < MAXPLAYERS; i++)
	{
		if (playeringame[i])
		{
			StartChunk (UINF_ID, &demo_p);
			WriteByte ((BYTE)i, &demo_p);
			D_WriteUserInfoStrings (i, &demo_p);
			FinishChunk (&demo_p);
		}
	}

	// It is possible to start a "multiplayer" game with only one player,
	// so checking the number of players when playing back the demo is not
	// enough.
	if ( NETWORK_GetState( ) != NETSTATE_SINGLE )
	{
		StartChunk (NETD_ID, &demo_p);
		FinishChunk (&demo_p);
	}

	// Write cvars chunk
	StartChunk (VARS_ID, &demo_p);
	C_WriteCVars (&demo_p, CVAR_SERVERINFO|CVAR_DEMOSAVE);
	FinishChunk (&demo_p);

	// Write weapon ordering chunk
	StartChunk (WEAP_ID, &demo_p);
	P_WriteDemoWeaponsChunk(&demo_p);
	FinishChunk (&demo_p);

	// Indicate body is compressed
	StartChunk (COMP_ID, &demo_p);
	democompspot = demo_p;
	WriteLong (0, &demo_p);
	FinishChunk (&demo_p);

	// Begin BODY chunk
	StartChunk (BODY_ID, &demo_p);
	demobodyspot = demo_p;
}


//
// G_PlayDemo
//

FString defdemoname;

void G_DeferedPlayDemo (const char *name)
{
	defdemoname = name;
	gameaction = (gameaction == ga_loadgame) ? ga_loadgameplaydemo : ga_playdemo;
}

extern bool advancedemo;
CCMD (playdemo)
{
	// [rc4l] uzdoom@eceb37aa6: refuse rather than silently clobbering a live game or an
	// in-progress recording. Our netgame test is the network state, as elsewhere here.
	if ( NETWORK_GetState( ) != NETSTATE_SINGLE )
	{
		Printf( "End your current netgame first!\n" );
		return;
	}
	if (demorecording)
	{
		Printf( "End your current demo first!\n" );
		return;
	}
	if (argv.argc() > 1)
	{
		// [BB] CLIENTDEMO_FinishPlaying() destroy the arguments, so we have to save
		// the demo name here.
		FString demoname = argv[1];
		if ( CLIENTDEMO_IsPlaying( ))
		{
			CLIENTDEMO_FinishPlaying( );
			// [BB] CLIENTDEMO_FinishPlaying() set's advancedemo to true, but we
			// don't want to advance to the next demo, we want to play the
			// specified demo.
			advancedemo = false;
		}

		G_DeferedPlayDemo (demoname.GetChars());
		singledemo = true;
	}
}

// [BC]
CCMD( stopdemo )
{
	if ( CLIENTDEMO_IsPlaying( ))
		CLIENTDEMO_FinishPlaying( );
}

UNSAFE_CCMD (timedemo)
{
	if (argv.argc() > 1)
	{
		G_TimeDemo (argv[1]);
		singledemo = true;
	}
}

// [RH] Process all the information in a FORM ZDEM
//		until a BODY chunk is entered.
bool G_ProcessIFFDemo (FString &mapname)
{
	bool headerHit = false;
	bool bodyHit = false;
	int numPlayers = 0;
	int id, len, i;
	uLong uncompSize = 0;
	BYTE *nextchunk;

	demoplayback = true;

	for (i = 0; i < MAXPLAYERS; i++)
		playeringame[i] = 0;

	len = ReadLong (&demo_p);
	zdemformend = demo_p + len + (len & 1);

	// Check to make sure this is a ZDEM chunk file.
	// TODO: Support multiple FORM ZDEMs in a CAT. Might be useful.

	id = ReadLong (&demo_p);
	if (id != ZDEM_ID)
	{
		Printf ("Not a ZDoom demo file!\n");
		return true;
	}

	// Process all chunks until a BODY chunk is encountered.

	while (demo_p < zdemformend && !bodyHit)
	{
		id = ReadLong (&demo_p);
		len = ReadLong (&demo_p);
		nextchunk = demo_p + len + (len & 1);
		if (nextchunk > zdemformend)
		{
			Printf ("Demo is mangled!\n");
			return true;
		}

		switch (id)
		{
		case ZDHD_ID:
			headerHit = true;

			demover = ReadWord (&demo_p);	// ZDoom version demo was created with
			if (demover < MINDEMOVERSION)
			{
				Printf ("Demo requires an older version of ZDoom!\n");
				//return true;
			}
			if (ReadWord (&demo_p) > DEMOGAMEVERSION)	// Minimum ZDoom version
			{
				Printf ("Demo requires a newer version of ZDoom!\n");
				return true;
			}
			// [rc4l] 0x21B, not upstream's 0x21A. Their bump to 0x21A IS this change; ours was
			// already 0x21A for the SoundActor pitch field, so every demo we have recorded at
			// 0x21A carries the OLD fixed 8-byte map name. Gating at 0x21A would read those eight
			// bytes as a NUL-terminated string and take the rng seed with it.
			if (demover >= 0x21b)
			{
				mapname = (char*)demo_p;
				demo_p += mapname.Len() + 1;
			}
			else
			{
				mapname = FString((char*)demo_p, 8);
				demo_p += 8;
			}
			rngseed = ReadLong (&demo_p);
			// Only reset the RNG if this demo is not in conjunction with a savegame.
			if (mapname[0] != 0)
			{
				FRandom::StaticClearRandom ();
			}
			consoleplayer = *demo_p++;
			break;

		case VARS_ID:
			C_ReadCVars (&demo_p);
			break;

		case UINF_ID:
			i = ReadByte (&demo_p);
			if (!playeringame[i])
			{
				playeringame[i] = 1;
				numPlayers++;
			}
			D_ReadUserInfoStrings (i, &demo_p, false);
			break;

		case NETD_ID:

			NETWORK_SetState( NETSTATE_SINGLE_MULTIPLAYER );
			break;

		case WEAP_ID:
			P_ReadDemoWeaponsChunk(&demo_p);
			break;

		case BODY_ID:
			bodyHit = true;
			zdembodyend = demo_p + len;
			break;

		case COMP_ID:
			uncompSize = ReadLong (&demo_p);
			break;
		}

		if (!bodyHit)
			demo_p = nextchunk;
	}

	// [rc4l] uzdoom@322742d4b
	if (!headerHit)
	{
		Printf ("Demo has no header!\n");
		return true;
	}

	if (!numPlayers)
	{
		Printf ("Demo has no players!\n");
		return true;
	}

	if (!bodyHit)
	{
		zdembodyend = NULL;
		Printf ("Demo has no BODY chunk!\n");
		return true;
	}

	if (numPlayers > 1)
		NETWORK_SetState( NETSTATE_SINGLE_MULTIPLAYER );

	if (uncompSize > 0)
	{
		BYTE *uncompressed = new BYTE[uncompSize];
		int r = uncompress (uncompressed, &uncompSize, demo_p, uLong(zdembodyend - demo_p));
		if (r != Z_OK)
		{
			Printf ("Could not decompress demo! %s\n", M_ZLibError(r).GetChars());
			delete[] uncompressed;
			return true;
		}
		M_Free (demobuffer);
		zdembodyend = uncompressed + uncompSize;
		demobuffer = demo_p = uncompressed;
	}

	return false;
}

void G_DoPlayDemo (void)
{
	FString mapname;
	int demolump;

	gameaction = ga_nothing;

	// [RH] Allow for demos not loaded as lumps
	demolump = Wads.CheckNumForFullName (defdemoname, true);
	if (demolump >= 0)
	{
		int demolen = Wads.LumpLength (demolump);
		demobuffer = (BYTE *)M_Malloc(demolen);
		Wads.ReadLump (demolump, demobuffer);
	}
	else
	{
		FixPathSeperator (defdemoname);
		char demoname[1024];
		strncpy( demoname, defdemoname.GetChars(), 1023 );
		ForceExtension (demoname, ".cld");
		if ( M_DoesFileExist( demoname ))
		{
			// Put the game in the full console.
			gameaction = ga_fullconsole;

			CLIENTDEMO_DoPlayDemo( demoname );
			return;
		}

		DefaultExtension (defdemoname, ".lmp");
		M_ReadFileMalloc (defdemoname, &demobuffer);
	}
	demo_p = demobuffer;

	Printf ("Playing demo %s\n", defdemoname.GetChars());

	C_BackupCVars ();		// [RH] Save cvars that might be affected by demo

	if (ReadLong (&demo_p) != FORM_ID)
	{
		const char *eek = "Cannot play non-ZDoom demos.\n";

		C_ForgetCVars();
		M_Free(demobuffer);
		demo_p = demobuffer = NULL;

		if (singledemo)
		{
			I_Error ("%s", eek);
		}
		else
		{
			Printf (PRINT_BOLD, "%s", eek);
			gameaction = ga_nothing;
		}
	}
	else if (G_ProcessIFFDemo (mapname))
	{
		C_RestoreCVars();
		gameaction = ga_nothing;
		demoplayback = false;
	}
	else
	{
		// [Doruk-Aksoy] The level precaches as a player's start does, its sounds and textures loaded before play, since a demo left to load each on first use stalled frames a player never sees; nothing it loads is game state, so playback is unchanged.
		demonew = true;
		if (mapname.Len() != 0)
		{
			G_InitNew (mapname, false);
		}
		else if (numsectors == 0)
		{
			I_Error("Cannot play demo without its savegame\n");
		}
		C_HideConsole ();
		demonew = false;
		precache = true;

		usergame = false;
		demoplayback = true;
	}
}

//
// G_TimeDemo
//
void G_TimeDemo (const char* name)
{
	nodrawers = !!Args->CheckParm ("-nodraw");
	noblit = !!Args->CheckParm ("-noblit");
	timingdemo = true;
	singletics = true;

	defdemoname = name;
	gameaction = (gameaction == ga_loadgame) ? ga_loadgameplaydemo : ga_playdemo;
}


/*
===================
=
= G_CheckDemoStatus
=
= Called after a death or level completion to allow demos to be cleaned up
= Returns true if a new demo loop action will take place
===================
*/

bool G_CheckDemoStatus (void)
{
	// [BC] Support for client-side demos.
	if (!demorecording && ( CLIENTDEMO_IsRecording( ) == false ))
	{ // [RH] Restore the player's userinfo settings.
		D_SetupUserInfo();
	}

	if (demoplayback)
	{
		extern int starttime;
		int endtime = 0;

		if (timingdemo)
			endtime = I_GetTime (false) - starttime;

		C_RestoreCVars ();		// [RH] Restore cvars demo might have changed
		M_Free (demobuffer);
		demobuffer = NULL;

		P_SetupWeapons_ntohton();
		demoplayback = false;
//		netgame = false;
//		multiplayer = false;
		singletics = false;
		for (int i = 1; i < MAXPLAYERS; i++)
			playeringame[i] = 0;
		consoleplayer = 0;
		players[0].camera = NULL;
		if (StatusBar != NULL)
		{
			StatusBar->AttachToPlayer (&players[0]);
		}
		if (singledemo || timingdemo)
		{
			if (timingdemo)
			{
				// [Doruk-Aksoy] features/timedemo: printed, and a quit queued for the handoff, where upstream's I_FatalError left a modal box waiting on Windows.
				Printf ("%s", ComputeTimedemoLine (gametic, endtime, TICRATE).c_str ());
				zx::handoff::QueueUI ({ [](intptr_t, intptr_t) { C_DoCommand ("quit"); }, 0, 0 });
			}
			else
			{
				Printf ("Demo ended.\n");
			}
			gameaction = ga_fullconsole;
			timingdemo = false;
			return false;
		}
		else
		{
			D_AdvanceDemo (); 
		}

		return true; 
	}

	if (demorecording)
	{
		BYTE *formlen;

		WriteByte (DEM_STOP, &demo_p);

		if (demo_compress)
		{
			// Now that the entire BODY chunk has been created, replace it with
			// a compressed version. If the BODY successfully compresses, the
			// contents of the COMP chunk will be changed to indicate the
			// uncompressed size of the BODY.
			uLong len = uLong(demo_p - demobodyspot);
			uLong outlen = (len + len/100 + 12);
			Byte *compressed = new Byte[outlen];
			int r = compress2 (compressed, &outlen, demobodyspot, len, 9);
			if (r == Z_OK && outlen < len)
			{
				formlen = democompspot;
				WriteLong (len, &democompspot);
				memcpy (demobodyspot, compressed, outlen);
				demo_p = demobodyspot + outlen;
			}
			delete[] compressed;
		}
		FinishChunk (&demo_p);
		formlen = demobuffer + 4;
		WriteLong (int(demo_p - demobuffer - 8), &formlen);

		bool saved = M_WriteFile (demoname, demobuffer, int(demo_p - demobuffer));
		const int writeError = errno;
		M_Free (demobuffer); 
		demorecording = false;
		stoprecording = false;
		if (saved)
		{
			Printf ("Demo %s recorded\n", demoname.GetChars()); 
		}
		else
		{
			// [rc4l] With the system's reason, since a demo a CI runner could not write said nothing of why.
			Printf ("Demo %s could not be saved: %s\n", demoname.GetChars(), strerror (writeError));
		}
	}

	return false; 
}

// [BC] New console command that freezes all actors (except the player
// who activated the cheat).

//*****************************************************************************
//
CCMD( freeze )
{
	// [Dusk] Don't allow freeze while playing a demo
	if ( CLIENTDEMO_IsPlaying( ) == true ) {
		Printf ("Cannot freeze during demo playback!\n");
		return;
	}

	if (( NETWORK_GetState( ) == NETSTATE_SINGLE ) || ( NETWORK_GetState( ) == NETSTATE_SINGLE_MULTIPLAYER ))
	{
		// Toggle the freeze mode.
		if ( level.flags2 & LEVEL2_FROZEN )
			level.flags2 &= ~LEVEL2_FROZEN;
		else
			level.flags2|= LEVEL2_FROZEN;

		Printf( "Freeze mode %s\n", ( level.flags2 & LEVEL2_FROZEN ) ? "ON" : "OFF" );

		const int freezemask = 1 << consoleplayer;
		if ( level.flags2 & LEVEL2_FROZEN )
			players[consoleplayer].timefreezer = freezemask;
		else
			players[consoleplayer].timefreezer &= ~freezemask;
	}
}
