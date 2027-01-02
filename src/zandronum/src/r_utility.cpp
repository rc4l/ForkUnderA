//-----------------------------------------------------------------------------
//
// Copyright 1993-1996 id Software
// Copyright 1994-1996 Raven Software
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
//		Rendering main loop and setup functions,
//		 utility functions (BSP, geometry, trigonometry).
//		See tables.c, too.
//
//-----------------------------------------------------------------------------

// HEADER FILES ------------------------------------------------------------

#include <stdlib.h>
#include "features/handoff/gamethread.h"   // [rc4l] TicInFlight
#include "features/handoff/effects.h"   // [rc4l] QueuedForHandoff
#include <math.h>
#include <cstdint>   // [Doruk-Aksoy] int64_t
#include <vector>

#include "templates.h"
#include "doomdef.h"
#include "d_net.h"
#include "doomstat.h"
#include "m_random.h"
#include "m_bbox.h"
#include "p_local.h"
#include "r_sky.h"
#include "st_stuff.h"
#include "c_cvars.h"
#include "c_dispatch.h"
#include "v_video.h"
#include "stats.h"
#include "i_video.h"
#include "i_system.h"
#include "a_sharedglobal.h"
#include "r_data/r_translate.h"
#include "p_3dmidtex.h"
#include "r_data/r_interpolate.h"
#include "features/gamecopy/gamecopy.h"   // [rc4l] BlendMap
#include "features/gamecopy/players.h"    // [rc4l] the records a view is set up from
#include "features/own-eye/owneye.h"   // [Doruk-Aksoy] the local player's view ahead of their tic's end
#include "features/gamecopy/xfloors.h"    // [rc4l] the copied light lists and height transfers
#include "features/gamecopy/level.h"      // [rc4l] the copied level flags a view is held by
#include "v_palette.h"
#include "c_console.h"   // [rc4l] C_ShouldForceInterpolation
#include "features/fixed64/computation/finetable_compute.h"
#include "features/fixed64/computation/angle_interp_compute.h"
#include "po_man.h"
#include "p_effect.h"
#include "st_start.h"
#include "v_font.h"
#include "r_renderer.h"
#include "r_data/colormaps.h"
#include "farchive.h"
// [BB] New #includes.
#include "sv_commands.h"
#include "cl_main.h"
#include "cl_demo.h"
#include "g_game.h"
#include "features/bspgrid/bspgrid.h"   // [Doruk-Aksoy] where a subsector walk starts
#include "features/frame/computation/frameclock_compute.h"   // [Doruk-Aksoy] ComputePinnedTicFrac
#include "features/viewsetup/computation/viewsetup_compute.h"   // [Doruk-Aksoy] the view angles
#include "features/viewsetup/viewsetup.h"   // [Doruk-Aksoy] the main view a +CAMFOLLOWSPLAYER camera takes
#include "features/telemetry/telemetry.h"   // [Doruk-Aksoy] startup step timing
#include "features/portals/computation/portalcross_compute.h"   // [Doruk-Aksoy] ComputeUnitsToRaw
#include "features/portals/computation/portalviewpath_compute.h"   // [Doruk-Aksoy] the view through line portals
#include "features/reverse-gravity/reversegravity.h"   // [MGOOOOOO] FlipRoll, a reversed camera's upside-down view
EXTERN_CVAR(Int, fua_debug_ticfrac)
EXTERN_CVAR(Int, fua_debug_viewyaw)
EXTERN_CVAR(Int, fua_debug_viewdx)
EXTERN_CVAR(Int, fua_debug_viewdy)


// EXTERNAL DATA DECLARATIONS ----------------------------------------------

extern bool DrawFSHUD;		// [RH] Defined in d_main.cpp
EXTERN_CVAR (Bool, cl_capfps)

extern lighttable_t*	fixedcolormap;
extern FSpecialColormap*realfixedcolormap;

// TYPES -------------------------------------------------------------------

struct InterpolationViewer
{
	unsigned int ViewId;	// [rc4l] the camera's render copy id, which no later actor reuses
	int otic;
	fixed_t oviewx, oviewy, oviewz;
	fixed_t nviewx, nviewy, nviewz;
	int oviewpitch, nviewpitch;
	angle_t oviewangle, nviewangle;
	zx::viewsetup::ViewAngleSet oviewoffset, nviewoffset;	// [Doruk-Aksoy] the camera's view angles (A_SetViewAngle and the rest)
};

// PRIVATE DATA DECLARATIONS -----------------------------------------------
static TArray<InterpolationViewer> PastViewers;
bool r_liveInterpolated;   // [rc4l] the last R_SetupFrame moved the live game, which EndViewpoint puts back
static FCRandom rr_torchflicker ("TorchFlicker");   // [rc4l] rr_: streams only the renderer draws from, never the game
static FRandom rr_hom;
static bool NoInterpolateView;
// [Doruk-Aksoy] features/portals: the line portals the camera named by id went through since its last view.
static zx::portaltable::PortalViewPath g_viewPath;
static unsigned int g_viewPathId;
// [Doruk-Aksoy] features/portals: the portal the last frame's chase view stood past, NULL none.
static const line_t *g_chasePortal;
static bool g_viewCrossing;

// PUBLIC DATA DEFINITIONS -------------------------------------------------

CVAR (Bool, r_deathcamera, false, CVAR_ARCHIVE)
CVAR (Int, r_clearbuffer, 0, 0)
CVAR (Bool, r_drawvoxels, true, 0)
CVAR (Bool, r_drawplayersprites, true, 0)	// [RH] Draw player sprites?
CUSTOM_CVAR(Float, r_quakeintensity, 1.0f, CVAR_ARCHIVE | CVAR_GLOBALCONFIG)
{
	if (self < 0.f) self = 0.f;
	else if (self > 1.f) self = 1.f;
}

DCanvas			*RenderTarget;		// [RH] canvas to render to

int 			viewwindowx;
int 			viewwindowy;

fixed_t 		viewx;
fixed_t 		viewy;
fixed_t 		viewz;
int				viewpitch;

extern "C" 
{
		int 	viewwidth;
		int 	viewheight;
		int		centerx;
		int		centery;
		int		centerxwide;
}

int				otic;

angle_t 		viewangle;
sector_t		*viewsector;

fixed_t 		viewcos, viewtancos;
fixed_t 		viewsin, viewtansin;

AActor			*camera;	// [RH] camera to draw from. doesn't have to be a player

fixed_t			r_TicFrac;			// [RH] Fractional tic to render
fixed_t			r_ActorFrac;		// [rc4l] the blend actors are drawn at this frame
DWORD			r_FrameTime;		// [RH] Time this frame started drawing (in ms)
FViewLens		r_viewLens = { 90.f, 4.f / 3.f, 1.f };
unsigned		r_frameSerial;
bool			r_NoInterpolate;
bool			r_showviewer;

angle_t			LocalViewAngle;
int				LocalViewPitch;
bool			LocalKeyboardTurner;

float			LastFOV;
float			WidescreenRatio;
int				setblocks;
int				extralight;
bool			setsizeneeded;
fixed_t			FocalTangent;

unsigned int	R_OldBlend = ~0;
int 			validcount = 1; 	// increment every time a check is made
int				FieldOfView = 2048;		// Fineangles in the SCREENWIDTH wide window

FCanvasTextureInfo *FCanvasTextureInfo::List;


// CODE --------------------------------------------------------------------
static void R_Shutdown ();

//==========================================================================
//
// SlopeDiv
//
// Utility function, called by R_PointToAngle.
//
//==========================================================================

angle_t SlopeDiv (unsigned int num, unsigned den)
{
	unsigned int ans;

	if (den < 512)
		return (ANG45 - 1); //tantoangle[SLOPERANGE]

	ans = (num << 3) / (den >> 8);

	return ans <= SLOPERANGE ? tantoangle[ans] : (ANG45 - 1);
}


//==========================================================================
//
// R_PointToAngle
//
// To get a global angle from cartesian coordinates, the coordinates are
// flipped until they are in the first octant of the coordinate system,
// then the y (<=x) is scaled and divided by x to get a tangent (slope)
// value which is looked up in the tantoangle[] table.
//
//==========================================================================

angle_t R_PointToAngle2 (fixed_t x1, fixed_t y1, fixed_t x, fixed_t y)
{
	x -= x1;
	y -= y1;

	if ((x | y) == 0)
	{
		return 0;
	}

	// We need to be aware of overflows here. If the values get larger than INT_MAX/4
	// this code won't work anymore.

	if (x < INT_MAX/4 && x > -INT_MAX/4 && y < INT_MAX/4 && y > -INT_MAX/4)
	{
		if (x >= 0)
		{
			if (y >= 0)
			{
				if (x > y)
				{ // octant 0
					return SlopeDiv((unsigned int)(y),(unsigned int)( x));
				}
				else
				{ // octant 1
					return ANG90 - 1 - SlopeDiv((unsigned int)(x),(unsigned int)( y));
				}
			}
			else // y < 0
			{
				y = -y;
				if (x > y)
				{ // octant 8
					return 0 - SlopeDiv((unsigned int)(y),(unsigned int)( x));
				}
				else
				{ // octant 7
					return ANG270 + SlopeDiv((unsigned int)(x),(unsigned int)( y));
				}
			}
		}
		else // x < 0
		{
			x = -x;
			if (y >= 0)
			{
				if (x > y)
				{ // octant 3
					return ANG180 - 1 - SlopeDiv((unsigned int)(y),(unsigned int)( x));
				}
				else
				{ // octant 2
					return ANG90 + SlopeDiv((unsigned int)(x),(unsigned int)( y));
				}
			}
			else // y < 0
			{
				y = -y;
				if (x > y)
				{ // octant 4
					return ANG180 + SlopeDiv((unsigned int)(y),(unsigned int)( x));
				}
				else
				{ // octant 5
					return ANG270 - 1 - SlopeDiv((unsigned int)(x),(unsigned int)( y));
				}
			}
		}
	}
	else
	{
		// we have to use the slower but more precise floating point atan2 function here.
		return xs_RoundToUInt(atan2(double(y), double(x)) * (ANGLE_180/M_PI));
	}
}

//==========================================================================
//
// R_InitPointToAngle
//
//==========================================================================

void R_InitPointToAngle (void)
{
	double f;
	int i;
//
// slope (tangent) to angle lookup
//
	for (i = 0; i <= SLOPERANGE; i++)
	{
		f = atan2 ((double)i, (double)SLOPERANGE) / (6.28318530718 /* 2*pi */);
		tantoangle[i] = (angle_t)(0xffffffff*f);
	}
}

//==========================================================================
//
// R_PointToDist2
//
// Returns the distance from (0,0) to some other point. In a
// floating point environment, we'd probably be better off using the
// Pythagorean Theorem to determine the result.
//
// killough 5/2/98: simplified
// [RH] Simplified further [sin (t + 90 deg) == cos (t)]
// Not used. Should it go away?
//
//==========================================================================

fixed_t R_PointToDist2 (fixed_t dx, fixed_t dy)
{
	dx = abs (dx);
	dy = abs (dy);

	if ((dx | dy) == 0)
	{
		return 0;
	}

	if (dy > dx)
	{
		swapvalues (dx, dy);
	}

	return FixedDiv (dx, finecosine[tantoangle[(int)(FixedDiv (dy, dx) >> DBITS)] >> ANGLETOFINESHIFT]);
}

//==========================================================================
//
// R_InitTables
//
//==========================================================================

void R_InitTables (void)
{
	int i;
	const double pimul = PI*2/FINEANGLES;

	// viewangle tangent table
	finetangent[0] = (fixed_t)(double(FRACUNIT)*tan ((0.5-FINEANGLES/4)*pimul)+0.5);
	for (i = 1; i < FINEANGLES/2; i++)
	{
		finetangent[i] = (fixed_t)(double(FRACUNIT)*tan ((i-FINEANGLES/4)*pimul)+0.5);
	}
	
	// finesine table
	// [Doruk-Aksoy] Each entry rounded and mirrored at whole steps (ComputeFineSineEntry): the old second quarter mirrored Doom's half-step table, so one index's sine and cosine sat a step apart and their pair was up to 0.04% short.
	for (i = 0; i < FINEANGLES; i++)
	{
		finesine[i] = fixed_t::FromRaw(zx::ComputeFineSineEntry(i, FINEANGLES));
	}
	// [rc4l] Size the wraparound copy off finesine's own element type, not angle_t. They were
	// the same width at 32-bit fixed_t; after widening to 64 bits a sizeof(angle_t) copy moved
	// only half the tail and zeroed finecosine across ~315-360 deg (the "forward = slide south"
	// bug). See features/fixed64/computation/finetable_compute.h.
	zx::FillFineSineWrap (finesine, FINEANGLES);
}

//==========================================================================
//
// R_SetFOV
//
// Changes the field of view in degrees
//
//==========================================================================

void R_SetFOV (float fov)
{
	if (fov < 5.f)
		fov = 5.f;
	else if (fov > 170.f)
		fov = 170.f;
	if (fov != LastFOV)
	{
		LastFOV = fov;
		FieldOfView = (int)(fov * (float)FINEANGLES / 360.f);
		setsizeneeded = true;
	}
}

//==========================================================================
//
// R_GetFOV
//
// Returns the current field of view in degrees
//
//==========================================================================

float R_GetFOV ()
{
	return LastFOV;
}

//==========================================================================
//
// R_SetViewSize
//
// Do not really change anything here, because it might be in the middle
// of a refresh. The change will take effect next refresh.
//
//==========================================================================

void R_SetViewSize (int blocks)
{
	setsizeneeded = true;
	setblocks = blocks;
}

//==========================================================================
//
// R_SetWindow
//
//==========================================================================

void R_SetWindow (int windowSize, int fullWidth, int fullHeight, int stHeight)
{
	float trueratio;

	if (windowSize >= 11)
	{
		viewwidth = fullWidth;
		freelookviewheight = viewheight = fullHeight;
	}
	else if (windowSize == 10)
	{
		viewwidth = fullWidth;
		viewheight = stHeight;
		freelookviewheight = fullHeight;
	}
	else
	{
		viewwidth = ((setblocks*fullWidth)/10) & (~15);
		viewheight = ((setblocks*stHeight)/10)&~7;
		freelookviewheight = ((setblocks*fullHeight)/10)&~7;
	}

	// If the screen is approximately 16:9 or 16:10, consider it widescreen.
	WidescreenRatio = ActiveRatio (fullWidth, fullHeight, &trueratio);

	DrawFSHUD = (windowSize == 11);
	
	// [RH] Sky height fix for screens not 200 (or 240) pixels tall
	R_InitSkyMap ();

	centery = viewheight/2;
	centerx = viewwidth/2;
	if (AspectTallerThanWide(WidescreenRatio))
	{
		centerxwide = centerx;
	}
	else
	{
		centerxwide = centerx * AspectMultiplier(WidescreenRatio) / 48;
	}


	int fov = FieldOfView;

	// For widescreen displays, increase the FOV so that the middle part of the
	// screen that would be visible on a 4:3 display has the requested FOV.
	if (centerxwide != centerx)
	{ // centerxwide is what centerx would be if the display was not widescreen
		fov = int(atan(double(centerx)*tan(double(fov)*M_PI/(FINEANGLES))/double(centerxwide))*(FINEANGLES)/M_PI);
		if (fov > 170*FINEANGLES/360)
			fov = 170*FINEANGLES/360;
	}

	FocalTangent = finetangent[FINEANGLES/4+fov/2];
	Renderer->SetWindow(windowSize, fullWidth, fullHeight, stHeight, trueratio);
}

//==========================================================================
//
// R_ExecuteSetViewSize
//
//==========================================================================

void R_ExecuteSetViewSize ()
{
	setsizeneeded = false;
	V_SetBorderNeedRefresh();

	R_SetWindow (setblocks, SCREENWIDTH, SCREENHEIGHT, ST_Y);

	// Handle resize, e.g. smaller view windows with border and/or status bar.
	viewwindowx = (screen->GetWidth() - viewwidth) >> 1;

	// Same with base row offset.
	viewwindowy = (viewwidth == screen->GetWidth()) ? 0 : (ST_Y - viewheight) >> 1;
}

//==========================================================================
//
// CVAR screenblocks
//
// Selects the size of the visible window
//
//==========================================================================

// [BB] Zandronum uses 11 instead of 10 as default value.
CUSTOM_CVAR (Int, screenblocks, 11, CVAR_ARCHIVE)
{
	if (self > 12)
		self = 12;
	else if (self < 3)
		self = 3;
	else
		R_SetViewSize (self);
}

//==========================================================================
//
// R_PointInSubsector
//
//==========================================================================

subsector_t *R_PointInSubsector (fixed_t x, fixed_t y)
{
	node_t *node;
	int side;

	// single subsector is a special case
	if (numnodes == 0)
		return subsectors;

	// [Doruk-Aksoy] features/bspgrid: from the deepest node every point of this one's grid cell reaches the same way, on a compact copy of the tree, which lands on the same subsector.
	if (subsector_t *fuaSub = zx::bspgrid::RenderSubsector (x, y))
		return fuaSub;
	node = nodes + numnodes - 1;

	do
	{
		side = R_PointOnSide (x, y, node);
		node = (node_t *)node->children[side];
	}
	while (!((size_t)node & 1));
		
	return (subsector_t *)((BYTE *)node - 1);
}

//==========================================================================
//
// R_Init
//
//==========================================================================

void R_Init ()
{
	ZX_ZONE("load/startup_render");   // [Doruk-Aksoy] The renderer's data set up, fonts included.
	atterm (R_Shutdown);

	StartScreen->Progress();
	V_InitFonts();
	StartScreen->Progress();
	// Colormap init moved back to InitPalette()
	//R_InitColormaps ();
	//StartScreen->Progress();

	R_InitPointToAngle ();
	R_InitTables ();
	// [Doruk-Aksoy] R_InitTranslationTables runs before the actors now, in D_DoomMain, so DECORATE can name TRNSLATE's translations.
	R_SetViewSize (screenblocks);
	Renderer->Init();
}

//==========================================================================
//
// R_Shutdown
//
//==========================================================================

static void R_Shutdown ()
{
	R_DeinitTranslationTables();
	R_DeinitColormaps ();
	FCanvasTextureInfo::EmptyList();
}

//==========================================================================
//
// R_InterpolateView
//
//==========================================================================

//CVAR (Int, tf, 0, 0)
EXTERN_CVAR (Bool, cl_noprediction)

// [rc4l] features/gamecopy: from the camera's and its player's records, cam the camera's record and camIndex its index.
static void R_InterpolateView (const zx::gamecopy::PlayerRecord *player, const zx::gamecopy::ActorRecord *cam, int camIndex, fixed_t frac, InterpolationViewer *iview, const zx::owneye::View *own)
{
//	frac = tf;
	if (NoInterpolateView)
	{
		NoInterpolateView = false;
		iview->oviewx = iview->nviewx;
		iview->oviewy = iview->nviewy;
		iview->oviewz = iview->nviewz;
		iview->oviewpitch = iview->nviewpitch;
		iview->oviewangle = iview->nviewangle;
		iview->oviewoffset = iview->nviewoffset;
		g_viewPath.Clear ();
	}
	// [Doruk-Aksoy] features/portals: a view that went through line portals follows them, both its ends carried to the side it is on now.
	fixed_t oldz = iview->oviewz, newz = iview->nviewz;
	angle_t oldangle = iview->oviewangle, newangle = iview->nviewangle;
	g_viewCrossing = false;
	static const std::vector<zx::portaltable::PortalViewCrossing> noCrossings;
	const std::vector<zx::portaltable::PortalViewCrossing> &crossings = iview->ViewId == g_viewPathId ? g_viewPath.Show () : noCrossings;
	if (!crossings.empty ())
	{
		const zx::portaltable::PortalViewSpan span = zx::portaltable::ComputePortalViewSpan (FIXED2DBL (iview->oviewx), FIXED2DBL (iview->oviewy),
			FIXED2DBL (iview->nviewx), FIXED2DBL (iview->nviewy), crossings, FIXED2DBL (frac));
		viewx = fixed_t::FromRaw (zx::portaltable::ComputeUnitsToRaw (span.x));
		viewy = fixed_t::FromRaw (zx::portaltable::ComputeUnitsToRaw (span.y));
		oldz += fixed_t::FromRaw (zx::portaltable::ComputeUnitsToRaw (span.oldDz));
		newz += fixed_t::FromRaw (zx::portaltable::ComputeUnitsToRaw (span.newDz));
		oldangle += span.oldTurn;
		newangle += span.newTurn;
		g_viewCrossing = true;
	}
	else
	{
		viewx = iview->oviewx + FixedMul (frac, iview->nviewx - iview->oviewx);
		viewy = iview->oviewy + FixedMul (frac, iview->nviewy - iview->oviewy);
	}
	viewz = oldz + FixedMul (frac, newz - oldz);
	const zx::gamecopy::ActorRecord *body = player != NULL ? zx::gamecopy::Record(player->mo) : NULL;
	if (player != NULL &&
		!(player->cheats & CF_INTERPVIEW) &&
		player->number == consoleplayer &&
		camIndex == player->mo &&
		!demoplayback &&
		iview->nviewx == cam->x &&
		iview->nviewy == cam->y &&
		!(player->cheats & (CF_TOTALLYFROZEN|CF_FROZEN)) &&
		player->playerstate == PST_LIVE &&
		body != NULL && body->reactiontime == 0 &&
		!NoInterpolateView &&
		!paused &&
		( NETWORK_GetState( ) != NETSTATE_CLIENT || !cl_noprediction) &&
		!LocalKeyboardTurner &&
		// [Leo] Zandronum-specific checks
		( CLIENT_GetServerLagging( ) == false ) &&
		( CLIENT_GetClientLagging( ) == false ) &&
		( CLIENTDEMO_IsPlaying( ) == false ) &&
		// [rc4l] features/gamecopy: the level as the copy holds it, since a tic on its own thread may be changing the live one.
		!zx::gamecopy::Level().endLevelDelay &&
		( ~zx::gamecopy::Level().flags2 & LEVEL2_FROZEN || player->timefreezer != 0 ))
	{
		// [rc4l] features/handoff: beside a running tic the copy is a tic behind, so the turn of the ticcmds built since it was taken is added, or the view would snap back each tic.
		int pendingYaw = 0, pendingPitch = 0;
		// [Doruk-Aksoy] features/own-eye: a view taken from that tic's own move has its turn in it.
		if (zx::handoff::TicInFlight ()) Net_PendingLocalTurn (own != NULL ? own->turnsFrom : zx::gamecopy::CopyTic (), pendingYaw, pendingPitch);
		viewangle = newangle + (LocalViewAngle & 0xFFFF0000) + pendingYaw;

		fixed_t delta = player->centering ? 0 : -(signed)(LocalViewPitch & 0xFFFF0000) - pendingPitch;
		// [MGOOOOOO] features/reverse-gravity: a reversed body's limits turn over, its own down keeping the down limit.
		const zx::gamecopy::ActorRecord *const body = zx::gamecopy::Record(player->mo);
		const zx::reversegravity::PitchRange limits = zx::reversegravity::ComputePitchRange(body != NULL && body->reversed, player->MinPitch, player->MaxPitch);

		viewpitch = iview->nviewpitch;
		if (delta > 0)
		{
			// Avoid overflowing viewpitch (can happen when a netgame is stalled)
			if (viewpitch > INT_MAX - delta)
			{
				viewpitch = (int)limits.most;
			}
			else
			{
				viewpitch = (int)(MIN(viewpitch + delta, (int)limits.most));
			}
		}
		else if (delta < 0)
		{
			// Avoid overflowing viewpitch (can happen when a netgame is stalled)
			if (viewpitch < INT_MIN - delta)
			{
				viewpitch = (int)limits.least;
			}
			else
			{
				viewpitch = (int)(MAX(viewpitch + delta, (int)limits.least));
			}
		}
	}
	else
	{
		viewpitch = (int)(iview->oviewpitch + FixedMul (frac, iview->nviewpitch - iview->oviewpitch));
		// [rc4l] The angle delta is an unsigned 32-bit difference that must be read back as a
		// signed int32 before the now-64-bit FixedMul, or a right turn (huge unsigned delta)
		// zero-extends and the view overshoots -- the "+right spins faster than +left" bug.
		// See features/fixed64/computation/angle_interp_compute.h.
		viewangle = zx::InterpolateAngleBAM (oldangle, newangle, (int64_t)(frac));
	}
	
	if (own != NULL) zx::owneye::TurnRiders (viewangle);	// [Doruk-Aksoy] before what only the view turns by
	
	// [Doruk-Aksoy] uzdoom@9f9c1eb18a: then the view angles, turning between tics for a camera that is no player or one whose action asked to.
	const zx::viewsetup::ViewAngleSet offset = zx::viewsetup::ComputeViewAngleOffset(iview->oviewoffset, iview->nviewoffset, cam->absViewAngles,
		player == NULL || (player->cheats & CF_INTERPVIEWANGLES), (int64_t)(frac));
	viewangle += offset.yaw;
	viewpitch += (int)offset.pitch;
	viewroll += offset.roll;

	// Due to interpolation this is not necessarily the same as the sector the camera is in.
	viewsector = R_PointInSubsector(viewx, viewy)->sector;
}

//==========================================================================
//
// R_ResetViewInterpolation
//
//==========================================================================

void R_ResetViewInterpolation ()
{
	// [Doruk-Aksoy] features/own-eye: the local player's own move made it, so it goes with their eye.
	if (zx::owneye::KeepReset ()) return;
	// [rc4l] features/handoff: the view's interpolation is the main thread's, so a tic on its own thread resets it in the handoff.
	if (zx::handoff::QueuedForHandoff ({ [](intptr_t, intptr_t) { R_ResetViewInterpolation (); }, 0, 0 })) return;
	NoInterpolateView = true;
	zx::owneye::NoteReset ();
}

void R_AddViewCrossing (unsigned int id, const zx::portaltable::PortalViewCrossing &crossing)
{
	// [Doruk-Aksoy] Made by the local player's own move it goes with their eye (features/own-eye), and from a tic on its own thread it waits for the handoff.
	if (zx::owneye::KeepCrossing (id, crossing)) return;
	if (zx::handoff::Deferring ()) { zx::handoff::RunOrQueueFor ([id, crossing]() { R_AddViewCrossing (id, crossing); }); return; }
	if (id == 0) return;
	if (id != g_viewPathId) g_viewPath.Clear ();
	g_viewPathId = id;
	g_viewPath.Add (crossing);
}

unsigned int R_CrossingViewer ()
{
	return g_viewCrossing ? g_viewPathId : 0;
}

//==========================================================================
//
// R_SetViewAngle
//
//==========================================================================

void R_SetViewAngle ()
{
	angle_t ang = viewangle >> ANGLETOFINESHIFT;

	viewsin = finesine[ang];
	viewcos = finecosine[ang];

	viewtansin = FixedMul (FocalTangent, viewsin);
	viewtancos = FixedMul (FocalTangent, viewcos);
}

//==========================================================================
//
// FindPastViewer
//
//==========================================================================

static InterpolationViewer *FindPastViewer (unsigned int actor)
{
	for (unsigned int i = 0; i < PastViewers.Size(); ++i)
	{
		if (PastViewers[i].ViewId == actor)
		{
			return &PastViewers[i];
		}
	}

	// Not found, so make a new one
	InterpolationViewer iview = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
	iview.ViewId = actor;
	iview.otic = -1;
	return &PastViewers[PastViewers.Push (iview)];
}

//==========================================================================
//
// R_FreePastViewers
//
//==========================================================================

void R_FreePastViewers ()
{
	PastViewers.Clear ();
}

//==========================================================================
//
// R_ClearPastViewer
//
// If the actor changed in a non-interpolatable way, remove it.
//
//==========================================================================

void R_ClearPastViewer (AActor *actor)
{
	// [rc4l] features/handoff: a tic on its own thread forgets the camera's past views in the handoff, by the actor's id.
	if (zx::handoff::QueuedForHandoff ({ [](intptr_t a, intptr_t) { R_ClearPastViewerId ((unsigned int)a); }, intptr_t (actor != NULL ? actor->rcSerial : 0u), 0 })) return;
	R_ClearPastViewerId (actor != NULL ? actor->rcSerial : 0u);
}

// [rc4l] R_ClearPastViewer by the render copy id of the camera.
void R_ClearPastViewerId (unsigned int id)
{
	for (unsigned int i = 0; i < PastViewers.Size(); ++i)
	{
		if (id != 0 && PastViewers[i].ViewId == id)
		{
			// Found it, so remove it.
			if (i == PastViewers.Size())
			{
				PastViewers.Delete (i);
			}
			else
			{
				PastViewers.Pop (PastViewers[i]);
			}
		}
	}
}

//==========================================================================
//
// R_SetupFrame
//
//==========================================================================

// [AK] We need chase_height to setup the free chasecam view.
EXTERN_CVAR(Float, chase_height)

// [rc4l] uzdoom@e29b8b209 -- takes an offset as well, for QF_WAVE
// [Doruk-Aksoy] uzdoom@62afe5f0a9's, in map units or degrees: a random spread of twice the intensity about the offset.
static double QuakePower(double factor, double intensity, double offset)
{
	const double randumb = (intensity == 0) ? 0.0 : rr_torchflicker.GenRand_Real2() * (intensity * 2) - intensity;
	return factor * (offset + randumb);
}

// [Doruk-Aksoy] The roll in degrees the last view's quakes turned it by (features/quake), which features/viewsetup adds to the camera's.
float viewquakeroll;
angle_t viewroll;	// [Doruk-Aksoy] the camera's roll and its view roll

// [rc4l] features/gamecopy: GL names the actor it views from, whose record a view asked for before this level's first fill takes then.
void R_SetupFrame (AActor *actor)
{
	if (actor == NULL)
	{
		I_Error ("Tried to render from a NULL actor.");
	}
	if (zx::gamecopy::RecordOf(actor) == NULL)
	{
		zx::gamecopy::FillNow ();
	}
	R_SetupFrameFromRecord (zx::gamecopy::IndexOf(zx::gamecopy::RecordOf(actor)), true);
	// [rc4l] GL's walks stamp what they visit with the validcount the game shares; the backend keeps its own stamps.
	validcount++;
}

// [rc4l] features/gamecopy: puts back what the last R_SetupFrame moved of the live game, if it moved any.
void R_RestoreLiveInterpolation ()
{
	if (r_liveInterpolated)
	{
		interpolator.RestoreInterpolations ();
	}
	r_liveInterpolated = false;
}

// [rc4l] features/gamecopy: the view comes from the render copy's records alone, so a frame drawn beside a running tic never reads a live actor; interpolateLive also moves the live game as GL draws it.
void R_SetupFrameFromRecord (int record, bool interpolateLive)
{
	const zx::gamecopy::ActorRecord *actorRec = zx::gamecopy::Record(record);
	if (actorRec == NULL)
	{
		I_Error ("Tried to render from an actor the render copy does not hold.");
	}
	const zx::gamecopy::PlayerRecord *player = zx::gamecopy::Player(actorRec->playerIndex);
	unsigned int newblend;
	InterpolationViewer *iview;
	bool usingFreeChasecam = false; // [AK]
	angle_t chaseTurn = 0;	// [Doruk-Aksoy] features/portals: what a chase view past a portal is turned by

	// [RH] Use camera instead of viewplayer; the fill gave a player without one its body.
	const int camIndex = (player != NULL && zx::gamecopy::Record(player->mo) == actorRec) ? player->camera : zx::gamecopy::IndexOf(actorRec);
	const zx::gamecopy::ActorRecord *const cam = zx::gamecopy::Record(camIndex);

	if (cam == NULL)
	{
		I_Error ("You lost your body. Bad dehacked work is likely to blame.");
	}
	camera = zx::gamecopy::LiveOf(cam);
	zx::gamecopy::SetViewCamera(camIndex);
	const zx::gamecopy::PlayerRecord *const camPlayer = zx::gamecopy::Player(cam->playerIndex);
	const zx::gamecopy::PlayerRecord *const me = zx::gamecopy::Player(consoleplayer);
	const zx::gamecopy::ViewSource *const source = zx::gamecopy::ViewSourceOf(camIndex);

	iview = FindPastViewer (cam->id);

	int nowtic = I_GetTime (false);
	if (iview->otic != -1 && nowtic > iview->otic)
	{
		iview->otic = nowtic;
		iview->oviewx = iview->nviewx;
		iview->oviewy = iview->nviewy;
		iview->oviewz = iview->nviewz;
		iview->oviewpitch = iview->nviewpitch;
		iview->oviewangle = iview->nviewangle;
		iview->oviewoffset = iview->nviewoffset;
		if (iview->ViewId == g_viewPathId) g_viewPath.Advance ();
	}

	// [BB] consoleplayer should be able to toggle the chase cam.
	// [AK] Don't use the chase cam if they're in free spectate mode.
	if (player != NULL && gamestate != GS_TITLELEVEL &&
		!zx::gamecopy::Level().freeSpectate &&
		(cam->playerIndex != consoleplayer || me == NULL || me->bSpectating == false) &&
		((me != NULL && (me->cheats & CF_CHASECAM)) || (r_deathcamera && cam->health <= 0)) &&
		source != NULL && source->chased)
	{
		// [RH] Use chasecam view, aimed between tics.
		iview->nviewx = source->chaseX;
		iview->nviewy = source->chaseY;
		iview->nviewz = source->chaseZ;
		viewsector = source->chaseSector;
		r_showviewer = true;
		// [Doruk-Aksoy] features/portals: a chase view does not follow its actor's path, so one through a portal is not interpolated.
		if (iview->ViewId == g_viewPathId && !g_viewPath.Show ().empty ()) NoInterpolateView = true;
		// [Doruk-Aksoy] Nor is one that came to stand past another portal than the last frame's.
		if (source->chasePortal != g_chasePortal) NoInterpolateView = true;
		g_chasePortal = source->chasePortal;
		chaseTurn = source->chaseTurn;

		// [AK] Check if we're supposed to be using the free chasecam.
		usingFreeChasecam = FreeChasecam::IsBeingUsed();
	}
	else
	{
		iview->nviewx = cam->x;
		iview->nviewy = cam->y;
		iview->nviewz = camPlayer != NULL ? camPlayer->viewz : cam->z + cam->type->Meta.GetMetaFixed(AMETA_CameraHeight, cam->height >> 1);
		viewsector = cam->Sector;
		r_showviewer = false;
	}

	// [Doruk-Aksoy] uzdoom@9f9c1eb18a: the camera's own angles, or under +ABSVIEWANGLES its view angles, which otherwise add on top.
	const zx::viewsetup::ViewAngleSet own = { cam->angle, (unsigned)(int)cam->pitch, cam->roll };
	const zx::viewsetup::ViewAngleSet view = { (unsigned)cam->viewYaw, (unsigned)cam->viewPitch, (unsigned)cam->viewRoll };
	const zx::viewsetup::ViewAngleSet base = zx::viewsetup::ComputeViewAngleBase(own, view, cam->absViewAngles);
	iview->nviewoffset = view;
	viewroll = base.roll;

	// [AK] If we're using the free chasecam, calculate the pitch of the view based on its
	// distance from the actor we're spying on.
	if (usingFreeChasecam)
	{
		float fX = FIXED2FLOAT(cam->x - iview->nviewx);
		float fY = FIXED2FLOAT(cam->y - iview->nviewy);
		float fDist = sqrt(fX * fX + fY * fY);

		// [MGOOOOOO] features/reverse-gravity: over a camera's top, or under it when reversed.
		fixed_t deltaZ = fixed_t::FromRaw(zx::reversegravity::ComputeSpawnZ(cam->reversed, cam->z.Raw(), cam->height.Raw(), cam->floorclip.Raw(),
			(cam->height + static_cast<fixed_t>(chase_height * FRACUNIT)).Raw(), 0));
		deltaZ -= iview->nviewz;

		// [AK] Calculate the angle. Keep in mind that the pitch's sign is reversed (i.e. up is negative)!
		iview->nviewpitch = R_PointToAngle2(0, 0, FLOAT2FIXED(fDist), -deltaZ);
	}
	else
	{
		iview->nviewpitch = (int)base.pitch;
	}

	if (camPlayer != NULL)
	{
		player = camPlayer;
	}

	// [AK] If we're using the free chasecam, use our own angle instead of the actor's who we're spying.
	iview->nviewangle = (usingFreeChasecam ? FreeChasecam::cameraAngle : base.yaw) + chaseTurn;

	// [Doruk-Aksoy] uzdoom@a1a916a823: a +CAMFOLLOWSPLAYER camera takes the player's last main view, or their body's view, uninterpolated, its own view angles still on top.
	const zx::gamecopy::ActorRecord *const body = me != NULL ? zx::gamecopy::Record(me->mo) : NULL;
	const zx::viewsetup::KeptView &kept = zx::viewsetup::MainViewKept();
	const zx::viewsetup::CamFollow follow = zx::viewsetup::ComputeCamFollow((cam->renderflags2 & RF2_CAMFOLLOWSPLAYER) != 0, camPlayer != NULL,
		gamestate == GS_TITLELEVEL, body != NULL, kept.valid && body != NULL && kept.camera == body->id);
	if (follow == zx::viewsetup::kCamMainView)
	{
		iview->nviewx = fixed_t::FromRaw(kept.x);
		iview->nviewy = fixed_t::FromRaw(kept.y);
		iview->nviewz = fixed_t::FromRaw(kept.z);
		iview->nviewangle = kept.yaw;
		iview->nviewpitch = kept.pitch;
		viewroll = kept.roll;
	}
	else if (follow == zx::viewsetup::kCamBodyView)
	{
		const zx::viewsetup::ViewAngleSet bodyOwn = { body->angle, (unsigned)(int)body->pitch, body->roll };
		const zx::viewsetup::ViewAngleSet bodyView = { (unsigned)body->viewYaw, (unsigned)body->viewPitch, (unsigned)body->viewRoll };
		const zx::viewsetup::ViewAngleSet from = zx::viewsetup::ComputeViewAngleBase(bodyOwn, bodyView, body->absViewAngles);
		const zx::viewsetup::ViewAngleSet added = zx::viewsetup::ComputeViewAngleOffset(bodyView, bodyView, body->absViewAngles, false, 0);
		iview->nviewx = body->x;
		iview->nviewy = body->y;
		iview->nviewz = me->viewz;
		iview->nviewangle = from.yaw + added.yaw;
		iview->nviewpitch = (int)(from.pitch + added.pitch);
		viewroll = from.roll + added.roll;
	}
	if (follow != zx::viewsetup::kCamOwnView)
	{
		if (iview->ViewId == g_viewPathId) g_viewPath.Clear ();
		iview->oviewx = iview->nviewx; iview->oviewy = iview->nviewy; iview->oviewz = iview->nviewz;
		iview->oviewangle = iview->nviewangle; iview->oviewpitch = iview->nviewpitch;
		viewsector = R_PointInSubsector(iview->nviewx, iview->nviewy)->sector;
	}

	// [Doruk-Aksoy] features/own-eye: the local player's own view is drawn between the ends their moves gave, the records of them and what they carry already moved there.
	const zx::owneye::View *const early = follow == zx::viewsetup::kCamOwnView && !r_showviewer ? zx::owneye::ViewFor (camIndex) : NULL;
	if (early != NULL)
	{
		const zx::owneye::Place &from = early->track.from, &to = early->track.to;
		iview->oviewx = fixed_t::FromRaw (from.x); iview->oviewy = fixed_t::FromRaw (from.y); iview->oviewz = fixed_t::FromRaw (from.viewz);
		iview->nviewx = fixed_t::FromRaw (to.x); iview->nviewy = fixed_t::FromRaw (to.y); iview->nviewz = fixed_t::FromRaw (to.viewz);
		iview->oviewangle = from.angle; iview->nviewangle = to.angle;
		iview->oviewpitch = from.pitch; iview->nviewpitch = to.pitch;
		static unsigned crossedFor = 0;
		if (early->serial != crossedFor)
		{
			crossedFor = early->serial;
			g_viewPath.Clear ();
			g_viewPathId = iview->ViewId;
			for (const zx::portaltable::PortalViewCrossing &c : early->crossings) g_viewPath.Add (c);
		}
	}

	const bool freshView = iview->otic == -1;
	if (iview->otic == -1 || r_NoInterpolate)
	{
		R_ResetViewInterpolation ();
		iview->otic = nowtic;
	}

	r_TicFrac = I_GetTimeFrac (&r_FrameTime);
	if (cl_capfps || r_NoInterpolate)
	{
		r_TicFrac = FRACUNIT;
	}
	r_ActorFrac = C_ShouldForceInterpolation () ? FRACUNIT : r_TicFrac;
	// [Doruk-Aksoy] A pinned fraction holds for actors too, paused or not.
	if (fua_debug_ticfrac >= 0) r_ActorFrac = r_TicFrac = fixed_t::FromRaw (zx::frame::ComputePinnedTicFrac (fua_debug_ticfrac, r_TicFrac.Raw ()));

	R_InterpolateView (player, cam, camIndex, r_TicFrac, iview, early);
	// [MGOOOOOO] features/reverse-gravity: a reversed camera's view turns upside down, eased, while its player keeps that view on.
	viewroll += zx::reversegravity::FlipRoll (cam->id, freshView, cam->reversed);
	// [Doruk-Aksoy] A dev camera nudge on the interpolated view.
	viewangle += (angle_t)((long long)fua_debug_viewyaw * (long long)ANGLE_1);
	viewx += fixed_t::FromRaw((int64_t)fua_debug_viewdx << FRACBITS);
	viewy += fixed_t::FromRaw((int64_t)fua_debug_viewdy << FRACBITS);

#ifdef TEST_X
	viewx = TEST_X;
	viewy = TEST_Y;
	viewz = TEST_Z;
	viewangle = TEST_ANGLE;
#endif

	R_SetViewAngle ();

	// [rc4l] fua_copy_check moves the live game for a view GL does not draw too, so the copy's blends have something to be held to.
	r_liveInterpolated = interpolateLive || zx::gamecopy::CopyCheckOn ();
	if (r_liveInterpolated)
	{
		interpolator.DoInterpolations (r_TicFrac);
	}
	zx::gamecopy::BlendMap (r_TicFrac);   // [rc4l] the render copy moved as the live game is for GL
	if (r_liveInterpolated)
	{
		zx::gamecopy::CheckAfterInterpolation ();
	}

	// Keep the view within the sector's floor and ceiling
	// [AK] Allow spectators without physical restrictions to pass through floors/ceilings.
	if (source == NULL || source->unrestricted == false)
	{
		fixed_t theZ = viewsector->rc.ceilingplane.ZatPoint (viewx, viewy) - 4*FRACUNIT;
		if (viewz > theZ)
		{
			viewz = theZ;
		}

		theZ = viewsector->rc.floorplane.ZatPoint (viewx, viewy) + 4*FRACUNIT;
		if (viewz < theZ)
		{
			viewz = theZ;
		}
	}

	// [AK] Don't apply earthquake effects to free-roaming spectators.
	viewquakeroll = 0;
	if (!paused && ((camPlayer == nullptr) || (camPlayer->bSpectating == false)))
	{
		// [rc4l] uzdoom@e29b8b209's per-axis quakes with QF_WAVE, found between tics and summed at the frame's point through the tic, under our [AK] spectator guard.
		// [Doruk-Aksoy] Summed in features/quake as uzdoom@62afe5f0a9 does, with its falloff and roll; the offsets still move the eye as before.
		FQuakeJiggers jiggers = {};

		if (source != NULL && DEarthquake::StaticQuakeIntensities(source->quakes, jiggers) > 0)
		{
			const double quakefactor = r_quakeintensity;
			if (jiggers.rollIntensity != 0 || jiggers.rollWave != 0)
				viewquakeroll = (float)QuakePower(quakefactor, jiggers.rollIntensity, jiggers.rollWave);

			if (jiggers.relIntensity[0] != 0 || jiggers.relOffset[0] != 0)
			{
				int ang = (cam->angle) >> ANGLETOFINESHIFT;
				fixed_t power = FLOAT2FIXED(QuakePower(quakefactor, jiggers.relIntensity[0], jiggers.relOffset[0]));
				viewx += FixedMul(finecosine[ang], power);
				viewy += FixedMul(finesine[ang], power);
			}
			if (jiggers.relIntensity[1] != 0 || jiggers.relOffset[1] != 0)
			{
				int ang = (cam->angle + ANG90) >> ANGLETOFINESHIFT;
				fixed_t power = FLOAT2FIXED(QuakePower(quakefactor, jiggers.relIntensity[1], jiggers.relOffset[1]));
				viewx += FixedMul(finecosine[ang], power);
				viewy += FixedMul(finesine[ang], power);
			}
			// FIXME: Relative Z is not relative
			// [MC]On it! Will be introducing pitch after QF_WAVE.
			if (jiggers.relIntensity[2] != 0 || jiggers.relOffset[2] != 0)
			{
				viewz += FLOAT2FIXED(QuakePower(quakefactor, jiggers.relIntensity[2], jiggers.relOffset[2]));
			}
			if (jiggers.intensity[0] != 0 || jiggers.offset[0] != 0)
			{
				viewx += FLOAT2FIXED(QuakePower(quakefactor, jiggers.intensity[0], jiggers.offset[0]));
			}
			if (jiggers.intensity[1] != 0 || jiggers.offset[1] != 0)
			{
				viewy += FLOAT2FIXED(QuakePower(quakefactor, jiggers.intensity[1], jiggers.offset[1]));
			}
			if (jiggers.intensity[2] != 0 || jiggers.offset[2] != 0)
			{
				viewz += FLOAT2FIXED(QuakePower(quakefactor, jiggers.intensity[2], jiggers.offset[2]));
			}
		}
	}

	extralight = camPlayer != NULL ? camPlayer->extralight : 0;

	// killough 3/20/98, 4/4/98: select colormap based on player status
	// [RH] Can also select a blend
	newblend = 0;

	// [rc4l] features/gamecopy: the copied light list and height transfer.
	TArray<lightlist_t> &lightlist = viewsector->e->rcXFloor.lightlist;
	if (lightlist.Size() > 0)
	{
		for(unsigned int i = 0; i < lightlist.Size(); i++)
		{
			const secplane_core_t *plane;
			int viewside;
			plane = (i < lightlist.Size()-1) ? &lightlist[i+1].plane : &viewsector->rc.floorplane;
			viewside = plane->PointOnSide(viewx, viewy, viewz);
			// Reverse the direction of the test if the plane was downward facing.
			// We want to know if the view is above it, whatever its orientation may be.
			if (plane->c < 0)
				viewside = -viewside;
			if (viewside > 0)
			{
				// 3d floor 'fog' is rendered as a blending value
				PalEntry blendv = lightlist[i].blend;

				// If no alpha is set, use 50%
				if (blendv.a==0 && blendv!=0) blendv.a=128;
				newblend = blendv.d;
				break;
			}
		}
	}
	else
	{
		const sector_t *s = zx::gamecopy::HeightSecOf(viewsector);
		if (s != NULL)
		{
			newblend = s->rc.floorplane.PointOnSide(viewx, viewy, viewz) < 0
				? s->bottommap
				: s->rc.ceilingplane.PointOnSide(viewx, viewy, viewz) < 0
				? s->topmap
				: s->midmap;
			if (APART(newblend) == 0 && newblend >= numfakecmaps)
				newblend = 0;
		}
	}

	// [RH] Don't override testblend unless entering a sector with a
	//		blend different from the previous sector's. Same goes with
	//		NormalLight's maps pointer.
	if (R_OldBlend != newblend)
	{
		R_OldBlend = newblend;
		if (APART(newblend))
		{
			BaseBlendR = RPART(newblend);
			BaseBlendG = GPART(newblend);
			BaseBlendB = BPART(newblend);
			BaseBlendA = APART(newblend) / 255.f;
			NormalLight.Maps = realcolormaps;
		}
		else
		{
			NormalLight.Maps = realcolormaps + NUMCOLORMAPS*256*newblend;
			BaseBlendR = BaseBlendG = BaseBlendB = 0;
			BaseBlendA = 0.f;
		}
	}

	Renderer->CopyStackedViewParameters();
	Renderer->SetupFrame(player != NULL ? &players[player->number] : NULL);

	if (RenderTarget == screen && r_clearbuffer != 0)
	{
		int color;
		int hom = r_clearbuffer;

		if (hom == 3)
		{
			hom = ((I_FPSTime() / 128) & 1) + 1;
		}
		if (hom == 1)
		{
			color = GPalette.BlackIndex;
		}
		else if (hom == 2)
		{
			color = GPalette.WhiteIndex;
		}
		else if (hom == 4)
		{
			color = (I_FPSTime() / 32) & 255;
		}
		else
		{
			color = rr_hom();
		}
		Renderer->ClearBuffer(color);
	}
}


//==========================================================================
//
// FCanvasTextureInfo :: Add
//
// Assigns a camera to a canvas texture.
//
//==========================================================================

void FCanvasTextureInfo::Add (AActor *viewpoint, FTextureID picnum, int fov)
{
	FCanvasTextureInfo *probe;
	FCanvasTexture *texture;

	if (!picnum.isValid())
	{
		return;
	}
	texture = static_cast<FCanvasTexture *>(TexMan[picnum]);
	if (!texture->bHasCanvas)
	{
		Printf ("%s is not a valid target for a camera\n", texture->Name.GetChars());
		return;
	}

	// Is this texture already assigned to a camera?
	for (probe = List; probe != NULL; probe = probe->Next)
	{
		if (probe->Texture == texture)
		{
			// Yes, change its assignment to this new camera
			if (probe->Viewpoint != viewpoint || probe->FOV != fov)
			{
				texture->bFirstUpdate = true;
			}
			probe->Viewpoint = viewpoint;
			probe->FOV = fov;
			return;
		}
	}
	// No, create a new assignment
	probe = new FCanvasTextureInfo;
	probe->Viewpoint = viewpoint;
	probe->Texture = texture;
	probe->PicNum = picnum;
	probe->FOV = fov;
	probe->Next = List;
	texture->bFirstUpdate = true;
	List = probe;
}

//==========================================================================
//
// FCanvasTextureInfo :: UpdateAll
//
// Updates all canvas textures that were visible in the last frame.
//
//==========================================================================

// [rc4l] features/gamecopy: GL and any renderer without its own draw a camera texture's view from the live actor the record names.
void FRenderer::RenderCameraRecord (FCanvasTexture *tex, int record, int fov)
{
	RenderTextureView (tex, zx::gamecopy::LiveOf (zx::gamecopy::Record (record)), fov);
}

void FCanvasTextureInfo::UpdateAll ()
{
	FCanvasTextureInfo *probe;

	// curse Doom's overuse of global variables in the renderer.
	// These get clobbered by rendering to a camera texture but they need to be preserved so the final rendering can be done with the correct palette.
	unsigned char *savecolormap = fixedcolormap;
	FSpecialColormap *savecm = realfixedcolormap;

	for (probe = List; probe != NULL; probe = probe->Next)
	{
		if (probe->Viewpoint != NULL && probe->Texture->bNeedsUpdate)
		{
			Renderer->RenderTextureView(probe->Texture, probe->Viewpoint, probe->FOV);
		}
	}

	fixedcolormap = savecolormap;
	realfixedcolormap = savecm;
}

//==========================================================================
//
// FCanvasTextureInfo :: EmptyList
//
// Removes all camera->texture assignments.
//
//==========================================================================

void FCanvasTextureInfo::EmptyList ()
{
	FCanvasTextureInfo *probe, *next;

	for (probe = List; probe != NULL; probe = next)
	{
		next = probe->Next;
		probe->Texture->Unload();
		delete probe;
	}
	List = NULL;
}

//==========================================================================
//
// FCanvasTextureInfo :: Serialize
//
// Reads or writes the current set of mappings in an archive.
//
//==========================================================================

void FCanvasTextureInfo::Serialize (FArchive &arc)
{
	if (arc.IsStoring ())
	{
		FCanvasTextureInfo *probe;

		for (probe = List; probe != NULL; probe = probe->Next)
		{
			if (probe->Texture != NULL && probe->Viewpoint != NULL)
			{
				arc << probe->Viewpoint << probe->FOV << probe->PicNum;
			}
		}
		AActor *nullactor = NULL;
		arc << nullactor;
	}
	else
	{
		AActor *viewpoint;
		int fov;
		FTextureID picnum;
		
		EmptyList ();
		while (arc << viewpoint, viewpoint != NULL)
		{
			arc << fov << picnum;
			Add (viewpoint, picnum, fov);
		}
	}
}

//==========================================================================
//
// FCanvasTextureInfo :: Mark
//
// Marks all viewpoints in the list for the collector.
//
//==========================================================================

void FCanvasTextureInfo::Mark()
{
	for (FCanvasTextureInfo *probe = List; probe != NULL; probe = probe->Next)
	{
		GC::Mark(probe->Viewpoint);
	}
}

//==========================================================================
//
// [BC] FCanvasTextureInfo :: UpdateToClient
//
// Tell incoming clients about any camera->texture assignments.
//
//==========================================================================

void FCanvasTextureInfo::UpdateToClient( ULONG ulClient )
{
	FCanvasTextureInfo	*pProbe;

	for ( pProbe = List; pProbe != NULL; pProbe = pProbe->Next )
		// [rc4l] uzdoom@59885b856: FTexture::Name is an FString now, so the 8-character bound this
		// command used to get for free from char[9] is gone. Deliberately sending the WHOLE name:
		// nothing regresses, because before this commit no texture could hold a longer one, and the
		// client reads it with ReadString into CheckForTexture -- no fixed buffer, and it resolves
		// long names since this same commit. Truncating instead would hand the client a name that
		// silently resolves to the WRONG texture, which is worse than one it cannot find.
		SERVERCOMMANDS_SetCameraToTexture( pProbe->Viewpoint, pProbe->Texture->Name.GetChars(), pProbe->FOV, ulClient, SVCF_ONLYTHISCLIENT );
}

#include "features/dev-mode/devmode.h"
// [Doruk-Aksoy] The fractions the last frame drew with, to check a pinned one took.
DIAG_ONLY_CCMD(fua_debug_fracs)
{
	Printf("r_TicFrac %d r_ActorFrac %d (of %d)\n", (int)r_TicFrac, (int)r_ActorFrac, (int)FRACUNIT);
}
