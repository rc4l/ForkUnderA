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
//		DOOM main program (D_DoomMain) and game loop (D_DoomLoop),
//		plus functions to determine game mode (shareware, registered),
//		parse command line parameters, configure game parameters (turbo),
//		and call the startup functions.
//
//-----------------------------------------------------------------------------

// HEADER FILES ------------------------------------------------------------

#ifdef _WIN32
#ifdef unix
#undef unix
#endif
#include <direct.h>
#define mkdir(a,b) _mkdir (a)
#else
#include <sys/stat.h>
#endif

#ifdef HAVE_FPU_CONTROL
#include <fpu_control.h>
#endif
#include <float.h>
#include "mcp_bridge.h"
#include "features/mcp-bridge/computation/mcprpc_compute.h"   // [Doruk-Aksoy] ComputeDrawPauseSign

#if defined(__unix__) || defined(__APPLE__)
#include <unistd.h>
#endif

#include <time.h>
#include <math.h>
#include <assert.h>
#include <sys/stat.h>

// [BB] network.h has to be included before stats.h under Linux.
// The reason should be investigated.
#include "network.h"

#include "doomerrors.h"

#include "d_gui.h"
#include "m_random.h"
#include "doomdef.h"
#include "doomstat.h"
#include "gstrings.h"
#include "w_wad.h"
#include "features/addon-catalogue/zx_catalogue.h" // [rc4l] validated at startup, not on first use
#include "features/crashreport/zx_crashreport.h"
#include "features/draw2d/record.h"
#include "features/frame/playerview.h"   // [rc4l] FrameClock
#include "features/hwrender/backendonly.h"
#include "features/identity/zx_identity.h"
#include "features/updater/zx_updater.h" // [rc4l] background auto-update check
#include "features/wad-download/zx_waddownload.h" // [rc4l] background WAD downloads
#include "features/wad-download/zx_wadsearch.h" // [rc4l] where to look for IWADs and PWADs
#include "features/wad-folders/zx_wadfolders.h" // [rc4l] the player's WAD folders, searched before downloading
#include "features/wad-serve/zx_wadserve.h" // [rc4l] serving this server's own WADs to joiners
#include "features/server-hosting/zx_hosting.h" // [rc4l] hosting a server from inside the game
#include "features/server-hosting/zx_hostwatchdog.h" // [rc4l] and dying with the game that started us
#include "features/port-mapping/zx_portmap.h" // [rc4l] and giving back any port we asked for
#include "features/server-browser/zx_joinserver.h" // [rc4l] a failed join lands in the browser
#include "features/global-header/zx_globalheader.h" // [rc4l] Disconnect lands in the main menu
#include "features/speedometer/speedometer.h" // [MobiusU9B] on-screen speed readout
#include "features/startup/zx_startup.h"   // [Doruk-Aksoy] the startup window kept answering
#include "s_sound.h"
#include "v_video.h"
#include "intermission/intermission.h"
#include "f_wipe.h"
#include "features/wipe/wipetrace.h"   // [rc4l] NoteWipeStarted
#include "features/telemetry/telemetry.h"   // [rc4l] SetSoakReady
#include "features/trnslate/trnslate.h" // [Doruk-Aksoy] R_ParseTrnslate
#include "r_data/r_translate.h"
#include "m_argv.h"
#include "m_misc.h"
#include "menu/menu.h"
#include "c_console.h"
#include "c_dispatch.h"
#include "i_system.h"
#include "i_tictime.h"
#include "i_sound.h"
#include "i_video.h"
#include "g_game.h"
#include "hu_stuff.h"
#include "wi_stuff.h"
#include "st_stuff.h"
#include "am_map.h"
#include "p_setup.h"
#include "r_utility.h"
#include "r_sky.h"
#include "d_main.h"
#include "features/mainloop/mainloop.h"
#include "features/time-scale/timescale.h"
#include "features/mainloop/computation/mainloop_compute.h"
#include "features/wadreload/zx_wadreload.h" // [rc4l] ResetStartupStateForRestart()
#include "d_dehacked.h"
#include "cmdlib.h"
#include "s_sound.h"
#include "m_swap.h"
#include "v_text.h"
#include "gi.h"
#include "stats.h"
#include "gameconfigfile.h"
#include "sbar.h"
#include "decallib.h"
#include "version.h"
#include "v_text.h"
// [BC] New #includes.
#include "announcer.h"
#include "chat.h"
#include "cooperative.h"
#include "deathmatch.h"
#include "duel.h"
#include "scoreboard.h"
#include "team.h"
#include "medal.h"
#include "cl_commands.h"
#include "cl_main.h"
#include "features/net-session/netrole.h"
#include "cl_statistics.h"
#include "maprotation.h"
#include "features/server-browser/browser.h"
#include "features/core-pk3/computation/corepk3_compute.h" // [rc4l] which fua_core_*.pk3 is ours

#include <string>
#include <vector>
#include "p_spec.h"
#include "joinqueue.h"
#include "lastmanstanding.h"
#include "campaign.h"
#include "sv_save.h"
#include "callvote.h"
#include "invasion.h"
#include "survival.h"
#include "possession.h"
#include "cl_demo.h"
#include "gamemode.h"
#include "sectinfo.h"
#include "md5.h"
#include "za_database.h"
#include "st_hud.h"
#include "p_acs.h"

#include "st_start.h"
#include "templates.h"
#include "teaminfo.h"
#include "hardware.h"
#include "sbarinfo.h"
#include "d_net.h"
#include "g_level.h"
#include "d_event.h"
#include "d_netinf.h"
#include "v_palette.h"
#include "m_cheat.h"
#include "compatibility.h"
#include "m_joy.h"
#include "sc_man.h"
#include "po_man.h"
#include "resourcefiles/resourcefile.h"
#include "r_renderer.h"
#include "features/frame/framestall.h"   // [rc4l] DebugFrameStall
#include "features/frame/debugorbit.h"   // [rc4l] DebugOrbit
#include "features/frame/viewtrace.h"   // [rc4l] NoteMouseEvent
#include "features/framephase/framephase.h"   // [rc4l] FrameBoundary and the main loop's phases
#include "features/handoff/seam.h"   // [rc4l] NoteMainThread
#include "features/gamecopy/gamecopy.h"   // [rc4l] FillMap
#include "features/own-eye/owneye.h"   // [Doruk-Aksoy] PrepareFrame
#include "features/gamecopy/players.h"    // [rc4l] the eye's FOV
#include "features/decorate-uzdoom/classprops.h"   // [Doruk-Aksoy] CameraFOV
#include "features/gameloop/loop.h"       // [rc4l] FrameBegins, FrameEnds
#include "features/gameloop/hud.h"        // [rc4l] RecordHUD, ReplayHUD
#include "features/gameloop/computation/clientlag_compute.h"   // [Doruk-Aksoy] ComputeClientLagMessage
#include "features/handoff/gamethread.h" // [rc4l] TicInFlight
#include "p_local.h"


// [ZZ] PWO header file
#include "g_shared/pwo.h"

#include "win32/g15/g15.h"
#include "features/latency/latency.h"   // [rc4l] latency/ counters
#include "features/join-screen/joinscreen.h" // [Doruk-Aksoy] JoinScreen_Draw
#include "features/stock-extras/computation/stockextras_compute.h" // [Doruk-Aksoy] lights.pk3 and brightmaps.pk3
#include "computation/cvarinfo_compute.h" // [Doruk-Aksoy] CVARINFO's attribute words
#include "features/id24-sbardef/sbardef.h" // [Doruk-Aksoy] SBARDEF read beside SBARINFO
#include "features/effects/effects.h" // [Doruk-Aksoy] zx::effects::Forget
#include "features/net-snapshot/capture.h" // [Doruk-Aksoy] zx::netsnapshot::ForgetClassData
#include "features/acs-keyinput/keyinput.h" // [Doruk-Aksoy] zx::keyinput::NoteGameHasKeys
#include "features/defcvars/defcvars.h" // [Doruk-Aksoy] D_GrabCVarDefaults
EXTERN_CVAR(Bool, hud_althud)
void DrawHUD();

extern player_t *Player;

// MACROS ------------------------------------------------------------------

// TYPES -------------------------------------------------------------------

// EXTERNAL FUNCTION PROTOTYPES --------------------------------------------

extern void ReadStatistics();
extern void M_RestoreMode ();
extern void M_SetDefaultMode ();
extern void R_ExecuteSetViewSize ();
extern void G_NewInit ();
extern void SetupPlayerClasses ();
extern void HUD_InitHud();
const FIWADInfo *D_FindIWAD(TArray<FString> &wadfiles, const char *iwad, const char *basewad);

// PUBLIC FUNCTION PROTOTYPES ----------------------------------------------

void D_CheckNetGame ();
void D_ProcessEvents ();
void G_BuildTiccmd (ticcmd_t* cmd);
void D_DoAdvanceDemo ();
void D_AddWildFile (TArray<FString> &wadfiles, const char *pattern);
void D_LoadWadSettings ();

// PRIVATE FUNCTION PROTOTYPES ---------------------------------------------

void D_DoomLoop ();
static const char *BaseFileSearch (const char *file, const char *ext, bool lookfirstinprogdir=false);

// EXTERNAL DATA DECLARATIONS ----------------------------------------------

EXTERN_CVAR (Float, turbo)
EXTERN_CVAR (String, gender)
EXTERN_CVAR (Bool, freelook)
EXTERN_CVAR (Float, m_pitch)
EXTERN_CVAR (Float, m_yaw)
EXTERN_CVAR (Bool, invertmouse)
EXTERN_CVAR (Bool, lookstrafe)
EXTERN_CVAR (Int, screenblocks)
EXTERN_CVAR (Bool, sv_cheats)
EXTERN_CVAR (Bool, sv_unlimited_pickup)

extern int testingmode;
extern bool setmodeneeded;
extern int NewWidth, NewHeight, NewBits, DisplayBits;
EXTERN_CVAR (Bool, st_scale)
extern bool gameisdead;
extern bool demorecording;
extern bool M_DemoNoPlay;	// [RH] if true, then skip any demos in the loop
extern bool insave;


// PUBLIC DATA DEFINITIONS -------------------------------------------------

// [BC] fraglimit/timelimit have been moved to a more appropriate location.

CVAR (Int, wipetype, 1, CVAR_ARCHIVE);
CVAR (Int, snd_drawoutput, 0, 0);
CUSTOM_CVAR (String, vid_cursor, "None", CVAR_ARCHIVE | CVAR_NOINITCALL)
{
	// [TP/BB] The server does not use cursors.
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		return;

	// [rc4l] ZandroX default: use the OS cursor, not the game's CursorPic / "cursor" lump (e.g.
	// Freedoom's rabbit-head). The default value "None" now means "the native OS pointer"; a user can
	// still opt into a game graphic by setting vid_cursor to a texture name.
	if (!stricmp(self, "None"))
	{
		I_SetCursor(NULL);
		return;
	}

	// An explicit name: use that graphic, falling back to the OS cursor (not a surprise lump) if the
	// texture can't be found.
	if (!I_SetCursor(TexMan[self]))
	{
		I_SetCursor(NULL);
	}
}

bool DrawFSHUD;				// [RH] Draw fullscreen HUD?
TArray<FString> allwads;
// [BB]
TArray<FString> autoloadedwads;
TArray<FString> optionalwads; // [TP] Files loaded with -optfile
bool devparm;				// started game with -devparm
const char *D_DrawIcon;	// [RH] Patch name of icon to draw on next refresh
int NoWipe;				// [RH] Allow wipe? (Needs to be set each time)
bool singletics = false;	// debug flag to cancel adaptiveness
FString startmap;
bool autostart;
FString StoredWarp;
extern FString StoredReloadMap; // [rc4l] set by wad_reload to boot into a map after a restart
bool advancedemo;
FILE *debugfile;
FILE *hashfile;
event_t events[MAXEVENTS];
int eventhead;
int eventtail;
gamestate_t wipegamestate = GS_DEMOSCREEN;	// can be -1 to force a wipe
bool PageBlank;
FTexture *Page;
FTexture *Advisory;
bool nospriterename;
FStartupInfo DoomStartupInfo;
FString lastIWAD;
int restart = 0;

// [rc4l] See D_RequestRestart in d_main.h: the throw is deferred to the top of D_DoomLoop so it
// never has to unwind through Objective-C frames.
static bool s_restartRequested = false;

void D_RequestRestart()
{
	s_restartRequested = true;
}

cycle_t FrameCycles;


// PRIVATE DATA DEFINITIONS ------------------------------------------------

static int demosequence;
static int pagetic;

// CODE --------------------------------------------------------------------

//==========================================================================
//
// D_ProcessEvents
//
// Send all the events of the given timestamp down the responder chain.
// Events are asynchronous inputs generally generated by the game user.
// Events can be discarded if no responder claims them
//
//==========================================================================

void D_ProcessEvents (void)
{
	event_t *ev;
		
	// [RH] If testing mode, do not accept input until test is over
	if (testingmode)
	{
		if (testingmode == 1)
		{
			M_SetDefaultMode ();
		}
		else if (testingmode <= I_GetTime(false))
		{
			M_RestoreMode ();
		}
		return;
	}

	// [Doruk-Aksoy] features/acs-keyinput: the console, a menu or chat taking the keyboard lets go of the keys scripts saw held.
	zx::keyinput::NoteGameHasKeys();

	for (; eventtail != eventhead ; eventtail = (eventtail+1)&(MAXEVENTS-1))
	{
		ev = &events[eventtail];
		if (ev->type == EV_None)
			continue;
		// [rc4l] features/latency: the first input no frame has shown yet.
		if (ev->type != EV_DeviceChange)
			zx::latency::NoteInput();
		if (ev->type == EV_DeviceChange)
			UpdateJoystickMenu(I_UpdateDeviceList());
		if (C_Responder (ev))
			continue;				// console ate the event
		if (M_Responder (ev))
			continue;				// menu ate the event
		G_Responder (ev);
	}
}

//==========================================================================
//
// D_PostEvent
//
// Called by the I/O functions when input is detected.
//
//==========================================================================

void D_PostEvent (const event_t *ev)
{
	// Do not post duplicate consecutive EV_DeviceChange events.
	if (ev->type == EV_DeviceChange && events[eventhead].type == EV_DeviceChange)
	{
		return;
	}
	events[eventhead] = *ev;
	// [rc4l] A mouse move turns the view unless the game is paused or a menu or the console is up.
	// [Doruk-Aksoy] Nor while a CLIENTSIDE script's UI mode holds the mouse.
	const bool mouseTurnsView = !paused && menuactive == MENU_Off && ConsoleState != c_down && ConsoleState != c_falling
		&& (ev->type != EV_Mouse || !zx::keyinput::HoldsView());
	if (ev->type == EV_Mouse)
		zx::frame::NoteMouseEvent(mouseTurnsView);   // [rc4l] fua_viewtrace
	if (ev->type == EV_Mouse && mouseTurnsView)
	{
		if (Button_Mlook.bDown || freelook)
		{
			int look = int(ev->y * m_pitch * mouse_sensitivity * 16.0);
			if (invertmouse)
				look = -look;
			// [AK] Force interpolation if we're using the old Skulltag mouse movement.
			G_AddViewPitch (look, !cl_useskulltagmouse);
			events[eventhead].y = 0;
		}
		if (!Button_Strafe.bDown && !lookstrafe)
		{
			// [AK] Force interpolation if we're using the old Skulltag mouse movement.
			G_AddViewAngle (int(ev->x * m_yaw * mouse_sensitivity * 8.0), !cl_useskulltagmouse);
			events[eventhead].x = 0;
		}
		if ((events[eventhead].x | events[eventhead].y) == 0)
		{
			return;
		}
	}
	eventhead = (eventhead+1)&(MAXEVENTS-1);
}

//==========================================================================
//
// D_RemoveNextCharEvent
//
// Removes the next EV_GUI_Char event in the input queue. Used by the menu,
// since it (generally) consumes EV_GUI_KeyDown events and not EV_GUI_Char
// events, and it needs to ensure that there is no left over input when it's
// done. If there are multiple EV_GUI_KeyDowns before the EV_GUI_Char, then
// there are dead chars involved, so those should be removed, too. We do
// this by changing the message type to EV_None rather than by actually
// removing the event from the queue.
// 
//==========================================================================

void D_RemoveNextCharEvent()
{
	assert(events[eventtail].type == EV_GUI_Event && events[eventtail].subtype == EV_GUI_KeyDown);
	for (int evnum = eventtail; evnum != eventhead; evnum = (evnum+1) & (MAXEVENTS-1))
	{
		event_t *ev = &events[evnum];
		if (ev->type != EV_GUI_Event)
			break;
		if (ev->subtype == EV_GUI_KeyDown || ev->subtype == EV_GUI_Char)
		{
			ev->type = EV_None;
			if (ev->subtype == EV_GUI_Char)
				break;
		}
		else
		{
			break;
		}
	}
}

//==========================================================================
//
// CVAR dmflags
//
//==========================================================================

// [AK] Added CVAR_GAMEPLAYFLAGSET.
CUSTOM_CVAR (Int, dmflags, 0, CVAR_SERVERINFO | CVAR_CAMPAIGNLOCK | CVAR_GAMEPLAYFLAGSET)
{
	// In case DF_NO_FREELOOK was changed, reinitialize the sky
	// map. (If no freelook, then no need to stretch the sky.)
	if (sky1texture.isValid())
		R_InitSkyMap ();

	if (self & DF_NO_FREELOOK)
	{
		// [BC] Only write this byte if we're recording a demo. Otherwise, just do it!
		if ( demorecording )
			Net_WriteByte (DEM_CENTERVIEW);
		else
		{
			if ( players[consoleplayer].mo )
				players[consoleplayer].mo->pitch = 0;
		}
	}
	// If nofov is set, force everybody to the arbitrator's FOV.
	if ((self & DF_NO_FOV) && consoleplayer == Net_Arbitrator)
	{
		BYTE fov;

		Net_WriteByte (DEM_FOV);

		// If the game is started with DF_NO_FOV set, the arbitrator's
		// DesiredFOV will not be set when this callback is run, so
		// be sure not to transmit a 0 FOV.
		fov = (BYTE)players[consoleplayer].DesiredFOV;
		if (fov == 0)
		{
			fov = 90;
		}
		Net_WriteByte (fov);
	}

	// [BC] If we're the server, tell clients that the dmflags changed.
	// [AK] Moved everything into a separate function to avoid code duplication.
	SERVER_FlagsetChanged( self );
}

CVAR (Flag, sv_nohealth,		dmflags, DF_NO_HEALTH);
CVAR (Flag, sv_noitems,			dmflags, DF_NO_ITEMS);
CVAR (Flag, sv_weaponstay,		dmflags, DF_WEAPONS_STAY);
CVAR (Flag, sv_falldamage,		dmflags, DF_FORCE_FALLINGHX);
CVAR (Flag, sv_oldfalldamage,	dmflags, DF_FORCE_FALLINGZD);
CVAR (Flag, sv_samelevel,		dmflags, DF_SAME_LEVEL);
CVAR (Flag, sv_spawnfarthest,	dmflags, DF_SPAWN_FARTHEST);
CVAR (Flag, sv_forcerespawn,	dmflags, DF_FORCE_RESPAWN);
CVAR (Flag, sv_noarmor,			dmflags, DF_NO_ARMOR);
CVAR (Flag, sv_noexit,			dmflags, DF_NO_EXIT);
CVAR (Flag, sv_infiniteammo,	dmflags, DF_INFINITE_AMMO);
CVAR (Flag, sv_nomonsters,		dmflags, DF_NO_MONSTERS);
CVAR (Flag, sv_monsterrespawn,	dmflags, DF_MONSTERS_RESPAWN);
CVAR (Flag, sv_itemrespawn,		dmflags, DF_ITEMS_RESPAWN);
CVAR (Flag, sv_fastmonsters,	dmflags, DF_FAST_MONSTERS);
CVAR (Flag, sv_nojump,			dmflags, DF_NO_JUMP);
CVAR (Flag, sv_allowjump,		dmflags, DF_YES_JUMP);
CVAR (Flag, sv_nofreelook,		dmflags, DF_NO_FREELOOK);
CVAR (Flag, sv_allowfreelook,	dmflags, DF_YES_FREELOOK);
CVAR (Flag, sv_nofov,			dmflags, DF_NO_FOV);
CVAR (Flag, sv_noweaponspawn,	dmflags, DF_NO_COOP_WEAPON_SPAWN);
CVAR (Flag, sv_nocrouch,		dmflags, DF_NO_CROUCH);
CVAR (Flag, sv_allowcrouch,		dmflags, DF_YES_CROUCH);
// [BB] New CVARs for Skulltag's flags.
CVAR (Flag, sv_coop_loseinventory,	dmflags, DF_COOP_LOSE_INVENTORY);
CVAR (Flag, sv_coop_losekeys,		dmflags, DF_COOP_LOSE_KEYS);
CVAR (Flag, sv_coop_loseweapons,	dmflags, DF_COOP_LOSE_WEAPONS);
CVAR (Flag, sv_coop_losearmor,		dmflags, DF_COOP_LOSE_ARMOR);
CVAR (Flag, sv_coop_losepowerups,	dmflags, DF_COOP_LOSE_POWERUPS);
CVAR (Flag, sv_coop_loseammo,		dmflags, DF_COOP_LOSE_AMMO);
CVAR (Flag, sv_coop_halveammo,		dmflags, DF_COOP_HALVE_AMMO);
// Some (hopefully cleaner) interface to these settings.
CVAR (Mask, sv_crouch,			dmflags, DF_NO_CROUCH|DF_YES_CROUCH);
CVAR (Mask, sv_jump,			dmflags, DF_NO_JUMP|DF_YES_JUMP);
CVAR (Mask, sv_fallingdamage,	dmflags, DF_FORCE_FALLINGHX|DF_FORCE_FALLINGZD);
CVAR (Mask, sv_freelook,		dmflags, DF_NO_FREELOOK|DF_YES_FREELOOK);

//==========================================================================
//
// CVAR dmflags2
//
// [RH] From Skull Tag. Some of these were already done as separate cvars
// (such as bfgaiming), but I collected them here like Skull Tag does.
//
//==========================================================================

// [AK] Added CVAR_GAMEPLAYFLAGSET.
CUSTOM_CVAR (Int, dmflags2, 0, CVAR_SERVERINFO | CVAR_CAMPAIGNLOCK | CVAR_GAMEPLAYFLAGSET)
{
	// [BC] If we're the server, tell clients that the dmflags changed.
	// [AK] Moved everything into a separate function to avoid code duplication.
	SERVER_FlagsetChanged( self );

	// Stop the automap if we aren't allowed to use it.
	if ((self & DF2_NO_AUTOMAP) && automapactive)
		AM_Stop ();

	for (int i = 0; i < MAXPLAYERS; i++)
	{
		player_t *p = &players[i];

		if (!playeringame[i])
			continue;

		// Revert our view to our own eyes if spying someone else.
		if (self & DF2_DISALLOW_SPYING)
		{
			// The player isn't looking through its own eyes, so make it.
			// [AK] Allow spectators to keep spying on other actors.
			if ((p->camera != p->mo) && p->bSpectating == false)
			{
				p->camera = p->mo;

				S_UpdateSounds (p->camera);
				// [BB] The server doesn't have a status bar.
				if ( StatusBar != NULL )
				{
					StatusBar->AttachToPlayer (p);

					if (demoplayback || (NETWORK_GetState( ) != NETSTATE_SINGLE) )
						StatusBar->ShowPlayerName ();
				}
			}
		}

		// Come out of chasecam mode if we're not allowed to use chasecam.
		// [rc4l] uzdoom@15b1c7125: use CheckCheatmode, which is the single place that decides
		// whether cheats are allowed, instead of re-deriving it here and drifting from it.
		if (!(dmflags2 & DF2_CHASECAM) && CheckCheatmode(false))
		{
			// Take us out of chasecam mode only.
			// [AK] Allow spectators to keep using the chasecam.
			if ((p->cheats & CF_CHASECAM) && p->bSpectating == false)
				cht_DoCheat (p, CHT_CHASECAM);
		}
	}
}

CVAR (Flag, sv_weapondrop,			dmflags2, DF2_YES_WEAPONDROP);
CVAR (Flag, sv_noteamswitch,		dmflags2, DF2_NO_TEAM_SWITCH);
CVAR (Flag, sv_doubleammo,			dmflags2, DF2_YES_DOUBLEAMMO);
CVAR (Flag, sv_degeneration,		dmflags2, DF2_YES_DEGENERATION);
CVAR (Flag, sv_bfgfreeaim,			dmflags2, DF2_YES_FREEAIMBFG);
CVAR (Flag, sv_barrelrespawn,		dmflags2, DF2_BARRELS_RESPAWN);
CVAR (Flag, sv_keepfrags,			dmflags2, DF2_YES_KEEPFRAGS);
CVAR (Flag, sv_norespawn,			dmflags2, DF2_NO_RESPAWN);
CVAR (Flag, sv_losefrag,			dmflags2, DF2_YES_LOSEFRAG);
CVAR (Flag, sv_norespawninvul,		dmflags2, DF2_NO_RESPAWN_INVUL);
CVAR (Flag, sv_samespawnspot,		dmflags2, DF2_SAME_SPAWN_SPOT);
CVAR (Flag, sv_infiniteinventory,	dmflags2, DF2_INFINITE_INVENTORY);
CVAR (Flag, sv_killallmonsters,		dmflags2, DF2_KILL_MONSTERS);
CVAR (Flag, sv_noautomap,			dmflags2, DF2_NO_AUTOMAP);
CVAR (Flag, sv_noautomapallies,		dmflags2, DF2_NO_AUTOMAP_ALLIES);
CVAR (Flag, sv_disallowspying,		dmflags2, DF2_DISALLOW_SPYING);
CVAR (Flag, sv_chasecam,			dmflags2, DF2_CHASECAM);
CVAR (Flag, sv_disallowsuicide,		dmflags2, DF2_NOSUICIDE);
CVAR (Flag, sv_noautoaim,			dmflags2, DF2_NOAUTOAIM);
CVAR (Flag, sv_dontcheckammo,		dmflags2, DF2_DONTCHECKAMMO);
CVAR (Flag, sv_killbossmonst,		dmflags2, DF2_KILLBOSSMONST);
CVAR (Flag, sv_nocountendmonst,		dmflags2, DF2_NOCOUNTENDMONST);
CVAR (Flag, sv_respawnsuper,		dmflags2, DF2_RESPAWN_SUPER);
CVAR (Flag, sv_norunes,				dmflags2, DF2_NO_RUNES);
CVAR (Flag, sv_instantreturn,		dmflags2, DF2_INSTANT_RETURN);
CVAR (Flag, sv_noteamselect,		dmflags2, DF2_NO_TEAM_SELECT);
CVAR (Flag, sv_shotgunstart,		dmflags2, DF2_SHOTGUNSTART);

//==========================================================================
//
// [BB] CVAR zadmflags
//
//==========================================================================

// [BB/EP] Only necessary to handle ZADF_FORCE_VIDEO_DEFAULTS.
EXTERN_CVAR(Int, r_lightmode)
EXTERN_CVAR(Int, r_distfog)

// [AK] Added CVAR_CAMPAIGNLOCK and CVAR_GAMEPLAYFLAGSET.
CUSTOM_CVAR (Int, zadmflags, 0, CVAR_SERVERINFO | CVAR_CAMPAIGNLOCK | CVAR_GAMEPLAYFLAGSET)
{
	// [Dusk] If we just turned sv_sharedkeys on, share keys now.
	if ((( self ^ self.GetPastValue() ) & ZADF_SHARE_KEYS ) & ( self & ZADF_SHARE_KEYS ))
		SERVER_SyncSharedKeys( MAXPLAYERS, true );

	// [AK] If we changed sv_forcesoftwarepitchlimits, reimpose the new pitch limits for everyone.
	if (( self ^ self.GetPastValue() ) & ZADF_FORCE_SOFTWARE_PITCH_LIMITS )
		P_ResetPlayerPitchLimits();

	// [AK] If we're the server and just turned sv_donthidestats on, update the health and armor
	// of all enemy players, for all players.
	if (( NETWORK_GetState( ) == NETSTATE_SERVER ) && ((( self ^ self.GetPastValue() ) & ZADF_DONT_HIDE_STATS ) & ( self & ZADF_DONT_HIDE_STATS )))
	{
		for ( ULONG ulIdx = 0; ulIdx < MAXPLAYERS; ulIdx++ )
		{
			// [AK] Don't update enemy player stats for bots.
			if (( players[ulIdx].bIsBot ) || ( players[ulIdx].mo == NULL ))
				continue;

			for ( ULONG ulOtherIdx = 0; ulOtherIdx < MAXPLAYERS; ulOtherIdx++ )
			{
				// [AK] Don't update the player's own stats for themselves.
				if (( ulOtherIdx != ulIdx ) && ( players[ulIdx].mo->IsTeammate( players[ulOtherIdx].mo ) == false ))
				{
					SERVERCOMMANDS_SetPlayerHealth( ulOtherIdx, ulIdx, SVCF_ONLYTHISCLIENT );
					SERVERCOMMANDS_SetPlayerArmor( ulOtherIdx, ulIdx, SVCF_ONLYTHISCLIENT );
				}
			}
		}
	}

	// [AK] If we changed sv_dontoverrideplayercolors, rebuild the player translations.
	// The server doesn't need to do this.
	if (( NETWORK_GetState( ) != NETSTATE_SERVER ) && (( self ^ self.GetPastValue() ) & ZADF_DONT_OVERRIDE_PLAYER_COLORS ))
		D_UpdatePlayerColors();

	// [BB] If we're the server, tell clients that the dmflags changed.
	// [AK] Moved everything into a separate function to avoid code duplication.
	SERVER_FlagsetChanged( self );

	// [BB/EP] This makes r_lightmode and r_distfog handle ZADF_FORCE_VIDEO_DEFAULTS.
	if ( gamestate != GS_STARTUP )
	{
		r_lightmode.Callback();
		r_distfog.Callback();
	}
}

CVAR (Flag, sv_noidentifytarget,			zadmflags, ZADF_NO_IDENTIFY_TARGET);
CVAR (Flag, sv_fua_noidentifyactors,		zadmflags, ZADF_FUA_NO_IDENTIFY_ACTORS); // [MobiusU9B] features/crosshair
CVAR (Flag, sv_accuratecrosshair,		zadmflags, ZADF_ACCURATE_CROSSHAIR); // [Doruk-Aksoy] features/accurate-aim
CVAR (Flag, sv_applylmsspectatorsettings,	zadmflags, ZADF_ALWAYS_APPLY_LMS_SPECTATORSETTINGS);
CVAR (Flag, sv_nocoopinfo,			zadmflags, ZADF_NO_COOP_INFO);
CVAR (Flag, sv_unblockplayers,			zadmflags, ZADF_UNBLOCK_PLAYERS);
CVAR (Flag, sv_nomedals,			zadmflags, ZADF_NO_MEDALS);
CVAR (Flag, sv_sharekeys,			zadmflags, ZADF_SHARE_KEYS);
CVAR (Flag, sv_keepteams,			zadmflags, ZADF_YES_KEEP_TEAMS);
CVAR (Flag, sv_forcevideodefaults,	zadmflags, ZADF_FORCE_VIDEO_DEFAULTS);
CVAR (Flag, sv_norocketjumping,		zadmflags, ZADF_NO_ROCKET_JUMPING);
CVAR (Flag, sv_awarddamageinsteadkills,		zadmflags, ZADF_AWARD_DAMAGE_INSTEAD_KILLS);
CVAR (Flag, sv_forcealpha,		zadmflags, ZADF_FORCE_ALPHA);
CVAR (Flag, sv_coop_spactorspawn,	zadmflags, ZADF_COOP_SP_ACTOR_SPAWN);
CVAR (Flag, sv_maxbloodscalar,		zadmflags, ZADF_MAX_BLOOD_SCALAR);
CVAR (Flag, sv_unblockallies,		zadmflags, ZADF_UNBLOCK_ALLIES);
CVAR (Flag, sv_nodrop,				zadmflags, ZADF_NODROP);
CVAR (Flag, sv_survival_nomapresetondeath, zadmflags, ZADF_SURVIVAL_NO_MAP_RESET_ON_DEATH);
CVAR (Flag, sv_deadplayerscankeepinventory, zadmflags, ZADF_DEAD_PLAYERS_CAN_KEEP_INVENTORY);
CVAR (Flag, sv_nounlaggedbfgtracers, zadmflags, ZADF_NOUNLAGGED_BFG_TRACERS);
CVAR (Flag, sv_nodoorclose, zadmflags, ZADF_NODOORCLOSE);
CVAR (Flag, sv_forcesoftwarepitchlimits, zadmflags, ZADF_FORCE_SOFTWARE_PITCH_LIMITS);
CVAR (Flag, sv_shootthroughallies, zadmflags, ZADF_SHOOT_THROUGH_ALLIES);
CVAR (Flag, sv_dontpushallies, zadmflags, ZADF_DONT_PUSH_ALLIES);
CVAR (Flag, sv_dontkeepjoinqueue, zadmflags, ZADF_DONT_KEEP_JOIN_QUEUE);
CVAR (Flag, sv_donthidestats, zadmflags, ZADF_DONT_HIDE_STATS);
CVAR (Flag, sv_dontoverrideplayercolors, zadmflags, ZADF_DONT_OVERRIDE_PLAYER_COLORS);
CVAR (Flag, sv_nospawntelefog, zadmflags, ZADF_NO_SPAWN_TELEFOG);
CVAR (Flag, sv_noallyicons, zadmflags, ZADF_NO_ALLY_ICONS);
CVAR (Flag, sv_noenemyicons, zadmflags, ZADF_NO_ENEMY_ICONS);

// Old name kept for compatibility
CVAR (Flag, sv_forcegldefaults,		zadmflags, ZADF_FORCE_VIDEO_DEFAULTS);

//==========================================================================
//
// CVAR compatflags
//
//==========================================================================

int i_compatflags, i_compatflags2;	// internal compatflags composed from the compatflags CVAR and MAPINFO settings
int ii_compatflags, ii_compatflags2, ib_compatflags;

EXTERN_CVAR(Int, compatmode)

static int GetCompatibility(int mask)
{
	if (level.info == NULL) return mask;
	else return (mask & ~level.info->compatmask) | (level.info->compatflags & level.info->compatmask);
}

static int GetCompatibility2(int mask)
{
	return (level.info == NULL) ? mask
		: (mask & ~level.info->compatmask2) | (level.info->compatflags2 & level.info->compatmask2);
}

// [BB] Removed the CVAR_ARCHIVE flag.
// [AK] Added CVAR_CAMPAIGNLOCK and CVAR_GAMEPLAYFLAGSET.
CUSTOM_CVAR (Int, compatflags, 0, CVAR_SERVERINFO | CVAR_CAMPAIGNLOCK | CVAR_GAMEPLAYFLAGSET)
{
	int old = i_compatflags;
	i_compatflags = GetCompatibility(self) | ii_compatflags;
	if ((old ^ i_compatflags) & COMPATF_POLYOBJ)
	{
		FPolyObj::ClearAllSubsectorLinks();
	}

	// [BC] If we're the server, tell clients that the dmflags changed.
	// [AK] Moved everything into a separate function to avoid code duplication.
	SERVER_FlagsetChanged( self );
}

// [BB] Removed the CVAR_ARCHIVE flag.
// [AK] Added CVAR_CAMPAIGNLOCK and CVAR_GAMEPLAYFLAGSET.
CUSTOM_CVAR (Int, compatflags2, 0, CVAR_SERVERINFO | CVAR_CAMPAIGNLOCK | CVAR_GAMEPLAYFLAGSET)
{
	i_compatflags2 = GetCompatibility2(self) | ii_compatflags2;

	// [BB] If we're the server, tell clients that compatflags2 changed.
	// [AK] Moved everything into a separate function to avoid code duplication.
	SERVER_FlagsetChanged( self );
}

//==========================================================================
//
// [BB] CVAR zacompatflags
//
//==========================================================================

// [AK] Added CVAR_CAMPAIGNLOCK and CVAR_GAMEPLAYFLAGSET.
CUSTOM_CVAR (Int, zacompatflags, 0, CVAR_SERVERINFO | CVAR_CAMPAIGNLOCK | CVAR_GAMEPLAYFLAGSET)
{
	// [BC] If we're the server, tell clients that the dmflags changed.
	// [AK] Moved everything into a separate function to avoid code duplication.
	SERVER_FlagsetChanged( self );
}

// [TP] Added CVAR_SERVERINFO
CUSTOM_CVAR(Int, compatmode, 0, CVAR_ARCHIVE|CVAR_NOINITCALL|CVAR_SERVERINFO)
{
	int v, w = 0;

	switch (self)
	{
	default:
	case 0:
		v = 0;
		break;

	// [rc4l] Presets 1-9 are UZDoom's (d_main.cpp at a8e7a7c9c9, after uzdoom@bc76062a78), whose COMPATF_VILEGHOSTS is our COMPATF_CORPSEGIBS bit.
	case 1:	// Doom2.exe compatible with a few relaxed settings
		v = COMPATF_SHORTTEX|COMPATF_STAIRINDEX|COMPATF_USEBLOCKING|COMPATF_NODOORLIGHT|COMPATF_SPRITESORT|
			COMPATF_TRACE|COMPATF_MISSILECLIP|COMPATF_SOUNDTARGET|COMPATF_DEHHEALTH|COMPATF_CROSSDROPOFF|
			COMPATF_LIGHT|COMPATF_MASKEDMIDTEX;
		w = COMPATF2_FLOORMOVE|COMPATF2_EXPLODE1|COMPATF2_RESERVEDLINEFLAG|COMPATF2_HITSCANSWITCHES|
			COMPATF2_INFINITEMELEE|COMPATF2_NOSOULCEILBOUNCE;
		break;

	case 2:	// same as 1 but stricter (NO_PASSMOBJ and INVISIBILITY are also set)
		v = COMPATF_SHORTTEX|COMPATF_STAIRINDEX|COMPATF_USEBLOCKING|COMPATF_NODOORLIGHT|COMPATF_SPRITESORT|
			COMPATF_TRACE|COMPATF_MISSILECLIP|COMPATF_SOUNDTARGET|COMPATF_NO_PASSMOBJ|COMPATF_LIMITPAIN|
			COMPATF_DEHHEALTH|COMPATF_INVISIBILITY|COMPATF_CROSSDROPOFF|COMPATF_CORPSEGIBS|COMPATF_HITSCAN|
			COMPATF_WALLRUN|COMPATF_NOTOSSDROPS|COMPATF_LIGHT|COMPATF_MASKEDMIDTEX;
		w = COMPATF2_BADANGLES|COMPATF2_FLOORMOVE|COMPATF2_POINTONLINE|COMPATF2_EXPLODE2|COMPATF2_VOODOOZOMBIES|
			COMPATF2_EMULATEMIKOPORTALS|COMPATF2_RESERVEDLINEFLAG|COMPATF2_HITSCANSWITCHES|
			COMPATF2_MONSTERPROJLINES|COMPATF2_INFINITEMELEE|COMPATF2_NOSOULCEILBOUNCE;
		break;

	case 3: // Boom compat mode
		v = COMPATF_TRACE|COMPATF_SOUNDTARGET|COMPATF_BOOMSCROLL|COMPATF_MISSILECLIP|COMPATF_MASKEDMIDTEX;
		w = COMPATF2_EXPLODE1|COMPATF2_RESERVEDLINEFLAG|COMPATF2_TRANSFERSECRET|COMPATF2_HITSCANSWITCHES|
			COMPATF2_INFINITEMELEE|COMPATF2_BOOMUSEBLOCKING|COMPATF2_BOOMSCROLLSTRICT|COMPATF2_NOSOULCEILBOUNCE;
		break;

	case 4: // Old ZDoom compat mode
		v = COMPATF_SOUNDTARGET|COMPATF_LIGHT;
		w = COMPATF2_MULTIEXIT|COMPATF2_TELEPORT|COMPATF2_PUSHWINDOW|COMPATF2_CHECKSWITCHRANGE|
			COMPATF2_RESERVEDLINEFLAG|COMPATF2_TRANSFERSECRET;
		break;

	case 5: // MBF compat mode
		v = COMPATF_TRACE|COMPATF_SOUNDTARGET|COMPATF_BOOMSCROLL|COMPATF_MISSILECLIP|COMPATF_MUSHROOM|
			COMPATF_MBFMONSTERMOVE|COMPATF_NOBLOCKFRIENDS|COMPATF_MASKEDMIDTEX;
		w = COMPATF2_EXPLODE1|COMPATF2_AVOIDHAZARDS|COMPATF2_STAYONLIFT|COMPATF2_RESERVEDLINEFLAG|	// [Doruk-Aksoy] uzdoom@196a4c0b3, and e38d46f3d's reserved line flag
			COMPATF2_TRANSFERSECRET|COMPATF2_HITSCANSWITCHES|COMPATF2_INFINITEMELEE|COMPATF2_BOOMUSEBLOCKING|
			COMPATF2_BOOMSCROLLSTRICT|COMPATF2_NOSOULCEILBOUNCE;
		break;

	case 6:	// Boom with some added settings to reenable some 'broken' behavior
		v = COMPATF_TRACE|COMPATF_SOUNDTARGET|COMPATF_BOOMSCROLL|COMPATF_MISSILECLIP|COMPATF_NO_PASSMOBJ|
			COMPATF_INVISIBILITY|COMPATF_HITSCAN|COMPATF_WALLRUN|COMPATF_NOTOSSDROPS|COMPATF_MASKEDMIDTEX;
		w = COMPATF2_POINTONLINE|COMPATF2_EXPLODE2|COMPATF2_EMULATEMIKOPORTALS|COMPATF2_RESERVEDLINEFLAG|
			COMPATF2_TRANSFERSECRET|COMPATF2_HITSCANSWITCHES|COMPATF2_MONSTERPROJLINES|COMPATF2_INFINITEMELEE|
			COMPATF2_BOOMUSEBLOCKING|COMPATF2_BOOMSCROLLSTRICT|COMPATF2_NOSOULCEILBOUNCE;
		break;

	// [rc4l] uzdoom@52f1c8a0, uzdoom@a6e1114d and uzdoom@cedc14d1d's presets.
	case 7: // Stricter MBF compatibility
		v = COMPATF_NOBLOCKFRIENDS|COMPATF_MBFMONSTERMOVE|COMPATF_INVISIBILITY|COMPATF_NOTOSSDROPS|COMPATF_MUSHROOM|
			COMPATF_NO_PASSMOBJ|COMPATF_BOOMSCROLL|COMPATF_WALLRUN|COMPATF_TRACE|COMPATF_HITSCAN|COMPATF_MISSILECLIP|
			COMPATF_MASKEDMIDTEX|COMPATF_SOUNDTARGET;
		w = COMPATF2_POINTONLINE|COMPATF2_EXPLODE1|COMPATF2_EXPLODE2|COMPATF2_AVOIDHAZARDS|COMPATF2_STAYONLIFT|
			COMPATF2_RESERVEDLINEFLAG|COMPATF2_EMULATEMIKOPORTALS|COMPATF2_TRANSFERSECRET|COMPATF2_HITSCANSWITCHES|
			COMPATF2_MONSTERPROJLINES|COMPATF2_INFINITEMELEE|COMPATF2_BOOMUSEBLOCKING|COMPATF2_BOOMSCROLLSTRICT|
			COMPATF2_NOSOULCEILBOUNCE;
		break;

	case 8: // MBF21 compat mode
		v = COMPATF_TRACE|COMPATF_SOUNDTARGET|COMPATF_BOOMSCROLL|COMPATF_MISSILECLIP|COMPATF_CROSSDROPOFF|
			COMPATF_MUSHROOM|COMPATF_MBFMONSTERMOVE|COMPATF_NOBLOCKFRIENDS|COMPATF_MASKEDMIDTEX;
		w = COMPATF2_EXPLODE1|COMPATF2_AVOIDHAZARDS|COMPATF2_STAYONLIFT|COMPATF2_RESERVEDLINEFLAG|COMPATF2_TRANSFERSECRET|
			COMPATF2_HITSCANSWITCHES|COMPATF2_INFINITEMELEE|COMPATF2_BOOMUSEBLOCKING|COMPATF2_BOOMSCROLLSTRICT|
			COMPATF2_FUA_VOODOOCARRY;	// [Doruk-Aksoy] MBF21's voodoo doll carry, ours alone
		break;

	case 9: // Stricter MBF21 compatibility
		v = COMPATF_NOBLOCKFRIENDS|COMPATF_MBFMONSTERMOVE|COMPATF_INVISIBILITY|COMPATF_NOTOSSDROPS|COMPATF_MUSHROOM|
			COMPATF_NO_PASSMOBJ|COMPATF_BOOMSCROLL|COMPATF_WALLRUN|COMPATF_TRACE|COMPATF_HITSCAN|COMPATF_MISSILECLIP|
			COMPATF_CROSSDROPOFF|COMPATF_MASKEDMIDTEX|COMPATF_SOUNDTARGET;
		w = COMPATF2_POINTONLINE|COMPATF2_EXPLODE1|COMPATF2_EXPLODE2|COMPATF2_AVOIDHAZARDS|COMPATF2_STAYONLIFT|
			COMPATF2_RESERVEDLINEFLAG|COMPATF2_EMULATEMIKOPORTALS|COMPATF2_TRANSFERSECRET|COMPATF2_HITSCANSWITCHES|
			COMPATF2_MONSTERPROJLINES|COMPATF2_INFINITEMELEE|COMPATF2_BOOMUSEBLOCKING|COMPATF2_BOOMSCROLLSTRICT|
			COMPATF2_FUA_VOODOOCARRY;	// [Doruk-Aksoy] MBF21's voodoo doll carry, ours alone
		break;
	}
	// [rc4l] Ported from zandronum@0f0415a6f289e72638ed8fc76799fc712976ff92: the role asked through netrole.h.
	// [AK] Don't let clients with RCON access change compatflags or compatflags2.
	// The server will send them the updated values of both CVars.
	if ((zx::net::IsClient() == false) || (CLIENT_HasRCONAccess() == false))
	{
		compatflags = v;
		compatflags2 = w;
	}
}

CVAR (Flag, compat_shortTex,			compatflags,  COMPATF_SHORTTEX);
CVAR (Flag, compat_stairs,				compatflags,  COMPATF_STAIRINDEX);
CVAR (Flag, compat_limitpain,			compatflags,  COMPATF_LIMITPAIN);
CVAR (Flag, compat_silentpickup,		compatflags,  COMPATF_SILENTPICKUP);
CVAR (Flag, compat_nopassover,			compatflags,  COMPATF_NO_PASSMOBJ);
CVAR (Flag, compat_soundslots,			compatflags,  COMPATF_MAGICSILENCE);
CVAR (Flag, compat_wallrun,				compatflags,  COMPATF_WALLRUN);
CVAR (Flag, compat_notossdrops,			compatflags,  COMPATF_NOTOSSDROPS);
CVAR (Flag, compat_useblocking,			compatflags,  COMPATF_USEBLOCKING);
CVAR (Flag, compat_nodoorlight,			compatflags,  COMPATF_NODOORLIGHT);
CVAR (Flag, compat_ravenscroll,			compatflags,  COMPATF_RAVENSCROLL);
CVAR (Flag, compat_soundtarget,			compatflags,  COMPATF_SOUNDTARGET);
CVAR (Flag, compat_dehhealth,			compatflags,  COMPATF_DEHHEALTH);
CVAR (Flag, compat_trace,				compatflags,  COMPATF_TRACE);
CVAR (Flag, compat_dropoff,				compatflags,  COMPATF_DROPOFF);
CVAR (Flag, compat_boomscroll,			compatflags,  COMPATF_BOOMSCROLL);
CVAR (Flag, compat_invisibility,		compatflags,  COMPATF_INVISIBILITY);
CVAR (Flag, compat_silentinstantfloors,	compatflags,  COMPATF_SILENT_INSTANT_FLOORS);
CVAR (Flag, compat_sectorsounds,		compatflags,  COMPATF_SECTORSOUNDS);
CVAR (Flag, compat_missileclip,			compatflags,  COMPATF_MISSILECLIP);
CVAR (Flag, compat_crossdropoff,		compatflags,  COMPATF_CROSSDROPOFF);
CVAR (Flag, compat_anybossdeath,		compatflags,  COMPATF_ANYBOSSDEATH);
CVAR (Flag, compat_minotaur,			compatflags,  COMPATF_MINOTAUR);
CVAR (Flag, compat_mushroom,			compatflags,  COMPATF_MUSHROOM);
CVAR (Flag, compat_mbfmonstermove,		compatflags,  COMPATF_MBFMONSTERMOVE);
CVAR (Flag, compat_corpsegibs,			compatflags,  COMPATF_CORPSEGIBS);
CVAR (Flag, compat_noblockfriends,		compatflags,  COMPATF_NOBLOCKFRIENDS);
CVAR (Flag, compat_spritesort,			compatflags,  COMPATF_SPRITESORT);
CVAR (Flag, compat_hitscan,				compatflags,  COMPATF_HITSCAN);
CVAR (Flag, compat_light,				compatflags,  COMPATF_LIGHT);
CVAR (Flag, compat_polyobj,				compatflags,  COMPATF_POLYOBJ);
CVAR (Flag, compat_maskedmidtex,		compatflags,  COMPATF_MASKEDMIDTEX);
CVAR (Flag, compat_badangles,			compatflags2, COMPATF2_BADANGLES);
CVAR (Flag, compat_floormove,			compatflags2, COMPATF2_FLOORMOVE);
// [BB] Out of order ZDoom backport.
CVAR (Flag, compat_pushwindow,			compatflags2, COMPATF2_PUSHWINDOW);
CVAR (Flag, compat_soundcutoff,			compatflags2, COMPATF2_SOUNDCUTOFF);	// [rc4l] uzdoom@ef5707d73
CVAR (Flag, compat_avoidhazard,			compatflags2, COMPATF2_AVOIDHAZARDS);	// [Doruk-Aksoy] uzdoom@196a4c0b3
CVAR (Flag, compat_stayonlift,			compatflags2, COMPATF2_STAYONLIFT);	// [Doruk-Aksoy] uzdoom@196a4c0b3
CVAR (Flag, compat_vileghosts,			compatflags,  COMPATF_CORPSEGIBS);	// [rc4l] uzdoom@c83344f5c: UZDoom's name for compat_corpsegibs
CVAR (Flag, compat_emulatemikoportals,	compatflags2, COMPATF2_EMULATEMIKOPORTALS);	// [rc4l] uzdoom@70ec7b64a
CVAR (Flag, compat_transfersecret,		compatflags2, COMPATF2_TRANSFERSECRET);	// [rc4l] uzdoom@c2200d678
CVAR (Flag, compat_reservedlineflag,	compatflags2, COMPATF2_RESERVEDLINEFLAG);	// [Doruk-Aksoy] uzdoom@c48de5d8d
CVAR (Flag, compat_nosoulceilbounce,	compatflags2, COMPATF2_NOSOULCEILBOUNCE);	// [Doruk-Aksoy] uzdoom@51d3520eb3
CVAR (Flag, compat_hitscanswitches,	compatflags2, COMPATF2_HITSCANSWITCHES);	// [Doruk-Aksoy] uzdoom@6a91a4320b
CVAR (Flag, compat_monsterprojlines,	compatflags2, COMPATF2_MONSTERPROJLINES);	// [Doruk-Aksoy] uzdoom@39f01620e9
CVAR (Flag, compat_infinitemelee,		compatflags2, COMPATF2_INFINITEMELEE);	// [Doruk-Aksoy] uzdoom@9bd0ab2d8a
CVAR (Flag, compat_boomuseblocking,	compatflags2, COMPATF2_BOOMUSEBLOCKING);	// [Doruk-Aksoy] uzdoom@4776da4b70
CVAR (Flag, compat_boomscrollstrict,	compatflags2, COMPATF2_BOOMSCROLLSTRICT);	// [Doruk-Aksoy] uzdoom@7c9ffd69e5
CVAR (Flag, compat_nocountlost,		compatflags2, COMPATF2_NOCOUNTLOST);	// [Doruk-Aksoy] uzdoom@4b3f20bdab
CVAR (Flag, compat_fua_voodoocarry,	compatflags2, COMPATF2_FUA_VOODOOCARRY);	// [Doruk-Aksoy] MBF21's voodoo doll carry (features/compat-rules)
// [BB] Skulltag compat flags.
CVAR (Flag, compat_limited_airmovement, zacompatflags, ZACOMPATF_LIMITED_AIRMOVEMENT);
CVAR (Flag, compat_plasmabump,	zacompatflags, ZACOMPATF_PLASMA_BUMP_BUG);
CVAR (Flag, compat_instantrespawn,	zacompatflags, ZACOMPATF_INSTANTRESPAWN);
CVAR (Flag, compat_disabletaunts,	zacompatflags, ZACOMPATF_DISABLETAUNTS);
CVAR (Flag, compat_originalsoundcurve,	zacompatflags, ZACOMPATF_ORIGINALSOUNDCURVE);
CVAR (Flag, compat_oldintermission,	zacompatflags, ZACOMPATF_OLDINTERMISSION);
CVAR (Flag, compat_disablestealthmonsters,	zacompatflags, ZACOMPATF_DISABLESTEALTHMONSTERS);
CVAR (Flag, compat_oldradiusdmg,	zacompatflags, ZACOMPATF_OLDRADIUSDMG);
CVAR (Flag, compat_nocrosshair,		zacompatflags, ZACOMPATF_NO_CROSSHAIR);
CVAR (Flag, compat_oldweaponswitch,		zacompatflags, ZACOMPATF_OLD_WEAPON_SWITCH);
CVAR (Flag, compat_netscriptsareclientside,		zacompatflags, ZACOMPATF_NETSCRIPTS_ARE_CLIENTSIDE);
CVAR (Flag, compat_clientssendfullbuttoninfo,		zacompatflags, ZACOMPATF_CLIENTS_SEND_FULL_BUTTON_INFO);
CVAR (Flag, compat_noland,		zacompatflags, ZACOMPATF_NO_LAND);
CVAR (Flag, compat_oldrandom,		zacompatflags, ZACOMPATF_OLD_RANDOM_GENERATOR);
CVAR (Flag, compat_nogravity_spheres,		zacompatflags, ZACOMPATF_NOGRAVITY_SPHERES);
CVAR (Flag, compat_dont_stop_player_scripts_on_disconnect,		zacompatflags, ZACOMPATF_DONT_STOP_PLAYER_SCRIPTS_ON_DISCONNECT);
CVAR (Flag, compat_explosionthrust,		zacompatflags, ZACOMPATF_OLD_EXPLOSION_THRUST);
CVAR (Flag, compat_bridgedrops,		zacompatflags, ZACOMPATF_OLD_BRIDGE_DROPS);
CVAR (Flag, compat_oldzdoomzmovement, zacompatflags, ZACOMPATF_OLD_ZDOOM_ZMOVEMENT);
CVAR (Flag, compat_fullweaponlower,		zacompatflags, ZACOMPATF_FULL_WEAPON_LOWER);
CVAR (Flag, compat_autoaim,		zacompatflags, ZACOMPATF_AUTOAIM);
CVAR (Flag, compat_silentwestspawns,	zacompatflags, ZACOMPATF_SILENT_WEST_SPAWNS);
CVAR (Flag, compat_skulltagjumping,	zacompatflags, ZACOMPATF_SKULLTAG_JUMPING);
CVAR (Flag, compat_resetglobalvarsonmapreset, zacompatflags, ZACOMPATF_RESET_GLOBALVARS_ON_MAPRESET);
CVAR (Flag, compat_noobituaries, zacompatflags, ZACOMPATF_NO_OBITUARIES);
CVAR (Flag, compat_fua_oldnodelay, zacompatflags, ZACOMPATF_FUA_OLD_NODELAY);	// [Doruk-Aksoy] features/compat-oldnodelay

//==========================================================================
//
// D_Display
//
// Draw current display, possibly wiping it from the previous
//
//==========================================================================

// [rc4l] A running wipe: when its last tic was drawn, the 2D state it started with, and whether one is running.
static unsigned int s_wipeStart;
static bool s_wipeHw2d;
// [rc4l] Frames begun since the last wipe ended (features/mainloop's ComputeFramesSinceWipe).
static int s_framesSinceWipe = 2;
static bool s_wiping;

// [rc4l] The level's HUD: the status bar and what draws over and beside it, the scoreboard, the speedometer and the medals, all read from the live game.
static void D_DrawLevelHUD ()
{
	if (hud_althud && viewheight == SCREENHEIGHT && screenblocks > 10)
	{
		StatusBar->DrawBottomStuff (HUD_AltHud);
		if (DrawFSHUD || automapactive) DrawHUD();
		StatusBar->Draw (HUD_AltHud);
		StatusBar->DrawTopStuff (HUD_AltHud);
	}
	else 
	if (viewheight == SCREENHEIGHT && viewactive && screenblocks > 10)
	{
		EHudState state = DrawFSHUD ? HUD_Fullscreen : HUD_None;
		StatusBar->DrawBottomStuff (state);
		StatusBar->Draw (state);
		StatusBar->DrawTopStuff (state);
	}
	else
	{
		StatusBar->DrawBottomStuff (HUD_StatusBar);
		StatusBar->Draw (HUD_StatusBar);
		StatusBar->DrawTopStuff (HUD_StatusBar);
	}

	if ( viewactive )
	{
		// [BC] Handle rendering for the possession module.
		POSSESSION_Render( );

		// [BC] Render the scoreboard [BB] respecting free spectate mode.
		// [MobiusU9B] Hoisted so the speedometer reads the same player the HUD shows.
		const ULONG ulDisplayPlayer = CLIENTDEMO_IsInFreeSpectateMode( ) == false ? HUD_GetViewPlayer( ) : consoleplayer;
		HUD_Render( ulDisplayPlayer );

		// [MobiusU9B] The speedometer, see features/speedometer/README.md.
		zx::speedometer::Draw( ulDisplayPlayer );

		// Render any medals the player might have been awarded.
		MEDAL_Render( );
	}
}

// [rc4l] features/handoff: what a frame needs of the game, done between tics: the render copy of the tics just run, its check, and the console player's camera, which a player naming none sees through its body.
static bool s_displayPrepared = false;
static bool s_inputTaken = false;   // [rc4l] the handoff took the frame's input, which D_Display would otherwise take mid-frame

// [rc4l] features/handoff: the main loop's work that may load wads, maps or a server or answer an RPC about the game, so only with no tic in flight: at the top of a frame, or in the handoff that takes one back.
void D_RunHandoffWork ()
{
	zx::updater::Tick(); // [rc4l] fires the deferred update check + drains its verdict log (main thread)
	zx::waddownload::Tick(); // [rc4l] drains the WAD downloader's log + fires its completion (main thread)
	zx::wadserve::Tick(); // [rc4l] server side: binds/rebinds the WAD listener, snapshots its config, drains its log
	zx::JoinTick(); // [rc4l] puts a failed join back in the server browser instead of a bare console
	zx::GlobalHeader_Tick(); // [rc4l] opens the main menu after a pressed Disconnect
	zx::HostTick(); // [rc4l] client side: drains our own server's output and watches it come up or fall over
	MCP_Bridge_Poll();
}

// [rc4l] features/handoff: a frame drawn beside a tic, or after the handoff prepared it and took the input: it reads only the copy and the recorded HUD.
// [rc4l] A frame's input, the window's messages and the debug orbit, the same on both schedules, since the game thread's frames had no orbit and measured a still view.
static void D_FrameInput ()
{
	{
		const zx::framephase::Scope inputPhase( zx::framephase::kPhaseInput );
		I_StartTic ();
	}
	zx::frame::DebugOrbit();   // [rc4l] fua_debug_orbit
}

void D_DisplayBesideTic ()
{
	s_displayPrepared = true;
	s_inputTaken = true;
	zx::frame::DebugFrameStall ();   // [Doruk-Aksoy] fua_debug_framestall_us, burned beside the tic as a slow frame's drawing is
	zx::gameloop::FrameBegins ();
	{
		const zx::framephase::Scope displayPhase( zx::framephase::kPhaseDisplay );
		D_FrameInput ();
		MCP_RPC_MarkRender(); // [rc4l] coarse sim|render split for the MCP perf profiler (no-op when off)
		D_Display ();
	}
	zx::gameloop::FrameEnds ();
}

void D_PrepareDisplay (bool input)
{
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		return;
	if (input)
	{
		const zx::framephase::Scope inputPhase( zx::framephase::kPhaseInput );   // [rc4l] it reads the window's messages, the mouse among them
		NetUpdate ();			// send out any new accumulation
	}
	s_inputTaken = input;
	zx::gamecopy::FillMap ();
	zx::gamecopy::CheckBeforeViews ();
	if (players[consoleplayer].camera == NULL)
	{
		players[consoleplayer].camera = players[consoleplayer].mo;
	}
	// [rc4l] The status bar's blend of the view, which reads the player, before D_Display draws it.
	if ((gamestate == GS_LEVEL || gamestate == GS_TITLELEVEL) && gametic != 0 && (automapactive || viewactive) && StatusBar != NULL)
	{
		float blend[4] = { 0, 0, 0, 0 };
		StatusBar->BlendView (blend);
	}
	// [rc4l] A resized screen's view first, so the HUD recorded next, the crosshair among it, is never the new screen around the old view.
	if (setsizeneeded && StatusBar != NULL && !zx::handoff::TicInFlight ())
	{
		R_ExecuteSetViewSize ();
	}
	// [Doruk-Aksoy] A lagging client's notice, made here and not in D_Display, where it would join the collector's list beside a tic in flight.
	const char *lagMessage = zx::gameloop::ComputeClientLagMessage( NETWORK_InClientMode( ), CLIENT_GetServerLagging( ), CLIENT_GetClientLagging( ));
	if (lagMessage != nullptr && StatusBar != NULL && !zx::handoff::TicInFlight ())
	{
		DHUDMessageFadeOut *pMsg = new DHUDMessageFadeOut( SmallFont, lagMessage, 1.5f, 0.9f, 0, 0, CR_GREEN, 0.15f, 0.35f );
		StatusBar->AttachMessage( pMsg, MAKE_ID( 'C', 'L', 'A', 'G' ));
	}
	// [rc4l] The level's HUD, recorded for a frame without GL to replay; D_Display draws it there only after a tic.
	const zx::gameloop::HudKey hudKey = { gametic, SCREENWIDTH, SCREENHEIGHT, viewheight, (int)screenblocks, automapactive, viewactive, (bool)hud_althud, DrawFSHUD };
	zx::gameloop::RecordHUD ((gamestate == GS_LEVEL || gamestate == GS_TITLELEVEL) && gametic != 0 && StatusBar != NULL, hudKey, D_DrawLevelHUD);
	s_displayPrepared = true;
}

void D_Display ()
{
	bool wipe;
	bool hw2d;

	// [BC] No need for servers to do this.
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		return;

	// [rc4l] A loop without a handoff of its own prepares the frame here.
	if (!s_displayPrepared)
	{
		D_PrepareDisplay (false);
	}
	s_displayPrepared = false;
	const bool inputTaken = s_inputTaken;
	s_inputTaken = false;

	if (nodrawers || screen == NULL)
		return; 				// for comparative timing / profiling

	// [Doruk-Aksoy] features/gamecopy: this frame's pose of the records, after any fill and before the views, inline or beside a tic.
	zx::gamecopy::PoseFrame ();
	// [Doruk-Aksoy] And the local player's own move, with what they carry, as the tic in flight made it.
	zx::owneye::PrepareFrame ();

	// [rc4l] features/hwrender: last frame's 2D is dead -- the HUD moves, text scrolls, menus open.
	// Dropped here rather than after the render so that everything drawn this frame, including the
	// console and menus which are drawn late, is captured. See features/draw2d/record.h.
	zx::draw2d::Clear2D();
	zx::hwrender::FrameTimingBegin();   // [rc4l] vid_fps, split where the backend starts drawing

	cycle_t cycles;
	
	cycles.Reset();
	cycles.Clock();

	if (viewactive)
	{
		// [rc4l] features/gamecopy: the FOV of whose eyes the console player sees through, as the copy took it.
		const zx::gamecopy::ActorRecord *const eye = zx::gamecopy::CameraOf (consoleplayer);
		const zx::gamecopy::PlayerRecord *const eyePlayer = eye != NULL ? zx::gamecopy::Player (eye->playerIndex) : NULL;
		// [Doruk-Aksoy] uzdoom@42db31b816: a camera that is no player shows its class's CameraFOV.
		R_SetFOV (eyePlayer != NULL ? eyePlayer->FOV : eye != NULL ? zx::decorateuzdoom::CameraFOV (eye->type) : 90.f);
	}

	// [RH] change the screen mode if needed
	// [rc4l] features/handoff: not beside a tic, since the status bar the mode change resizes is the tic's.
	if (setmodeneeded && !zx::handoff::TicInFlight ())
	{
		// Change screen mode.
		if (Video->SetResolution (NewWidth, NewHeight, NewBits))
		{
			// Recalculate various view parameters.
			setsizeneeded = true;
			// Let the status bar know the screen size changed
			if (StatusBar != NULL)
			{
				StatusBar->ScreenSizeChanged ();
			}
			// Refresh the console.
			C_NewModeAdjust ();
			// Reload crosshair if transitioned to a different size
			ST_LoadCrosshair (true);
			AM_NewResolution ();
			// Reset the mouse cursor in case the bit depth changed
			vid_cursor.Callback();
		}
	}

	RenderTarget = screen;

	// change the view size if needed
	if (setsizeneeded && StatusBar != NULL && !zx::handoff::TicInFlight ())
	{
		R_ExecuteSetViewSize ();
	}
	if (!zx::handoff::TicInFlight ()) setmodeneeded = false;

	if (screen->Lock (false))
	{
		ST_SetNeedRefresh();
		V_SetBorderNeedRefresh();
	}

	// [RH] Allow temporarily disabling wipes
	// [BB] Wipes cause more harm than good on the client. Disable them for now.
	// [Leo] Disable them while playing demos too.
	if ( NoWipe || NETWORK_InClientMode() ) 
	{
		V_SetBorderNeedRefresh();
		NoWipe--;
		wipe = false;
		wipegamestate = gamestate;
	}
	else if (gamestate != wipegamestate && gamestate != GS_FULLCONSOLE && gamestate != GS_TITLELEVEL)
	{ // save the current screen if about to wipe
		V_SetBorderNeedRefresh();
		switch (wipegamestate)
		{
		default:
			wipe = screen->WipeStartScreen (wipetype);
			break;

		case GS_FORCEWIPEFADE:
			wipe = screen->WipeStartScreen (wipe_Fade);
			break;

		case GS_FORCEWIPEBURN:
			wipe = screen->WipeStartScreen (wipe_Burn);
			break;

		case GS_FORCEWIPEMELT:
			wipe = screen->WipeStartScreen (wipe_Melt);
			break;
		}
		if (wipe) zx::wipe::NoteWipeStarted ();   // [rc4l] features/wipe's trace counts every wipe begun, presented or not
		wipegamestate = gamestate;
	}
	else
	{
		wipe = false;
	}

	hw2d = false;

	{
		// [rc4l] Pinned with the backend's warps when a capture sets fua_debug_frameclock.
		unsigned int nowtime = zx::frame::FrameClock(I_FPSTime());
		TexMan.UpdateAnimations(nowtime);
		R_UpdateSky(nowtime);
		switch (gamestate)
		{
		case GS_FULLCONSOLE:
// [BB] Added label
drawfullconsole:
			screen->SetBlendingRect(0,0,0,0);
			hw2d = screen->Begin2D(false);
			if (!zx::JoinScreen_Draw ()) // [Doruk-Aksoy] features/join-screen: the loading screen stands in for the console while joining
				C_DrawConsole (false);
			M_Drawer ();
			// [rc4l] This case returns before the shared call below ever runs, so the band needs its
			// own -- a download outlives dropping to the full console.
			zx::DrawJoinReadyNotice ( menuactive != MENU_Off );
			screen->Update ();
			return;

		case GS_LEVEL:
		case GS_TITLELEVEL:
			if (!gametic)
				break;

			// [Leo] Don't do that while requesting/receiving a snapshot to prevent potential HOMs.
			if ( NETWORK_InClientMode() && ( CLIENT_GetConnectionState( ) != CTS_ACTIVE ) )
			{
				// [BB] Keep drawing the console.
				goto drawfullconsole;
			}

			// [BB/EP] if (automapactive || viewactive) is necessary here. Otherwise it could try to render a NULL actor.
			// This happens for example if you start a new game, while being on a server.
			if (automapactive || viewactive)
			{
				screen->SetBlendingRect(viewwindowx, viewwindowy,
					viewwindowx + viewwidth, viewwindowy + viewheight);
				// [BB] Zandronum handles prediction differently.
				//P_PredictPlayer(&players[consoleplayer]);
				// [BB] This check shouldn't be necessary, but should completely prevent
				// the "tried to render NULL actor" errors.
				// [rc4l] features/gamecopy: the console player's body and camera as the copy holds them.
				const zx::gamecopy::PlayerRecord *const me = zx::gamecopy::Player (consoleplayer);
				if ( me != NULL && me->mo >= 0 && zx::gamecopy::CameraOf (consoleplayer) != NULL )
					Renderer->RenderView(&players[consoleplayer]);
				// [BB] Zandronum handles prediction differently.
				//P_UnPredictPlayer();
			}

			if ((hw2d = screen->Begin2D(viewactive)))
			{
				// Redraw everything every frame when using 2D accel
				ST_SetNeedRefresh();
				V_SetBorderNeedRefresh();
			}
			Renderer->DrawRemainingPlayerSprites();
			screen->DrawBlendingRect();
			if (automapactive)
			{
				int saved_ST_Y = ST_Y;
				if (hud_althud && viewheight == SCREENHEIGHT)
				{
					ST_Y = viewheight;
				}
				AM_Drawer ();
				ST_Y = saved_ST_Y;
			}
			if (!automapactive || viewactive)
			{
				V_RefreshViewBorder ();
			}

			// [rc4l] features/handoff: a frame without GL replays the HUD the handoff drew, which reads the game only between tics.
			if (!zx::gameloop::ReplayHUD ())
			{
				D_DrawLevelHUD ();
			}

			// Render chat prompt.
			CHAT_Render( );
			break;

		case GS_INTERMISSION:
			screen->SetBlendingRect(0,0,0,0);
			hw2d = screen->Begin2D(false);
			WI_Drawer ();

			// Render chat prompt.
			CHAT_Render( );
			break;

		case GS_FINALE:
			screen->SetBlendingRect(0,0,0,0);
			hw2d = screen->Begin2D(false);
			F_Drawer ();
			break;

		case GS_DEMOSCREEN:
			screen->SetBlendingRect(0,0,0,0);
			hw2d = screen->Begin2D(false);
			D_PageDrawer ();
			break;

		default:
			break;
		}

		// [rc4l] The download/ready band, when no menu is up. AFTER the switch rather than inside the
		// GS_LEVEL case, because a transfer does not stop for the intermission, the finale or the demo
		// screen -- and each of those sets up its own 2D pass in that switch, which this has to be
		// inside of to reach the screen at all. The call after M_Drawer handles the menu case.
		// See features/server-browser/zx_joinserver.h.
		zx::DrawJoinReadyNotice ( false );
	}
	// draw pause pic
	// [Doruk-Aksoy] Not for a pause the bridge holds to take a picture, which the sign would land in.
	if (zx::mcp::ComputeDrawPauseSign(paused != 0, menuactive != MENU_Off, MCP_HoldsPause()))
	{
		FTexture *tex;
		int x;

		tex = TexMan(gameinfo.PauseSign);
		x = (SCREENWIDTH - tex->GetScaledWidth() * CleanXfac)/2 +
			tex->GetScaledLeftOffset() * CleanXfac;
		screen->DrawTexture (tex, x, 4, DTA_CleanNoMove, true, TAG_DONE);
	}

	// [RH] Draw icon, if any
	if (D_DrawIcon)
	{
		FTextureID picnum = TexMan.CheckForTexture (D_DrawIcon, FTexture::TEX_MiscPatch);

		D_DrawIcon = NULL;
		if (picnum.isValid())
		{
			FTexture *tex = TexMan[picnum];
			screen->DrawTexture (tex, 160 - tex->GetScaledWidth()/2, 100 - tex->GetScaledHeight()/2,
				DTA_320x200, true, TAG_DONE);
		}
		NoWipe = 10;
	}

	if (snd_drawoutput)
	{
		GSnd->DrawWaveDebug(snd_drawoutput);
	}

	if (!wipe || NoWipe < 0)
	{
		if (!inputTaken)
		{
			const zx::framephase::Scope inputPhase( zx::framephase::kPhaseInput );   // [rc4l] it reads the window's messages, the mouse among them
			NetUpdate ();			// send out any new accumulation
		}
		// normal update
		zx::JoinScreen_Draw ();	// [Doruk-Aksoy] features/join-screen: the frame a browser join is pressed in, which stays up through the reload
		C_DrawConsole (hw2d);	// draw console
		M_Drawer ();			// menu is drawn even on top of everything

		// [rc4l] The same band, for when a menu IS up: after M_Drawer so it sits on top of it, since a
		// download runs while the player wanders through menus and the one readout they have must not
		// be the thing the options screen covers up. Captures no input at all.
		// See features/server-browser/zx_joinserver.h.
		zx::DrawJoinReadyNotice ( true );
		FStat::PrintStat ();
		{
			const zx::framephase::Scope flipPhase( zx::framephase::kPhaseFlip );
			screen->Update ();		// page flip or blit buffer
		}
	}
	else
	{
		// [rc4l] features/handoff: a wipe holds the tics back until it ends, so it runs as the handoff does.
		zx::gameloop::FrameEnds ();
		// wipe update
		GSnd->SetSfxPaused(true, 1);
		I_FreezeTime(true);
		screen->WipeEndScreen ();

		s_wipeStart = I_MSTime();
		s_wipeHw2d = hw2d;
		s_wiping = true;
		NetUpdate();		// send out any new accumulation

		// [rc4l] Run to its end here, unless the loop is stepped a frame at a time, which advances it through D_WipeStep instead.
		if (!zx::mainloop::Stepped())
		{
			do
				I_WaitVBL(2);
			while (!D_WipeStep ());
		}
	}

	cycles.Unclock();
	FrameCycles = cycles;
}

//==========================================================================
//
// D_WipeStep
//
// [rc4l] One tic of a running wipe once one is due, with the console and menu drawn over it; true once it has ended.
//==========================================================================

bool D_WipeStep ()
{
	const unsigned int nowtime = I_MSTime();
	// Using 35 here feels too slow.
	if (zx::mainloop::ComputeWipeTicsDue(s_wipeStart, nowtime) < 1)
		return false;
	s_wipeStart = nowtime;
	// [rc4l] Each step is a frame of its own, so its 2D starts afresh as D_Display's does; the console and menu piled up under one generation and were drawn past the backend's vertices.
	zx::draw2d::Clear2D();
	const bool done = screen->WipeDo (1);
	C_DrawConsole (s_wipeHw2d);	// console and
	M_Drawer ();			// menu are drawn even on top of wipes
	screen->Update ();		// page flip or blit buffer
	NetUpdate ();			// [RH] not sure this is needed anymore
	if (done)
	{
		screen->WipeCleanup();
		I_FreezeTime(false);
		GSnd->SetSfxPaused(false, 1);
		s_wiping = false;
		s_framesSinceWipe = 0;
	}
	return done;
}

bool D_WipeRunning ()
{
	return s_wiping;
}

// [rc4l] A soak mark waits out a running wipe and the frame after it, since its copies of both screens would read as memory kept.
static const bool s_soakReadyInstalled = (zx::telemetry::SetSoakReady ([] { return zx::mainloop::ComputeAtRestAfterWipe (D_WipeRunning (), s_framesSinceWipe); }), true);

//==========================================================================
//
// D_ErrorCleanup ()
//
// Cleanup after a recoverable error or a restart
//==========================================================================

void D_ErrorCleanup ()
{
	// [BC] Handle server error cleanup seperately.
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
	{
		SERVER_ErrorCleanup( );
		return;
	}

	savegamerestore = false;
	screen->Unlock ();

	// [BC] Remove all the bots from this game.
	BOTS_RemoveAllBots( false );

	D_QuitNetGame ();

	// [BB] Tell the server we're leaving the game.
	if ( NETWORK_GetState( ) == NETSTATE_CLIENT )
		CLIENT_QuitNetworkGame( NULL );

	if (demorecording || demoplayback)
		G_CheckDemoStatus ();
	// [BC] Support for client-side demos.
	if ( CLIENTDEMO_IsRecording( ))
		CLIENTDEMO_FinishRecording( );
	if ( CLIENTDEMO_IsPlaying( ))
		CLIENTDEMO_FinishPlaying( );
	Net_ClearBuffers ();
	G_NewInit ();
	singletics = false;
	playeringame[0] = 1;
	players[0].playerstate = PST_LIVE;
	gameaction = ga_fullconsole;
	if (gamestate == GS_DEMOSCREEN)
	{
		menuactive = MENU_Off;
	}
	insave = false;
	Renderer->ErrorCleanup();

	// [BB] We are not in a level anymore.
	level.info = NULL;
	// [BB] Also reset the local flood timers of the client.
	CLIENT_ResetFloodTimers();
}

//==========================================================================
//
// D_DoomLoop
//
// Manages timing and IO, calls all ?_Responder, ?_Ticker, and ?_Drawer,
// calls I_GetTime, I_StartFrame, and I_StartTic
//
//==========================================================================

// [rc4l] The last tic I_StartFrame ran for, reset each time the loop is entered.
static int s_lastTic;

// [rc4l] Frame-synchronous IO once for each new tic on either schedule, since the game thread's frames skipped it and left SDL's key table unbuilt and the pads unread in a level.
static void D_StartFrameIO ()
{
	if (gametic > s_lastTic)
	{
		s_lastTic = gametic;
		I_StartFrame ();
	}
}

void D_DoomLoop ()
{
	s_lastTic = 0;

	// Clamp the timer to TICRATE until the playloop has been entered.
	r_NoInterpolate = true;
	Page = Advisory = NULL;

	vid_cursor.Callback();

	// [rc4l] Print the crash-reporting status now (last startup line before the loop) so it's visible
	// at the bottom of the log alongside the sound/VoIP init lines, not scrolled off mid-startup.
	ZX_CrashReportLogStatus ();

	// [rc4l] A browser's driver takes the frames from here, and D_DoomMain unwinds back to it.
	if (zx::mainloop::Stepped ())
		zx::mainloop::StartStepped (D_RunFrame);

	for (;;)
		D_RunFrame ();
}

//==========================================================================
//
// D_RunFrame
//
// [rc4l] One pass of the main loop, which D_DoomLoop repeats and a browser calls once an animation frame.
//==========================================================================

void D_RunFrame ()
{
	{
		try
		{
			// [rc4l] The only place a restart is thrown from. Anything that wants one sets the flag
			// and returns normally; see D_RequestRestart.
			if (s_restartRequested)
			{
				zx::gameloop::FinishInFlight ();   // [rc4l] features/handoff: never unwind beside a running tic
				s_restartRequested = false;
				throw CRestartException();
			}

			// [rc4l] features/handoff: a quit takes the game back from a tic in flight first.
			if (zx::mainloop::QuitPending ()) zx::gameloop::FinishInFlight ();
			zx::mainloop::FinishPendingQuit ();

			// [Doruk-Aksoy] uzdoom@f2d7bbea99: LANGUAGE gender macros read the local player's gender, which the gender cvar holds.
			GStrings.SetDefaultGender (D_GenderToInt (gender));

			// [rc4l] A wipe a stepped loop is running takes the whole frame, as D_Display's own loop does on the desktop.
			if (D_WipeRunning ())
			{
				D_WipeStep ();
				return;
			}

			s_framesSinceWipe = zx::mainloop::ComputeFramesSinceWipe (s_framesSinceWipe);
			zx::framephase::FrameBoundary();   // [rc4l] the last iteration's phases become the last frame's
			zx::latency::FrameShown();   // [rc4l] features/latency: the frame just ended showed what was armed
			MCP_RPC_FrameEnd();   // [rc4l] perf.capture's frame, which the bridge's poll below skips while a tic is in flight
			zx::timescale::Apply();   // [MGOOOOOO] features/time-scale: i_timescale's clock for the frame's tics, real time in a netgame
			// [rc4l] features/handoff: what may load wads, maps or a server, or answer an RPC about the game, waits for the handoff.
			if (!zx::handoff::TicInFlight ())
			{
				D_RunHandoffWork ();
			}
			switch ( NETWORK_GetState( ))
			{
			case NETSTATE_CLIENT:

				// [BB] Recieve packets whenever possible (not only once each tic) to allow
				// for an accurate ping measurement.
				// [BB] Possibly it's bad when we parse packets before we spawned in the map
				// or the first tic was completed, so wait until then.
				{
					const bool inGame = ( CLIENT_GetConnectionState( ) == CTS_ACTIVE ) && level.maptime != 0;
					// [Doruk-Aksoy] Beside a tic in flight on the game thread they are only set aside, for its take-back to parse.
					zx::gameloop::ClientPacketsAtFrameTop( inGame );

					// frame syncronous IO operations
					D_StartFrameIO ();

					// [Doruk-Aksoy] fua_client_gamethread: the tics on the game thread and this frame drawn beside them, as single player's.
					if ( zx::gameloop::ClientThreadedFrame( inGame ) && zx::gameloop::GameThreadFrame( ))
						break;
				}

				// Run at least 1 tick.
				{
					const zx::framephase::Scope simPhase( zx::framephase::kPhaseSim );
					TryRunTics( );
					zx::frame::DebugFrameStall( );   // [rc4l] fua_debug_framestall_us
				}

				// Move positional sounds.
				// NOTE: .camera can be NULL if player has loaded the level but
				// but the player hasn't spawned yet.
				if ( players[consoleplayer].camera )
					S_UpdateSounds( players[consoleplayer].camera );

				// Update display, next frame, with current state.
				// [AK] Don't call I_StartTic() if we're currently using the old
				// Skulltag mouse behaviour.
				if ( cl_useskulltagmouse == false )
				{
					const zx::framephase::Scope inputPhase( zx::framephase::kPhaseInput );
					I_StartTic( );
				}
				zx::frame::DebugOrbit();   // [rc4l] fua_debug_orbit

				MCP_RPC_MarkRender(); // [rc4l] coarse sim|render split for the MCP perf profiler (no-op when off)
				{
					const zx::framephase::Scope displayPhase( zx::framephase::kPhaseDisplay );
					D_Display( );
				}
				break;
			case NETSTATE_SERVER:

				// [rc4l] By the time we are ticking, the socket is bound and the map is up -- which
				// is what "ready" has to mean. Anything earlier and the game connects to a server
				// that is not listening yet, and the player is shown a network timeout for what was
				// really just impatience.
				SERVER_FUA_AnnounceReadyOnce( );
				SERVER_FUA_HeedHostStop( );   // [MGOOOOOO] the game that started us may want us gone

				SERVER_Tick( );
				break;
			default:

				// frame syncronous IO operations
				D_StartFrameIO ();

				// [rc4l] The server registries asked once a few seconds in and the browser's clocks pumped every frame on either schedule, so the list is there when the menu opens.
				BROWSER_BackgroundTick( );

				// [rc4l] features/handoff: fua_gamethread's schedule, a tic's playsim on the game thread and this frame drawn beside it.
				if (zx::gameloop::GameThreadFrame ())
				{
					break;
				}

				
				// process one or more tics
				if (singletics)
				{
					I_StartTic ();
					D_ProcessEvents ();
					G_BuildTiccmd (&netcmds[consoleplayer][maketic%BACKUPTICS]);
					if (advancedemo)
						D_DoAdvanceDemo ();
					// Console Ticker
					C_Ticker ();
					// Menu Ticker
					M_Ticker ();
					// Game Ticker
					G_Ticker ();
					gametic++;
					maketic++;
					GC::CheckGC ();
					Net_NewMakeTic ();
				}
				else
				{
					const zx::framephase::Scope simPhase( zx::framephase::kPhaseSim );
					TryRunTics (); // will run at least one tic
					zx::frame::DebugFrameStall( );   // [rc4l] fua_debug_framestall_us
				}

				// Update display, next frame, with current state.
				D_FrameInput ();
				MCP_RPC_MarkRender(); // [rc4l] coarse sim|render split for the MCP perf profiler (no-op when off)
				// [rc4l] features/handoff: the frame's touches of the game in the handoff, then the frame, which may touch none.
				D_PrepareDisplay (true);
				zx::gameloop::FrameBegins ();
				{
					const zx::framephase::Scope displayPhase( zx::framephase::kPhaseDisplay );
					D_Display ();
				}
				zx::gameloop::FrameEnds ();
				break;
			}
		}
		catch (CRecoverableError &error)
		{
			D_RecoverFromError (error);
		}
	}
}

//==========================================================================
//
// D_RecoverFromError
//
// [rc4l] The loop's answer to a recoverable error, shared with commands the page runs between frames.
//==========================================================================

void D_RecoverFromError (CRecoverableError &error)
{
	if (error.GetMessage ())
	{
		// [BC] Give this message a little more presence in server mode.
		if ( NETWORK_GetState( ) == NETSTATE_SERVER )
			Printf( "*** ERROR: %s\n", error.GetMessage( ));
		else
			Printf (PRINT_BOLD, "\n%s\n", error.GetMessage());
	}
	D_ErrorCleanup ();
}

//==========================================================================
//
// D_PageTicker
//
//==========================================================================

void D_PageTicker (void)
{
	if (--pagetic < 0)
		D_AdvanceDemo ();
}

//==========================================================================
//
// D_PageDrawer
//
//==========================================================================

void D_PageDrawer (void)
{
	if (Page != NULL)
	{
		screen->DrawTexture (Page, 0, 0,
			DTA_Fullscreen, true,
			DTA_Masked, false,
			DTA_BilinearFilter, true,
			TAG_DONE);
		screen->FillBorder (NULL);
	}
	else
	{
		screen->Clear (0, 0, SCREENWIDTH, SCREENHEIGHT, 0, 0);
		if (!PageBlank)
		{
			screen->DrawText (SmallFont, CR_WHITE, 0, 0, "Page graphic goes here", TAG_DONE);
		}
	}
	if (Advisory != NULL)
	{
		screen->DrawTexture (Advisory, 4, 160, DTA_320x200, true, TAG_DONE);
	}
}

//==========================================================================
//
// D_AdvanceDemo
//
// Called after each demo or intro demosequence finishes
//
//==========================================================================

void D_AdvanceDemo (void)
{
	advancedemo = true;
}

//==========================================================================
//
// D_DoStrifeAdvanceDemo
//
//==========================================================================

void D_DoStrifeAdvanceDemo ()
{
	static const char *const fullVoices[6] =
	{
		"svox/pro1", "svox/pro2", "svox/pro3", "svox/pro4", "svox/pro5", "svox/pro6"
	};
	static const char *const teaserVoices[6] =
	{
		"svox/voc91", "svox/voc92", "svox/voc93", "svox/voc94", "svox/voc95", "svox/voc96"
	};
	const char *const *voices = gameinfo.flags & GI_SHAREWARE ? teaserVoices : fullVoices;
	const char *pagename = NULL;

	gamestate = GS_DEMOSCREEN;
	PageBlank = false;

	switch (demosequence)
	{
	default:
	case 0:
		pagetic = 6 * TICRATE;
		pagename = "TITLEPIC";
		if (Wads.CheckNumForName ("d_logo", ns_music) < 0)
		{ // strife0.wad does not have d_logo
			S_StartMusic ("");
		}
		else
		{
			S_StartMusic ("d_logo");
		}
		C_HideConsole ();
		break;

	case 1:
		// [RH] Strife fades to black and then to the Rogue logo, but
		// I think it looks better if it doesn't fade.
		pagetic = 10 * TICRATE/35;
		pagename = "";	// PANEL0, but strife0.wad doesn't have it, so don't use it.
		PageBlank = true;
		S_Sound (CHAN_VOICE | CHAN_UI, "bishop/active", 1, ATTN_NORM);
		break;

	case 2:
		pagetic = 4 * TICRATE;
		pagename = "RGELOGO";
		break;

	case 3:
		pagetic = 7 * TICRATE;
		pagename = "PANEL1";
		S_Sound (CHAN_VOICE | CHAN_UI, voices[0], 1, ATTN_NORM);
		// The new Strife teaser has D_FMINTR.
		// The full retail Strife has D_INTRO.
		// And the old Strife teaser has both. (I do not know which one it actually uses, nor do I care.)
		S_StartMusic (gameinfo.flags & GI_TEASER2 ? "d_fmintr" : "d_intro");
		break;

	case 4:
		pagetic = 9 * TICRATE;
		pagename = "PANEL2";
		S_Sound (CHAN_VOICE | CHAN_UI, voices[1], 1, ATTN_NORM);
		break;

	case 5:
		pagetic = 12 * TICRATE;
		pagename = "PANEL3";
		S_Sound (CHAN_VOICE | CHAN_UI, voices[2], 1, ATTN_NORM);
		break;

	case 6:
		pagetic = 11 * TICRATE;
		pagename = "PANEL4";
		S_Sound (CHAN_VOICE | CHAN_UI, voices[3], 1, ATTN_NORM);
		break;

	case 7:
		pagetic = 10 * TICRATE;
		pagename = "PANEL5";
		S_Sound (CHAN_VOICE | CHAN_UI, voices[4], 1, ATTN_NORM);
		break;

	case 8:
		pagetic = 16 * TICRATE;
		pagename = "PANEL6";
		S_Sound (CHAN_VOICE | CHAN_UI, voices[5], 1, ATTN_NORM);
		break;

	case 9:
		pagetic = 6 * TICRATE;
		pagename = "vellogo";
		wipegamestate = GS_FORCEWIPEFADE;
		break;

	case 10:
		pagetic = 12 * TICRATE;
		pagename = "CREDIT";
		wipegamestate = GS_FORCEWIPEFADE;
		break;
	}
	if (demosequence++ > 10)
		demosequence = 0;
	if (demosequence == 9 && !(gameinfo.flags & GI_SHAREWARE))
		demosequence = 10;

	if (pagename)
	{
		if (Page != NULL)
		{
			Page->Unload ();
			Page = NULL;
		}
		if (pagename[0])
		{
			Page = TexMan[pagename];
		}
	}
}

//==========================================================================
//
// D_DoAdvanceDemo
//
//==========================================================================

void D_DoAdvanceDemo (void)
{
	static char demoname[8] = "DEMO1";
	static int democount = 0;
	static int pagecount;
	FString pagename;

	advancedemo = false;

	if (gameaction != ga_nothing)
	{
		return;
	}

	V_SetBlend (0,0,0,0);
	players[consoleplayer].playerstate = PST_LIVE;	// not reborn
	usergame = false;				// no save / end game here
	paused = 0;

	// [RH] If you want something more dynamic for your title, create a map
	// and name it TITLEMAP. That map will be loaded and used as the title.

	if (P_CheckMapData("TITLEMAP"))
	{
		G_InitNew ("TITLEMAP", true);
		return;
	}

	if (gameinfo.gametype == GAME_Strife)
	{
		D_DoStrifeAdvanceDemo ();
		return;
	}

	switch (demosequence)
	{
	case 3:
		if (gameinfo.advisoryTime)
		{
			Advisory = TexMan["ADVISOR"];
			demosequence = 1;
			pagetic = (int)(gameinfo.advisoryTime * TICRATE);
			break;
		}
		// fall through to case 1 if no advisory notice

	case 1:
		Advisory = NULL;
		if (!M_DemoNoPlay)
		{
			V_SetBorderNeedRefresh();
			democount++;
			mysnprintf (demoname + 4, countof(demoname) - 4, "%d", democount);
			if (Wads.CheckNumForName (demoname) < 0)
			{
				demosequence = 0;
				democount = 0;
				// falls through to case 0 below
			}
			else
			{
				G_DeferedPlayDemo (demoname);
				demosequence = 2;
				break;
			}
		}

	default:
	case 0:
		gamestate = GS_DEMOSCREEN;
		pagename = gameinfo.TitlePage;
		pagetic = (int)(gameinfo.titleTime * TICRATE);
		S_ChangeMusic (gameinfo.titleMusic, gameinfo.titleOrder, false);
		demosequence = 3;
		pagecount = 0;
		C_HideConsole ();
		break;

	case 2:
		pagetic = (int)(gameinfo.pageTime * TICRATE);
		gamestate = GS_DEMOSCREEN;
		if (gameinfo.creditPages.Size() > 0)
		{
			pagename = gameinfo.creditPages[pagecount];
			pagecount = (pagecount+1) % gameinfo.creditPages.Size();
		}
		demosequence = 1;
		break;
	}

	// [rc4l] uzdoom@484eb347c: pagename is an FString here, and FString has no operator bool --
	// this relied on an implicit conversion rather than testing whether it is empty.
	if (pagename.IsNotEmpty())
	{
		if (Page != NULL)
		{
			Page->Unload ();
		}
		Page = TexMan[pagename];
	}
}

//==========================================================================
//
// D_StartTitle
//
//==========================================================================

void D_StartTitle (void)
{
	gameaction = ga_nothing;
	demosequence = -1;
	D_AdvanceDemo ();
}

//==========================================================================
//
// Cmd_Endgame
//
// [RH] Quit the current game and go to fullscreen console
//
//==========================================================================

CCMD (endgame)
{
	// [Dusk] If we're a client, ending the game involves disconnecting.
	// Therefore this should do whatever disconnect does so I'll just call that.
	if ( NETWORK_GetState( ) == NETSTATE_CLIENT )
	{
		C_DoCommand( "disconnect" );
		return;
	}

	if ( NETWORK_GetState( ) == NETSTATE_SINGLE )
	{
		gameaction = ga_fullconsole;
		demosequence = -1;
		// [rc4l] uzdoom@eceb37aa6: close out a recording rather than leaving it dangling.
		G_CheckDemoStatus();
	}
}

//==========================================================================
//
// ParseCVarInfo
//
//==========================================================================

void ParseCVarInfo()
{
	int lump, lastlump = 0;
	bool addedcvars = false;

	while ((lump = Wads.FindLump("CVARINFO", &lastlump)) != -1)
	{
		FScanner sc(lump);
		sc.SetCMode(true);

		while (sc.GetToken())
		{
			FString cvarname;
			char *cvardefault = NULL;
			ECVarType cvartype = CVAR_Dummy;
			int cvarflags = CVAR_MOD;
			FBaseCVar *cvar;
			int attributes = 0;

			// [Doruk-Aksoy] Check for flag tokens, uzdoom's nosave, cheat and latch among them (uzdoom@7973ab9c6b, uzdoom@6225f60eb2, uzdoom@cdf0733c8b).
			while (sc.TokenType == TK_Identifier)
			{
				const int attribute = zx::ComputeCVarInfoAttribute(sc.String);
				if (attribute == 0)
					sc.ScriptError("Unknown cvar attribute '%s'", sc.String);
				attributes |= attribute;
				sc.MustGetAnyToken();
			}
			// Do some sanity checks.
			const zx::CVarInfoKind kind = zx::ComputeCVarInfoKind(attributes);
			if (!kind.valid)
				sc.ScriptError("One of 'server', 'user', 'local' or 'nosave' must be specified");
			cvarflags |= (kind.server ? CVAR_SERVERINFO : 0) | (kind.user ? CVAR_USERINFO : 0) | (kind.archive ? CVAR_ARCHIVE : 0)
				| (kind.cheat ? CVAR_CHEAT : 0) | (kind.latch ? CVAR_LATCH : 0);
			// The next token must be the cvar type.
			if (sc.TokenType == TK_Bool)
			{
				cvartype = CVAR_Bool;
			}
			else if (sc.TokenType == TK_Int)
			{
				cvartype = CVAR_Int;
			}
			else if (sc.TokenType == TK_Float)
			{
				cvartype = CVAR_Float;
			}
			else if (sc.TokenType == TK_Color)
			{
				cvartype = CVAR_Color;
			}
			else if (sc.TokenType == TK_String)
			{
				cvartype = CVAR_String;
			}
			else
			{
				sc.ScriptError("Bad cvar type '%s'", sc.String);
			}
			// The next token must be the cvar name.
			sc.MustGetToken(TK_Identifier);
			if (FindCVar(sc.String, NULL) != NULL)
			{
				FBaseCVar *existingcvar = FindCVar(sc.String, NULL);
				// [AK] Added a flag check so that existing "unknown" variables such as those originally
				// created by ConsoleCommand can be replaced without throwing an error.
				if (existingcvar->GetFlags() == (CVAR_ARCHIVE|CVAR_UNSETTABLE|CVAR_AUTO))
					delete existingcvar;
				// [BB] Extended error message.
				else
					sc.ScriptError("cvar '%s' already exists\n\nRemove '%s' and all other conflicting cvars from your ini and restart %s to continue.", sc.String, sc.String, GAMENAME);
			}
			cvarname = sc.String;
			// A default value is optional and signalled by a '=' token.
			if (sc.CheckToken('='))
			{
				switch (cvartype)
				{
				case CVAR_Bool:
					if (!sc.CheckToken(TK_True) && !sc.CheckToken(TK_False))
					{
						sc.ScriptError("Expected true or false");
					}
					cvardefault = sc.String;
					break;
				case CVAR_Int:
					sc.MustGetNumber();
					cvardefault = sc.String;
					break;
				case CVAR_Float:
					sc.MustGetFloat();
					cvardefault = sc.String;
					break;
				default:
					sc.MustGetString();
					cvardefault = sc.String;
					break;
				}
			}
			// Now create the cvar.
			cvar = C_CreateCVar(cvarname, cvartype, cvarflags);
			if (cvardefault != NULL)
			{
				UCVarValue val;
				val.String = cvardefault;
				cvar->SetGenericRepDefault(val, CVAR_String);
			}
			// To be like C and ACS, require a semicolon after everything.
			sc.MustGetToken(';');
			addedcvars = true;
		}
	}
	// Only load mod cvars from the config if we defined some, so we don't
	// clutter up the cvar space when not playing mods with custom cvars.
	if (addedcvars)
	{
		GameConfig->DoModSetup (gameinfo.ConfigName);
	}
}

//==========================================================================
//
//
// D_AddFile
//
//==========================================================================

bool D_AddFile (TArray<FString> &wadfiles, const char *file, bool check, int position)
{
	if (file == NULL)
	{
		return false;
	}

	if (check && !DirEntryExists (file))
	{
		const char *f = BaseFileSearch (file, ".wad");
		if (f == NULL)
		{
			Printf ("Can't find '%s'\n", file);
			return false;
		}
		file = f;
	}

	FString f = file;
	FixPathSeperator(f);
	if (position == -1) wadfiles.Push(f);
	else wadfiles.Insert(position, f);
	return true;

}

//==========================================================================
//
// D_AddWildFile
//
//==========================================================================

void D_AddWildFile (TArray<FString> &wadfiles, const char *value)
{
	const char *wadfile = BaseFileSearch (value, ".wad");

	if (wadfile != NULL)
	{
		D_AddFile (wadfiles, wadfile);
	}
	else
	{ // Try pattern matching
		findstate_t findstate;
		char path[PATH_MAX];
		char *sep;
		void *handle = I_FindFirst (value, &findstate);

		strcpy (path, value);
		sep = strrchr (path, '/');
		if (sep == NULL)
		{
			sep = strrchr (path, '\\');
#ifdef _WIN32
			if (sep == NULL && path[1] == ':')
			{
				sep = path + 1;
			}
#endif
		}

		if (handle != ((void *)-1))
		{
			do
			{
				if (!(I_FindAttr(&findstate) & FA_DIREC))
				{
					if (sep == NULL)
					{
						D_AddFile (wadfiles, I_FindName (&findstate));
					}
					else
					{
						strcpy (sep+1, I_FindName (&findstate));
						D_AddFile (wadfiles, path);
					}
				}
			} while (I_FindNext (handle, &findstate) == 0);
		}
		I_FindClose (handle);
	}
}

//==========================================================================
//
// D_AddConfigWads
//
// Adds all files in the specified config file section.
//
//==========================================================================

void D_AddConfigWads (TArray<FString> &wadfiles, const char *section)
{
	if (GameConfig->SetSection (section))
	{
		const char *key;
		const char *value;
		FConfigFile::Position pos;

		while (GameConfig->NextInSection (key, value))
		{
			if (stricmp (key, "Path") == 0)
			{
				// D_AddWildFile resets GameConfig's position, so remember it
				GameConfig->GetPosition (pos);
				// [rc4l] uzdoom@bd5bf2a40: expand environment variables, so an autoload Path of
				// $DOOMWADDIR/foo.wad or $HOME/... resolves instead of being taken literally.
				D_AddWildFile (wadfiles, ExpandEnvVars(value));
				// Reset GameConfig's position to get next wad
				GameConfig->SetPosition (pos);
			}
		}
	}
}

//==========================================================================
//
// D_AddDirectory
//
// Add all .wad and .pk3 files in a directory. Does not descend into subdirectories.
//
//==========================================================================

// [BB] To prevent any code duplication from loading .wad and .pk3 instead of just .wad,
// I moved all code that needs to be excecuted separately for wad and pk3 into this helper function.
void D_AddDirectoryHelper( const char* FileMask, char skindir[PATH_MAX], size_t stuffstart )
{
	void *handle;
	findstate_t findstate;
	if ((handle = I_FindFirst (FileMask, &findstate)) != (void *)-1)
	{
		do
		{
			if (!(I_FindAttr (&findstate) & FA_DIREC))
			{
				strcpy (skindir + stuffstart, I_FindName (&findstate));
				// [BB] We consider this file as loaded automatically.
				if ( D_AddFile (allwads, skindir) )
					autoloadedwads.Push ( allwads[ allwads.Size() - 1 ] );
			}
		} while (I_FindNext (handle, &findstate) == 0);
		I_FindClose (handle);
	}
}

// [BB] Removed wadfiles
static void D_AddDirectory (/*TArray<FString> &wadfiles,*/ const char *dir)
{
	char curdir[PATH_MAX];

	if (getcwd (curdir, PATH_MAX))
	{
		char skindir[PATH_MAX];
		size_t stuffstart;

		stuffstart = strlen (dir);
		memcpy (skindir, dir, stuffstart*sizeof(*dir));
		skindir[stuffstart] = 0;

		if (skindir[stuffstart-1] == '/')
		{
			skindir[--stuffstart] = 0;
		}

		if (!chdir (skindir))
		{
			skindir[stuffstart++] = '/';
			D_AddDirectoryHelper( "*.wad", skindir, stuffstart );
			D_AddDirectoryHelper( "*.pk3", skindir, stuffstart );
		}
		chdir (curdir);
	}
}

//==========================================================================
//
// D_AddSubdirectory
//
// [BB] Add all .wad and .pk3 files in a subdirectory of the program-
// directory and of HOME/.zdoom (if the enviroment variable HOME is defined).
// Under Unix in addition all these files in the subdirectory of SHARE_DIR
// are loaded.
//
//==========================================================================

void D_AddSubdirectory (const char *Subdirectory)
{
	FString dirName;
#ifdef __unix__
	dirName = SHARE_DIR;
	dirName += Subdirectory;
	D_AddDirectory (dirName);
#endif
	dirName = progdir;
	dirName += Subdirectory;
	D_AddDirectory (dirName);

/* [BB] New ZDoom code, unused so far.
#ifdef __unix__
	dirName = NicePath("~/" GAME_DIR "/"Subdirectory);
	D_AddDirectory (dirName);
#endif	
*/
	const char *home = getenv ("HOME");
	if (home)
	{
		dirName = home;
		if (home[strlen(home) - 1] != '/')
		{
			dirName += '/';
		}
		dirName += "." GAMENAMELOWERCASE "/";
		dirName += Subdirectory;
		D_AddDirectory (dirName);
	}

}


//==========================================================================
//
// BaseFileSearch
//
// If a file does not exist at <file>, looks for it in the directories
// specified in the config file. Returns the path to the file, if found,
// or NULL if it could not be found.
//
//==========================================================================

//==========================================================================
//
// [rc4l] Which fua_core_*.pk3 are actually sitting next to the exe.
//
// Only ever called on the failure path, so the scan costs nothing in the normal case.
//
//==========================================================================

static FString d_FuaDescribeFoundCores( void )
{
	// The scan is ours because it is I/O; which names count and what to say about them belong to
	// features/core-pk3/computation, where both are asserted.
	std::vector<std::string> found;
	findstate_t fileinfo;
	void *handle;

	FString pattern = progdir;
	if (( pattern.Len( ) > 0 ) && ( pattern[pattern.Len( ) - 1] != '/' ))
		pattern += '/';
	pattern += "*.pk3";

	if (( handle = I_FindFirst( pattern.GetChars( ), &fileinfo )) != ((void *)-1))
	{
		do
		{
			if (( I_FindAttr( &fileinfo ) & FA_DIREC ) != 0 )
				continue;

			const std::string name = I_FindName( &fileinfo );
			if ( zx::IsCorePk3Name( name ))
				found.push_back( name );
		}
		while ( I_FindNext( handle, &fileinfo ) == 0 );
		I_FindClose( handle );
	}

	return FString( zx::DescribeFoundCores( BASEWAD, found ).c_str( ));
}

//==========================================================================

static const char *BaseFileSearch (const char *file, const char *ext, bool lookfirstinprogdir)
{
	static char wad[PATH_MAX];

	if (lookfirstinprogdir)
	{
		mysnprintf (wad, countof(wad), "%s%s%s", progdir.GetChars(), progdir[progdir.Len() - 1] != '/' ? "/" : "", file);
		if (DirEntryExists (wad))
		{
			return wad;
		}
	}

	if (DirEntryExists (file))
	{
		mysnprintf (wad, countof(wad), "%s", file);
		return wad;
	}

	// [rc4l] uzdoom@a013703e1 -- BaseFileSearch can run before the config exists.
	if (GameConfig != NULL && GameConfig->SetSection ("FileSearch.Directories"))
	{
		const char *key;
		const char *value;

		while (GameConfig->NextInSection (key, value))
		{
			if (stricmp (key, "Path") == 0)
			{
				FString dir;

				dir = NicePath(value);
				if (dir.IsNotEmpty())
				{
					mysnprintf (wad, countof(wad), "%s%s%s", dir.GetChars(), dir[dir.Len() - 1] != '/' ? "/" : "", file);
					if (DirEntryExists (wad))
					{
						return wad;
					}
				}
			}
		}
	}

	// Retry, this time with a default extension
	if (ext != NULL)
	{
		FString tmp = file;
		DefaultExtension (tmp, ext);
		return BaseFileSearch (tmp, NULL);
	}
	return NULL;
}

//==========================================================================
//
// ConsiderPatches
//
// Tries to add any deh/bex patches from the command line.
//
//==========================================================================

bool ConsiderPatches (const char *arg)
{
	int i, argc;
	FString *args;
	const char *f;

	argc = Args->CheckParmList(arg, &args);
	for (i = 0; i < argc; ++i)
	{
		if ( (f = BaseFileSearch(args[i], ".deh")) ||
			 (f = BaseFileSearch(args[i], ".bex")) )
		{
			D_LoadDehFile(f);
		}
	}
	return argc > 0;
}

//==========================================================================
//
// D_MultiExec
//
//==========================================================================

FExecList *D_MultiExec (DArgs *list, FExecList *exec)
{
	for (int i = 0; i < list->NumArgs(); ++i)
	{
		exec = C_ParseExecFile(list->GetArg(i), exec);
	}
	return exec;
}

// [TP] Added parameterName
static void GetCmdLineFiles(TArray<FString> &wadfiles, const char* parameterName = "-file")
{
	FString *args;
	int i, argc;

	argc = Args->CheckParmList(parameterName, &args); // [TP] Added parameterName
	for (i = 0; i < argc; ++i)
	{
		D_AddWildFile(wadfiles, args[i]);
	}
}

static void CopyFiles(TArray<FString> &to, TArray<FString> &from)
{
	unsigned int ndx = to.Reserve(from.Size());
	for(unsigned i=0;i<from.Size(); i++)
	{
		to[ndx+i] = from[i];
	}
}

static FString ParseGameInfo(TArray<FString> &pwads, const char *fn, const char *data, int size)
{
	FScanner sc;
	FString iwad;
	int pos = 0;

	const char *lastSlash = strrchr (fn, '/');

	sc.OpenMem("GAMEINFO", data, size);
	while(sc.GetToken())
	{
		sc.TokenMustBe(TK_Identifier);
		FString nextKey = sc.String;
		sc.MustGetToken('=');
		if (!nextKey.CompareNoCase("IWAD"))
		{
			sc.MustGetString();
			iwad = sc.String;
		}
		else if (!nextKey.CompareNoCase("LOAD"))
		{
			do
			{
				sc.MustGetString();

				// Try looking for the wad in the same directory as the .wad
				// before looking for it in the current directory.

				FString checkpath;
				if (lastSlash != NULL)
				{
					checkpath = FString(fn, (lastSlash - fn) + 1);
					checkpath += sc.String;
				}
				else
				{
					checkpath = sc.String;
				}

				// [BB] The server informs the launcher about all pwads loaded here,
				// so the client simply ignores the auto loading and relies on the 
				// information from the launcher instead.
				if ( Args->CheckParm ( "-connect" ) )
					continue;

				// [rc4l] PROVENANCE: NO UPSTREAM COMMIT -- ours.
				//   SUPERSEDED BY: nothing. Upstream reaches this with a hand-typed command line,
				//   where naming the same file twice is the user's own doing. A catalogue that lists
				//   what a mod needs, on a build whose clients auto-load nothing, is ours.
				//   ON PORT: keep.
				//
				// ALREADY ASKED FOR? Then leave it. A GAMEINFO naming a file the command line also
				// names loaded it TWICE, as two independent entries in the wad list.
				//
				// Which nothing survives on a server. network_InitPWADList walks that list, so the
				// server advertised the file twice and no client could match it: a joiner loads it
				// once, the counts differ, and authentication refuses the join naming a file both
				// sides plainly have. Super Skulltag hit it exactly this way -- its pk3 LOADs
				// skulltag_content, our entry lists it so it can be downloaded, and hosting it was
				// unjoinable from the moment it otherwise worked.
				//
				// The client escaped it only by the branch above: with -connect it skips auto-loading
				// altogether, so the asymmetry that hid this is the same one that made it fatal.
				{
					bool bAlready = false;

					for ( unsigned int i = 0; i < pwads.Size( ); ++i )
					{
						const char *pszHave = pwads[i].GetChars( );
						const char *pszSlash = strrchr( pszHave, '/' );
						const char *pszBack = strrchr( pszHave, '\\' );

						if (( pszBack != NULL ) && (( pszSlash == NULL ) || ( pszBack > pszSlash )))
							pszSlash = pszBack;

						if ( stricmp( pszSlash ? ( pszSlash + 1 ) : pszHave, sc.String ) == 0 )
						{
							bAlready = true;
							break;
						}
					}

					if ( bAlready )
						continue;
				}

				if (!FileExists(checkpath))
				{
					pos += D_AddFile(pwads, sc.String, true, pos);
				}
				else
				{
					pos += D_AddFile(pwads, checkpath, true, pos);
				}
			}
			while (sc.CheckToken(','));
		}
		else if (!nextKey.CompareNoCase("NOSPRITERENAME"))
		{
			sc.MustGetString();
			nospriterename = sc.Compare("true");
		}
		else if (!nextKey.CompareNoCase("STARTUPTITLE"))
		{
			sc.MustGetString();
			DoomStartupInfo.Name = sc.String;
		}
		else if (!nextKey.CompareNoCase("STARTUPCOLORS"))
		{
			sc.MustGetString();
			DoomStartupInfo.FgColor = V_GetColor(NULL, sc.String);
			sc.MustGetStringName(",");
			sc.MustGetString();
			DoomStartupInfo.BkColor = V_GetColor(NULL, sc.String);
		}
		else if (!nextKey.CompareNoCase("STARTUPTYPE"))
		{
			sc.MustGetString();
			FString sttype = sc.String;
			if (!sttype.CompareNoCase("DOOM"))
				DoomStartupInfo.Type = FStartupInfo::DoomStartup;
			else if (!sttype.CompareNoCase("HERETIC"))
				DoomStartupInfo.Type = FStartupInfo::HereticStartup;
			else if (!sttype.CompareNoCase("HEXEN"))
				DoomStartupInfo.Type = FStartupInfo::HexenStartup;
			else if (!sttype.CompareNoCase("STRIFE"))
				DoomStartupInfo.Type = FStartupInfo::StrifeStartup;
			else DoomStartupInfo.Type = FStartupInfo::DefaultStartup;
		}
		else if (!nextKey.CompareNoCase("STARTUPSONG"))
		{
			sc.MustGetString();
			DoomStartupInfo.Song = sc.String;
		}
		// [Doruk-Aksoy] uzdoom@c471be4409 -- a mod turns the stock lights or brightmaps on or off over the player's setting.
		else if (!nextKey.CompareNoCase("LOADLIGHTS"))
		{
			sc.MustGetNumber();
			DoomStartupInfo.LoadLights = !!sc.Number;
		}
		else if (!nextKey.CompareNoCase("LOADBRIGHTMAPS"))
		{
			sc.MustGetNumber();
			DoomStartupInfo.LoadBrightmaps = !!sc.Number;
		}
		else
		{
			// Silently ignore unknown properties
			do
			{
				sc.MustGetAnyToken();
			}
			while(sc.CheckToken(','));
		}
	}
	return iwad;
}

static FString CheckGameInfo(TArray<FString> & pwads)
{
	DWORD t = I_FPSTime();
	// scan the list of WADs backwards to find the last one that contains a GAMEINFO lump
	for(int i=pwads.Size()-1; i>=0; i--)
	{
		bool isdir = false;
		FileReader *wadinfo;
		FResourceFile *resfile;
		const char *filename = pwads[i];

		// Does this exist? If so, is it a directory?
		struct stat info;
		if (stat(pwads[i], &info) != 0)
		{
			Printf(TEXTCOLOR_RED "Could not stat %s\n", filename);
			continue;
		}
		isdir = (info.st_mode & S_IFDIR) != 0;

		if (!isdir)
		{
			try
			{
				wadinfo = new FileReader(filename);
			}
			catch (CRecoverableError &)
			{ 
				// Didn't find file
				continue;
			}
			resfile = FResourceFile::OpenResourceFile(filename, wadinfo, true);
		}
		else
			resfile = FResourceFile::OpenDirectory(filename, true);

		if (resfile != NULL)
		{
			DWORD cnt = resfile->LumpCount();
			for(int i=cnt-1; i>=0; i--)
			{
				FResourceLump *lmp = resfile->GetLump(i);

				if (lmp->Namespace == ns_global && !stricmp(lmp->Name, "GAMEINFO"))
				{
					// Found one!
					FString iwad = ParseGameInfo(pwads, resfile->Filename, (const char*)lmp->CacheLump(), lmp->LumpSize);
					delete resfile;
					return iwad;
				}
			}
			delete resfile;
		}
	}
	t = I_FPSTime() - t;
	Printf("Gameinfo scan took %d ms\n", t);
	return "";
}

//==========================================================================
//
// Checks the IWAD for MAP01 and if found sets GI_MAPxx
//
//==========================================================================

static void SetMapxxFlag()
{
	int lump_name = Wads.CheckNumForName("MAP01", ns_global, FWadCollection::IWAD_FILENUM);
	int lump_wad = Wads.CheckNumForFullName("maps/map01.wad", FWadCollection::IWAD_FILENUM);
	int lump_map = Wads.CheckNumForFullName("maps/map01.map", FWadCollection::IWAD_FILENUM);

	if (lump_name >= 0 || lump_wad >= 0 || lump_map >= 0) gameinfo.flags |= GI_MAPxx;
}

//==========================================================================
//
// Initialize
//
//==========================================================================

#ifndef	WIN32
extern int do_stdin;
#endif

static void D_DoomInit()
{
	// Set the FPU precision to 53 significant bits. This is the default
	// for Visual C++, but not for GCC, so some slight math variances
	// might crop up if we leave it alone.
#if defined(_FPU_GETCW) && defined(_FPU_EXTENDED) && defined(_FPU_DOUBLE)
	{
		int cw;
		_FPU_GETCW(cw);
		cw = (cw & ~_FPU_EXTENDED) | _FPU_DOUBLE;
		_FPU_SETCW(cw);
	}
#elif defined(_PC_53)
// On the x64 architecture, changing the floating point precision is not supported.
#ifndef _WIN64
	int cfp = _control87(_PC_53, _MCW_PC);
#endif
#endif

	// Check response files before coalescing file parameters.
	M_FindResponseFile ();

	// Combine different file parameters with their pre-switch bits.
	Args->CollectFiles("-deh", ".deh");
	Args->CollectFiles("-bex", ".bex");
	Args->CollectFiles("-exec", ".cfg");
	Args->CollectFiles("-playdemo", ".lmp");
	Args->CollectFiles("-file", NULL);	// anything left goes after -file
	Args->CollectFiles( "-optfile", NULL ); // [TP]


	// [AK] When Zandronum closes, any open lump handles in ACS that mods
	// forgot to close must be cleared before any resources are deleted.
	atterm( ACS_ClearLumpHandles );

	// [rc4l] Two halves of one promise: a server we started must not outlive us.
	//
	// HostShutdown is the tidy half -- an orderly quit takes the child with it. HostWatchdogInit is
	// the other half, running in the CHILD, for the untidy ones: it is the whole guarantee on macOS,
	// which has no PR_SET_PDEATHSIG, and a second lock on the door elsewhere. Registered this early
	// because a startup that fails after the spawn still has to clean up after itself.
	atterm( zx::HostShutdown );

	// A port mapping outlives the game unless something gives it back, and a quit is the commonest
	// way for one to be forgotten.
	atterm( zx::PortMapShutdown );
	zx::HostWatchdogInit( );

	gamestate = GS_STARTUP;

	// Determine if we're going to be a server, client, or local player.
	if ( Args->CheckParm( "-host" ))
		NETWORK_SetState( NETSTATE_SERVER );

#ifndef	WIN32
	// Check if we should read standard input.
	if (Args->CheckParm("-noinput"))
		do_stdin = 0;
#endif

	SetLanguageIDs ();

	const char *v = Args->CheckValue("-rngseed");
	if (v)
	{
		rngseed = staticrngseed = atoi(v);
		use_staticrng = true;
		Printf("D_DoomInit: Static RNGseed %d set.\n", rngseed);
	}
	else
	{
		rngseed = I_MakeRNGSeed();
		use_staticrng = false;
	}
		
	// Initialize the map rotation list. We need to do this before we call M_LoadDefaults,
	// because that executes autoexec.cfg, where people may have +addmap. We don't want to over-
	// write what they do.
	MAPROTATION_Construct( );

	// Initialize the pathing module.
	ASTAR_Construct( );

	// Initialize the callvote module.
	CALLVOTE_Construct( );

	FRandom::StaticClearRandom ();

}

//==========================================================================
//
// AddAutoloadFiles
//
//==========================================================================

// [Doruk-Aksoy] uzdoom@3810328193 -- the player's settings for the stock lights.pk3 and brightmaps.pk3.
CVAR(Bool, autoloadlights, true, CVAR_ARCHIVE|CVAR_NOINITCALL|CVAR_GLOBALCONFIG)
CVAR(Bool, autoloadbrightmaps, true, CVAR_ARCHIVE|CVAR_NOINITCALL|CVAR_GLOBALCONFIG)

bool D_StockExtrasLoaded = false;

// [Doruk-Aksoy] Loads one stock extra pk3 found beside the engine, marked as loaded automatically so a netgame never lists it.
static void AddStockExtra(const char *pk3, int gameInfoSays, bool autoload, const char *offSwitch)
{
	zx::stockextras::StockExtraIn in;
	in.gameInfoSays = gameInfoSays;
	in.autoload = autoload;
	in.switchedOff = Args->CheckParm(offSwitch) != 0;
	in.noExtras = Args->CheckParm("-noextras") != 0;
	in.shareware = (gameinfo.flags & GI_SHAREWARE) != 0;
	in.dedicated = zx::net::IsServer();
	in.connecting = Args->CheckParm("-connect") != 0 || Args->CheckParm("+connect") != 0;
	if (!zx::stockextras::ComputeLoadStockExtra(in)) return;
	const char *file = BaseFileSearch(pk3, NULL, true);
	if (file != NULL && D_AddFile(allwads, file, true, -1))
	{
		autoloadedwads.Push(allwads[allwads.Size() - 1]);
		D_StockExtrasLoaded = true;
	}
}

static void AddAutoloadFiles(const char *autoname)
{
	// [rc4l] uzdoom@258822ef3 -- the Autoname is a dotted hierarchy now, walked prefix by
	// prefix, so the separate Group mechanism is gone. The trailing dot simplifies that walk.
	LumpFilterIWAD.Format("%s.", autoname);

	// [Doruk-Aksoy] uzdoom@3810328193, uzdoom@c471be4409 -- UZDoom's stock lights and brightmaps, from their own pk3s beside the core pk3.
	D_StockExtrasLoaded = false;
	AddStockExtra("lights.pk3", DoomStartupInfo.LoadLights, autoloadlights, "-nolights");
	AddStockExtra("brightmaps.pk3", DoomStartupInfo.LoadBrightmaps, autoloadbrightmaps, "-nobrightmaps");

	if (!(gameinfo.flags & GI_SHAREWARE) && !Args->CheckParm("-noautoload"))
	{
		FString file;

		// [RH] zvox.wad - A wad I had intended to be automatically generated
		// from Q2's pak0.pak so the female and cyborg player could have
		// voices. I never got around to writing the utility to do it, though.
		// And I probably never will now. But I know at least one person uses
		// it for something else, so this gets to stay here.
		// [BB] Loading zvox with Skulltag introduces a bag of problems and does't do any good.
		//const char *wad = BaseFileSearch ("zvox.wad", NULL);
		//if (wad)
		//	D_AddFile (wad, true, false);	// [BC]

		// [RH] Add any .wad files in the skins directory
		// [BB] Also add pk3 files and add the files from
		// the announcer and bots directories.
		// Under Unix looks into SHARE_DIR, progdir and HOME/.zdoom dir.
		// Under Windows looks into progdir and HOME/.zdoom dir.
		D_AddSubdirectory ( "skins" );
		D_AddSubdirectory ( "announcer" );
		D_AddSubdirectory ( "bots" );

		// Add common (global) wads
		D_AddConfigWads (allwads, "Global.Autoload");

		// Add game-specific wads
		file = gameinfo.ConfigName;
		file += ".Autoload";
		D_AddConfigWads (allwads, file);

		// Add IWAD-specific wads, one section per dotted prefix. This supersedes both the group
		// section and the uzdoom@a91997d12 empty-name guard: an empty name yields no prefixes.
		long len;
		int lastpos = -1;

		while ((len = LumpFilterIWAD.IndexOf('.', lastpos+1)) > 0)
		{
			file = LumpFilterIWAD.Left(len) + ".Autoload";
			D_AddConfigWads(allwads, file);
			lastpos = len;
		}
	}
}

//==========================================================================
//
// [TRSR] AddPostloadFiles
//
//==========================================================================

static void AddPostloadFiles()
{
	if (!(gameinfo.flags & GI_SHAREWARE) && !Args->CheckParm("-nopostload"))
	{
		// [TRSR] Add any .wad or .pk3 files in the postload directory
		// Under Unix looks into SHARE_DIR, progdir and HOME/.zdoom dir.
		// Under Windows looks into progdir and HOME/.zdoom dir.
		D_AddSubdirectory ( "postload" );
	}
}

//==========================================================================
//
// CheckCmdLine
//
//==========================================================================

static void CheckCmdLine()
{
	int flags = dmflags;
	int p;
	const char *v;

	Printf ("Checking cmd-line parameters...\n");
	if (Args->CheckParm ("-nomonsters"))	flags |= DF_NO_MONSTERS;
	if (Args->CheckParm ("-respawn"))		flags |= DF_MONSTERS_RESPAWN;
	if (Args->CheckParm ("-fast"))			flags |= DF_FAST_MONSTERS;

	devparm = !!Args->CheckParm ("-devparm");

	if (Args->CheckParm ("-altdeath"))
	{
		deathmatch = 1;
		flags |= DF_SPAWN_FARTHEST | DF_ITEMS_RESPAWN | DF_NO_MONSTERS;
	}
	else if (Args->CheckParm ("-deathmatch"))
	{
		deathmatch = 1;
		flags |= DF_SPAWN_FARTHEST | DF_WEAPONS_STAY | DF_ITEMS_RESPAWN | DF_NO_MONSTERS;
	}
	if (Args->CheckParm ("-teamplay"))
	{
		teamplay = 1;
		flags |= DF_SPAWN_FARTHEST | DF_WEAPONS_STAY | DF_ITEMS_RESPAWN | DF_NO_MONSTERS;
	}
	if (Args->CheckParm ("-duel"))
	{
		duel = 1;
		flags |= DF_WEAPONS_STAY | DF_ITEMS_RESPAWN | DF_NO_MONSTERS;
	}
	if (Args->CheckParm ("-terminator"))
	{
		terminator = 1;
		flags |= DF_SPAWN_FARTHEST | DF_WEAPONS_STAY | DF_ITEMS_RESPAWN | DF_NO_MONSTERS;
	}
	if (Args->CheckParm ("-lastmanstanding"))
	{
		lastmanstanding = 1;
		flags |= DF_SPAWN_FARTHEST | DF_WEAPONS_STAY | DF_ITEMS_RESPAWN | DF_NO_MONSTERS;
	}
	if (Args->CheckParm ("-teamlms"))
	{
		teamlms = 1;
		flags |= DF_SPAWN_FARTHEST | DF_WEAPONS_STAY | DF_ITEMS_RESPAWN | DF_NO_MONSTERS;
	}
	if (Args->CheckParm ("-possession"))
	{
		possession = 1;
		flags |= DF_SPAWN_FARTHEST | DF_WEAPONS_STAY | DF_ITEMS_RESPAWN | DF_NO_MONSTERS;
	}
	if (Args->CheckParm ("-teampossession"))
	{
		teampossession = 1;
		flags |= DF_SPAWN_FARTHEST | DF_WEAPONS_STAY | DF_ITEMS_RESPAWN | DF_NO_MONSTERS;
	}
	if ( Args->CheckParm( "-teamgame" ))
	{
		teamgame = 1;
		flags |= DF_WEAPONS_STAY | DF_ITEMS_RESPAWN | DF_NO_MONSTERS;
	}	
	if ( Args->CheckParm( "-ctf" ))
	{
		ctf = 1;
		flags |= DF_WEAPONS_STAY | DF_ITEMS_RESPAWN | DF_NO_MONSTERS;
	}
	if ( Args->CheckParm( "-oneflagctf" ))
	{
		oneflagctf = 1;
		flags |= DF_WEAPONS_STAY | DF_ITEMS_RESPAWN | DF_NO_MONSTERS;
	}
	if ( Args->CheckParm( "-skulltag" ))
	{
		skulltag = 1;
		flags |= DF_WEAPONS_STAY | DF_ITEMS_RESPAWN | DF_NO_MONSTERS;
	}

	dmflags = flags;

	// get skill / episode / map from parms
	if (gameinfo.gametype != GAME_Hexen)
	{
		startmap = (gameinfo.flags & GI_MAPxx) ? "MAP01" : "E1M1";
	}
	else
	{
		// [BB] The server crashes, if you select "&wt@01" as startmap.
		if ( NETWORK_GetState( ) == NETSTATE_SERVER )
			startmap = "MAP01";
		else
			startmap = "&wt@01";
	}
	autostart = StoredWarp.IsNotEmpty();
				
	const char *val = Args->CheckValue ("-skill");
	if (val)
	{
		gameskill = val[0] - '1';
		autostart = true;
	}

	p = Args->CheckParm ("-warp");
	if (p && p < Args->NumArgs() - 1)
	{
		int ep, map;

		if (gameinfo.flags & GI_MAPxx)
		{
			ep = 1;
			map = atoi (Args->GetArg(p+1));
		}
		else 
		{
			ep = atoi (Args->GetArg(p+1));
			map = p < Args->NumArgs() - 2 ? atoi (Args->GetArg(p+2)) : 10;
			if (map < 1 || map > 9)
			{
				map = ep;
				ep = 1;
			}
		}

		startmap = CalcMapName (ep, map);
		autostart = true;
	}

	// [RH] Hack to handle +map. The standard console command line handler
	// won't be able to handle it, so we take it out of the command line and set
	// it up like -warp.
	FString mapvalue = Args->TakeValue("+map");
	if (mapvalue.IsNotEmpty())
	{
		if (!P_CheckMapData(mapvalue))
		{
			Printf ("Can't find map %s\n", mapvalue.GetChars());
		}
		else
		{
			startmap = mapvalue;
			autostart = true;
		}
	}

	if (devparm)
	{
		Printf ("%s", GStrings("D_DEVSTR"));
	}

	// turbo option  // [RH] (now a cvar)
	v = Args->CheckValue("-turbo");
	if (v != NULL)
	{
		double amt = atof(v);
		Printf ("turbo scale: %.0f%%\n", amt);
		turbo = (float)amt;
	}

	v = Args->CheckValue ("-timer");
	if (v)
	{
		double time = strtod (v, NULL);
		Printf ("Levels will end after %g minute%s.\n", time, time > 1 ? "s" : "");
		timelimit = (float)time;
	}

	v = Args->CheckValue ("-avg");
	if (v)
	{
		Printf ("Austin Virtual Gaming: Levels will end after 20 minutes\n");
		timelimit = 20.f;
	}

	//
	//  Build status bar line!
	//
	if (deathmatch)
		StartScreen->AppendStatusLine("DeathMatch...");
	if (dmflags & DF_NO_MONSTERS)
		StartScreen->AppendStatusLine("No Monsters...");
	if (dmflags & DF_MONSTERS_RESPAWN)
		StartScreen->AppendStatusLine("Respawning...");
	if (autostart)
	{
		FString temp;
		temp.Format ("Warp to map %s, Skill %d ", startmap.GetChars(), gameskill + 1);
		StartScreen->AppendStatusLine(temp);
	}
}

//==========================================================================
//
// FinalGC
//
// If this doesn't free everything, the debug CRT will let us know.
//
//==========================================================================

static void FinalGC()
{
	Args = NULL;
	GC::FullGC();
	GC::DelSoftRootHead();	// the soft root head will not be collected by a GC so we have to do it explicitly
}

//==========================================================================
//
// D_DoomMain
//
//==========================================================================

// [Kaori-Chani] i_tictime_wait.cpp links into the test binary without a console, so the console
// side of its one-time report lives here.
static void D_ReportTicWaitPath (const char *path)
{
	Printf ("tic wait: %s\n", path);
}

// [Doruk-Aksoy] The console's text in the new game window until the first map is loaded, since that window hides the startup one.
static void D_ShowStartupConsole ()
{
	const gamestate_t realstate = gamestate, realwipe = wipegamestate;
	const constate_e realconsole = ConsoleState;
	gamestate = GS_FULLCONSOLE;
	ConsoleState = c_down;
	D_Display ();
	gamestate = realstate;
	wipegamestate = realwipe;
	ConsoleState = realconsole;
}

void D_DoomMain (void)
{
	zx::startup::Begin();   // [Doruk-Aksoy] the startup window is up from here until V_Init2 takes it over
	zx::handoff::NoteMainThread();   // [rc4l] before any seam, so their thread checks know which thread is main
	int p;
	const char *v;
	const char *wad;
	DArgs *execFiles;
	FIWadManager *iwad_man = NULL;
	TArray<FString> pwads;
	/* [BB] Zandronum uses different bot code and thus doesn't need these.
	FString *args;
	int argcount;
	*/

	// +logfile gets checked too late to catch the full startup log in the logfile so do some extra check for it here.
  /* [BB] Zandronum uses some cvars to configure the logfile, these are not loaded yet.
	FString logfile = Args->TakeValue("+logfile");
	if (logfile != NULL)
	{
		execLogfile(logfile);
	}
  */

	if (Args->CheckParm("-hashfiles"))
	{
		const char *filename = "fileinfo.txt";
		Printf("Hashing loaded content to: %s\n", filename);
		hashfile = fopen(filename, "w");
		if (hashfile)
		{
			fprintf(hashfile, "%s version %s (%s)\n", GAMENAME, GetVersionString(), GetGitHash());
#ifdef __VERSION__
			fprintf(hashfile, "Compiler version: %s\n", __VERSION__);
#endif
			fprintf(hashfile, "Command line:");
			for (int i = 0; i < Args->NumArgs(); ++i)
			{
				fprintf(hashfile, " %s", Args->GetArg(i));
			}
			fprintf(hashfile, "\n");
		}
	}

	D_DoomInit();

	// [RH] Make sure zdoom.pk3 is always loaded,
	// as it contains magic stuff we need.

	wad = BaseFileSearch (BASEWAD, NULL, true);
	if (wad == NULL)
	{
		// [rc4l] Name the cores we DID find. The pk3 carries this build's release key, so the usual
		// cause of getting here is a mismatched pair, and saying which ones are present turns that
		// from a dead end into a diagnosis.
		I_FatalError ("Cannot find %s.\n%s", BASEWAD, d_FuaDescribeFoundCores( ).GetChars( ));
	}
	FString basewad = wad;

	// [rc4l] uzdoom@dfda74ffe -- the IWAD list is parsed before the config loads, so the config
	// can generate an autoload section per IWAD. M_LoadDefaults moves out of D_DoomInit to here;
	// Zandronum's map rotation, pathing and callvote constructors still run ahead of it inside
	// D_DoomInit, which is what the comment there requires.
	iwad_man = new FIWadManager;
	iwad_man->ParseIWadInfos(basewad);

	Printf ("M_LoadDefaults: Load system defaults.\n");
	M_LoadDefaults (iwad_man);			// load before initing other systems

	PClass::StaticInit ();
	atterm(FinalGC);


	// reinit from here

	do
	{
		if (restart)
		{
			C_InitConsole(SCREENWIDTH, SCREENHEIGHT, false);

			// [rc4l] Startup state that is written once-if-empty and so survives a restart onto a
			// DIFFERENT WAD set. The reasoning and the reset itself live in features/wadreload, so
			// this stays a one-line hook in a vendored file.
			zx::wadreload::ResetStartupStateForRestart();
		}
		nospriterename = false;

		// Load zdoom.pk3 alone so that we can get access to the internal gameinfos before 
		// the IWAD is known.

		GetCmdLineFiles(pwads);
		GetCmdLineFiles( optionalwads, "-optfile" ); // [TP] Note - this goes directly into the global variable
		FString iwad = CheckGameInfo(pwads);

		// The IWAD selection dialogue does not show in fullscreen so if the
		// restart is initiated without a defined IWAD assume for now that it's not going to change.
		if (iwad.IsEmpty()) iwad = lastIWAD;	// [rc4l] uzdoom@484eb347c

		// [rc4l] Teach the IWAD search about Doomseeker's and GZDoom's folders BEFORE it looks.
		//
		// This used to happen only when joining a server, which left a gap nobody would guess at: a
		// new player whose IWADs live in a Doomseeker or GZDoom folder, and who has no Steam copy,
		// got an empty IWAD picker on first launch -- and then a full one later, because joining once
		// wrote those paths into their ini for good. The list appearing to fix itself is worse than
		// it being wrong, so the paths are registered here too, before anything is searched.
		//
		// Registering twice is free: AddPathOnce is idempotent and only adds directories that exist.
		zx::RegisterKnownWadDirectories();

		// [rc4l] And start indexing the player's WAD folders, so a join has their files without waiting.
		zx::wadfolders::StartIndex(false);

		// [rc4l] And our own download folder, before anything searches it.
		zx::waddownload::RegisterDownloadDirEarly();

		// [rc4l] And any mirror shipped since this player's saved list was written.
		zx::waddownload::MergeShippedDownloadSites();

		// [rc4l] Anonymous accounts: load or create this machine's identity before any join can
		// need it, so the handshake itself never touches the disk.
		// [MGOOOOOO] A server joins none, and would keep the account it took from this machine's player.
		if ( Args->CheckParm( "-host" ) == 0 )
		{
			const std::string identityRoot = zx::Identity_ConfigRoot( );
			zx::Identity_InitClientHere( identityRoot.c_str( ));
		}

		// [rc4l] iwad_man is created earlier now (uzdoom@dfda74ffe moved it ahead of M_LoadDefaults,
		// which needs it to generate the autoload sections), so this only fills it in if that did
		// not already happen. The registration above still lands before any searching.
		// [rc4l] A restart arrives here with no manager (see the delete at the end of the loop),
		// and a fresh one has no IWADINFO in it -- FindIWAD reads those tables, so parse before
		// asking. The first boot path does this above, ahead of M_LoadDefaults.
		if (iwad_man == NULL)
		{
			iwad_man = new FIWadManager;
			iwad_man->ParseIWadInfos(basewad);
		}
		const FIWADInfo *iwad_info = iwad_man->FindIWAD(allwads, iwad, basewad);
		gameinfo.gametype = iwad_info->gametype;
		gameinfo.flags = iwad_info->flags;
		gameinfo.ConfigName = iwad_info->Configname;
		lastIWAD = iwad_man->PickedPath();	// [Doruk-Aksoy] The dialog's pick too, so a restart neither searches nor asks again.

		if ((gameinfo.flags & GI_SHAREWARE) && pwads.Size() > 0)
		{
			I_FatalError ("You cannot -file with the shareware version. Register!");
		}

		FBaseCVar::DisableCallbacks();
		GameConfig->DoGameSetup (gameinfo.ConfigName);

		AddAutoloadFiles(iwad_info->Autoname);

		// Process automatically executed files
		FExecList *exec;
		execFiles = new DArgs;
		GameConfig->AddAutoexec(execFiles, gameinfo.ConfigName);
		exec = D_MultiExec(execFiles, NULL);

		// Process .cfg files at the start of the command line.
		execFiles = Args->GatherFiles ("-exec");
		exec = D_MultiExec(execFiles, exec);

		// [RH] process all + commands on the command line
		exec = C_ParseCmdLineParams(exec);

		CopyFiles(allwads, pwads);
		CopyFiles( allwads, optionalwads ); // [TP]
		if (exec != NULL)
		{
			exec->AddPullins(allwads);
		}

		// [TRSR] Add any files in postload directory
		AddPostloadFiles();

		// Since this function will never leave we must delete this array here manually.
		pwads.Clear();
		pwads.ShrinkToFit();

		if (hashfile)
		{
			Printf("Notice: File hashing is incredibly verbose. Expect loading files to take much longer than usual.\n");
		}

		Printf ("W_Init: Init WADfiles.\n");
		Wads.InitMultipleFiles (/*allwads*/); // [BB] Removed argument.
		// [rc4l] Tag crash reports with the IWAD + full load order (bare filenames only).
		ZX_CrashReportSetLoadedFiles();
		allwads.Clear();
		allwads.ShrinkToFit();
		SetMapxxFlag();
		// [Doruk-Aksoy] features/defcvars: the engine and IWAD files' cvar defaults, as UZDoom reads them here.
		D_GrabCVarDefaults();

		// [rc4l] uzdoom@c36222d2e -- key setup happens here now, after the wads are loaded,
		// because the default bindings come from DEFBINDS lumps.
		GameConfig->DoKeySetup(gameinfo.ConfigName);

		// Now that wads are loaded, define mod-specific cvars.
		ParseCVarInfo();

		// Actually exec command line commands and exec files.
		if (exec != NULL)
		{
			exec->ExecCommands();
			delete exec;
			exec = NULL;
		}

		// Initialize the chat module.
		CHAT_Construct( );

		// Initialize the team info.
		TEAM_Construct( );

		// Initialize the duel module.
		DUEL_Construct( );

		// Initialize the LMS module.
		LASTMANSTANDING_Construct( );

		// Initialize the possession module.
		POSSESSION_Construct( );

		// Initialize the survival module.
		SURVIVAL_Construct( );

		// Initialize the invasion module.
		INVASION_Construct( );

		// Initialize the join queue module.
		JOINQUEUE_Construct( );

		// Initialize the announcer info.
		ANNOUNCER_Construct( );
		ANNOUNCER_ParseAnnouncerInfo( );

		// Initialize the campaign module.
		CAMPAIGN_Construct( );
		CAMPAIGN_ParseCampaignInfo( );

		// [BB] Parse the GAMEMODE lump.
		GAMEMODE_ParseGameModeInfo( );

		// [RH] Initialize localizable strings.
		GStrings.LoadStrings (false);

		V_InitFontColors ();

		// [TP] Parse VOTEINFO lumps
		CALLVOTE_ReadVoteInfo( );

		// [RH] Moved these up here so that we can do most of our
		//		startup output in a fullscreen console.

		// [BB] Zandronum handles chat differently.
		//CT_Init ();

		if (!restart)
		{
			Printf ("I_Init: Setting up machine state.\n");
			I_Init ();
			// [Kaori-Chani] The time base is up, so the first wait has somewhere to report to.
			TIC_WaitPathReport = D_ReportTicWaitPath;
			Printf ("I_CreateRenderer: Start the graphics device.\n");
			I_CreateRenderer();
		}

		// Server doesn't need video.
		if ( NETWORK_GetState( ) != NETSTATE_SERVER )
		{
			Printf ("V_Init: allocate screen.\n");
			V_Init (!!restart);
		}
		// [BB] We still need to initialize the palette for the ACS
		// function CreateTranslation.
		else
			InitPalette ();

		// Base systems have been inited; enable cvar callbacks
		FBaseCVar::EnableCallbacks ();

		// [BB] Make sure that the callback of cooperative is first called after the ones of deathmatch and teamgame.
		cooperative.Callback();

		// [RC] Start the G15 LCD module here.
		G15_Construct ();

		Printf ("S_Init: Setting up sound.\n");
		S_Init ();

		Printf ("ST_Init: Init startup screen.\n");
		if (!restart)
		{
			StartScreen = FStartupScreen::CreateInstance (TexMan.GuesstimateNumTextures() + 5);
		}
		else
		{
			StartScreen = new FStartupScreen(0);
		}

		ParseCompatibility();

		CheckCmdLine();

		// [RH] Load sound environments
		S_ParseReverbDef ();

		// [RH] Parse any SNDINFO lumps
		Printf ("S_InitData: Load sound definitions.\n");
		S_InitData ();

		// [RH] Parse through all loaded mapinfo lumps
		Printf ("G_ParseMapInfo: Load map definitions.\n");
		G_ParseMapInfo (iwad_info->MapInfo);
		ReadStatistics();

		// MUSINFO must be parsed after MAPINFO
		S_ParseMusInfo();

		// [BL] Load SectInfo
		SECTINFO_Load();

		Printf ("Texman.Init: Init texture manager.\n");
		TexMan.Init();
		C_InitConback();

		// [CW] Parse any TEAMINFO lumps.
		Printf ("ParseTeamInfo: Load team definitions.\n");
		//TeamLibrary.ParseTeamInfo ();
		// [BB] At the moment Skulltag still doesn't use the new ZDoom TeamLibrary class.
		TEAMINFO_Init ();

		// [Doruk-Aksoy] The standard tables and TRNSLATE's named ones come before the actors, whose Translation can name them (uzdoom@a505e910).
		R_InitTranslationTables ();
		R_ParseTrnslate ();

		FActorInfo::StaticInit ();

		// [GRB] Initialize player class list
		SetupPlayerClasses ();


		// [RH] Load custom key and weapon settings from WADs
		D_LoadWadSettings ();

		// [GRB] Check if someone used clearplayerclasses but not addplayerclass
		if (PlayerClasses.Size () == 0)
		{
			I_FatalError ("No player classes defined");
		}

		StartScreen->Progress ();

		Printf ("R_Init: Init %s refresh subsystem.\n", gameinfo.ConfigName.GetChars());
		StartScreen->LoadingStatus ("Loading graphics", 0x3f);
		R_Init ();

		Printf ("DecalLibrary: Load decals.\n");
		DecalLibrary.ReadAllDecals ();

		// [Doruk-Aksoy] uzdoom@2fe0a7c60: the sound table before any DeHackEd patch, to tell whether the patches added sounds.
		const unsigned numBaseSounds = S_sfx.Size ();

		// [RH] Add any .deh and .bex files on the command line.
		// If there are none, try adding any in the config file.
		// Note that the command line overrides defaults from the config.

		if ((ConsiderPatches("-deh") | ConsiderPatches("-bex")) == 0 &&
			gameinfo.gametype == GAME_Doom && GameConfig->SetSection ("Doom.DefaultDehacked"))
		{
			const char *key;
			const char *value;

			while (GameConfig->NextInSection (key, value))
			{
				if (stricmp (key, "Path") == 0 && FileExists (value))
				{
					Printf ("Applying patch %s\n", value);
					D_LoadDehFile(value);
				}
			}
		}

		// Load embedded Dehacked patches
		D_LoadDehLumps();

		// Create replacements for dehacked pickups
		FinishDehPatch();

		// [Doruk-Aksoy] DSDHacked sounds would be lost to a map-local SNDINFO's reparse, so that is locked out.
		if (S_sfx.Size () > numBaseSounds)
			S_LockLocalSndinfo ();

		// [rc4l] uzdoom@15dbbc913 -- seed the map from MAPINFO first, then let DECORATE's numbers
		// overwrite it. That order is what makes a DECORATE doomed number win.
		InitActorNumsFromMapinfo();
		InitSpawnablesFromMapinfo();
		FActorInfo::StaticSetActorNums ();

		// [TP] Init preferred weapon order
		PWO_Init();

		// [AK] Initialize the medal definitions.
		MEDAL_Construct( );

		/* [BB] Zandronum uses different bot code.
		//Added by MC:
		bglobal.getspawned.Clear();
		argcount = Args->CheckParmList("-bots", &args);
		for (p = 0; p < argcount; ++p)
		{
			bglobal.getspawned.Push(args[p]);
		}
		bglobal.spawn_tries = 0;
		bglobal.wanted_botnum = bglobal.getspawned.Size();
		*/

		// [BC] Server doesn't use any status bar stuff.
		// [BC] Now that all the skins have been loaded, parse the bot info.
		// [TP] This needs to be done before the menus are initialized.
		BOTS_Construct( );
		BOTS_ParseBotInfo( );
		GameConfig->ReadRevealedBotsAndSkins( );

		Printf ("M_Init: Init menus.\n");
		M_Init ();

		// [rc4l] Config (cl_crashreports) is loaded: bring crash reporting up with consent = the
		// setting. Auto-send/opt-out, no prompt -- runs on dedicated servers too (this is in the
		// shared D_DoomMain init path, not a client-only branch).
		ZX_CrashReportCheckPreviousCrash ();

		// [rc4l] The background auto-update check is NOT started here -- doing so during the heavy
		// first-launch init raced and crashed. zx::updater::Tick() (in D_DoomLoop) fires it a short
		// delay into the main loop instead, when the engine is idle at the title screen.

		Printf ("P_Init: Init Playloop state.\n");
		StartScreen->LoadingStatus ("Init game engine", 0x3f);
		AM_StaticInit();
		P_Init ();

		P_SetupWeapons_ntohton();

		//SBarInfo support.
		SBarInfo::Load();
		zx::id24sbardef::Load(); // [Doruk-Aksoy] ID24 SBARDEF, drawn by a status bar of its own
		HUD_InitHud();

		// [AK] Parse any SCORINFO lumps.
		SCOREBOARD_Construct( );

		// [RH] User-configurable startup strings. Because BOOM does.
		static const char *startupString[5] = {
			"STARTUP1", "STARTUP2", "STARTUP3", "STARTUP4", "STARTUP5"
		};
		for (p = 0; p < 5; ++p)
		{
			const char *str = GStrings[startupString[p]];
			if (str != NULL && str[0] != '\0')
			{
				Printf ("%s\n", str);
			}
		}

		if (!restart)
		{
			Printf ("D_CheckNetGame: Checking network game status.\n");
			StartScreen->LoadingStatus ("Checking network game status.", 0x3f);
			D_CheckNetGame ();
		}
		else
		{
			// [Doruk-Aksoy] The class numbers are the last files' own, so the player's is looked up by name again (features/playerclass-fallback).
			for (int i = 0; i < MAXPLAYERS; ++i)
				players[i].CurrentPlayerClass = 0;
			D_SetupUserInfo ();
		}

		// [BC] 
		Printf( "Initializing network subsystem.\n" );
		if ( Args->CheckParm( "-host" ))
			SERVER_Construct( );
		else
		{
			CLIENT_Construct( );
			CLIENT_PREDICT_Construct( );
			CLIENTSTATISTICS_Construct( );
		}

		// [BB]
		DATABASE_Construct( );

		// [BC] Initialize the browser module.
		// [rc4l] ONCE PER PROCESS, not once per restart. wad_reload restarts the engine in place by
		// throwing CRestartException, and this ran again on the way back through: it re-Init'd both
		// UDP buffers over live ones and cleared the entire server list. So joining a server that
		// needed different files, the one case where a restart is not the player's own idea, emptied
		// the browser. The session had already had its one automatic sweep, so the list then stayed
		// empty until REFRESH was pressed. That is the "the server I just clicked vanished" report.
		//
		// Nothing this sets up depends on which WADs are loaded, so there is nothing to redo.
		if ( !restart )
			BROWSER_Construct( );

		// [rc4l] The catalogue is read HERE rather than when somebody opens the host screen, so an
		// entry that could not be used is reported while the console is still on screen. Cheap: a
		// handful of small files. Re-read after a restart because a wad_reload may have been the
		// thing that changed what is on disk.
		zx::CatalogueCheckAtStartup( );

		// [RH] Lock any cvars that should be locked now that we're
		// about to begin the game.
		FBaseCVar::EnableNoSet ();

		delete iwad_man;	// now we won't need this anymore
		// [rc4l] ...and the restart path comes back around to the `if (iwad_man == NULL)` test
		// above, so the pointer has to say it is gone. Leaving it dangling meant a restart
		// (wad_reload, hosting from the catalogue, joining a server) ran FindIWAD against freed
		// memory: the tables read back as garbage sizes and the first name it touched was not a
		// string any more. That is the crash on the second trip through D_DoomMain.
		iwad_man = NULL;

		// [RH] Run any saved commands from the command line or autoexec.cfg now.
		gamestate = GS_FULLCONSOLE;
		Net_NewMakeTic ();
		DThinker::RunThinkers ();
		gamestate = GS_STARTUP;

		if (!restart)
		{
			// Server doesn't record/play demos, etc.
			if ( NETWORK_GetState( ) != NETSTATE_SERVER )
			{
				// Make sure that if we're using the -record parameter to record a client demo, we
				// also don't record a regular demo.
				if ( NETWORK_GetState( ) != NETSTATE_CLIENT )
				{
					// start the apropriate game based on parms
					v = Args->CheckValue ("-record");

					if (v)
					{
						G_RecordDemo (v);
						autostart = true;
					}
				}

				delete StartScreen;
				StartScreen = NULL;
				S_Sound (CHAN_BODY, "misc/startupdone", 1, ATTN_NONE);

				if (Args->CheckParm("-norun"))
				{
					throw CNoRunExit();
				}

				Printf ("V_Init2: Open the game window.\n");
				zx::startup::End ();
				V_Init2();
				UpdateJoystickMenu(NULL);
				if (autostart)
					Printf ("G_InitNew: Load the first map.\n");
				D_ShowStartupConsole ();

				v = Args->CheckValue ("-loadgame");
				if (v)
				{
					FString file(v);
					FixPathSeperator (file);
					DefaultExtension (file, ".zds");
					G_LoadGame (file);
				}

				v = Args->CheckValue("-playdemo");
				if (v != NULL)
				{
					singledemo = true;				// quit after one demo
					G_DeferedPlayDemo (v);
					D_DoomLoop ();	// never returns
				}

				v = Args->CheckValue ("-timedemo");
				if (v)
				{
					G_TimeDemo (v);
					D_DoomLoop ();	// never returns
				}

			}
			// [BC] The server still needs to delete the start screen.
			else
			{
				delete ( StartScreen );
				StartScreen = NULL;
			}
			if (gameaction != ga_loadgame && gameaction != ga_loadgamehidecon)
			{
				// [AK] Check if the map rotation can be used.
				const bool useMapRotation = ((sv_maprotation) && (MAPROTATION_GetNumEntries() > 0));

				if ( NETWORK_GetState( ) == NETSTATE_SERVER )
				{
					G_NewInit( );

					// Check if we have map rotation setup. If we do, use the first map there --
					// [rc4l] or the one that was asked for, when the rotation holds it.
					if ( useMapRotation )
						MAPROTATION_StartNewGame( startmap );
					else
						G_InitNew( startmap, false );
				}
				else
				{
					if (autostart)// || ( NETWORK_GetState( ) != NETSTATE_SINGLE ))
					{
						// Do not do any screenwipes when autostarting a game.
						if (!Args->CheckParm("-warpwipe"))
						{
							NoWipe = TICRATE;
						}
						CheckWarpTransMap (startmap, true);
						if (demorecording)
							G_BeginRecording (startmap);
						// [AK] Use a map from the map rotation if it should be used.
						if ((NETWORK_GetState() != NETSTATE_CLIENT) && (useMapRotation))
							MAPROTATION_StartNewGame( startmap );
						else
							G_InitNew (startmap, false);
					if (StoredWarp.IsNotEmpty())
					{
						AddCommandString(StoredWarp.LockBuffer());
						StoredWarp = NULL;
					}
					}
					else if ( NETWORK_GetState( ) != NETSTATE_CLIENT )
					{
						D_StartTitle ();				// start up intro loop
					}
				}
			}
			else if (demorecording)
			{
				G_BeginRecording (NULL);
			}
						
			atterm (D_QuitNetGame);		// killough
		}
		// [BB] The server doesn't need any of this to restart.
		else if ( NETWORK_GetState( ) != NETSTATE_SERVER )
		{
			// let the renderer reinitialize some stuff if needed
			screen->GameRestart();
			// These calls from inside V_Init2 are still necessary
			C_NewModeAdjust();
			M_InitVideoModesMenu();
			// [rc4l] wad_reload can request booting straight into a map instead of the title screen.
			// If the map isn't present in the new WAD set, fall back to the title rather than dying.
			if ( StoredReloadMap.IsNotEmpty() )
			{
				FString map = StoredReloadMap;
				StoredReloadMap = "";
				if ( Wads.CheckNumForName( map.GetChars() ) != -1 )
					G_InitNew( map.GetChars(), false );
				else
				{
					Printf( TEXTCOLOR_RED "wad_reload: map '%s' not found in the new WAD set; staying at the title.\n", map.GetChars() );
					D_StartTitle ();
				}
			}
			else
			{
				D_StartTitle ();			// start up intro loop
			}
			setmodeneeded = false;			// This may be set to true here, but isn't needed for a restart
		}
		// [BB] .. but the server needs to load the new startmap.
		else
		{
			G_InitNew( startmap, false );
		}
		// [rc4l] A restart makes a startup screen as a first boot does, but only a first boot's is deleted above.
		if ( restart )
		{
			delete StartScreen;
			StartScreen = NULL;
		}

		// Client mode starts off in the full console!
		if ( NETWORK_GetState( ) == NETSTATE_CLIENT )
			gameaction = ga_fullconsole;

		// [BC] If we specified -private, make sv_fua_serverregistry_announce false.
		if ( Args->CheckParm( "-private" ))
			sv_fua_serverregistry_announce = false;

		// [BC] Potentially send an update to the server registry.
		if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		{
			SERVER_SERVERREGISTRY_Tick( );
			SERVER_SERVERREGISTRY_Broadcast( );
		}

		// [BC] Little hack for +addbot.
		for ( LONG lIdx = 0; lIdx < ( Args->NumArgs( ) - 1 ); lIdx++ )
		{
			if ( stricmp( Args->GetArg( lIdx ), "+addbot" ) == 0 )
			{
				char	szString[128];

				sprintf( szString, "addbot %s", Args->GetArg( lIdx + 1 ));
				AddCommandString( szString );
			}
		}

		try
		{
			D_DoomLoop ();		// never returns
		}
		catch (CRestartException &)
		{
			// Music and sound should be stopped first
			S_StopMusic(true);
			S_StopAllChannels ();

			M_ClearMenus();					// close menu if open
			F_EndFinale();					// If an intermission is active, end it now

			// clean up game state
			ST_Clear();
			D_ErrorCleanup ();
			P_FreeLevelData();
			P_FreeExtraLevelData();

			C_RestoreProtectedCVars();		// [MobiusU9B] A server's script changes to engine cvars end at a hop, as the save before it used to do.
			M_SaveDefaults(NULL);			// save config before the restart

			// delete all data that cannot be left until reinitialization
			V_ClearFonts();					// must clear global font pointers
			R_DeinitTranslationTables();	// some tables are initialized from outside the translation code.
			gameinfo.~gameinfo_t();
			new (&gameinfo) gameinfo_t;		// Reset gameinfo
			S_Shutdown();					// free all channels and delete playlist
			C_ClearAliases();				// CCMDs won't be reinitialized so these need to be deleted here
			DestroyCVarsFlagged(CVAR_MOD);	// Delete any cvar left by mods

			// [BB]
			NETWORK_Destruct();
			SCOREBOARD_Destruct();			// [AK] Clear everything from the scoreboard.

			GC::FullGC();					// perform one final garbage collection before deleting the class data
			zx::effects::Forget();			// [Doruk-Aksoy] FUA_EFFECT's verdicts, whose classes ClearRuntimeData frees
			zx::netsnapshot::ForgetClassData();	// [Doruk-Aksoy] the snapshot code's verdicts by class and frame, freed with them
			DEH_ClearDsdTables();			// [Doruk-Aksoy] DSDHacked's classes and frames, which the next line frees
			PClass::ClearRuntimeData();		// clear all runtime generated class data
			restart++;
		}
	}
	while (1);
}

//==========================================================================
//
// restart the game
//
//==========================================================================

UNSAFE_CCMD(restart)
{
	// remove command line args that would get in the way during restart
	Args->RemoveArgs("-iwad");
	Args->RemoveArgs("-deh");
	Args->RemoveArgs("-bex");
	Args->RemoveArgs("-playdemo");
	Args->RemoveArgs("-file");
	Args->RemoveArgs("-altdeath");
	Args->RemoveArgs("-deathmatch");
	Args->RemoveArgs("-skill");
	Args->RemoveArgs("-savedir");
	Args->RemoveArgs("-xlat");
	Args->RemoveArgs("-oldsprites");
	// [BB]
	Args->RemoveArgs("-connect");
	Args->RemoveArgs("-joinlink");

	if (argv.argc() > 1)
	{
		for(int i=1;i<argv.argc(); i++)
		{
			Args->AppendArg(argv[i]);
		}
	}

	// initiate the restart
	// [rc4l] Deferred for the same reason as wad_reload: a console command can be dispatched from
	// inside the Cocoa event pump, and the throw must not unwind through Objective-C frames.
	D_RequestRestart();
}

//==========================================================================
//
// FStartupScreen Constructor
//
//==========================================================================

FStartupScreen::FStartupScreen(int max_progress)
{
	MaxPos = max_progress;
	CurPos = 0;
	NotchPos = 0;
}

//==========================================================================
//
// FStartupScreen Destructor
//
//==========================================================================

FStartupScreen::~FStartupScreen()
{
}

//==========================================================================
//
// FStartupScreen :: LoadingStatus
//
// Used by Heretic for the Loading Status "window."
//
//==========================================================================

void FStartupScreen::LoadingStatus(const char *message, int colors)
{
}

//==========================================================================
//
// FStartupScreen :: AppendStatusLine
//
// Used by Heretic for the "status line" at the bottom of the screen.
//
//==========================================================================

void FStartupScreen::AppendStatusLine(const char *status)
{
}


void FStartupScreen::Progress(void) {}
void FStartupScreen::NetInit(char const *,int) {}
void FStartupScreen::NetProgress(int) {}
void FStartupScreen::NetMessage(char const *,...) {}
void FStartupScreen::NetDone(void) {}
bool FStartupScreen::NetLoop(bool (*)(void *),void *) { return false; }


