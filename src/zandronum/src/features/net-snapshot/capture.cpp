// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: capture.cpp
//
// Description: The server's snapshot tick: the world capture and its
// censuses, transmission to each client, legacy suppression, cosmetic classes
// and events, snapshot sounds and mover capture. The counters it keeps are
// printed by report.cpp. See capture.h.
//
//-----------------------------------------------------------------------------

#include <string.h>
#include <math.h>		// atan2, for the straightness census
#include <stdlib.h>
#include <stdio.h>
#if defined(_MSC_VER) && (defined(_M_X64) || defined(_M_IX86))
#include <xmmintrin.h>	// _mm_prefetch, for the capture walk
#endif

#include <zstd.h>
#include <algorithm>	// [MGOOOOOO] std::fill_n, the runs' reset

#include "doomdef.h"
#include "templates.h"
#include "actor.h"
#include "r_data/renderstyle.h"
#include "dthinker.h"
#include "doomstat.h"
#include "cl_demo.h"
#include "d_player.h"
#include "d_event.h"		// [Kaori-Chani] BT_ATTACK, for the psprite records
#include "d_netinf.h"		// CLIENTFLAGS_CLIENTSIDEPUFFS, for the puff shooter skip
// AWeapon is only forward-declared in d_player.h; the psprite capture needs
// its class to resolve a state index.
#include "a_pickups.h"
#include "c_cvars.h"
#include "c_dispatch.h"
#include "r_state.h"
#include "c_console.h"	// C_GetMessageLevel, for the report's notice
#include "network.h"
#include "i_system.h"
#include "s_sound.h"
#include "g_level.h"		// [Kaori-Chani] G_SkillProperty, for HealthBase
#include "actorptrselect.h"	// [Kaori-Chani] AAPTR_, asserted against ComputeAimNeed's
// [Kaori-Chani] The time base: declarations here, bodies in posix/sdl/ and win32/, since the
// counter is platform-specific and these declarations are not.
#include "i_tictime.h"
#include "tarray.h"
#include <cstdint>	// [Doruk-Aksoy] uintptr_t, the action declaration cache's key
#include <map>	// [Kaori-Chani] the instant frames looked at, by class and state
#include "p_effect.h"
#include "features/net-snapshot/computation/heldactor_compute.h"	// [Doruk-Aksoy] held actors
#include "features/net-snapshot/format.h"
#include "features/net-snapshot/computation/ack_compute.h"	// [Kaori-Chani] a cut link
#include "features/net-snapshot/computation/law_compute.h"
#include "features/net-snapshot/computation/join_compute.h"
#include "features/net-snapshot/computation/skybox_compute.h"	// [Kaori-Chani] the table
#include "features/portals/portals.h"	// [Doruk-Aksoy] P_SkyboxPlaneOf
#include "g_shared/a_sharedglobal.h"	// [Kaori-Chani] ASkyViewpoint and AStackPoint
#include "features/net-snapshot/computation/mover_compute.h"
#include "features/net-snapshot/computation/budget_compute.h"
#include "features/net-snapshot/computation/filename_compute.h"	// [Kaori-Chani]
#include "features/net-snapshot/computation/catchup_compute.h"
#include "features/net-snapshot/computation/census_compute.h"
#include "features/net-snapshot/computation/generation_compute.h"
#include "features/net-snapshot/computation/freeze_compute.h"	// [Kaori-Chani] frozen tics
#include "features/net-snapshot/computation/drawntic_compute.h"	// [Kaori-Chani] players' places
#include "features/net-snapshot/computation/stand_compute.h"	// [Kaori-Chani] standing players
#include "features/net-snapshot/computation/lead_compute.h"	// [Kaori-Chani] players a tic on
#include "features/net-snapshot/lead.h"
#include "features/net-snapshot/computation/trail_compute.h"	// [Kaori-Chani] fast trails
#include "features/net-snapshot/computation/legacy_compute.h"
#include "features/net-snapshot/computation/propcensus_compute.h"
#include "features/net-snapshot/computation/proptell_compute.h"
#include "features/net-snapshot/computation/clientscript_compute.h"
#include "features/net-snapshot/computation/sound_compute.h"
#include "features/net-snapshot/computation/viewtold_compute.h"	// [MGOOOOOO] a told view's age
#include "features/net-snapshot/computation/follow_compute.h"
#include "features/net-snapshot/computation/flags_compute.h"
#include "features/net-snapshot/computation/cosmetic_compute.h"
#include "features/net-snapshot/computation/uvreapply_compute.h"
#include "features/net-snapshot/computation/dirtycls_compute.h"
#include "features/net-snapshot/computation/unwalk_compute.h"
#include "features/net-snapshot/computation/jumpdraw_compute.h"
#include "features/net-snapshot/computation/detour_compute.h"	// [Doruk-Aksoy] zero-tic detours
#include "features/net-snapshot/computation/missileprobe_compute.h"	// [Kaori-Chani] the turns
#include "features/net-snapshot/computation/anim_compute.h"	// [Kaori-Chani] ComputeDeathEntry
#include "features/actor-sync/actorsync.h"	// [Doruk-Aksoy] an actor's synced keys
#include "features/net-snapshot/computation/fade_compute.h"	// [Kaori-Chani] pulse and fade anchors
#include "m_random.h"	// [Kaori-Chani] FRandom, for JumpDrawRoll
#include "features/net-snapshot/computation/entryage_compute.h"	// [Kaori-Chani] state entries
#include "features/net-snapshot/computation/teleport_compute.h"	// [Kaori-Chani] which moves jump
#include "features/warp/computation/warp_compute.h"	// [Kaori-Chani] the warp flags a move reads
#include "d_dehacked.h"	// [Doruk-Aksoy] DEH_FrameNumber, DEH_FrameByNumber
#include "features/actormaterials/actormaterials.h"	// MaterialName, for a props slot
#include "features/sound-amplify/computation/sound_amplify_compute.h"
#include "features/net-snapshot/clienttrack.h"
#include "gamemode.h"	// [MGOOOOOO] GAMEMODE_GetCurrentFlags, for whom a player may watch
#include "sv_main.h"
#include "sv_commands.h"
#include "network/servercommands.h"
#include "s_sndseq.h"	// [Kaori-Chani] SN_CheckSequence, for the probe below
#include "network/netcommand.h"
#include "features/net-session/netrole.h"	// [MGOOOOOO] IsServer
#include "features/net-snapshot/capture.h"
#include "features/net-snapshot/computation/missilerun_compute.h"	// [Kaori-Chani] a flight's tics
#include "features/net-snapshot/computation/ended_compute.h"	// [Kaori-Chani] an actor's end
#include "features/net-snapshot/missilerun.h"	// [Kaori-Chani] ActorTic
#include "features/net-snapshot/report.h"	// the report this file keeps the counters for
#include "m_misc.h"	// M_GetFuaUserPath, the folder the module writes in
#include "cmdlib.h"	// CreatePath, which makes it
#include "features/net-snapshot/selftest.h"
#include "r_data/r_translate.h"	// TRANSLATION_SHIFT, NUM_TRANSLATION_TABLES
#include "p_spec.h"				// DPlat, DDoor, DScroller, DPusher, ...
#include "p_local.h"			// DPolyAction and its subclasses
#include "po_man.h"				// FPolyObj, for the polyobject dump
#include "dsectoreffect.h"	// DSectorEffect, the base the census walks
#include "p_tags.h"			// tagManager: a sector carries a list of tags here, not one short
#include "features/net-snapshot/entities.h"	// NewestGameTic, to align a client reading
#include "features/net-snapshot/ghostactor.h"	// cosmetic events: the client side of these hooks
#include "thingdef/thingdef.h"		// cosmetic classes: action functions and their parameters
#include "thingdef/thingdef_exp.h"
#include "p_acs.h"					// cosmetic classes: a script's CLIENTSIDE flag
#include "features/subtic/subtic.h"	// [Doruk-Aksoy] ActorStateSped, for the appearance walk
#include "features/net-snapshot/computation/subticwire_compute.h"	// [Doruk-Aksoy] a record's phase and carry, a set's timing values

using namespace zx::netsnapshot;

//*****************************************************************************
//	CONSOLE VARIABLES

CVAR(Bool, fua_snap, true, CVAR_NOSETBYACS)	// [Doruk-Aksoy] on by default, as its author cleared
CVAR(Int, fua_snap_stats, 0, CVAR_NOSETBYACS | CVAR_FUA_DEV_MODE)

// [Kaori-Chani] The gate's two directions. Off is the fallback if the snapshot
// misbehaves, so it takes effect in the tick it is set; on waits for the next
// map, where every client is sent a frame and a sound table anyway, so none is
// left applying records against a frame it never got.
static bool g_snapGateOn = false;
static bool g_snapGateAsked = false;	// an on, waiting for that map

static bool snap_GateOn()
{
	return g_snapGateOn;
}

// Before any other work in the tick, so an off reaches the mover gate and the
// resets below it in the same tick.
static void snap_GateTick()
{
	if (fua_snap == false)
	{
		g_snapGateOn = false;
		g_snapGateAsked = false;
		return;
	}
	if (g_snapGateOn || g_snapGateAsked)
		return;
	g_snapGateAsked = true;
	Printf("fua_snap takes effect at the next map.\n");
}

// At the teardown in P_SetupLevel, which runs before the next map's data loads
// and before its clients are sent anything.
static void snap_GateLatch()
{
	g_snapGateOn = fua_snap;
	g_snapGateAsked = false;
}

// The per-frame payload budget in uncompressed bytes, across datagrams, the
// packet ceiling applying to each chunk; archived, as a calibrated parameter.
CUSTOM_CVAR(Int, fua_snap_maxbytes, 4500, CVAR_ARCHIVE | CVAR_NOSETBYACS)
{
	if (self < 64)
	{
		self = 64;
		return;
	}

	// A budget over one datagram is allowed; the count it implies is reported.
	if ((NETWORK_GetState() == NETSTATE_SERVER) && (gamestate != GS_STARTUP))
	{
		const int room = (int)SERVER_GetMaxPacketSize() - SNAP_PACKET_OVERHEAD;
		if ((room > 0) && ((int)self > room))
			Printf("fua_snap_maxbytes %d spans up to %d datagrams at "
				"sv_maxpacketsize %u.\n",
				(int)self, ((int)self + room - 1) / room,
				(unsigned int)SERVER_GetMaxPacketSize());
	}
}

CVAR(Int, fua_snap_zstd_level, 3, CVAR_NOSETBYACS)	// lower to 1 if CPU-bound during stress runs

// [Kaori-Chani] Tics one pump may run before the rest are dropped and game time dilates (5.4);
// 0 uncapped, and read only while the gate is on, so a gate-off server catches up as stock does.
CVAR(Int, fua_snap_maxcatchuptics, 8, CVAR_ARCHIVE | CVAR_NOSETBYACS)

CVAR(Bool, fua_snap_send, true, CVAR_NOSETBYACS)	// actually transmit deltas to clients
// The interest cull radius, past which an entity gets a bounded refresh.
CVAR(Int, fua_snap_cull_dist, 4096, CVAR_ARCHIVE | CVAR_NOSETBYACS)

// The full cone, in degrees, outside which the cull may demote an entity, wider
// than any FOV a client renders since the server is not told it.
CUSTOM_CVAR(Int, fua_snap_cull_fov, 200, CVAR_NOSETBYACS)
{
	if (self < 1)
		self = 1;
	UpdateCullFov((int)self);
}

// [Kaori-Chani] The most places a client is taken to see from, its own eye one of them: the nearest
// portals, mirrors, stacks and skyboxes. 1 is the eye alone.
CVAR(Int, fua_snap_views, 16, CVAR_ARCHIVE | CVAR_NOSETBYACS)

// The radius inside which a missile goes to the missile band, apart from
// fua_snap_cull_dist so a tighter cull does not starve cross-map projectiles.
CVAR(Int, fua_snap_missile_dist, 4096, CVAR_NOSETBYACS)

// The share of each client's budget reserved for the bands below d0, split by
// population, every record it buys coming out of d0's.
CVAR(Int, fua_snap_bandreserve, 15, CVAR_ARCHIVE | CVAR_NOSETBYACS)

// Defined in clienttrack.cpp; read here only to report them.
EXTERN_CVAR(Int, fua_snap_missile_predict)
EXTERN_CVAR(Bool, fua_snap_appear_predict)
EXTERN_CVAR(Int, fua_snap_animref_interval)
EXTERN_CVAR(Bool, fua_snap_wirecensus)

// Defined further down, with the mover work it gates; the stats report reads
// it above that point.
EXTERN_CVAR(Bool, fua_snap_movers)

// [Kaori-Chani] The props send census counts only under it (snap_PropNoteSend).
EXTERN_CVAR(Bool, sv_cheats)
EXTERN_CVAR(Int, sv_fastweapons)

// [Kaori-Chani] Frames a client must have believed in an entity before its one-shots go attached
// rather than positional, 2 since belief already waits out the round trip (0 at once).
CVAR(Int, fua_snap_sound_entergrace, 2, CVAR_ARCHIVE | CVAR_NOSETBYACS)

// 0 every enter to ENTER, 1 always distance-grade, 2 grade only while the
// client fills its baseline, leaving a fight's projectile enters fast.
CVAR(Int, fua_snap_entergrade, 2, CVAR_NOSETBYACS)

//*****************************************************************************
//	SERVER-SIDE CAPTURE (format definitions live in format.h)

// An actor's render style as a legacy ERenderStyle index (format.md).
static BYTE snap_LegacyStyleIndex(const FRenderStyle& style)
{
	for (int i = 0; i < STYLE_Count; ++i)
	{
		if (LegacyRenderStyles[i].AsDWORD == style.AsDWORD)
			return (BYTE)i;
	}
	// Custom style: approximate rather than send something undrawable.
	return (BYTE)STYLE_Normal;
}

// Whether this entity's heading has held long enough to extrapolate from,
// defined with the straightness tracker below.
static bool snap_IsStraight(unsigned int id);
// The same question for constant ACCELERATION, and declared here for the same
// reason.
static bool snap_IsGravStraight(unsigned int id);

// Captures classified as constant-acceleration, for the report.
static unsigned int g_gravClassified = 0;

// Missile state at the previous capture, and whether the id has detonated and
// is playing out its death states.
#define SNAP_TERMINAL_TICS	20		// covers an 8-16 tic death sequence

static BYTE * g_wasMissile = NULL;
static BYTE * g_terminalSeq = NULL;

// [Kaori-Chani] The shooter NetID a missile's id entered with, 0 for none, outside SnapEntityState
// since only an enter carries it.
static WORD * g_targetAtId = NULL;
// [Kaori-Chani] The generation each id's kept shooter held when taken, which its enter carries.
static BYTE * g_targetGenAtId = NULL;
// [Kaori-Chani] The death entry each id's explosion took (SNAPDEATH_*), with the actor taking it,
// so a later occupant of the id reads none.
struct SnapDeathEntryAt
{
	const AActor *	pActor;
	BYTE			entry;
};
static SnapDeathEntryAt * g_deathEntryAt = NULL;
// [Kaori-Chani] Which ids the previous frame's capture held, which tells an entering id.
static BYTE* g_prevPresent = NULL;

// [Kaori-Chani] A missile's velocity remainders at the last capture, and whether its enter carries
// them, outside SnapEntityState as the shooter is.
static SnapVelFrac * g_velFracAtId = NULL;
static BYTE * g_hasVelFrac = NULL;

// [Kaori-Chani] A missile run through its shooter's lag: its muzzle, the tic it stands as fired in
// and the one it died in, -1 while it flies; compared, not dereferenced.
struct SnapFlightAt
{
	const AActor*	pActor;
	fixed_t			muzzle[3];
	int				fired;
	int				ended;
};
static SnapFlightAt g_flightAt[SNAP_MAXID];

// [Kaori-Chani] Each id's flag words at the last capture, which FLAGS writes.
static SnapFlagWords * g_flagWords = NULL;

// [Doruk-Aksoy] features/actor-sync: each id's own counter of its synced values' changes, kept past an
// occupant and a map, made when an actor first has a synced key set.
static uint16_t * g_syncCounters = NULL;
typedef char snap_assert_synckeys_cap[(SNAP_SYNCKEYS == zx::actorsync::kMaxSyncKeys) ? 1 : -1];
// [Doruk-Aksoy] features/subtic: a timing block's mask covers every phase.
typedef char snap_assert_timing_phases[(SNAP_PROPS_PHASES == zx::subtic::PHASE_Count) ? 1 : -1];
typedef char snap_assert_timing_mask[(SNAP_PROPS_PHASEMASK == zx::subtic::kAllPhaseBits) ? 1 : -1];

// [Kaori-Chani] The restated bits and the word order, which fail the build if actor.h or network.h
// moves either.
typedef char snap_assert_flag_bits[((SNAP_MF_SOLID == MF_SOLID)
	&& (SNAP_MF_SHOOTABLE == MF_SHOOTABLE) && (SNAP_MF_NOBLOCKMAP == MF_NOBLOCKMAP)
	&& (SNAP_MF_NOGRAVITY == MF_NOGRAVITY) && (SNAP_MF_NOSECTOR == MF_NOSECTOR) && (SNAP_MF_MISSILE == MF_MISSILE)
	&& (SNAP_MF_CORPSE == MF_CORPSE)
	&& (SNAP_MF_NOCLIP == MF_NOCLIP) && (SNAP_MF_INCHASE == MF_INCHASE)
	&& (SNAP_MF_FRIENDLY == MF_FRIENDLY) && (SNAP_MF2_ONMOBJ == MF2_ONMOBJ)
	&& (SNAP_MF4_SCROLLMOVE == MF4_SCROLLMOVE) && (SNAP_MF4_VFRICTION == MF4_VFRICTION)
	&& (SNAP_MF5_AVOIDINGDROPOFF == MF5_AVOIDINGDROPOFF)
	&& (SNAP_MF5_NOINTERACTION == MF5_NOINTERACTION) && (SNAP_MF6_ARMED == MF6_ARMED)
	&& (SNAP_MF6_INTRYMOVE == MF6_INTRYMOVE) && (SNAP_MF7_HANDLENODELAY == MF7_HANDLENODELAY)
	&& (SNAP_RF_INVISIBLE == RF_INVISIBLE) && (SNAP_RF_FULLBRIGHT == RF_FULLBRIGHT)) ? 1 : -1];
typedef char snap_assert_flag_order[((FLAGSET_FLAGS + SNAPFW_FLAGS7 == FLAGSET_FLAGS7)
	&& (FLAGSET_FLAGSST + 1 == FLAGSET_FLAGS8)
	&& (FLAGSET_FLAGS8 + (SNAPFW_MVFLAGS - SNAPFW_FLAGS8) == FLAGSET_MVFLAGS)
	&& (FLAGSET_FLAGS8 + (SNAPFW_RENDERFLAGS - SNAPFW_FLAGS8) == FLAGSET_RENDERFLAGS)
	&& (FLAGSET_FLAGS8 + (SNAPFW_RENDERFLAGS2 - SNAPFW_FLAGS8) == FLAGSET_RENDERFLAGS2)) ? 1 : -1];

void zx::netsnapshot::ReadFlagWords(const AActor *pActor, DWORD words[SNAP_FLAGWORDS])
{
	words[SNAPFW_FLAGS] = pActor->flags;
	words[SNAPFW_FLAGS2] = pActor->flags2;
	words[SNAPFW_FLAGS3] = pActor->flags3;
	words[SNAPFW_FLAGS4] = pActor->flags4;
	words[SNAPFW_FLAGS5] = pActor->flags5;
	words[SNAPFW_FLAGS6] = pActor->flags6;
	words[SNAPFW_FLAGS7] = pActor->flags7;
	words[SNAPFW_FLAGS8] = pActor->flags8;
	words[SNAPFW_FLAGS9] = pActor->flags9;
	words[SNAPFW_MVFLAGS] = pActor->mvFlags;
	words[SNAPFW_FUAFLAGS] = pActor->fua_flags;
	words[SNAPFW_RENDERFLAGS] = pActor->renderflags;
	words[SNAPFW_BOUNCEFLAGS] = pActor->BounceFlags;
	words[SNAPFW_RENDERFLAGS2] = pActor->renderflags2;
}

const SnapFlagWords* zx::netsnapshot::CapturedFlagWords(unsigned int id)
{
	return ((g_flagWords != NULL) && (id < SNAP_MAXID)) ? &g_flagWords[id] : NULL;
}

// [Doruk-Aksoy] features/actor-sync: a captured actor's synced masks and their generation, nothing
// for one with no handle slot, which holds no key.
static void snap_CaptureSyncKeys(AActor* pActor, SnapEntityState& out)
{
	out.syncSet = 0;
	out.syncNonzero = 0;
	out.syncGen = 0;
	const zx::actorsync::Store* const pStore = zx::actorsync::GetStore();
	if ((pActor->fua_handleSlot == 0) || (pStore == NULL))
		return;
	const zx::actorsync::SyncMarks marks = pStore->takeMarks(pActor);
	if ((marks.set == 0) && (marks.changed == false))
		return;
	if (g_syncCounters == NULL)
		g_syncCounters = new uint16_t[SNAP_MAXID]();
	out.syncSet = marks.set;
	out.syncNonzero = marks.nonzero;
	out.syncGen = zx::actorsync::ComputeSyncGeneration(g_syncCounters[out.id], marks.changed,
		marks.set != 0);
}

const SnapSyncValues* zx::netsnapshot::CapturedSyncValues(unsigned int id, DWORD mask)
{
	static SnapSyncValues values;
	const zx::actorsync::Store* const pStore = zx::actorsync::GetStore();
	AActor* const pActor = ((mask & SNAPGRP_SYNCKEYS) != 0)
		? g_ActorNetIDList.findPointerByID((unsigned short)id) : NULL;
	if ((pActor == NULL) || (pStore == NULL))
		return NULL;
	int32_t held[SNAP_SYNCKEYS];
	pStore->read(pActor, held);
	for (int k = 0; k < SNAP_SYNCKEYS; ++k)
		values.v[k] = held[k];
	return &values;
}
namespace zx { namespace netsnapshot {
unsigned int g_targetEnters = 0, g_targetNoneEnters = 0;
}} // namespace zx::netsnapshot

// The class last seen at each NetID, a change meaning the id was recycled.
static WORD * g_lastClassAtId = NULL;

// [Kaori-Chani] Actors with a nonzero effects byte at the last capture, and the bits' union over
// the window: a client's ghosts carrying effects are those its interest sent it, so at most these.
namespace zx { namespace netsnapshot {
unsigned int	g_capEffectsActors = 0;
BYTE			g_capEffectsBits = 0;

// The map's position frame, computed on first use after a map change, and its
// clamps in this report window.
SnapFrame		g_mapFrame = FrameNarrow();
static bool				g_mapFrameDue = true;
unsigned int		g_frameClamps = 0;
}} // namespace zx::netsnapshot

// The extent of the loaded map: vertices, sector heights at each line's ends,
// polyobject start spots and every actor, then the frame around it.
static void snap_ComputeFrame()
{
	long long lo[3], hi[3];
	for (unsigned int k = 0; k < 3; ++k)
	{
		lo[k] = 1LL << 62;
		hi[k] = -(1LL << 62);
	}
	for (int i = 0; i < numvertexes; ++i)
	{
		ComputeExtentTake(lo, hi, 0, vertexes[i].x);
		ComputeExtentTake(lo, hi, 1, vertexes[i].y);
	}
	for (int i = 0; i < numlines; ++i)
	{
		const line_t &l = lines[i];
		const sector_t * const sides[2] = { l.frontsector, l.backsector };
		for (unsigned int s = 0; s < 2; ++s)
		{
			if (sides[s] == NULL)
				continue;
			ComputeExtentTake(lo, hi, 2, sides[s]->floorplane.ZatPoint(l.v1));
			ComputeExtentTake(lo, hi, 2, sides[s]->floorplane.ZatPoint(l.v2));
			ComputeExtentTake(lo, hi, 2, sides[s]->ceilingplane.ZatPoint(l.v1));
			ComputeExtentTake(lo, hi, 2, sides[s]->ceilingplane.ZatPoint(l.v2));
		}
	}
	for (int i = 0; i < po_NumPolyobjs; ++i)
	{
		ComputeExtentTake(lo, hi, 0, polyobjs[i].StartSpot.x);
		ComputeExtentTake(lo, hi, 1, polyobjs[i].StartSpot.y);
	}
	TThinkerIterator<AActor> it;
	for (AActor *pActor = it.Next(); pActor != NULL; pActor = it.Next())
	{
		ComputeExtentTake(lo, hi, 0, pActor->x);
		ComputeExtentTake(lo, hi, 1, pActor->y);
		ComputeExtentTake(lo, hi, 2, pActor->z);
	}
	bool bOverflow = false;
	g_mapFrame = FrameFromExtent(lo, hi, (long long)FIXED_MIN >> FRACBITS,
		(long long)FIXED_MAX >> FRACBITS, &bOverflow);
	g_mapFrame.pClamped = &g_frameClamps;
	// A record's sector index needs four bytes past 65,535 sectors, and this map's count
	// is as fixed as its extent, so the width is taken here and joined with the rest.
	g_mapFrame.indexBytes = (numsectors > 65535) ? SNAPMV_INDEX_WIDE : SNAPMV_INDEX_NARROW;
	if (bOverflow)
		Printf("[snap] map wider than 16,777,215 units on an axis: positions past the frame clamp\n");
	const SnapFrame &f = g_mapFrame;
	if (((f.origin[0] | f.origin[1] | f.origin[2]) != 0)
		|| ((FrameExtra(f, 0) + FrameExtra(f, 1) + FrameExtra(f, 2)) != 0))
	{
		Printf("[snap] map frame origin %d %d %d, %u %u %u bytes an axis\n", f.origin[0],
			f.origin[1], f.origin[2], f.width[0], f.width[1], f.width[2]);
	}
}

const SnapFrame& zx::netsnapshot::ServerMapFrame()
{
	// Outside a level there is no extent to take, so the frame waits for one.
	// [Kaori-Chani] A server alone takes it, a client's arriving in SnapJoin and single
	// player sending nothing at all.
	if (g_mapFrameDue && (gamestate == GS_LEVEL) && (NETWORK_GetState() == NETSTATE_SERVER))
	{
		g_mapFrameDue = false;
		snap_ComputeFrame();
	}
	return g_mapFrame;
}

// [Kaori-Chani] A monster's target as a net id, else 0, kept through its death, as the target
// census's monsters are, an unchanged group costing nothing.
static WORD snap_MonsterTarget(AActor * pActor)
{
	if ((((pActor->flags & MF_COUNTKILL) == 0) && ((pActor->flags3 & MF3_ISMONSTER) == 0))
		|| (pActor->flags & MF_MISSILE) || (pActor->player != NULL))
		return 0;
	const AActor * const pTarget = pActor->target;
	return (pTarget != NULL) ? (WORD)pTarget->NetID : (WORD)0;
}

// [Kaori-Chani] Each id's pulse or stealth fade track, the anchor its word and FADE group carry.
static SnapFadeTrack g_fadeTrack[SNAP_MAXID];

// [Kaori-Chani] Each id's actor, its state and that state's entry, and the tic it spawned on, for
// APPEAR's and an enter's ages (v42).
struct SnapAgeTrack
{
	const AActor*	pActor;
	WORD			qstate;
	SnapEntryTrack	entry;
	int				spawnTic;
	// [Doruk-Aksoy] features/actor-hold: whether the last capture found it held, and how often that changed.
	bool			held;
	WORD			holdEdge;
};
static SnapAgeTrack g_ageTrack[SNAP_MAXID];

// [Kaori-Chani] Each id's last state entry where SetState or its spawn made it, compared, not
// dereferenced, and the tic its spawn ran on, -1 where its spawn went unnoted (c44d10).
struct SnapEntryNote
{
	const AActor*	pActor;
	const FState*	pState;
	int				tic;
	int				spawnTic;
	// [Kaori-Chani] The state its last branch entered, off its previous note's chain, and the tic
	// it did, NULL for none since its spawn (c44d15).
	const FState*	pHead;
	int				headTic;
	// [Kaori-Chani] The tic it entered its Death, -1 while it hasn't (NoteDeath).
	int				deathTic;
	// [Kaori-Chani] Where g_deathPaths holds the states of that Death, -1 for none.
	int				path;
	// [Doruk-Aksoy] The tics it was held in the state (NoteHeldTic).
	int				held;
	// [Kaori-Chani] Where g_ways holds its way since a jump no client can draw, -1 for none.
	int				way;
	// [Doruk-Aksoy] Where that Death began and its turns from there, NULL where its last branch tells all a client makes (snap_SettleDeathPaths).
	FState*			pWay;
	WORD			wayTurns;
	// [MGOOOOOO] What a random start took off its first stay (NoteMissileCut).
	BYTE			cut;
};
static SnapEntryNote g_entryNotes[SNAP_MAXID];
// [Kaori-Chani] The states each Death begun in this gametic went through, for the record of one
// that is over in it (KeepEnded); past the most it only counts them. And the instant frames one
// entered, by its own tic, where a client can't work out its way to a Stop (snap_LastNoted).
struct SnapDeathPath
{
	const AActor*	pActor;
	int				tic;
	WORD			id;
	unsigned int	count;
	// [Doruk-Aksoy] Those its first tic entered, and whether it has branched since, whose branch is the one told.
	unsigned int	first;
	bool			bLeft;
	FState*			states[SNAP_DEATH_WALK];
};
static TArray<SnapDeathPath> g_deathPaths;
static int g_deathPathsTic = -1;
// [Doruk-Aksoy] Whether any of them is still to be settled.
static bool g_bDeathPathsDue = false;

// [Kaori-Chani] The way of each actor that may end within SNAP_WAY_MOST tics of a jump no client
// can draw, which no record tells of where it isn't taken (ended.md), NULL for a free slot.
struct SnapWayHead
{
	const AActor*	pActor;
	int				lastTic;	// its newest start
	WORD			id;
};
// [Kaori-Chani] Apart from the ways themselves, as every capture reads each head and a way is 2 KB.
static TArray<SnapWayHead> g_wayHeads;
static TArray<SnapWay<FState> > g_ways;
static TArray<int> g_waysFree;

static SnapWay<FState>* snap_WayOf(const SnapEntryNote& n)
{
	return ((n.way >= 0) && ((unsigned int)n.way < g_wayHeads.Size()) && (n.pActor != NULL)
		&& (g_wayHeads[n.way].pActor == n.pActor)) ? &g_ways[n.way] : NULL;
}

// [Kaori-Chani] An actor's state entered on its tic `now` joins its way, begun by a `bStart` one.
static void snap_WayEntered(SnapEntryNote& n, const AActor* pActor, int now, bool bStart)
{
	SnapWay<FState>* pWay = snap_WayOf(n);
	if ((pWay == NULL) && (bStart == false))
		return;
	if (pWay == NULL)
	{
		if (g_waysFree.Pop(n.way) == false)
		{
			n.way = (int)g_ways.Reserve(1);
			g_wayHeads.Reserve(1);
		}
		pWay = &g_ways[n.way];
		pWay->count = 0;
		g_wayHeads[n.way].pActor = pActor;
		g_wayHeads[n.way].id = (WORD)pActor->NetID;
	}
	if (bStart)
		g_wayHeads[n.way].lastTic = now;
	ComputeWayEnter(*pWay, pActor->state, now,
		(pActor->state->TicRange != 0) ? -1 : (int)pActor->tics, bStart);
}

// [Kaori-Chani] The ways too old to tell go, and so in time does that of an actor that has gone.
static void snap_SweepWays()
{
	for (unsigned int k = 0; k < g_wayHeads.Size(); ++k)
	{
		SnapWayHead& head = g_wayHeads[k];
		if ((head.pActor == NULL) || ComputeWayKept(head.lastTic, gametic, true))
			continue;
		SnapEntryNote& n = g_entryNotes[head.id];
		if ((n.pActor == head.pActor) && (n.way == (int)k))
			n.way = -1;
		head.pActor = NULL;
		g_waysFree.Push((int)k);
	}
}

static SnapDeathPath* snap_DeathPath(const SnapEntryNote& n)
{
	return ((n.path >= 0) && (g_deathPathsTic == gametic)
		&& ((unsigned int)n.path < g_deathPaths.Size())
		&& (g_deathPaths[n.path].pActor == n.pActor)) ? &g_deathPaths[n.path] : NULL;
}

// [Kaori-Chani] Set once a snapshot server's capture starts, so SetState elsewhere tests one bool.
static bool g_bNoteEntries = false;

static bool snap_ChainReaches(const AActor* pActor, FState* pFrom, FState* pTo);
static unsigned int snap_LastFound(const AActor* pActor);
static bool snap_NamesStates(const AActor* pActor);
static bool snap_JumpDrawOn();
static void snap_SettleDeathPaths();

// [Kaori-Chani] A path of its own for an actor's note, empty, begun on its tic `tic`.
static void snap_NewPath(SnapEntryNote& n, const AActor* pActor, int tic)
{
	if (g_deathPathsTic != gametic)
	{
		// [Doruk-Aksoy] A tic no capture came after settles its own before they go.
		snap_SettleDeathPaths();
		g_deathPaths.Clear();
	}
	g_deathPathsTic = gametic;
	n.path = (int)g_deathPaths.Reserve(1);
	SnapDeathPath& path = g_deathPaths[n.path];
	path.pActor = pActor;
	path.tic = tic;
	path.id = (WORD)pActor->NetID;
	path.count = path.first = 0;
	path.bLeft = false;
}

void zx::netsnapshot::NoteStateEntry( const AActor *pActor, bool bSpawn )
{
	if ((g_bNoteEntries == false) || (pActor->NetID == 0) || (pActor->NetID >= SNAP_MAXID))
		return;
	SnapEntryNote& n = g_entryNotes[pActor->NetID];
	// [Kaori-Chani] A missile's extra tic is the one it stands for (missilerun.h).
	const int now = ActorTic(pActor);
	const bool bNew = bSpawn || (n.pActor != pActor);
	const bool bFirst = (bNew == false) && (n.tic != now);
	bool bBranched = false;
	if (bNew)
	{
		n.pActor = pActor;
		n.spawnTic = bSpawn ? now : -1;
		n.pHead = NULL;
		n.deathTic = -1;
		n.path = -1;
		n.way = -1;
		n.pWay = NULL;
		n.cut = 0;
		g_flightAt[pActor->NetID].pActor = NULL;
	}
	// [Kaori-Chani] A state its last one's chain doesn't reach is a branch's, the head (c44d15).
	else if ((n.pState != NULL) && (snap_ChainReaches(pActor, const_cast<FState*>(n.pState),
		pActor->state) == false))
	{
		n.pHead = pActor->state;
		n.headTic = now;
		n.pWay = NULL;
		bBranched = true;
	}
	n.pState = pActor->state;
	n.tic = now;
	n.held = 0;
	// [Kaori-Chani] Its first state of the tic, or one a script set, and no Death's of this tic.
	const bool bAtHead = (bNew == false) && (n.pHead == pActor->state) && (n.headTic == now);
	const SnapDeathPath* const pWas = snap_DeathPath(n);
	const unsigned int found = ((bFirst || bAtHead) && ((pActor->tics == 0)
		|| snap_NamesStates(pActor))) ? snap_LastFound(pActor) : 0;
	if (((pWas == NULL) || (pWas->tic != now)) && ComputeLastNoted(found, bAtHead))
		snap_NewPath(n, pActor, now);
	// [Kaori-Chani] A Death's first tic is told by its records.
	snap_WayEntered(n, pActor, now,
		(n.deathTic != now) && ComputeWayNoted(found, snap_JumpDrawOn()));
	if (n.path < 0)
		return;
	SnapDeathPath* const pPath = snap_DeathPath(n);
	if (pPath == NULL)
	{
		// [Doruk-Aksoy] A later tic's plain advance leaves it for the capture to settle, a branch takes its place.
		n.path = bBranched ? -1 : n.path;
		return;
	}
	if (pPath->count++ < SNAP_DEATH_WALK)
		pPath->states[pPath->count - 1] = pActor->state;
	if (now == n.deathTic)
		pPath->first = pPath->count;
	else
		pPath->bLeft = pPath->bLeft || bBranched;
}

void zx::netsnapshot::NoteHeldTic( const AActor *pActor )
{
	if (g_bNoteEntries && (pActor->NetID < SNAP_MAXID) && (g_entryNotes[pActor->NetID].pActor == pActor))
		++g_entryNotes[pActor->NetID].held;
}

WORD zx::netsnapshot::HoldEdgeOf( unsigned int id )
{
	return (id < SNAP_MAXID) ? g_ageTrack[id].holdEdge : (WORD)0;
}

void zx::netsnapshot::NoteDeath( AActor *pActor, FState *pDeath )
{
	if ((g_bNoteEntries == false) || (pActor->NetID == 0) || (pActor->NetID >= SNAP_MAXID))
		return;
	SnapEntryNote& n = g_entryNotes[pActor->NetID];
	// [Kaori-Chani] One at rest since before the server's first capture has no note yet.
	if (n.pActor != pActor)
		NoteStateEntry(pActor, false);
	n.pHead = pDeath;
	n.headTic = ActorTic(pActor);
	n.deathTic = (pDeath != NULL) ? n.headTic : -1;
	n.path = n.way = -1;
	n.pWay = NULL;
	if (pDeath == NULL)
		return;
	snap_NewPath(n, pActor, n.headTic);
	g_bDeathPathsDue = true;
}

void zx::netsnapshot::NoteRunStarted( const AActor *pMissile, const fixed_t muzzle[3], int tics )
{
	if ((g_bNoteEntries == false) || (pMissile->NetID == 0) || (pMissile->NetID >= SNAP_MAXID))
		return;
	SnapEntryNote& n = g_entryNotes[pMissile->NetID];
	if (n.pActor != pMissile)
		return;
	n.tic -= tics;
	n.headTic -= tics;
	n.spawnTic -= (n.spawnTic >= 0) ? tics : 0;
	SnapFlightAt& f = g_flightAt[pMissile->NetID];
	f.pActor = pMissile;
	for (int a = 0; a < 3; ++a)
		f.muzzle[a] = muzzle[a];
	f.fired = ComputeRunFiredTic(gametic, tics);
	f.ended = -1;
}

void zx::netsnapshot::NoteMissileCut( const AActor *pMissile )
{
	if ((g_bNoteEntries == false) || (pMissile->NetID == 0) || (pMissile->NetID >= SNAP_MAXID) || (pMissile->state == NULL) || (pMissile->state != pMissile->SpawnState))
		return;
	SnapEntryNote& n = g_entryNotes[pMissile->NetID];
	if (n.pActor == pMissile)
		n.cut = (BYTE)ComputeFlightCut(zx::subtic::ComputeFrameTics(zx::subtic::ActorStateRaw(pMissile, pMissile->state), zx::subtic::kOne, 0).tics,
			pMissile->state->TicRange, pMissile->tics);
}

void zx::netsnapshot::NoteRunEnded( const AActor *pMissile, int step, int later )
{
	if ((pMissile->NetID >= SNAP_MAXID) || (g_flightAt[pMissile->NetID].pActor != pMissile))
		return;
	SnapFlightAt& f = g_flightAt[pMissile->NetID];
	f.ended = f.fired + step - 1;
	SnapEntryNote& n = g_entryNotes[pMissile->NetID];
	n.tic += later;
	n.headTic += later;
}

// [Kaori-Chani] The way a missile's enter tells from its muzzle to where it is, none told past the
// horizon a spawn age is sent to; one that died the way to where it did.
// [MGOOOOOO] With what a random start took off its first stay, which one that didn't fly tells alone, for a class whose mirror runs its spawners.
static void snap_CaptureFlight(const AActor* pActor, SnapVelFrac& to)
{
	SnapFlightAt& f = g_flightAt[pActor->NetID];
	const SnapEntryNote& n = g_entryNotes[pActor->NetID];
	const int cut = ((n.pActor == pActor) && (n.cut != 0) && (n.spawnTic >= 0) && (gametic - n.spawnTic <= SNAP_SPAWNAGE_HORIZON)
		&& ClassSpawns(pActor->GetClass())) ? n.cut : 0;
	to.tics = ComputeFlightPack(0, cut);
	to.from[0] = to.from[1] = to.from[2] = 0;
	if (f.pActor != pActor)
		return;
	// [Kaori-Chani] A capture runs as the next tic starts, so the last one run is gametic's before,
	// unless it is of an actor destroyed in gametic's (KeepEnded).
	const int last = MAX(gametic - 1, f.ended);
	if ((f.ended < 0) && ((pActor->flags & MF_MISSILE) == 0))
		f.ended = last;
	to.tics = ComputeFlightPack(ComputeFlightTics(f.fired, last, f.ended, SNAP_SPAWNAGE_HORIZON - 1), cut);
	if (ComputeFlightPackedTics(to.tics) == 0)
		return;
	const fixed_t at[3] = { pActor->x, pActor->y, pActor->z };
	for (int a = 0; a < 3; ++a)
		to.from[a] = ComputeFlightQuant((long long)f.muzzle[a] - (long long)at[a]);
}

// [Kaori-Chani] The tics a time freezer held, and each captured id's actor's exemption from it.
static SnapFreezeHist g_serverFreeze = { false, 0, 0, { 0 } };
static BYTE g_freezeExempt[SNAP_MAXID];

void zx::netsnapshot::NoteFreezeTic()
{
	if (NETWORK_GetState() == NETSTATE_SERVER)
		ComputeFreezeNote(g_serverFreeze, gametic, (level.flags2 & LEVEL2_FROZEN) != 0);
}

const SnapFreezeHist& zx::netsnapshot::ServerFreeze()
{
	return g_serverFreeze;
}

bool zx::netsnapshot::FreezeExempted(unsigned int id)
{
	return (id < SNAP_MAXID) && (g_freezeExempt[id] != 0);
}

// [Kaori-Chani] Whether an id's note names this actor in the state it holds now (c44d10).
static bool snap_Noted(const AActor* pActor)
{
	const SnapEntryNote& n = g_entryNotes[pActor->NetID];
	return (n.pActor == pActor) && (n.pState == pActor->state);
}

void zx::netsnapshot::MoveEntryNote(const AActor* pActor, unsigned int from)
{
	const unsigned int to = pActor->NetID;
	if ((from >= SNAP_MAXID) || (to >= SNAP_MAXID) || (g_entryNotes[from].pActor != pActor))
		return;
	g_entryNotes[to] = g_entryNotes[from];
	g_entryNotes[to].path = g_entryNotes[to].way = -1;
	g_entryNotes[from].pActor = NULL;
}

// [Kaori-Chani] Stamps the captured state's ages from its id's note, else from its track, which a
// new actor or state starts at this tic (compared, not dereferenced), as does a loop back into it.
static void snap_StampAges(const AActor* pActor, SnapEntityState& out)
{
	SnapAgeTrack& t = g_ageTrack[out.id];
	const SnapEntryNote& n = g_entryNotes[out.id];
	const bool bNewState = (t.pActor != pActor) || (t.qstate != out.qstate);
	// [Doruk-Aksoy] features/actor-hold: each client owes the state again once a hold begins or ends (ComputeHoldOwesState).
	const bool bHeld = (pActor->fua_flags & FUAF_HELD) != 0;
	t.holdEdge = ComputeHoldEdge(t.holdEdge, t.pActor == pActor, t.held, bHeld);
	t.held = bHeld;
	if (t.pActor != pActor)
	{
		t.pActor = pActor;
		t.spawnTic = ComputeNotedSpawnTic((n.pActor == pActor) && (n.spawnTic >= 0), n.spawnTic,
			gametic);
	}
	t.qstate = out.qstate;
	ComputeEntryStep(t.entry, bNewState, pActor->tics, gametic);
	const int age = ComputeUnheldAge(ComputeStampedAge(snap_Noted(pActor), n.tic,
		t.entry, pActor->tics, gametic), (n.pActor == pActor) ? n.held : 0, bHeld);
	out.appearAge = AppearAgeSent(gametic, gametic - age, out.qtics);
	out.spawnAge = SpawnAgeSent(gametic, t.spawnTic);
	// [Kaori-Chani] A dying actor's chain head once left, a missile's death or a corpse's (c44d15).
	// [MGOOOOOO] Or that of a state it was given on the tic it spawned.
	const bool bDying = ((pActor->flags & MF_CORPSE) != 0)
		|| ((g_deathEntryAt != NULL) && (g_deathEntryAt[out.id].pActor == pActor));
	const bool bHead = (n.pActor == pActor) && (n.pHead != NULL);
	// [Doruk-Aksoy] One whose way is told, a decoration's too, names where it began, though it still holds its last branch.
	const bool bWay = bHead && (n.pWay != NULL);
	out.headAge = (BYTE)ComputeHeadAge(ComputeTellsHead(bDying, n.headTic, n.spawnTic) || bWay, bHead,
		bHead && (bWay == false) && (n.pHead == pActor->state),
		bHead ? n.headTic : gametic, gametic);
	out.headQState = (out.headAge != 0) ? QStateForState(pActor->GetClass(),
		bWay ? n.pWay : const_cast<FState*>(n.pHead))
		: (WORD)SNAP_STATE_UNKNOWN;
	out.wayTurns = 0;
	if (bWay && (out.headAge != 0))
	{
		out.headAge |= SNAP_HEAD_WAY;
		out.wayTurns = n.wayTurns;
	}
}
// [Kaori-Chani] The wire's kinds and alpha ceiling are fade_compute.h's.
typedef char snap_assert_fade_wire[((SNAP_FADE_KIND_MAX == kSnapFadeStealth)
	&& (SNAP_FADE_ALPHA_MAX == kSnapFadeOpaque)) ? 1 : -1];

// [Kaori-Chani] This tic of an actor's fade track, and the alpha its render word carries for it.
static fixed_t snap_FadeWordAlpha(AActor* pActor)
{
	const long long raw = (long long)pActor->alpha;
	const int alpha = (raw < -1) ? -1
		: ((raw > kSnapFadeOpaque + 1) ? kSnapFadeOpaque + 1 : (int)raw);
	const SnapFadeKind kind = ComputeFadeKind((pActor->effects & SNAP_FX_VISIBILITYPULSE) != 0,
		(pActor->flags & MF_STEALTH) != 0);
	// [Kaori-Chani] The fade's floor, the class's StealthAlpha as decorate-uzdoom reads it.
	const int floor = (kind == kSnapFadeStealth)
		? (int)(long long)pActor->GetClass()->Meta.GetMetaFixed(AMETA_StealthAlpha, 0) : 0;
	SnapFadeTrack & t = g_fadeTrack[pActor->NetID];
	ComputeFadeTrack(t, kind, pActor->visdir, alpha, gametic, floor);
	return (t.held.kind != kSnapFadeNone) ? (fixed_t)(long long)ComputeFadeWordAlpha(t, alpha)
		: pActor->alpha;
}

// [MGOOOOOO] By net id, the client that makes an actor for itself, one up so 0 is none, and the generation that held the id then.
struct SnapOwnMade
{
	BYTE	client, gen;
};
static SnapOwnMade g_ownMade[SNAP_MAXID];

void zx::netsnapshot::NoteOwnMade(const AActor* pMade, const player_t* pPlayer)
{
	if ((NETWORK_GetState() != NETSTATE_SERVER) || (pMade == NULL) || (pMade->NetID == 0) || (pPlayer == NULL))
		return;
	const SnapOwnMade made = { (BYTE)(pPlayer - players + 1), g_ActorNetIDList.generation(pMade->NetID) };
	g_ownMade[pMade->NetID] = made;
}

bool zx::netsnapshot::OwnMade(unsigned int client, WORD id)
{
	return (g_ownMade[id].client == client + 1) && (g_ownMade[id].gen == g_ActorNetIDList.generation(id));
}

void zx::netsnapshot::SendHead(const player_t* pPlayer, int client)
{
	if ((NETWORK_GetState() != NETSTATE_SERVER) || (snap_GateOn() == false) || (fua_snap_send == false) || (pPlayer == NULL) || (pPlayer->mo == NULL))
		return;
	const int player = (int)(pPlayer - players);
	const WORD id = pPlayer->mo->NetID;
	if ((id == 0) || (id == IDList<AActor>::reservedIDForPlayer(player)))
		return;
	ServerCommands::FuaPlayerHead command;
	command.SetPlayer(player);
	command.SetNetID(id);
	command.sendCommandToClients((client < 0) ? player : client, (client < 0) ? SVCF_SKIPTHISCLIENT : SVCF_ONLYTHISCLIENT);
}

// [MGOOOOOO] By net id, the angle such a turn left, and the one clients were told before it.
struct SnapUntoldTurn
{
	const AActor*	pActor;		// compared, never read
	angle_t			made, told;
};
static TMap<unsigned int, SnapUntoldTurn> g_untoldTurns;

void zx::netsnapshot::NoteUntoldTurn(const AActor* pActor, angle_t before)
{
	if ((NETWORK_GetState() != NETSTATE_SERVER) || (pActor->NetID == 0) || (snap_GateOn() == false))
		return;
	const SnapUntoldTurn* const pLast = g_untoldTurns.CheckKey(pActor->NetID);
	const bool bGoesOn = (pLast != NULL) && (pLast->pActor == pActor) && (pLast->made == before);
	const SnapUntoldTurn turn = { pActor, pActor->angle, bGoesOn ? pLast->told : before };
	g_untoldTurns[pActor->NetID] = turn;
}

static angle_t snap_ToldAngle(const AActor* pActor)
{
	const SnapUntoldTurn* const pTurn = (g_untoldTurns.CountUsed() != 0) ? g_untoldTurns.CheckKey(pActor->NetID) : NULL;
	return ((pTurn != NULL) && (pTurn->pActor == pActor) && (pTurn->made == pActor->angle)) ? pTurn->told : pActor->angle;
}

// Quantizes one actor (non-const, as TObjPtr's null test is) into a state.
static void snap_CaptureActor(AActor* pActor, SnapEntityState& out)
{
	out.id = pActor->NetID;
	out.classId = (WORD)pActor->GetClass()->getActorNetworkIndex();
	out.spriteframe = PackSpriteFrame(pActor->sprite, pActor->frame);
	out.qangle = QuantAngle(snap_ToldAngle(pActor));
	// Wire precision, so the capture and the codec-round-tripped reference
	// describe the same value.
	out.qpitch = WirePitch(QuantPitch(pActor->pitch));
	const SnapFrame &frame = ServerMapFrame();
	out.qx = QuantPosIn(frame, 0, pActor->x);
	out.qy = QuantPosIn(frame, 1, pActor->y);
	out.qz = QuantPosIn(frame, 2, pActor->z);
	out.qvx = QuantVel(pActor->velx);
	out.qvy = QuantVel(pActor->vely);
	out.qvz = QuantVel(pActor->velz);

	// Fails the build if a translation table past the 32 the wire holds is
	// added, or if the type leaves bit 16.
	typedef char snap_assert_transtype[
		(NUM_TRANSLATION_TABLES <= (int)(SNAP_RS_TRANSTYPE_MASK + 1)) ? 1 : -1];
	typedef char snap_assert_transshift[
		(TRANSLATION_SHIFT == SNAP_RS_TRANS_SHIFT) ? 1 : -1];

	// [Kaori-Chani] A pulse's or stealth fade's alpha held at its anchor, which each mirror steps.
	out.renderstate = PackRenderState(pActor->Translation,
		snap_LegacyStyleIndex(pActor->RenderStyle), snap_FadeWordAlpha(pActor));
	const SnapFade & fade = g_fadeTrack[pActor->NetID].held;
	out.fadeKind = (BYTE)fade.kind;
	out.fadeDir = (signed char)((fade.kind != kSnapFadeNone) ? fade.dir : 0);
	out.fadeTic = (fade.kind != kSnapFadeNone) ? (SDWORD)fade.tic : 0;
	out.fadeAlpha = (fade.kind != kSnapFadeNone) ? (SDWORD)fade.alpha : 0;

	// Tics remaining in the state, 255 for an infinite one or one long
	// enough that its own duration substitutes.
	out.qtics = ((pActor->tics < 0) || (pActor->tics > 254))
		? (BYTE)255 : (BYTE)pActor->tics;
	// [Doruk-Aksoy] features/subtic: its phase and carry, none for an actor keeping no timing (v54).
	{
		bool tracked = false;
		uint8_t phase = 0;
		int carry = 0;
		const bool timed = zx::subtic::ActorTimingNow(pActor, tracked, phase, carry);
		out.subPhase = timed ? ComputeWirePhase(tracked, phase) : (BYTE)0;
		out.subCarry = timed ? ComputeWireCarry(carry) : (BYTE)0;
	}

	// Which state, not just which frame, as the owning class's depth in the
	// actor's ancestor chain and the offset in its table.
	out.qstate = QStateForState(pActor->GetClass(), pActor->state);
	// [Kaori-Chani] The tics since it entered that state and since it spawned (v42).
	snap_StampAges(pActor, out);
	// [Kaori-Chani] As AActor::Tick exempts it, for the tics the per-client pass predicts it over.
	const player_t* const pPlayer = pActor->player;
	g_freezeExempt[out.id] = ComputeFreezeExempt((pActor->flags5 & MF5_NOTIMEFREEZE) != 0,
		pPlayer != NULL, (pPlayer != NULL) && (pPlayer->timefreezer != 0),
		(pPlayer != NULL) && pPlayer->bSpectating) ? 1 : 0;

	// AActor::effects, since what PostBeginPlay sets never reaches a mirror.
	out.effects = PackEffects((DWORD)pActor->effects);

	// [Kaori-Chani] Health only where the legacy SetThingHealth is suppressed, never for a player,
	// as a difference from the class base so an unhurt actor's is 0 and sends nothing.
	out.health = SuppressesLegacy(pActor, SNAPLEGACY_EXISTENCE)
		? QuantHealth(pActor->health, HealthBase(pActor->GetClass())) : 0;

	// [Kaori-Chani] The TID only where the legacy SetThingTID is suppressed, that same test, never
	// for a player and 0 below level 3, where the hidden legacy copy holds it.
	out.tid = SuppressesLegacy(pActor, SNAPLEGACY_EXISTENCE) ? QuantTid(pActor->tid) : 0;

	// [Kaori-Chani] The size off the class's at every level, since no mirror reads its hidden
	// legacy copy's, and never a player's, whose live height is its crouch.
	const AActor* const pDef = pActor->GetDefault();
	out.sizeR = (pActor->player == NULL) ? QuantSize(pActor->radius, pDef->radius) : 0;
	out.sizeH = (pActor->player == NULL) ? QuantSize(pActor->height, pDef->height) : 0;

	// [Kaori-Chani] The floorclip for every actor at every level, since no mirror runs P_HitWater.
	out.floorclip = QuantFloorClip(pActor->floorclip);

	// [Kaori-Chani] A monster's target at every level, which its mirror's scripts and aim read.
	out.target = snap_MonsterTarget(pActor);
	// [Kaori-Chani] The occupant's generation and its target's, which name each occupant (B.11).
	out.generation = g_ActorNetIDList.generation((unsigned short)out.id);
	out.targetGen = (out.target != 0) ? g_ActorNetIDList.generation(out.target) : (BYTE)0;
	// [Doruk-Aksoy] The actor index at every level, which a client's fua_ActorByIndex reads.
	SetFuaIndex(out, pActor->fua_index);

	snap_CaptureSyncKeys(pActor, out);

	// [Kaori-Chani] The flag words off the class's where SetThingFlags is suppressed, under the
	// carried mask at an enter as later, kept beside the state, which holds their summary.
	out.flagMask = 0;
	out.flagDigest = 0;
	DWORD actor[SNAP_FLAGWORDS];
	ReadFlagWords(pActor, actor);
	if (g_flagWords != NULL)
	{
		SnapFlagWords& fw = g_flagWords[out.id];
		memset(&fw, 0, sizeof(fw));
		if (SuppressesLegacy(pActor, SNAPLEGACY_EXISTENCE))
		{
			DWORD cls[SNAP_FLAGWORDS];
			ReadFlagWords(pActor->GetDefault(), cls);
			ComputeFlagCapture(actor, cls, fw);
		}
		SummarizeFlagWords(fw, out.flagMask, out.flagDigest);
	}

	// [Kaori-Chani] A missile's shooter, for its enter, which a mirror's spawns and stop read.
	if (g_targetAtId != NULL)
	{
		const WORD found = ((pActor->flags & MF_MISSILE) && (pActor->target != NULL)
			&& (pActor->target->NetID != 0)) ? (WORD)pActor->target->NetID : (WORD)0;
		const WORD kept = g_targetAtId[out.id];
		const bool entering = (g_prevPresent == NULL) || (g_prevPresent[out.id] == 0);
		// [Kaori-Chani] Kept from the capture the id entered at, so an enter re-sent after a hit
		// keeps the shooter its Death aims at.
		g_targetAtId[out.id] = (WORD)ComputeEnterShooter(entering, pActor->target != NULL, kept,
			found);
		// [Kaori-Chani] With the generation its id held then, which names that occupant (B.11).
		if (entering || (g_targetAtId[out.id] != kept))
			g_targetGenAtId[out.id] = g_ActorNetIDList.generation(g_targetAtId[out.id]);
	}

	// [Kaori-Chani] A missile's remainders where its legacy spawn, which sent the exact velocity,
	// is suppressed, and only when one is off its step.
	if ((g_velFracAtId != NULL) && (g_hasVelFrac != NULL))
	{
		SnapVelFrac& vf = g_velFracAtId[out.id];
		vf.v[0] = QuantVelFrac(pActor->velx);
		vf.v[1] = QuantVelFrac(pActor->vely);
		vf.v[2] = QuantVelFrac(pActor->velz);
		snap_CaptureFlight(pActor, vf);
		g_hasVelFrac[out.id] = ((vf.tics != 0) || ((pActor->flags & MF_MISSILE)
			&& SuppressesLegacy(pActor, SNAPLEGACY_EXISTENCE)
			&& ((vf.v[0] != 0) || (vf.v[1] != 0) || (vf.v[2] != 0)))) ? 1 : 0;
	}

	if (out.effects != 0)
	{
		++g_capEffectsActors;
		g_capEffectsBits |= out.effects;
	}

	out.misc = 0;
	if (pActor->flags & MF_CORPSE)		out.misc |= SNAPMISC_CORPSE;
	if (pActor->renderflags & RF_INVISIBLE)	out.misc |= SNAPMISC_INVISIBLE;
	if (pActor->floorclip != 0)			out.misc |= SNAPMISC_FLOORCLIP;
	// [Kaori-Chani] MF_FRIENDLY where the legacy SetThingFlags is suppressed, as the TID is.
	if ((pActor->flags & MF_FRIENDLY) && SuppressesLegacy(pActor, SNAPLEGACY_EXISTENCE))
		out.misc |= SNAPMISC_FRIENDLY;
	if (pActor->waterlevel != 0)
		out.misc |= (WORD)((pActor->waterlevel & 3) << SNAPMISC_WATERSHIFT);
	// The crouch value, sent since the client's integrator runs on a local
	// P_TryMove and a crouch decides whether a shot passes over.
	// [Kaori-Chani] Both raws go to QuantCrouch, which takes ints because format.h includes no
	// engine header, and a crouch between half a unit and one narrows losslessly.
	if (pActor->player != NULL)
		out.misc |= (WORD)(QuantCrouch((int)pActor->player->crouchfactor, (int)FRACUNIT)
			<< SNAPMISC_CROUCH_SHIFT);
	// [Kaori-Chani] A missile's burrow run, as zx::burrow::Running tests it, its header being one
	// layering keeps out, in the crouch's lowest bit, as only a player crouches.
	else if ((pActor->flags & MF_MISSILE)
		&& (pActor->Ext().BurrowRun.plan.outcome != zx::burrow::OUT_NothingSolid))
		out.misc |= SNAPMISC_BURROWING;
	// [Kaori-Chani] The entry a non-player's explosion took, in the two crouch bits above it.
	if ((pActor->player == NULL) && (g_deathEntryAt != NULL)
		&& (g_deathEntryAt[out.id].pActor == pActor))
		out.misc |= (WORD)(g_deathEntryAt[out.id].entry << SNAPMISC_DEATHENTRY_SHIFT);
	// [Kaori-Chani] A non-player something rides, which a client's own count misses for a stick
	// that came before its mirror (v42).
	if ((pActor->player == NULL) && (pActor->Ext().StuckCount > 0))
		out.misc |= SNAPMISC_RIDDEN;

	// The missile bits come from measured straightness, not the class: several
	// straight tics earn them and one deviation loses them.

	if (pActor->flags & (MF_MISSILE | MF_SKULLFLY))
	{
		// Unproven when the wire velocity is 0, or a still missile flagged
		// ballistic freezes at the client's cap.
		if ((out.qvx | out.qvy | out.qvz) == 0)
		{
			out.misc |= SNAP_MISC_STEERING;
		}
		else if (snap_IsStraight(pActor->NetID))
		{
			// Constant velocity: extrapolate, and the server may suppress.
			out.misc |= SNAP_MISC_BALLISTIC;
		}
		else if (snap_IsGravStraight(pActor->NetID))
		{
			++g_gravClassified;
			// Constant acceleration: extrapolated with a gravity term but never
			// suppressed, since the client derives the acceleration.
			out.misc |= (SNAP_MISC_BALLISTIC | SNAP_MISC_STEERING);
		}
		else
		{
			out.misc |= SNAP_MISC_STEERING;	// turning, or not yet proven
		}
	}
}


// The dirty predicate is DiffMask, shared with the per-client pass.

//*****************************************************************************
//	FRAME STATE AND STATISTICS

#define SNAP_SETTLE_TICS	TICRATE		// unchanged this long = "settled"

static bool				g_snapInitialized = false;
static SnapEntityState* g_prevState = NULL;		// indexed by NetID
static unsigned int	g_snapFrame = 0;
// Map loads on this server, on every SVC2_SNAPSHOT and SnapJoin, compared
// serially; a client accepts only its joined map's stamp.
namespace zx { namespace netsnapshot {
BYTE				g_snapMapStamp = 0;
}} // namespace zx::netsnapshot
// Map resets on this server across maps, on every SVC2_SNAPSHOT and
// DestroyAllSectorMovers; a client drops records counted before its own.
static BYTE				g_snapResetCount = 0;
// What the last DestroyAllSectorMovers carried: behind the count only while
// fua_snap_debug_resetsplit defers the send.
static BYTE				g_snapResetCountSent = 0;

//*****************************************************************************
//	COSMETIC CLASSES
//
// Each class's verdict, inert or networked with the first failed test, taken
// once per map, lazily (design doc 6.3, Classification).

// Beside the verdict, per class.
enum
{
	SNAPCOSF_CLIENTSIDE		= 1,	// +CLIENTSIDEONLY
	SNAPCOSF_NONETID		= 2,	// +NONETID
	SNAPCOSF_MISSILE		= 4,	// a missile passed by the relaxed check
	SNAPCOSF_SOLIDONLY		= 8,	// failed only for being solid
	SNAPCOSF_ACSNAMED		= 16,	// an ACS string names it
	SNAPCOSF_MARKER			= 32,	// a marker engine code finds by class
};
static const char* const g_cosRowNames[SNAPCOS_ROWS] =
	{ "networked", "no server copy", "server copy kept", "inert", "plain copy", "blood" };
namespace zx { namespace netsnapshot {
BYTE*			g_cosVerdict = NULL;		// by classId
}} // namespace zx::netsnapshot
static BYTE*			g_cosFlags = NULL;			// by classId: SNAPCOSF_*
static const char**		g_cosWhy = NULL;			// by classId: the failed test
static const char**		g_cosWhat = NULL;			// by classId: its subject (function, class)
static bool				g_cosReady = false;
static BYTE				g_cosStamp = 0;
static TArray<actionf_p> g_cosSafe;					// cosmetic action functions
static TMap<const PClass*, bool> g_cosSpecialOwners;	// own a parameter expression that runs a special
static bool				g_cosFuncsFound = false;
namespace zx { namespace netsnapshot {
double			g_cosClassifyMS = 0.0;		// the last full pass
}} // namespace zx::netsnapshot
static const PClass*	g_cosMarkerTypes[3];

// A spawning action's class, flags and tid parameters, with the flag bits for a
// client-side spawn and a telefrag (-1: none).
// [Kaori-Chani] File-local, so an engine or module file that one day names the same type
// cannot quietly link against this one.
namespace {
struct SnapCosSpawner
{
	const char*	name;
	int			classParam;
	int			flagsParam;
	int			clientBit;
	int			telefragBit;
	int			tidParam;
	// [Kaori-Chani] The class an action spawns when it takes none as a parameter (classParam -1).
	const char*	fixedClass;
	actionf_p	func;
};
}
static SnapCosSpawner g_cosSpawners[] =
{
	{ "A_SpawnItem",		0, -1, 0, 0, -1,				NULL, NULL },
	// [Kaori-Chani] A_SpawnItemEx's client and telefrag bits are SIXF_CLIENTSIDE and SIXF_TELEFRAG.
	{ "A_SpawnItemEx",		0, 8, 1 << 7, 1 << 6, 10,		NULL, NULL },
	{ "A_CustomMissile",	0, -1, 0, 0, -1,				NULL, NULL },
	{ "A_SpawnDebris",		0, -1, 0, 0, -1,				NULL, NULL },
	{ "A_SpawnProjectile",	0, -1, 0, 0, -1,				NULL, NULL },
	{ "A_SpawnObject",		0, -1, 0, 0, -1,				NULL, NULL },
	// [Kaori-Chani] Stock actions whose spawns a client makes for itself: A_Tracer's smoke, before
	// it returns ahead of the steering on a client, and the Icon of Sin's rockets.
	{ "A_Tracer",			-1, -1, 0, 0, -1,				"RevenantTracerSmoke", NULL },
	{ "A_BrainScream",		-1, -1, 0, 0, -1,				"Rocket", NULL },
	{ "A_BrainExplode",		-1, -1, 0, 0, -1,				"Rocket", NULL },
};
typedef char snap_assert_aaptr[((SNAP_AAPTR_NULL == AAPTR_NULL)
	&& (SNAP_AAPTR_TARGET == AAPTR_TARGET) && (SNAP_AAPTR_MASTER == AAPTR_MASTER)
	&& (SNAP_AAPTR_TRACER == AAPTR_TRACER)
	&& (SNAP_AAPTR_FRIENDPLAYER == AAPTR_FRIENDPLAYER) && (SNAP_AAPTR_PLAYERS == (AAPTR_PLAYER1
	| AAPTR_PLAYER2 | AAPTR_PLAYER3 | AAPTR_PLAYER4 | AAPTR_PLAYER5 | AAPTR_PLAYER6
	| AAPTR_PLAYER7 | AAPTR_PLAYER8))) ? 1 : -1];
static actionf_p g_cosAcsNamed[2] = { NULL, NULL };	// ACS_NamedExecute(Always)
static actionf_p g_cosCustomMissile = NULL;
static actionf_p g_cosSpawnProjectile = NULL;
static actionf_p g_cosJump = NULL;	// [Kaori-Chani] A_Jump, for its synced draw
static actionf_p g_cosSetTics = NULL;	// [Kaori-Chani] A_SetTics, for the stay it sets
// [Doruk-Aksoy] Actions that mark the client's own world or only change how an actor is drawn or viewed, nothing in play, which a mirror runs as it runs a spawner's.
static const char* const g_cosClientMarkNames[] = { "A_SprayDecal", "A_SpawnParticle", "A_SpriteOffset", "A_SetViewAngle", "A_SetViewPitch", "A_SetViewRoll", "A_SetSpriteAngle", "A_SetSpriteRotation", "A_SetVisibleRotation", "A_FaceConsolePlayer", "A_Log", "A_LogInt", "A_LogFloat", "ACS_NamedSuspend", "ACS_NamedTerminate",
	// [MGOOOOOO] And Hexen's and Heretic's whose debris, smoke, leaves and feathers each client makes for itself, the server's copies told to nobody, but only the effect of those that chase or look too.
	"A_FiredRocks", "A_FiredSplotch", "A_FogSpawn", "A_IceGuyLook", "A_IceGuyChase", "A_PotteryExplode", "A_CorpseBloodDrip", "A_LeafSpawn", "A_WraithFX2", "A_WraithFX3", "A_WraithChase", "A_Feathers" };
static actionf_p g_cosClientMarks[countof(g_cosClientMarkNames)];
// [Doruk-Aksoy] The range and sight checks a 3.3 client ran on its own copy, with no server send, which a mirror runs to gate its own effects.
static const char* const g_cosMirrorCheckNames[] = { "A_CheckSightOrRange", "A_CheckRange" };
static actionf_p g_cosMirrorChecks[countof(g_cosMirrorCheckNames)];
// [Doruk-Aksoy] A_ClientsideACSExecute, which runs a CLIENTSIDE script on each client and never on a server.
static actionf_p g_cosClientScript = NULL;
// [Doruk-Aksoy] A_Die, which a client's copy skips and the server's always dies of.
static actionf_p g_cosDie = NULL;
// [Kaori-Chani] A_SetUserVar and the three like it, a mirror's to run where props carry the words.
static const char* const g_cosSetterNames[] = { "A_SetUserVar", "A_SetUserVarFloat",
	"A_SetUserArray", "A_SetUserArrayFloat" };
static actionf_p g_cosSetters[countof(g_cosSetterNames)];
// By class index: 0 unknown, 1 no spawner state, 2 spawner state, never
// cleared, since the answer depends only on the class's states.
static BYTE* g_classSpawns = NULL;

// The spawner and ACS functions; the client needs them without the rest.
static void snap_CosFindFuncs()
{
	if (g_cosFuncsFound)
		return;
	g_cosFuncsFound = true;
	for (unsigned int i = 0; i < countof(g_cosSpawners); ++i)
	{
		AFuncDesc* pDesc = FindFunction(g_cosSpawners[i].name);
		g_cosSpawners[i].func = (pDesc != NULL) ? pDesc->Function : NULL;
		if (strcmp(g_cosSpawners[i].name, "A_CustomMissile") == 0)
			g_cosCustomMissile = g_cosSpawners[i].func;
		else if (strcmp(g_cosSpawners[i].name, "A_SpawnProjectile") == 0)
			g_cosSpawnProjectile = g_cosSpawners[i].func;
	}
	for (unsigned int i = 0; i < countof(g_cosClientMarkNames); ++i)
	{
		AFuncDesc* pDesc = FindFunction(g_cosClientMarkNames[i]);
		g_cosClientMarks[i] = (pDesc != NULL) ? pDesc->Function : NULL;
	}
	AFuncDesc* pJump = FindFunction("A_Jump");
	g_cosJump = (pJump != NULL) ? pJump->Function : NULL;
	for (unsigned int i = 0; i < countof(g_cosMirrorCheckNames); ++i)
	{
		AFuncDesc* pDesc = FindFunction(g_cosMirrorCheckNames[i]);
		g_cosMirrorChecks[i] = (pDesc != NULL) ? pDesc->Function : NULL;
	}
	AFuncDesc* pSetTics = FindFunction("A_SetTics");
	g_cosSetTics = (pSetTics != NULL) ? pSetTics->Function : NULL;
	AFuncDesc* pClientScript = FindFunction("A_ClientsideACSExecute");
	g_cosClientScript = (pClientScript != NULL) ? pClientScript->Function : NULL;
	AFuncDesc* pDie = FindFunction("A_Die");
	g_cosDie = (pDie != NULL) ? pDie->Function : NULL;
	for (unsigned int i = 0; i < countof(g_cosSetterNames); ++i)
	{
		AFuncDesc* pDesc = FindFunction(g_cosSetterNames[i]);
		g_cosSetters[i] = (pDesc != NULL) ? pDesc->Function : NULL;
	}
	AFuncDesc* pNamed = FindFunction("ACS_NamedExecute");
	AFuncDesc* pNamedAlways = FindFunction("ACS_NamedExecuteAlways");
	g_cosAcsNamed[0] = (pNamed != NULL) ? pNamed->Function : NULL;
	g_cosAcsNamed[1] = (pNamedAlways != NULL) ? pNamedAlways->Function : NULL;
}

// A line special or CallACS inside a parameter expression runs whenever
// the expression is evaluated, whatever function it is passed to.
static void snap_CosBuildOwners()
{
	g_cosSpecialOwners.Clear();
	for (unsigned int i = 0; i < StateParams.Size(); ++i)
	{
		const PClass* pOwner = StateParams.SpecialCallOwner(i);
		if (pOwner != NULL)
			g_cosSpecialOwners[pOwner] = true;
	}
}

static void snap_CosInit()
{
	if (g_cosVerdict == NULL)
	{
		g_cosVerdict = new BYTE[SNAP_MAXID];
		g_cosFlags = new BYTE[SNAP_MAXID];
		g_cosWhy = new const char*[SNAP_MAXID];
		g_cosWhat = new const char*[SNAP_MAXID];
		unsigned int nSafe = 0;
		const char* const* safeNames = ComputeCosSafeNames(nSafe);
		for (unsigned int i = 0; i < nSafe; ++i)
		{
			AFuncDesc* pDesc = FindFunction(safeNames[i]);
			if (pDesc != NULL)
				g_cosSafe.Push(pDesc->Function);
		}
		snap_CosFindFuncs();
	}
	memset(g_cosVerdict, SNAPCOS_UNKNOWN, SNAP_MAXID);
	memset(g_cosFlags, 0, SNAP_MAXID);
	memset(g_cosWhy, 0, SNAP_MAXID * sizeof(const char*));
	memset(g_cosWhat, 0, SNAP_MAXID * sizeof(const char*));
	snap_CosBuildOwners();
}

// [Doruk-Aksoy] The installed reader of frames made of several calls, none until a feature installs one.
static FrameCallReader g_frameCalls = { NULL, NULL, NULL, NULL, NULL, NULL, NULL };

void zx::netsnapshot::SetFrameCallReader(const FrameCallReader& reader)
{
	g_frameCalls = reader;
}

// [Doruk-Aksoy] How many calls a frame's action makes when it is several, 0 when it is one.
static int snap_FrameCalls(const FState* pState)
{
	return (g_frameCalls.count != NULL) ? g_frameCalls.count(pState) : 0;
}

static FxExpression* snap_CosConstParam(const FState* pState, int param);

bool zx::netsnapshot::IsSpawnerState(const FState* pState, bool bScripts)
{
	if ((pState == NULL) || (pState->ActionFunc == NULL))
		return false;
	// [Doruk-Aksoy] A { } block spawns when any call in it does.
	if (snap_FrameCalls(pState) > 0)
	{
		for (int i = 0; i < snap_FrameCalls(pState); ++i)
		{
			const FState call = g_frameCalls.call(pState, i);
			if (IsSpawnerState(&call, bScripts))
				return true;
		}
		return false;
	}
	snap_CosFindFuncs();
	for (unsigned int i = 0; i < countof(g_cosSpawners); ++i)
		if (g_cosSpawners[i].func == pState->ActionFunc)
			return true;
	for (unsigned int i = 0; i < countof(g_cosClientMarks); ++i)
		if (g_cosClientMarks[i] == pState->ActionFunc)
			return true;
	// [Doruk-Aksoy] A computed name is worked out on the mirror, and the action itself does nothing for a name that is not CLIENTSIDE.
	return bScripts && IsClientScriptState(pState);
}

bool zx::netsnapshot::IsTurnState(const FState* pState)
{
	static AFuncDesc* const turns[] = { FindFunction("A_SetAngle"), FindFunction("A_SetPitch") };
	for (unsigned int i = 0; (pState != NULL) && (pState->ActionFunc != NULL) && (i < countof(turns)); ++i)
		if ((turns[i] != NULL) && (turns[i]->Function == pState->ActionFunc))
		{
			FxExpression* const pWhom = snap_CosConstParam(pState, 2);
			return (pWhom != NULL) && (pWhom->EvalExpression(NULL).GetInt() == AAPTR_DEFAULT) && (StateRunsSpecial(pState) == false);
		}
	return false;
}

// [MGOOOOOO] The frame a SetState goes on to after pState, or NULL where it stays; a chain past SNAP_MS_RUN frames is no longer followed.
static const unsigned int SNAP_MS_RUN = 256;
static FState* snap_RunsOn(const FState* pState)
{
	return pState->IsTimed() ? NULL : pState->GetNextState();
}

bool zx::netsnapshot::RunTurnsAfterSpawn(const PClass* pType, const FState* pState)
{
	bool bSpawned = false, bTurns = false, bJumps = false;
	FState* named[1];
	for (unsigned int n = 0; (pState != NULL) && (n < SNAP_MS_RUN); ++n, pState = snap_RunsOn(pState))
	{
		bTurns = bTurns || (bSpawned && IsTurnState(pState));
		bSpawned = bSpawned || IsSpawnerState(pState);
		bJumps = bJumps || (StateJumpTargets(pState, pType, named, 1) > 0);
	}
	return bTurns && (bJumps == false);
}

// [MGOOOOOO] The draws a machine made by its own dice, not by a synced A_Jump's.
static unsigned int g_ownDraws = 0;

static bool snap_StateReadsUserVar(const FState* pState);
static bool snap_StateCallsMethod(const FState* pState);

// [MGOOOOOO] Whether a client can work out how far a turn goes: by no method, clock or other actor's value, and by a user variable only where props carry it.
static bool snap_TurnRead(const AActor* pActor, const FState* pState)
{
	unsigned int first = 0, words = 0;
	return (snap_StateCallsMethod(pState) == false)
		&& ((snap_StateReadsUserVar(pState) == false) || UserVarWords(pActor->GetClass(), first, words));
}

bool zx::netsnapshot::TurnAsRun(AActor* pActor, const FState* const* pPath, unsigned int count, FState* pState)
{
	const unsigned int draws = g_ownDraws;
	bool bSet = false, bTold = true;
	const auto run = [&](FState* p)
	{
		if (IsTurnState(p))
		{
			bTold = bTold && (bSet == false) && snap_TurnRead(pActor, p);
			if (bTold)
				p->CallAction(pActor, pActor);
		}
		bSet = bSet || IsSetterState(p);
	};
	for (unsigned int k = 0; k < count; ++k)
		run(const_cast<FState*>(pPath[k]));
	for (unsigned int n = 0; (pState != NULL) && (n < SNAP_MS_RUN); ++n, pState = snap_RunsOn(pState))
		run(pState);
	return bTold && (g_ownDraws == draws);
}

// [MGOOOOOO] Whether a frame runs one of these actions, alone or in a { } block.
static bool snap_RunsOneOf(const FState* pState, AFuncDesc* const* pActions, unsigned int count)
{
	if ((pState == NULL) || (pState->ActionFunc == NULL))
		return false;
	for (int i = 0; i < snap_FrameCalls(pState); ++i)
	{
		const FState call = g_frameCalls.call(pState, i);
		if (snap_RunsOneOf(&call, pActions, count))
			return true;
	}
	for (unsigned int i = 0; i < count; ++i)
		if ((pActions[i] != NULL) && (pActions[i]->Function == pState->ActionFunc))
			return true;
	return false;
}

bool zx::netsnapshot::IsWeaponMoveState(const FState* pState)
{
	static AFuncDesc* const moves[] = { FindFunction("A_Raise"), FindFunction("A_Lower") };
	return snap_RunsOneOf(pState, moves, countof(moves));
}

bool zx::netsnapshot::IsWeaponReadyState(const FState* pState)
{
	static AFuncDesc* const readies[] = { FindFunction("A_WeaponReady") };
	return snap_RunsOneOf(pState, readies, countof(readies));
}

// [Kaori-Chani] Whether a demo plays or records, where the clocks the two ends share stay off.
static bool snap_InDemo()
{
	return demoplayback || demorecording || CLIENTDEMO_IsPlaying();
}

// [Kaori-Chani] Whether A_Jump draws by hash: not under compat_oldrandom, and in no demo.
static bool snap_JumpDrawOn()
{
	return ((zacompatflags & ZACOMPATF_OLD_RANDOM_GENERATOR) == 0) && (snap_InDemo() == false);
}

// [Kaori-Chani] A frame a mirror may draw A_Jump in, draws synced or not: A_Jump alone, or a { }
// block whose calls are A_Jump, one at least, or calls a mirror runs, with nothing it refuses.
static bool snap_JumpDrawFrame(const FState* pState)
{
	if ((pState == NULL) || (pState->ActionFunc == NULL))
		return false;
	snap_CosFindFuncs();
	if (g_cosJump == NULL)
		return false;
	if (snap_FrameCalls(pState) == 0)
		return pState->ActionFunc == g_cosJump;
	if ((g_frameCalls.refuses != NULL) && g_frameCalls.refuses(pState))
		return false;
	bool bJumps = false;
	for (int i = 0; i < snap_FrameCalls(pState); ++i)
	{
		const FState call = g_frameCalls.call(pState, i);
		if (call.ActionFunc == g_cosJump)
			bJumps = true;
		else if (zx::netsnapshot::IsSpawnerState(&call) == false)
			return false;
	}
	return bJumps;
}

// [Kaori-Chani] By state, what its frame tests found, once: JD_KNOWN, JD_FRAME where a mirror may
// draw A_Jump, JD_SPAWNS, JD_SPECIAL where it runs a special, JD_METHOD for a method call, and
// JD_NAMES where it names a state it may go to.
enum { JD_KNOWN = 1, JD_FRAME = 2, JD_SPAWNS = 4, JD_SPECIAL = 8, JD_METHOD = 16, JD_NAMES = 32 };
static TMap<const FState*, BYTE> g_jdStates;
static bool snap_FrameNamesStates(const FState* pState);

static BYTE snap_JumpDrawBits(const FState* pState)
{
	const BYTE* pKnown = g_jdStates.CheckKey(pState);
	if (pKnown != NULL)
		return *pKnown;
	BYTE bits = JD_KNOWN;
	if (snap_JumpDrawFrame(pState))
		bits |= JD_FRAME;
	if (zx::netsnapshot::IsSpawnerState(pState))
		bits |= JD_SPAWNS;
	if ((bits & JD_FRAME) && zx::netsnapshot::StateRunsSpecial(pState))
		bits |= JD_SPECIAL;
	if ((bits & (JD_FRAME | JD_SPAWNS)) && snap_StateCallsMethod(pState))
		bits |= JD_METHOD;
	if (snap_FrameNamesStates(pState))
		bits |= JD_NAMES;
	g_jdStates[pState] = bits;
	return bits;
}

// [Kaori-Chani] Whether an actor's state names one it may go to, where a client makes any of it.
static bool snap_NamesStates(const AActor* pActor)
{
	return (pActor->state->ActionFunc != NULL)
		&& zx::netsnapshot::ClassSpawns(pActor->GetClass())
		&& ((snap_JumpDrawBits(pActor->state) & JD_NAMES) != 0);
}

// [Kaori-Chani] snap_JumpDrawFrame, a plain frame by its action and a block's from the cache.
static bool snap_JumpDrawFrameFast(const FState* pState)
{
	if ((pState == NULL) || (pState->ActionFunc == NULL))
		return false;
	if (snap_FrameCalls(pState) > 0)
		return (snap_JumpDrawBits(pState) & JD_FRAME) != 0;
	snap_CosFindFuncs();
	return (g_cosJump != NULL) && (pState->ActionFunc == g_cosJump);
}

// [Kaori-Chani] Not where a method call or a read a mirror lacks steers it, its branch a record's.
bool zx::netsnapshot::IsJumpDrawState(const FState* pState)
{
	return snap_JumpDrawOn() && snap_JumpDrawFrameFast(pState)
		&& ((snap_JumpDrawBits(pState) & JD_METHOD) == 0);
}

// [Kaori-Chani] The state a parameter names on the actor, for a look at a jump that isn't run: NULL
// where its class has none, without the "not found" print a run makes.
static FState* snap_NamedState(int param, AActor* pActor)
{
	FxExpression* const pLabel = StateParams.Get(param);
	FxMultiNameState* const pNamed = (pLabel != NULL) ? pLabel->AsMultiNameState() : NULL;
	return (pNamed != NULL) ? pNamed->FindIn(pActor->GetClass())
		: EvalExpressionState(param, pActor);
}

// [Kaori-Chani] An A_Jump frame's states, from its parameters: how many follow, the chance, then
// the states, written to pOut from n up to max; returns the new count.
static int snap_JumpTargets(const FState* pJump, AActor* pActor, FState** pOut, int n, int max)
{
	const int count = EvalExpressionI(pJump->ParameterIndex - 1, pActor);
	for (int k = 0; (k + 2 <= count) && (n < max); ++k)
		pOut[n++] = snap_NamedState(pJump->ParameterIndex + 1 + k, pActor);
	return n;
}

int zx::netsnapshot::JumpDrawStates(const FState* pState, AActor* pActor, FState** pOut, int max)
{
	if ((IsJumpDrawState(pState) == false) || (pActor == NULL)
		|| (snap_JumpDrawBits(pState) & JD_SPECIAL))
		return 0;
	if (snap_FrameCalls(pState) == 0)
		return snap_JumpTargets(pState, pActor, pOut, 0, max);
	int n = 0;
	for (int i = 0; i < snap_FrameCalls(pState); ++i)
	{
		const FState call = g_frameCalls.call(pState, i);
		if (call.ActionFunc == g_cosJump)
			n = snap_JumpTargets(&call, pActor, pOut, n, max);
	}
	return n;
}

static FxExpression* snap_CosConstParam(const FState* pState, int param);

bool zx::netsnapshot::IsServerDeathState(const FState* pState)
{
	if ((pState == NULL) || (pState->ActionFunc == NULL))
		return false;
	snap_CosFindFuncs();
	return (g_cosDie != NULL) && (pState->ActionFunc == g_cosDie);
}

bool zx::netsnapshot::IsMirrorCheckState(const FState* pState)
{
	if ((pState == NULL) || (pState->ActionFunc == NULL))
		return false;
	snap_CosFindFuncs();
	for (unsigned int i = 0; i < countof(g_cosMirrorChecks); ++i)
		if (g_cosMirrorChecks[i] == pState->ActionFunc)
			return true;
	return false;
}

bool zx::netsnapshot::IsClientScriptState(const FState* pState)
{
	snap_CosFindFuncs();
	return (pState != NULL) && (g_cosClientScript != NULL) && (pState->ActionFunc == g_cosClientScript);
}

bool zx::netsnapshot::MirrorRunsCall(const FState* pCall)
{
	// [Doruk-Aksoy] A range check too, its jump held and run once with the rest.
	if (IsSpawnerState(pCall) || IsMirrorCheckState(pCall))
		return true;
	snap_CosFindFuncs();
	return (pCall != NULL) && (g_cosJump != NULL) && (pCall->ActionFunc == g_cosJump);
}

bool zx::netsnapshot::IsSetterState(const FState* pState)
{
	if ((pState == NULL) || (pState->ActionFunc == NULL))
		return false;
	// [Kaori-Chani] A { } block sets one by an assignment, or by a call that does.
	if ((g_frameCalls.assigns != NULL) && g_frameCalls.assigns(pState))
		return true;
	if (snap_FrameCalls(pState) > 0)
	{
		for (int i = 0; i < snap_FrameCalls(pState); ++i)
		{
			const FState call = g_frameCalls.call(pState, i);
			if (IsSetterState(&call))
				return true;
		}
		return false;
	}
	snap_CosFindFuncs();
	for (unsigned int i = 0; i < countof(g_cosSetters); ++i)
		if ((g_cosSetters[i] != NULL) && (g_cosSetters[i] == pState->ActionFunc))
			return true;
	return false;
}

bool zx::netsnapshot::MirrorRunsSetter(const AActor* pActor, const FState* pState)
{
	unsigned int first = 0, words = 0;
	return (pActor != NULL) && IsSetterState(pState)
		&& UserVarWords(pActor->GetClass(), first, words);
}

// The action's own tests, in its order (thingdef_codeptr.cpp ZX_SpawnProjectile): the client
// gate on the raw class parameter, then the aim pointer (parameter 6) unless aim mode 2.
int zx::netsnapshot::MissileNeedsAim(const AActor* pSelf, const FState* pState)
{
	if ((pSelf == NULL) || (pState == NULL) || (pState->ActionFunc == NULL))
		return SNAP_AIM_NONE;
	// [Doruk-Aksoy] A { } block's missile calls together.
	if (snap_FrameCalls(pState) > 0)
	{
		int need = SNAP_AIM_NONE;
		for (int i = 0; i < snap_FrameCalls(pState); ++i)
		{
			const FState call = g_frameCalls.call(pState, i);
			need = ComputeCombinedAimNeed(need, MissileNeedsAim(pSelf, &call));
		}
		return need;
	}
	snap_CosFindFuncs();
	const actionf_p func = pState->ActionFunc;
	if (((g_cosCustomMissile == NULL) || (func != g_cosCustomMissile))
		&& ((g_cosSpawnProjectile == NULL) || (func != g_cosSpawnProjectile)))
		return SNAP_AIM_NONE;
	FxExpression* pClass = snap_CosConstParam(pState, 0);
	if (pClass == NULL)
		return SNAP_AIM_UNKNOWN;
	const PClass* pSpawn = pClass->EvalExpression(NULL).GetClass();
	if (NETWORK_ShouldActorNotBeSpawned(pSelf, pSpawn))
		return SNAP_AIM_NONE;
	FxExpression* pFlags = snap_CosConstParam(pState, 4);
	FxExpression* pPtr = snap_CosConstParam(pState, 6);
	const int aimMode = (pFlags != NULL) ? (pFlags->EvalExpression(NULL).GetInt() & 3) : 0;
	const int ptr = (pPtr != NULL) ? pPtr->EvalExpression(NULL).GetInt() : 0;
	return ComputeAimNeed(pFlags != NULL, aimMode, pPtr != NULL, ptr);
}

// [Doruk-Aksoy] Whether any frame a class owns or can reach passes, since a DEHACKED patch's frames are in no class's own list.
bool zx::netsnapshot::AnyReachableState(const PClass* pType, const std::function<bool(const FState*)>& test)
{
	TArray<const FState*> work;
	TArray<const FStateLabels*> labels;
	for (const PClass* p = pType; (p != NULL) && (p != RUNTIME_CLASS(AActor)); p = p->ParentClass)
	{
		if (p->ActorInfo == NULL)
			continue;
		for (int s = 0; s < p->ActorInfo->NumOwnedStates; ++s)
			work.Push(&p->ActorInfo->OwnedStates[s]);
	}
	if ((pType->ActorInfo != NULL) && (pType->ActorInfo->StateList != NULL))
		labels.Push(pType->ActorInfo->StateList);
	for (unsigned int l = 0; l < labels.Size(); ++l)
	{
		const FStateLabels* const pList = labels[l];
		for (int k = 0; k < pList->NumLabels; ++k)
		{
			if (pList->Labels[k].State != NULL)
				work.Push(pList->Labels[k].State);
			if (pList->Labels[k].Children != NULL)
				labels.Push(pList->Labels[k].Children);
		}
	}
	FActorInfo* const pBase = RUNTIME_CLASS(AActor)->ActorInfo;
	TMap<const FState*, bool> seen;
	while (work.Size() > 0)
	{
		const FState* pState = NULL;
		work.Pop(pState);
		for (; pState != NULL; pState = pState->NextState)
		{
			if (pBase->OwnsState(pState) || (seen.CheckKey(pState) != NULL))
				break;
			seen[pState] = true;
			if (test(pState))
				return true;
			FState* targets[SNAP_JUMP_TARGETS];
			const int n = zx::netsnapshot::StateJumpTargets(pState, pType, targets, SNAP_JUMP_TARGETS);
			for (int t = 0; t < n; ++t)
				work.Push(targets[t]);
		}
	}
	return false;
}

bool zx::netsnapshot::ClassSpawns(const PClass* pType)
{
	if (pType == NULL)
		return false;
	const unsigned int idx = pType->getActorNetworkIndex();
	if (g_classSpawns == NULL)
	{
		g_classSpawns = new BYTE[SNAP_MAXID];
		memset(g_classSpawns, 0, SNAP_MAXID);
	}
	if ((idx != 0) && (g_classSpawns[idx] != 0))
		return g_classSpawns[idx] == 2;
	const bool bSpawns = AnyReachableState(pType, [](const FState* pState) { return IsSpawnerState(pState); });
	if (idx != 0)
		g_classSpawns[idx] = bSpawns ? 2 : 1;
	return bSpawns;
}

// [Kaori-Chani] By class index, 2 for a class with a frame a mirror may draw A_Jump in, 1 without.
static BYTE* g_classDraws = NULL;

bool zx::netsnapshot::ClassMirrorRuns(const PClass* pType)
{
	if (ClassSpawns(pType))
		return true;
	if (pType == NULL)
		return false;
	const unsigned int idx = pType->getActorNetworkIndex();
	if (g_classDraws == NULL)
	{
		g_classDraws = new BYTE[SNAP_MAXID];
		memset(g_classDraws, 0, SNAP_MAXID);
	}
	if ((idx != 0) && (g_classDraws[idx] != 0))
		return g_classDraws[idx] == 2;
	const bool bDraws = AnyReachableState(pType, snap_JumpDrawFrameFast);
	if (idx != 0)
		g_classDraws[idx] = bDraws ? 2 : 1;
	return bDraws;
}

int zx::netsnapshot::HealthBase(const PClass* pType)
{
	const AActor* const pDef = (pType != NULL) ? GetDefaultByType(pType) : NULL;
	if (pDef == NULL)
		return 0;
	const int defhealth = pDef->health;
	if (((pDef->flags3 & MF3_ISMONSTER) == 0) || (defhealth == 0))
		return defhealth;
	// [Kaori-Chani] SpawnHealth's unfriendly branch, without the actor's own start health or flags.
	const int adj = FixedMul(defhealth, G_SkillProperty(SKILLP_MonsterHealth));
	return (adj <= 0) ? 1 : adj;
}

WORD zx::netsnapshot::EnterTarget(unsigned int id)
{
	return ((g_targetAtId != NULL) && (id < SNAP_MAXID)) ? g_targetAtId[id] : (WORD)0;
}

BYTE zx::netsnapshot::EnterTargetGen(unsigned int id)
{
	return ((g_targetGenAtId != NULL) && (id < SNAP_MAXID)) ? g_targetGenAtId[id] : (BYTE)0;
}

const SnapVelFrac* zx::netsnapshot::EnterVelFrac(unsigned int id)
{
	return ((g_hasVelFrac != NULL) && (id < SNAP_MAXID) && g_hasVelFrac[id])
		? &g_velFracAtId[id] : NULL;
}

// A state parameter that is a constant, or NULL.
static FxExpression* snap_CosConstParam(const FState* pState, int param)
{
	FxExpression* pExpr = StateParams.Get(pState->ParameterIndex - 1 + param);
	return ((pExpr != NULL) && pExpr->isConstant()) ? pExpr : NULL;
}

int zx::netsnapshot::StateSetsStay(const FState* pState)
{
	snap_CosFindFuncs();
	if ((pState == NULL) || (g_cosSetTics == NULL) || (pState->ActionFunc != g_cosSetTics))
		return -1;
	FxExpression* const pTics = snap_CosConstParam(pState, 0);
	return (pTics != NULL) ? pTics->EvalExpression(NULL).GetInt() : -1;
}

// [Doruk-Aksoy] An action's DECORATE declaration, cached by function, NULL for one not declared on Actor.
static TMap<uintptr_t, const PSymbolActionFunction*> g_actionDecls;

static const PSymbolActionFunction* snap_ActionDecl(actionf_p func)
{
	const uintptr_t key = reinterpret_cast<uintptr_t>(func);
	const PSymbolActionFunction* const* pHit = g_actionDecls.CheckKey(key);
	if (pHit != NULL)
		return *pHit;
	const char* const name = FindFunctionName(func);
	const PSymbolActionFunction* const pDecl = (name != NULL) ? FindGlobalActionFunction(name) : NULL;
	g_actionDecls[key] = pDecl;
	return pDecl;
}

// [Doruk-Aksoy] The arguments given to a variadic action, as its first slot counts them, 0 for one that is not.
static int snap_GivenArgs(const FState* pState, const char* letters)
{
	FxExpression* const pCount = ComputeArgsVariadic(letters) ? snap_CosConstParam(pState, 0) : NULL;
	return (pCount != NULL) ? pCount->EvalExpression(NULL).GetInt() : 0;
}

// [Doruk-Aksoy] Whether any parameter of a frame's one action passes, each asked by its place in StateParams.
template <typename Test> static bool snap_AnyActionParam(const FState* pState, const Test& test)
{
	const PSymbolActionFunction* const pDecl = snap_ActionDecl(pState->ActionFunc);
	if ((pDecl == NULL) || (pState->ParameterIndex <= 0))
		return false;
	const char* const letters = pDecl->Arguments.GetChars();
	const int count = ComputeArgSlotCount(letters, snap_GivenArgs(pState, letters));
	for (int i = 0; i < count; ++i)
		if (test((unsigned int)(pState->ParameterIndex - 1 + i)))
			return true;
	return false;
}

// [Doruk-Aksoy] By state, whether running it runs a special.
static TMap<const FState*, bool> g_specialStates;

bool zx::netsnapshot::StateRunsSpecial(const FState* pState)
{
	if ((pState == NULL) || (pState->ActionFunc == NULL))
		return false;
	const bool* const pKnown = g_specialStates.CheckKey(pState);
	if (pKnown != NULL)
		return *pKnown;
	const bool bRuns = ((g_frameCalls.specials != NULL) && g_frameCalls.specials(pState))
		|| snap_AnyActionParam(pState, [](unsigned int i) { return StateParams.SpecialCallOwner(i) != NULL; });
	g_specialStates[pState] = bRuns;
	return bRuns;
}

int zx::netsnapshot::StateJumpTargets(const FState* pState, const PClass* pType, FState** out, int maxOut)
{
	if ((pState == NULL) || (pState->ActionFunc == NULL) || (out == NULL) || (maxOut <= 0))
		return 0;
	// [Doruk-Aksoy] A { } block names every state its calls do.
	if (snap_FrameCalls(pState) > 0)
	{
		int n = 0;
		for (int i = 0; (i < snap_FrameCalls(pState)) && (n < maxOut); ++i)
		{
			const FState call = g_frameCalls.call(pState, i);
			n += StateJumpTargets(&call, pType, out + n, maxOut - n);
		}
		return n;
	}
	const PSymbolActionFunction* const pDecl = snap_ActionDecl(pState->ActionFunc);
	if ((pDecl == NULL) || (pState->ParameterIndex <= 0))
		return 0;
	const char* const letters = pDecl->Arguments.GetChars();
	int slots[SNAP_JUMP_TARGETS];
	const int count = ComputeStateArgSlots(letters, snap_GivenArgs(pState, letters), slots, SNAP_JUMP_TARGETS);
	int n = 0;
	for (int k = 0; (k < count) && (n < maxOut); ++k)
	{
		FxExpression* const pLabel = StateParams.Get(pState->ParameterIndex - 1 + slots[k]);
		FxMultiNameState* const pNamed = (pLabel != NULL) ? pLabel->AsMultiNameState() : NULL;
		FState* const pTarget = (pNamed != NULL) ? pNamed->FindIn(pType)
			: ((pLabel != NULL) && pLabel->isConstant()) ? pLabel->EvalExpression(NULL).GetState() : NULL;
		// [Doruk-Aksoy] A_Chase's -1 stands for the monster's own attack states and is no frame.
		if ((pTarget != NULL) && (pTarget != (FState*)(intptr_t)-1))
			out[n++] = pTarget;
	}
	return n;
}

// [Kaori-Chani] StateJumpTargets' states, of any class: whether a frame's calls name one at all.
static bool snap_FrameNamesStates(const FState* pState)
{
	for (int i = 0; i < snap_FrameCalls(pState); ++i)
	{
		const FState call = g_frameCalls.call(pState, i);
		if (snap_FrameNamesStates(&call))
			return true;
	}
	const PSymbolActionFunction* const pDecl = ((snap_FrameCalls(pState) > 0)
		|| (pState->ActionFunc == NULL)) ? NULL : snap_ActionDecl(pState->ActionFunc);
	if ((pDecl == NULL) || (pState->ParameterIndex <= 0))
		return false;
	const char* const letters = pDecl->Arguments.GetChars();
	int slots[SNAP_JUMP_TARGETS];
	const int count = ComputeStateArgSlots(letters, snap_GivenArgs(pState, letters), slots,
		SNAP_JUMP_TARGETS);
	for (int k = 0; k < count; ++k)
	{
		FxExpression* const pLabel = StateParams.Get(pState->ParameterIndex - 1 + slots[k]);
		const bool bNamed = (pLabel != NULL) && (pLabel->AsMultiNameState() != NULL);
		const FState* const pTo = bNamed ? pState : ((pLabel != NULL) && pLabel->isConstant())
			? pLabel->EvalExpression(NULL).GetState() : NULL;
		if ((pTo != NULL) && (pTo != (const FState*)(intptr_t)-1))
			return true;
	}
	return false;
}

static BYTE snap_ClassifyCosmetic(const PClass* pType);

// True if one state's action cannot affect play; otherwise why and what.
// pSelf is the class being classified: spawning itself is not a cycle.
static bool snap_CosActionOk(const PClass* pSelf, const FState* pState, const char*& why, const char*& what)
{
	const actionf_p func = pState->ActionFunc;
	if (func == NULL)
		return true;
	// [Doruk-Aksoy] A { } block is as safe as every call in it.
	if (snap_FrameCalls(pState) > 0)
	{
		for (int i = 0; i < snap_FrameCalls(pState); ++i)
		{
			const FState call = g_frameCalls.call(pState, i);
			if (snap_CosActionOk(pSelf, &call, why, what) == false)
				return false;
		}
		return true;
	}
	for (unsigned int i = 0; i < g_cosSafe.Size(); ++i)
		if (g_cosSafe[i] == func)
			return true;

	for (unsigned int i = 0; i < countof(g_cosSpawners); ++i)
	{
		const SnapCosSpawner& sp = g_cosSpawners[i];
		if ((sp.func == NULL) || (sp.func != func))
			continue;
		if (sp.flagsParam >= 0)
		{
			FxExpression* pFlags = snap_CosConstParam(pState, sp.flagsParam);
			if (pFlags == NULL)
			{
				why = "spawns with computed flags in";
				what = sp.name;
				return false;
			}
			const int flags = pFlags->EvalExpression(NULL).GetInt();
			if (flags & sp.clientBit)
				return true;		// client-side spawn: the server never makes it
			if (flags & sp.telefragBit)
			{
				why = "telefrags with";
				what = sp.name;
				return false;
			}
		}
		if (sp.tidParam >= 0)
		{
			FxExpression* pTid = snap_CosConstParam(pState, sp.tidParam);
			if ((pTid == NULL) || (pTid->EvalExpression(NULL).GetInt() != 0))
			{
				why = "gives its spawn a tid with";
				what = sp.name;
				return false;
			}
		}
		const PClass* pSpawn = NULL;
		if (sp.fixedClass != NULL)
			pSpawn = PClass::FindClass(sp.fixedClass);
		else
		{
			FxExpression* pClass = snap_CosConstParam(pState, sp.classParam);
			if (pClass == NULL)
			{
				why = "spawns a computed class with";
				what = sp.name;
				return false;
			}
			pSpawn = pClass->EvalExpression(NULL).GetClass();
		}
		if ((pSpawn == NULL) || (pSpawn->ActorInfo == NULL))
			return true;			// spawns nothing
		pSpawn = pSpawn->ActorInfo->GetReplacement()->Class;
		if (pSpawn == pSelf)
			return true;			// itself: its other states still decide
		// +CLIENTSIDEONLY is the author's word; +NONETID is not (a server helper).
		if (GetDefaultByType(pSpawn)->NetworkFlags & NETFL_CLIENTSIDEONLY)
			return true;
		const BYTE v = snap_ClassifyCosmetic(pSpawn);
		if (v == SNAPCOS_INERT)
			return true;
		why = (v == SNAPCOS_VISITING) ? "spawns, in a cycle," : "spawns networked";
		what = pSpawn->TypeName.GetChars();
		return false;
	}

	// [Doruk-Aksoy] A_ClientsideACSExecute takes no map, and runs on this one.
	const bool bClientScript = (g_cosClientScript != NULL) && (func == g_cosClientScript);
	if (bClientScript || (func == g_cosAcsNamed[0]) || (func == g_cosAcsNamed[1]))
	{
		const char* const pAction = bClientScript ? "A_ClientsideACSExecute" : "ACS_NamedExecute";
		FxExpression* pName = snap_CosConstParam(pState, 0);
		FxExpression* pMap = bClientScript ? NULL : snap_CosConstParam(pState, 1);
		FName name = NAME_None;
		bool bClientSide = false;
		if (pName != NULL)
		{
			name = pName->EvalExpression(NULL).GetName();
			FBehavior* pModule = NULL;
			const ScriptPtr* pScript = FBehavior::StaticFindScript(-int(name), pModule);
			bClientSide = (pScript != NULL) && (pScript->Flags & SCRIPTF_ClientSide);
		}
		switch (ComputeCosScriptCall(bClientScript == false,
			(pMap != NULL) && (pMap->EvalExpression(NULL).GetInt() == 0), pName != NULL, bClientSide))
		{
		case SNAPSCRIPT_OK:
			return true;
		case SNAPSCRIPT_OTHERMAP:
			why = "runs a script on another or computed map with";
			what = pAction;
			return false;
		case SNAPSCRIPT_SERVER:
			why = "runs server script";
			what = name.GetChars();
			return false;
		default:
			why = "runs a computed script with";
			what = pAction;
			return false;
		}
	}

	why = "calls";
	what = FindFunctionName(func);
	if (what == NULL)
		what = "an unnamed action function";
	return false;
}

static BYTE snap_CosFail(unsigned int id, const char* why, const char* what)
{
	g_cosVerdict[id] = SNAPCOS_NETWORKED;
	g_cosWhy[id] = why;
	g_cosWhat[id] = what;
	return SNAPCOS_NETWORKED;
}

static BYTE snap_ClassifyCosmetic(const PClass* pType)
{
	if ((pType == NULL) || (pType->ActorInfo == NULL))
		return SNAPCOS_NETWORKED;
	// Index 0 is shared by every class without one (DynamicLight and its
	// children), so it cannot hold a verdict; none of them reach the wire.
	const unsigned int id = pType->getActorNetworkIndex();
	if ((id == 0) || (id >= SNAP_MAXID))
		return SNAPCOS_NETWORKED;
	if (g_cosVerdict[id] != SNAPCOS_UNKNOWN)
		return g_cosVerdict[id];
	g_cosVerdict[id] = SNAPCOS_VISITING;

	const AActor* pDef = GetDefaultByType(pType);
	if (pDef->NetworkFlags & NETFL_SERVERSIDEONLY)
		return snap_CosFail(id, "is", "server-side only");
	// [Doruk-Aksoy] features/actor-sync: a copy with no NetID could never be told its keys.
	if (pType->ActorInfo->FuaSyncKeys != NULL)
		return snap_CosFail(id, "has", "synced keys");
	// Recorded for the row; the test below ignores them.
	if (pDef->NetworkFlags & NETFL_CLIENTSIDEONLY)
		g_cosFlags[id] |= SNAPCOSF_CLIENTSIDE;
	if (pDef->NetworkFlags & NETFL_NONETID)
		g_cosFlags[id] |= SNAPCOSF_NONETID;

	// Engine code finds markers by class (P_GetPushThing, P_SelectTeleDest),
	// and a client pusher resolves its source by NetID.
	for (unsigned int k = 0; k < countof(g_cosMarkerTypes); ++k)
		if ((g_cosMarkerTypes[k] != NULL) && pType->IsDescendantOf(g_cosMarkerTypes[k]))
		{
			g_cosFlags[id] |= SNAPCOSF_MARKER;
			return snap_CosFail(id, "is", "a marker");
		}

	// Play flags first, needing no state walk, and solid last.
	if (pDef->flags & MF_SHOOTABLE)					return snap_CosFail(id, "is", "shootable");
	if (pDef->flags & MF_MISSILE)
	{
		// +CLIENTSIDEONLY only: a non-ripper with no damage, poison or
		// +FORCEPAIN returns from PIT_CheckThing before P_DamageMobj.
		if (((pDef->NetworkFlags & NETFL_CLIENTSIDEONLY) == 0) || (pDef->Damage != 0)
			|| (pDef->Ext().PoisonDamage > 0) || (pDef->flags2 & MF2_RIP) || (pDef->flags6 & MF6_FORCEPAIN))
			return snap_CosFail(id, "is", "a missile");
		g_cosFlags[id] |= SNAPCOSF_MISSILE;
	}
	if (pDef->flags & MF_SPECIAL)					return snap_CosFail(id, "is", "a pickup");
	if (pDef->flags & MF_PICKUP)					return snap_CosFail(id, "is", "a picker-up");
	if (pDef->flags & (MF_COUNTKILL | MF_COUNTITEM))	return snap_CosFail(id, "is", "counted");
	if (pDef->flags2 & MF2_PUSHABLE)				return snap_CosFail(id, "is", "pushable");
	if (pDef->flags3 & MF3_ISMONSTER)				return snap_CosFail(id, "is", "a monster");
	if (((pDef->flags6 & MF6_NOTRIGGER) == 0)
		&& (pDef->flags2 & (MF2_MCROSS | MF2_PCROSS | MF2_PUSHWALL | MF2_IMPACT)))
		return snap_CosFail(id, "can", "activate lines");
	if (pDef->Damage != 0)							return snap_CosFail(id, "has", "damage");
	if (pType->IsDescendantOf(RUNTIME_CLASS(AInventory)))	return snap_CosFail(id, "is", "inventory");
	if (pType->IsDescendantOf(RUNTIME_CLASS(APlayerPawn)))	return snap_CosFail(id, "is", "a player");
	// Native code (a pusher, a sector action, a spawner's Tick) is invisible to
	// a state walk, so only DECORATE classes built on AActor itself qualify.
	const PClass* pNative = pType;
	while ((pNative != NULL) && pNative->bRuntimeClass)
		pNative = pNative->ParentClass;
	if ((pNative != NULL) && (pNative != RUNTIME_CLASS(AActor)))
		return snap_CosFail(id, "has native code from", pNative->TypeName.GetChars());
	for (const PClass* p = pType; (p != NULL) && (p != RUNTIME_CLASS(AActor)); p = p->ParentClass)
		if (g_cosSpecialOwners.CheckKey(p) != NULL)
			return snap_CosFail(id, "runs a special or script in an expression, in", p->TypeName.GetChars());

	// Every state it can reach, its ancestors' and its labels' included,
	// but not AActor's generic ones.
	FActorInfo* const pBase = RUNTIME_CLASS(AActor)->ActorInfo;
	TArray<const FState*> work;
	for (const PClass* p = pType; (p != NULL) && (p != RUNTIME_CLASS(AActor)); p = p->ParentClass)
	{
		if (p->ActorInfo == NULL)
			continue;
		for (int s = 0; s < p->ActorInfo->NumOwnedStates; ++s)
			work.Push(&p->ActorInfo->OwnedStates[s]);
	}
	TArray<const FStateLabels*> labels;
	if (pType->ActorInfo->StateList != NULL)
		labels.Push(pType->ActorInfo->StateList);
	for (unsigned int l = 0; l < labels.Size(); ++l)
	{
		const FStateLabels* pList = labels[l];
		for (int k = 0; k < pList->NumLabels; ++k)
		{
			if (pList->Labels[k].State != NULL)
				work.Push(pList->Labels[k].State);
			if (pList->Labels[k].Children != NULL)
				labels.Push(pList->Labels[k].Children);
		}
	}

	TMap<const FState*, bool> seen;
	while (work.Size() > 0)
	{
		const FState* pState = NULL;
		work.Pop(pState);
		for (; pState != NULL; pState = pState->NextState)
		{
			if (pBase->OwnsState(pState) || (seen.CheckKey(pState) != NULL))
				break;
			seen[pState] = true;

			const char* why = NULL;
			const char* what = NULL;
			if (snap_CosActionOk(pType, pState, why, what) == false)
				return snap_CosFail(id, why, what);
		}
	}

	// Last, so a class failing on nothing else is counted (layer 1's sizing).
	if (pDef->flags & MF_SOLID)
	{
		g_cosFlags[id] |= SNAPCOSF_SOLIDONLY;
		return snap_CosFail(id, "is", "solid");
	}

	g_cosVerdict[id] = SNAPCOS_INERT;
	g_cosWhy[id] = "inert";
	g_cosWhat[id] = "";
	return SNAPCOS_INERT;
}

// Classes an ACS string names (layer 1): lookups by class name run on the
// server's copies, so a named row-1 class is to keep one.
namespace zx { namespace netsnapshot {
unsigned int g_cosAcsClasses = 0, g_cosAcsRow1 = 0;
}} // namespace zx::netsnapshot

static void snap_CosMarkAcsNamed(const PClass* pType)
{
	const unsigned int id = pType->getActorNetworkIndex();
	if ((id == 0) || (id >= SNAP_MAXID) || (g_cosFlags[id] & SNAPCOSF_ACSNAMED))
		return;
	if (snap_CosRow(id) == SNAPCOS_ROW_GONE)
		++g_cosAcsRow1;
	g_cosFlags[id] |= SNAPCOSF_ACSNAMED;
	++g_cosAcsClasses;
}

// Every loaded module's string table; runtime strings (StrParam) are not seen.
static void snap_CosScanAcs()
{
	g_cosAcsClasses = g_cosAcsRow1 = 0;
	for (int lib = 0; ; ++lib)
	{
		const FBehavior* pModule = FBehavior::StaticGetModule(lib);
		if (pModule == NULL)
			break;
		for (DWORD i = 0; ; ++i)
		{
			const char* psz = pModule->LookupString(i);
			if (psz == NULL)
				break;
			const PClass* pType = PClass::FindClass(psz);
			if ((pType == NULL) || (pType->ActorInfo == NULL) || !pType->IsDescendantOf(RUNTIME_CLASS(AActor)))
				continue;
			snap_CosMarkAcsNamed(pType);
			snap_CosMarkAcsNamed(pType->ActorInfo->GetReplacement()->Class);
		}
	}
}

// Classify every actor class, once per map.
void zx::netsnapshot::snap_CosEnsure()
{
	if (g_cosReady && (g_cosStamp == g_snapMapStamp))
		return;
	// Timed: the first pass can run inside an action function mid-tic.
	const tictime_raw_t start = TIC_GetRawCounter();
	snap_CosInit();
	g_cosMarkerTypes[0] = PClass::FindClass(NAME_PointPusher);
	g_cosMarkerTypes[1] = PClass::FindClass(NAME_PointPuller);
	g_cosMarkerTypes[2] = PClass::FindClass(NAME_TeleportDest);
	for (unsigned int i = 0; i < PClass::m_Types.Size(); ++i)
	{
		const PClass* pType = PClass::m_Types[i];
		if ((pType != NULL) && (pType->ActorInfo != NULL) && pType->IsDescendantOf(RUNTIME_CLASS(AActor)))
			snap_ClassifyCosmetic(pType);
	}
	snap_CosScanAcs();
	g_cosClassifyMS = snap_RawToMS((QWORD)(TIC_GetRawCounter() - start));
	g_cosReady = true;
	g_cosStamp = g_snapMapStamp;
}

// The class's row in the events note's table; the blood row is decided by the
// spawn site (NoteBloodSpawn), not here.
BYTE zx::netsnapshot::snap_CosRow(unsigned int id)
{
	if ((id == 0) || (id >= SNAP_MAXID) || (g_cosVerdict == NULL))
		return SNAPCOS_ROW_NONE;
	const BYTE fl = g_cosFlags[id];
	return (BYTE)ComputeCosRow(g_cosVerdict[id] == SNAPCOS_INERT, (fl & SNAPCOSF_CLIENTSIDE) != 0,
		(fl & SNAPCOSF_NONETID) != 0, (fl & SNAPCOSF_ACSNAMED) != 0);
}

bool zx::netsnapshot::snap_CosIsCosmetic(unsigned int id)
{
	return snap_CosRow(id) != SNAPCOS_ROW_NONE;
}

// The client copy gets NETFL_CLIENTSIDEONLY, so it makes its own sounds and
// children, and the server copy carries the suppression flag.
static bool snap_CosRowFlagsCopy(BYTE row)
{
	return (row == SNAPCOS_ROW_GONE) || (row == SNAPCOS_ROW_KEPT) || (row == SNAPCOS_ROW_INERT);
}

// NetIDs taken by what a cosmetic actor's action spawned, per child class,
// reset with the report window.
AActor* g_pSnapActionSelf = NULL;
namespace zx { namespace netsnapshot {
unsigned int* g_cosInheritByClass = NULL;	// networked children, by class
unsigned int g_cosInheritTotal = 0;			// networked children
unsigned int g_cosInheritOverlap = 0;		// cosmetic children: already layer 1
}} // namespace zx::netsnapshot

void zx::netsnapshot::NoteSpawnNetID(AActor* pActor)
{
	if (NETWORK_GetState() != NETSTATE_SERVER)
		return;
	AActor* const pSpawner = g_pSnapActionSelf;
	if ((pSpawner == NULL) || (pActor == NULL) || (pSpawner == pActor))
		return;
	snap_CosEnsure();
	if (snap_CosIsCosmetic(pSpawner->GetClass()->getActorNetworkIndex()) == false)
		return;
	const unsigned int id = pActor->GetClass()->getActorNetworkIndex();
	if ((id == 0) || (id >= SNAP_MAXID))
		return;
	// Only a networked child counts, a cosmetic one being classified.
	if (snap_CosIsCosmetic(id))
	{
		++g_cosInheritOverlap;
		return;
	}
	if (g_cosInheritByClass == NULL)
	{
		g_cosInheritByClass = new unsigned int[SNAP_MAXID];
		memset(g_cosInheritByClass, 0, SNAP_MAXID * sizeof(unsigned int));
	}
	++g_cosInheritByClass[id];
	++g_cosInheritTotal;
}

//*****************************************************************************
//	COSMETIC EVENTS
//
// Mode 1 counts what the event route would send; mode 2 sends it, and each
// client makes its own copy.

// Per routed actor from Spawn to Destroy, which alone drops it, or a reused
// address would inherit the entry.
enum
{
	SNAPCOSM_TICK		= 1,	// spawned from native Tick code, not an action
	SNAPCOSM_BYCOPY		= 2,	// the spawner's client copy makes it (layer 2)
	SNAPCOSM_BLOOD		= 4,	// a blood site: its event goes at the call
	SNAPCOSM_RIPPER		= 8,	// ripper blood: a generic event whatever its spawner
	SNAPCOSM_UNTOLD		= 16,	// P_SpawnPuff told no client: counted, still an event
	SNAPCOSM_FLUSHED	= 32,
	SNAPCOSM_HELD		= 64,	// flushed, its event held for a server script
	SNAPCOSM_SCRIPT		= 128,	// a server script has it as activator
};
namespace {
struct SnapCosMark
{
	BYTE		row;
	BYTE		flags;
	signed char	shooter;	// the player whose own puff this is, predicted; -1
	BYTE		tidRule;	// the TID rule's reason at the flush (layer 1), 0 none
	bool		bAcs;		// spawned by DLevelScript::DoSpawn
	bool		bRef;		// [Doruk-Aksoy] a script took its reference before the flush
	int			heldTic;	// the tic its hold began
	int			spawnTic;
	DThinker*	spawner;	// read only at its children's flush, in the same pass
};
}
static TMap<DThinker*, SnapCosMark> g_cosMarks;
// Copies the TID rule refused at their flush this pump, for their children's.
static TMap<DThinker*, bool> g_ceRefused;
namespace zx { namespace netsnapshot {
TArray<AActor*> g_ceHeld;	// for the deadline
}} // namespace zx::netsnapshot
// The row by NetID, for the snapshot's records; set at every spawn, so a
// reused id describes its newest owner.
static BYTE*		g_cosNetRow = NULL;

// The largest generic event; the command's own header is in report.h.
#define SNAP_COSEVENT_MAXBYTES	( SNAP_COSE_GENERIC_MAX + 1 )
namespace {
struct SnapCosEvent
{
	fixed_t		x, y, z;
	int			tic;			// gametic it was made, for its age within the pump
	WORD		originator;		// blood: the NetID the client must resolve
	BYTE		kind;
	BYTE		len;
	signed char	shooter;
	BYTE		data[SNAP_COSEVENT_MAXBYTES];	// the flags byte first; the age goes in at the pump
};
}
static TArray<SnapCosEvent> g_ceEvents;	// this pump's
static unsigned int	g_cePumpTics = 1;	// tics the pump simulated
// Per client: bytes saved while quiet, and the last pump's overflow, carried
// one pump.
static unsigned int	g_ceBank[MAXPLAYERS];
static TArray<SnapCosEvent> g_ceCarry[MAXPLAYERS];
static TArray<SnapCosEvent> g_ceCarryNext;

// Report counters, per tic on the spawn side and per client per tic otherwise.
namespace zx { namespace netsnapshot {
QWORD		g_ceGeneric[SNAPCOS_ROWS];	// generic events by row
QWORD		g_ceBlood = 0, g_ceSplatter = 0;
QWORD		g_ceByCopy = 0, g_ceDiedEarly = 0, g_ceUntold = 0, g_ceFromTick = 0;
QWORD		g_ceVelBig = 0, g_ceVelSmall = 0, g_ceStateByte = 0, g_ceStateOutside = 0;
QWORD		g_ceExtras = 0, g_ceRelaxed = 0, g_ceRemoved = 0;
unsigned int* g_ceNotInertByClass = NULL;	// rows 2 and 4, by class
QWORD		g_ceClientTics = 0, g_ceKept = 0, g_ceCulled = 0, g_ceShooterSkips = 0;
QWORD		g_ceWanted = 0, g_ceSent = 0, g_ceCapDropped = 0, g_cePumpsCapped = 0;
QWORD		g_ceClientPumps = 0, g_ceAppended = 0, g_ceAlone = 0;
QWORD		g_ceAgeSaturated = 0, g_ceBloodKept = 0, g_ceBloodUnknown = 0;
QWORD		g_ceTodayRecs[SNAPCOS_ROWS], g_ceTodayBytes[SNAPCOS_ROWS];
QWORD		g_ceCarried = 0, g_ceCarryAged = 0, g_ceCarryOver = 0, g_ceBankAtCap = 0;
QWORD		g_ceHeldN = 0, g_ceRelTick = 0, g_ceRelScript = 0, g_ceRelDeadline = 0;
QWORD		g_ceRemovedHeld = 0, g_ceScriptAfter = 0;
// Layer 1, per window: the TID rule (tid, special, args), children left with no
// producer, row-1 copies of ACS-named classes, routed copies alive at a join.
QWORD		g_ceTidRule[SNAPCOSR_COUNT], g_ceOrphaned = 0, g_ceAcsKept = 0;
QWORD		g_ceAcsRouted = 0, g_ceAcsClientSide = 0;	// routed ACS spawns
QWORD		g_ceJoins = 0, g_ceJoinAlive = 0, g_ceJoinWorst = 0;
unsigned int* g_ceAgeByClass = NULL;	// scratch for the report
// Layer 1, per map: networked map things clients could make, why the rest
// could not, and what the listed ones cost the snapshot now.
unsigned int	g_cmNetworked = 0, g_cmListed = 0, g_cmLive = 0, g_cmSolidOnly = 0;
unsigned int	g_cmRefused[4];		// marker, tid, special, args
unsigned int* g_cmListedByClass = NULL;
unsigned int* g_cmSolidByClass = NULL;
static BYTE*		g_cmByNetID = NULL;		// 1: a listed map thing, 2: solid, failing nothing else
QWORD		g_cmTodayRecs = 0, g_cmTodayBytes = 0;
QWORD		g_cmSolidRecs = 0, g_cmSolidBytes = 0;
}} // namespace zx::netsnapshot

void zx::netsnapshot::snap_CosCountersReset()
{
	for (unsigned int r = 0; r < SNAPCOS_ROWS; ++r)
		g_ceGeneric[r] = g_ceTodayRecs[r] = g_ceTodayBytes[r] = 0;
	g_ceBlood = g_ceSplatter = 0;
	g_ceByCopy = g_ceDiedEarly = g_ceUntold = g_ceFromTick = 0;
	g_ceVelBig = g_ceVelSmall = g_ceStateByte = g_ceStateOutside = 0;
	g_ceExtras = g_ceRelaxed = g_ceRemoved = 0;
	if (g_ceNotInertByClass != NULL)
		memset(g_ceNotInertByClass, 0, SNAP_MAXID * sizeof(unsigned int));
	g_ceClientTics = g_ceKept = g_ceCulled = g_ceShooterSkips = 0;
	g_ceWanted = g_ceSent = g_ceCapDropped = g_cePumpsCapped = 0;
	g_ceClientPumps = g_ceAppended = g_ceAlone = 0;
	g_ceAgeSaturated = g_ceBloodKept = g_ceBloodUnknown = 0;
	g_ceCarried = g_ceCarryAged = g_ceCarryOver = g_ceBankAtCap = 0;
	g_ceHeldN = g_ceRelTick = g_ceRelScript = g_ceRelDeadline = 0;
	g_ceRemovedHeld = g_ceScriptAfter = 0;
	for (unsigned int k = 0; k < SNAPCOSR_COUNT; ++k)
		g_ceTidRule[k] = 0;
	g_ceOrphaned = g_ceAcsKept = 0;
	g_ceAcsRouted = g_ceAcsClientSide = 0;
	g_ceJoins = g_ceJoinAlive = g_ceJoinWorst = 0;
	g_cmTodayRecs = g_cmTodayBytes = 0;
	g_cmSolidRecs = g_cmSolidBytes = 0;
}

static void snap_CosMapReset()
{
	g_cmNetworked = g_cmListed = g_cmLive = g_cmSolidOnly = 0;
	for (unsigned int k = 0; k < 4; ++k)
		g_cmRefused[k] = 0;
	if (g_cmByNetID != NULL)
	{
		memset(g_cmByNetID, 0, SNAP_MAXID);
		memset(g_cmListedByClass, 0, SNAP_MAXID * sizeof(unsigned int));
		memset(g_cmSolidByClass, 0, SNAP_MAXID * sizeof(unsigned int));
	}
}

// A client's bank and carried events: a fresh client, or a map whose events
// these are not.
static void snap_CosClientReset(unsigned int client)
{
	if (client >= MAXPLAYERS)
		return;
	g_ceBank[client] = 0;
	g_ceCarry[client].Clear();
}

// Off, on, or a map change: nothing describes live actors any more.
static void snap_CosEventsReset()
{
	g_cosMarks.Clear();
	g_ceRefused.Clear();
	g_ceHeld.Clear();
	g_ceEvents.Clear();
	for (unsigned int c = 0; c < MAXPLAYERS; ++c)
		snap_CosClientReset(c);
	if (g_cosNetRow != NULL)
		memset(g_cosNetRow, SNAPCOS_ROW_NONE, SNAP_MAXID);
	snap_CosCountersReset();
	snap_CosMapReset();
}

// 0 off, 1 report only, 2 act.
CUSTOM_CVAR(Int, fua_snap_cosmetic_events, 2, CVAR_NOSETBYACS)
{
	if ((self < 0) || (self > 2))
	{
		self = clamp<int>(self, 0, 2);
		return;
	}
	snap_CosEventsReset();
}
// Cull distance in map units, its own knob: smoke farther than this from a
// tracer still in view is not shown, a bandwidth trade.
CVAR(Int, fua_snap_cosmetic_dist, 4096, CVAR_NOSETBYACS)
CVAR(Int, fua_snap_cosmetic_bytes, 600, CVAR_NOSETBYACS)	// budget per client per tic simulated

static bool snap_CosActive()
{
	return (fua_snap_cosmetic_events > 0) && snap_GateOn()
		&& (NETWORK_GetState() == NETSTATE_SERVER);
}

// Acting needs the events to reach someone.
static bool snap_CosActs()
{
	return (fua_snap_cosmetic_events >= 2) && fua_snap_send && snap_CosActive();
}

static void snap_CosAlloc()
{
	if (g_cosNetRow != NULL)
		return;
	g_cosNetRow = new BYTE[SNAP_MAXID];
	memset(g_cosNetRow, SNAPCOS_ROW_NONE, SNAP_MAXID);
	g_ceNotInertByClass = new unsigned int[SNAP_MAXID];
	memset(g_ceNotInertByClass, 0, SNAP_MAXID * sizeof(unsigned int));
	g_ceAgeByClass = new unsigned int[SNAP_MAXID];
	g_cmByNetID = new BYTE[SNAP_MAXID];
	g_cmListedByClass = new unsigned int[SNAP_MAXID];
	g_cmSolidByClass = new unsigned int[SNAP_MAXID];
	snap_CosMapReset();
}

// Spawn's spawner: the actor in an action, else the one ticking, else none.
DThinker* g_pSnapTickSelf = NULL;

// [Kaori-Chani] The fast projectile whose Effect is running, else NULL.
static const AActor* g_pSnapTrailSelf = NULL;

void zx::netsnapshot::FastProjectileEffect(AFastProjectile* pProjectile)
{
	const AActor* const pOuter = g_pSnapTrailSelf;
	g_pSnapTrailSelf = pProjectile;
	pProjectile->Effect();
	g_pSnapTrailSelf = pOuter;
}

bool zx::netsnapshot::MakesSmokeTrails()
{
	return ComputeMakesSmokeTrails(NETWORK_GetState() == NETSTATE_SERVER);
}

static bool g_bSnapAcsSpawn = false;	// inside DoSpawn's Spawn

static AActor* snap_CosSpawner()
{
	// No client copy runs server ACS, whatever actor's action started it.
	if (g_bSnapAcsSpawn)
		return NULL;
	if (g_pSnapActionSelf != NULL)
		return g_pSnapActionSelf;
	if ((g_pSnapTickSelf != NULL) && g_pSnapTickSelf->IsKindOf(RUNTIME_CLASS(AActor)))
		return static_cast<AActor*>(g_pSnapTickSelf);
	return NULL;
}

static void snap_CosInsert(AActor* pActor, BYTE row, BYTE flags)
{
	SnapCosMark mark;
	mark.row = row;
	mark.flags = flags;
	mark.shooter = -1;
	mark.tidRule = 0;
	mark.bAcs = false;
	mark.bRef = false;
	mark.heldTic = 0;
	mark.spawnTic = gametic;
	mark.spawner = snap_CosSpawner();
	g_cosMarks.Insert(pActor, mark);
	const unsigned int id = pActor->GetClass()->getActorNetworkIndex();
	if ((g_cosFlags[id] & (SNAPCOSF_CLIENTSIDE | SNAPCOSF_ACSNAMED)) == (SNAPCOSF_CLIENTSIDE | SNAPCOSF_ACSNAMED)
		&& (g_cosVerdict[id] == SNAPCOS_INERT))
		++g_ceAcsKept;
	if ((row == SNAPCOS_ROW_KEPT) || (row == SNAPCOS_ROW_PLAIN))
		++g_ceNotInertByClass[id];
	if (g_cosFlags[id] & SNAPCOSF_MISSILE)
		++g_ceRelaxed;
	if (flags & SNAPCOSM_TICK)
		++g_ceFromTick;
}

// A generic event whose copy is not inert waits for a server script: rows 2
// and 4, and ripper blood.
static bool snap_CosHeldRow(BYTE row)
{
	return (row == SNAPCOS_ROW_KEPT) || (row == SNAPCOS_ROW_PLAIN) || (row == SNAPCOS_ROW_BLOOD);
}

// Whether the client copy runs this copy's actions, their children and sounds
// its own: a flagged copy, not held and not about to be.
static bool snap_CosCopyActs(const SnapCosMark* pMark)
{
	if ((pMark == NULL) || (snap_CosRowFlagsCopy(pMark->row) == false))
		return false;
	if (pMark->flags & SNAPCOSM_HELD)
		return false;
	const bool bGeneric = ((pMark->flags & SNAPCOSM_BLOOD) == 0)
		&& ((pMark->flags & (SNAPCOSM_BYCOPY | SNAPCOSM_RIPPER)) != SNAPCOSM_BYCOPY);
	return (pMark->flags & SNAPCOSM_FLUSHED) || (bGeneric == false) || (snap_CosHeldRow(pMark->row) == false);
}

// [Kaori-Chani] Whether a client makes this spawn alone: the running action, its actor's state's
// own in CallAction, is a fixed row's, and the actor has a NetID, so a client copy runs it too.
static bool snap_CosClientMakes(const AActor* pActor)
{
	const AActor* const pSpawner = g_pSnapActionSelf;
	if ((pSpawner == NULL) || (pSpawner == pActor) || (pSpawner->state == NULL))
		return false;
	snap_CosFindFuncs();
	// [Doruk-Aksoy] Inside a { } block, the call that is running.
	const actionf_p running = (g_frameCalls.running != NULL) ? g_frameCalls.running(pSpawner, pSpawner->state->ActionFunc) : pSpawner->state->ActionFunc;
	bool bFixed = false;
	for (unsigned int i = 0; i < countof(g_cosSpawners); ++i)
		if ((g_cosSpawners[i].fixedClass != NULL) && (g_cosSpawners[i].func != NULL)
			&& (g_cosSpawners[i].func == running))
			bFixed = true;
	return ComputeCosClientMakes(bFixed, pSpawner->NetID != 0);
}

// [Kaori-Chani] Whether an actor is a PowerSpeed's trail, a class a_artifacts.cpp keeps to itself.
static bool snap_IsSpeedTrail(const AActor* pActor)
{
	static const PClass* const pTrail = PClass::FindClass("PlayerSpeedTrail");
	return (pTrail != NULL) && pActor->IsKindOf(pTrail);
}

bool zx::netsnapshot::NoteCosmeticSpawn(AActor* pActor)
{
	if (pActor == NULL)
		return false;
	if (NETWORK_InClientMode())
	{
		CosmeticSpawn(pActor);
		return false;
	}
	// [Doruk-Aksoy] features/actor-sync: nor is one with synced keys ever left to its clients.
	if (zx::actorsync::KeysOf(pActor) != NULL)
		return false;
	// [Kaori-Chani] Whatever its class's flags and the events setting, the server's copy of what a
	// client makes alone takes neither a NetID nor an event.
	if ((NETWORK_GetState() == NETSTATE_SERVER) && snap_CosClientMakes(pActor))
		return true;
	// [Kaori-Chani] Nor does a fast projectile's trail, which its client copy or mirror makes.
	if ((NETWORK_GetState() == NETSTATE_SERVER) && ComputeTrailLeftToClients(snap_GateOn(),
		g_pSnapTrailSelf != NULL, (g_pSnapTrailSelf != NULL) && (g_pSnapTrailSelf->NetID != 0)))
		return true;
	// [Kaori-Chani] Nor does a player's speed trail, which legacy never sent, as its mirror drew
	// nothing.
	if ((NETWORK_GetState() == NETSTATE_SERVER) && snap_GateOn() && snap_IsSpeedTrail(pActor))
		return true;
	if (snap_CosActive() == false)
		return false;
	snap_CosAlloc();
	// A spawn with no spawning actor stays networked, except an ACS one,
	// tested first so a map's own spawns cost no classification.
	AActor* const pSpawner = snap_CosSpawner();
	if (((pSpawner == NULL) && (g_bSnapAcsSpawn == false)) || (pSpawner == pActor))
		return false;
	snap_CosEnsure();
	const BYTE row = snap_CosRow(pActor->GetClass()->getActorNetworkIndex());
	if (row == SNAPCOS_ROW_NONE)
		return false;
	BYTE flags = ((g_pSnapActionSelf == NULL) && (pSpawner != NULL)) ? SNAPCOSM_TICK : 0;
	if ((pSpawner != NULL) && snap_CosCopyActs(g_cosMarks.CheckKey(pSpawner)))
		flags |= SNAPCOSM_BYCOPY;
	snap_CosInsert(pActor, row, flags);
	return snap_CosActs();
}

void zx::netsnapshot::AcsSpawnScope(bool bOn)
{
	g_bSnapAcsSpawn = bOn && (NETWORK_GetState() == NETSTATE_SERVER);
}

void zx::netsnapshot::NoteAcsSpawn(AActor* pActor)
{
	if ((pActor == NULL) || (g_cosMarks.CountUsed() == 0))
		return;
	SnapCosMark* pMark = g_cosMarks.CheckKey(pActor);
	if (pMark == NULL)
		return;
	pMark->bAcs = true;
	++g_ceAcsRouted;
	if (g_cosFlags[pActor->GetClass()->getActorNetworkIndex()] & SNAPCOSF_CLIENTSIDE)
		++g_ceAcsClientSide;
}

void zx::netsnapshot::NoteSpawnRef(AActor* pActor)
{
	if ((pActor == NULL) || (g_cosMarks.CountUsed() == 0))
		return;
	SnapCosMark* pMark = g_cosMarks.CheckKey(pActor);
	if ((pMark != NULL) && ((pMark->flags & SNAPCOSM_FLUSHED) == 0))
		pMark->bRef = true;
}

void zx::netsnapshot::NoteCosmeticNetID(AActor* pActor)
{
	if (NETWORK_GetState() != NETSTATE_SERVER)
		return;
	if ((g_cosNetRow == NULL) || (pActor == NULL) || (pActor->NetID == 0))
		return;
	const SnapCosMark* pMark = (g_cosMarks.CountUsed() > 0) ? g_cosMarks.CheckKey(pActor) : NULL;
	g_cosNetRow[pActor->NetID] = (pMark != NULL) ? pMark->row : (BYTE)SNAPCOS_ROW_NONE;
}

bool zx::netsnapshot::CosmeticRouted(const AActor* pActor)
{
	if ((pActor == NULL) || (g_cosMarks.CountUsed() == 0) || (snap_CosActs() == false))
		return false;
	return g_cosMarks.CheckKey(const_cast<AActor*>(pActor)) != NULL;
}

bool zx::netsnapshot::CosmeticMutesSound(const AActor* pActor)
{
	if ((pActor == NULL) || (pActor != g_pSnapActionSelf) || (CosmeticRouted(pActor) == false))
		return false;
	return snap_CosCopyActs(g_cosMarks.CheckKey(const_cast<AActor*>(pActor)));
}

// Every blood spawn takes the route, whatever its verdict or spawner: stock
// never sent the server's blood.
static void snap_CosMarkBlood(AActor* pBlood, BYTE flag)
{
	if ((pBlood == NULL) || (snap_CosActive() == false) || (zx::actorsync::KeysOf(pBlood) != NULL))
		return;
	snap_CosEnsure();
	snap_CosAlloc();
	const unsigned int id = pBlood->GetClass()->getActorNetworkIndex();
	if ((id == 0) || (id >= SNAP_MAXID))
		return;
	SnapCosMark* pMark = g_cosMarks.CheckKey(pBlood);
	if (pMark != NULL)
		pMark->flags |= flag;
	else
	{
		const BYTE row = snap_CosRow(id);
		snap_CosInsert(pBlood, (row != SNAPCOS_ROW_NONE) ? row : (BYTE)SNAPCOS_ROW_BLOOD, flag);
		pMark = g_cosMarks.CheckKey(pBlood);
	}
	if (pBlood->NetID == 0)
		return;
	if (snap_CosActs())
		pBlood->FreeNetID();
	else
		g_cosNetRow[pBlood->NetID] = pMark->row;
}

void zx::netsnapshot::NoteBloodSpawn(AActor* pBlood)
{
	snap_CosMarkBlood(pBlood, SNAPCOSM_BLOOD);
}

void zx::netsnapshot::NoteRipperBlood(AActor* pBlood)
{
	snap_CosMarkBlood(pBlood, SNAPCOSM_RIPPER);
}

void zx::netsnapshot::NoteCrushBlood(AActor* pBlood, const AActor* pCrushed)
{
	snap_CosMarkBlood(pBlood, SNAPCOSM_RIPPER);
	SnapCosMark* const pMark = ((pCrushed->player != NULL) && (g_cosMarks.CountUsed() != 0)) ? g_cosMarks.CheckKey(pBlood) : NULL;
	if (pMark != NULL)
		pMark->shooter = (signed char)(pCrushed->player - players);
}

// At the call, not the flush: direction, damage and originator are the
// function's arguments, and stock tells clients even when no actor spawned.
bool zx::netsnapshot::NoteBloodEvent(fixed_t x, fixed_t y, fixed_t z, unsigned int dir,
	int damage, AActor* pOriginator, int which)
{
	if (snap_CosActive() == false)
		return false;
	snap_CosEnsure();
	// The copy's flag follows its class's row; a class in none is the blood row.
	const PClass* pType = (pOriginator != NULL) ? pOriginator->GetBloodType(which) : NULL;
	const bool bPlain = (pType == NULL)
		|| (snap_CosRowFlagsCopy(snap_CosRow(pType->getActorNetworkIndex())) == false);

	SnapCosEvent ev;
	ev.x = x;
	ev.y = y;
	ev.z = z;
	ev.tic = gametic;
	ev.originator = (pOriginator != NULL) ? (WORD)pOriginator->NetID : 0;
	ev.kind = (which == 0) ? SNAP_COSE_BLOOD : SNAP_COSE_SPLATTER;
	ev.shooter = -1;
	SnapCosBlood b;
	b.x = x;
	b.y = y;
	b.z = z;
	b.dir = dir;
	b.damage = damage;
	b.originator = ev.originator;
	ev.len = (BYTE)CosWriteBlood(ev.data, ServerMapFrame(),
		(BYTE)(ev.kind | (bPlain ? SNAP_COSE_BLOODPLAIN : 0) | ((which == 2) ? SNAP_COSE_SPLATTER2 : 0)), b);
	g_ceEvents.Push(ev);
	if (which == 0)
		++g_ceBlood;
	else
		++g_ceSplatter;
	return snap_CosActs();
}

// After P_SpawnPuffForClients, which may have given the puff a NetID.
void zx::netsnapshot::NotePuff(AActor* pPuff, AActor* pSource, bool bTellClients)
{
	if (NETWORK_GetState() != NETSTATE_SERVER)
		return;
	if ((pPuff == NULL) || (g_cosMarks.CountUsed() == 0))
		return;
	SnapCosMark* pMark = g_cosMarks.CheckKey(pPuff);
	if (pMark == NULL)
		return;
	if (pPuff->NetID != 0)
		g_cosNetRow[pPuff->NetID] = pMark->row;
	// Not a puff stock hid: temporary ones die before the flush, rail puffs are
	// sent later by P_SpawnPuffForClients, and stock clients made A_Tracer's.
	if (bTellClients == false)
		pMark->flags |= SNAPCOSM_UNTOLD;
	// The shooter's own client predicts it: P_SpawnPuffForClients' rule, which
	// the rail paths apply when they send.
	if ((pSource != NULL) && (pSource->player != NULL) && (pPuff->NetworkFlags & NETFL_NONETID)
		&& (pSource->player->userinfo.GetClientFlags() & CLIENTFLAGS_CLIENTSIDEPUFFS))
		pMark->shooter = (signed char)(pSource->player - players);
}

void zx::netsnapshot::ForgetCosmetic(AActor* pActor)
{
	if (NETWORK_InClientMode())
	{
		CosmeticForget(pActor);
		return;
	}
	if ((g_cmByNetID != NULL) && (pActor->NetID != 0) && g_cmByNetID[pActor->NetID])
	{
		if (g_cmByNetID[pActor->NetID] == 1)
			--g_cmLive;
		g_cmByNetID[pActor->NetID] = 0;
	}
	if (g_cosMarks.CountUsed() == 0)
		return;
	const SnapCosMark* pMark = g_cosMarks.CheckKey(pActor);
	if (pMark == NULL)
		return;
	if ((pMark->flags & SNAPCOSM_FLUSHED) == 0)
		++g_ceDiedEarly;
	if (pMark->flags & SNAPCOSM_HELD)
	{
		++g_ceRemovedHeld;
		for (unsigned int i = 0; i < g_ceHeld.Size(); ++i)
			if (g_ceHeld[i] == pActor)
			{
				g_ceHeld.Delete(i);
				break;
			}
	}
	g_cosMarks.Remove(pActor);
}

// The state as stock's SetThingFrame names it: owner class and offset, the
// owner by its depth in the actor's ancestor chain. -1 outside 4 + 12 bits.
static int snap_CosStateCode(const AActor* pActor)
{
	return CodeForState(kCosStateLayout, pActor->GetClass(), pActor->state);
}

// The generic event, read off the copy at its flush or release.
static void snap_CosBuildGeneric(const AActor* pActor, BYTE row, bool bActed, SnapCosEvent& ev)
{
	SnapCosGeneric g;
	memset(&g, 0, sizeof(g));
	g.classId = (WORD)pActor->GetClass()->getActorNetworkIndex();
	g.x = pActor->x;
	g.y = pActor->y;
	g.z = pActor->z;
	g.angle = pActor->angle;
	g.vel[0] = pActor->velx;
	g.vel[1] = pActor->vely;
	g.vel[2] = pActor->velz;

	g.stateCode = -1;
	if ((pActor->state != NULL) && (pActor->state != pActor->SpawnState))
	{
		++g_ceStateByte;
		const int code = snap_CosStateCode(pActor);
		if (code >= 0)
			g.stateCode = code;
		else
			++g_ceStateOutside;
	}

	const AActor* pDef = GetDefaultByType(pActor->GetClass());
	g.extras = bActed ? SNAP_COSX_ACTED : 0;
	if (pActor->Translation != pDef->Translation)
	{
		g.extras |= SNAP_COSX_TRANSLATION;
		g.transType = (BYTE)(pActor->Translation >> TRANSLATION_SHIFT);
		g.transIndex = (WORD)(pActor->Translation & TRANSLATION_MASK);
	}
	if (pActor->alpha != pDef->alpha)
	{
		g.extras |= SNAP_COSX_ALPHA;
		g.alpha = pActor->alpha;
	}
	if ((pActor->scaleX != pDef->scaleX) || (pActor->scaleY != pDef->scaleY))
	{
		g.extras |= SNAP_COSX_SCALE;
		g.scaleX = pActor->scaleX;
		g.scaleY = pActor->scaleY;
	}
	if (pActor->RenderStyle.AsDWORD != pDef->RenderStyle.AsDWORD)
	{
		g.extras |= SNAP_COSX_STYLE;
		g.style = pActor->RenderStyle.AsDWORD;
	}
	// [Doruk-Aksoy] Stock sent an ACS spawn's TID with SetThingTID, and a client-side actor's own states may read it, as ZDoom Wars' damage numbers read the damage from theirs.
	if (pActor->tid != 0)
	{
		g.extras |= SNAP_COSX_TID;
		g.tid = pActor->tid;
	}
	if (g.extras != 0)
		++g_ceExtras;

	bool bBig, bSmall;
	ev.len = (BYTE)CosWriteGeneric(ev.data, ServerMapFrame(),
		snap_CosRowFlagsCopy(row) ? SNAP_COSE_COPY : SNAP_COSE_PLAIN, g, bBig, bSmall);
	g_ceVelBig += bBig ? 1 : 0;
	g_ceVelSmall += bSmall ? 1 : 0;
}

static int snap_ClassMaterial(const AActor * pDef);

// [Kaori-Chani] A copy's dress against its class's (SNAPCOSD_), which its event can't carry.
static int snap_CosDress(const AActor* pActor)
{
	unsigned set = 0;
	float values[SNAP_PROPS_UNIFORM_SLOTS][4];
	return ComputeCosDress(pActor->fua_material,
		snap_ClassMaterial(GetDefaultByType(pActor->GetClass())),
		zx::actormaterials::ActorUniforms(pActor, set, values));
}

static void snap_CosPushGeneric(const AActor* pActor, const SnapCosMark& mark, int tic, bool bActed)
{
	SnapCosEvent ev;
	ev.x = pActor->x;
	ev.y = pActor->y;
	ev.z = pActor->z;
	ev.tic = tic;
	ev.originator = 0;
	ev.kind = SNAP_COSE_COPY;
	ev.shooter = mark.shooter;
	snap_CosBuildGeneric(pActor, mark.row, bActed, ev);
	g_ceEvents.Push(ev);
	++g_ceGeneric[mark.row];
}

// [Kaori-Chani] Takes a routed copy off the route to enter by snapshot with a NetID of its own,
// refused for its children's BYCOPY, as no client copy of it is made.
static void snap_CosTakeNetID(AActor* pActor)
{
	g_ceRefused[pActor] = true;
	g_cosMarks.Remove(pActor);
	pActor->NetID = g_ActorNetIDList.getNewID();
	g_ActorNetIDList.useID(pActor->NetID, pActor);
	if (g_cosNetRow != NULL)
		g_cosNetRow[pActor->NetID] = SNAPCOS_ROW_NONE;
}

// [Kaori-Chani] A copy whose event would go off its class's material or holding uniforms enters by
// snapshot instead, where the TID rule could take it, so the props carry its look (B.12).
static bool snap_CosDressRoutes(AActor* pActor, const SnapCosMark& mark)
{
	if ((mark.flags & (SNAPCOSM_BLOOD | SNAPCOSM_BYCOPY)) || (mark.row == SNAPCOS_ROW_PLAIN)
		|| (snap_CosDress(pActor) == 0))
		return false;
	if (snap_CosActs() == false)
		return false;
	snap_CosTakeNetID(pActor);
	return true;
}

// Releases a held copy as it is now, at the next tic (it is past this one's),
// which starts its suppression and its children's BYCOPY.
static void snap_CosRelease(AActor* pActor, SnapCosMark* pMark, int tic)
{
	pMark->flags &= ~(SNAPCOSM_HELD | SNAPCOSM_SCRIPT);
	for (unsigned int i = 0; i < g_ceHeld.Size(); ++i)
		if (g_ceHeld[i] == pActor)
		{
			g_ceHeld.Delete(i);
			break;
		}
	// [Kaori-Chani] Dressed by its first Tick or a server script, it enters by snapshot instead.
	if (snap_CosDressRoutes(pActor, *pMark))
		return;
	snap_CosPushGeneric(pActor, *pMark, tic, true);
}

// The 8-tic deadline, before the pump: past the pump's last simulated tic.
static void snap_CosReleaseDue()
{
	for (unsigned int i = g_ceHeld.Size(); i-- > 0; )
	{
		AActor* const pActor = g_ceHeld[i];
		SnapCosMark* pMark = g_cosMarks.CheckKey(pActor);
		if (pMark == NULL)
		{
			g_ceHeld.Delete(i);
			continue;
		}
		if ((gametic - 1) - pMark->heldTic >= 8)
		{
			++g_ceRelDeadline;
			snap_CosRelease(pActor, pMark, gametic);
		}
	}
}

// [Doruk-Aksoy] An ACS spawn of a +CLIENTSIDEONLY class, which keeps no server copy past its flush.
static bool snap_CosAcsClientSide(const AActor* pActor, const SnapCosMark& mark)
{
	return mark.bAcs && ((g_cosFlags[pActor->GetClass()->getActorNetworkIndex()] & SNAPCOSF_CLIENTSIDE) != 0);
}

void zx::netsnapshot::TakeRefNetID(AActor* pActor)
{
	if ((pActor == NULL) || (pActor->NetID != 0) || (g_cosMarks.CountUsed() == 0) || (snap_CosActs() == false))
		return;
	SnapCosMark* const pMark = g_cosMarks.CheckKey(pActor);
	if (pMark == NULL)
		return;
	const bool bOrphaned = (pMark->spawner != NULL) && (g_ceRefused.CheckKey(pMark->spawner) != NULL);
	const bool bExempt = ComputeCosTidExempt(snap_CosAcsClientSide(pActor, *pMark), (pMark->flags & SNAPCOSM_BYCOPY) != 0,
		bOrphaned, pMark->row == SNAPCOS_ROW_PLAIN);
	if (ComputeCosRefTakesNetID((pMark->flags & SNAPCOSM_FLUSHED) != 0, (pMark->flags & SNAPCOSM_BLOOD) != 0, bExempt) == false)
		return;
	// [Doruk-Aksoy] Counted as the flush would count it, which then finds no mark.
	++g_ceTidRule[SNAPCOSR_REFERENCED];
	snap_CosTakeNetID(pActor);
}

static bool snap_CosHasArgs(const AActor* pActor)
{
	for (unsigned int k = 0; k < 5; ++k)
		if (pActor->args[k] != 0)
			return true;
	return false;
}

// The flush: the spawner has set velocity, angle and state.
void zx::netsnapshot::NoteFirstTick(DThinker* pThinker)
{
	if (NETWORK_InClientMode())
	{
		CosmeticFirstTick(pThinker);
		return;
	}
	if (g_cosMarks.CountUsed() == 0)
		return;
	SnapCosMark* pMark = g_cosMarks.CheckKey(pThinker);
	if ((pMark == NULL) || (pMark->flags & SNAPCOSM_FLUSHED))
		return;
	pMark->flags |= SNAPCOSM_FLUSHED;
	if (pThinker->ObjectFlags & OF_EuthanizeMe)
	{
		++g_ceDiedEarly;
		return;
	}
	AActor* const pActor = static_cast<AActor*>(pThinker);	// only actors are marked
	const BYTE row = pMark->row;
	if (pMark->flags & SNAPCOSM_UNTOLD)
		++g_ceUntold;
	// Stock keeps no server copy of an ACS-spawned +CLIENTSIDEONLY actor
	// (DoSpawn destroys it), so this route keeps none past its event either.
	const bool bAcsClientSide = snap_CosAcsClientSide(pActor, *pMark);

	// The TID rule, before the hold and the row-1 destroy: an addressable
	// instance takes a NetID and enters by snapshot.
	if ((pMark->flags & SNAPCOSM_BLOOD) == 0)
	{
		if ((pMark->flags & SNAPCOSM_BYCOPY) && (pMark->spawner != NULL) && (g_ceRefused.CheckKey(pMark->spawner) != NULL))
		{
			++g_ceOrphaned;
			if (snap_CosActs())
				pMark->flags &= ~SNAPCOSM_BYCOPY;
		}
		// Not a child its spawner's client copy makes (un-routed, it would
		// double), nor a +NONETID copy (row 4): stock never gave it a NetID.
		const bool bExempt = ComputeCosTidExempt(bAcsClientSide, (pMark->flags & SNAPCOSM_BYCOPY) != 0, false, row == SNAPCOS_ROW_PLAIN);
		pMark->tidRule = (BYTE)ComputeCosTidRule(bExempt, pActor->tid != 0, pActor->special != 0,
			!bExempt && (pActor->tid == 0) && (pActor->special == 0) && snap_CosHasArgs(pActor), pMark->bRef, pActor->fua_index != 0);
		if (pMark->tidRule != 0)
		{
			++g_ceTidRule[pMark->tidRule];
			g_ceRefused[pThinker] = true;
			if (snap_CosActs())
			{
				snap_CosTakeNetID(pActor);
				return;
			}
		}
	}
	const BYTE mflags = pMark->flags;

	if (mflags & SNAPCOSM_BLOOD)
		;	// its event went at the call
	else if ((mflags & (SNAPCOSM_BYCOPY | SNAPCOSM_RIPPER)) == SNAPCOSM_BYCOPY)
		++g_ceByCopy;
	else if (bAcsClientSide)
		snap_CosPushGeneric(pActor, *pMark, gametic, false);
	else if (snap_CosHeldRow(row))
	{
		// Across its first Tick, and past it while a server script runs.
		pMark->flags |= SNAPCOSM_HELD;
		pMark->heldTic = gametic;
		g_ceHeld.Push(pActor);
		++g_ceHeldN;
	}
	// [Kaori-Chani] Dressed before its flush, it enters by snapshot and keeps its server copy.
	else if (snap_CosDressRoutes(pActor, *pMark))
		return;
	else
		snap_CosPushGeneric(pActor, *pMark, gametic, false);

	// No server copy past the flush; the mark goes with it in Destroy.
	if (((row == SNAPCOS_ROW_GONE) || bAcsClientSide) && snap_CosActs())
	{
		++g_ceRemoved;
		pActor->Destroy();
	}
}

void zx::netsnapshot::NoteFirstTickDone(DThinker* pThinker)
{
	if ((g_cosMarks.CountUsed() == 0) || NETWORK_InClientMode())
		return;
	SnapCosMark* pMark = g_cosMarks.CheckKey(pThinker);
	if ((pMark == NULL) || ((pMark->flags & SNAPCOSM_HELD) == 0) || (pMark->flags & SNAPCOSM_SCRIPT))
		return;
	++g_ceRelTick;
	snap_CosRelease(static_cast<AActor*>(pThinker), pMark, gametic + 1);
}

void zx::netsnapshot::NoteScriptStart(AActor* pActivator, bool bClientSide)
{
	if (NETWORK_GetState() != NETSTATE_SERVER)
		return;
	if ((pActivator == NULL) || bClientSide || (g_cosMarks.CountUsed() == 0))
		return;
	SnapCosMark* pMark = g_cosMarks.CheckKey(pActivator);
	if ((pMark != NULL) && (((pMark->flags & SNAPCOSM_FLUSHED) == 0) || (pMark->flags & SNAPCOSM_HELD)))
		pMark->flags |= SNAPCOSM_SCRIPT;
}

// Finished or paused; before the flush or inside the first Tick, the release at
// that Tick's end carries what it did.
void zx::netsnapshot::NoteScriptStopped(AActor* pActivator)
{
	if (NETWORK_GetState() != NETSTATE_SERVER)
		return;
	if ((pActivator == NULL) || (g_cosMarks.CountUsed() == 0))
		return;
	SnapCosMark* pMark = g_cosMarks.CheckKey(pActivator);
	if ((pMark == NULL) || ((pMark->flags & SNAPCOSM_SCRIPT) == 0))
		return;
	const bool bFirstTick = (g_pSnapTickSelf == pActivator) && (pActivator->ObjectFlags & OF_JustSpawned);
	if (((pMark->flags & SNAPCOSM_HELD) == 0) || bFirstTick)
	{
		pMark->flags &= ~SNAPCOSM_SCRIPT;
		return;
	}
	++g_ceRelScript;
	snap_CosRelease(pActivator, pMark, gametic + 1);
}

// The client copy never sees it.
void zx::netsnapshot::NoteScriptChange(AActor* pActor)
{
	if (NETWORK_GetState() != NETSTATE_SERVER)
		return;
	if ((pActor == NULL) || (g_cosMarks.CountUsed() == 0))
		return;
	const SnapCosMark* pMark = g_cosMarks.CheckKey(pActor);
	if ((pMark != NULL) && (pMark->flags & SNAPCOSM_FLUSHED) && ((pMark->flags & SNAPCOSM_HELD) == 0))
		++g_ceScriptAfter;
}

void zx::netsnapshot::NoteCosmeticRecord(unsigned int id, unsigned int bytes)
{
	if ((g_cosNetRow == NULL) || (id >= SNAP_MAXID) || (fua_snap_cosmetic_events <= 0))
		return;
	if (g_cmByNetID[id] == 1)
	{
		++g_cmTodayRecs;
		g_cmTodayBytes += bytes;
	}
	else if (g_cmByNetID[id] == 2)
	{
		++g_cmSolidRecs;
		g_cmSolidBytes += bytes;
	}
	const BYTE row = g_cosNetRow[id];
	if (row == SNAPCOS_ROW_NONE)
		return;
	++g_ceTodayRecs[row];
	g_ceTodayBytes[row] += bytes;
}

void zx::netsnapshot::NoteMapThing(AActor* pActor)
{
	if ((pActor == NULL) || (pActor->NetID == 0) || (snap_CosActive() == false))
		return;
	snap_CosAlloc();
	snap_CosEnsure();
	++g_cmNetworked;
	const unsigned int id = pActor->GetClass()->getActorNetworkIndex();
	if ((id == 0) || (id >= SNAP_MAXID))
		return;
	if (g_cosFlags[id] & SNAPCOSF_MARKER)
	{
		++g_cmRefused[0];
		return;
	}
	if (g_cosVerdict[id] != SNAPCOS_INERT)
	{
		if (g_cosFlags[id] & SNAPCOSF_SOLIDONLY)
		{
			++g_cmSolidOnly;
			++g_cmSolidByClass[id];
			g_cmByNetID[pActor->NetID] = 2;
		}
		return;
	}
	// Flagged map things stay as stock (neither has a NetID here anyway).
	if (g_cosFlags[id] & (SNAPCOSF_CLIENTSIDE | SNAPCOSF_NONETID))
		return;
	const int why = (pActor->tid != 0) ? 1 : (pActor->special != 0) ? 2 : snap_CosHasArgs(pActor) ? 3 : -1;
	if (why >= 0)
	{
		++g_cmRefused[why];
		return;
	}
	++g_cmListed;
	++g_cmLive;
	++g_cmListedByClass[id];
	g_cmByNetID[pActor->NetID] = 1;
}

// Routed copies past their flush and not held, which a joiner is not told (row
// 1's only in mode 1, which keeps them).
unsigned int zx::netsnapshot::snap_CosCountAlive(unsigned int* pPast5,
	unsigned int* pPast30, unsigned int* pTidNow)
{
	unsigned int n = 0;
	TMapIterator<DThinker*, SnapCosMark> it(g_cosMarks);
	TMap<DThinker*, SnapCosMark>::Pair* pPair;
	while (it.NextPair(pPair))
	{
		const SnapCosMark& mark = pPair->Value;
		if (((mark.flags & SNAPCOSM_FLUSHED) == 0) || (mark.flags & SNAPCOSM_HELD)
			|| (pPair->Key->ObjectFlags & OF_EuthanizeMe))
			continue;
		++n;
		const AActor* pActor = static_cast<const AActor*>(pPair->Key);
		const int age = gametic - mark.spawnTic;
		if ((pPast5 != NULL) && (age >= 5 * TICRATE))
			++*pPast5;
		if ((pPast30 != NULL) && (age >= 30 * TICRATE))
		{
			++*pPast30;
			const unsigned int id = pActor->GetClass()->getActorNetworkIndex();
			if (id < SNAP_MAXID)
				++g_ceAgeByClass[id];
		}
		if ((pTidNow != NULL) && (pActor->tid != 0))
			++*pTidNow;
	}
	return n;
}

// The cosmetic set, or with an argument every class whose name contains it,
// networked ones with the reason.
DEV_MODE_CCMD(fua_snap_cosmetics)
{
	if (NETWORK_GetState() != NETSTATE_SERVER)
	{
		Printf("fua_snap_cosmetics is only available on a server.\n");
		return;
	}
	snap_CosEnsure();
	FString filter = (argv.argc() > 1) ? argv[1] : "";
	filter.ToLower();
	unsigned int nRow[SNAPCOS_ROWS] = { 0 }, nShown = 0, nNoIndex = 0;
	for (unsigned int i = 0; i < PClass::m_Types.Size(); ++i)
	{
		const PClass* pType = PClass::m_Types[i];
		if ((pType == NULL) || (pType->ActorInfo == NULL) || !pType->IsDescendantOf(RUNTIME_CLASS(AActor)))
			continue;
		const unsigned int id = pType->getActorNetworkIndex();
		if ((id == 0) || (id >= SNAP_MAXID))
		{
			++nNoIndex;		// no network index: never on the wire
			continue;
		}
		const BYTE row = snap_CosRow(id);
		++nRow[row];

		FString name = pType->TypeName.GetChars();
		name.ToLower();
		const bool bShow = (filter.Len() > 0) ? (name.IndexOf(filter) >= 0) : (row != SNAPCOS_ROW_NONE);
		if (bShow == false)
			continue;
		++nShown;
		const BYTE fl = g_cosFlags[id];
		Printf("  %s: row %u (%s)%s%s%s%s, %s %s\n", pType->TypeName.GetChars(),
			(unsigned int)row, g_cosRowNames[row],
			(fl & SNAPCOSF_CLIENTSIDE) ? ", +CLIENTSIDEONLY" : "", (fl & SNAPCOSF_NONETID) ? ", +NONETID" : "",
			(fl & SNAPCOSF_MISSILE) ? ", relaxed missile" : "", (fl & SNAPCOSF_ACSNAMED) ? ", ACS-named" : "",
			(g_cosWhy[id] != NULL) ? g_cosWhy[id] : "?", (g_cosWhat[id] != NULL) ? g_cosWhat[id] : "");
	}
	Printf("fua_snap_cosmetics: %u no server copy, %u server copy kept, %u inert, %u plain copy, %u networked,"
		" %u without a network index; %u listed\n",
		nRow[SNAPCOS_ROW_GONE], nRow[SNAPCOS_ROW_KEPT], nRow[SNAPCOS_ROW_INERT],
		nRow[SNAPCOS_ROW_PLAIN], nRow[SNAPCOS_ROW_NONE], nNoIndex, nShown);
}

// Pump phase timing, on the tic base's monotonic source.
namespace zx { namespace netsnapshot {
QWORD		g_phaseCaptureRaw = 0;	// world diff + the capture census
QWORD		g_phaseSendRaw = 0;		// per-client priority pass and emit
QWORD		g_phaseTickRaw = 0;		// both, plus the rest of ServerTick
QWORD		g_phaseWorstRaw = 0;	// worst single tick in the window
}} // namespace zx::netsnapshot

// The wall gap between pumps and the report's cost, for stalls the phases miss.
static tictime_raw_t	g_lastPumpRaw = 0;
static int				g_lastPumpGametic = 0;
namespace zx { namespace netsnapshot {
QWORD			g_pumpGapWorstRaw = 0;
int				g_pumpGapWorstTics = 0;
QWORD			g_pumpGapSumRaw = 0;
unsigned int		g_pumpGapCount = 0;
// Reset inside the report and sampled after it, so at print time this holds
// the duration of the PREVIOUS report - the current one has not finished.
QWORD			g_reportRaw = 0;
unsigned int	g_phaseFrames = 0;
}} // namespace zx::netsnapshot

// Chunks of the current client's payload, reused across clients and frames.
static TArray<SnapChunk> g_chunks;
namespace zx { namespace netsnapshot {
QWORD		g_chunkDatagrams = 0;
QWORD		g_chunkFrames = 0;
}} // namespace zx::netsnapshot

// Link impairment in the protocol, per client, for tests without an emulator.
CVAR(Int, fua_snap_debug_ackdelay, 0, CVAR_NOSETBYACS | CVAR_FUA_DEV_MODE)	// frames an ack waits
CVAR(Int, fua_snap_debug_loss, 0, CVAR_NOSETBYACS | CVAR_FUA_DEV_MODE)		// percent dropped
// [Kaori-Chani] Drops every datagram of a client frame carrying a death's first copy, its records
// lost with it, the reproducer for a lost death whose leave cuts its later copies (B.23).
// [Kaori-Chani] At 2 only the datagrams that first tell of an end, by a death or a last record, so
// the rest of a frame cut in more than one still comes.
CVAR(Int, fua_snap_debug_deathloss, 0, CVAR_NOSETBYACS | CVAR_FUA_DEV_MODE)
#define SNAP_DEATHLOSS_DATAGRAM		2
// [Kaori-Chani] Cuts the link for so many of the level's tics, from this one on and again each so
// many after (0 once): every snapshot sent and every ack come meanwhile is lost.
CVAR(Int, fua_snap_debug_cut, 0, CVAR_NOSETBYACS | CVAR_FUA_DEV_MODE)
CVAR(Int, fua_snap_debug_cutfrom, 0, CVAR_NOSETBYACS | CVAR_FUA_DEV_MODE)
CVAR(Int, fua_snap_debug_cutevery, 0, CVAR_NOSETBYACS | CVAR_FUA_DEV_MODE)
static bool snap_LinkCut()
{
	return ComputeLinkCut(level.time, fua_snap_debug_cutfrom, fua_snap_debug_cut,
		fua_snap_debug_cutevery);
}
// Tics to delay DestroyAllSectorMovers after a map reset (0 off), a second
// reset inside the delay restarting it.
CVAR(Int, fua_snap_debug_resetsplit, 0, CVAR_NOSETBYACS | CVAR_FUA_DEV_MODE)
static int g_resetSplitDue = 0;			// gametic to send it at; 0 = none pending
// [Kaori-Chani] The gametic a reset's sector skybox table goes out at, 0 for none.
static int g_skyboxTableDue = 0;

namespace {
struct SnapDelayedAck
{
	unsigned int seq;			// the datagram the client acknowledged
	unsigned int history;		// bitmask of the 32 frames before it
	unsigned int dueFrame;		// when the server is allowed to notice
};
}
static TArray<SnapDelayedAck> g_delayedAcks[MAXPLAYERS];
namespace zx { namespace netsnapshot {
unsigned int g_droppedPackets = 0;
unsigned int g_deathLossDropped = 0;	// [Kaori-Chani] fua_snap_debug_deathloss's datagrams
unsigned int g_cutDropped = 0;	// [Kaori-Chani] and fua_snap_debug_cut's
}} // namespace zx::netsnapshot

// Percent of snapshot datagrams held back and sent fua_snap_debug_holdbackgap
// later, the reproducer for a datagram arriving after it was declared lost.
CVAR(Int, fua_snap_debug_holdback, 0, CVAR_NOSETBYACS | CVAR_FUA_DEV_MODE)
#define SNAP_HOLDBACK_DATAGRAMS		12
// Datagrams a held one waits, 1 to 64: 12 is past the reorder window and
// inside the ack history, past 32 beyond it.
CVAR(Int, fua_snap_debug_holdbackgap, SNAP_HOLDBACK_DATAGRAMS, CVAR_NOSETBYACS | CVAR_FUA_DEV_MODE)
// Seconds between dumps of what each client may hold to snappresence-sv.txt,
// for tools/snapshot/presence_diff.py (0 off).
CVAR(Int, fua_snap_debug_presencelog, 0, CVAR_NOSETBYACS | CVAR_FUA_DEV_MODE)
#define SNAP_HOLDBACK_MAX			16		// per client; past it a datagram goes out on time
#define SNAP_HOLDBACK_SLOT			8192	// bytes a held payload may take, OnSnapshot's limit

// A snapshot datagram's header, as built, so a held one goes out as it was.
namespace {
struct SnapDatagramHeader
{
	SDWORD	frame;
	SDWORD	gameTic;
	SDWORD	seq;
	BYTE	mapStamp;
	BYTE	resetCount;
	BYTE	ackLag;
	WORD	reliable;
	WORD	place;		// [Kaori-Chani] SNAP_SIZE_FIRST and SNAP_SIZE_LAST, with the size
};
struct SnapHeldDatagram
{
	SnapDatagramHeader	header;
	unsigned int		releaseSeq;	// sent once the client's datagrams reach it
	unsigned int		slot;		// its payload's slot in g_heldBytes
	unsigned int		length;
};
}
static TArray<SnapHeldDatagram> g_heldDatagrams[MAXPLAYERS];
// SNAP_HOLDBACK_MAX payload slots a client, made on its first hold.
static BYTE* g_heldBytes[MAXPLAYERS];
namespace zx { namespace netsnapshot {
unsigned int g_heldPackets = 0;
}} // namespace zx::netsnapshot

// One snapshot datagram's command, queued for the client.
static void snap_SendDatagram(unsigned int client, const SnapDatagramHeader& h,
	const BYTE* payload, unsigned int length)
{
	NetCommand command(SVC2_SNAPSHOT);
	command.addLong(h.frame);
	command.addLong(h.gameTic);
	command.addLong(h.seq);
	command.addByte(h.mapStamp);
	command.addByte(h.resetCount);
	command.addByte(h.ackLag);
	command.addShort((int)h.reliable);
	command.addShort((int)(length | h.place));
	command.addBuffer(payload, length);
	command.setUnreliable(true);
	command.sendCommandToOneClient(client);
	NoteSnapshotQueued(client);
}

// Whether one of the client's held datagrams has its payload in `slot`.
static bool snap_HeldSlotUsed(unsigned int client, unsigned int slot)
{
	for (unsigned int k = 0; k < g_heldDatagrams[client].Size(); ++k)
	{
		if (g_heldDatagrams[client][k].slot == slot)
			return true;
	}
	return false;
}

// Sends the held datagrams whose time has come, each in a datagram of its own,
// once the client's next datagram is `seq`.
static void snap_ReleaseHeldDatagrams(unsigned int client, unsigned int seq)
{
	TArray<SnapHeldDatagram>& held = g_heldDatagrams[client];
	for (unsigned int k = 0; k < held.Size(); )
	{
		if (held[k].releaseSeq > seq)
		{
			++k;
			continue;
		}
		snap_SendDatagram(client, held[k].header,
			g_heldBytes[client] + held[k].slot * SNAP_HOLDBACK_SLOT, held[k].length);
		SERVER_SendClientPacket(client, false);
		held.Delete(k);
	}
}

//*****************************************************************************
//	BRANCH DETECTION AND CENSUS
//
// The detector behind every SNAPEV_BRANCH event, and its census of branches.
static FState** g_prevAnimState = NULL;
// Phase at the previous capture, telling a state entered again from one held.
static int* g_prevAnimTics = NULL;
// [Kaori-Chani] The tic of the capture the two above are from, which a later note follows (c44d10).
static int* g_prevAnimTic = NULL;
// Which actor the two above describe, or a recycled id's same-class occupant
// reads as a re-entry.
static AActor** g_prevAnimActor = NULL;
namespace zx { namespace netsnapshot {
unsigned int g_reentryCount = 0;
unsigned int g_reentryReuse = 0;	// slots whose occupant changed
static BYTE* g_branchedTic = NULL;		// 1 = this id branched on the current tic
unsigned int g_branchCount = 0;	// world-wide, once per branch per tic

// Per-client observations of those branches (about N x g_branchCount at N
// clients), since distance and staleness are client facts.
unsigned int g_brDist[6];	// <512, 1k, 2k, 4k, 8k, beyond
unsigned int g_brStale[5];	// <2, <5, <10, <35, 35+ tics since position
unsigned int g_brVel[3];		// still, <8 units/tic, 8+
unsigned int g_brDeaths = 0;
unsigned int g_brDeathsNear = 0;	// deaths inside 512 units
unsigned int g_brTotal = 0;
// [Kaori-Chani] Branches by the tics from their SetState to the capture that found them, 0, 1, 2-6,
// 7-15 and 16 or more, and those no note dates, once per branch as g_branchCount (B.24).
unsigned int g_brLag[6];
}} // namespace zx::netsnapshot

//*****************************************************************************
//	STATE CHAIN WALK
//
// The one walker, for the client's animation and appearance suppression alike.

// [Doruk-Aksoy] The record's packing, which statecode_compute codes by.
static_assert((kQStateLayout.offsetBits == SNAP_STATE_DEPTH_SHIFT) && ((1u << kQStateLayout.offsetBits) - 1 == SNAP_STATE_OFFSET_MASK)
	&& ((1u << kQStateLayout.depthBits) - 2 == SNAP_STATE_MAX_DEPTH), "qstate layout");

namespace {
// [MGOOOOOO] The engine's classes for the state codes' walk up a chain, and where the state being coded sits among a class's own.
struct SnapStateChainOps
{
	const FState * pState;
	const PClass * Parent(const PClass * p) const { return p->ParentClass; }
	long States(const PClass * p) const { return (p->ActorInfo != NULL) ? p->ActorInfo->NumOwnedStates : 0; }
	long Offset(const PClass * p) const
	{
		return ((p->ActorInfo != NULL) && p->ActorInfo->OwnsState(pState)) ? (long)(pState - p->ActorInfo->OwnedStates) : -1;
	}
};
}

// [MGOOOOOO] The state a record's or a cosmetic event's code names against a class, NULL for none.
FState * zx::netsnapshot::StateFromCode(const StateCodeLayout & layout, const PClass * pType, unsigned int code)
{
	int dehFrame = -1;
	if (ComputeStateCodeDehFrame(layout, code, &dehFrame))
		return DEH_FrameByNumber(dehFrame);
	long offset = 0;
	const PClass * const pOwner = ComputeStateCodeOwner(layout, pType, code, SnapStateChainOps{ NULL }, &offset);
	return (pOwner != NULL) ? pOwner->ActorInfo->OwnedStates + offset : NULL;
}

// [MGOOOOOO] The inverse of StateFromCode, -1 for a state it cannot name.
int zx::netsnapshot::CodeForState(const StateCodeLayout & layout, const PClass * pType, const FState * pState)
{
	const int code = ComputeStateCodeForChain(layout, pType, SnapStateChainOps{ pState });
	// [Doruk-Aksoy] A frame no class in the chain owns, as DSDHacked's pool, goes by its DeHackEd number.
	return (code >= 0) ? code : ComputeStateCodeForDehFrame(layout, DEH_FrameNumber(pState));
}

// Inverse of the qstate encoder below.
FState * zx::netsnapshot::StateFromQState(const PClass * pType, WORD qstate)
{
	return ((pType == NULL) || (qstate == SNAP_STATE_UNKNOWN)) ? NULL : StateFromCode(kQStateLayout, pType, qstate);
}

// The inverse of StateFromQState, the one encoder.
WORD zx::netsnapshot::QStateForState(const PClass * pType, FState * pState)
{
	if ((pType == NULL) || (pState == NULL))
		return SNAP_STATE_UNKNOWN;
	const int code = CodeForState(kQStateLayout, pType, pState);
	return (code >= 0) ? (WORD)code : (WORD)SNAP_STATE_UNKNOWN;
}

namespace {
// [Kaori-Chani] The engine's states for ComputeWalkChain, their tics read raw as GetTics draws.
struct SnapWalkOps
{
	FState * Next(FState * p) const { return p->GetNextState(); }
	int Tics(FState * p) const { return p->Tics; }
	int Range(FState * p) const { return p->TicRange; }
	bool Fast(FState * p) const { return p->Fast != 0; }
	bool Slow(FState * p) const { return p->Slow != 0; }
	int Frac(FState * p) const { return p->TicFrac; }
};

// [Doruk-Aksoy] features/subtic: the walk of one actor, whose sped states count as a fraction would.
struct SnapTimedWalkOps : SnapWalkOps
{
	const AActor * actor;
	int Frac(FState * p) const { return ((p->TicFrac != 0) || zx::subtic::ActorStateSped(actor, p)) ? 1 : 0; }
};
}

// [Kaori-Chani] Whether the skill and an actor's flags scale its Fast and Slow states, its flags5
// the class's with FLAGS's carried difference (AActor::isFast, AActor::isSlow).
static void snap_WalkScale(const PClass * pType, DWORD flags5Xor, bool & bFast, bool & bSlow)
{
	AActor * const pDef = (pType != NULL) ? GetDefaultByType(pType) : NULL;
	bFast = false;
	bSlow = false;
	if (pDef == NULL)
		return;
	DWORD words[SNAP_FLAGWORDS];
	ReadFlagWords(pDef, words);
	const DWORD flags5 = ComputeFlagServerWord(SNAPFW_FLAGS5, words[SNAPFW_FLAGS5], flags5Xor);
	bFast = ComputeWalkFast((flags5 & MF5_ALWAYSFAST) != 0, (flags5 & MF5_NEVERFAST) != 0,
		G_SkillProperty(SKILLP_FastMonsters) != 0);
	bSlow = pDef->isSlow();
}

// Walks exactly `elapsedTics` and reports where the chain lands, reading tics
// raw (GetTics draws on the RNG) and flagging random states.
// [Kaori-Chani] Fast and Slow states walk scaled as the actor's own flags are at this skill.
FState * zx::netsnapshot::WalkChain(FState * pFrom, int ticsRemaining, int elapsedTics,
	int * pFlags, const PClass * pType, DWORD flags5Xor, const AActor * pTimed)
{
	bool bFast = false, bSlow = false;
	snap_WalkScale(pType, flags5Xor, bFast, bSlow);
	int flags = 0;
	SnapTimedWalkOps timed;
	timed.actor = pTimed;
	FState * const pLand = (pTimed != NULL)
		? ComputeWalkChain(pFrom, ticsRemaining, elapsedTics, bFast, bSlow, flags, timed)
		: ComputeWalkChain(pFrom, ticsRemaining, elapsedTics, bFast, bSlow, flags, SnapWalkOps());
	if (pFlags != NULL)
		*pFlags = flags;
	return pLand;
}

// Whether a client animating unaided from what it was told is on the server's
// state now: derivable only when the walk lands exactly there by a route the
// client reproduces, with no random, scaled, held or capped step.
int zx::netsnapshot::AppearDerivable(WORD classId, WORD wasQState, BYTE wasQTics,
	int elapsedTics, WORD curQState, DWORD flags5Xor, int * pReason, const AActor * pTimed)
{
	// [Kaori-Chani] Each exit names its reason for the unwalkable census.
	int reasonSink = SNAPUW_NONE;
	int & reason = (pReason != NULL) ? *pReason : reasonSink;
	reason = SNAPUW_STATE;
	if ((wasQState == SNAP_STATE_UNKNOWN) || (curQState == SNAP_STATE_UNKNOWN))
		return SNAP_APPEAR_UNWALKABLE;

	// 255 is "unknown or infinite" - the phase the walk would start from is
	// exactly what is missing, so there is nothing to walk.
	reason = SNAPUW_PHASE;
	if (wasQTics == 255)
		return SNAP_APPEAR_UNWALKABLE;

	reason = (elapsedTics <= 0) ? SNAPUW_NOBASE : SNAPUW_LATE;
	if ((elapsedTics <= 0) || (elapsedTics > SNAP_APPEAR_MAX_TICS))
		return SNAP_APPEAR_UNWALKABLE;

	reason = SNAPUW_STATE;
	const PClass * const pType = NETWORK_GetClassFromIdentification(classId);
	if (pType == NULL)
		return SNAP_APPEAR_UNWALKABLE;

	FState * const pFrom = StateFromQState(pType, wasQState);
	if (pFrom == NULL)
		return SNAP_APPEAR_UNWALKABLE;

	// [Doruk-Aksoy] features/subtic: a sped state to start from passes its carry on, which whole tics cannot time.
	reason = SNAPUW_SUBTIC;
	if (zx::subtic::ActorStateSped(pTimed, pFrom))
		return SNAP_APPEAR_UNWALKABLE;

	int flags = 0;
	FState * const pLand = WalkChain(pFrom, (int)wasQTics, elapsedTics, &flags, pType, flags5Xor, pTimed);
	reason = ComputeUnwalkSubTicReason(ComputeUnwalkWalkReason(pLand != NULL, (flags & SNAP_WALK_RNG) != 0,
		false, (flags & SNAP_WALK_HELD) != 0,
		(flags & SNAP_WALK_CAPPED) != 0), (flags & SNAP_WALK_SUBTIC) != 0);
	if ((pLand == NULL) || (flags != 0))
		return SNAP_APPEAR_UNWALKABLE;

	const bool bThere = (QStateForState(pType, pLand) == curQState);
	reason = bThere ? SNAPUW_NONE : SNAPUW_DIVERGED;
	return bThere ? SNAP_APPEAR_DERIVABLE : SNAP_APPEAR_DIVERGED;
}

const AActor * zx::netsnapshot::TimedActorByNetID(unsigned int netID)
{
	return (netID <= 0xFFFF) ? g_ActorNetIDList.findPointerByID((unsigned short)netID) : NULL;
}

// This tic's psprite state per player slot, captured once for every client.
static SnapPSpriteState g_psprCapture[MAXPLAYERS];
static BYTE g_psprEntries[MAXPLAYERS];	// [Kaori-Chani] PSpriteEntered's counts, wrapping
static BYTE g_psprJumps[MAXPLAYERS];	// [Kaori-Chani] and WeaponJumpTold's

const SnapPSpriteState * zx::netsnapshot::PSpriteCapture()
{
	return g_psprCapture;
}

void zx::netsnapshot::PSpriteEntered(const player_t *player, int position)
{
	if ((position != ps_weapon) || (player < players) || (player >= players + MAXPLAYERS))
		return;
	const pspdef_t * const pPsp = player->psprites.Find(position);
	const auto next = [](FState * p) { return p->GetNextState(); };
	const auto tics = [player](FState * p) { return PSpriteStay(player, p, ps_weapon); };
	if ((pPsp != NULL) && (ComputePsprLoops(pPsp->state, next, tics) == false))
		++g_psprEntries[player - players];
}

BYTE & zx::netsnapshot::PSpriteEntries(unsigned int player)
{
	return g_psprEntries[(player < MAXPLAYERS) ? player : 0];
}

int zx::netsnapshot::PSpriteStay(const player_t *player, const FState *state, int position)
{
	const int32_t factor = (player != NULL) ? zx::subtic::LayerStateFactor(player, position, state) : zx::subtic::kOne;
	return ComputePsprStay(zx::subtic::ComputeScaledStay(state->Tics, state->TicFrac, factor), state->ActionFunc != NULL,
		position == ps_weapon, sv_fastweapons);
}

bool zx::netsnapshot::WeaponJumpTold(unsigned int player, FState *from, FState *to, WORD & qfrom,
	WORD & qto, BYTE & number)
{
	if ((snap_GateOn() == false) || (fua_snap_send == false) || (player >= MAXPLAYERS)
		|| (players[player].ReadyWeapon == NULL))
		return false;
	const PClass * const pType = players[player].ReadyWeapon->GetClass();
	qfrom = QStateForState(pType, from);
	qto = QStateForState(pType, to);
	if ((qfrom == SNAP_STATE_UNKNOWN) || (qto == SNAP_STATE_UNKNOWN))
		return false;
	number = ++g_psprJumps[player];
	return true;
}

WORD zx::netsnapshot::PlayerReservedId(unsigned int playernum)
{
	if (playernum >= MAXPLAYERS)
		return 0;
	return (WORD)IDList<AActor>::reservedIDForPlayer((int)playernum);
}

// Missiles a player fired and their spawn tics, in a ring whose overwrites are
// counted, for the own-missile census the client's fire census is read against.
#define SNAP_OWNMISSILE_RING	64

namespace {
struct SnapOwnMissile
{
	WORD			id;
	BYTE			player;
	int				spawnTic;
	// The clients already sent an enter for this missile, so a re-send is not
	// counted (two words for MAXPLAYERS 64).
	unsigned int	sentTo[2];
};
}
static SnapOwnMissile g_ownMissile[SNAP_OWNMISSILE_RING];
static unsigned int g_ownMissileHead = 0;
static unsigned int g_ownMissileSpawns = 0;
static unsigned int g_ownMissileEvicted = 0;
static unsigned int g_ownMissileResent = 0;

static void snap_NoteOwnMissile(WORD id, unsigned int player, int spawnTic)
{
	// Overwriting a slot is an eviction only if it holds a missile (id 0
	// is cleared) that nobody has looked up.
	SnapOwnMissile & e = g_ownMissile[g_ownMissileHead];
	if ((e.id != 0) && ((e.sentTo[0] | e.sentTo[1]) == 0))
		++g_ownMissileEvicted;
	e.id = id;
	e.player = (BYTE)player;
	e.spawnTic = spawnTic;
	e.sentTo[0] = e.sentTo[1] = 0;
	g_ownMissileHead = (g_ownMissileHead + 1) % SNAP_OWNMISSILE_RING;
	++g_ownMissileSpawns;
}

// True only on the first enter emitted to this client for this missile, a
// re-send counted and refused.
bool zx::netsnapshot::OwnMissileFirstEnter(WORD id, unsigned int player, int & spawnTic)
{
	if ((id == 0) || (player >= MAXPLAYERS))
		return false;
	for (unsigned int i = 0; i < SNAP_OWNMISSILE_RING; ++i)
	{
		SnapOwnMissile & e = g_ownMissile[i];
		if ((e.id != id) || (e.player != (BYTE)player))
			continue;
		const unsigned int w = player >> 5;
		const unsigned int b = 1u << (player & 31);
		if (e.sentTo[w] & b)
		{
			++g_ownMissileResent;
			return false;
		}
		e.sentTo[w] |= b;
		spawnTic = e.spawnTic;
		return true;
	}
	return false;
}

void zx::netsnapshot::OwnMissileStats(unsigned int & spawns, unsigned int & evicted,
	unsigned int & resent, bool reset)
{
	spawns = g_ownMissileSpawns;
	evicted = g_ownMissileEvicted;
	resent = g_ownMissileResent;
	if (reset)
		g_ownMissileSpawns = g_ownMissileEvicted = g_ownMissileResent = 0;
}

// The local player's authoritative block, captured for ONE client: per
// RECIPIENT, since only the player a block describes can use it. clientTic
// is the client's own gametic, not the server's: it names the prediction
// ring slot the position belongs to, and nothing else on the snapshot
// channel carries it.
int zx::netsnapshot::LocalCapture(unsigned int playernum, SnapLocalState & out)
{
	memset(&out, 0, sizeof(out));
	if (playernum >= MAXPLAYERS)
		return SNAPLOCAL_CAP_NOPAWN;
	if ((playeringame[playernum] == false) || (players[playernum].mo == NULL))
		return SNAPLOCAL_CAP_NOPAWN;
	// A spectator's position is client-owned, so it gets no block, as
	// sv_main.cpp's MoveLocalPlayer skips it.
	if (players[playernum].bSpectating)
		return SNAPLOCAL_CAP_SPECTATOR;
	const CLIENT_s * const pClient = SERVER_GetClient(playernum);
	if (pClient == NULL)
		return SNAPLOCAL_CAP_NOCLIENT;

	const AActor * const pMo = players[playernum].mo;
	// The bit the client applies on, from the legacy commands' gate.
	out.flags = SuppressesLegacyLocal(playernum)
		? (BYTE)SNAPLOCAL_AUTHORITATIVE : (BYTE)0;
	out.clientTic = (DWORD)pClient->ulClientGameTic;
	out.x = pMo->x;
	out.y = pMo->y;
	out.z = pMo->z;
	out.velx = pMo->velx;
	out.vely = pMo->vely;
	out.velz = pMo->velz;
	out.jumpTics = (SWORD)players[playernum].jumpTics;
	return SNAPLOCAL_CAP_OK;
}

// qstate resolves against ReadyWeapon's class, not the pawn's: psprite
// states belong to the weapon.
static void snap_CapturePSprites()
{
	for (unsigned int i = 0; i < MAXPLAYERS; ++i)
	{
		SnapPSpriteState & out = g_psprCapture[i];
		memset(&out, 0, sizeof(out));
		out.qstate[0] = out.qstate[1] = SNAP_STATE_UNKNOWN;
		out.qtics[0] = out.qtics[1] = 255;

		if ((playeringame[i] == false) || (players[i].mo == NULL))
			continue;
		// [Kaori-Chani] The two buttons MovePlayer told, which nothing else brings at level 3.
		const DWORD buttons = players[i].cmd.ucmd.buttons;
		out.buttons = (BYTE)(((buttons & BT_ATTACK) ? SNAP_PSPR_ATTACK : 0)
			| ((buttons & BT_ALTATTACK) ? SNAP_PSPR_ALTATTACK : 0));
		out.entries = g_psprEntries[i];
		out.jumps = g_psprJumps[i];
		const AWeapon * const pWeapon = players[i].ReadyWeapon;
		if (pWeapon == NULL)
			continue;

		const PClass * const pType = pWeapon->GetClass();
		out.weaponClass = (WORD)pType->getActorNetworkIndex();

		for (unsigned int L = 0; L < 2; ++L)
		{
			const pspdef_t & psp = players[i].psprites[(L == 0) ? ps_weapon : ps_flash];
			if (psp.state == NULL)
				continue;
			out.qstate[L] = QStateForState(pType, psp.state);
			// Same 255 convention APPEAR uses for an unknown or infinite phase.
			out.qtics[L] = ((psp.tics < 0) || (psp.tics > 254))
				? (BYTE)255 : (BYTE)psp.tics;
		}
	}
}

//*****************************************************************************
//	STRAIGHTNESS TRACKER
//
// How many tics a moving actor's heading holds, which sets the missile bits and
// scores them for the report.
// [MGOOOOOO] Each id's straight run and constant-acceleration run, kept apart since the two extrapolate
// differently and only the straight one is suppressed.
static SnapRunTrack* g_runTrack = NULL;

// Run-length histogram: 1, 2-3, 4-7, 8-15, 16+ tics.
namespace zx { namespace netsnapshot {
unsigned int g_runMissile[5];
unsigned int g_runOther[5];

// Whether the ballistic bit predicted right (missiles only), the previous tic's
// bit scored against whether this tic held its heading.
unsigned int g_predHeld = 0;		// bit set, heading held: extrapolation was right
unsigned int g_predTurned = 0;	// bit set, heading turned: extrapolated into a turn
unsigned int g_stepHeld = 0;		// bit clear, heading held: stepped something straight
unsigned int g_stepTurned = 0;	// bit clear, heading turned: stepped correctly
unsigned int g_straightSamples = 0;
}} // namespace zx::netsnapshot

static BYTE * g_prevStraightBit = NULL;

double zx::netsnapshot::LawGravity(const PClass* pType, const sector_t* pSector)
{
	if ((pType == NULL) || (pSector == NULL) || (pType->IsDescendantOf(RUNTIME_CLASS(AActor)) == false))
		return 0.0;
	const AActor* pDef = GetDefaultByType(pType);
	if ((pDef == NULL) || (pDef->flags & MF_NOGRAVITY))
		return 0.0;
	return ComputeGravityAccel(level.gravity, pSector->gravity, pDef->gravity);
}

bool zx::netsnapshot::LawAt(unsigned int classId, fixed_t x, fixed_t y, double& g, bool& bOldZ)
{
	const PClass* pType = NETWORK_GetClassFromIdentification((unsigned short)classId);
	if (pType == NULL)
		return false;
	g = LawGravity(pType, P_PointInSector(x, y));
	bOldZ = (zacompatflags & ZACOMPATF_OLD_ZDOOM_ZMOVEMENT) != 0;
	return true;
}

static bool snap_IsGravStraight(unsigned int id)
{
	return (g_runTrack != NULL) && (id > 0) && (id < SNAP_MAXID)
		&& (g_runTrack[id].gravRun >= SNAP_STRAIGHT_MIN);
}

static bool snap_IsStraight(unsigned int id)
{
	return (g_runTrack != NULL) && (id > 0) && (id < SNAP_MAXID)
		&& (g_runTrack[id].straightRun >= SNAP_STRAIGHT_MIN);
}

void zx::netsnapshot::StraightReset()
{
	if (g_runTrack != NULL)
		std::fill_n(g_runTrack, SNAP_MAXID, SnapRunTrack());
	if (g_prevStraightBit != NULL)
		memset(g_prevStraightBit, 0, SNAP_MAXID);
	if (g_wasMissile != NULL)
		memset(g_wasMissile, 0, SNAP_MAXID);
	if (g_terminalSeq != NULL)
		memset(g_terminalSeq, 0, SNAP_MAXID);
	if (g_lastClassAtId != NULL)
		memset(g_lastClassAtId, 0, SNAP_MAXID * sizeof(WORD));
}

// Set on the tic MF_MISSILE|MF_SKULLFLY clears, then counted down over a death
// sequence, since a latch would flag a lost soul that stops charging for life.
static void snap_NoteTerminal(AActor * pActor)
{
	const unsigned int id = pActor->NetID;
	if ((id == 0) || (id >= SNAP_MAXID))
		return;
	
	if (g_wasMissile == NULL)
	{
		g_wasMissile = new BYTE[SNAP_MAXID];
		memset(g_wasMissile, 0, SNAP_MAXID);
		g_terminalSeq = new BYTE[SNAP_MAXID];
		memset(g_terminalSeq, 0, SNAP_MAXID);
		g_lastClassAtId = new WORD[SNAP_MAXID];
		memset(g_lastClassAtId, 0, SNAP_MAXID * sizeof(WORD));
	}
	// A different class at this id is a different actor: without this the
	// flag survives id reuse and lands on things that never detonated.
	const WORD classNow = (WORD)pActor->GetClass()->getActorNetworkIndex();
	if (g_lastClassAtId[id] != classNow)
	{
		g_lastClassAtId[id] = classNow;
		g_wasMissile[id] = 0;
		g_terminalSeq[id] = 0;
	}

	const BYTE isMissile = (pActor->flags & (MF_MISSILE | MF_SKULLFLY)) ? 1 : 0;
	if (isMissile)
		g_terminalSeq[id] = 0;
	else if (g_wasMissile[id])
		g_terminalSeq[id] = SNAP_TERMINAL_TICS;
	else if (g_terminalSeq[id] > 0)
		--g_terminalSeq[id];
	
	g_wasMissile[id] = isMissile;
}



static void snap_NoteStraightness(AActor* pActor)
{
	if ((pActor == NULL) || (pActor->NetID == 0) || (pActor->NetID >= SNAP_MAXID))
		return;
	if (g_runTrack == NULL)
	{
		g_runTrack = new SnapRunTrack[SNAP_MAXID];
		g_prevStraightBit = new BYTE[SNAP_MAXID];
		memset(g_prevStraightBit, 0, SNAP_MAXID);
	}
	const unsigned int id = pActor->NetID;

	// The step (ComputeRunStep), over this id's runs.
	// [MGOOOOOO] With the way the body itself went, which A_Weave takes off its velocity's, for the two kinds a run draws.
	SnapRunTrack& track = g_runTrack[id];
	const bool bOffCourse = ((pActor->flags & (MF_MISSILE | MF_SKULLFLY)) != 0)
		&& ComputeStepOffCourse(track, pActor->velx, pActor->vely, pActor->velz,
			pActor->x - pActor->PrevX, pActor->y - pActor->PrevY, pActor->z - pActor->PrevZ);
	const SnapRunStep step = ComputeRunStep(track, pActor->velx, pActor->vely, pActor->velz, bOffCourse);
	if (step.bMoving == false)
	{
		g_prevStraightBit[id] = 0;
		return;
	}

	// The previous tic's bit scored, for a missile with a heading.
	const bool bMissile = (pActor->flags & MF_MISSILE) != 0;
	if (step.bCompared && bMissile)
	{
		++g_straightSamples;
		if (g_prevStraightBit[id] != 0)
		{
			if (step.bHeld)	++g_predHeld;
			else			++g_predTurned;
		}
		else
		{
			if (step.bHeld)	++g_stepHeld;
			else			++g_stepTurned;
		}
	}
	// The run a turn ended, counted once at its true length.
	if (step.endedBucket >= 0)
	{
		if (bMissile)	++g_runMissile[step.endedBucket];
		else			++g_runOther[step.endedBucket];
	}

	// The bit as it will ship this tic, held for next tic's scoring.
	g_prevStraightBit[id] = snap_IsStraight(id) ? 1 : 0;
}


// [Doruk-Aksoy] Up on a server sending at level 2 or 3, where no legacy command tells a client of a SetState, so AActor::SetState notes detours.
bool g_bSnapDetourWatch = false;
// [Doruk-Aksoy] Each id's detour since the last capture (the actor, compared and never dereferenced, and the state it entered), and the capture's qstate of it, SNAP_STATE_UNKNOWN for none.
static AActor** g_detourActor = NULL;
static FState** g_detourState = NULL;
static WORD* g_detourQ = NULL;
// [Kaori-Chani] Each id's teleport since the last capture and its script moves' last actor, both
// compared and never dereferenced, that move's tic, and the capture's answer.
static AActor** g_teleActor = NULL;
static AActor** g_moveActor = NULL;
static int* g_moveTic = NULL;
static BYTE* g_teleported = NULL;

void zx::netsnapshot::BranchReset()
{
	if (g_prevAnimState != NULL)
		memset(g_prevAnimState, 0, SNAP_MAXID * sizeof(FState*));
	if (g_branchedTic != NULL)
		memset(g_branchedTic, 0, SNAP_MAXID);
	if (g_detourActor != NULL)
	{
		memset(g_detourActor, 0, SNAP_MAXID * sizeof(AActor*));
		memset(g_detourQ, 0xFF, SNAP_MAXID * sizeof(WORD));
	}
	if (g_teleActor != NULL)
	{
		memset(g_teleActor, 0, SNAP_MAXID * sizeof(AActor*));
		memset(g_moveActor, 0, SNAP_MAXID * sizeof(AActor*));
		memset(g_moveTic, 0, SNAP_MAXID * sizeof(int));
		memset(g_teleported, 0, SNAP_MAXID);
	}
}

// [Kaori-Chani] Once per actor in the capture sweep: its teleport since the last capture becomes
// this capture's.
static void snap_TakeTeleport(AActor* pActor)
{
	if (g_teleActor == NULL)
		return;
	const unsigned int id = pActor->NetID;
	g_teleported[id] = (g_teleActor[id] == pActor) ? 1 : 0;
	g_teleActor[id] = NULL;
}

bool zx::netsnapshot::TeleportedThisTic(unsigned int id)
{
	return (g_teleported != NULL) && (id < SNAP_MAXID) && (g_teleported[id] != 0);
}

static SnapPast g_playerPast[MAXPLAYERS];
static SnapLeadStill g_leadStill[MAXPLAYERS];

// [Kaori-Chani] A player's place a tic on as a client guesses it from this snapshot, which is what
// it draws, one standing on a floor or hung from a ceiling at that one's height.
static void snap_NotePast(const AActor* pActor, const SnapEntityState& state)
{
	const player_t* const pPlayer = pActor->player;
	if ((pPlayer == NULL) || (pPlayer->mo != pActor))
		return;
	const int pl = (int)(pPlayer - players);
	SnapLeadTold told = { gametic,
		{ DequantPos(state.qx), DequantPos(state.qy), DequantPos(state.qz) }, 0,
		{ DequantVel(state.qvx), DequantVel(state.qvy), DequantVel(state.qvz) }, state.misc,
		LeadHang(pPlayer->mo, state.misc) };
	const bool bHangs = (told.hang != 0);
	told.z = ComputeStandPast(ComputeStandTurn(pActor->z, bHangs ? pActor->height : (fixed_t)0),
		bHangs ? -pActor->ceilingz : pActor->floorz, state.qvz == 0,
		(pActor->flags2 & MF2_ONMOBJ) != 0, ComputeStandTurn(told.at[2], told.hang),
		ComputeLeadLoose(told.hang, state.misc));
	// [MGOOOOOO] Where they aren't played no rewind reads it.
	const SnapLeadPlace lead = PlaysPlayers()
		? LeadPlayer(g_leadStill[pl], pPlayer->mo, told) : ComputeLeadStays(told);
	const SnapPastPlace at = { lead.at[0], lead.at[1], lead.at[2], pActor->height,
		TeleportedThisTic(state.id), { lead.ahead[0], lead.ahead[1], lead.ahead[2] }, told.hang,
		(state.misc & SNAPMISC_CORPSE) != 0 };
	ComputePastNote(g_playerPast[pl], gametic + 1, at);
}

bool zx::netsnapshot::PlayerPastAt(int player, int tic16, const SnapAhead &ahead,
	SnapPastPlace &out)
{
	if (ComputePastAt(g_playerPast[player], tic16, out, ahead) == false)
		return false;
	out.z = ComputeStandTurn(out.z, ComputePastHang(out, out.height));
	return true;
}

void zx::netsnapshot::ForgetPlayerPast(int player)
{
	ComputePastReset(g_playerPast[player]);
	ComputeLeadReset(g_leadStill[player]);
}

bool zx::netsnapshot::BranchedThisTic(unsigned int id)
{
	return (g_branchedTic != NULL) && (id < SNAP_MAXID) && (g_branchedTic[id] != 0);
}

static void snap_DetourInit()
{
	if (g_detourActor != NULL)
		return;
	g_detourActor = new AActor*[SNAP_MAXID];
	memset(g_detourActor, 0, SNAP_MAXID * sizeof(AActor*));
	g_detourState = new FState*[SNAP_MAXID];
	memset(g_detourState, 0, SNAP_MAXID * sizeof(FState*));
	g_detourQ = new WORD[SNAP_MAXID];
	memset(g_detourQ, 0xFF, SNAP_MAXID * sizeof(WORD));
}

void zx::netsnapshot::NoteDetour(AActor* pActor, FState* pState)
{
	// [Doruk-Aksoy] The actor's own tick, the common case, which its mirror runs itself, costs nothing more.
	if ((pActor == NULL) || (pState == NULL) || (g_pSnapTickSelf == pActor) || (pActor->NetID == 0)
		|| (pActor->NetID >= SNAP_MAXID))
		return;
	snap_DetourInit();
	const unsigned int id = pActor->NetID;
	// [MGOOOOOO] One no capture has carried yet still goes by its state commands (SuppressesLegacyAnim), and a player's go on, to a copy that leaves its mirror the spawners (CopyLeavesToMirror).
	if (ComputeDetourNoted((pActor->player != NULL) || SuppressesLegacyAnim(pActor), g_detourActor[id] == pActor,
		pActor->GetTics(pState) == 0) == false)
		return;
	if (ClassSpawns(pActor->GetClass()) == false)
		return;
	// [Doruk-Aksoy] Only a chain that runs a mirror's action before it rests is worth an event.
	if (ComputeDetourRuns(pState, [pActor](FState* p) { return pActor->GetTics(p); },
		[](FState* p) { return p->GetNextState(); }, [](FState* p) { return IsSpawnerState(p); }) == false)
		return;
	g_detourActor[id] = pActor;
	g_detourState[id] = pState;
}

// [Doruk-Aksoy] Once per actor in the capture sweep: its detour since the last capture becomes this capture's.
static void snap_TakeDetour(AActor* pActor)
{
	if (g_detourActor == NULL)
		return;
	const unsigned int id = pActor->NetID;
	// [Doruk-Aksoy] A Death's whose way its record tells runs by that alone, as a detour's walk makes its own jumps.
	const bool bTold = (g_entryNotes[id].pActor == pActor) && (g_entryNotes[id].pWay != NULL)
		&& (g_entryNotes[id].pWay == g_detourState[id]);
	g_detourQ[id] = ((g_detourActor[id] == pActor) && (bTold == false))
		? QStateForState(pActor->GetClass(), g_detourState[id]) : (WORD)SNAP_STATE_UNKNOWN;
	g_detourActor[id] = NULL;
}

bool zx::netsnapshot::DetouredThisTic(unsigned int id, WORD& qstate)
{
	if ((g_detourQ == NULL) || (id >= SNAP_MAXID) || (g_detourQ[id] == SNAP_STATE_UNKNOWN))
		return false;
	qstate = g_detourQ[id];
	return true;
}

static bool snap_ClientMakes(const AActor* pActor, const FState* pState);

// [MGOOOOOO] A spawner state an actor ran this tic, with the place, angle and rest its action read.
struct SnapSpawnerRun
{
	const AActor*	pActor;		// compared and never dereferenced
	const PClass*	type;
	fixed_t			at[3];
	angle_t			angle;
	WORD			id;
	WORD			qstate;
	bool			bStill;
	int				tic;		// the tic it ran on, a flown missile's own (ActorTic)
};
static TArray<SnapSpawnerRun> g_spawnerRuns;
// [MGOOOOOO] The most one command tells, its count being a byte.
static const unsigned int SNAP_ENDED_MAX = 255;

void zx::netsnapshot::NoteSpawnerRun(AActor* pActor, const FState* pState)
{
	// [MGOOOOOO] Below level 3 a legacy copy no record has replaced yet runs its own states (SuppressesLegacyAnim).
	if ((pActor->NetID == 0) || (ClassSpawns(pActor->GetClass()) == false) || (snap_ClientMakes(pActor, pState) == false)
		|| (SuppressesLegacyAnim(pActor) == false))
		return;
	const WORD qstate = QStateForState(pActor->GetClass(), const_cast<FState*>(pState));
	if (qstate == SNAP_STATE_UNKNOWN)
		return;
	const SnapSpawnerRun run = { pActor, pActor->GetClass(), { pActor->x, pActor->y, pActor->z }, pActor->angle,
		(WORD)pActor->NetID, qstate, (pActor->velx == 0) && (pActor->vely == 0) && (pActor->velz == 0), ActorTic(pActor) };
	g_spawnerRuns.Push(run);
}

// [MGOOOOOO] Whether two runs were one actor's at one place, which one command tells.
static bool snap_SamePlace(const SnapSpawnerRun& a, const SnapSpawnerRun& b)
{
	return (a.pActor == b.pActor) && (a.id == b.id) && (a.bStill == b.bStill)
		&& (a.at[0] == b.at[0]) && (a.at[1] == b.at[1]) && (a.at[2] == b.at[2]);
}

void zx::netsnapshot::TellEnded()
{
	const unsigned int count = g_spawnerRuns.Size();
	for (unsigned int i = 0, next = 0; i < count; i = next)
	{
		const SnapSpawnerRun& run = g_spawnerRuns[i];
		for (next = i + 1; (next < count) && (next - i < SNAP_ENDED_MAX) && snap_SamePlace(run, g_spawnerRuns[next]); ++next) {}
		const AActor* const pHere = g_ActorNetIDList.findPointerByID(run.id);
		if ((pHere == run.pActor) && ((pHere->STFlags & STFL_HIDDEN_INSTEAD_OF_DESTROYED) == 0))
			continue;
		ServerCommands::FuaThingEnded command;
		// [MGOOOOOO] An id taken again already is told as none, so a client leaves its new holder alone.
		command.SetNetID(((pHere == NULL) || (pHere == run.pActor)) ? run.id : 0);
		command.SetType(run.type);
		command.SetTic((WORD)(gametic + 1));
		command.SetX(run.at[0]);
		command.SetY(run.at[1]);
		command.SetZ(run.at[2]);
		command.SetStill(run.bStill);
		for (unsigned int k = i; k < next; ++k)
		{
			ServerCommands::EndedState state;
			state.state = g_spawnerRuns[k].qstate;
			state.angle = g_spawnerRuns[k].angle;
			command.PushToStates(state);
		}
		command.sendCommandToClients();
	}
	g_spawnerRuns.Clear();
}

// Once per actor per tic in the capture sweep: a branch is an actor not where
// its previous state led, or a state entered again (design doc 5.2).

// How far a zero-duration chain is walked, past nested jump tables.
#define SNAP_ZEROCHAIN_MAX	16

// Whether pFrom's chain reaches pTo through zero-duration states, which the
// capture never sees, bounded since such a chain can be circular.
// [Doruk-Aksoy] features/subtic: by real time at pActor's speeds, as far as one tic can pass, its carry then not known.
static bool snap_ChainReaches(const AActor* pActor, FState* pFrom, FState* pTo)
{
	zx::subtic::FrameWalk walk(pActor, zx::subtic::FrameWalk::MostATic);
	FState* pAt = (pFrom != NULL) ? pFrom->GetNextState() : NULL;
	for (int step = 0; (step < SNAP_ZEROCHAIN_MAX) && (pAt != NULL); ++step)
	{
		if (pAt == pTo)
			return true;
		// A state with a duration is where the actor would have stopped.
		// [Doruk-Aksoy] Its shortest stay for a random one, as it may have rolled none.
		if (walk.Passes(pAt, false) == false)
			return false;
		pAt = pAt->GetNextState();
	}
	return false;
}

// [Kaori-Chani] A found branch into the lag census, dated by its id's note: the head it set since
// the last capture, else the state it holds where the note names it (B.24).
static void snap_CountLag(const AActor* pActor, unsigned int id)
{
	const SnapEntryNote& n = g_entryNotes[id];
	const bool bHead = (n.pActor == pActor) && (n.pHead != NULL)
		&& (n.headTic >= g_prevAnimTic[id]);
	if ((bHead == false) && (snap_Noted(pActor) == false))
	{
		++g_brLag[5];
		return;
	}
	const int lag = ComputeNotedAge(bHead ? n.headTic : n.tic, gametic);
	++g_brLag[(lag == 0) ? 0 : (lag == 1) ? 1 : (lag <= 6) ? 2 : (lag <= 15) ? 3 : 4];
}

static void snap_NoteBranch(AActor* pActor)
{
	if ((pActor == NULL) || (pActor->NetID == 0) || (pActor->NetID >= SNAP_MAXID))
		return;
	if (g_prevAnimState == NULL)
	{
		g_prevAnimState = new FState*[SNAP_MAXID];
		memset(g_prevAnimState, 0, SNAP_MAXID * sizeof(FState*));
		g_prevAnimTics = new int[SNAP_MAXID];
		memset(g_prevAnimTics, 0, SNAP_MAXID * sizeof(int));
		g_prevAnimTic = new int[SNAP_MAXID];
		memset(g_prevAnimTic, 0, SNAP_MAXID * sizeof(int));
		g_prevAnimActor = new AActor*[SNAP_MAXID];
		memset(g_prevAnimActor, 0, SNAP_MAXID * sizeof(AActor*));
		g_branchedTic = new BYTE[SNAP_MAXID];
		memset(g_branchedTic, 0, SNAP_MAXID);
	}
	const unsigned int id = pActor->NetID;

	// A different actor here is a first sight (compared, not dereferenced).
	if (g_prevAnimActor[id] != pActor)
	{
		g_prevAnimActor[id] = pActor;
		g_prevAnimState[id] = pActor->state;
		g_prevAnimTics[id] = pActor->tics;
		g_prevAnimTic[id] = gametic;
		g_branchedTic[id] = 0;
		++g_reentryReuse;
		return;
	}

	FState* pPrev = g_prevAnimState[id];
	FState* pNow = pActor->state;
	const int prevTics = g_prevAnimTics[id];
	g_branchedTic[id] = 0;
	if ((pPrev != NULL) && (pNow != NULL) && (pNow != pPrev)
		&& (snap_ChainReaches(pActor, pPrev, pNow) == false))
	{
		g_branchedTic[id] = 1;
		++g_branchCount;
		snap_CountLag(pActor, id);
	}
	// [Kaori-Chani] Or a SetState into it since that capture, which a catch-up's tics can hide.
	else if ((pPrev != NULL) && (pNow == pPrev) && ((pActor->tics > prevTics)
		|| ComputeNotedSince(snap_Noted(pActor), g_entryNotes[id].tic, g_prevAnimTic[id]))
		&& (snap_ChainReaches(pActor, pPrev, pPrev) == false))
	{
		// A re-entry, counted apart from branches, excluding a state that
		// loops to itself, which is the engine's ordinary advance.
		g_branchedTic[id] = 1;
		++g_branchCount;
		++g_reentryCount;
		snap_CountLag(pActor, id);
	}
	g_prevAnimState[id] = pNow;
	g_prevAnimTics[id] = pActor->tics;
	g_prevAnimTic[id] = gametic;
}

LookKeeps zx::netsnapshot::StateKeeps(const FState *pState)
{
	return (pState == NULL) ? LookKeeps{ false, false }
		: ComputeLookKeeps(pState->sprite == SPR_FIXED, pState->sprite == SPR_NOCHANGE, pState->GetSameFrame());
}

bool zx::netsnapshot::SkinKept(const AActor *pActor, const FState *pState)
{
	const FState *const pSpawn = pActor->GetDefault()->SpawnState;
	return (pState != NULL) && (pSpawn != NULL) && ComputeSkinKept(pState->sprite, pSpawn->sprite, SPR_TNT1,
		(pActor->flags4 & MF4_NOSKIN) != 0, pActor->IsKindOf(RUNTIME_CLASS(APlayerPawn)));
}

bool zx::netsnapshot::SpriteFrameEmpty(WORD spriteframe)
{
	return SpriteFromPack(spriteframe) == SPR_TNT1;
}

// Called from the per-client pass, where distance and staleness are known.
void zx::netsnapshot::BranchCensus(int distUnits, int staleTics, int velUnitsPerTic, bool bDeath)
{
	++g_brTotal;
	const int d = (distUnits < 512) ? 0 : (distUnits < 1024) ? 1 : (distUnits < 2048) ? 2
		: (distUnits < 4096) ? 3 : (distUnits < 8192) ? 4 : 5;
	++g_brDist[d];
	const int t = (staleTics < 2) ? 0 : (staleTics < 5) ? 1 : (staleTics < 10) ? 2
		: (staleTics < 35) ? 3 : 4;
	++g_brStale[t];
	++g_brVel[(velUnitsPerTic == 0) ? 0 : (velUnitsPerTic < 8) ? 1 : 2];
	if (bDeath)
	{
		++g_brDeaths;
		if (distUnits < 512)
			++g_brDeathsNear;
	}
}


// Hands over each ack whose artificial delay has expired, before the frame is
// built, so the delay acts as latency rather than a stalled client.
static void snap_ReleaseDelayedAcks()
{
	for (unsigned int i = 0; i < MAXPLAYERS; ++i)
	{
		for (unsigned int k = 0; k < g_delayedAcks[i].Size(); )
		{
			if (g_delayedAcks[i][k].dueFrame > g_snapFrame)
			{
				++k;
				continue;
			}
			OnAck(i, g_delayedAcks[i][k].seq, g_delayedAcks[i][k].history);
			g_delayedAcks[i].Delete(k);
		}
	}
}

// Monsters awake and hunting, so a log can be read against how busy the map
// actually was rather than how busy it looked.
static unsigned int	g_huntingMonsters = 0;
static unsigned int	g_liveMonsters = 0;
namespace zx { namespace netsnapshot {
QWORD		g_huntingAccum = 0;
QWORD		g_liveAccum = 0;
// Owned inventory left out of the capture, per frame and summed for the report.
static unsigned int	g_ownedSkipped = 0;
QWORD		g_ownedAccum = 0;
unsigned int	g_huntingFrames = 0;
}} // namespace zx::netsnapshot
static BYTE* g_curPresent = NULL;
static WORD* g_idleTics = NULL;
// [Kaori-Chani] Each id's generation at the capture that last saw it, and the ids this capture
// found a new occupant on, which every client's tracker enters again (B.11).
static BYTE* g_capturedGen = NULL;
static TArray<WORD> g_reusedIds;
// Which classes are entering, by rate, since enters re-sent over the ack round
// trip are a large share of the budget.
namespace zx { namespace netsnapshot {
unsigned int* g_enterByClass = NULL;		// indexed by classId
}} // namespace zx::netsnapshot

// Population by class, settled ones (unchanged for SNAP_SETTLE_TICS) apart,
// which says whether a slow refresh can help (9.3).
namespace zx { namespace netsnapshot {
unsigned int* g_popByClass = NULL;
unsigned int* g_popSettledByClass = NULL;
unsigned int  g_popTotal = 0;
unsigned int  g_popSettledTotal = 0;
unsigned int  g_enterClassTotal = 0;
SnapDirtyClassTally* g_dcCensusByClass = NULL;	// [Kaori-Chani] the dirty census's window
SnapUnwalkTally* g_uwCensusByClass = NULL;	// [Kaori-Chani] the unwalkable census's window
}} // namespace zx::netsnapshot

// [Kaori-Chani] The dirty and unwalkable censuses tally only while this is on, which netfadepulse
// and netfastflip set, each window allocated as it first tallies.
CVAR(Bool, fua_snap_classcensus, false, CVAR_NOSETBYACS | CVAR_FUA_DEV_MODE)

// [Kaori-Chani] A census's window by class, allocated empty on its first tally.
template <typename T> static T* snap_CensusWindow(T*& p)
{
	if (p == NULL)
	{
		p = new T[SNAP_MAXID];
		memset(p, 0, SNAP_MAXID * sizeof(T));
	}
	return p;
}

// [Kaori-Chani] The classes owning a state parameter that reads a user variable, found once.
static TMap<const PClass*, bool> g_uvReadOwners;
static bool g_uvReadOwnersBuilt = false;

// [Kaori-Chani] Whether a state a mirror runs passes a user variable's value to its action, or in a
// { } block to a call a mirror runs.
static bool snap_StateReadsUserVar(const FState* pState)
{
	if ((pState == NULL) || (pState->ActionFunc == NULL) || (pState->ParameterIndex == 0))
		return false;
	if (snap_FrameCalls(pState) > 0)
	{
		for (int i = 0; i < snap_FrameCalls(pState); ++i)
		{
			const FState call = g_frameCalls.call(pState, i);
			// [Kaori-Chani] A synced draw's A_Jump is a call a mirror runs too.
			if ((zx::netsnapshot::IsSpawnerState(&call) || (call.ActionFunc == g_cosJump))
				&& snap_StateReadsUserVar(&call))
				return true;
		}
		return false;
	}
	return snap_AnyActionParam(pState, [](unsigned int i) { return StateParams.ReadsUserVar(i); });
}

// [Kaori-Chani] Whether a frame's expressions read what callsMethod marks (a method, a pointer,
// gametic, consoleplayer): its action's parameters, or a { } block's own and its calls' parameters.
static bool snap_StateCallsMethod(const FState* pState)
{
	if ((pState == NULL) || (pState->ActionFunc == NULL) || (pState->ParameterIndex == 0))
		return false;
	if (snap_FrameCalls(pState) > 0)
	{
		if (StateParams.CallsMethod(pState->ParameterIndex - 1))
			return true;
		for (int i = 0; i < snap_FrameCalls(pState); ++i)
		{
			const FState call = g_frameCalls.call(pState, i);
			if (snap_StateCallsMethod(&call))
				return true;
		}
		return false;
	}
	return snap_AnyActionParam(pState, [](unsigned int i) { return StateParams.CallsMethod(i); });
}

// [Kaori-Chani] Whether a class declares user variables, which extend it past its native class.
static bool snap_DeclaresUserVars(const PClass* pType)
{
	const PClass* pNative = pType;
	while (pNative->bRuntimeClass && (pNative->ParentClass != NULL))
		pNative = pNative->ParentClass;
	return pType->Size > pNative->Size;
}

// [Kaori-Chani] Whether a frame runs A_ClientsideACSExecute, as its action or a { } block's call.
static bool snap_RunsClientScript(const FState* pState)
{
	if (zx::netsnapshot::IsClientScriptState(pState))
		return true;
	for (int i = 0; i < snap_FrameCalls(pState); ++i)
	{
		const FState call = g_frameCalls.call(pState, i);
		if (zx::netsnapshot::IsClientScriptState(&call))
			return true;
	}
	return false;
}

// [Kaori-Chani] Where a class's state parameters read a user variable, in its own states and
// those it inherits, as ClassSpawns looks: SNAPUV_READS_.
static int snap_ClassUserVarReads(const PClass* pType)
{
	if (g_uvReadOwnersBuilt == false)
	{
		for (unsigned int i = 0; i < StateParams.Size(); ++i)
			if (StateParams.ReadsUserVar(i) && (StateParams.GetOwner(i) != NULL))
				g_uvReadOwners[StateParams.GetOwner(i)] = true;
		g_uvReadOwnersBuilt = true;
	}
	int reads = SNAPUV_READS_NONE;
	// [Kaori-Chani] A CLIENTSIDE script reads any user variable through GetUserVariable, which no
	// parameter shows, so a class declaring one reads them in any frame that runs one.
	const PClass* const pTop = RUNTIME_CLASS(AActor);
	for (const PClass* p = pType; snap_DeclaresUserVars(pType) && (p != NULL) && (p != pTop);
		p = p->ParentClass)
	{
		for (int s = 0; (p->ActorInfo != NULL) && (s < p->ActorInfo->NumOwnedStates); ++s)
			if (snap_RunsClientScript(&p->ActorInfo->OwnedStates[s]))
				return SNAPUV_READS_SPAWNER;
	}
	for (const PClass* p = pType; (p != NULL) && (p != RUNTIME_CLASS(AActor)); p = p->ParentClass)
	{
		if (g_uvReadOwners.CheckKey(p) == NULL)
			continue;
		reads = SNAPUV_READS_ELSEWHERE;
		for (int s = 0; (p->ActorInfo != NULL) && (s < p->ActorInfo->NumOwnedStates); ++s)
		{
			const FState* pState = &p->ActorInfo->OwnedStates[s];
			// [Kaori-Chani] A frame a mirror may draw A_Jump in as well, by its frame alone, as
			// both ends must agree on whose words travel whether or not either draws.
			if ((zx::netsnapshot::IsSpawnerState(pState) || snap_JumpDrawFrame(pState))
				&& snap_StateReadsUserVar(pState))
				return SNAPUV_READS_SPAWNER;
		}
	}
	return reads;
}

// [Kaori-Chani] SNAPLAST_* of each class's instant frames looked at (snap_LastNoted).
static std::map<std::pair<const PClass*, const FState*>, unsigned int> g_lastFound;

// [Kaori-Chani] Whether each class's user variables travel, by network index: 0 not yet looked
// at, 1 not, 2 they do.
static BYTE g_uvTravel[SNAP_MAXID];

void zx::netsnapshot::ForgetClassData()
{
	g_actionDecls.Clear();
	g_jdStates.Clear();
	g_specialStates.Clear();
	g_lastFound.clear();
	if (g_classSpawns != NULL)
		memset(g_classSpawns, 0, SNAP_MAXID);
	if (g_classDraws != NULL)
		memset(g_classDraws, 0, SNAP_MAXID);
	// [Kaori-Chani] And what is kept by a parameter's class, or by network index.
	g_cosSpecialOwners.Clear();
	g_uvReadOwners.Clear();
	g_uvReadOwnersBuilt = false;
	memset(g_uvTravel, 0, sizeof(g_uvTravel));
	ForgetMirrorClassData();
}

bool zx::netsnapshot::UserVarWords(const PClass* pType, unsigned int& first, unsigned int& words)
{
	first = words = 0;
	const unsigned int classId = (pType != NULL) ? pType->getActorNetworkIndex() : 0;
	if ((classId == 0) || (classId >= SNAP_MAXID))
		return false;
	if (g_uvTravel[classId] == 0)
		g_uvTravel[classId] = (snap_ClassUserVarReads(pType) == SNAPUV_READS_SPAWNER) ? 2 : 1;
	if (g_uvTravel[classId] != 2)
		return false;
	// [Kaori-Chani] Only a user variable's declaration extends a class past its native one.
	const PClass* pNative = pType;
	while (pNative->bRuntimeClass && (pNative->ParentClass != NULL))
		pNative = pNative->ParentClass;
	if (pType->Size <= pNative->Size)
		return false;
	first = pNative->Size;
	// [Kaori-Chani] A word past a two-byte index is never told.
	words = (pType->Size - pNative->Size) / 4;
	if (words > 0x10000)
		words = 0x10000;
	return words != 0;
}

// [Kaori-Chani] Prints the draws a mirror must make as the server did, on both ends, so the two
// line up (the module README's Dev tools).
CVAR(Bool, fua_snap_debug_jumplog, false, CVAR_NOSETBYACS | CVAR_FUA_DEV_MODE)

// [Kaori-Chani] By net id, the tic of an actor's last A_Jump call and the calls made in it.
static int* g_jdTic = NULL;
static BYTE* g_jdCalls = NULL;
// [Kaori-Chani] The innermost A_Jump whose parameters are being read, its draw synced or not.
static zx::netsnapshot::JumpDrawScope* g_jdOpen = NULL;

// [Kaori-Chani] The two made on the first call, no tic seen.
static void snap_JumpCallsReady()
{
	if (g_jdTic != NULL)
		return;
	g_jdTic = new int[SNAP_MAXID];
	g_jdCalls = new BYTE[SNAP_MAXID];
	memset(g_jdTic, 0xFF, SNAP_MAXID * sizeof(int));
	memset(g_jdCalls, 0, SNAP_MAXID);
}

void zx::netsnapshot::SkipJumpDraws(unsigned int id, int tic, const FState* pState)
{
	if ((pState == NULL) || (pState->ActionFunc == NULL) || (id >= SNAP_MAXID)
		|| (snap_JumpDrawOn() == false))
		return;
	snap_CosFindFuncs();
	const bool bBlock = snap_FrameCalls(pState) > 0;
	const int calls = ComputeFrameJumpCalls(
		(bBlock == false) && (g_cosJump != NULL) && (pState->ActionFunc == g_cosJump),
		bBlock && ((snap_JumpDrawBits(pState) & (JD_FRAME | JD_SPAWNS)) != 0),
		(bBlock && (g_frameCalls.always != NULL) && (g_cosJump != NULL))
			? g_frameCalls.always(pState, g_cosJump) : 0);
	if (calls == 0)
		return;
	snap_JumpCallsReady();
	ComputeSkipJumpCalls(g_jdTic[id], g_jdCalls[id], tic, calls);
}

// [Kaori-Chani] Whether a frame is an A_Jump alone whose draw its parameters tell, both constant.
static bool snap_JumpTold(const FState* pState)
{
	snap_CosFindFuncs();
	return (g_cosJump != NULL) && (pState->ActionFunc == g_cosJump)
		&& (snap_FrameCalls(pState) == 0)
		&& ((snap_JumpDrawBits(pState) & (JD_SPECIAL | JD_METHOD)) == 0)
		&& (snap_CosConstParam(pState, 0) != NULL) && (snap_CosConstParam(pState, 1) != NULL);
}

// [Kaori-Chani] Whether no client can tell where a frame's jump goes, or can number the A_Jump
// calls after it in its tic (JumpDrawTells).
static bool snap_JumpBlind(const FState* pState)
{
	if (snap_FrameCalls(pState) > 0)
		return (snap_JumpDrawBits(pState) & (JD_FRAME | JD_SPAWNS | JD_NAMES)) != 0;
	return (snap_JumpDrawBits(pState) & JD_NAMES) && (snap_JumpTold(pState) == false);
}

bool zx::netsnapshot::JumpDrawTells(const FState* pState, AActor* pActor, unsigned int id, int tic,
	int& call, FState*& pTo)
{
	pTo = NULL;
	if ((call < 0) || (pState->ActionFunc == NULL) || (id >= SNAP_MAXID)
		|| (snap_JumpDrawOn() == false))
		return false;
	snap_CosFindFuncs();
	// [Kaori-Chani] A block's calls may stand under a condition, so none after it has a number.
	if (snap_FrameCalls(pState) > 0)
	{
		call = ((snap_JumpDrawBits(pState) & (JD_FRAME | JD_SPAWNS)) != 0) ? -1 : call;
		return false;
	}
	if ((g_cosJump == NULL) || (pState->ActionFunc != g_cosJump))
		return false;
	const unsigned int made = ((g_jdTic != NULL) && (g_jdTic[id] == tic)) ? g_jdCalls[id] : 0;
	const unsigned int at = made + (unsigned int)call++;
	if (snap_JumpTold(pState) == false)
		return false;
	const int pick = ComputeJumpPick(snap_CosConstParam(pState, 0)->EvalExpression(NULL).GetInt(),
		snap_CosConstParam(pState, 1)->EvalExpression(NULL).GetInt(),
		ComputeJumpDraw(id, tic, at, 0),
		ComputeJumpDraw(id, tic, at, 1));
	if (pick >= 2)
		pTo = snap_NamedState(pState->ParameterIndex - 1 + pick, pActor);
	return true;
}

bool zx::netsnapshot::LastWay::Passes(FState* p, AActor* pActor, int at, FState*& pOn)
{
	if (IsServerDeathState(p))
		return false;
	call = (from + at == tic) ? call : 0;
	tic = from + at;
	pOn = NULL;
	FState* named[1];
	const bool bTold = JumpDrawTells(p, pActor, id, tic, call, pOn);
	return bTold || (StateJumpTargets(p, pActor->GetClass(), named, 1) == 0);
}

zx::netsnapshot::JumpDrawScope::JumpDrawScope(const AActor* pSelf, const AActor* pOwner)
	: pOuter(g_jdOpen), id(0), tic(0), call(0), rolls(0), bOpen(false), bClosed(false),
	bMethods((pOuter != NULL) && pOuter->bMethods)
{
	// [Kaori-Chani] Open even where unsynced, so an outer draw's rolls never reach this one's.
	g_jdOpen = this;
	Open(pSelf, pOwner);
}

zx::netsnapshot::JumpDrawScope::JumpDrawScope(const AActor* pSelf, const AActor* pOwner,
	const FState* pBlock)
	: pOuter(g_jdOpen), id(0), tic(0), call(0), rolls(0), bOpen(false), bClosed(false),
	bMethods((pOuter != NULL) && pOuter->bMethods)
{
	g_jdOpen = this;
	// [Kaori-Chani] By the frame alone, so both ends number the same blocks.
	if ((snap_FrameCalls(pBlock) == 0)
		|| ((snap_JumpDrawBits(pBlock) & (JD_FRAME | JD_SPAWNS)) == 0))
		return;
	Open(pSelf, pOwner);
	// [Kaori-Chani] A mirror runs a spawning block a method steers, but never jumps in it (A12).
	bMethods = bMethods || ((NETWORK_GetState() != NETSTATE_SERVER)
		&& ((snap_JumpDrawBits(pBlock) & JD_METHOD) != 0));
}

void zx::netsnapshot::JumpDrawScope::Open(const AActor* pSelf, const AActor* pOwner)
{
	if ((pSelf == NULL) || (pOwner != pSelf) || (snap_JumpDrawOn() == false))
		return;
	if (NETWORK_GetState() == NETSTATE_SERVER)
	{
		if ((snap_GateOn() == false) || (pSelf->NetID == 0)
			|| ((unsigned int)pSelf->NetID >= SNAP_MAXID))
			return;
		id = (unsigned int)pSelf->NetID;
		tic = ActorTic(pSelf);
	}
	else if (MirrorDrawTic(pSelf, id, tic) == false)
		return;
	snap_JumpCallsReady();
	call = ComputeJumpCall(g_jdTic[id], g_jdCalls[id], tic);
	bOpen = true;
}

zx::netsnapshot::JumpDrawScope::~JumpDrawScope()
{
	Close();
}

void zx::netsnapshot::JumpDrawScope::Close()
{
	if (bClosed)
		return;
	bClosed = true;
	g_jdOpen = pOuter;
}

bool zx::netsnapshot::JumpDrawScope::Roll(int mod, int& out)
{
	if ((bOpen == false) || bClosed)
		return false;
	out = (int)ComputeJumpRoll(id, tic, call, rolls++, (unsigned int)mod);
	return true;
}

int zx::netsnapshot::JumpDrawRoll(FRandom& rng, int mod)
{
	int out = 0;
	if ((g_jdOpen != NULL) && g_jdOpen->Roll(mod, out))
		return out;
	++g_ownDraws;
	return rng(mod);
}

int zx::netsnapshot::JumpDrawByte(FRandom& rng)
{
	int out = 0;
	if ((g_jdOpen != NULL) && g_jdOpen->Roll(256, out))
		return out;
	++g_ownDraws;
	return rng();
}

int zx::netsnapshot::JumpDrawRandom2(FRandom& rng, int mask)
{
	int t = 0, u = 0;
	if ((g_jdOpen != NULL) && g_jdOpen->Roll(256, t) && g_jdOpen->Roll(256, u))
		return (t & mask & 255) - (u & mask & 255);
	++g_ownDraws;
	return rng.Random2(mask);
}

int zx::netsnapshot::JumpDrawScope::Pick(int count, int maxchance)
{
	if ((bOpen == false) || bMethods)
		return -1;
	const int pick = ComputeJumpPick(count, maxchance, ComputeJumpDraw(id, tic, call, 0),
		ComputeJumpDraw(id, tic, call, 1));
	if (fua_snap_debug_jumplog)
		Printf("[jumpdraw] %s id %u tic %d call %u pick %d gametic %d\n",
			(NETWORK_GetState() == NETSTATE_SERVER) ? "server" : "mirror", id, tic, call, pick,
			gametic);
	return pick;
}

// [Kaori-Chani] One line of A_Tracer's gate for fua_snap_debug_jumplog: whose clock, the id,
// the tic it read and whether that smokes.
static int snap_TracerLog(const char* pszSide, unsigned int id, int tic)
{
	if (fua_snap_debug_jumplog)
		Printf("[jumpdraw] tracer %s id %u tic %d smoke %d gametic %d\n", pszSide, id, tic,
			(tic & 3) == 0, gametic);
	return tic;
}

int zx::netsnapshot::TracerTic(const AActor* pSelf, int levelTime)
{
	if ((pSelf == NULL) || snap_InDemo())
		return levelTime;
	// [Kaori-Chani] The level clock's line names the actor's own net id, which a mirror may lack.
	const unsigned int netid = (pSelf->NetID > 0) ? (unsigned int)pSelf->NetID : 0;
	if (NETWORK_GetState() == NETSTATE_SERVER)
		return snap_GateOn() ? snap_TracerLog("server", netid, ActorTic(pSelf))
			: snap_TracerLog("level", netid, levelTime);
	unsigned int id = 0;
	int tic = 0;
	return MirrorDrawTic(pSelf, id, tic) ? snap_TracerLog("mirror", id, tic)
		: snap_TracerLog("level", netid, levelTime);
}

void zx::netsnapshot::NoteAppearDecision(WORD classId, int reason)
{
	if (fua_snap_classcensus)
		ComputeUnwalkNote(snap_CensusWindow(g_uwCensusByClass)[classId], reason);
}

void zx::netsnapshot::snap_UnwalkWindowEnd()
{
	if (g_uwCensusByClass != NULL)
		memset(g_uwCensusByClass, 0, SNAP_MAXID * sizeof(SnapUnwalkTally));
}

static TArray<SnapEntityState> g_capture;
static TArray<BYTE> g_capturePriority;		// parallel to g_capture, server-only
static TArray<BYTE>		g_deltaBuf;
static TArray<BYTE>		g_zstdBuf;




namespace zx { namespace netsnapshot {
SnapStats g_stats;
}} // namespace zx::netsnapshot

// [Kaori-Chani] The dirty census by class names its groups in the order below.
static_assert(SNAPDC_GROUPS == SNAP_GROUP_COUNT, "dirtycls_compute.h's groups are the snapshot's");

// Attributes a dirty record's mask to its groups (not an enter's: all).
static void snap_TallyGroups(DWORD mask, const SnapEntityState& st)
{
	unsigned int grpBytes[SNAP_GROUP_COUNT] = {};
	unsigned int grpMask = 0;
	for (unsigned int g = 0; g < SNAP_GROUP_COUNT; ++g)
	{
		if (mask & GroupBit(g))
		{
			grpBytes[g] = GroupBytesFor(ServerMapFrame(), GroupBit(g), st);
			grpMask |= 1u << g;
			++g_stats.grpRecs[g];
			g_stats.grpBytes[g] += grpBytes[g];
		}
	}
	// [Kaori-Chani] And the dirty census by class, by the class the capture took, while it tallies.
	if (fua_snap_classcensus)
		ComputeDirtyClassNote(snap_CensusWindow(g_dcCensusByClass)[st.classId], grpMask, grpBytes);
}

void zx::netsnapshot::snap_DirtyClassWindowEnd()
{
	if (g_dcCensusByClass != NULL)
		memset(g_dcCensusByClass, 0, SNAP_MAXID * sizeof(SnapDirtyClassTally));
}

static int g_lastCaptureTic = -1;

//*****************************************************************************
//	STREAM RECORDER (design doc appendix B)
//
// Every capture to a .zsnap file, from a full baseline, so server traffic
// replays through the client's decoder; one recording, one map.

namespace zx { namespace netsnapshot {
FILE* g_recordFile = NULL;
unsigned int	g_recordRecords = 0;
QWORD		g_recordBytes = 0;
}} // namespace zx::netsnapshot

static void snap_RecordWrite32(DWORD v) { fwrite(&v, 4, 1, g_recordFile); }
static void snap_RecordWrite16(WORD v) { fwrite(&v, 2, 1, g_recordFile); }

static void snap_RecordStop(const char* pszReason)
{
	if (g_recordFile == NULL)
		return;

	fclose(g_recordFile);
	g_recordFile = NULL;
	Printf("fua_snap_record: stopped (%s). %u records, %.1f MB written.\n",
		pszReason, g_recordRecords, (double)g_recordBytes / (1024.0 * 1024.0));
}

// [Kaori-Chani] The engine's clock, not one of the module's own: GhostFrame samples at the tic's
// end from I_GetTimeFrac, which is on I_MSTime, and I_MSTime pauses while the engine freezes
// time (a wipe, a save). An epoch of its own ran ahead by the startup and every freeze since,
// so mirrors were sampled that far in the past and a short-lived missile was never drawn.
unsigned int zx::netsnapshot::NowMS()
{
	return I_MSTime();
}

static void snap_RecordCapture(unsigned int spanTics, const TArray<BYTE>& raw, unsigned int zstdSize)
{
	if (g_recordFile == NULL)
		return;

	// Store whichever form is smaller; the reader distinguishes by size.
	const bool storeCompressed = (zstdSize > 0) && (zstdSize < raw.Size());
	const unsigned int storedSize = storeCompressed ? zstdSize : raw.Size();

	snap_RecordWrite32((DWORD)gametic);
	snap_RecordWrite32((DWORD)NowMS());
	snap_RecordWrite16((WORD)(spanTics > 0xFFFF ? 0xFFFF : spanTics));
	snap_RecordWrite32(raw.Size());
	snap_RecordWrite32(storedSize);

	if (storedSize > 0)
	{
		const BYTE* pPayload = storeCompressed ? &g_zstdBuf[0] : &raw[0];
		if (fwrite(pPayload, 1, storedSize, g_recordFile) != storedSize)
		{
			snap_RecordStop("write failed - disk full?");
			return;
		}
	}

	++g_recordRecords;
	g_recordBytes += 18 + storedSize;
}

//*****************************************************************************
//	THE CATCH-UP CLAMP

// [Kaori-Chani] The run of dropping pumps, and the window's counts for the report.
static SnapCatchUpRun	g_catchRun = { 0, 0, 0, 0, -(TICRATE * SNAPCATCHUP_WARN_SECS) };
static unsigned int		g_catchDropped = 0;		// tics dropped over the window
static unsigned int		g_catchPumps = 0;		// pumps that dropped any
static unsigned int		g_catchWorst = 0;		// the most one pump dropped
static unsigned int		g_catchRuns = 0;		// runs begun
static int				g_catchWorstPercent = 100;	// the slowest the run's game time read

// The tics this pump may run. Gate off it is every tic the clock passed, as stock catches up; on,
// the rest are dropped and game time dilates rather than the world running behind its own clock.
unsigned int zx::netsnapshot::CatchUpTics(unsigned int deltaTics, unsigned int nowMS)
{
	if (snap_GateOn() == false)
	{
		g_catchRun.pumps = 0;
		return deltaTics;
	}

	const bool bWasRunning = (g_catchRun.pumps > 0);
	const SnapCatchUpOut out = ComputeCatchUp(deltaTics, fua_snap_maxcatchuptics, nowMS,
		gametic, level.maptime, TICRATE, g_catchRun);
	if (out.dropped > 0)
	{
		g_catchDropped += out.dropped;
		++g_catchPumps;
		if (out.dropped > g_catchWorst)
			g_catchWorst = out.dropped;
		if (bWasRunning == false)
			++g_catchRuns;
		if (out.percent < g_catchWorstPercent)
			g_catchWorstPercent = out.percent;
	}
	if (out.bWarn)
	{
		snap_Warn("Server overloaded: game time is running at %d%% of real time. "
			"(Simulation cannot sustain %d Hz at current load.)\n", out.percent, TICRATE);
	}
	return out.tics;
}

// What the window's clamp did, for the report; reset on read.
void zx::netsnapshot::snap_CatchUpStats(unsigned int& dropped, unsigned int& pumps,
	unsigned int& worst, unsigned int& runs, int& worstPercent)
{
	dropped = g_catchDropped;
	pumps = g_catchPumps;
	worst = g_catchWorst;
	runs = g_catchRuns;
	worstPercent = g_catchWorstPercent;
	g_catchDropped = g_catchPumps = g_catchWorst = g_catchRuns = 0;
	g_catchWorstPercent = 100;
}

//*****************************************************************************
//	INITIALIZATION

// Every snapshot cvar not at its default, skipping CVAR_AUTO ones, the ini's
// placeholders for names this build no longer has.
void zx::netsnapshot::ReportCvars()
{
	FString line;
	unsigned int n = 0;
	for (FBaseCVar* pVar = CVars; pVar != NULL; pVar = pVar->GetNext())
	{
		if (pVar->GetFlags() & CVAR_AUTO)
			continue;
		const char* pszName = pVar->GetName();
		const bool bServer = (strncmp(pszName, "fua_snap", 8) == 0)
			&& ((pszName[8] == '\0') || (pszName[8] == '_'));
		if ((bServer == false) && (strncmp(pszName, "fua_csnap_", 10) != 0))
			continue;
		// Copied: the string form of a numeric cvar lives in one static buffer.
		const UCVarValue nowRep = pVar->GetGenericRep(CVAR_String);
		const FString now = (nowRep.String != NULL) ? nowRep.String : "";
		const UCVarValue defRep = pVar->GetGenericRepDefault(CVAR_String);
		const FString def = (defRep.String != NULL) ? defRep.String : "";
		if (now.Compare(def) == 0)
			continue;
		line.AppendFormat("%s%s=%s (%s)", (n > 0) ? ", " : "", pszName, now.GetChars(), def.GetChars());
		++n;
	}
	if (n > 0)
		Printf("[snap] cvars off default: %s\n", line.GetChars());
	else
		Printf("[snap] cvars: all at default\n");
}

static void snap_Init()
{
	if (g_snapInitialized)
		return;

	ReportCvars();
	// Class indices are contiguous from 1, so the bit's own index existing
	// means one reaches it; the writer would then alias it to a target.
	if (NETWORK_GetClassFromIdentification((USHORT)SNAP_CLASS_TARGET) != NULL)
		I_Error("snapshot: an actor class index reaches SNAP_CLASS_TARGET (%u)", (unsigned int)SNAP_CLASS_TARGET);

	g_prevState = new SnapEntityState[SNAP_MAXID];
	g_prevPresent = new BYTE[SNAP_MAXID];
	g_curPresent = new BYTE[SNAP_MAXID];
	g_idleTics = new WORD[SNAP_MAXID];
	g_targetAtId = new WORD[SNAP_MAXID];
	memset(g_targetAtId, 0, SNAP_MAXID * sizeof(WORD));
	g_targetGenAtId = new BYTE[SNAP_MAXID];
	memset(g_targetGenAtId, 0, SNAP_MAXID);
	g_capturedGen = new BYTE[SNAP_MAXID];
	memset(g_capturedGen, 0, SNAP_MAXID);
	g_deathEntryAt = new SnapDeathEntryAt[SNAP_MAXID];
	memset(g_deathEntryAt, 0, SNAP_MAXID * sizeof(SnapDeathEntryAt));
	g_bNoteEntries = true;
	g_velFracAtId = new SnapVelFrac[SNAP_MAXID];
	memset(g_velFracAtId, 0, SNAP_MAXID * sizeof(SnapVelFrac));
	g_hasVelFrac = new BYTE[SNAP_MAXID];
	memset(g_hasVelFrac, 0, SNAP_MAXID);
	g_flagWords = new SnapFlagWords[SNAP_MAXID];
	memset(g_flagWords, 0, SNAP_MAXID * sizeof(SnapFlagWords));
	// classId is an actor network index, bounded by the same 16-bit space the
	// wire format uses for entity ids.
	g_enterByClass = new unsigned int[SNAP_MAXID];
	memset(g_enterByClass, 0, SNAP_MAXID * sizeof(unsigned int));
	g_popByClass = new unsigned int[SNAP_MAXID];
	memset(g_popByClass, 0, SNAP_MAXID * sizeof(unsigned int));
	g_popSettledByClass = new unsigned int[SNAP_MAXID];
	memset(g_popSettledByClass, 0, SNAP_MAXID * sizeof(unsigned int));
	memset(g_prevPresent, 0, SNAP_MAXID);
	memset(g_curPresent, 0, SNAP_MAXID);
	memset(g_idleTics, 0, SNAP_MAXID * sizeof(WORD));
	g_stats.Reset();
	g_snapInitialized = true;
}

// The capture payload's id base, reset with the buffer and nowhere else.
static SnapIdCursor g_deltaIds;

// Append one record to the delta buffer using the shared codec (format.h),
// writing straight into the buffer with no intermediate copy.
static void snap_AppendRecord(WORD id, DWORD mask, WORD classId, const SnapEntityState& st,
	WORD targetId = 0, const SnapVelFrac* pFrac = NULL, BYTE shooterGen = 0)
{
	const unsigned int base = g_deltaBuf.Size();
	g_deltaBuf.Resize(base + SNAP_MAX_RECORD_BYTES);
	const unsigned int n = WriteRecord(&g_deltaBuf[base], ServerMapFrame(),
		id, g_deltaIds, mask, classId, st, NULL, targetId, CapturedFlagWords(id), pFrac,
		shooterGen, CapturedSyncValues(id, mask));
	g_deltaBuf.Resize(base + n);
}

static void snap_SendToClients();

//*****************************************************************************
//	WHERE THE MODULE WRITES

bool zx::netsnapshot::SnapFileNameBad(const char *pszName)
{
	return (pszName == NULL) || ComputeSnapFileNameBad(pszName);
}

FString zx::netsnapshot::SnapFileFind(const char *pszName)
{
	if (SnapFileNameBad(pszName))
		return FString(pszName);		// a path of its own: taken as it is
	const FString path = SnapFilePath(pszName);
	FILE *f = fopen(path.GetChars(), "rb");
	if (f == NULL)
		return FString(pszName);
	fclose(f);
	return path;
}

FString zx::netsnapshot::SnapFilePath(const char *pszName)
{
	FString dir = M_GetFuaUserPath();
	dir << "/net-snapshot";
	CreatePath(dir.GetChars());
	FString path = dir;
	path << "/" << pszName;
	return path;
}

//*****************************************************************************
//	ENTITY PROPERTIES
//
// A mirror is spawned from its class, so only what a script moved away from that class
// has to travel. One slot per such entity, walked by the emitter.

namespace {
struct SnapPropSlot
{
	WORD		netID;		// 0 for a free slot
	WORD		gen;		// bumped when any carried property moves
	WORD		seen;		// the capture pass that last visited it
	SnapProps	props;
};
}
// The wire's slot count is the materials feature's own, which is where the values come
// from: a build that raised one and not the other would send part of a set.
typedef char snap_assert_prop_uniform_slots[
	(SNAP_PROPS_UNIFORM_SLOTS == zx::actormaterials::kActorUniformVec4s) ? 1 : -1];

static SnapPropSlot	g_propSlots[SNAPPROP_MAXSLOTS];
// [Kaori-Chani] NetID to slot + 1, 0 being none, so the capture needs no scan.
static WORD			g_propByID[SNAP_MAXID];
// What was told for this id, so a set that never changes needs no slot: 0 is nothing told,
// written when an id leaves and at PropForget, and never a real mark's value.
static DWORD		g_propMark[SNAP_MAXID];
// Every live marked entity, told or not, which every client walks in full every frame, so a
// set reaches one that is sent no record of its own (capture.md).
static TArray<WORD>	g_propMarkedIds;
// [Kaori-Chani] Ids whose args SetThingArguments would have sent since the capture last saw them.
static BYTE			g_propArgsMarked[SNAP_MAXID];
// [Kaori-Chani] Ids a one-shot SetThingProperty(APROP_Alpha) was suppressed for, and the exact
// alpha each was told at, ExactAlphaOf's (0 for none), kept while its 63rd is the live one.
static BYTE			g_propAlphaMarked[SNAP_MAXID];
static WORD			g_propAlpha[SNAP_MAXID];
// [Kaori-Chani] Ids a one-shot SetThingSpriteFrame was sent or suppressed for, and the sprite each
// copied, held while the entity stays in that qstate with that sprite and frame.
namespace {
struct SnapPropSprite
{
	WORD	sprite;
	BYTE	frame;
	BYTE	held;
	WORD	state;
};
}
static BYTE			g_propSpriteMarked[SNAP_MAXID];
static SnapPropSprite	g_propSprite[SNAP_MAXID];
// [MGOOOOOO] The tics each id has shown a picture no new mirror would, told by nothing yet (ComputeKeptRest), or SNAP_REST_TOLD while it is told for that alone.
static BYTE			g_propKeptRest[SNAP_MAXID];
#define SNAP_REST_TOLD	0xFF
// [Kaori-Chani] Ids a member's legacy command went or was suppressed for to everyone, by bit, and
// the members each holds as last taken, until it leaves.
namespace {
struct SnapPropMembers
{
	int		v[SNAP_PROPS_MEMBER_COUNT];
};
}
static BYTE			g_propMembersMarked[SNAP_MAXID];
static BYTE			g_propMembersHeld[SNAP_MAXID];
static TMap<WORD, SnapPropMembers>	g_propMemberValues;
// [Kaori-Chani] Each id's scripted-marine sprite override as SetSprite last made it, 0 for none.
static WORD			g_propMarine[SNAP_MAXID];
static unsigned int	g_propLive = 0, g_propChanges = 0;
static unsigned int	g_propOverflow = 0, g_propTruncated = 0;
static WORD			g_propPass = 0;
namespace zx { namespace netsnapshot {
unsigned int	g_propMarked = 0;	// sets marked to be told, needing no slot
}} // namespace zx::netsnapshot
// [Kaori-Chani] The walk's size, counted rather than timed: a counter read an actor costs the
// order of the walk itself, and the sweep below is the only part a bracket can hold.
static QWORD		g_propWalks = 0, g_propSteps = 0;
static QWORD		g_propSweepRaw = 0;
// [Kaori-Chani] Each class's sends from the table since fua_snap_propclasses last ran, by class
// network index, and the gametic that window opened on.
static TArray<SnapPropClassSends>	g_propSendsByClass;
static int			g_propSendsSince = 0;
// Generations come from here, never from the slot: a slot freed and taken by another
// entity must not reuse a number a client has already been sent for that slot.
static WORD			g_propGenNext = 0;

static WORD snap_PropGen()
{
	// 0 is what every client's array starts at, meaning nothing sent.
	++g_propGenNext;
	if (g_propGenNext == 0)
		++g_propGenNext;
	return g_propGenNext;
}

// [Kaori-Chani] A class's material as InitActor starts its actors on it, since the defaults hold
// only its name and their fua_material is always 0.
static int snap_ClassMaterial(const AActor * pDef)
{
	const FName name = pDef->Ext().fua_MaterialName;
	return (name == NAME_None) ? 0 : (zx::actormaterials::MaterialIndex(name.GetChars()) + 1);
}

// [Kaori-Chani] Whether a body's team and friend player can decide shoot-through-allies: a
// non-player, but not a missile no missile can stop at, as every player's missile has one.
static bool snap_HasAllies(const AActor * pActor)
{
	if (pActor->player != NULL)
		return false;
	if ((pActor->flags & MF_MISSILE) == 0)
		return true;
	return (pActor->flags & (MF_SOLID | MF_SHOOTABLE)) != 0;
}

// [Kaori-Chani] Whether an actor's species is off its class's, none yet being the class's.
static bool snap_SpeciesOff(const AActor * pActor, const AActor * pDef)
{
	const FName own = pActor->Species;
	if ((own == NAME_None) || (own == pDef->Species))
		return false;
	return own != AActor::SpeciesOfType(pActor->GetClass());
}

// [Kaori-Chani] A missile's shooter where it isn't the one its enter named, as a reflection or a
// pointer action leaves it, else 0.
static WORD snap_ShooterOff(const AActor * pActor)
{
	const unsigned int id = pActor->NetID;
	if ((g_targetAtId == NULL) || (id == 0) || (id >= SNAP_MAXID)
		|| (((pActor->flags & MF_MISSILE) == 0) && (g_targetAtId[id] == 0)))
		return 0;
	// [Kaori-Chani] A TObjPtr reads only on a non-const actor, as its barrier may clear it.
	const AActor * const pTarget = const_cast<AActor *>(pActor)->target;
	const WORD now = (pTarget != NULL) ? (WORD)pTarget->NetID : (WORD)0;
	return ((now != 0) && (now != g_targetAtId[id])) ? now : (WORD)0;
}

// [Kaori-Chani] Whether an actor's name tag is off its class's: none where the class has one, or
// another text.
bool zx::netsnapshot::TagOffClass(const AActor * pActor)
{
	const FString * const pOwn = pActor->Ext().Tag;
	const FString * const pClass = pActor->GetDefault()->Ext().Tag;
	if (pOwn == pClass)
		return false;
	if ((pOwn == NULL) || (pClass == NULL))
		return true;
	return pOwn->Compare(*pClass) != 0;
}

// [Kaori-Chani] Whether an actor's visible rotation, #644's four angles, is off its class's.
static bool snap_VisibleOff(const AActor * pActor, const AActor * pDef)
{
	const ZxActorExt & ext = pActor->Ext();
	const ZxActorExt & def = pDef->Ext();
	return (ext.VisibleStartAngle != def.VisibleStartAngle)
		|| (ext.VisibleEndAngle != def.VisibleEndAngle)
		|| (ext.VisibleStartPitch != def.VisibleStartPitch)
		|| (ext.VisibleEndPitch != def.VisibleEndPitch);
}

// [Kaori-Chani] Whether a word of the user variables props carry is off the class's.
static bool snap_UserVarsOff(const AActor * pActor, const AActor * pDef)
{
	unsigned int first = 0, words = 0;
	return UserVarWords(pActor->GetClass(), first, words)
		&& (memcmp((const BYTE *)pActor + first, (const BYTE *)pDef + first, 4 * words) != 0);
}

// [MGOOOOOO] The net id of the actor whose own view leaves this one out (MASTERNOSEE), as no client is told an actor's master, else 0.
static WORD snap_HiddenFrom(const AActor * pActor)
{
	if ((pActor->flags8 & MF8_MASTERNOSEE) == 0)
		return 0;
	const AActor * const pMaster = const_cast<AActor *>(pActor)->master;
	return (pMaster != NULL) ? (WORD)pMaster->NetID : (WORD)0;
}

// [Doruk-Aksoy] features/subtic: whether an actor has speeds or minimums of its own, or a pawn's held weapon does.
static bool snap_TimingOff(const AActor * pActor)
{
	if (zx::subtic::ActorSendsTiming(pActor))
		return true;
	if (pActor->player == NULL)
		return false;
	// [Doruk-Aksoy] TObjPtr reads only through a non-const pointer, which clears a destroyed one.
	for (AInventory * pItem = const_cast<AActor *>(pActor)->Inventory; pItem != NULL; pItem = pItem->Inventory)
		if (pItem->IsKindOf(RUNTIME_CLASS(AWeapon)) && zx::subtic::ActorSendsTiming(pItem))
			return true;
	return false;
}

// [Doruk-Aksoy] features/subtic: an actor's timing values packed as they travel, its own then a pawn's held weapons' as many as the room past `words` user-variable words allows; gives the flags and each block's hash.
static TArray<BYTE> g_timingPacked;
static BYTE snap_TimingOf(const AActor * pActor, unsigned int words, DWORD hash[3])
{
	hash[0] = hash[1] = hash[2] = 0;
	g_timingPacked.Clear();
	if (snap_TimingOff(pActor) == false)
		return 0;
	SnapTiming t;
	memset(&t, 0, sizeof(t));
	if (zx::subtic::ActorSendsTiming(pActor))
	{
		t.speeds = ComputePhaseValuesOf(zx::subtic::ActorOwnSpeeds(pActor), zx::subtic::kOne,
			zx::subtic::ActorFrameSet(pActor, false));
		t.minTics = ComputePhaseValuesOf(zx::subtic::ActorOwnMinTics(pActor), zx::subtic::kNoOwnMinTics,
			zx::subtic::ActorFrameSet(pActor, true));
	}
	unsigned int room = TimingWeaponRoom(words, PhaseValuesBytes(t.speeds.set, t.speeds.frame)
		+ PhaseValuesBytes(t.minTics.set, t.minTics.frame));
	// [Doruk-Aksoy] The held weapons with values of their own, the ready and pending ones told first so the one in hand is always right.
	static TArray<AInventory *> held;
	static TArray<int> order;
	held.Clear();
	int ready = -1, pending = -1;
	player_t * const pPlayer = pActor->player;
	for (AInventory * pItem = (pPlayer != NULL) ? (AInventory *)const_cast<AActor *>(pActor)->Inventory : NULL;
		pItem != NULL; pItem = pItem->Inventory)
	{
		if ((pItem->IsKindOf(RUNTIME_CLASS(AWeapon)) == false) || (zx::subtic::ActorSendsTiming(pItem) == false))
			continue;
		if (pItem == pPlayer->ReadyWeapon)
			ready = (int)held.Size();
		if (pItem == pPlayer->PendingWeapon)
			pending = (int)held.Size();
		held.Push(pItem);
	}
	order.Resize(held.Size());
	if (held.Size() != 0)
		ComputeHeldWeaponOrder((int)held.Size(), ready, pending, &order[0]);
	for (unsigned int k = 0; k < held.Size(); ++k)
	{
		AInventory * const pItem = held[order[k]];
		const SnapWeaponTiming w = ComputeWeaponTimingOf(
			(WORD)pItem->GetClass()->getActorNetworkIndex(), zx::subtic::ActorOwnSpeeds(pItem),
			zx::subtic::ActorOwnMinTics(pItem), zx::subtic::ActorFrameSet(pItem, false),
			zx::subtic::ActorFrameSet(pItem, true));
		if (w.which != 0)
			ComputeAddHeldWeapon(t, w, room);
	}
	const BYTE flags4 = ComputeTimingFlags(t);
	g_timingPacked.Resize(2 * SNAP_PROPS_PHASEVALUES_MAX + 1 + SNAP_PROPS_WEAPONS_MAX * SNAP_PROPS_WEAPON_MAX);
	const unsigned int n = WriteTiming(&g_timingPacked[0], flags4, t);
	g_timingPacked.Resize(n);
	unsigned int at = 0, ends[3];
	SnapTiming back;
	if (ReadTiming(&g_timingPacked[0], n, flags4, at, back, ends))
		TimingHashes(&g_timingPacked[0], ends, flags4, hash);
	return flags4;
}

bool zx::netsnapshot::PropTimingBytes(WORD netID, unsigned int words, SnapTimingBytes & out,
	BYTE & flags4)
{
	out.p = NULL;
	out.count = 0;
	flags4 = 0;
	const AActor * const pActor = ((netID != 0) && (netID < SNAP_MAXID))
		? g_ActorNetIDList.findPointerByID(netID) : NULL;
	if (pActor == NULL)
		return false;
	DWORD hash[3];
	flags4 = snap_TimingOf(pActor, words, hash);
	out.count = g_timingPacked.Size();
	out.p = (out.count != 0) ? &g_timingPacked[0] : NULL;
	return true;
}

// [Kaori-Chani] Whether anything is off the class defaults at all, answered from the fields
// rather than by building the record, which is what the common entity costs.
static bool snap_PropsOffDefaults(const AActor * pActor)
{
	const AActor * pDef = pActor->GetDefault();
	const unsigned int id = pActor->NetID;
	return (pActor->scaleX != pDef->scaleX) || (pActor->scaleY != pDef->scaleY)
		|| (pActor->roll != pDef->roll) || (pActor->fua_material != snap_ClassMaterial(pDef))
		|| (pActor->fua_materialSlot != 0)
		|| (memcmp(pActor->args, pDef->args, sizeof(pActor->args)) != 0)
		|| (pActor->Ext().fillcolor != pDef->Ext().fillcolor) || (pActor->gravity != pDef->gravity)
		|| ((id < SNAP_MAXID) && ((g_propAlpha[id] != 0) || (g_propSprite[id].held != 0)
			|| (g_propMembersHeld[id] != 0) || (g_propMarine[id] != 0)))
		|| (pActor->Ext().SpriteOffsetX != pDef->Ext().SpriteOffsetX)
		|| (pActor->Ext().SpriteOffsetY != pDef->Ext().SpriteOffsetY)
		|| (pActor->Ext().ViewYaw != pDef->Ext().ViewYaw)
		|| (pActor->Ext().ViewPitch != pDef->Ext().ViewPitch)
		|| (pActor->Ext().ViewRoll != pDef->Ext().ViewRoll)
		|| (pActor->Ext().SpriteAngle != pDef->Ext().SpriteAngle)
		|| (pActor->Ext().SpriteRotation != pDef->Ext().SpriteRotation)
		|| (snap_HasAllies(pActor)
			&& ((pActor->Ext().DesignatedTeam != pDef->Ext().DesignatedTeam)
				|| (pActor->FriendPlayer != pDef->FriendPlayer)))
		|| snap_SpeciesOff(pActor, pDef) || (snap_ShooterOff(pActor) != 0)
		|| (pActor->Ext().UserLights.Size() != 0) || (pActor->ThruBits != pDef->ThruBits)
		|| TagOffClass(pActor) || snap_VisibleOff(pActor, pDef)
		|| snap_UserVarsOff(pActor, pDef) || (snap_HiddenFrom(pActor) != 0) || snap_TimingOff(pActor);
}

// [Kaori-Chani] One attached light as it travels, false for a name or a field it can't carry.
static bool snap_PropsLightOf(const zx::attachlight::UserLight & light, SnapPropsLight & out)
{
	const char * const pszId = FName(ENamedName(light.id)).GetChars();
	const char * const pszDef = (light.def != 0) ? FName(ENamedName(light.def)).GetChars() : "";
	const size_t idLen = strlen(pszId), defLen = strlen(pszDef);
	if ((idLen > SNAP_PROPS_LIGHTNAME_MAX) || (defLen > SNAP_PROPS_LIGHTNAME_MAX)
		|| (light.type < 0) || (light.type > 0xFF) || (light.flags < 0) || (light.flags > 0xFFFF))
		return false;
	out.idLen = (BYTE)idLen;
	memcpy(out.id, pszId, idLen);
	out.defLen = (BYTE)defLen;
	memcpy(out.def, pszDef, defLen);
	if (defLen == 0)
	{
		out.type = (BYTE)light.type;
		out.color = light.color;
		out.radius1 = light.radius1;
		out.radius2 = light.radius2;
		out.flags = (WORD)light.flags;
	}
	return true;
}

// [Kaori-Chani] Each actor's user-variable words as last packed, and the most a captured actor held
// off its class's since the report, before the cap.
static TArray<BYTE> g_uvPacked;
static unsigned int g_uvLargestSeen = 0;

// [Kaori-Chani] Packs an actor's user-variable words off its class's, each a two-byte index and
// four bytes, past SNAP_PROPS_USERWORDS_MAX left out; gives the count and how many were off.
static unsigned int snap_UserWordsOf(const AActor * pActor, TArray<BYTE> & out, unsigned int & off)
{
	out.Clear();
	off = 0;
	unsigned int first = 0, words = 0;
	if (UserVarWords(pActor->GetClass(), first, words) == false)
		return 0;
	const BYTE * const pNow = (const BYTE *)pActor + first;
	const BYTE * const pWas = (const BYTE *)pActor->GetDefault() + first;
	unsigned int count = 0;
	for (unsigned int w = 0; w < words; ++w)
	{
		if (memcmp(pNow + 4 * w, pWas + 4 * w, 4) == 0)
			continue;
		++off;
		if (count == SNAP_PROPS_USERWORDS_MAX)
			continue;
		DWORD v = 0;
		memcpy(&v, pNow + 4 * w, 4);
		const unsigned int at = out.Reserve(6);
		Put16(&out[at], (WORD)w);
		Put32(&out[at + 2], v);
		++count;
	}
	return count;
}

bool zx::netsnapshot::PropUserWords(WORD netID, SnapUserWords & out)
{
	out.p = NULL;
	out.count = 0;
	const AActor * const pActor = ((netID != 0) && (netID < SNAP_MAXID))
		? g_ActorNetIDList.findPointerByID(netID) : NULL;
	if (pActor == NULL)
		return false;
	unsigned int off = 0;
	out.count = snap_UserWordsOf(pActor, g_uvPacked, off);
	out.p = (out.count != 0) ? &g_uvPacked[0] : NULL;
	// [Kaori-Chani] fua_snap_debug_jumplog's line for a set's words as a pump reads them, on the
	// game tic its snapshot is stamped with, one past the last tic whose actions they hold.
	if (fua_snap_debug_jumplog)
	{
		FString text;
		for (unsigned int t = 0; (t < out.count) && (t < 16); ++t)
			text.AppendFormat(" %u=%d", (unsigned int)Read16(&g_uvPacked[6 * t]),
				(int)Read32(&g_uvPacked[6 * t + 2]));
		Printf("[jumpdraw] server id %u gametic %d user set read, words%s\n",
			(unsigned int)netID, gametic, (out.count != 0) ? text.GetChars() : " none");
	}
	return true;
}

void zx::netsnapshot::UserWordCaptureStats(unsigned int & largest, bool reset)
{
	largest = g_uvLargestSeen;
	if (reset)
		g_uvLargestSeen = 0;
}

// What this actor carries away from its class: scale, roll, a material and args.
// [Kaori-Chani] Then its stencil colour, its gravity, an exact alpha it was told, a copied sprite,
// its sprite offset, view angles and sprite angles, and a non-player's team and friend player.
static SnapProps snap_PropsOf(const AActor * pActor)
{
	SnapProps p;
	memset(&p, 0, sizeof(p));
	const AActor * pDef = pActor->GetDefault();
	if ((pActor->scaleX != pDef->scaleX) || (pActor->scaleY != pDef->scaleY))
	{
		p.flags |= SNAP_PROPS_SCALE;
		p.scaleX = QuantScale(pActor->scaleX);
		p.scaleY = QuantScale(pActor->scaleY);
	}
	if (pActor->roll != pDef->roll)
	{
		p.flags |= SNAP_PROPS_ROLL;
		p.roll = (WORD)(pActor->roll >> 16);
	}
	if (pActor->fua_material != snap_ClassMaterial(pDef))
	{
		// By name, not by index: a name needs no agreement about the order the
		// two ends read their GLDEFS in, and it travels once per change.
		p.flags |= SNAP_PROPS_MATERIAL;
		const char * pszName = zx::actormaterials::MaterialName(pActor->fua_material - 1);
		if (pszName != NULL)
		{
			unsigned int n = 0;
			while ((pszName[n] != '\0') && (n < SNAP_PROPS_MATNAME_MAX))
			{
				p.material[n] = pszName[n];
				++n;
			}
			if (pszName[n] != '\0')
				++g_propTruncated;
			p.matLen = (BYTE)n;
		}
	}
	// Its own uniform values, which only a script gives it: the set mask and the
	// rows, so an actor with none costs nothing.
	{
		unsigned set = 0;
		float values[SNAP_PROPS_UNIFORM_SLOTS][4];
		if (zx::actormaterials::ActorUniforms(pActor, set, values))
		{
			p.flags |= SNAP_PROPS_UNIFORMS;
			p.uniSet = (BYTE)(set & 0xFF);
			memcpy(p.uni, values, sizeof(p.uni));
		}
	}
	// [Kaori-Chani] Each arg off its class default, as legacy's joiner sends a nonzero one.
	for (unsigned int a = 0; a < SNAP_PROPS_ARG_COUNT; ++a)
	{
		if (pActor->args[a] != pDef->args[a])
		{
			p.flags |= SNAP_PROPS_ARGS;
			p.argSet |= (BYTE)(1u << a);
			p.args[a] = pActor->args[a];
		}
	}
	// [Kaori-Chani] The stencil colour and gravity off their class's, as legacy's joiner sends.
	if (pActor->Ext().fillcolor != pDef->Ext().fillcolor)
	{
		p.flags |= SNAP_PROPS_STENCIL;
		p.stencil = pActor->Ext().fillcolor & 0xFFFFFF;
	}
	if (pActor->gravity != pDef->gravity)
	{
		p.flags |= SNAP_PROPS_GRAVITY;
		p.gravity = QuantGravity(pActor->gravity);
	}
	// [Kaori-Chani] And the exact alpha a one-shot sender was suppressed for, as it was then.
	const unsigned int id = pActor->NetID;
	if ((id < SNAP_MAXID) && (g_propAlpha[id] != 0))
	{
		p.flags2 |= SNAP_PROPS2_ALPHA;
		p.alpha = g_propAlpha[id];
	}
	// [Kaori-Chani] A sprite a one-shot sender copied, with the state it is drawn in.
	if ((id < SNAP_MAXID) && (g_propSprite[id].held != 0))
	{
		p.flags2 |= SNAP_PROPS2_SPRITE;
		p.sprite = g_propSprite[id].sprite;
		p.frame = g_propSprite[id].frame;
		p.spriteState = g_propSprite[id].state;
	}
	// [Kaori-Chani] The members a block or script set, as legacy's commands last sent them.
	const SnapPropMembers * const pHeld = ((id < SNAP_MAXID) && (g_propMembersHeld[id] != 0))
		? g_propMemberValues.CheckKey((WORD)id) : NULL;
	if (pHeld != NULL)
	{
		p.flags4 |= SNAP_PROPS4_MEMBERS;
		p.memberSet = g_propMembersHeld[id];
		memcpy(p.members, pHeld->v, sizeof(p.members));
	}
	// [Kaori-Chani] A scripted marine's sprite override, as SetSprite last made it.
	if ((id < SNAP_MAXID) && (g_propMarine[id] != 0))
	{
		p.flags4 |= SNAP_PROPS4_MARINE;
		p.marineSprite = g_propMarine[id];
	}
	p.hiddenFrom = snap_HiddenFrom(pActor);
	if (p.hiddenFrom != 0)
		p.flags4 |= SNAP_PROPS4_HIDDENFROM;
	// [Kaori-Chani] The look an action sets once, each off its class as legacy's joiner sends it.
	const ZxActorExt & ext = pActor->Ext();
	const ZxActorExt & def = pDef->Ext();
	if ((ext.SpriteOffsetX != def.SpriteOffsetX) || (ext.SpriteOffsetY != def.SpriteOffsetY))
	{
		p.flags2 |= SNAP_PROPS2_OFFSET;
		p.offsetX = ext.SpriteOffsetX;
		p.offsetY = ext.SpriteOffsetY;
	}
	if ((ext.ViewYaw != def.ViewYaw) || (ext.ViewPitch != def.ViewPitch)
		|| (ext.ViewRoll != def.ViewRoll))
	{
		p.flags2 |= SNAP_PROPS2_VIEW;
		p.viewYaw = QuantViewAngle(ext.ViewYaw);
		p.viewPitch = QuantViewAngle(ext.ViewPitch);
		p.viewRoll = QuantViewAngle(ext.ViewRoll);
	}
	if ((ext.SpriteAngle != def.SpriteAngle) || (ext.SpriteRotation != def.SpriteRotation))
	{
		p.flags2 |= SNAP_PROPS2_SPRITEANGLES;
		p.spriteAngle = QuantDegrees(ext.SpriteAngle);
		p.spriteRotation = QuantDegrees(ext.SpriteRotation);
	}
	// [Kaori-Chani] A non-player's team and friend player off its class's, as a player's own are
	// its team and its number, which the client has.
	if (snap_HasAllies(pActor))
	{
		if (ext.DesignatedTeam != def.DesignatedTeam)
		{
			p.flags2 |= SNAP_PROPS2_TEAM;
			p.team = (BYTE)ext.DesignatedTeam;
		}
		if (pActor->FriendPlayer != pDef->FriendPlayer)
		{
			p.flags2 |= SNAP_PROPS2_FRIEND;
			p.friendPlayer = pActor->FriendPlayer;
		}
	}
	// [Kaori-Chani] A species off the class's by name, one too long to carry counted and left out.
	if (snap_SpeciesOff(pActor, pDef))
	{
		const char * const pszSpecies = pActor->Species.GetChars();
		const size_t len = strlen(pszSpecies);
		if (len <= SNAP_PROPS_SPECIES_MAX)
		{
			p.flags3 |= SNAP_PROPS3_SPECIES;
			p.speciesLen = (BYTE)len;
			memcpy(p.species, pszSpecies, len);
		}
		else
			++g_propTruncated;
	}
	const WORD shooter = snap_ShooterOff(pActor);
	if (shooter != 0)
	{
		p.flags3 |= SNAP_PROPS3_SHOOTER;
		p.shooter = shooter;
		p.shooterGen = g_ActorNetIDList.generation(shooter);
	}
	// [Kaori-Chani] Its attached lights in their order, one past the cap or one it can't carry
	// counted and left out.
	for (unsigned int l = 0; l < ext.UserLights.Size(); ++l)
	{
		if ((p.lightCount < SNAP_PROPS_LIGHTS_MAX)
			&& snap_PropsLightOf(ext.UserLights[l], p.lights[p.lightCount]))
			++p.lightCount;
		else
			++g_propTruncated;
	}
	if (p.lightCount != 0)
		p.flags3 |= SNAP_PROPS3_LIGHTS;
	if (pActor->ThruBits != pDef->ThruBits)
	{
		p.flags3 |= SNAP_PROPS3_THRUBITS;
		p.thruBits = pActor->ThruBits;
	}
	// [Kaori-Chani] A name tag off the class's as its own text, unresolved, none as no text, and
	// one too long to carry counted and left out.
	if (TagOffClass(pActor))
	{
		const char * const pszTag = (ext.Tag != NULL) ? ext.Tag->GetChars() : "";
		const size_t len = strlen(pszTag);
		if (len <= SNAP_PROPS_TAG_MAX)
		{
			p.flags3 |= SNAP_PROPS3_TAG;
			p.tagLen = (BYTE)len;
			memcpy(p.tag, pszTag, len);
		}
		else
			++g_propTruncated;
	}
	if (snap_VisibleOff(pActor, pDef))
	{
		p.flags3 |= SNAP_PROPS3_VISIBLE;
		p.visible[0] = QuantDegrees(ext.VisibleStartAngle);
		p.visible[1] = QuantDegrees(ext.VisibleEndAngle);
		p.visible[2] = QuantDegrees(ext.VisibleStartPitch);
		p.visible[3] = QuantDegrees(ext.VisibleEndPitch);
	}
	// [Kaori-Chani] The user variables a mirror reads, each word off the class's, kept as count
	// and hash, as the sender reads the words again; a set past the cap is counted.
	unsigned int uvOff = 0;
	const unsigned int uvCount = snap_UserWordsOf(pActor, g_uvPacked, uvOff);
	if (uvOff > g_uvLargestSeen)
		g_uvLargestSeen = uvOff;
	if (uvOff > uvCount)
		++g_propTruncated;
	if (uvCount != 0)
	{
		p.flags4 |= SNAP_PROPS4_USERWORDS;
		p.uvCount = (WORD)uvCount;
		p.uvHash = UserWordsHash(&g_uvPacked[0], uvCount);
	}
	// [Doruk-Aksoy] features/subtic: its own speeds and minimums and a pawn's held weapons', kept as their bytes and hashes, as the sender packs them again.
	p.flags4 |= snap_TimingOf(pActor, uvCount, p.timingHash);
	p.timingBytes = (WORD)g_timingPacked.Size();
	return p;
}

// The mark of the record a set would send, over the bytes that travel.
static DWORD snap_PropMarkOf(const SnapProps & props)
{
	// [Kaori-Chani] Less its args, which move the mark only through SetThingArguments' mark.
	SnapProps rest = props;
	rest.flags &= (BYTE)~SNAP_PROPS_ARGS;
	BYTE body[SNAP_MAX_EVENT_BYTES + 17];
	const unsigned int n = WritePropsBody(body, rest);
	// [Kaori-Chani] And the words' hash, as a body written here carries none of the words.
	Put32(body + n, rest.uvHash);
	// [Doruk-Aksoy] And the timing blocks' hashes, with their flags the body leaves off.
	for (unsigned int b = 0; b < 3; ++b)
		Put32(body + n + 4 + 4 * b, rest.timingHash[b]);
	body[n + 16] = (BYTE)(rest.flags4 & SNAP_PROPS4_TIMING);
	return (DWORD)ComputePropMark(body, n + 17);
}

// The one path that needs a free slot, which runs for an entity entering the table rather
// than for every entity every tic.
static bool snap_PropTakeSlot(WORD id, const SnapProps & live)
{
	unsigned int free = SNAPPROP_MAXSLOTS;
	for (unsigned int i = 0; i < SNAPPROP_MAXSLOTS; ++i)
	{
		if (g_propSlots[i].netID == 0)
		{
			free = i;
			break;
		}
	}
	g_propSteps += (QWORD)((free == SNAPPROP_MAXSLOTS) ? SNAPPROP_MAXSLOTS : free + 1);
	if (free == SNAPPROP_MAXSLOTS)
	{
		++g_propOverflow;
		return false;
	}
	g_propSlots[free].netID = id;
	g_propSlots[free].gen = snap_PropGen();
	g_propSlots[free].seen = g_propPass;
	g_propSlots[free].props = live;
	g_propByID[id] = (WORD)(free + 1);
	++g_propChanges;
	return true;
}

// [MGOOOOOO] A player's picture where its state only keeps what it finds, as MM8BDM's shared pain states do, told once and held past the state, since the next one shows it again.
static void snap_PropKeptNote(const AActor * pActor, const LookKeeps & keeps, SnapPropSprite & s)
{
	if ((keeps.sprite == false) && (keeps.frame == false))
		return;
	s.held = 1;
	s.state = SNAP_STATE_KEPT;
	if (keeps.sprite)
		s.sprite = (WORD)pActor->sprite;
	if (keeps.frame)
		s.frame = (BYTE)pActor->frame;
}

// [MGOOOOOO] Another actor's, its sprite only where the state names none or shows it over its own (bWorn); told on past states with their own picture, which it isn't worn in.
static void snap_PropKeptOther(const AActor * pActor, SnapPropSprite & s)
{
	const FState * const pState = pActor->state;
	const LookKeeps bare = StateKeeps(pState);
	const bool bWorn = (bare.sprite == false) && SkinKept(pActor, pState) && (pActor->sprite != pState->sprite);
	// [MGOOOOOO] One new to it has its whole picture noted, as no part of the look before is worn on.
	if ((s.held == 0) || ((s.state != SNAP_STATE_KEPT) && (s.state != SNAP_STATE_KEPT_BARE)))
	{
		s.sprite = (WORD)pActor->sprite;
		s.frame = (BYTE)pActor->frame;
	}
	snap_PropKeptNote(pActor, { bare.sprite || bWorn, bare.frame }, s);
	if (bWorn == false)
		s.state = SNAP_STATE_KEPT_BARE;
}

// [MGOOOOOO] Each client is owed an actor's state with a change of the picture told for it, as it wears one by the state it was told (ComputeHoldOwesState).
static void snap_PropLookMoved(const AActor * pActor, WORD id, const SnapPropSprite & was, const SnapPropSprite & s)
{
	if ((pActor->player == NULL) && ((was.held != s.held) || ((s.held != 0)
		&& ((was.state != s.state) || (was.sprite != s.sprite) || (was.frame != s.frame)))))
		++g_ageTrack[id].holdEdge;
}

// [MGOOOOOO] Whether an actor shows its state's own picture, as each mirror there does: not in a state that keeps its frame, whose stored one only happens to be the same.
static bool snap_ShowsOwn(const AActor * pActor, const FState * pState)
{
	return (pActor->sprite == pState->sprite) && (pActor->frame == pState->GetFrame()) && (StateKeeps(pState).frame == false);
}

// [MGOOOOOO] Whether an actor of no told look rests in a picture that a client that joins finds in no state of its: one an earlier state left it, or one copied onto it before the level was last loaded.
static bool snap_PropRests(const AActor * pActor, WORD id)
{
	const FState * const pState = pActor->state, * const pSpawn = pActor->GetDefault()->SpawnState;
	BYTE & rested = g_propKeptRest[id];
	if ((pState == NULL) || (pSpawn == NULL) || (g_propMarine[id] != 0) || snap_ShowsOwn(pActor, pState))
	{
		rested = 0;
		return false;
	}
	rested = ComputeKeptRest(rested, { (WORD)pActor->sprite, (BYTE)pActor->frame }, ComputeShownLook(
		{ (WORD)pState->sprite, (BYTE)pState->GetFrame() }, StateKeeps(pState), { (WORD)pSpawn->sprite, (BYTE)pSpawn->GetFrame() }));
	return rested >= SNAP_KEPT_REST;
}

// [MGOOOOOO] A look told as its actor rested in it, or of a frame alone, goes as a state shows its own picture, from which every mirror walks on by itself.
static bool snap_PropRestOver(const AActor * pActor, WORD id)
{
	const FState * const pState = pActor->state;
	return (g_propKeptRest[id] == SNAP_REST_TOLD) && ((pState == NULL) || snap_ShowsOwn(pActor, pState));
}

// [Kaori-Chani] A marked copy is taken while it differs from its state's sprite and frame, and goes
// once the entity leaves that state.
static void snap_PropSpriteNote(const AActor * pActor, WORD id)
{
	SnapPropSprite & s = g_propSprite[id];
	const SnapPropSprite was = s;
	// [MGOOOOOO] No player is ever marked, and a body keeps the kept look its player left it with, under the new id it gets at their respawn too.
	const bool bLeftBody = ((pActor->flags & MF_CORPSE) != 0) && pActor->IsKindOf(RUNTIME_CLASS(APlayerPawn));
	// [MGOOOOOO] So does one marked in a state that shows on what it finds, as an afterimage that took its maker's picture; one in another frame goes out exactly until the next state.
	bool bMarked = (g_propSpriteMarked[id] != 0);
	const bool bWasKept = (s.held != 0) && ((s.state == SNAP_STATE_KEPT) || (s.state == SNAP_STATE_KEPT_BARE));
	if (bMarked)
		g_propKeptRest[id] = 0;
	else if ((s.held == 0) && (pActor->player == NULL) && (bLeftBody == false))
	{
		if (snap_PropRests(pActor, id) == false)
			return;
		// [MGOOOOOO] Taken as a copy would be.
		bMarked = true;
		g_propKeptRest[id] = SNAP_REST_TOLD;
	}
	FState * pState = pActor->state;
	const bool differs = (pState != NULL) && (snap_ShowsOwn(pActor, pState) == false);
	LookKeeps keeps = StateKeeps(pState);
	keeps.sprite = keeps.sprite || SkinKept(pActor, pState);
	const bool bTakenOver = bMarked && differs && ComputeLookKept({ (WORD)pState->sprite, (BYTE)pState->GetFrame() }, keeps,
		{ (WORD)pActor->sprite, (BYTE)pActor->frame });
	if ((pActor->player != NULL) || bLeftBody || bTakenOver || (bWasKept && (bMarked == false)))
	{
		g_propSpriteMarked[id] = 0;
		if ((pActor->player != NULL) || bLeftBody)
			snap_PropKeptNote(pActor, keeps, s);
		else
			snap_PropKeptOther(pActor, s);
		if (bTakenOver && (keeps.sprite == false))
			g_propKeptRest[id] = SNAP_REST_TOLD;
		if (snap_PropRestOver(pActor, id))
		{
			s.held = 0;
			g_propKeptRest[id] = 0;
		}
		snap_PropLookMoved(pActor, id, was, s);
		return;
	}
	const WORD q = (pState != NULL) ? QStateForState(pActor->GetClass(), pState)
		: (WORD)SNAP_STATE_UNKNOWN;
	if (bMarked)
	{
		g_propSpriteMarked[id] = 0;
		s.held = (differs && (q != SNAP_STATE_UNKNOWN)) ? 1 : 0;
		s.sprite = (WORD)pActor->sprite;
		s.frame = (BYTE)pActor->frame;
		s.state = q;
	}
	else if ((s.held != 0) && ((differs == false) || (q != s.state)))
		s.held = 0;
	// [MGOOOOOO] One that changes in its state goes on as it is now, as a held marine's own sprite over its pose's.
	else if (s.held != 0)
	{
		s.sprite = (WORD)pActor->sprite;
		s.frame = (BYTE)pActor->frame;
	}
	// [MGOOOOOO] But a state that keeps its sprite or frame shows on what it found, which no client can tell from the state.
	if ((s.held == 0) && differs && (keeps.sprite || keeps.frame))
	{
		snap_PropKeptOther(pActor, s);
		if (keeps.sprite == false)
			g_propKeptRest[id] = SNAP_REST_TOLD;
	}
	if (s.held == 0)
		g_propKeptRest[id] = 0;
	snap_PropLookMoved(pActor, id, was, s);
}

// [Kaori-Chani] A member's value as legacy's command sends it, a fixed_t as its raw, the bounce
// factors the actor's own (#669).
static int snap_MemberValue(const AActor * pActor, unsigned int bit)
{
	switch (bit)
	{
	case SNAP_PROPSM_SPEED:			return (int)(long long)pActor->Speed;
	case SNAP_PROPSM_FRICTION:		return (int)(long long)pActor->Friction;
	case SNAP_PROPSM_STEPHEIGHT:	return (int)(long long)pActor->MaxStepHeight;
	case SNAP_PROPSM_DROPHEIGHT:	return (int)(long long)pActor->MaxDropOffHeight;
	case SNAP_PROPSM_SPECIAL:		return pActor->special;
	case SNAP_PROPSM_REACTION:		return (int)pActor->reactiontime;
	case SNAP_PROPSM_BOUNCE:		return (int)pActor->Ext().bouncefactor.Raw();
	case SNAP_PROPSM_WALLBOUNCE:	return (int)pActor->Ext().wallbouncefactor.Raw();
	default:						return 0;
	}
}

// [Kaori-Chani] Marked members taken as they are now and held until another mark or the id's leave,
// as a legacy client held what its command last said.
static void snap_PropMembersNote(const AActor * pActor, WORD id)
{
	const BYTE marked = g_propMembersMarked[id];
	if (marked == 0)
		return;
	g_propMembersMarked[id] = 0;
	if (g_propMembersHeld[id] == 0)
	{
		SnapPropMembers none;
		memset(&none, 0, sizeof(none));
		g_propMemberValues[id] = none;
	}
	SnapPropMembers & held = g_propMemberValues[id];
	for (unsigned int k = 0; k < SNAP_PROPS_MEMBER_COUNT; ++k)
		if ((marked & (1u << k)) != 0)
			held.v[k] = snap_MemberValue(pActor, 1u << k);
	g_propMembersHeld[id] |= marked;
}

// [Kaori-Chani] A send from the table noted on the entity's class, with the size of the body that
// goes to each client holding the entity.
static void snap_PropNoteSend(const AActor * pActor, const SnapProps & live, bool taken,
	DWORD moved)
{
	// [Kaori-Chani] Only under sv_cheats, which a server's own dev-mode gate never reads, since
	// it writes each body a second time to count it.
	if (sv_cheats == false)
		return;
	const unsigned int at = pActor->GetClass()->getActorNetworkIndex();
	while (g_propSendsByClass.Size() <= at)
	{
		SnapPropClassSends empty;
		memset(&empty, 0, sizeof(empty));
		empty.classId = (unsigned short)g_propSendsByClass.Size();
		g_propSendsByClass.Push(empty);
	}
	// [Kaori-Chani] And the words the sender adds, which a body written here leaves out.
	const unsigned int words = (live.flags4 & SNAP_PROPS4_USERWORDS) ? 6u * live.uvCount : 0u;
	// [Doruk-Aksoy] With the timing bytes the snap_PropsOf just before packed for this actor.
	static TArray<BYTE> body;
	body.Resize(SNAP_MAX_EVENT_BYTES + g_timingPacked.Size());
	const SnapTimingBytes timing = { (g_timingPacked.Size() != 0) ? &g_timingPacked[0] : NULL,
		g_timingPacked.Size() };
	ComputePropSendNote(g_propSendsByClass[at], taken, moved, WritePropsBody(&body[0], live, NULL, &timing) + words);
}

// One captured entity, from the sweep. A slot is kept while the entity lives, since a set
// going back to the class defaults has to travel as well.
static void snap_PropCapture(const AActor * pActor)
{
	const WORD id = (WORD)pActor->NetID;
	++g_propWalks;
	// [Kaori-Chani] Read once and spent, whichever way this visit goes.
	const bool argsMarked = (id != 0) && (g_propArgsMarked[id] != 0);
	if (argsMarked)
		g_propArgsMarked[id] = 0;
	// [Kaori-Chani] A marked alpha is taken as it is now; a told one goes once its 63rd moves.
	if ((id != 0) && (g_propAlphaMarked[id] != 0))
	{
		g_propAlphaMarked[id] = 0;
		g_propAlpha[id] = ExactAlphaOf(pActor->alpha);
	}
	else if ((id != 0) && (g_propAlpha[id] != 0)
		&& (QuantAlpha(pActor->alpha) != QuantAlpha((fixed_t)(long long)g_propAlpha[id])))
		g_propAlpha[id] = 0;
	if (id != 0)
	{
		snap_PropSpriteNote(pActor, id);
		snap_PropMembersNote(pActor, id);
	}
	// [Kaori-Chani] The index answers in one step, so an entity already in the table costs the
	// same whatever the table holds.
	const WORD at = (id != 0) ? g_propByID[id] : (WORD)0;
	if (at != 0)
	{
		SnapPropSlot & slot = g_propSlots[at - 1];
		++g_propSteps;
		slot.seen = g_propPass;
		const SnapProps live = snap_PropsOf(pActor);
		const DWORD moved = PropsMoved(slot.props, live);
		const bool moves = ComputePropSlotMoves((moved & (DWORD)~SNAP_PROPS_ARGS) != 0,
			(moved & SNAP_PROPS_ARGS) != 0, argsMarked);
		// [Kaori-Chani] Kept live either way, so a client sent the slot later gets the args now.
		slot.props = live;
		if (moves)
		{
			slot.gen = snap_PropGen();
			++g_propChanges;
			snap_PropNoteSend(pActor, live, false, moved);
		}
		return;
	}
	// An entity with no id of its own can be told to nobody, so there is nothing to keep.
	if (id == 0)
		return;
	// The class is all a mirror needs -- unless a set was told for this id, when a return
	// to the class defaults has to travel as well, so the mark is read first.
	const DWORD mark = g_propMark[id];
	const bool off = snap_PropsOffDefaults(pActor);
	if ((mark == SNAPPROP_MARK_NONE) && (off == false))
		return;
	const SnapProps live = snap_PropsOf(pActor);
	const DWORD body = snap_PropMarkOf(live);
	const SnapPropAction act = ComputePropTellOrSlot(mark, off, PropsCarry(live), body, argsMarked);
	if (act == SNAPPROPACT_NOTHING)
		return;
	if (act == SNAPPROPACT_TELL)
	{
		// Told once to each client that holds it, by the per-client walk, which waits on no
		// record of its own.
		g_propMark[id] = body;
		g_propMarkedIds.Push(id);
		++g_propMarked;
		return;
	}
	const bool taken = snap_PropTakeSlot(id, live);
	if (taken == false)
	{
		// [MGOOOOOO] With the table full, every client is told its set again as it was the first time.
		g_propMark[id] = body;
		PropsTellAgain(id);
	}
	snap_PropNoteSend(pActor, live, taken, 0);
}

// Slots whose entity the sweep did not visit: it has left, and a re-enter builds its
// mirror from the class again.
static void snap_PropSweepEnd()
{
	g_propLive = 0;
	for (unsigned int i = 0; i < SNAPPROP_MAXSLOTS; ++i)
	{
		if (g_propSlots[i].netID == 0)
			continue;
		if (g_propSlots[i].seen != g_propPass)
		{
			g_propByID[g_propSlots[i].netID] = 0;
			memset(&g_propSlots[i], 0, sizeof(g_propSlots[i]));
			continue;
		}
		++g_propLive;
	}

	// The marked list, pruned where the mark has gone or the table has taken the id over,
	// so the per-client walk covers the live marked entities and no more.
	for (unsigned int i = 0; i < g_propMarkedIds.Size(); )
	{
		const WORD id = g_propMarkedIds[i];
		if ((g_propMark[id] == SNAPPROP_MARK_NONE) || (g_propByID[id] != 0))
		{
			g_propMarkedIds[i] = g_propMarkedIds[g_propMarkedIds.Size() - 1];
			g_propMarkedIds.Pop();
			continue;
		}
		++i;
	}
}

// [Kaori-Chani] What the capture kept for an id's occupant, forgotten when it leaves or another
// takes the id, so the next is captured as new rather than as a change (B.11).
static void snap_ForgetOccupant(WORD id)
{
	g_idleTics[id] = 0;
	g_untoldTurns.Remove(id);
	// [MGOOOOOO] A new occupant's own mark may have come first.
	if (g_ownMade[id].gen != g_ActorNetIDList.generation(id))
		g_ownMade[id].client = 0;
	// The next entity on this id is told its own set, not read as a change.
	g_propMark[id] = SNAPPROP_MARK_NONE;
	g_propAlpha[id] = 0;
	g_propSprite[id].held = 0;
	g_propKeptRest[id] = 0;
	g_propMarine[id] = 0;
	memset(&g_fadeTrack[id], 0, sizeof(g_fadeTrack[id]));
	memset(&g_ageTrack[id], 0, sizeof(g_ageTrack[id]));
	if (g_propMembersHeld[id] != 0)
	{
		g_propMembersHeld[id] = 0;
		g_propMemberValues.Remove(id);
	}
	// [Kaori-Chani] Its slot, which a leave's sweep has freed already and a new occupant retakes.
	if (g_propByID[id] != 0)
	{
		memset(&g_propSlots[g_propByID[id] - 1], 0, sizeof(g_propSlots[0]));
		g_propByID[id] = 0;
	}
	// [Kaori-Chani] Its heading and gravity runs, which the next occupant's velocity starts afresh.
	if (g_runTrack != NULL)
	{
		g_runTrack[id] = SnapRunTrack();
		g_prevStraightBit[id] = 0;
	}
	// [Kaori-Chani] Its death sequence, which a same-class occupant's class check would keep.
	if (g_wasMissile != NULL)
	{
		g_wasMissile[id] = 0;
		g_terminalSeq[id] = 0;
		g_lastClassAtId[id] = 0;
	}
	// [Kaori-Chani] Its branch detector's actor, so one at the old one's address is a first sight.
	if (g_prevAnimActor != NULL)
		g_prevAnimActor[id] = NULL;
	// [Kaori-Chani] Its own-missile entry, which a lookup for the next occupant would find first.
	for (unsigned int i = 0; i < SNAP_OWNMISSILE_RING; ++i)
		if (g_ownMissile[i].id == id)
			g_ownMissile[i].id = 0;
}

bool zx::netsnapshot::PropSlotId(unsigned int slot, WORD & netID, WORD & gen)
{
	if ((slot >= SNAPPROP_MAXSLOTS) || (g_propSlots[slot].netID == 0))
		return false;
	netID = g_propSlots[slot].netID;
	gen = g_propSlots[slot].gen;
	return true;
}

bool zx::netsnapshot::PropSlotRead(unsigned int slot, WORD & netID, SnapProps & props,
	WORD & gen)
{
	// The same guards, so a walk that passed PropSlotId reads the set it has just tested.
	if (PropSlotId(slot, netID, gen) == false)
		return false;
	props = g_propSlots[slot].props;
	return true;
}

unsigned int zx::netsnapshot::PropSlots()
{
	return SNAPPROP_MAXSLOTS;
}

void zx::netsnapshot::PropForget()
{
	memset(g_propSlots, 0, sizeof(g_propSlots));
	memset(g_propByID, 0, sizeof(g_propByID));
	memset(g_propMark, 0, sizeof(g_propMark));
	memset(g_propArgsMarked, 0, sizeof(g_propArgsMarked));
	memset(g_propAlphaMarked, 0, sizeof(g_propAlphaMarked));
	memset(g_propAlpha, 0, sizeof(g_propAlpha));
	memset(g_propSpriteMarked, 0, sizeof(g_propSpriteMarked));
	memset(g_propSprite, 0, sizeof(g_propSprite));
	memset(g_propKeptRest, 0, sizeof(g_propKeptRest));
	memset(g_propMembersMarked, 0, sizeof(g_propMembersMarked));
	memset(g_propMembersHeld, 0, sizeof(g_propMembersHeld));
	memset(g_propMarine, 0, sizeof(g_propMarine));
	memset(g_fadeTrack, 0, sizeof(g_fadeTrack));
	memset(g_ageTrack, 0, sizeof(g_ageTrack));
	memset(g_entryNotes, 0, sizeof(g_entryNotes));
	g_ways.Clear();
	g_wayHeads.Clear();
	g_waysFree.Clear();
	memset(g_flightAt, 0, sizeof(g_flightAt));
	g_propMemberValues.Clear();
	g_propMarkedIds.Clear();
	g_propLive = 0;
}

bool zx::netsnapshot::PropsToTell(WORD netID, SnapProps & out)
{
	// A slot carries its own set, so telling would send it twice; and a mark is what says
	// the capture has seen this one at all.
	if ((netID == 0) || (netID >= SNAP_MAXID) || (g_propByID[netID] != 0)
		|| (g_propMark[netID] == SNAPPROP_MARK_NONE))
		return false;
	const AActor * pActor = g_ActorNetIDList.findPointerByID(netID);
	if (pActor == NULL)
		return false;
	// Read live rather than from the mark: a re-entry and a joiner both need what the
	// entity carries now, and a difference the capture has not seen yet takes a slot next pump.
	// [MGOOOOOO] One back at its class's is told too, as a client may hold the set it had before.
	out = snap_PropsOf(pActor);
	return true;
}

const WORD * zx::netsnapshot::ReusedIds(unsigned int & count)
{
	count = g_reusedIds.Size();
	return (count > 0) ? &g_reusedIds[0] : NULL;
}

const WORD * zx::netsnapshot::PropsMarkedIds(unsigned int & count)
{
	count = g_propMarkedIds.Size();
	return (count > 0) ? &g_propMarkedIds[0] : NULL;
}

void zx::netsnapshot::PropStats(unsigned int & live, unsigned int & changes,
	unsigned int & overflow, unsigned int & truncated, QWORD & walks, QWORD & steps,
	double & sweepMS, bool reset)
{
	live = g_propLive;
	changes = g_propChanges;
	overflow = g_propOverflow;
	truncated = g_propTruncated;
	walks = g_propWalks;
	steps = g_propSteps;
	sweepMS = snap_RawToMS(g_propSweepRaw);
	if (reset)
	{
		g_propChanges = g_propOverflow = g_propTruncated = 0;
		g_propMarked = 0;
		g_propWalks = g_propSteps = g_propSweepRaw = 0;
	}
}

// [Kaori-Chani] The census's thirty-two bits by name, each flags byte's in turn, NULL for a bit no
// field uses.
static const char * const g_propBitNames[SNAPPROPCENSUS_BITS] = { "scale", "roll", "material",
	"uniforms", "args", "stencil", "gravity", NULL, "alpha", "sprite", "offset", "view",
	"sprite angles", "team", "friend player", NULL, "species", "shooter", "lights", "thru bits",
	"tag", "visible rotation", NULL, NULL, "members", NULL, "marine sprite", "user variables",
	"anim speeds", "min anim tics", "held weapons' timing", "hidden from" };
// [Kaori-Chani] A field added to any byte needs its name above.
typedef char snap_assert_prop_census_names[((SNAP_PROPS_GRAVITY == 0x40)
	&& (SNAP_PROPS2_KNOWN == 0x7F) && (SNAP_PROPS3_KNOWN == 0x3F)
	&& (SNAP_PROPS4_KNOWN == 0xFD)) ? 1 : -1];

// [Kaori-Chani] The named bits counted off 0, as "name count" pairs, or "none".
static FString snap_PropBitList(const unsigned int * byBit)
{
	FString out;
	for (unsigned int b = 0; b < SNAPPROPCENSUS_BITS; ++b)
	{
		if ((byBit[b] == 0) || (g_propBitNames[b] == NULL))
			continue;
		out.AppendFormat("%s%s %u", out.IsEmpty() ? "" : ", ", g_propBitNames[b], byBit[b]);
	}
	return out.IsEmpty() ? FString("none") : out;
}

// [Kaori-Chani] A class index's name, or the index itself for one that names nothing.
static FString snap_PropClassName(unsigned short classId)
{
	const PClass * pType = NETWORK_GetClassFromIdentification(classId);
	FString name;
	if (pType != NULL)
		name = pType->TypeName.GetChars();
	else
		name.Format("(class %u)", (unsigned int)classId);
	return name;
}

// The classes holding the table's slots, most first, with what each slot carries.
// On demand rather than kept per window: a pump pays nothing for a command nobody ran.
DEV_MODE_CCMD(fua_snap_propclasses)
{
	if (NETWORK_GetState() != NETSTATE_SERVER)
	{
		Printf("fua_snap_propclasses is only available on a server.\n");
		return;
	}

	SnapPropSlotSeen seen[SNAPPROP_MAXSLOTS];
	unsigned int nSeen = 0, nGone = 0;
	for (unsigned int i = 0; i < SNAPPROP_MAXSLOTS; ++i)
	{
		if (g_propSlots[i].netID == 0)
			continue;
		// An entity gone since the capture leaves its slot until the sweep, so it is
		// counted without a name rather than skipped.
		const AActor * pActor = g_ActorNetIDList.findPointerByID(g_propSlots[i].netID);
		seen[nSeen].classId = (pActor != NULL)
			? (unsigned short)pActor->GetClass()->getActorNetworkIndex() : 0;
		seen[nSeen].flags = (unsigned int)g_propSlots[i].props.flags
			| ((unsigned int)g_propSlots[i].props.flags2 << 8)
			| ((unsigned int)g_propSlots[i].props.flags3 << 16)
			| ((unsigned int)g_propSlots[i].props.flags4 << 24);
		if (pActor == NULL)
			++nGone;
		++nSeen;
	}

	unsigned int live = 0, changes = 0, overflow = 0, truncated = 0;
	QWORD walks = 0, steps = 0;
	double sweepMS = 0.0;
	// Read without the reset, so the report's own window is left alone.
	PropStats(live, changes, overflow, truncated, walks, steps, sweepMS, false);
	Printf("[snap] property slots: %u of %u live | %u refused since the last report"
		" | %u names cut\n", nSeen, (unsigned int)SNAPPROP_MAXSLOTS, overflow, truncated);
	if (nSeen > 0)
	{
		SnapPropClassCount byClass[SNAPPROP_MAXSLOTS];
		unsigned int nClasses = 0;
		ComputePropClassCensus(seen, nSeen, byClass, SNAPPROP_MAXSLOTS, nClasses);
		unsigned int total[SNAPPROPCENSUS_BITS] = { 0 };
		for (unsigned int c = 0; c < nClasses; ++c)
		{
			Printf("  %-26s %4u  %s\n", (byClass[c].classId != 0)
				? snap_PropClassName(byClass[c].classId).GetChars() : "(gone)",
				byClass[c].slots, snap_PropBitList(byClass[c].byBit).GetChars());
			for (unsigned int b = 0; b < SNAPPROPCENSUS_BITS; ++b)
				total[b] += byClass[c].byBit[b];
		}
		Printf("[snap] property slots by property: %s | %u classes, %u entities gone\n",
			snap_PropBitList(total).GetChars(), nClasses, nGone);
	}

	// [Kaori-Chani] The window's sends by class, and then a new window: a re-sent set goes whole to
	// each client holding the entity, where legacy sent the one property that moved.
	const unsigned int kSendClasses = 24;
	SnapPropClassSends bySends[kSendClasses];
	unsigned int nSends = 0, taken = 0, resent = 0;
	unsigned long long bytes = 0;
	for (unsigned int i = 0; i < g_propSendsByClass.Size(); ++i)
	{
		taken += g_propSendsByClass[i].taken;
		resent += g_propSendsByClass[i].resent;
		bytes += g_propSendsByClass[i].bytes;
	}
	ComputePropSendCensus((g_propSendsByClass.Size() > 0) ? &g_propSendsByClass[0] : NULL,
		g_propSendsByClass.Size(), bySends, kSendClasses, nSends);
	Printf("[snap] property sends over the last %d tics: %u slots taken, %u sets re-sent,"
		" %llu body bytes, each to every client holding the entity\n",
		gametic - g_propSendsSince, taken, resent, bytes);
	for (unsigned int c = 0; c < nSends; ++c)
	{
		const SnapPropClassSends & s = bySends[c];
		Printf("  %-26s %6u re-sent %4u taken %5.1f bytes a send | moved: %s\n",
			snap_PropClassName(s.classId).GetChars(), s.resent, s.taken,
			(double)s.bytes / (double)(s.taken + s.resent), snap_PropBitList(s.byBit).GetChars());
	}
	g_propSendsByClass.Clear();
	g_propSendsSince = gametic;
}

// [Kaori-Chani] The dirty census's classes over this report window, most bytes first.
DEV_MODE_CCMD(fua_snap_dirtyclasses)
{
	if (NETWORK_GetState() != NETSTATE_SERVER)
	{
		Printf("fua_snap_dirtyclasses is only available on a server.\n");
		return;
	}
	if (g_dcCensusByClass == NULL)
	{
		Printf("fua_snap_dirtyclasses has tallied nothing: fua_snap_classcensus is off.\n");
		return;
	}
	const FString filter = (argv.argc() > 1) ? argv[1] : "";
	static unsigned int s_order[SNAP_MAXID];
	unsigned int n = 0, listed = 0;
	ComputeDirtyClassTop(g_dcCensusByClass, SNAP_MAXID, s_order, SNAP_MAXID, n);
	for (unsigned int k = 0; k < n; ++k)
	{
		const SnapDirtyClassTally & t = g_dcCensusByClass[s_order[k]];
		const FString name = snap_PropClassName((unsigned short)s_order[k]);
		if (filter.IsNotEmpty() && (strstr(name.GetChars(), filter.GetChars()) == NULL))
			continue;
		FString groups;
		for (int g = 0; g < SNAPDC_GROUPS; ++g)
			if (t.grpRecs[g] > 0)
				groups.AppendFormat(", %s %u (%u B)", ComputeDirtyGroupName(g), t.grpRecs[g],
					t.grpBytes[g]);
		Printf("  %-26s %6u dirty records, %u B%s\n", name.GetChars(), t.records, t.bytes,
			groups.GetChars());
		++listed;
	}
	Printf("fua_snap_dirtyclasses: %u classes listed, over this report window\n", listed);
}

// [Kaori-Chani] The unwalkable census's classes over this report window, most underivable first.
DEV_MODE_CCMD(fua_snap_unwalkable)
{
	if (NETWORK_GetState() != NETSTATE_SERVER)
	{
		Printf("fua_snap_unwalkable is only available on a server.\n");
		return;
	}
	if (g_uwCensusByClass == NULL)
	{
		Printf("fua_snap_unwalkable has tallied nothing: fua_snap_classcensus is off.\n");
		return;
	}
	const FString filter = (argv.argc() > 1) ? argv[1] : "";
	static unsigned int s_order[SNAP_MAXID];
	unsigned int n = 0, listed = 0;
	ComputeUnwalkTop(g_uwCensusByClass, SNAP_MAXID, s_order, SNAP_MAXID, n);
	for (unsigned int k = 0; k < n; ++k)
	{
		const SnapUnwalkTally & t = g_uwCensusByClass[s_order[k]];
		const FString name = snap_PropClassName((unsigned short)s_order[k]);
		if (filter.IsNotEmpty() && (strstr(name.GetChars(), filter.GetChars()) == NULL))
			continue;
		FString reasons;
		for (int r = 0; r < SNAPUW_REASONS; ++r)
			if (t.byReason[r] > 0)
				reasons.AppendFormat(", %s %u", ComputeUnwalkReasonName(r), t.byReason[r]);
		Printf("  %-26s %6u of %u decisions underivable%s\n", name.GetChars(),
			ComputeUnwalkCount(t), t.decisions, reasons.GetChars());
		++listed;
	}
	Printf("fua_snap_unwalkable: %u classes listed, over this report window\n", listed);
}

//*****************************************************************************
//	THE CAPTURE PASS

// [Kaori-Chani] Starts loading the cache line at p, a hint that never faults, as in gamecopy.
static inline void snap_Prefetch(const void * p)
{
#if defined(_MSC_VER) && (defined(_M_X64) || defined(_M_IX86))
	_mm_prefetch((const char *)p, _MM_HINT_T0);
#elif defined(__GNUC__) || defined(__clang__)
	__builtin_prefetch(p);
#else
	(void)p;
#endif
}

// [Doruk-Aksoy] The actor each net id's capture last carried, cleared when it goes, so an actor not here was never in a snapshot.
static const AActor** g_carriedByNetID = NULL;

static void snap_NoteCarried(const AActor* pActor)
{
	if (g_carriedByNetID == NULL)
	{
		g_carriedByNetID = new const AActor*[SNAP_MAXID];
		memset(g_carriedByNetID, 0, SNAP_MAXID * sizeof(const AActor*));
	}
	g_carriedByNetID[pActor->NetID] = pActor;
}

// [Kaori-Chani] A freed id kept taken while a client's leave for it waits, with the generation it
// was kept at, by which a rebuilt id list shows it is no longer this module's.
namespace {
struct SnapKeptId
{
	WORD	id;
	BYTE	gen;
};
}
static TArray<SnapKeptId> g_keptIds;
// [Kaori-Chani] Whether ids may be kept, from a level's first pump to its teardown.
static bool g_idsKeepable = false;
namespace zx { namespace netsnapshot {
unsigned int g_idsKept = 0;		// [Kaori-Chani] kept while a death's copies went
// [Kaori-Chani] Last records kept, those dropped with a client still untold, the most at once.
unsigned int g_endsKept = 0, g_endsUntold = 0, g_endsMost = 0;
}} // namespace zx::netsnapshot

// [Kaori-Chani] The last record of an actor destroyed before a capture showed its flight or Death,
// its tics, and the clients it goes to, those in the map at its first capture (ended.md).
namespace {
struct SnapEndRecord
{
	SnapEntityState	state;
	int				entryTic;
	int				behind;		// from there to its actor's end, less to keep it for
	int				spawnTic;
	bool			bFlown;
	bool			bReused;	// the last capture had another actor on its id
	unsigned int	captures;
	unsigned int	told;		// captures since every client had it
	QWORD			clients;
};
}
typedef char snap_assert_end_clients[(MAXPLAYERS <= 64) ? 1 : -1];
static TArray<SnapEndRecord> g_ends;
// [Kaori-Chani] By id, whether a last record is kept for it, which the sweep asks of every actor.
static bool g_endKept[SNAP_MAXID];

static void snap_DropEnd(unsigned int index)
{
	g_endKept[g_ends[index].state.id] = false;
	g_ends.Delete(index);
}

static void snap_DropEnds()
{
	while (g_ends.Size() > 0)
		snap_DropEnd(g_ends.Size() - 1);
}

// [Kaori-Chani] The kept record of an id whose actor is back, dropped.
static void snap_DropEndOf(unsigned int id)
{
	for (unsigned int k = 0; g_endKept[id] && (k < g_ends.Size()); ++k)
		if (g_ends[k].state.id == id)
			snap_DropEnd(k);
}

// [Kaori-Chani] Whether a state's action makes something on each client that the server doesn't: a
// mark, a client script, or a spawn only a client makes, a computed one counting.
static bool snap_ClientMakes(const AActor* pActor, const FState* pState)
{
	for (int i = 0; i < snap_FrameCalls(pState); ++i)
	{
		const FState call = g_frameCalls.call(pState, i);
		if (snap_ClientMakes(pActor, &call))
			return true;
	}
	if ((snap_FrameCalls(pState) > 0) || (IsSpawnerState(pState) == false))
		return false;
	for (unsigned int i = 0; i < countof(g_cosSpawners); ++i)
	{
		const SnapCosSpawner& sp = g_cosSpawners[i];
		if (sp.func != pState->ActionFunc)
			continue;
		if (sp.fixedClass != NULL)
			return true;
		if (sp.flagsParam >= 0)
		{
			FxExpression* const pFlags = snap_CosConstParam(pState, sp.flagsParam);
			if ((pFlags == NULL) || (pFlags->EvalExpression(NULL).GetInt() & sp.clientBit))
				return true;
		}
		FxExpression* const pClass = snap_CosConstParam(pState, sp.classParam);
		if (pClass == NULL)
			return true;
		// [Kaori-Chani] A server isn't to spawn what a client does.
		const PClass* const pSpawn = pClass->EvalExpression(NULL).GetClass();
		return (pSpawn != NULL) && NETWORK_ShouldActorNotBeSpawned(pActor, pSpawn);
	}
	return true;
}

bool zx::netsnapshot::MirrorsOwnJump(FState* pState)
{
	bool bCheck = IsMirrorCheckState(pState);
	const bool bBlock = (bCheck == false) && (IsSpawnerState(pState) || IsJumpDrawState(pState));
	for (int i = 0; bBlock && (bCheck == false) && (i < snap_FrameCalls(pState)); ++i)
	{
		const FState call = g_frameCalls.call(pState, i);
		bCheck = IsMirrorCheckState(&call);
	}
	return bCheck && (StateRunsSpecial(pState) == false);
}

FState* zx::netsnapshot::SnapTurnOps::next(FState* p) const
{
	return p->GetNextState();
}

int zx::netsnapshot::SnapTurnOps::named(FState* p, FState** out, int most) const
{
	return StateJumpTargets(p, pType, out, most);
}

// [Kaori-Chani] What an ended actor's mirrors run: its Death from its start with the turns it took,
// or from its last branch where those can't be told, and whether that makes anything on a client.
namespace {
struct SnapEndRun
{
	FState*			pHead;
	int				tic;
	SnapEndTurns	turns;
	bool			bMakes;
	FState* const*	path;		// [MGOOOOOO] the way it tells, NULL where it can't
	unsigned int	count;
};
}

// [Doruk-Aksoy] Each Death begun since the last call whose client effects its last branch leaves out keeps where it began and its turns, for its records (ended.md).
static void snap_SettleDeathPaths()
{
	if (g_bDeathPathsDue == false)
		return;
	g_bDeathPathsDue = false;
	for (unsigned int k = 0; k < g_deathPaths.Size(); ++k)
	{
		const SnapDeathPath& path = g_deathPaths[k];
		SnapEntryNote& n = g_entryNotes[path.id];
		const AActor* const pActor = g_ActorNetIDList.findPointerByID(path.id);
		if ((pActor == NULL) || (pActor != path.pActor) || (n.pActor != pActor)
			|| (n.path != (int)k))
			continue;
		n.path = (g_deathPathsTic == gametic) ? n.path : -1;
		if (path.bLeft || (path.first > SNAP_DEATH_WALK) || (path.first == 0)
			|| (ClassSpawns(pActor->GetClass()) == false)
			|| (QStateForState(pActor->GetClass(), path.states[0]) == SNAP_STATE_UNKNOWN))
			continue;
		SnapTurnOps ops;
		ops.pType = pActor->GetClass();
		SnapEndTurns turns;
		if (ComputeWayTold(path.states, path.first, ops,
			[pActor](const FState* p) { return snap_ClientMakes(pActor, p); }, turns) == false)
			continue;
		n.pWay = path.states[0];
		n.wayTurns = (WORD)turns.value;
	}
}

// [Kaori-Chani] The engine's states for an actor's last frames.
namespace {
struct SnapLastOps : SnapTurnOps
{
	AActor*	pActor;
	// [Doruk-Aksoy] features/subtic: each stay in turn from the actor's own carry, as SetState will time them.
	mutable zx::subtic::FrameWalk walk;
	explicit SnapLastOps(AActor* p) : pActor(p), walk(p, zx::subtic::FrameWalk::FromCarry)
	{
		pType = p->GetClass();
	}
	// [Doruk-Aksoy] features/subtic: one a tic can pass at the actor's speeds, a fraction or a sped frame among them.
	bool instant(const FState* p) const
	{
		return zx::subtic::FrameWalk(pActor, zx::subtic::FrameWalk::MostATic).Passes(p);
	}
	bool makes(const FState* p) const { return snap_ClientMakes(pActor, p); }
	bool blind(const FState* p) const { return snap_JumpBlind(p); }
	int tics(const FState* p) const { return walk.Rests(p); }
	// [Kaori-Chani] A state's own tics, no other's carried on to it.
	int stay(const FState* p) const
	{
		return instant(p) ? 0
			: zx::subtic::FrameWalk(pActor, zx::subtic::FrameWalk::FromNone).Rests(p);
	}
};
// [Kaori-Chani] And the way through them of one removed, as its client's would go.
struct SnapCutOps : SnapLastOps
{
	mutable LastWay way;
	SnapCutOps(AActor* p, int from) : SnapLastOps(p), way(p->NetID, from) {}
	bool passes(FState* p, int at, FState*& pOn) const { return way.Passes(p, pActor, at, pOn); }
};
// [MGOOOOOO] And of one that ran them already, its draws of the tic counted, so past no jump.
struct SnapRanOps : SnapLastOps
{
	mutable bool bJumped;	// [MGOOOOOO] by one on the walk's first tic
	explicit SnapRanOps(AActor* p) : SnapLastOps(p), bJumped(false) {}
	bool passes(FState* p, int at, FState*&) const
	{
		FState* named[1];
		const bool bJumps = StateJumpTargets(p, pType, named, 1) > 0;
		bJumped = bJumped || (bJumps && (at == 0));
		return (IsServerDeathState(p) == false) && (bJumps == false);
	}
};
}

// [Kaori-Chani] What the frames an actor may go through from the one it is in hold (SNAPLAST_*).
static unsigned int snap_LastFound(const AActor* pActor)
{
	const PClass* const pType = pActor->GetClass();
	if (ClassSpawns(pType) == false)
		return 0;
	// [Doruk-Aksoy] features/subtic: an actor's own speeds change what a tic passes, so the class's answer isn't its.
	if (zx::subtic::ActorSendsTiming(pActor))
		return ComputeLastFound(pActor->state, SnapLastOps(const_cast<AActor*>(pActor)));
	const auto key = std::make_pair(pType, (const FState*)pActor->state);
	const auto at = g_lastFound.find(key);
	return (at != g_lastFound.end()) ? at->second : (g_lastFound[key] = ComputeLastFound(
		pActor->state, SnapLastOps(const_cast<AActor*>(pActor))));
}

// [Kaori-Chani] Whether one removed in a state is so near its Stop that a client may take its leave
// for it, and make something of the frames it never ran.
// [MGOOOOOO] Or by the state its last record showed, which it left this very tic, a client knowing no other.
// [MGOOOOOO] And one held still (features/actor-hold) always, whose client can't tell it from one let go on its last tic.
static bool snap_CutNearStop(AActor* pActor)
{
	if (ClassSpawns(pActor->GetClass()) == false)
		return false;
	if ((pActor->fua_flags & FUAF_HELD) != 0)
		return true;
	FState* const pWas = ((g_prevState != NULL) && (g_prevPresent[pActor->NetID] != 0))
		? StateFromQState(pActor->GetClass(), g_prevState[pActor->NetID].qstate) : NULL;
	const auto near = [](FState* pFrom, int tics, const auto& ops)
	{
		bool bMakes = false;
		return (ComputeLastLeft(pFrom, tics, SNAP_LAST_WITHIN, ops,
			[&](FState* p, int) { bMakes = bMakes || ops.makes(p); }) >= 0) && bMakes;
	};
	// [MGOOOOOO] By this tic's draws and the last's, as it may have had its turn or not.
	if (near(pActor->state, (int)pActor->tics, SnapCutOps(pActor, gametic))
		|| near(pActor->state, (int)pActor->tics, SnapCutOps(pActor, gametic - 1)))
		return true;
	// [MGOOOOOO] Past a jump it took this tic a client may go either way.
	const SnapRanOps ran(pActor);
	return (pWas != NULL) && (pWas != pActor->state) && (near(pWas, 0, ran) || ran.bJumped);
}

// [Kaori-Chani] The game tics whose datagram some client may not have, worked out once a tic.
static const SnapTicSet& snap_TicsInDoubt()
{
	static SnapTicSet s_tics;
	static int s_tic = -1;
	if (s_tic == gametic)
		return s_tics;
	s_tic = gametic;
	s_tics = SnapTicSet();
	for (unsigned int i = 0; i < MAXPLAYERS; ++i)
		if (snap_ClientInMap(i))
			TicsInDoubt(i, s_tics);
	return s_tics;
}

// [Kaori-Chani] The way of an actor that ran out since a jump no client can draw, false where there
// is none to tell or a client makes nothing of it.
static bool snap_WayRun(const AActor* pActor, const SnapEntryNote& n, int now, SnapEndRun& run)
{
	struct Ops : SnapTurnOps
	{
		bool own(FState* p) const { return MirrorsOwnJump(p); }
	};
	const SnapWay<FState>* const pWay = snap_WayOf(n);
	if (pWay == NULL)
		return false;
	Ops ops;
	ops.pType = pActor->GetClass();
	// [Kaori-Chani] A tic's states go out in the next one's datagram.
	const int from = ComputeWayFrom(*pWay, SNAP_MS_RING, [now](int tic)
		{ return ComputeWayKept(tic, now, ComputeTicHas(snap_TicsInDoubt(), tic + 1)); }, ops,
		run.turns);
	if (from < 0)
		return false;
	run.pHead = pWay->states[from];
	run.tic = pWay->tics[from];
	run.path = pWay->states + from;
	run.count = pWay->count - (unsigned int)from;
	run.bMakes = false;
	for (unsigned int k = (unsigned int)from; k < pWay->count; ++k)
		run.bMakes = run.bMakes || snap_ClientMakes(pActor, pWay->states[k]);
	return run.bMakes;
}

static void snap_EndRun(const AActor* pActor, const SnapEntryNote& n, SnapEndRun& run)
{
	SnapTurnOps ops;
	ops.pType = pActor->GetClass();
	const SnapDeathPath* const pPath = snap_DeathPath(n);
	const bool bPath = (pPath != NULL) && (pPath->count <= SNAP_DEATH_WALK)
		&& ComputeEndTurns(pPath->states, pPath->count, ops, run.turns);
	run.path = bPath ? pPath->states : NULL;
	run.count = bPath ? pPath->count : 0;
	// [Kaori-Chani] With no turns to tell, from its last branch or, with none this tic, its first.
	const bool bFirst = bPath || ((pPath != NULL) && (n.headTic != pPath->tic));
	run.pHead = bFirst ? pPath->states[0] : const_cast<FState*>(n.pHead);
	run.tic = bFirst ? pPath->tic : n.headTic;
	run.turns.bTold = bPath && run.turns.bTold;
	run.bMakes = false;
	if (ClassSpawns(pActor->GetClass()) == false)
		return;
	const FState* p = run.pHead;
	for (unsigned int k = 0; (run.bMakes == false) && (k < SNAP_DEATH_WALK) && (p != NULL); ++k)
	{
		run.bMakes = snap_ClientMakes(pActor, p);
		p = (bPath == false) ? p->GetNextState() : (k + 1 < pPath->count) ? pPath->states[k + 1]
			: NULL;
	}
}

// [MGOOOOOO] What a kept end's mirrors run leaves the list TellEnded sends, or they would make it twice.
static void snap_EndTakesRuns(const AActor* pActor, const SnapEndRun& run)
{
	FState* states[SNAP_DEATH_WALK];
	unsigned int n = ComputeEndStates(run.path, run.count, run.pHead, SNAP_DEATH_WALK,
		[](FState* p) { return p->GetNextState(); }, states);
	// [MGOOOOOO] The last runs of each, as where no path is told its mirrors run its last branch alone, a loop's last lap.
	for (unsigned int k = g_spawnerRuns.Size(); k-- > 0; )
	{
		const SnapSpawnerRun& r = g_spawnerRuns[k];
		if ((r.pActor == pActor) && ComputeEndTakes(states, n, StateFromQState(r.type, r.qstate)))
			g_spawnerRuns.Delete(k);
	}
}

// [MGOOOOOO] Whether an actor spawned something this tic at another angle or place than its last record leads to, where its mirrors would.
static bool snap_RunsMoved(const AActor* pActor)
{
	const SnapEntityState& was = g_prevState[pActor->NetID];
	const fixed_t from[3] = { DequantPos(was.qx), DequantPos(was.qy), DequantPos(was.qz) };
	const fixed_t vel[3] = { DequantVel(was.qvx), DequantVel(was.qvy), DequantVel(was.qvz) };
	bool bMoved = false;
	for (unsigned int k = 0; k < g_spawnerRuns.Size(); ++k)
	{
		const SnapSpawnerRun& r = g_spawnerRuns[k];
		bMoved = bMoved || ((r.pActor == pActor) && ((QuantAngle(r.angle) != was.qangle) || ComputeLastMoved(from, vel, r.at)));
	}
	return bMoved;
}

// [MGOOOOOO] Whether the server tells what an actor clients have spawned as it ran out, as they can't work it out from its last record.
static bool snap_LastTold(AActor* pActor, const SnapEntryNote& n, bool bNoted)
{
	const unsigned int id = pActor->NetID;
	if ((ClassSpawns(pActor->GetClass()) == false) || (g_prevState == NULL) || (g_prevPresent[id] == 0))
		return false;
	FState* const pWas = StateFromQState(pActor->GetClass(), g_prevState[id].qstate);
	const bool bPasses = (pWas != NULL) && (ComputeLastLeft(pWas, 0, 255, SnapRanOps(pActor), [](FState*, int) {}) >= 0);
	return ComputeLastTold(snap_RunsMoved(pActor), (n.pHead != NULL) && (n.headTic == ActorTic(pActor)), bNoted, bPasses);
}

// [MGOOOOOO] Takes the frames an actor ran out through off the same list, as its plain leave has each mirror work them out (ms_RunLast).
static void snap_LeaveRuns(const AActor* pActor)
{
	for (unsigned int k = g_spawnerRuns.Size(); k-- > 0; )
		if (g_spawnerRuns[k].pActor == pActor)
			g_spawnerRuns.Delete(k);
}

// [MGOOOOOO] Or those of a flown missile's tics before the one its flight ended on, a NoDelay first frame's among them, which its new mirrors fly from its muzzle (ghost_FlightReplay).
static void snap_LeaveFlight(const AActor* pActor, const SnapFlightAt& f)
{
	for (unsigned int k = g_spawnerRuns.Size(); k-- > 0; )
	{
		const SnapSpawnerRun& r = g_spawnerRuns[k];
		if ((r.pActor == pActor) && (r.tic < f.ended))
			g_spawnerRuns.Delete(k);
	}
}

// [Doruk-Aksoy] Spectating, a pickup and a hide where the map resets are leaves
// (ComputeCensusAbsence).
static SnapCensusAbsence snap_Absence(AActor* pActor)
{
	return ComputeCensusAbsence((pActor->player != NULL) && pActor->player->bSpectating,
		pActor->IsKindOf(RUNTIME_CLASS(AInventory))
			&& (static_cast<AInventory *>(pActor)->Owner != NULL),
		(pActor->STFlags & STFL_HIDDEN_INSTEAD_OF_DESTROYED) != 0,
		// [Kaori-Chani] And a map thing each client spawns itself.
		((pActor->STFlags & STFL_LEVELSPAWNED) != 0)
			&& ((pActor->NetworkFlags & NETFL_ALLOWCLIENTSPAWN) != 0));
}

// [Kaori-Chani] An id's new occupant since the last capture, whose state is forgotten first.
static bool snap_TakeOccupant(WORD id, BYTE gen)
{
	const bool bNew = ComputeOccupantChanged(g_prevPresent[id] != 0, g_capturedGen[id], gen);
	if (bNew)
	{
		g_prevPresent[id] = 0;
		snap_ForgetOccupant(id);
	}
	g_capturedGen[id] = gen;
	return bNew;
}

void zx::netsnapshot::KeepEnded(AActor* pActor)
{
	const unsigned int id = pActor->NetID;
	if ((g_idsKeepable == false) || (id < IDList<AActor>::firstDynamicID()) || (id >= SNAP_MAXID)
		|| (NETWORK_GetState() != NETSTATE_SERVER) || (g_entryNotes[id].pActor != pActor)
		|| (pActor->player != NULL) || g_endKept[id])
		return;
	const SnapEntryNote& n = g_entryNotes[id];
	const int now = ActorTic(pActor);
	// [Kaori-Chani] One removed by a script, on a sky or a horizon line is still in a state, and
	// one that ran out of its own with no Death noted has none to run.
	const bool bDied = (pActor->state == NULL) && (n.deathTic >= 0) && (n.pHead != NULL);
	const bool bDiedNow = bDied && (n.deathTic == now);
	const bool bFlown = (g_flightAt[id].pActor == pActor);
	const bool bCarried = (g_carriedByNetID != NULL) && (g_carriedByNetID[id] == pActor);
	// [Kaori-Chani] One a client has whose last frames jumped tells their way, and one removed near
	// its Stop that it has nothing to run.
	const SnapDeathPath* const pPath = snap_DeathPath(n);
	const bool bRanOut = bCarried && (pActor->state == NULL) && (bDiedNow == false);
	SnapEndRun run;
	const bool bWay = bRanOut && snap_WayRun(pActor, n, now, run);
	const bool bNoted = bWay || ((pPath != NULL) && (pPath->count > 0) && (pPath->tic == now));
	// [MGOOOOOO] And one whose last frames neither shows as they were, TellEnded telling them, past a way's earlier tics.
	const bool bTold = bRanOut && snap_LastTold(pActor, n, bNoted);
	const unsigned int span = ComputeEndSpan(bWay, bTold, bDied, bWay ? run.tic : now, now);
	const bool bLast = (span > 0) || (bRanOut && bNoted && (bTold == false));
	const bool bCut = (bTold && (span == 0)) || (bCarried && (pActor->state != NULL) && snap_CutNearStop(pActor));
	if (bRanOut && (bLast == false) && (bCut == false) && SuppressesLegacy(pActor, SNAPLEGACY_EXISTENCE))
		snap_LeaveRuns(pActor);
	if ((bDiedNow == false) && (bFlown == false) && (bLast == false) && (bCut == false))
		return;
	const bool bRan = (bDied && (bTold == false)) || bLast;
	if ((SuppressesLegacy(pActor, SNAPLEGACY_EXISTENCE) == false)
		|| (snap_Absence(pActor) != SNAPCENSUS_PRESENT))
		return;
	if (bWay == false)
		snap_EndRun(pActor, n, run);
	if (ComputeEndKept(bCarried, bFlown, bDiedNow || bLast || bCut, bLast || bCut || run.bMakes) == false)
		return;

	SnapEndRecord r;
	r.bReused = snap_TakeOccupant((WORD)id, g_ActorNetIDList.generation((unsigned short)id));
	r.entryTic = bRan ? run.tic : now;
	r.behind = now - r.entryTic;
	r.bFlown = bFlown;
	r.captures = r.told = 0;
	r.clients = 0;
	if (bFlown && (g_flightAt[id].ended < 0))
		g_flightAt[id].ended = now;
	// [Kaori-Chani] Captured at rest, in the state its Death or last frames began in or none.
	FState* const pWas = pActor->state;
	const fixed_t vel[3] = { pActor->velx, pActor->vely, pActor->velz };
	pActor->state = bRan ? run.pHead : NULL;
	pActor->velx = pActor->vely = pActor->velz = 0;
	snap_CaptureActor(pActor, r.state);
	pActor->state = pWas;
	pActor->velx = vel[0];
	pActor->vely = vel[1];
	pActor->velz = vel[2];
	r.spawnTic = g_ageTrack[id].spawnTic;
	r.state.qtics = 255;
	// [Kaori-Chani] An end has no head to tell, so its turns go there, sent for an age past 0.
	const bool bTurns = bRan && run.turns.bTold;
	r.state.headAge = (span > 0) ? (BYTE)(1 | SNAP_HEAD_WAY) : bTurns ? 1 : 0;
	r.state.headQState = bTurns ? (WORD)run.turns.value : (WORD)SNAP_STATE_UNKNOWN;
	// [MGOOOOOO] And how far on the tic it ended on is, whose place this is.
	r.state.wayTurns = (WORD)span;
	r.state.misc = EndMisc(r.state.misc, bDied);
	// [Kaori-Chani] A missile no more, as one whose Death lasts is by its first capture.
	if ((pActor->flags & MF_MISSILE) && (g_flagWords != NULL))
	{
		g_flagWords[id].w[SNAPFW_FLAGS] ^= (DWORD)MF_MISSILE & ComputeFlagCarried(SNAPFW_FLAGS);
		SummarizeFlagWords(g_flagWords[id], r.state.flagMask, r.state.flagDigest);
	}
	g_ends.Push(r);
	if (bFlown && (bCarried == false))
		snap_LeaveFlight(pActor, g_flightAt[id]);
	if (bRan && ((span & SNAP_END_APART) == 0))
		snap_EndTakesRuns(pActor, run);
	g_endKept[id] = true;
	++g_endsKept;
	g_endsMost = (g_ends.Size() > g_endsMost) ? g_ends.Size() : g_endsMost;
}

unsigned int zx::netsnapshot::EndCount()
{
	return g_ends.Size();
}

bool zx::netsnapshot::EndGoesTo(unsigned int index, unsigned int client, WORD& id)
{
	id = g_ends[index].state.id;
	return ((g_ends[index].clients >> client) & 1) != 0;
}

void zx::netsnapshot::ForgetEnds(unsigned int client)
{
	for (unsigned int k = 0; k < g_ends.Size(); ++k)
		g_ends[k].clients &= ~((QWORD)1 << client);
}

// [MGOOOOOO] Where each client said it looks from while that isn't its own living body, and when.
struct SnapToldView
{
	bool		bAway;
	SnapView	view;
	int			tic;
};
static SnapToldView g_toldViews[MAXPLAYERS];

void zx::netsnapshot::ClientView(unsigned int client, bool bAway, int x, int y, int z, angle_t angle)
{
	if (client >= MAXPLAYERS)
		return;
	SnapToldView& told = g_toldViews[client];
	told.bAway = bAway;
	told.view = ComputeEyeView(x, y, z, angle);
	told.tic = gametic;
}

// [Kaori-Chani] A client's camera here, else its body.
static AActor* snap_CameraOf(unsigned int client)
{
	return (players[client].camera != NULL) ? players[client].camera : players[client].mo;
}

// [MGOOOOOO] Whether a living client may watch this player, by the rules ChangeSpy keeps on its machine.
static bool snap_MayWatch(unsigned int client, unsigned int watched)
{
	return (watched != client) && PLAYER_IsValidPlayer(watched) && (players[watched].bSpectating == false)
		&& (players[watched].mo != NULL) && (players[client].mo != NULL)
		&& ((dmflags2 & DF2_DISALLOW_SPYING) == 0)
		&& (sv_cheats || (GAMEMODE_GetCurrentFlags() & (GMF_COOPERATIVE | GMF_PLAYERSONTEAMS)))
		&& players[watched].mo->IsTeammate(players[client].mo);
}

// [MGOOOOOO] Where a client looks from: the place it told where it may look from any, and else an actor here.
struct SnapEyesAt
{
	SnapEyes		whose;
	const SnapView*	pTold;
	AActor*			pActor;
};

static SnapEyesAt snap_EyesOf(unsigned int client)
{
	const SnapToldView& told = g_toldViews[client];
	const unsigned int watched = SERVER_GetClient(client)->ulDisplayPlayer;
	const SnapEyes whose = ComputeEyes(ComputeViewKept(told.bAway, gametic - told.tic), players[client].bSpectating,
		players[client].playerstate == PST_DEAD, snap_MayWatch(client, watched));
	const SnapEyesAt eyes = { whose, (whose == SNAPEYES_TOLD) ? &told.view : NULL,
		snap_CameraOf((whose == SNAPEYES_WATCHED) ? watched : client) };
	return eyes;
}

// [Kaori-Chani] Where a client looks from, so near and in front wins the budget: its camera, and
// what that sees through portals, in mirrors, skyboxes and stacks (viewpoints.h).
static void snap_ClientViews(unsigned int client, SnapViewSet& views)
{
	SnapViewLimits limits;
	limits.cap = (unsigned int)MAX<int>(1, fua_snap_views);
	limits.reach = MAX<int>(fua_snap_cull_dist, fua_snap_cosmetic_dist);
	limits.portalDepth = limits.mirrorDepth = SNAP_VIEW_DEPTH;
	limits.stackDepth = SNAP_VIEW_STACKS;
	const SnapEyesAt eyes = snap_EyesOf(client);
	if (eyes.pTold != NULL)
		GatherViews(*eyes.pTold, limits, views);
	else
		GatherViews(eyes.pActor, limits, views);
}

// [MGOOOOOO] How far pActor is from where a client listens, or -1 where it does from nowhere.
static double snap_EarsDist(unsigned int client, AActor* pActor)
{
	const SnapEyesAt eyes = snap_EyesOf(client);
	if (eyes.pTold != NULL)
		return ComputeNearestViewDist(eyes.pTold, 1, FIXED2DBL(pActor->x), FIXED2DBL(pActor->y), FIXED2DBL(pActor->z));
	AActor* const pListener = eyes.pActor;
	if (pListener == NULL)
		return -1.0;
	// [Kaori-Chani] By Vec3To, so a linked portal's offset is in it once PosRelative adds one.
	const fixedvec3 to = pActor->Vec3To(pListener);
	const double dx = FIXED2DBL(to.x), dy = FIXED2DBL(to.y), dz = FIXED2DBL(to.z);
	return sqrt(dx * dx + dy * dy + dz * dz);
}

// [Kaori-Chani] Whether every client a kept record is for has it, and those it is for.
static bool snap_EndTold(const SnapEndRecord& r)
{
	for (unsigned int i = 0; i < MAXPLAYERS; ++i)
		if (((r.clients >> i) & 1) && snap_ClientInMap(i) && (RecordTold(i, r.state) == false))
			return false;
	return true;
}

static QWORD snap_EndClients()
{
	QWORD clients = 0;
	for (unsigned int i = 0; i < MAXPLAYERS; ++i)
		if (snap_ClientInMap(i))
			clients |= (QWORD)1 << i;
	return clients;
}

// [Kaori-Chani] The kept records join the capture, those done with gone from it.
static void snap_CaptureEnds()
{
	for (unsigned int k = 0; k < g_ends.Size(); )
	{
		SnapEndRecord& r = g_ends[k];
		const WORD id = r.state.id;
		if (r.captures == 0)
			r.clients = snap_EndClients();
		const bool bTold = snap_EndTold(r);
		r.told = bTold ? r.told + 1 : 0;
		if ((r.clients == 0) || ComputeEndDrops(r.captures + r.behind, r.told))
		{
			g_endsUntold += bTold ? 0 : 1;
			snap_DropEnd(k);
			continue;
		}
		const bool bFirst = (r.captures++ == 0);
		if (bFirst && r.bReused)
			g_reusedIds.Push(id);
		r.state.appearAge = AppearAgeSent(gametic, r.entryTic + 1, r.state.qtics);
		r.state.spawnAge = ComputeEndSpawnAge(gametic, r.spawnTic, r.bFlown,
			SNAP_SPAWNAGE_HORIZON);
		// [Kaori-Chani] The marks its actor's last capture left are no news of it.
		if (g_branchedTic != NULL)
			g_branchedTic[id] = 0;
		if (g_detourQ != NULL)
			g_detourQ[id] = SNAP_STATE_UNKNOWN;
		if (g_teleActor != NULL)
			g_teleported[id] = 0;
		g_capture.Push(r.state);
		g_capturePriority.Push(SNAPPRI_MISSILE | SNAPPRI_TERMINAL
			| (bFirst ? SNAPPRI_FIRSTEND : 0)
			| (ComputeEndCopies(r.captures) ? SNAPPRI_ENDCOPY : 0));
		++k;
	}
}

void zx::netsnapshot::ReleaseNetID(unsigned int netID)
{
	g_ActorNetIDList.freeID((unsigned short)netID);
	// [Kaori-Chani] A dynamic id a client is owed death copies for, or a last record is kept for,
	// stays taken, its generation too, its occupant gone, until every client's leave for it goes.
	if ((NETWORK_GetState() != NETSTATE_SERVER) || (g_idsKeepable == false)
		|| (netID < IDList<AActor>::firstDynamicID()) || (netID >= SNAP_MAXID))
		return;
	const bool bOwed = DeathCopiesOwed(netID, g_snapFrame);
	if ((bOwed == false) && (g_endKept[netID] == false))
		return;
	g_ActorNetIDList.useID((unsigned short)netID, NULL);
	SnapKeptId kept;
	kept.id = (WORD)netID;
	kept.gen = g_ActorNetIDList.generation((unsigned short)netID);
	g_keptIds.Push(kept);
	g_idsKept += bOwed ? 1 : 0;
}

// [Kaori-Chani] Frees each kept id no client holds unleft, or all of them, dropping one whose
// generation or occupant shows the id list was rebuilt under it.
static void snap_ReleaseKeptIds(bool bAll)
{
	for (unsigned int i = 0; i < g_keptIds.Size(); )
	{
		const SnapKeptId kept = g_keptIds[i];
		const bool bOurs = (g_ActorNetIDList.generation(kept.id) == kept.gen)
			&& (g_ActorNetIDList.findPointerByID(kept.id) == NULL);
		if (bOurs && (bAll == false) && (HeldUnleft(kept.id) || g_endKept[kept.id]))
		{
			++i;
			continue;
		}
		if (bOurs)
			g_ActorNetIDList.freeID(kept.id);
		g_keptIds[i] = g_keptIds[g_keptIds.Size() - 1];
		g_keptIds.Pop();
	}
}

void zx::netsnapshot::ForgetCarried(const AActor* pActor)
{
	if ((g_carriedByNetID != NULL) && (g_carriedByNetID[pActor->NetID] == pActor))
		g_carriedByNetID[pActor->NetID] = NULL;
}

static void snap_CaptureAndMeasure()
{
	// Sweep every net-visible actor into this frame's capture set.
	g_capture.Clear();
	g_capturePriority.Clear();
	g_reusedIds.Clear();
	g_huntingMonsters = 0;
	g_liveMonsters = 0;
	g_ownedSkipped = 0;
	g_capEffectsActors = 0;
	snap_SettleDeathPaths();
	snap_SweepWays();
	{
		TThinkerIterator<AActor> iterator;
		// [Kaori-Chani] The step moves into the header because the body's continues would
		// otherwise never reach it.
		AActor* pAhead = iterator.Next();
		for (AActor* pActor = pAhead; pActor != NULL; pActor = pAhead)
		{
			// [Kaori-Chani] The next actor fetched while this one is captured: the walk's cost is
			// the width of an actor rather than the work done on it.
			pAhead = iterator.Next();
			for (unsigned int line = 0; (pAhead != NULL) && (line < 256); line += 64)
				snap_Prefetch((const char *)pAhead + line);
			if (pActor->NetID == 0)
				continue;

			const SnapCensusAbsence absence = snap_Absence(pActor);
			if (absence == SNAPCENSUS_OWNED)
				++g_ownedSkipped;
			if (absence != SNAPCENSUS_PRESENT)
				continue;

			// Before capture, so both compare against what this actor held on
			// the PREVIOUS tic.
			// [Kaori-Chani] A new occupant on an id present at the last capture enters, the id's
			// state forgotten first (ComputeOccupantChanged, B.11).
			const WORD netID = (WORD)pActor->NetID;
			if (snap_TakeOccupant(netID, g_ActorNetIDList.generation(netID)))
				g_reusedIds.Push(netID);
			// [Kaori-Chani] One hidden till now is back, and its last record none.
			snap_DropEndOf(netID);

			snap_NoteBranch(pActor);
			snap_TakeDetour(pActor);
			snap_NoteStraightness(pActor);
			snap_TakeTeleport(pActor);

			SnapEntityState state;
			snap_CaptureActor(pActor, state);
			snap_NotePast(pActor, state);
			g_capture.Push(state);
			snap_NoteCarried(pActor);

			// See g_huntingMonsters: a live MF_COUNTKILL actor holding a
			// target is awake and hunting something.
			if ((pActor->flags & MF_COUNTKILL) && (pActor->health > 0))
			{
				++g_liveMonsters;
				if (pActor->target != NULL)
					++g_huntingMonsters;
			}
			// Server-side priority hints, deciding who gets a scarce budget.
			BYTE pri = 0;
			if (pActor->player != NULL)
				pri |= SNAPPRI_PLAYER;

			snap_NoteTerminal(pActor);
			if ((pActor->NetID < SNAP_MAXID) && (g_terminalSeq != NULL)
				&& g_terminalSeq[pActor->NetID])
				pri |= SNAPPRI_TERMINAL;
			if (pActor->flags6 & MF6_KILLED)
				pri |= SNAPPRI_KILLED;

			if (pActor->flags & (MF_MISSILE | MF_SKULLFLY))
			{
				pri |= SNAPPRI_MISSILE;
				// The spawn tic of a missile a player fired, entering while
				// g_prevPresent, the previous frame's, reads 0.
				if ((pActor->target != NULL) && (pActor->target->player != NULL)
					&& (pActor->NetID != 0) && (pActor->NetID < SNAP_MAXID)
					&& (g_prevPresent != NULL) && (g_prevPresent[pActor->NetID] == 0))
				{
					snap_NoteOwnMissile((WORD)pActor->NetID,
						(unsigned int)(pActor->target->player - players), gametic);
				}
				// Steering, observed as the misc bit is: a projectile only a
				// frequent refresh helps, unless still or under gravity.
				const bool steers = (snap_IsStraight(pActor->NetID) == false)
					&& (snap_IsGravStraight(pActor->NetID) == false)
					&& ((QuantVel(pActor->velx) | QuantVel(pActor->vely)
						| QuantVel(pActor->velz)) != 0);
				if (steers)
					pri |= SNAPPRI_HOMING;
			}
			g_capturePriority.Push(pri);
			// Its properties, where a script moved any off the class defaults.
			snap_PropCapture(pActor);
		}
	}
	snap_CaptureEnds();
	// [Kaori-Chani] One pass a tic, so the bracket costs nothing beside it.
	const tictime_raw_t sweepStart = TIC_GetRawCounter();
	snap_PropSweepEnd();
	g_propSweepRaw += (QWORD)(TIC_GetRawCounter() - sweepStart);
	++g_propPass;

	memset(g_curPresent, 0, SNAP_MAXID);

	g_huntingAccum += g_huntingMonsters;
	g_liveAccum += g_liveMonsters;
	g_ownedAccum += g_ownedSkipped;
	++g_huntingFrames;

	// Delta this frame against the previous one, writing real bytes.
	g_deltaBuf.Clear();
	IdCursorReset(g_deltaIds);
	unsigned int awake = 0, settled = 0, enters = 0, dirtyRecords = 0, animOnly = 0;

	for (unsigned int i = 0; i < g_capture.Size(); ++i)
	{
		const SnapEntityState& cur = g_capture[i];
		g_curPresent[cur.id] = 1;

		if (g_prevPresent[cur.id] == 0)
		{
			// Enter: id + mask + class + all groups.
			++enters;
			++dirtyRecords;
			if ((g_enterByClass != NULL) && (cur.classId < SNAP_MAXID))
			{
				++g_enterByClass[cur.classId];
				++g_enterClassTotal;
			}
			const WORD target = EnterTarget(cur.id);
			if (target != 0)
				++g_targetEnters;
			else if (MissileFlagged(cur.misc))
				++g_targetNoneEnters;
			snap_AppendRecord(cur.id, EnterMask(cur), cur.classId, cur, target,
				EnterVelFrac(cur.id), EnterTargetGen(cur.id));
			g_idleTics[cur.id] = 0;
		}
		else
		{
			const DWORD mask = DiffMask(g_prevState[cur.id], cur);
			if (mask != 0)
			{
				++awake;
				++dirtyRecords;
				// Records dirty in appearance alone, such as dormant monsters
				// cycling their spawn animation.
				if (mask == SNAPGRP_APPEAR)
					++animOnly;

				snap_TallyGroups(mask, cur);

				snap_AppendRecord(cur.id, mask, 0, cur);
				g_idleTics[cur.id] = 0;
			}
			else if (g_idleTics[cur.id] < 0xFFFF)
			{
				if (++g_idleTics[cur.id] >= SNAP_SETTLE_TICS)
					++settled;
			}
			else
				++settled;
		}

		// The population census, per capture, which the report divides by
		// captures for a standing population.
		if ((g_popByClass != NULL) && (cur.classId < SNAP_MAXID))
		{
			++g_popByClass[cur.classId];
			++g_popTotal;
			if ((g_idleTics != NULL) && (g_idleTics[cur.id] >= SNAP_SETTLE_TICS))
			{
				++g_popSettledByClass[cur.classId];
				++g_popSettledTotal;
			}
		}

		g_prevState[cur.id] = cur;
	}

	// Leaves, present last frame and absent now, as id-with-mask-0 tombstones.
	unsigned int leaves = 0;
	for (unsigned int id = 0; id < SNAP_MAXID; ++id)
	{
		if (g_prevPresent[id] && (g_curPresent[id] == 0))
		{
			++leaves;
			SnapEntityState dummy;
			snap_AppendRecord((WORD)id, 0, 0, dummy);
			// [Kaori-Chani] Its marks too, which a reuse keeps, as they read the actor now there.
			g_propAlphaMarked[id] = 0;
			g_propSpriteMarked[id] = 0;
			g_propMembersMarked[id] = 0;
			snap_ForgetOccupant((WORD)id);
		}
	}

	// Swap presence maps.
	{
		BYTE* tmp = g_prevPresent;
		g_prevPresent = g_curPresent;
		g_curPresent = tmp;
	}

	// The world diff compressed, only for the recorder and the wire-cost
	// line, since the transport compresses per client.
	unsigned int zstdSize = 0;
	if ((g_deltaBuf.Size() > 0) && (g_recordFile != NULL))
	{
		const size_t bound = ZSTD_compressBound(g_deltaBuf.Size());
		if (g_zstdBuf.Size() < bound)
			g_zstdBuf.Resize((unsigned int)bound);
		const size_t r = ZSTD_compress(&g_zstdBuf[0], bound, &g_deltaBuf[0], g_deltaBuf.Size(), fua_snap_zstd_level);
		if (ZSTD_isError(r) == 0)
			zstdSize = (unsigned int)r;
	}

	// The game tics this capture spans, more than one in catch-up.
	unsigned int spanTics = 1;
	if (g_lastCaptureTic >= 0 && gametic > g_lastCaptureTic)
		spanTics = gametic - g_lastCaptureTic;
	g_lastCaptureTic = gametic;
	g_stats.simTics += spanTics;

	// Feed the stream recorder, if active.
	snap_RecordCapture(spanTics, g_deltaBuf, zstdSize);

	// Transmit per-client deltas (clienttrack.cpp).
	g_cePumpTics = spanTics;
	snap_CosReleaseDue();
	if (fua_snap_send)
		{
			const tictime_raw_t sendStart = TIC_GetRawCounter();
			snap_SendToClients();
			g_phaseSendRaw += (QWORD)(TIC_GetRawCounter() - sendStart);
		}
	// This pump's cosmetic events have been counted for every client; a
	// release stamped past it waits for the next.
	{
		unsigned int w = 0;
		for (unsigned int r = 0; r < g_ceEvents.Size(); ++r)
			if (g_ceEvents[r].tic > gametic - 1)
				g_ceEvents[w++] = g_ceEvents[r];
		g_ceEvents.Resize(w);
		g_ceRefused.Clear();
	}

	g_stats.frames++;
	g_stats.entities += g_capture.Size();
	g_stats.awake += awake;
	g_stats.settled += settled;
	g_stats.enters += enters;
	g_stats.leaves += leaves;
	g_stats.deltaBytes += g_deltaBuf.Size();
	g_stats.zstdBytes += zstdSize;
	g_stats.dirtyRecords += dirtyRecords;
	g_stats.animOnly += animOnly;
	if (g_deltaBuf.Size() > g_stats.peakDelta) g_stats.peakDelta = g_deltaBuf.Size();
	if (zstdSize > g_stats.peakZstd) g_stats.peakZstd = zstdSize;
	if (g_capture.Size() > g_stats.peakEntities) g_stats.peakEntities = g_capture.Size();
}

//*****************************************************************************
//	TRANSMISSION

static TArray<BYTE>	g_clientDelta;
namespace zx { namespace netsnapshot {
QWORD		g_sentBytes = 0;

// Priority accounting over the report window.
QWORD		g_tierAccum[SNAPCL_TIERS_REPORT];
QWORD		g_forcedAccum = 0;
QWORD		g_cosmeticAccum = 0;
QWORD		g_deferredAccum = 0;
unsigned int	g_priorityFrames = 0;
unsigned int	g_sentPackets = 0;

// Wire accounting: the payload against what was sent, whose peak ratio sizes
// the budget's headroom.
QWORD		g_wirePayloadBytes = 0;		// uncompressed, as handed to the transport
QWORD		g_wireSentBytes = 0;		// after Huffman/Zstandard
unsigned int	g_wirePackets = 0;
unsigned int	g_wireZstdPackets = 0;
unsigned int	g_wirePeak = 0;
QWORD		g_wireLaunchRaw = 0;		// [Kaori-Chani] the launches' time, compression included
QWORD		g_freshAccum = 0;
QWORD		g_resendAccum = 0;
QWORD		g_resendByteAccum = 0;
QWORD		g_tierSizeAccum[SNAPCL_TIERS_REPORT];
QWORD		g_resAllowAccum = 0, g_resSpentAccum = 0;
QWORD		g_resCappedAccum = 0, g_resDrainedAccum = 0;
}} // namespace zx::netsnapshot

// Clients with a snapshot queued in their unreliable buffer this tic, so the
// per-client send rate can be checked against the tic rate.
static bool			g_snapshotQueued[MAXPLAYERS] = { false };


// The packet room at the configured packet size (ComputePacketRoom), or at a client's own when one is named.
unsigned int zx::netsnapshot::snap_PacketRoom(int client)
{
	return ComputePacketRoom((unsigned int)((client >= 0) ? SERVER_GetClientMaxPacketSize(client) : SERVER_GetMaxPacketSize()));
}

// The frame's budget at the set fua_snap_maxbytes (ComputeEffectiveBudget).
unsigned int zx::netsnapshot::snap_EffectiveBudget()
{
	return ComputeEffectiveBudget(fua_snap_maxbytes);
}

// One datagram's share of the budget at the configured packet size
// (ComputeChunkLimit).
unsigned int zx::netsnapshot::snap_ChunkLimit(int client)
{
	return ComputeChunkLimit((unsigned int)((client >= 0) ? SERVER_GetClientMaxPacketSize(client) : SERVER_GetMaxPacketSize()));
}

static TArray<SnapCosPick> g_cePicks;
static TArray<BYTE>	g_ceFates;			// each pick past the fit: SNAP_COSO_*
static TArray<BYTE>	g_ceCmd;			// this client's event bodies, ages in
static unsigned int	g_ceCmdCount = 0;
static bool			g_ceCmdAppend = false;	// fits in the last chunk's datagram

// [Kaori-Chani] From the nearest place the client sees it from, 0 with none.
static double snap_CosDist(const SnapCosEvent& ev, const SnapViewSet& views)
{
	return ComputeNearestViewDist(views.view, views.count, FIXED2DBL(ev.x), FIXED2DBL(ev.y),
		FIXED2DBL(ev.z));
}

// This pump's events for one client, true when a command is ready (mode 2):
// the cull, the shooter skip, the bank, the datagram cap with last pump's
// overflow in the pick, and the fit in the last chunk's datagram (-1: none).
static bool snap_CosClientPump(unsigned int client, const SnapViewSet& views, int lastChunkLen)
{
	if ((snap_CosActive() == false) || (client >= MAXPLAYERS))
		return false;
	const unsigned int tics = (g_cePumpTics > 0) ? g_cePumpTics : 1;
	g_ceClientTics += tics;
	++g_ceClientPumps;
	// Per tic simulated, so a catch-up pump is not starved; four tics' worth
	// saved while quiet carries a burst.
	const unsigned int perTic = (unsigned int)MAX<int>(0, fua_snap_cosmetic_bytes);
	g_ceBank[client] = ComputeCosBankRefill(g_ceBank[client], perTic, tics);
	TArray<SnapCosEvent>& carry = g_ceCarry[client];
	if ((g_ceEvents.Size() == 0) && (carry.Size() == 0))
		return false;

	const double range = (double)MAX<int>(0, fua_snap_cosmetic_dist);
	g_cePicks.Clear();
	unsigned int wanted = 0, kept = 0;
	for (unsigned int e = 0; e < g_ceEvents.Size(); ++e)
	{
		const SnapCosEvent& ev = g_ceEvents[e];
		if (ev.tic > gametic - 1)
			continue;			// a release, due next pump
		if (ev.shooter == (int)client)
		{
			++g_ceShooterSkips;
			continue;
		}
		const double dist = snap_CosDist(ev, views);
		if (dist > range)
		{
			++g_ceCulled;
			continue;
		}
		if (ev.kind >= SNAP_COSE_BLOOD)
		{
			++g_ceBloodKept;
			// A client without the originator cannot place the blood.
			if ((ev.originator == 0) || (Believes(client, ev.originator) == false))
				++g_ceBloodUnknown;
		}
		// Age from the pump's newest simulated tic: ServerTick runs after
		// the loop's last gametic++.
		if ((gametic - 1) - ev.tic > 7)
			++g_ceAgeSaturated;
		SnapCosPick pick;
		pick.dist = (unsigned int)dist;
		pick.index = e;
		pick.len = ev.len;
		pick.carried = 0;
		g_cePicks.Push(pick);
		wanted += ev.len;
		++kept;
	}
	g_ceKept += kept;
	// What this pump made for the client; carried events were counted in theirs.
	g_ceWanted += wanted;
	const unsigned int nNew = g_ceEvents.Size();
	for (unsigned int c = 0; c < carry.Size(); ++c)
	{
		const SnapCosEvent& ev = carry[c];
		if ((gametic - 1) - ev.tic > 7)
		{
			++g_ceCarryAged;
			continue;
		}
		SnapCosPick pick;
		pick.dist = (unsigned int)snap_CosDist(ev, views);
		pick.index = nNew + c;
		pick.len = ev.len;
		pick.carried = 1;
		g_cePicks.Push(pick);
		wanted += ev.len;
	}

	const unsigned int room = snap_PacketRoom((int)client) - SNAP_COSEVENT_HEADER;
	const unsigned int cap = MIN<unsigned int>(g_ceBank[client], room);
	unsigned int keep = g_cePicks.Size();
	unsigned int sent = wanted;
	g_ceCarryNext.Clear();
	if (wanted > cap)
	{
		++g_cePumpsCapped;
		g_ceBankAtCap += g_ceBank[client];
		qsort(&g_cePicks[0], g_cePicks.Size(), sizeof(SnapCosPick), ComputeCosPickCmp);
		keep = ComputeCosFit(&g_cePicks[0], g_cePicks.Size(), cap, sent);
		// The overflow: a carried event does not get a second pump.
		g_ceFates.Resize(g_cePicks.Size());
		ComputeCosOverflow(&g_cePicks[0], g_cePicks.Size(), keep, room, &g_ceFates[0]);
		for (unsigned int k = keep; k < g_cePicks.Size(); ++k)
		{
			if (g_ceFates[k] == SNAP_COSO_CARRIED_AGAIN)
				++g_ceCarryOver;
			else if (g_ceFates[k] == SNAP_COSO_NO_ROOM)
				++g_ceCapDropped;
			else
			{
				g_ceCarryNext.Push(g_ceEvents[g_cePicks[k].index]);
				++g_ceCarried;
			}
		}
	}
	g_ceBank[client] -= MIN<unsigned int>(sent, g_ceBank[client]);
	g_ceSent += sent;

	bool bReady = false;
	if (sent > 0)
	{
		g_ceCmdAppend = ComputeCosAppends(lastChunkLen, sent, (int)SERVER_GetClientMaxPacketSize(client),
			SNAP_PACKET_OVERHEAD, SNAP_COSEVENT_HEADER);
		if (g_ceCmdAppend)
			++g_ceAppended;
		else
			++g_ceAlone;
		if (snap_CosActs())
		{
			g_ceCmd.Resize(sent);
			BYTE* p = &g_ceCmd[0];
			for (unsigned int k = 0; k < keep; ++k)
			{
				const SnapCosPick& pick = g_cePicks[k];
				const SnapCosEvent& ev = pick.carried ? carry[pick.index - nNew] : g_ceEvents[pick.index];
				memcpy(p, ev.data, ev.len);
				p[0] |= (BYTE)(clamp<int>((gametic - 1) - ev.tic, 0, 7) << SNAP_COSE_AGE_SHIFT);
				p += ev.len;
			}
			g_ceCmdCount = keep;
			bReady = true;
		}
	}
	carry = g_ceCarryNext;
	return bReady;
}

// The command snap_CosClientPump prepared; flushed when it goes alone.
// [Kaori-Chani] A cosmetic events command from its parts, queued for the client, flushed with
// `bFlush`.
static void snap_CosSendBytes(unsigned int client, BYTE stamp, unsigned int count, const BYTE* pCmd,
	unsigned int size, bool bFlush)
{
	NetCommand command(SVC2_SNAPCOSMETIC);
	command.addByte(stamp);
	command.addShort((int)count);
	command.addBuffer(pCmd, size);
	command.setUnreliable(true);
	command.sendCommandToOneClient(client);
	if (bFlush)
		SERVER_SendClientPacket(client, false);
}

static void snap_CosSendEvents(unsigned int client, bool bFlush)
{
	snap_CosSendBytes(client, g_snapMapStamp, g_ceCmdCount, &g_ceCmd[0], g_ceCmd.Size(), bFlush);
}

// [Kaori-Chani] Milliseconds a client's chunk datagrams wait after its pump, drawn from 0 to this
// each pump, the bad roll's split made at will (0 off).
CVAR(Int, fua_snap_debug_chunkdelay, 0, CVAR_NOSETBYACS | CVAR_FUA_DEV_MODE)
// [Kaori-Chani] Below a tic, so a hold is due before the next pump, which sends any still kept.
#define SNAP_CHUNKDELAY_MAX_MS		25

// [Kaori-Chani] A client's datagrams from one pump while fua_snap_debug_chunkdelay holds them: its
// chunks as built, in order, and its cosmetic events, with the last chunk or after it.
namespace {
struct SnapChunkHold
{
	bool						bPending = false;
	tictime_raw_t				dueRaw = 0;
	TArray<SnapDatagramHeader>	headers;
	TArray<unsigned int>		lengths;
	TArray<BYTE>				bytes;
	bool						bCos = false;
	bool						bCosWithLast = false;
	BYTE						cosStamp = 0;
	unsigned int				cosCount = 0;
	TArray<BYTE>				cosCmd;
};
}
static SnapChunkHold g_chunkHolds[MAXPLAYERS];
// [Kaori-Chani] Whether any client's hold waits, so the wait between tics costs one test.
static bool g_bChunkHeld = false;
namespace zx { namespace netsnapshot {
unsigned int g_chunkHoldsMade = 0, g_chunkHoldsLate = 0;
}} // namespace zx::netsnapshot

// [Kaori-Chani] A chunk datagram kept, as built, in its client's hold.
static void snap_HoldChunk(SnapChunkHold& hold, const SnapDatagramHeader& h, const BYTE* pPayload,
	unsigned int length)
{
	hold.headers.Push(h);
	hold.lengths.Push(length);
	const unsigned int at = hold.bytes.Reserve(length);
	memcpy(&hold.bytes[at], pPayload, length);
}

// [Kaori-Chani] The client's cosmetic events as its pump built them, kept in its hold, since the
// next client's pass builds its own over them.
static void snap_HoldCos(SnapChunkHold& hold, bool bWithLast)
{
	hold.bCos = true;
	hold.bCosWithLast = bWithLast;
	hold.cosStamp = g_snapMapStamp;
	hold.cosCount = g_ceCmdCount;
	hold.cosCmd = g_ceCmd;
}

// [Kaori-Chani] A client's held datagrams sent as its pump would have, each chunk flushed alone and
// the cosmetic events with the last or after it, once due, or at once with `bNow`.
static void snap_ReleaseChunkHold(unsigned int client, tictime_raw_t nowRaw, bool bNow)
{
	SnapChunkHold& hold = g_chunkHolds[client];
	if ((hold.bPending == false) || ((bNow == false) && (nowRaw < hold.dueRaw)))
		return;
	hold.bPending = false;
	if (bNow)
		++g_chunkHoldsLate;
	if (snap_ClientInMap(client))
	{
		unsigned int at = 0;
		for (unsigned int k = 0; k < hold.headers.Size(); ++k)
		{
			snap_SendDatagram(client, hold.headers[k], &hold.bytes[at], hold.lengths[k]);
			at += hold.lengths[k];
			if (hold.bCos && hold.bCosWithLast && (k + 1 == hold.headers.Size()))
				snap_CosSendBytes(client, hold.cosStamp, hold.cosCount, &hold.cosCmd[0],
					hold.cosCmd.Size(), false);
			SERVER_SendClientPacket(client, false);
		}
		if (hold.bCos && ((hold.bCosWithLast == false) || (hold.headers.Size() == 0)))
			snap_CosSendBytes(client, hold.cosStamp, hold.cosCount, &hold.cosCmd[0],
				hold.cosCmd.Size(), true);
	}
	hold.headers.Clear();
	hold.lengths.Clear();
	hold.bytes.Clear();
	hold.cosCmd.Clear();
	hold.bCos = false;
}

// [Kaori-Chani] Every client's held datagrams that are due, or all of them with `bNow`.
static void snap_ReleaseChunkHolds(bool bNow)
{
	if (g_bChunkHeld == false)
		return;
	const tictime_raw_t nowRaw = TIC_GetRawCounter();
	bool bLeft = false;
	for (unsigned int i = 0; i < MAXPLAYERS; ++i)
	{
		snap_ReleaseChunkHold(i, nowRaw, bNow);
		bLeft = bLeft || g_chunkHolds[i].bPending;
	}
	g_bChunkHeld = bLeft;
}

static void snap_SendToClients()
{
	++g_snapFrame;
	g_idsKeepable = true;

	const unsigned int budget = snap_EffectiveBudget();

	// The presence dump, once every fua_snap_debug_presencelog seconds, kept on the raw
	// counter so the deadline compare needs no wrap handling at any width.
	static tictime_raw_t s_presenceDueRaw = 0;
	const tictime_raw_t presenceNowRaw = TIC_GetRawCounter();
	const bool bPresenceDue = (fua_snap_debug_presencelog > 0)
		&& (presenceNowRaw >= s_presenceDueRaw);
	if (bPresenceDue)
		s_presenceDueRaw = presenceNowRaw
			+ (tictime_raw_t)fua_snap_debug_presencelog * tictime_rawFrequency;

	// An empty world is legal and still builds a frame, its entities all
	// leaving, so element zero of an empty TArray is not taken.
	const SnapEntityState* pWorld = (g_capture.Size() > 0) ? &g_capture[0] : NULL;
	const BYTE* pPriority = ((g_capturePriority.Size() == g_capture.Size()) &&
		(g_capturePriority.Size() > 0)) ? &g_capturePriority[0] : NULL;

	for (unsigned int i = 0; i < MAXPLAYERS; ++i)
	{
		if (snap_ClientInMap(i) == false)
			continue;

		SnapViewSet views;
		snap_ClientViews(i, views);

		// Sequences are allocated by the builder, one per chunk, and only when a
		// payload is actually produced.
		const unsigned int n = BuildDelta(i, pWorld, pPriority,
			g_capture.Size(), g_snapFrame, (unsigned int)gametic,
			g_chunks, g_clientDelta, budget,
			snap_ChunkLimit((int)i), views);
		if (bPresenceDue)
			PresenceLog(i, g_snapFrame);
		// Cosmetic events: worked out before a client with no chunk is
		// skipped, as its events then go alone.
		const bool bCosEvents = snap_CosClientPump(i, views, ((n > 0) && (g_chunks.Size() > 0))
			? (int)g_chunks[g_chunks.Size() - 1].length : -1);
		bool bCosSent = false;
		if ((n == 0) || (g_chunks.Size() == 0))
		{
			if (bCosEvents)
				snap_CosSendEvents(i, true);
			continue;
		}
		// [Kaori-Chani] fua_snap_debug_chunkdelay keeps this pump's datagrams until a time drawn
		// now, the pump's backstop having emptied the hold.
		const int chunkDelayMS = clamp<int>(fua_snap_debug_chunkdelay, 0, SNAP_CHUNKDELAY_MAX_MS);
		SnapChunkHold* const pHold = (chunkDelayMS > 0) ? &g_chunkHolds[i] : NULL;
		if (pHold != NULL)
			pHold->dueRaw = TIC_GetRawCounter()
				+ (tictime_raw_t)(rand() % (chunkDelayMS + 1)) * tictime_rawFrequency / 1000;

		// [Kaori-Chani] The whole frame, so a death's record in another chunk is lost with it.
		bool bDeathLoss = false;
		for (unsigned int c = 0; c < g_chunks.Size(); ++c)
			bDeathLoss = bDeathLoss || ((fua_snap_debug_deathloss != 0) && g_chunks[c].firstDeath);
		const bool bEndLoss = (fua_snap_debug_deathloss == SNAP_DEATHLOSS_DATAGRAM);

		// One unreliable datagram per chunk, the loss injector rolling for
		// each, and a dropped one counted as if it left (capture.md).
		for (unsigned int c = 0; c < g_chunks.Size(); ++c)
		{
			const SnapChunk& ch = g_chunks[c];
			snap_ReleaseHeldDatagrams(i, ch.seq);
			if (snap_LinkCut())
			{
				++g_cutDropped;
				continue;
			}
			if (bEndLoss ? ch.tellsEnd : bDeathLoss)
			{
				++g_deathLossDropped;
				continue;
			}
			if ((fua_snap_debug_loss > 0) && ((rand() % 100) < fua_snap_debug_loss))
			{
				++g_droppedPackets;
				continue;
			}

			SnapDatagramHeader h;
			// The frame counts pumps, so elapsed time rides as the absolute
			// game tic, which a lost frame cannot desync as a span would.
			h.frame = (SDWORD)g_snapFrame;
			h.gameTic = (SDWORD)gametic;
			h.seq = (SDWORD)ch.seq;
			h.mapStamp = g_snapMapStamp;
			h.resetCount = g_snapResetCount;
			// How far behind this datagram the newest ack processed is, so the
			// client counts a checksum only once every loss before it was repaired.
			h.ackLag = AckLag(i, ch.seq);
			// The newest reliable packet sent, low 16 bits: the client requests
			// a lost tail from it instead of waiting for later reliable traffic.
			h.reliable = (WORD)(SERVER_GetClient(i)->SavedPackets.NextSequence() - 1);
			h.place = (WORD)(((c == 0) ? SNAP_SIZE_FIRST : 0)
				| ((c + 1 == g_chunks.Size()) ? SNAP_SIZE_LAST : 0));

			// The hold-back reproducer keeps the datagram as built and sends it
			// later; its cosmetic events go alone below.
			if ((fua_snap_debug_holdback > 0) && ((rand() % 100) < fua_snap_debug_holdback)
				&& (g_heldDatagrams[i].Size() < SNAP_HOLDBACK_MAX)
				&& (ch.length <= SNAP_HOLDBACK_SLOT))
			{
				if (g_heldBytes[i] == NULL)
					g_heldBytes[i] = new BYTE[SNAP_HOLDBACK_MAX * SNAP_HOLDBACK_SLOT];
				unsigned int slot = 0;
				while (snap_HeldSlotUsed(i, slot))
					++slot;
				SnapHeldDatagram held;
				held.header = h;
				held.releaseSeq = ch.seq + (unsigned int)clamp<int>(fua_snap_debug_holdbackgap, 1, 64);
				held.slot = slot;
				held.length = ch.length;
				memcpy(g_heldBytes[i] + slot * SNAP_HOLDBACK_SLOT, &g_clientDelta[ch.offset],
					ch.length);
				g_heldDatagrams[i].Push(held);
				++g_heldPackets;
				continue;
			}
			// [Kaori-Chani] Or kept for the chunk delay, the cosmetic events marked for the last.
			if (pHold != NULL)
			{
				snap_HoldChunk(*pHold, h, &g_clientDelta[ch.offset], ch.length);
				bCosSent = bCosEvents && g_ceCmdAppend && (c + 1 == g_chunks.Size());
				++g_chunkDatagrams;
				continue;
			}

			snap_SendDatagram(i, h, &g_clientDelta[ch.offset], ch.length);
			// The cosmetic events share the last chunk's datagram when they fit.
			if (bCosEvents && g_ceCmdAppend && (c + 1 == g_chunks.Size()))
			{
				snap_CosSendEvents(i, false);
				bCosSent = true;
			}
			// Every chunk is flushed, or it would share a datagram with the
			// unreliable traffic after it.
			SERVER_SendClientPacket(i, false);
			++g_chunkDatagrams;
		}
		if (pHold != NULL)
		{
			if (bCosEvents)
				snap_HoldCos(*pHold, bCosSent);
			pHold->bPending = (pHold->headers.Size() > 0) || pHold->bCos;
			if (pHold->bPending)
			{
				++g_chunkHoldsMade;
				g_bChunkHeld = true;
			}
		}
		else if (bCosEvents && (bCosSent == false))
			snap_CosSendEvents(i, true);
		g_chunkFrames += (g_chunks.Size() > 0) ? 1 : 0;

		g_sentBytes += n;
		++g_sentPackets;
		g_freshAccum += LastFresh();
		g_resendAccum += LastResend();
		g_resendByteAccum += LastResendBytes();

		// SNAPCL_TIERS_REPORT, not a literal, or the last tiers read as
		// bands that never send.
		for (unsigned int t = 0; t < SNAPCL_TIERS_REPORT; ++t)
		{
			g_tierAccum[t] += LastTierCount(t);
			g_tierSizeAccum[t] += LastTierSize(t);
		}
		g_resAllowAccum += LastReserveAllowed();
		g_resSpentAccum += LastReserveSpent();
		g_resCappedAccum += LastReserveCapped();
		g_resDrainedAccum += LastReserveDrained();
		g_forcedAccum += LastForced();
		g_cosmeticAccum += LastCosmetic();
		g_deferredAccum += LastDeferred();
		++g_priorityFrames;
	}
	// [Kaori-Chani] After every client's departures, so an id goes back once its leaves are out.
	snap_ReleaseKeptIds(false);
}

void zx::netsnapshot::ClientAcknowledged(unsigned int client, unsigned int seq, unsigned int history)
{
	if (snap_LinkCut())
		return;
	if ((fua_snap_debug_ackdelay > 0) && (client < MAXPLAYERS))
	{
		SnapDelayedAck held;
		held.seq = seq;
		held.history = history;
		// The delay is measured in FRAMES, so it stays on the frame counter.
		held.dueFrame = g_snapFrame + (unsigned int)fua_snap_debug_ackdelay;
		g_delayedAcks[client].Push(held);
		return;
	}

	OnAck(client, seq, history);
}

void zx::netsnapshot::NoteSnapshotQueued(unsigned int client)
{
	if (client < MAXPLAYERS)
		g_snapshotQueued[client] = true;
}

bool zx::netsnapshot::ConsumeSnapshotQueued(unsigned int client)
{
	if (client >= MAXPLAYERS)
		return false;
	const bool had = g_snapshotQueued[client];
	g_snapshotQueued[client] = false;
	return had;
}

void zx::netsnapshot::NoteUnreliablePacket(unsigned int payloadBytes, unsigned int wireBytes,
	bool usedZstd, QWORD launchRaw)
{
	if ((snap_GateOn() == false) || (payloadBytes == 0))
		return;

	g_wirePayloadBytes += payloadBytes;
	g_wireSentBytes += wireBytes;
	g_wireLaunchRaw += launchRaw;
	++g_wirePackets;
	if (usedZstd)
		++g_wireZstdPackets;
	if (wireBytes > g_wirePeak)
		g_wirePeak = wireBytes;
}

// [Kaori-Chani] No gameplay client gets serverinfo without CVAR_MOD, so the server sends this.
CUSTOM_CVAR(Int, fua_snap_nolegacy, 3, CVAR_NOSETBYACS | CVAR_SERVERINFO)
{
	if (NETWORK_GetState() == NETSTATE_SERVER)
		SERVERCOMMANDS_SetCVar(self);
}

int zx::netsnapshot::LegacyLevel()
{
	return fua_snap_nolegacy;
}

bool zx::netsnapshot::PlaysPlayers()
{
	return LegacyLevel() >= SNAPLEGACY_ANIM;
}

void zx::netsnapshot::SendLegacyLevel(unsigned int client)
{
	SERVERCOMMANDS_SetCVar(fua_snap_nolegacy, client, SVCF_ONLYTHISCLIENT);
}




bool zx::netsnapshot::SuppressesLegacyArgs( const AActor *pActor, bool bEveryone )
{
	// A send to one client is the joiner's, which the told set already covers.
	if (bEveryone && (pActor != NULL) && (pActor->NetID > 0) && (pActor->NetID < SNAP_MAXID))
		g_propArgsMarked[pActor->NetID] = 1;
	return SuppressesLegacy(pActor, SNAPLEGACY_EXISTENCE);
}

bool zx::netsnapshot::SuppressesLegacyAlpha( const AActor *pActor, bool bEveryone )
{
	// Only where the snapshot is the alpha's one carrier, and not for the joiner's, as args.
	const bool bSuppressed = SuppressesLegacy(pActor, SNAPLEGACY_EXISTENCE);
	if (bSuppressed && bEveryone && (pActor != NULL) && (pActor->NetID > 0)
		&& (pActor->NetID < SNAP_MAXID))
		g_propAlphaMarked[pActor->NetID] = 1;
	return bSuppressed;
}

bool zx::netsnapshot::SuppressesLegacySprite( const AActor *pActor, bool bEveryone )
{
	// At any level, since a level-2 mirror draws from its state as a level-3 one does.
	if (bEveryone && (pActor != NULL) && (pActor->player == NULL) && (pActor->NetID > 0)
		&& (pActor->NetID < SNAP_MAXID))
		g_propSpriteMarked[pActor->NetID] = 1;
	return SuppressesLegacy(pActor, SNAPLEGACY_EXISTENCE);
}

// [Kaori-Chani] A member's send to everyone, marked on a non-player at any level, since a level-2
// mirror reads its members as a level-3 one does.
static void snap_MarkMember( const AActor *pActor, int member, bool bEveryone )
{
	if (bEveryone && (pActor != NULL) && (pActor->player == NULL) && (pActor->NetID > 0)
		&& (pActor->NetID < SNAP_MAXID))
		g_propMembersMarked[pActor->NetID] |= (BYTE)member;
}

void zx::netsnapshot::NoteMarineSprite( const AActor *pActor, int sprite )
{
	if ((pActor != NULL) && (pActor->NetID > 0) && (pActor->NetID < SNAP_MAXID))
		g_propMarine[pActor->NetID] = (WORD)sprite;
}

bool zx::netsnapshot::SuppressesLegacyMember( const AActor *pActor, int member, bool bEveryone )
{
	snap_MarkMember(pActor, member, bEveryone);
	return SuppressesLegacy(pActor, SNAPLEGACY_EXISTENCE);
}

void zx::netsnapshot::NoteMemberCleared( const AActor *pActor, int member )
{
	if ((pActor != NULL) && (pActor->NetID > 0) && (pActor->NetID < SNAP_MAXID)
		&& ((g_propMembersHeld[pActor->NetID] & member) != 0))
		snap_MarkMember(pActor, member, true);
}

bool zx::netsnapshot::SuppressesLegacyProperty( const AActor *pActor, int property, bool bEveryone )
{
	// [Kaori-Chani] StickHostAlpha rides no props, so it goes at any level for the mirror to hold.
	if (property == APROP_FUA_StickHostAlpha)
		return false;
	// [Kaori-Chani] The six members legacy sends as properties, marked as the special is.
	const int member = (property == APROP_Speed) ? SNAP_PROPSM_SPEED
		: (property == APROP_Friction) ? SNAP_PROPSM_FRICTION
		: (property == APROP_MaxStepHeight) ? SNAP_PROPSM_STEPHEIGHT
		: (property == APROP_MaxDropOffHeight) ? SNAP_PROPSM_DROPHEIGHT
		: (property == APROP_FUA_BounceFactor) ? SNAP_PROPSM_BOUNCE
		: (property == APROP_FUA_WallBounceFactor) ? SNAP_PROPSM_WALLBOUNCE : 0;
	if (member != 0)
		return SuppressesLegacyMember(pActor, member, bEveryone);
	return (property == APROP_Alpha) ? SuppressesLegacyAlpha(pActor, bEveryone)
		: SuppressesLegacy(pActor, SNAPLEGACY_EXISTENCE);
}

void zx::netsnapshot::NoteDeathEntry( AActor *pMissile, FState *pNext )
{
	if ((g_deathEntryAt == NULL) || (pMissile == NULL) || (pMissile->NetID == 0)
		|| (pMissile->NetID >= SNAP_MAXID) || (NETWORK_GetState() != NETSTATE_SERVER))
		return;
	FName burrowEnd[] = { NAME_Burrow, NAME_DeadEnd };
	SnapDeathEntryAt & at = g_deathEntryAt[pMissile->NetID];
	NoteDeath(pMissile, pNext);
	at.pActor = pMissile;
	at.entry = (BYTE)ComputeDeathEntry(pNext == pMissile->FindState(NAME_Death),
		pNext == pMissile->FindState(NAME_Death, NAME_Extreme),
		pNext == pMissile->FindState(NAME_Crash), pNext == pMissile->FindState(2, burrowEnd, true));
}

void zx::netsnapshot::ForgetAlphaMark( const AActor *pActor )
{
	if ((pActor != NULL) && (pActor->NetID > 0) && (pActor->NetID < SNAP_MAXID))
		g_propAlphaMarked[pActor->NetID] = 0;
}

bool zx::netsnapshot::SuppressesLegacy( const AActor *pActor, int updateClass )
{
	// Nothing is suppressed unless deltas are going out, since capturing
	// alone leaves the legacy channel the only one.
	if ((snap_GateOn() == false) || (fua_snap_send == false))
		return false;

	// A routed cosmetic reaches clients as an event, at any level; a legacy
	// command for it would duplicate the client's copy.
	if ((pActor != NULL) && (pActor->NetID == 0) && CosmeticRouted(pActor))
		return true;

	if (fua_snap_nolegacy < updateClass)
		return false;

	if (pActor == NULL)
		return false;

	// No net id means the capture sweep never sees it, so no snapshot record
	// will ever replace what we would be suppressing here.
	// [Kaori-Chani] A map thing each client spawns itself is uncaptured too, but its commands
	// name a net id no client's own copy holds, so stopping them loses nothing.
	if (pActor->NetID == 0)
		return false;

	// A player is local to one client and remote to the rest, which
	// SuppressesLegacyPlayer answers per client.
	if (pActor->player != NULL)
		return false;

	// [MGOOOOOO] A mirror runs neither its class's start nor its switching, so a thing that acts by those keeps its copy at level 3 too.
	if ((updateClass >= SNAPLEGACY_EXISTENCE) && pActor->ActsOnClient())
		return false;

	return true;
}

bool zx::netsnapshot::SuppressesLegacyAnim(const AActor* pActor)
{
	if (SuppressesLegacy(pActor, SNAPLEGACY_ANIM) == false)
		return false;
	// [Doruk-Aksoy] A routed cosmetic (net id 0) counts as carried, its event its one carrier.
	const bool bCarried = (pActor->NetID == 0)
		|| ((g_carriedByNetID != NULL) && (g_carriedByNetID[pActor->NetID] == pActor));
	return ComputeAnimGoesBeforeCarry(fua_snap_nolegacy < SNAPLEGACY_EXISTENCE, bCarried) == false;
}

// Whether a client's periodic MovePlayer for other players is suppressed (level
// 3), counted, the entity record, psprite stream and crouch bits replacing it.

// Client-frames whose legacy MovePlayer sweep was skipped this window.
static QWORD g_legacyPlayerSkips = 0;

bool zx::netsnapshot::SuppressesLegacyPlayer(unsigned int client)
{
	if ((snap_GateOn() == false) || (fua_snap_send == false))
		return false;
	if (fua_snap_nolegacy < 3)
		return false;
	if (client >= MAXPLAYERS)
		return false;
	++g_legacyPlayerSkips;
	return true;
}

QWORD zx::netsnapshot::LegacyPlayerSkips(bool bReset)
{
	const QWORD n = g_legacyPlayerSkips;
	if (bReset)
		g_legacyPlayerSkips = 0;
	return n;
}

bool zx::netsnapshot::TeleportFogs(AActor *pThing, AActor **pFogs)
{
	// Asked of the thing, not of a fog: whether the client can still place its own.
	const bool bServerFogs = SuppressesLegacy(pThing, SNAPLEGACY_MOTION);
	for (unsigned int i = 0; (pFogs != NULL) && (i < 2); ++i)
		ClientEffect(pFogs[i], bServerFogs, SNAPLEGACY_MOTION);
	return bServerFogs;
}

void zx::netsnapshot::NoteTeleport(AActor *pActor, bool bScripted)
{
	if ((pActor == NULL) || (pActor->NetID == 0) || (pActor->NetID >= SNAP_MAXID)
		|| (NETWORK_GetState() != NETSTATE_SERVER) || (snap_GateOn() == false))
		return;
	if (g_teleActor == NULL)
	{
		g_teleActor = new AActor*[SNAP_MAXID];
		g_moveActor = new AActor*[SNAP_MAXID];
		g_moveTic = new int[SNAP_MAXID];
		g_teleported = new BYTE[SNAP_MAXID];
		memset(g_teleActor, 0, SNAP_MAXID * sizeof(AActor*));
		memset(g_moveActor, 0, SNAP_MAXID * sizeof(AActor*));
		memset(g_moveTic, 0, SNAP_MAXID * sizeof(int));
		memset(g_teleported, 0, SNAP_MAXID);
	}
	const unsigned int id = pActor->NetID;
	if (ComputeTeleportSends(bScripted, g_moveActor[id] == pActor, g_moveTic[id], gametic))
		g_teleActor[id] = pActor;
	if (bScripted)
	{
		g_moveActor[id] = pActor;
		g_moveTic[id] = gametic;
	}
}

void zx::netsnapshot::NoteWarp(AActor *pCaller, AActor *pReference, int flags)
{
	if (((flags & zx::warp::kTestOnly) != 0)
		|| (zx::warp::ComputeWarpInterpolation(flags) != zx::warp::kClearPrevious))
		return;
	NoteTeleport(((flags & zx::warp::kMovePtr) != 0) ? pReference : pCaller, true);
}

bool zx::netsnapshot::ClientEffect(AActor *pEffect, bool bSend, int level)
{
	if ((pEffect == NULL) || (NETWORK_GetState() != NETSTATE_SERVER))
		return false;

	// Asked before the id goes, so the answer is exactly where stock's own spawn
	// would have refused this effect.
	if (SuppressesLegacy(pEffect, level) == false)
		return false;

	// Out of the capture sweep, which takes every actor holding an id, and out of
	// the full update, which NETFL_ALLOWCLIENTSPAWN answers for.
	pEffect->NetworkFlags |= NETFL_ALLOWCLIENTSPAWN;
	if (pEffect->NetID != 0)
		pEffect->FreeNetID();
	// Through the stock sender, so a position whole units would move still spawns
	// exactly (ComputeSpawnRoundsPosition) and the id-less form is its choice.
	if (bSend)
		SERVERCOMMANDS_SpawnThing(pEffect);
	return true;
}

// Whether a client's own MoveLocalPlayer and SetLocalPlayerJumpTics give way to
// the local block (level 3), both, since they write one prediction cursor.

bool zx::netsnapshot::SuppressesLegacyLocal(unsigned int client)
{
	if ((snap_GateOn() == false) || (fua_snap_send == false))
		return false;
	if (fua_snap_nolegacy < 3)
		return false;
	if (client >= MAXPLAYERS)
		return false;
	// A spectator is never sent a block, so nothing replaces its commands.
	if (players[client].bSpectating)
		return false;
	return true;
}

// Each client's last sound-table answer on its ack (SNAP_SOUNDIDS_* bits).
namespace zx { namespace netsnapshot {
BYTE g_soundIdsAnswer[MAXPLAYERS];
}} // namespace zx::netsnapshot

void zx::netsnapshot::ClientConnected(unsigned int client)
{
	ServerInit();
	ResetClient(client);
	snap_CosClientReset(client);
	if (snap_CosActive())
	{
		const unsigned int n = (g_cosMarks.CountUsed() > 0) ? snap_CosCountAlive(NULL, NULL, NULL) : 0;
		++g_ceJoins;
		g_ceJoinAlive += n;
		if (n > g_ceJoinWorst)
			g_ceJoinWorst = n;
	}
	if (client < MAXPLAYERS)
	{
		g_delayedAcks[client].Clear();
		g_heldDatagrams[client].Clear();
		g_soundIdsAnswer[client] = 0;	// a previous occupant's answer is not this client's
		// [MGOOOOOO] Nor did this client make what that one's body did.
		for (SnapOwnMade& made : g_ownMade)
		{
			if (made.client == client + 1)
				made.client = 0;
		}
		g_toldViews[client].bAway = false;	// [MGOOOOOO] nor its view
	}
}

void zx::netsnapshot::ClientDisconnected(unsigned int client)
{
	ServerInit();
	ReleaseClient(client);
	snap_CosClientReset(client);
	if (client < MAXPLAYERS)
	{
		g_delayedAcks[client].Clear();
		g_heldDatagrams[client].Clear();
		g_soundIdsAnswer[client] = 0;
	}
}

// Snapshot sounds for entities with a mirror, which runs no action functions,
// culled per client against the engine's rolloff.
// [Kaori-Chani] Unarchived, an A/B switch as fua_snap_soundids is.
CVAR(Bool, fua_snap_soundevents, true, CVAR_NOSETBYACS)

namespace zx { namespace netsnapshot {
unsigned int g_soundSent = 0, g_soundCulled = 0, g_soundPositional = 0;
unsigned int g_soundRoutedPoint = 0;	// NetID-less routed cosmetics, as points
}} // namespace zx::netsnapshot

// Sounds by table index rather than name, to a client whose first N names match
// the server's (a pack loaded before the server's files shifts them).
CVAR(Bool, fua_snap_soundids, true, CVAR_NOSETBYACS)

namespace zx { namespace netsnapshot {
unsigned int	g_soundById = 0, g_soundByName = 0;
// Why a snapshot sound went by name, and sounds never sent at all.
unsigned int	g_soundNameRange = 0, g_soundNameChannel = 0;
unsigned int	g_soundNameOff = 0, g_soundNameUnmatched = 0;
unsigned int	g_soundUnplayable = 0;
}} // namespace zx::netsnapshot

void zx::netsnapshot::SendActorStopSound(AActor *pActor, int channel)
{
	// No state record can carry a stop and a mirror runs no states, so the gate owes a player
	// one; with the gate off stock's own sends stand and this adds nothing.
	if ((NETWORK_GetState() != NETSTATE_SERVER) || (pActor == NULL) || (snap_GateOn() == false))
		return;
	if (pActor->player != NULL)
	{
		SERVERCOMMANDS_StopSound(pActor, channel);
		return;
	}

	// [Kaori-Chani] Another actor's sounds play on a client's mirror once they go as events, and
	// no Deactivate runs there, so its stop goes to each client that holds it.
	if (SoundEventsCarry(pActor) == false)
		return;
	for (unsigned int i = 0; i < MAXPLAYERS; ++i)
	{
		// [MGOOOOOO] Or may yet hold it, as one sent it a ping ago does.
		if (snap_ClientInMap(i) && (Believes(i, pActor->NetID) || EnterInFlight(i, pActor->NetID)))
			SERVERCOMMANDS_StopSound(pActor, channel, i, SVCF_ONLYTHISCLIENT);
	}
}

bool zx::netsnapshot::SoundUnplayable(int soundId, float volume)
{
	// Gate off, stock's own sends, so a silent one still goes out as it always did.
	if (snap_GateOn() == false)
		return false;
	if ((soundId > 0) && (volume > 0.f))
		return false;
	++g_soundUnplayable;
	return true;
}

// This map's table, after its SNDINFO rebuild; ids past its count go by name.
static unsigned int	g_soundTableCount = 0;
static unsigned int	g_soundTableLo = 0, g_soundTableHi = 0;

void zx::netsnapshot::SoundTableHash(unsigned int count, unsigned int& lo, unsigned int& hi)
{
	// FNV-1a 64 over each lowercased name and its terminator.
	QWORD h = 14695981039346656037ull;
	const unsigned int n = (count < S_sfx.Size()) ? count : S_sfx.Size();
	for (unsigned int i = 0; i < n; ++i)
	{
		const char *p = S_sfx[i].name.GetChars();
		do
		{
			h ^= (BYTE)tolower((BYTE)*p);
			h *= 1099511628211ull;
		} while (*p++ != '\0');
	}
	lo = (unsigned int)h;
	hi = (unsigned int)(h >> 32);
}

void zx::netsnapshot::TakeSoundTable()
{
	if (NETWORK_GetState() != NETSTATE_SERVER)
		return;
	// An id travels as a Short; a larger table takes 0, which never matches.
	g_soundTableCount = (S_sfx.Size() < 65536) ? S_sfx.Size() : 0;
	SoundTableHash(g_soundTableCount, g_soundTableLo, g_soundTableHi);
}

void zx::netsnapshot::SendSoundTable(unsigned int client)
{
	// A gate-off server sends the legacy protocol and nothing else.
	if (snap_GateOn() == false)
		return;
	NetCommand command(SVC2_SNAPSOUNDTABLE);
	command.addByte(g_snapMapStamp);
	command.addShort((int)g_soundTableCount);
	command.addLong((SDWORD)g_soundTableLo);
	command.addLong((SDWORD)g_soundTableHi);
	command.sendCommandToOneClient(client);
}

void zx::netsnapshot::ClientSoundIds(unsigned int client, BYTE answer)
{
	if (client < MAXPLAYERS)
		g_soundIdsAnswer[client] = answer;
}

// Whether this client matched this map's table, names until it answers.
static bool snap_ClientTakesSoundIds(unsigned int client)
{
	const BYTE a = g_soundIdsAnswer[client];
	return fua_snap_soundids && ((a & SNAP_SOUNDIDS_MATCH) != 0)
		&& ((a & SNAP_SOUNDIDS_STAMP) == (g_snapMapStamp & SNAP_SOUNDIDS_STAMP));
}

// [Kaori-Chani] Sends SoundActor's or SoundPoint's values with the index for the name, and the
// volume, attenuation and pitch omitted at their defaults.
static void snap_SendSoundId(unsigned int client, const AActor *pActor, bool bPoint,
	int channel, int soundId, float volume, float attenuation, int pitch)
{
	SnapSoundWire snd;
	snd.stamp = g_snapMapStamp;
	snd.bPoint = bPoint;
	// A point drops the loop, as SoundPoint's Byte channel does, which the codec
	// settles for both ends.
	snd.bLoop = ((channel & CHAN_LOOP) != 0);
	snd.x = pActor->x;
	snd.y = pActor->y;
	snd.z = pActor->z;
	// A point carries the NetID too: the client moves the sound onto the mirror
	// once one exists, so it travels with the entity as stock's does.
	snd.netID = (unsigned short)pActor->NetID;
	snd.channel = channel;
	snd.soundId = soundId;
	snd.volume = ComputeSoundVolumeToWire(volume);
	snd.atten = NETWORK_AttenuationFloatToInt(attenuation);
	snd.pitch = pitch;

	BYTE body[SNAP_SOUND_MAX_BYTES];
	const unsigned int bytes = WriteSnapSound(body, ServerMapFrame(), snd);
	NetCommand command(SVC2_SNAPSOUND);
	command.addBuffer(body, bytes);
	if (pActor->NetID == 0)
		command.setUnreliable(true);
	command.sendCommandToOneClient(client);
}

// The codec's attenuation default is the engine's, which a pure unit cannot
// include to check for itself.
typedef char snap_assert_sound_atten[(SNAP_SOUND_ATTEN_NORM == ATTN_INT_NORM) ? 1 : -1];

// Check if the client is in the server and send the records it needs.
bool zx::netsnapshot::snap_ClientInMap(unsigned int client)
 {
	if (SERVER_IsValidClient(client) == false)
		return false;

	const CLIENT_s * pClient = SERVER_GetClient(client);
	return (pClient != NULL) && (pClient->State == CLS_SPAWNED);
}

bool zx::netsnapshot::SoundEventsCarry(const AActor *pActor)
{
	return (pActor != NULL) && ComputeSoundsGoAsEvents(fua_snap_soundevents, pActor->NetID != 0,
		SuppressesLegacyAnim(pActor));
}

// [Kaori-Chani] The last sound BroadcastActorSound took on an actor with a net id, for SoundTaken.
struct SnapSoundTaken
{
	const AActor	*pActor;
	int				channel;
	int				soundId;
	int				tic;
};
static SnapSoundTaken g_soundTaken = { NULL, 0, 0, -1 };

bool zx::netsnapshot::SoundTaken(const AActor *pActor, int channel, int soundId)
{
	const bool bTaken = (g_soundTaken.pActor == pActor) && (g_soundTaken.channel == channel)
		&& (g_soundTaken.soundId == soundId) && (g_soundTaken.tic == gametic);
	g_soundTaken.pActor = NULL;
	return bTaken;
}

bool zx::netsnapshot::BroadcastActorSound(AActor *pActor, int channel, int soundId,
	float volume, float attenuation, bool bSoundOnClient, bool bNoStop, int pitch, float maxDist)
{
	g_soundTaken.pActor = NULL;
	if ((fua_snap_soundevents == false) || (pActor == NULL))
		return false;

	// With no NetID, a routed copy's own action sound is its client copy's,
	// and anything else on it goes as a culled point.
	const bool bNoNetID = (pActor->NetID == 0);
	if (bNoNetID)
	{
		if (CosmeticMutesSound(pActor))
			return true;
		if (CosmeticRouted(pActor) == false)
			return false;
		if (bSoundOnClient == false)
			return true;			// stock tells no client
		++g_soundRoutedPoint;
	}
	// From level 2, where SetThingState and KillThing stop and no client copy plays a state sound.
	else if (SoundEventsCarry(pActor) == false)
		return false;

	const char *pszName = S_GetName(FSoundID(soundId));
	if (pszName == NULL)
		return true;				// nothing sensible to send; do not fall through

	// [Kaori-Chani] A loop on an actor with a net id, registered so a joiner's full update replays
	// it, as A_PlaySound's is; one already there replaces itself.
	const bool bLoop = (bNoNetID == false) && ((channel & CHAN_LOOP) != 0);
	if (bLoop)
		SERVER_UpdateLoopingChannels(pActor, channel, FSoundID(soundId), volume, attenuation,
			false, pitch);
	if (bNoNetID == false)
	{
		g_soundTaken.pActor = pActor;
		g_soundTaken.channel = channel;
		g_soundTaken.soundId = soundId;
		g_soundTaken.tic = gametic;
	}
	// [Kaori-Chani] A one-shot that cut a loop from the registry this tic, which must end the loop
	// on every client: by id whatever the belief, and as a stop where the one-shot is culled.
	const bool bCutsLoop = (bNoNetID == false) && (bLoop == false)
		&& SERVER_LoopCutThisTic(pActor, channel);

	// By id only below the hashed count, and when the channel fits the low
	// byte plus CHAN_LOOP; anything else goes by name as before.
	const bool bIdInRange = (soundId > 0) && ((unsigned int)soundId < g_soundTableCount);
	const bool bChannelFits = ((channel & ~(0xFF | CHAN_LOOP)) == 0);
	const bool bIdFits = bIdInRange && bChannelFits;

	for (unsigned int i = 0; i < MAXPLAYERS; ++i)
	{
		if (snap_ClientInMap(i) == false)
			continue;

		const float dist = (float)snap_EarsDist(i, pActor);	// [MGOOOOOO]
		if (dist < 0.f)
			continue;

		// [Kaori-Chani] A min/max sound is out of earshot past its max distance, where it ends.
		const bool bAudible = (maxDist > 0.f) ? (dist < maxDist)
			: S_IsAudibleAtDistance(FSoundID(soundId), attenuation, dist);
		// [Kaori-Chani] A loop goes out of earshot too, so a client that comes near hears it.
		const bool bCulled = ComputeSoundCulled(bLoop, bAudible);
		if (ComputeCulledSoundStopsLoop(bCulled, bCutsLoop))
			SERVERCOMMANDS_StopSound(pActor, channel & 7, i, SVCF_ONLYTHISCLIENT);
		if (bCulled)
		{
			++g_soundCulled;
			continue;
		}

		++g_soundSent;
		const bool bById = bIdFits && snap_ClientTakesSoundIds(i);
		if (bById)
			++g_soundById;
		else
		{
			++g_soundByName;
			if (bIdInRange == false)
				++g_soundNameRange;
			else if (bChannelFits == false)
				++g_soundNameChannel;
			else if (fua_snap_soundids == false)
				++g_soundNameOff;
			else
				++g_soundNameUnmatched;
		}

		// Positional until the client has believed in the entity for
		// fua_snap_sound_entergrace frames (g_snapFrame, as `enterFrame` is).
		// [Kaori-Chani] A loop goes by id at any age, kept by the client until the mirror enters.
		const unsigned int believedFor = bNoNetID ? 0 : BelievedFrames(i, pActor->NetID, g_snapFrame);
		if ((bNoNetID == false) && ComputeSoundGoesById(bLoop, bCutsLoop,
			Believes(i, pActor->NetID), believedFor, (unsigned int)fua_snap_sound_entergrace))
		{
			if (bById)
				snap_SendSoundId(i, pActor, false, channel, soundId, volume, attenuation, pitch);
			else
				// [Kaori-Chani] Stock's own call carries the no-stop and the pitch, so the fallback
				// does as well, where the index route carries the pitch alone.
				SERVERCOMMANDS_SoundActor(pActor, channel, pszName, volume, attenuation,
					i, SVCF_ONLYTHISCLIENT, bNoStop, pitch);
		}
		else
		{
			++g_soundPositional;
			if (bById)
				snap_SendSoundId(i, pActor, true, channel, soundId, volume, attenuation, pitch);
			else
				// [Kaori-Chani] The stock command's coordinates are LONG, so a 48.16 position
				// is cast as every other engine caller casts it: the raw, truncated to 32 bits.
				SERVERCOMMANDS_SoundPoint((LONG)pActor->x, (LONG)pActor->y, (LONG)pActor->z,
					channel, pszName, volume, attenuation, i, SVCF_ONLYTHISCLIENT, pitch);
		}
	}
	return true;
}

void zx::netsnapshot::MapChanged()
{
	// The level teardown runs everywhere, but this is the server's alone.
	if ( NETWORK_GetState() != NETSTATE_SERVER )
		 return;
	
	// The next map reuses ids without leaves and may take another frame, so a
	// recording holds one map and ends here.
	snap_RecordStop("map changed");

	// [Kaori-Chani] And an fua_snap set during the last map takes effect here.
	snap_GateLatch();

	++g_snapMapStamp;
	g_mapFrameDue = true;
	// [Kaori-Chani] Kept ids go back before the thinkers, none kept again until the next map.
	snap_DropEnds();
	snap_ReleaseKeptIds(true);
	g_idsKeepable = false;
	// An action that threw would have left its actor here; it is not valid now.
	g_pSnapActionSelf = NULL;
	g_pSnapTickSelf = NULL;
	snap_CosEventsReset();
	// A pending one belongs to the map being torn down; the next map's joiners
	// take the count as it stands.
	g_resetSplitDue = 0;
	g_skyboxTableDue = 0;
	g_snapResetCountSent = g_snapResetCount;

	// The branch detector's FState* per NetID, which reused ids would
	// read as branches (9.2).
	BranchReset();
	StraightReset();

	// Same reason: mover slot identity is a thinker pointer, and the teardown
	// frees every thinker on the map.
	MoverReset();
	// [Kaori-Chani] And the property slots and marks, keyed by ids the next map reissues.
	PropForget();

	// Per-client believed sets first, every id in them about to be reused.
	ServerInit();
	ResetAllClients();
	for (unsigned int i = 0; i < MAXPLAYERS; ++i)
	{
		g_delayedAcks[i].Clear();
		g_heldDatagrams[i].Clear();
	}

	// Then the capture side, or an id live on both maps is a dirty record
	// with no classId.
	if (g_snapInitialized)
	{
		memset(g_prevPresent, 0, SNAP_MAXID);
		memset(g_curPresent, 0, SNAP_MAXID);
		memset(g_idleTics, 0, SNAP_MAXID * sizeof(WORD));

	}

	// gametic restarts with the level, so the span since the last capture is
	// not meaningful across the boundary.
	g_lastCaptureTic = -1;
}

static void snap_SendResetEnd()
{
	g_snapResetCountSent = g_snapResetCount;
	SERVERCOMMANDS_DestroyAllSectorMovers();

	// After the destroy, not before: a client applies the count once nothing is left to
	// destroy the records it releases. Gated, so the legacy command's bytes stand alone.
	if (snap_GateOn())
		SERVERCOMMANDS_SnapMapReset(g_snapResetCount);
}

// [Kaori-Chani] Whether a client holds no legacy copy to run a SkyPicker on: level 3, gated.
static bool snap_SkyboxTableGated()
{
	return snap_GateOn() && fua_snap_send && (fua_snap_nolegacy >= SNAPLEGACY_EXISTENCE);
}

// [Kaori-Chani] A plane's skybox as FuaSectorSkybox names it.
static unsigned short snap_SkyboxWireID(ASkyViewpoint *pBox)
{
	return ComputeSkyboxWireID(pBox != NULL,
		(pBox != NULL) && pBox->IsKindOf(RUNTIME_CLASS(AStackPoint)),
		(pBox != NULL) ? pBox->NetID : 0);
}

// [Kaori-Chani] Each sector whose planes name a sky viewpoint, or whose no-skybox bits are set.
static void snap_SendSectorSkyboxes(ULONG ulPlayerExtra, ServerCommandFlags flags)
{
	for (int i = 0; i < numsectors; ++i)
	{
		sector_t &sec = sectors[i];
		// [Doruk-Aksoy] features/portals: each plane's slot as the pointer and bit it replaced.
		const SkyboxPlane ceilingPlane = P_SkyboxPlaneOf(&sec, sector_t::ceiling);
		const SkyboxPlane floorPlane = P_SkyboxPlaneOf(&sec, sector_t::floor);
		const unsigned short ceiling = snap_SkyboxWireID(ceilingPlane.own);
		const unsigned short floor = snap_SkyboxWireID(floorPlane.own);
		const bool noCeiling = ceilingPlane.plain;
		const bool noFloor = floorPlane.plain;
		if (ComputeSectorSkyboxSends(ceiling, floor, noCeiling, noFloor))
			SERVERCOMMANDS_FuaSectorSkybox(&sec, ceiling, floor, noCeiling, noFloor,
				ulPlayerExtra, flags);
	}
}

void zx::netsnapshot::SendSectorSkyboxes(unsigned int client)
{
	if (snap_SkyboxTableGated())
		snap_SendSectorSkyboxes(client, SVCF_ONLYTHISCLIENT);
}

void zx::netsnapshot::ResetEnd()
{
	// [Kaori-Chani] Two tics on, once the reset's new SkyPickers have run their first tic.
	g_skyboxTableDue = gametic + 2;
	++g_snapResetCount;
	// [Kaori-Chani] Nor is what ended before it told of after.
	snap_DropEnds();
	if ((fua_snap_debug_resetsplit > 0) && MoversOn())
	{
		g_resetSplitDue = gametic + fua_snap_debug_resetsplit;
		return;
	}
	// Sent now, it closes a deferred one as well.
	g_resetSplitDue = 0;
	snap_SendResetEnd();
}

// [Kaori-Chani] Ungated, at every level, as the full update sends it to each joiner.
void zx::netsnapshot::SendDefaultSkybox()
{
	SERVERCOMMANDS_SetDefaultSkybox();
}

BYTE zx::netsnapshot::MapStamp()
{
	return g_snapMapStamp;
}

BYTE zx::netsnapshot::MapResetCountSent()
{
	return g_snapResetCountSent;
}

//*****************************************************************************
//	LEGACY MOVER GATE (7.1)

// Latched once a pump, so every legacy mover command follows the SnapMoverGate
// that set it, not a cvar changed mid-tic.
static bool			g_moverGate = false;
static bool			g_moverCaptureWas = false;
static unsigned int	g_moverStopped[SNAPMV_COUNT];
static unsigned int	g_moverStoppedPlanes = 0;
static unsigned int	g_moverResent = 0;
static unsigned int	g_moverTableResets = 0;
// Mover sounds sent, by the command that carried them.
static unsigned int	g_ceilSoundBySector = 0;
static unsigned int	g_ceilSoundLegacy = 0;
static unsigned int	g_platSoundBySector = 0;
static unsigned int	g_platSoundLegacy = 0;
static unsigned int	g_elevSoundBySector = 0;
static unsigned int	g_elevSoundLegacy = 0;
// No legacy counterpart: stock sends no pillar sound command at all.
static unsigned int	g_pillarSoundBySector = 0;

// Deltas going out, as for SuppressesLegacy, at level 3 only.
static bool snap_MoverGateNow()
{
	return MoversOn() && fua_snap_send
		&& (fua_snap_nolegacy >= SNAPLEGACY_EXISTENCE);
}

bool zx::netsnapshot::GateOn()
{
	return snap_GateOn();
}

bool zx::netsnapshot::MoverGate()
{
	return g_moverGate;
}

void zx::netsnapshot::MoverSendDoorSound( sector_t * sec, int choice, bool bCheckSequence )
{
	if (( NETWORK_GetState() != NETSTATE_SERVER ) || ( g_moverGate == false ))
		return;
	SERVERCOMMANDS_DoorSound( sec, choice, bCheckSequence );
}

void zx::netsnapshot::MoverSendPlatSound( sector_t * sec, int platID, int type )
{
	if ( NETWORK_GetState() != NETSTATE_SERVER )
		return;
	// Gate off, stock's own command, so the bytes match. Every site broadcasts, and
	// DPlat::UpdateToClient sends no sound at all.
	if ( g_moverGate )
	{
		SERVERCOMMANDS_MoverSound( sec, SNAPSND_PACK( SNAPSND_PLAT, type ));
		++g_platSoundBySector;
	}
	else
	{
		SERVERCOMMANDS_PlayPlatSound( platID, type );
		++g_platSoundLegacy;
	}
}

void zx::netsnapshot::MoverSendCeilingSound( sector_t * sec, int ceilingID, int silent )
{
	if ( NETWORK_GetState() != NETSTATE_SERVER )
		return;
	// Gate off, stock's own command, so the bytes match. All four sites broadcast.
	if ( g_moverGate )
	{
		SERVERCOMMANDS_MoverSound( sec, SNAPSND_PACK( SNAPSND_CEILING, silent ));
		++g_ceilSoundBySector;
	}
	else
	{
		SERVERCOMMANDS_PlayCeilingSound( ceilingID );
		++g_ceilSoundLegacy;
	}
}

void zx::netsnapshot::MoverSendElevatorSound( sector_t * sec, int elevatorID )
{
	if ( NETWORK_GetState() != NETSTATE_SERVER )
		return;
	// Gate off, stock's own command, so the bytes match. Its one site broadcasts, and
	// DElevator::UpdateToClient sends no sound at all, so a joiner gets none either way.
	if ( g_moverGate )
	{
		SERVERCOMMANDS_MoverSound( sec, SNAPSND_PACK( SNAPSND_ELEVATOR, 0 ));
		++g_elevSoundBySector;
	}
	else
	{
		SERVERCOMMANDS_StartElevatorSound( elevatorID );
		++g_elevSoundLegacy;
	}
}

void zx::netsnapshot::MoverSendPillarSound( sector_t * sec, unsigned int client,
	unsigned int flags )
{
	if (( NETWORK_GetState() != NETSTATE_SERVER ) || ( g_moverGate == false ))
		return;
	// client_DoPillar started this sound itself, so with the gate off there is nothing to
	// send and nothing to match: the recipients are DoPillar's, which this mirrors.
	SERVERCOMMANDS_MoverSound( sec, SNAPSND_PACK( SNAPSND_PILLAR, 0 ),
		client, ServerCommandFlags::FromInt( flags ));
	++g_pillarSoundBySector;
}

void zx::netsnapshot::MoverSoundStats( unsigned int & bySector, unsigned int & legacy,
	bool bReset )
{
	bySector = g_ceilSoundBySector + g_platSoundBySector + g_elevSoundBySector
		+ g_pillarSoundBySector;
	legacy = g_ceilSoundLegacy + g_platSoundLegacy + g_elevSoundLegacy;
	if ( bReset )
	{
		g_ceilSoundBySector = g_ceilSoundLegacy = 0;
		g_platSoundBySector = g_platSoundLegacy = 0;
		g_elevSoundBySector = g_elevSoundLegacy = 0;
		g_pillarSoundBySector = 0;
	}
}

void zx::netsnapshot::MoverSoundStatsByKind( unsigned int * bySector, unsigned int * legacy,
	bool bReset )
{
	bySector[SNAPSND_CEILING] = g_ceilSoundBySector;
	bySector[SNAPSND_PLAT] = g_platSoundBySector;
	bySector[SNAPSND_ELEVATOR] = g_elevSoundBySector;
	bySector[SNAPSND_PILLAR] = g_pillarSoundBySector;
	legacy[SNAPSND_CEILING] = g_ceilSoundLegacy;
	legacy[SNAPSND_PLAT] = g_platSoundLegacy;
	legacy[SNAPSND_ELEVATOR] = g_elevSoundLegacy;
	if ( bReset )
	{
		g_ceilSoundBySector = g_ceilSoundLegacy = 0;
		g_platSoundBySector = g_platSoundLegacy = 0;
		g_elevSoundBySector = g_elevSoundLegacy = 0;
		g_pillarSoundBySector = 0;
	}
}

void zx::netsnapshot::MoverSendFloorSound( sector_t * sec, int floorID, unsigned int client,
	unsigned int flags )
{
	if ( NETWORK_GetState() != NETSTATE_SERVER )
		return;
	// Gate off, stock's send to every client, a join's resend included, so the bytes match.
	if ( g_moverGate )
		SERVERCOMMANDS_FloorSound( sec, client, ServerCommandFlags::FromInt( flags ));
	else
		SERVERCOMMANDS_StartFloorSound( floorID );
}

// A joiner is told the gate as it stands, but only while the snapshot is on: a gate-off
// server owes a joiner nothing, and the pump below sends the off itself, when GateOn has
// already gone false.
void zx::netsnapshot::SendMoverGateTo(unsigned int client)
{
	if (snap_GateOn() == false)
		return;
	SERVERCOMMANDS_SnapMoverGate(g_moverGate, 0, client, SVCF_ONLYTHISCLIENT);
}

bool zx::netsnapshot::MoverServerStops(BYTE cls, bool bPlane)
{
	if ((g_moverGate == false) || (MoverClassTracked(cls) == false))
		return false;
	++g_moverStopped[cls];
	if (bPlane)
		++g_moverStoppedPlanes;
	return true;
}

void zx::netsnapshot::ServerMoverGateStats(unsigned int * stopped, unsigned int & planes,
	unsigned int & resent, unsigned int & tableResets, bool bReset)
{
	memcpy(stopped, g_moverStopped, sizeof(g_moverStopped));
	planes = g_moverStoppedPlanes;
	resent = g_moverResent;
	tableResets = g_moverTableResets;
	if (bReset)
	{
		memset(g_moverStopped, 0, sizeof(g_moverStopped));
		g_moverStoppedPlanes = g_moverResent = g_moverTableResets = 0;
	}
}

static void snap_MoverGatePump()
{
	// Capture stopping clears the table, or its slots stay live with no
	// GONE to come.
	const bool bCapture = MoversOn();
	if (g_moverCaptureWas && (bCapture == false))
	{
		MoverReset();
		ForgetMovers();
		PropForget();
		++g_moverTableResets;
	}
	g_moverCaptureWas = bCapture;

	const bool bGate = snap_MoverGateNow();
	if (bGate == g_moverGate)
		return;
	g_moverGate = bGate;

	// Either way the client drops one side's movers, so every live record
	// goes again, or the re-sent legacy ones are adopted below level 3.
	ForgetMovers();
	if (bGate)
	{
		SERVERCOMMANDS_SnapMoverGate(true, 0);
		return;
	}

	// From the next frame built, then every live tracked mover as legacy,
	// since records have stopped.
	SERVERCOMMANDS_SnapMoverGate(false, (int)(g_snapFrame + 1));
	for (ULONG i = 0; i < MAXPLAYERS; ++i)
	{
		if (SERVER_IsValidClient(i) && (SERVER_GetClient(i)->State == CLS_SPAWNED))
			g_moverResent += SERVER_ResendTrackedMovers(i);
	}
}

//*****************************************************************************
//	ENTRY POINT - called at the end of every SERVER_Tick.

void zx::netsnapshot::ServerBetweenTics()
{
	if (NETWORK_GetState() == NETSTATE_SERVER)
		snap_ReleaseChunkHolds(false);
}

void zx::netsnapshot::ServerTick()
{
	// First, so the rest of this tick acts on the gate as it stands now.
	snap_GateTick();
	// [MGOOOOOO] Detours are noted from level 2 up, where the state commands that told a client of them stop.
	g_bSnapDetourWatch = (NETWORK_GetState() == NETSTATE_SERVER) && snap_GateOn() && fua_snap_send
		&& (fua_snap_nolegacy >= SNAPLEGACY_ANIM);

	// Above the fua_snap test, so turning it off mid-delay cannot strand
	// the send and leave every client's window open.
	if ((g_resetSplitDue != 0) && (gametic >= g_resetSplitDue))
	{
		g_resetSplitDue = 0;
		snap_SendResetEnd();
	}

	// Above it for the same reason: fua_snap off must clear the gate.
	if (NETWORK_GetState() == NETSTATE_SERVER)
		snap_MoverGatePump();

	// [Kaori-Chani] A reset's sector skybox table, to every client, when it falls due.
	if ((g_skyboxTableDue != 0) && (gametic >= g_skyboxTableDue))
	{
		g_skyboxTableDue = 0;
		if ((NETWORK_GetState() == NETSTATE_SERVER) && snap_SkyboxTableGated())
			snap_SendSectorSkyboxes(MAXPLAYERS, 0);
	}

	// [Kaori-Chani] Any datagram a chunk delay still holds goes before this pump's capture.
	if (NETWORK_GetState() == NETSTATE_SERVER)
		snap_ReleaseChunkHolds(true);

	if ((NETWORK_GetState() != NETSTATE_SERVER) || (snap_GateOn() == false))
		return;

	// The wall period since the previous pump, sampled before any work, the
	// catch-up's cause measured directly.
	const tictime_raw_t pumpNow = TIC_GetRawCounter();
	if (g_lastPumpRaw != 0)
	{
		const QWORD gapRaw = (QWORD)(pumpNow - g_lastPumpRaw);
		g_pumpGapSumRaw += gapRaw;
		++g_pumpGapCount;
		if (gapRaw > g_pumpGapWorstRaw)
		{
			g_pumpGapWorstRaw = gapRaw;
			g_pumpGapWorstTics = gametic - g_lastPumpGametic;
		}
	}
	g_lastPumpRaw = pumpNow;
	g_lastPumpGametic = gametic;

	snap_CapturePSprites();

	// The whole snapshot tick, the per-client pass timed inside it and the
	// capture the remainder.
	const tictime_raw_t tickStart = TIC_GetRawCounter();
	const QWORD sendBefore = g_phaseSendRaw;

	snap_Init();
	ServerInit();
	snap_ReleaseDelayedAcks();

	// Before the capture: a slot released this tic must not still be occupied
	// when a thinker at the same address captures into it.
	MoverTick();

	snap_CaptureAndMeasure();

	const QWORD tickRaw = (QWORD)(TIC_GetRawCounter() - tickStart);
	g_phaseTickRaw += tickRaw;
	g_phaseCaptureRaw += tickRaw - (g_phaseSendRaw - sendBefore);
	if (tickRaw > g_phaseWorstRaw)
		g_phaseWorstRaw = tickRaw;
	++g_phaseFrames;

	// After the accumulate, timed from outside, so the cost includes printing.
	const tictime_raw_t repStart = TIC_GetRawCounter();
	snap_MaybeReport();
	const QWORD repRaw = (QWORD)(TIC_GetRawCounter() - repStart);
	if (repRaw > g_reportRaw)
		g_reportRaw = repRaw;

	// One queued line a pump, after the timing, at the level it was queued with.
	snap_DrainOneLine();
}

//*****************************************************************************
//	RECORDING COMMANDS

UNSAFE_CCMD(fua_snap_record)
{
	if (NETWORK_GetState() != NETSTATE_SERVER)
	{
		Printf("fua_snap_record is only available on a server.\n");
		return;
	}
	if (g_recordFile != NULL)
	{
		Printf("Already recording. Use fua_snap_stoprecord first.\n");
		return;
	}
	// Loading a map ends a recording, so one started before a map is up
	// would hold nothing but its header.
	if (gamestate != GS_LEVEL)
	{
		Printf("fua_snap_record: no map is loaded; start the recording once one is.\n");
		return;
	}
	if (argv.argc() < 2)
	{
		Printf("Usage: fua_snap_record <filename>\n");
		return;
	}

	// One folder for every file the module writes, so a recording never lands in
	// whatever directory a server happened to start in.
	const char* pszName = argv[1];
	if (SnapFileNameBad(pszName))
	{
		Printf("fua_snap_record: filename must be a plain name, neither a path nor a device.\n");
		return;
	}

	FString filename = pszName;
	if (filename.IndexOf('.') == -1)
		filename += ".zsnap";
	const FString path = SnapFilePath(filename.GetChars());

	g_recordFile = fopen(path.GetChars(), "wb");
	if (g_recordFile == NULL)
	{
		Printf("fua_snap_record: couldn't open '%s' for writing.\n", path.GetChars());
		return;
	}
	Printf("fua_snap_record: writing %s\n", path.GetChars());

	// File header.
	fwrite("ZSNP", 1, 4, g_recordFile);
	snap_RecordWrite16(ZSNAP_VERSION);
	snap_RecordWrite16(TICRATE);
	snap_RecordWrite32(ZSNAP_FLAG_ZSTD);
	snap_RecordWrite32(0);
	// The frame reads every payload in the file, which holds one map.
	const SnapFrame &frame = ServerMapFrame();
	for (unsigned int k = 0; k < 3; ++k)
		snap_RecordWrite32((DWORD)frame.origin[k]);
	for (unsigned int k = 0; k < 3; ++k)
		fwrite(&frame.width[k], 1, 1, g_recordFile);
	// From v35: the mover index's width, which sizes every envelope in the file.
	fwrite(&frame.indexBytes, 1, 1, g_recordFile);

	g_recordRecords = 0;
	g_recordBytes = ZsnapHeaderBytes(ZSNAP_VERSION);

	// The next capture emits a full baseline, a one-off blip in the
	// window's enters.
	if (g_snapInitialized)
		memset(g_prevPresent, 0, SNAP_MAXID);

	if (snap_GateOn() == false)
		Printf("fua_snap_record: note - fua_snap is OFF; nothing will be captured until it is enabled.\n");

	Printf("fua_snap_record: recording to '%s'.\n", filename.GetChars());
}

UNSAFE_CCMD(fua_snap_stoprecord)
{
	if (g_recordFile == NULL)
	{
		Printf("Not currently recording.\n");
		return;
	}
	snap_RecordStop("stopped by console");
}

//*****************************************************************************
//	EFFECT BITS

// Fails the build if the engine's effect bits move from format.h's.
typedef char snap_AssertEffectBits[
((SNAP_FX_ROCKET == FX_ROCKET)
	&& (SNAP_FX_GRENADE == FX_GRENADE)
	&& (SNAP_FX_RESPAWNINVUL == FX_RESPAWNINVUL)
	&& (SNAP_FX_VISIBILITYPULSE == FX_VISIBILITYPULSE)
	&& (SNAP_FX_VISIBILITYFLICKER == FX_VISIBILITYFLICKER)
	&& (SNAP_FX_FOUNTAINMASK == FX_FOUNTAINMASK)
	&& (SNAP_FX_FOUNTAINSHIFT == FX_FOUNTAINSHIFT)) ? 1 : -1];

//*****************************************************************************
//	PLANE WRITE TRACE
//
// Every plane write from outside a mover thinker, linked sectors' too, by
// sector index (capture.md).
CVAR(Int, fua_csnap_planetrace, 0, CVAR_NOSETBYACS | CVAR_FUA_DEV_MODE)	// -1 all, 0 off

// Report of the sector link graph, taken by the join sector pass.
CVAR(Bool, fua_snap_linkcensus, false, CVAR_NOSETBYACS | CVAR_FUA_DEV_MODE)

// Orders writes within a tic, where two to one sector are the fault.
static unsigned int g_planeWriteSeq = 0;

void zx::netsnapshot::TracePlaneWrite(sector_t * pSec, int plane, const char * pszWho,
	fixed_t before, fixed_t after, const sector_t * pFrom)
{
	// First: shared code calls this, and fua_csnap_planetrace is a client setting.
	if (NETWORK_InClientMode() == false)
		return;

	if (fua_csnap_planetrace == 0)
		return;

	if (pSec == NULL)
		return;
	const int idx = (int)(pSec - sectors);
	if ((fua_csnap_planetrace >= 0) && (idx != (int)fua_csnap_planetrace))
		return;

	// Empty when the write was addressed to this sector rather than propagated.
	char from[32];
	from[0] = '\0';
	if (pFrom != NULL)
		mysnprintf(from, sizeof(from), " from sec %d", (int)(pFrom - sectors));

	const bool bCeil = (plane == sector_t::ceiling);
	const bool bThinker = bCeil ? (pSec->ceilingdata != NULL)
		: (pSec->floordata != NULL);

	// Every write, its delta signed so the propagation reads directly.
	Printf("[plane] #%u sec %d tag %d %s WRITE by %s%s: %d -> %d (delta %d)"
		" | texz+d %d vbo %d %s | thinker %s | tic %d\n",
		++g_planeWriteSeq, idx, tagManager.GetFirstSectorTag(pSec), bCeil ? "ceil" : "floor",
		pszWho, from, (int)before, (int)after, (int)(after - before),
		(int)(pSec->GetPlaneTexZ(plane) + pSec->GetSecPlane(plane).d),
		(int)pSec->vboheight[plane],
		pSec->VBOHeightcheck(plane) ? "VALID" : "stale",
		bThinker ? "live" : "none", gametic);
}

//*****************************************************************************
//	WHOLE-MAP PLANE DUMP
//
// Dumps sector planes by index to diff across machines (capture.md): every
// mover or tagged sector, `all`, or one index and its linked sectors.
DEV_MODE_CCMD(fua_snap_planedump)
{
	if (numsectors <= 0)
	{
		Printf("fua_snap_planedump: no level loaded\n");
		return;
	}

	const bool bAll = (argv.argc() > 1) && (stricmp(argv[1], "all") == 0);
	int only = -1;
	if ((argv.argc() > 1) && (bAll == false))
		only = atoi(argv[1]);

	Printf("fua_snap_planedump: %d sectors, gametic %d, %s\n", numsectors, gametic,
		(NETWORK_GetState() == NETSTATE_SERVER) ? "SERVER" : "client");
	Printf("  idx  tag       floor.d      texz+d   ceil.d  thinker  vbo\n");

	unsigned int shown = 0;
	for (int i = 0; i < numsectors; ++i)
	{
		sector_t * const pSec = &sectors[i];

		if (only >= 0)
		{
			if (i != only)
				continue;
		}
		else if (bAll == false)
		{
			// Movers and tagged sectors, the tag reaching a linked lift's
			// visible sectors.
			// [Kaori-Chani] A sector carries a list of tags here, so "untagged" asks the tag
			// manager, to which a sector tagged 0 and one with no tag at all differ.
			if ((pSec->floordata == NULL) && (pSec->ceilingdata == NULL)
				&& (tagManager.SectorHasTags(pSec) == false))
				continue;
		}

		// vbo is the renderer's cached plane: a server never draws, so it has
		// none, and prints - rather than a value that diffs against clients.
		char vbo[32];
		if (NETWORK_GetState() == NETSTATE_SERVER)
			mysnprintf(vbo, sizeof(vbo), "-");
		else
			mysnprintf(vbo, sizeof(vbo), "%d %s",
				(int)pSec->vboheight[sector_t::floor],
				pSec->VBOHeightcheck(sector_t::floor) ? "VALID" : "stale");
		Printf("  %4d %4d %12d %11d %8d  %-7s  %s\n",
			i, tagManager.GetFirstSectorTag(pSec), (int)pSec->floorplane.d,
			(int)(pSec->GetPlaneTexZ(sector_t::floor) + pSec->floorplane.d),
			(int)pSec->ceilingplane.d,
			(pSec->floordata != NULL) ? "floor"
				: ((pSec->ceilingdata != NULL) ? "ceil" : "-"),
			vbo);
		for (int p = 0; (p < 2) && (pSec->e != NULL); ++p)
		{
			const TArray<line_t *> &mid = p ? pSec->e->Midtex.Ceiling.AttachedLines
				: pSec->e->Midtex.Floor.AttachedLines;
			if (mid.Size() == 0)
				continue;
			Printf("       midtex %s: line %d yoff %d (%u lines)\n",
				p ? "ceil" : "floor", (int)(mid[0] - lines),
				(int)mid[0]->sidedef[0]->GetTextureYOffset(side_t::mid),
				mid.Size());
		}
		++shown;
	}
	// Polyobjects by StartSpot and angle, ahead of the closing line.
	for (int i = 0; i < po_NumPolyobjs; ++i)
	{
		const FPolyObj * const po = &polyobjs[i];
		int actions = 0;
		for (const DPolyAction * a = po->snapActions; a != NULL; a = a->m_SnapNext)
			++actions;
		Printf("  poly %4d %4d %12d %12d %10u  actions %d%s\n", i, po->tag,
			(int)po->StartSpot.x, (int)po->StartSpot.y, (unsigned int)po->angle,
			actions, (po->specialdata != NULL) ? " special" : "");
	}
	// Scrollers and pushers with their control sector, velocity and source.
	{
		TThinkerIterator<DScroller> it;
		DScroller * p;
		while ((p = it.Next()) != NULL)
			if (bAll || p->IsAccelerative() || p->HasControl())
				p->SnapDump();
	}
	{
		TThinkerIterator<DPusher> it;
		DPusher * p;
		while ((p = it.Next()) != NULL)
			if (bAll || p->IsPoint())
				p->SnapDump();
	}
	Printf("fua_snap_planedump: %u sectors shown\n", shown);
}

//*****************************************************************************
//
// [MGOOOOOO] A server's word on whose eyes it culls by for each client, and where they are (netspectatorhears).
DEV_MODE_CCMD(fua_snap_eyes)
{
	static const char* const names[] = { "own", "watched", "told" };
	for (unsigned int i = 0; i < MAXPLAYERS; ++i)
	{
		if ((zx::net::IsServer() == false) || (snap_ClientInMap(i) == false))
			continue;
		const SnapEyesAt eyes = snap_EyesOf(i);
		if ((eyes.pTold == NULL) && (eyes.pActor == NULL))
			continue;
		const double x = (eyes.pTold != NULL) ? eyes.pTold->x : FIXED2DBL(eyes.pActor->x);
		const double y = (eyes.pTold != NULL) ? eyes.pTold->y : FIXED2DBL(eyes.pActor->y);
		Printf("eyes of %u: %s at %.0f %.0f\n", i, names[eyes.whose], x, y);
	}
}

//*****************************************************************************
//
// Prints the mover sound counts and zeroes them, so a window can align the counter with its
// capture: called at fua_netcap_start, the next read covers exactly the captured interval.
DEV_MODE_CCMD(fua_snap_soundcount)
{
	unsigned int bySector[SNAPSND_COUNT] = { 0 }, legacy[SNAPSND_COUNT] = { 0 };
	zx::netsnapshot::MoverSoundStatsByKind(bySector, legacy, true);
	Printf("[snap] mover sounds since the last read: ceiling %u by sector, %u legacy"
		" | plat %u by sector, %u legacy | elevator %u by sector, %u legacy"
		" | pillar %u by sector, none legacy\n",
		bySector[SNAPSND_CEILING], legacy[SNAPSND_CEILING],
		bySector[SNAPSND_PLAT], legacy[SNAPSND_PLAT],
		bySector[SNAPSND_ELEVATOR], legacy[SNAPSND_ELEVATOR],
		bySector[SNAPSND_PILLAR]);
}

//*****************************************************************************
//
// A polyobject the sector check cannot reach: its axes, the actions on its list and whether
// its sound sequence is playing, read the same way on either end.
DEV_MODE_CCMD(fua_snap_polycheck)
{
	if (argv.argc() < 2)
	{
		Printf("usage: fua_snap_polycheck <polyobject number>\n");
		return;
	}

	const int want = atoi(argv[1]);
	FPolyObj * const poly = PO_GetPolyobj(want);
	if (poly == NULL)
	{
		Printf("no polyobject %d\n", want);
		return;
	}

	if (NETWORK_InClientMode())
		Printf("[client] gametic %d, newest server tic %d\n",
			gametic, NewestGameTic());
	else
		Printf("[server] gametic %d\n", gametic);

	Printf("poly %d (tag %d): spot %d,%d angle %u | sequence %s\n",
		want, poly->tag, (int)poly->StartSpot.x, (int)poly->StartSpot.y,
		(unsigned int)poly->angle,
		(SN_CheckSequence(poly) != NULL) ? "playing" : "none");

	unsigned int n = 0;
	for (DPolyAction * a = poly->snapActions; a != NULL; a = a->m_SnapNext)
	{
		Printf("  action %s: gen %d, seen %d, legacy %d, blocked %d\n",
			a->GetClass()->TypeName.GetChars(), (int)a->m_SnapGen,
			a->m_SnapSeen ? 1 : 0, a->m_SnapLegacy ? 1 : 0, a->m_SnapBlocked ? 1 : 0);
		++n;
	}
	if (n == 0)
		Printf("  no actions on its list\n");
}

//*****************************************************************************
//
DEV_MODE_CCMD(fua_snap_sectorcheck)
{
	if (argv.argc() < 2)
	{
		Printf("usage: fua_snap_sectorcheck <tag>\n");
		return;
	}
	const int tag = atoi(argv[1]);
	int secnum = -1;
	unsigned int found = 0;

	if (NETWORK_InClientMode())
		Printf("[client] gametic %d, newest server tic %d\n",
			gametic, NewestGameTic());
	else
		Printf("[server] gametic %d\n", gametic);
	// [Kaori-Chani] A sector holds a list of tags rather than one, so P_FindSectorFromTag's walk
	// is the tag manager's iterator here, as cl_main.cpp's colour and light commands walk it.
	FSectorTagIterator sectorsWithTag(tag);
	while ((secnum = sectorsWithTag.Next()) >= 0)
	{
		++found;
		// NOT const: TObjPtr's conversion to a raw pointer is non-const, so a
		// const sector cannot yield its floordata at all.
		sector_t * const pSec = &sectors[secnum];
		Printf("sector %d (tag %d): floor.d %d, ceiling.d %d\n",
			secnum, tag, (int)pSec->floorplane.d, (int)pSec->ceilingplane.d);
		// A mover's sound, readable without a sound device: the node exists whenever the
		// sequence was started, so an absent one is a sound that never played.
		Printf("  sequence: floor %s, ceiling %s\n",
			(SN_CheckSequence(pSec, CHAN_FLOOR) != NULL) ? "playing" : "none",
			(SN_CheckSequence(pSec, CHAN_CEILING) != NULL) ? "playing" : "none");

		DSectorEffect * const pFloor = pSec->floordata;
		DSectorEffect * const pCeil = pSec->ceilingdata;
		for (unsigned int k = 0; k < 2; ++k)
		{
			DSectorEffect * const p = (k == 0) ? pFloor : pCeil;
			if (p == NULL)
				continue;
			Printf("  %s: %s\n", (k == 0) ? "floordata" : "ceilingdata",
				p->GetClass()->TypeName.GetChars());
			if (p->IsKindOf(RUNTIME_CLASS(DPlat)))
			{
				DPlat * const pl = static_cast<DPlat *>(p);
				// The cycle position, uninitialized on a client's legacy-made
				// plat (a count in the millions is that, not a phase).
				Printf("    status %d count %d wait %d low %d high %d\n",
					(int)pl->GetStatus(), pl->GetCount(), pl->GetWait(),
					(int)pl->GetLow(), (int)pl->GetHigh());
			}
			if (p->IsKindOf(RUNTIME_CLASS(DDoor)))
			{
				DDoor * const dr = static_cast<DDoor *>(p);
				// Direction 0 is the wait itself, so a window polls for it before placing
				// a drop; countdown is the tics of that wait still to run.
				Printf("    direction %d countdown %d wait %d\n",
					dr->GetDirection(), dr->GetTopCountdown(), dr->GetTopWait());
			}
		}
	}
	if (found == 0)
		Printf("no sector with tag %d\n", tag);
}

//*****************************************************************************
//	MOVER CAPTURE
//
// The capture compares before it bumps a slot's seq, leaving out the plane,
// which rides every record (design doc 7.1).

// `seq` only ever increases and does double duty: the dirty test, and the
// generation that makes slot reuse safe.
namespace {
struct SnapMoverSlot
{
	const void *	owner;		// thinker identity; NULL = free
	WORD			seq;
	unsigned int	index;		// sector index, or polyobjs[] index for SNAPMV_POLY
	BYTE			cls;		// Mover*
	BYTE			flags;		// SNAPMVF_*
	BYTE			gen;		// instance generation, for the envelope
	BYTE			cut;		// planes a takeover narrowed off this GONE
	int				goneTic;	// gametic the GONE flag was set, 0 = live
	unsigned int	goneFrame;	// g_moverFrame at that capture; the sweep's clock
	// One slot is one class, `cls` selecting the body each capture compares.
	union
	{
		SnapMoverPlat		plat;
		SnapMoverCeiling	ceiling;
		SnapMoverFloor		floor;
		SnapMoverDoor		door;
		SnapMoverElevator	elevator;
		SnapMoverPillar		pillar;
	} body;
	// SNAPMV_POLY's body is g_moverPolyBody[index]: one slot per polyobject, and
	// 11 entries would grow every slot tenfold.
};
}

// SNAPMV_MAXSLOTS is in capture.h; the per-client pass sizes arrays from it.

// The backstop, in frames, on a gone slot waiting only for clients that never
// acked, which fua_snap_debug_ackdelay must stay well below.
#define SNAPMV_GONE_HOLD_FRAMES	(SNAPCL_MAX_PENDING * 2)

static SnapMoverSlot	g_moverSlots[SNAPMV_MAXSLOTS];
static unsigned int		g_moverSlotsUsed = 0;	// high-water mark, walked to
static unsigned int		g_moverSlotsFull = 0;	// captures refused, no slot
static unsigned int		g_moverCaptures = 0;	// samples taken this window
static unsigned int		g_moverBumps = 0;		// of those, ones that changed
static unsigned int		g_moverBlocked = 0;		// of those, ones with SNAPMVF_BLOCKED
// Gone slots a live mover took over, by recycled address or plane alone, and
// `disowned`, a recycled address on another plane.
static unsigned int		g_moverRecycled = 0;
static unsigned int		g_moverRecycledPlane = 0;
static unsigned int		g_moverDisowned = 0;
// Gone slots a takeover released at once, and those it narrowed to the planes
// the new mover does not cover.
static unsigned int		g_moverRetired = 0;
static unsigned int		g_moverNarrowed = 0;
// A disowned slot's owner, matching no thinker, so only the sweep finds it.
static const char		s_moverDisowned = 0;
// The sweep's clock: one per MoverTick, i.e. per frame, not per gametic.
static unsigned int		g_moverFrame = 0;
// Gone slots released with a client unacked: `unstarted` by the backstop, and
// `pressure` taken for a live mover from a full table.
static unsigned int		g_moverSweptUnstarted = 0;
static unsigned int		g_moverSweptPressure = 0;
// Gone slots a started client held past the old backstop (until acked or gone).
static unsigned int		g_moverHeldPast = 0;
static unsigned int		g_moverHeldLongest = 0;	// frames, over the window
// [Kaori-Chani] Gone slots a broadcast plane write folded into, sent again with its height (B.43).
static unsigned int		g_moverFolded = 0;

// SNAPMV_POLY bodies by polyobject index, zeroed on growth and at a map change.
static TArray<SnapMoverPoly>	g_moverPolyBody;
// Polyobject slots a live capture reclaimed, and entries left out over cap.
static unsigned int		g_moverPolyReclaimed = 0;
static unsigned int		g_moverPolyOverCap = 0;
// Entries each polyobject's last capture left out, so a drop counts once.
static TArray<BYTE>		g_moverPolyOverLast;
// A perpetual rotator's period between re-emitted records, each polyobject on
// its own phase.
#define SNAPMV_POLY_RESYNC_TICS	175
static TArray<int>		g_moverPolyResyncTic;
static unsigned int		g_moverPolyResyncs = 0;

// Mover capture on the server, archived and on, under fua_snap.
CVAR(Bool, fua_snap_movers, true, CVAR_ARCHIVE | CVAR_NOSETBYACS)

// One generation counter for every slot, skipping 0, which means none.
static BYTE				g_moverGen = 0;

static BYTE snap_NextMoverGen()
{
	if (++g_moverGen == 0)
		g_moverGen = 1;
	return g_moverGen;
}

BYTE zx::netsnapshot::NewMoverGen()
{
	return snap_NextMoverGen();
}

// Hands a gone slot to a new live mover, carrying its seq over (so the new
// record supersedes the pending GONE) but not its generation.
static SnapMoverSlot * snap_MoverReclaim(SnapMoverSlot & sl, const void * pOwner)
{
	const WORD keep = sl.seq;
	memset(&sl, 0, sizeof(sl));
	sl.seq = keep;
	sl.owner = pOwner;
	sl.gen = snap_NextMoverGen();
	return &sl;
}

// The planes a slot's record still speaks for.
static BYTE snap_SlotPlanes(const SnapMoverSlot & sl)
{
	return (BYTE)(MoverPlanes(sl.cls) & ~sl.cut);
}

// Whether an in-map client has yet to ack gone slot i, and whether one of
// those has ever acked anything.
static bool snap_GoneBehind(unsigned int i, bool & bStarted)
{
	bool bBehind = false;
	bStarted = false;
	for (unsigned int c = 0; c < MAXPLAYERS; ++c)
	{
		if (snap_ClientInMap(c)
			&& (MoverAcked(c, i, g_moverSlots[i].seq) == false))
		{
			bBehind = true;
			if (StreamStarted(c))
			{
				bStarted = true;
				break;
			}
		}
	}
	return bBehind;
}

// [MGOOOOOO] A mover the full table has no slot for, or whose end gave its slot up unsent, rides no record, so its planes go by the old commands: once a second while it lives, and where it ended.
static void snap_MoverTellPlanes(BYTE cls, unsigned int index, bool bGone)
{
	static int s_toldTic = -1;
	static unsigned int s_toldIndex = 0;
	const BYTE planes = MoverPlanes(cls);
	if ((MoverGate() == false) || (planes == 0) || (index >= (unsigned int)numsectors))
		return;
	if (bGone == false)
	{
		// [MGOOOOOO] A mover is captured as its tic starts and as it ends, one after the other.
		if ((((gametic + index) % TICRATE) != 0) || ((s_toldTic == gametic) && (s_toldIndex == index)))
			return;
		s_toldTic = gametic;
		s_toldIndex = index;
	}
	if (planes & SNAPMV_PLANE_FLOOR)
		SERVERCOMMANDS_SetSectorFloorPlane(index);
	if (planes & SNAPMV_PLANE_CEILING)
		SERVERCOMMANDS_SetSectorCeilingPlane(index);
}

// The slot for a thinker pointer (not a sector), a live capture landing on a
// gone slot being a recycled address and so a different mover.
static SnapMoverSlot * snap_MoverSlotFor(const void * pOwner, bool bAllocate,
	BYTE cls, unsigned int index)
{
	unsigned int free = SNAPMV_MAXSLOTS;
	unsigned int own = SNAPMV_MAXSLOTS;
	for (unsigned int i = 0; i < g_moverSlotsUsed; ++i)
	{
		SnapMoverSlot & sl = g_moverSlots[i];
		if (sl.owner == pOwner)
		{
			// A gone capture keeps its own slot, but a live one here is a
			// recycled thinker address.
			if ((bAllocate == false) || (sl.goneTic == 0))
				return &sl;
			// A polyobject owns its slot for the map, so it is reclaimed in
			// place, its seq carrying over past the GONE.
			if (cls == SNAPMV_POLY)
			{
				++g_moverPolyReclaimed;
				return snap_MoverReclaim(sl, pOwner);
			}
			own = i;
			continue;
		}
		if ((sl.owner == NULL) && (free == SNAPMV_MAXSLOTS))
			free = i;
	}
	if (bAllocate == false)
		return NULL;

	// Takeover by plane set (7.1): the first covered predecessor is reclaimed,
	// others retired, and one with a plane this leaves narrowed.
	const BYTE planes = MoverPlanes(cls);
	SnapMoverSlot * pReclaim = NULL;
	if (own != SNAPMV_MAXSLOTS)
	{
		SnapMoverSlot & sl = g_moverSlots[own];
		const BYTE held = snap_SlotPlanes(sl);
		if ((sl.index == index) && (planes != 0) && ((held & planes) != 0)
			&& ((held & ~planes) == 0))
		{
			pReclaim = &sl;
			++g_moverRecycled;
		}
	}
	for (unsigned int i = 0; i < g_moverSlotsUsed; ++i)
	{
		SnapMoverSlot & sl = g_moverSlots[i];
		if ((&sl == pReclaim) || (sl.owner == NULL) || (sl.goneTic == 0)
			|| (sl.index != index))
			continue;
		const BYTE held = snap_SlotPlanes(sl);
		if ((held & planes) == 0)
			continue;
		if (held & ~planes)
		{
			sl.cut |= (BYTE)(held & planes);
			++g_moverNarrowed;
		}
		else if (pReclaim == NULL)
		{
			pReclaim = &sl;
			++g_moverRecycledPlane;
		}
		else
		{
			if (i == own)
				own = SNAPMV_MAXSLOTS;
			sl.owner = NULL;
			sl.goneTic = 0;
			++g_moverRetired;
		}
	}

	// A recycled address not reclaimed keeps its GONE for the planes it still
	// holds: disowned to the sweep, which re-sends it and releases it on the acks.
	if ((own != SNAPMV_MAXSLOTS) && (pReclaim != &g_moverSlots[own]))
	{
		g_moverSlots[own].owner = &s_moverDisowned;
		++g_moverDisowned;
	}
	if (pReclaim != NULL)
		return snap_MoverReclaim(*pReclaim, pOwner);

	if ((free == SNAPMV_MAXSLOTS) && (g_moverSlotsUsed < SNAPMV_MAXSLOTS))
		free = g_moverSlotsUsed++;
	// A full table: the oldest gone slot goes, so a client slow to ack can
	// cost itself a record but never cost every client a live mover.
	if (free == SNAPMV_MAXSLOTS)
	{
		unsigned int oldestAge = 0;
		for (unsigned int i = 0; i < g_moverSlotsUsed; ++i)
		{
			const SnapMoverSlot & sl = g_moverSlots[i];
			if ((sl.owner == NULL) || (sl.goneTic == 0))
				continue;
			const unsigned int age = g_moverFrame - sl.goneFrame;
			if ((free == SNAPMV_MAXSLOTS) || (age > oldestAge))
			{
				free = i;
				oldestAge = age;
			}
		}
		// Only one a started client still owes counts: an ack can land after
		// this pump's sweep, and a client that never started holds nothing.
		bool bStarted = false;
		if ((free != SNAPMV_MAXSLOTS) && snap_GoneBehind(free, bStarted) && bStarted)
		{
			++g_moverSweptPressure;
			snap_MoverTellPlanes(g_moverSlots[free].cls, g_moverSlots[free].index, true);
		}
	}
	if (free == SNAPMV_MAXSLOTS)
	{
		++g_moverSlotsFull;
		return NULL;
	}
	SnapMoverSlot & sl = g_moverSlots[free];
	// NOT reset: restarting it would let a client's stale value for the
	// previous occupant suppress the new one's record.
	const WORD keep = sl.seq;
	memset(&sl, 0, sizeof(sl));
	sl.seq = keep;
	sl.owner = pOwner;
	sl.gen = snap_NextMoverGen();
	return &sl;
}

// Releases a gone slot once every started, in-map client has acked its GONE,
// clients that never acked falling to the backstop (design doc 7.1).
static void snap_MoverSweepGone()
{
	for (unsigned int i = 0; i < g_moverSlotsUsed; ++i)
	{
		SnapMoverSlot & sl = g_moverSlots[i];
		if ((sl.owner == NULL) || (sl.goneTic == 0))
			continue;

		bool bStartedBehind = false;
		const bool bBehind = snap_GoneBehind(i, bStartedBehind);
		const unsigned int age = g_moverFrame - sl.goneFrame;
		if (bStartedBehind)
		{
			if ((age >= SNAPMV_GONE_HOLD_FRAMES) && (age > g_moverHeldLongest))
				g_moverHeldLongest = age;
			continue;
		}
		if (bBehind)
		{
			if (age < SNAPMV_GONE_HOLD_FRAMES)
				continue;
			++g_moverSweptUnstarted;
		}
		else if (age >= SNAPMV_GONE_HOLD_FRAMES)
			++g_moverHeldPast;
		sl.owner = NULL;
		sl.goneTic = 0;
	}
}

// Once per pump, which is what makes g_moverFrame a frame count; capture is
// driven by the thinkers.
void zx::netsnapshot::MoverTick()
{
	++g_moverFrame;
	snap_MoverSweepGone();
}

// The capture's gate, shared with the door sound so the two cannot drift.
// fua_snap too: records only ride snapshot frames and only the snapshot tick
// sweeps, so a capture without it fills slots nothing ever releases.
bool zx::netsnapshot::MoversOn()
{
	return fua_snap_movers && snap_GateOn() && (NETWORK_GetState() == NETSTATE_SERVER);
}

// The half every class shares, the seq and gone bookkeeping; `bAllocate` false
// finds an existing slot only, as a GONE does.
static SnapMoverSlot * snap_MoverBegin(const void * pOwner, BYTE cls,
	unsigned int index, bool bBlocked, bool bGone, BYTE & flags, bool bAllocate = true)
{
	if (MoversOn() == false)
		return NULL;

	SnapMoverSlot * pSlot = snap_MoverSlotFor(pOwner, bAllocate && (bGone == false),
		cls, index);
	if (pSlot == NULL)
	{
		snap_MoverTellPlanes(cls, index, bGone);
		return NULL;			// gone and never captured, or the table is full
	}
	++g_moverCaptures;

	flags = (BYTE)((bBlocked ? SNAPMVF_BLOCKED : 0)
		| (bGone ? SNAPMVF_GONE : 0));

	// Counted, so a server that never blocks and a flag that never reaches the
	// wire read differently from a log.
	if (bBlocked)
		++g_moverBlocked;

	return pSlot;
}

static void snap_MoverCommit(SnapMoverSlot * pSlot, BYTE cls, unsigned int index,
	BYTE flags, bool bGone, bool bChanged)
{
	pSlot->cls = cls;
	pSlot->index = index;
	pSlot->flags = flags;
	if (bGone)
	{
		pSlot->goneTic = (gametic != 0) ? gametic : 1;
		pSlot->goneFrame = g_moverFrame;
	}

	if (bChanged)
	{
		// Wraps at 65,536 per slot, and the test is equality, so a wrap costs
		// one suppressed record.
		++pSlot->seq;
		if (pSlot->seq == 0)
			pSlot->seq = 1;		// 0 is "this client has been sent nothing"
		++g_moverBumps;
	}
}

// [Kaori-Chani] The height a slot's record carries for one of its planes, NULL for a plane it has
// none for.
static fixed_t * snap_SlotPlaneD(SnapMoverSlot & sl, BYTE plane)
{
	const bool bFloor = (plane == SNAPMV_PLANE_FLOOR);
	switch (sl.cls)
	{
	case SNAPMV_PLAT:		return bFloor ? &sl.body.plat.planeD : NULL;
	case SNAPMV_FLOOR:		return bFloor ? &sl.body.floor.planeD : NULL;
	case SNAPMV_CEILING:	return bFloor ? NULL : &sl.body.ceiling.planeD;
	case SNAPMV_DOOR:		return bFloor ? NULL : &sl.body.door.planeD;
	case SNAPMV_ELEVATOR:
		return bFloor ? &sl.body.elevator.floorPlaneD : &sl.body.elevator.ceilingPlaneD;
	case SNAPMV_PILLAR:
		return bFloor ? &sl.body.pillar.floorPlaneD : &sl.body.pillar.ceilingPlaneD;
	default:				return NULL;
	}
}

void zx::netsnapshot::FoldPlaneWrite(unsigned int sector, bool bCeiling, unsigned int playerExtra,
	unsigned int flags)
{
	// [Kaori-Chani] A write some client isn't sent leaves the GONE as it is.
	if ((playerExtra != MAXPLAYERS) || (flags != 0))
		return;
	if ((MoversOn() == false) || (sector >= (unsigned int)numsectors))
		return;
	const BYTE plane = bCeiling ? SNAPMV_PLANE_CEILING : SNAPMV_PLANE_FLOOR;
	const fixed_t d = bCeiling ? sectors[sector].ceilingplane.d : sectors[sector].floorplane.d;
	for (unsigned int i = 0; i < g_moverSlotsUsed; ++i)
	{
		SnapMoverSlot & sl = g_moverSlots[i];
		fixed_t * const pD = (sl.owner != NULL) ? snap_SlotPlaneD(sl, plane) : NULL;
		if ((pD == NULL) || (ComputeWriteFoldsGone(sl.goneTic != 0, sl.index, snap_SlotPlanes(sl),
			sector, plane, *pD, d) == false))
			continue;
		*pD = d;
		// [Kaori-Chani] A new seq, so a client that acked the old GONE is sent this one.
		if (++sl.seq == 0)
			sl.seq = 1;
		++g_moverFolded;
	}
}

void zx::netsnapshot::MoverFoldStats(unsigned int & folded, bool bReset)
{
	folded = g_moverFolded;
	if (bReset)
		g_moverFolded = 0;
}

void zx::netsnapshot::MoverCapturePlat(const void * pOwner, unsigned int index,
	const SnapMoverPlat & s, bool bBlocked, bool bGone)
{
	BYTE flags = 0;
	SnapMoverSlot * pSlot = snap_MoverBegin(pOwner, SNAPMV_PLAT, index,
		bBlocked, bGone, flags);
	if (pSlot == NULL)
		return;

	// Everything but the plane and m_Count is compared, flags included,
	// and both ride the record.
	SnapMoverPlat cmp = pSlot->body.plat;
	cmp.planeD = s.planeD;
	cmp.count = s.count;
	const bool bChanged = (pSlot->cls != SNAPMV_PLAT)
		|| (pSlot->index != index)
		|| (pSlot->flags != flags)
		|| (memcmp(&cmp, &s, sizeof(cmp)) != 0);

	pSlot->body.plat = s;
	snap_MoverCommit(pSlot, SNAPMV_PLAT, index, flags, bGone, bChanged);
}

// DFloor's compare leaves out the plane and the reset, pause and step
// countdowns, which still ride the record.
void zx::netsnapshot::MoverCaptureFloor(const void * pOwner, unsigned int index,
	const SnapMoverFloor & s, bool bStair, bool bBlocked, bool bGone)
{
	BYTE flags = 0;
	SnapMoverSlot * pSlot = snap_MoverBegin(pOwner, SNAPMV_FLOOR, index,
		bBlocked, bGone, flags);
	if (pSlot == NULL)
		return;
	if (bStair)
		flags |= SNAPMVF_STAIR;

	SnapMoverFloor cmp = pSlot->body.floor;
	cmp.planeD = s.planeD;
	cmp.resetCount = s.resetCount;
	cmp.pauseTime = s.pauseTime;
	cmp.stepTime = s.stepTime;
	const bool bChanged = (pSlot->cls != SNAPMV_FLOOR)
		|| (pSlot->index != index)
		|| (pSlot->flags != flags)
		|| (memcmp(&cmp, &s, sizeof(cmp)) != 0);

	pSlot->body.floor = s;
	snap_MoverCommit(pSlot, SNAPMV_FLOOR, index, flags, bGone, bChanged);
}

// DCeiling has no wait, so the plane is the only phase and the only exclusion.
// m_Speed IS compared: a crusher changes it at every reversal and again when it
// meets an obstruction, which is a transition the client must be told about.
void zx::netsnapshot::MoverCaptureCeiling(const void * pOwner, unsigned int index,
	const SnapMoverCeiling & s, bool bBlocked, bool bGone)
{
	BYTE flags = 0;
	SnapMoverSlot * pSlot = snap_MoverBegin(pOwner, SNAPMV_CEILING, index,
		bBlocked, bGone, flags);
	if (pSlot == NULL)
		return;

	SnapMoverCeiling cmp = pSlot->body.ceiling;
	cmp.planeD = s.planeD;
	const bool bChanged = (pSlot->cls != SNAPMV_CEILING)
		|| (pSlot->index != index)
		|| (pSlot->flags != flags)
		|| (memcmp(&cmp, &s, sizeof(cmp)) != 0);

	pSlot->body.ceiling = s;
	snap_MoverCommit(pSlot, SNAPMV_CEILING, index, flags, bGone, bChanged);
}

// DDoor excludes the plane, its wait countdown, and botDist and oldFloorDist,
// which Tick recomputes on both machines every tic a floor moves under the door;
// all four still ride the record. topWait is compared: the countdown reloads from it.
void zx::netsnapshot::MoverCaptureDoor(const void * pOwner, unsigned int index,
	const SnapMoverDoor & s, bool bBlocked, bool bGone)
{
	BYTE flags = 0;
	SnapMoverSlot * pSlot = snap_MoverBegin(pOwner, SNAPMV_DOOR, index,
		bBlocked, bGone, flags);
	if (pSlot == NULL)
		return;

	SnapMoverDoor cmp = pSlot->body.door;
	cmp.planeD = s.planeD;
	cmp.topCountdown = s.topCountdown;
	cmp.botDist = s.botDist;
	cmp.oldFloorDist = s.oldFloorDist;
	const bool bChanged = (pSlot->cls != SNAPMV_DOOR)
		|| (pSlot->index != index)
		|| (pSlot->flags != flags)
		|| (memcmp(&cmp, &s, sizeof(cmp)) != 0);

	pSlot->body.door = s;
	snap_MoverCommit(pSlot, SNAPMV_DOOR, index, flags, bGone, bChanged);
}

// DElevator excludes both planes; everything else is constant over its life
// except the flags, so it records at creation, a block or unblock, and GONE.
void zx::netsnapshot::MoverCaptureElevator(const void * pOwner, unsigned int index,
	const SnapMoverElevator & s, bool bBlocked, bool bGone)
{
	BYTE flags = 0;
	SnapMoverSlot * pSlot = snap_MoverBegin(pOwner, SNAPMV_ELEVATOR, index,
		bBlocked, bGone, flags);
	if (pSlot == NULL)
		return;

	SnapMoverElevator cmp = pSlot->body.elevator;
	cmp.floorPlaneD = s.floorPlaneD;
	cmp.ceilingPlaneD = s.ceilingPlaneD;
	const bool bChanged = (pSlot->cls != SNAPMV_ELEVATOR)
		|| (pSlot->index != index)
		|| (pSlot->flags != flags)
		|| (memcmp(&cmp, &s, sizeof(cmp)) != 0);

	pSlot->body.elevator = s;
	snap_MoverCommit(pSlot, SNAPMV_ELEVATOR, index, flags, bGone, bChanged);
}

// As the elevator, `blocked` compared so a change of stalled plane records.
void zx::netsnapshot::MoverCapturePillar(const void * pOwner, unsigned int index,
	const SnapMoverPillar & s, bool bGone)
{
	BYTE flags = 0;
	SnapMoverSlot * pSlot = snap_MoverBegin(pOwner, SNAPMV_PILLAR, index,
		s.blocked != 0, bGone, flags);
	if (pSlot == NULL)
		return;

	SnapMoverPillar cmp = pSlot->body.pillar;
	cmp.floorPlaneD = s.floorPlaneD;
	cmp.ceilingPlaneD = s.ceilingPlaneD;
	const bool bChanged = (pSlot->cls != SNAPMV_PILLAR)
		|| (pSlot->index != index)
		|| (pSlot->flags != flags)
		|| (memcmp(&cmp, &s, sizeof(cmp)) != 0);

	pSlot->body.pillar = s;
	snap_MoverCommit(pSlot, SNAPMV_PILLAR, index, flags, bGone, bChanged);
}

// A polyobject is blocked while any entry is and gone with none; `bAllocate`
// false, for a destroy's capture, never takes a slot or revives a gone one.
void zx::netsnapshot::MoverCapturePoly(const void * pOwner, unsigned int index,
	const SnapMoverPoly & s, unsigned int overCap, bool bAllocate)
{
	bool bBlocked = false;
	for (unsigned int i = 0; i < s.count; ++i)
	{
		if (s.e[i].kind & SNAPPO_BLOCKED)
			bBlocked = true;
	}
	const bool bGone = (s.count == 0);

	BYTE flags = 0;
	SnapMoverSlot * pSlot = snap_MoverBegin(pOwner, SNAPMV_POLY, index,
		bBlocked, bGone, flags, bAllocate);
	if ((pSlot == NULL) || ((bAllocate == false) && (bGone == false)
		&& (pSlot->goneTic != 0)))
		return;

	if (index >= g_moverPolyBody.Size())
	{
		const unsigned int old = g_moverPolyBody.Size();
		g_moverPolyBody.Resize(index + 1);
		memset(&g_moverPolyBody[old], 0,
			(index + 1 - old) * sizeof(SnapMoverPoly));
		g_moverPolyOverLast.Resize(index + 1);
		memset(&g_moverPolyOverLast[old], 0, index + 1 - old);
		g_moverPolyResyncTic.Resize(index + 1);
		for (unsigned int i = old; i <= index; ++i)
			g_moverPolyResyncTic[i] = -1;
	}
	SnapMoverPoly & body = g_moverPolyBody[index];

	// New drops only: every action captures twice a tic.
	BYTE & overLast = g_moverPolyOverLast[index];
	if (overCap > overLast)
		g_moverPolyOverCap += overCap - overLast;
	overLast = (BYTE)overCap;

	// memcpy, so the padding the compare reads is the capture's zeroes.
	SnapMoverPoly was, now;
	memcpy(&was, &body, sizeof(was));
	memcpy(&now, &s, sizeof(now));
	ComputePolyCompareKey(was);
	ComputePolyCompareKey(now);
	bool bChanged = (pSlot->cls != SNAPMV_POLY)
		|| (pSlot->index != index)
		|| (pSlot->flags != flags)
		|| (memcmp(&was, &now, sizeof(was)) != 0);

	// The resync: a live slot with a perpetual rotation entry, once a period.
	if ((bGone == false) && (bChanged == false)
		&& (((gametic + index * 37) % SNAPMV_POLY_RESYNC_TICS) == 0)
		&& (g_moverPolyResyncTic[index] != gametic))
	{
		for (unsigned int i = 0; i < s.count; ++i)
		{
			if (((s.e[i].kind & SNAPPO_TYPEMASK) == SNAPPO_ROTATE)
				&& (s.e[i].dist == -1))
			{
				bChanged = true;
				g_moverPolyResyncTic[index] = gametic;
				++g_moverPolyResyncs;
				break;
			}
		}
	}

	memcpy(&body, &s, sizeof(body));
	snap_MoverCommit(pSlot, SNAPMV_POLY, index, flags, bGone, bChanged);
}

void zx::netsnapshot::MoverPolyStats(unsigned int & reclaimed, unsigned int & overCap,
	unsigned int & resyncs, bool bReset)
{
	reclaimed = g_moverPolyReclaimed;
	overCap = g_moverPolyOverCap;
	resyncs = g_moverPolyResyncs;
	if (bReset)
		g_moverPolyReclaimed = g_moverPolyOverCap = g_moverPolyResyncs = 0;
}

// Dropped at a map change: slot identity is a pointer, and a surviving slot
// would be matched by whatever allocation lands at that address.
void zx::netsnapshot::MoverReset()
{
	memset(g_moverSlots, 0, sizeof(g_moverSlots));
	g_moverSlotsUsed = 0;
	g_moverPolyBody.Clear();
	g_moverPolyOverLast.Clear();
	g_moverPolyResyncTic.Clear();
}

unsigned int zx::netsnapshot::MoverSlotCount()
{
	return g_moverSlotsUsed;
}

bool zx::netsnapshot::MoverSlotRead(unsigned int slot, BYTE & cls, BYTE & flags,
	unsigned int & index, BYTE & gen, WORD & seq, BYTE * pBody, unsigned int & bodyBytes)
{
	if (slot >= g_moverSlotsUsed)
		return false;
	const SnapMoverSlot & sl = g_moverSlots[slot];
	if (sl.owner == NULL)
		return false;
	cls = sl.cls;
	flags = sl.flags;
	if (sl.cut & SNAPMV_PLANE_FLOOR)
		flags |= SNAPMVF_NOFLOOR;
	if (sl.cut & SNAPMV_PLANE_CEILING)
		flags |= SNAPMVF_NOCEILING;
	index = sl.index;
	gen = sl.gen;
	seq = sl.seq;
	if (sl.cls == SNAPMV_POLY)
	{
		if (sl.index >= g_moverPolyBody.Size())
			return false;
		bodyBytes = WriteMoverPoly(pBody, ServerMapFrame(), g_moverPolyBody[sl.index]);
		return true;
	}
	bodyBytes = MoverBodyBytes(sl.cls, sl.flags);
	if (bodyBytes == 0)
		return false;			// a class this build cannot serialise
	if (sl.cls == SNAPMV_PLAT)
		WriteMoverPlat(pBody, sl.body.plat);
	else if (sl.cls == SNAPMV_CEILING)
		WriteMoverCeiling(pBody, sl.body.ceiling);
	else if (sl.cls == SNAPMV_FLOOR)
		WriteMoverFloor(pBody, sl.body.floor,
			(sl.flags & SNAPMVF_STAIR) != 0);
	else if (sl.cls == SNAPMV_DOOR)
		WriteMoverDoor(pBody, sl.body.door);
	else if (sl.cls == SNAPMV_ELEVATOR)
		WriteMoverElevator(pBody, sl.body.elevator);
	else if (sl.cls == SNAPMV_PILLAR)
		WriteMoverPillar(pBody, sl.body.pillar);
	return true;
}

// `bumps` close to `captures` would mean the plane is compared (DPlat captures
// twice a tic, halving its baseline).
void zx::netsnapshot::MoverCaptureStats(unsigned int & live, unsigned int & captures,
	unsigned int & bumps, unsigned int & full, unsigned int & blocked,
	unsigned int & recycled, unsigned int & recycledPlane,
	unsigned int & disowned, unsigned int & retired, unsigned int & narrowed,
	unsigned int & sweptUnstarted, unsigned int & sweptPressure,
	unsigned int & heldPast, unsigned int & heldLongest, unsigned int & heldNow,
	bool bReset)
{
	live = 0;
	heldNow = 0;
	for (unsigned int i = 0; i < g_moverSlotsUsed; ++i)
	{
		const SnapMoverSlot & sl = g_moverSlots[i];
		if (sl.owner == NULL)
			continue;
		if (sl.goneTic == 0)
			++live;
		else if ((g_moverFrame - sl.goneFrame) >= SNAPMV_GONE_HOLD_FRAMES)
			++heldNow;
	}
	captures = g_moverCaptures;
	bumps = g_moverBumps;
	full = g_moverSlotsFull;
	blocked = g_moverBlocked;
	recycled = g_moverRecycled;
	recycledPlane = g_moverRecycledPlane;
	disowned = g_moverDisowned;
	retired = g_moverRetired;
	narrowed = g_moverNarrowed;
	sweptUnstarted = g_moverSweptUnstarted;
	sweptPressure = g_moverSweptPressure;
	heldPast = g_moverHeldPast;
	heldLongest = g_moverHeldLongest;
	if (bReset)
	{
		g_moverCaptures = g_moverBumps = g_moverSlotsFull = g_moverBlocked = 0;
		g_moverRecycled = g_moverRecycledPlane = g_moverDisowned = 0;
		g_moverRetired = g_moverNarrowed = 0;
		g_moverSweptUnstarted = g_moverSweptPressure = 0;
		g_moverHeldPast = g_moverHeldLongest = 0;
	}
}

//*****************************************************************************

