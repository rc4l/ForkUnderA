// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: ghostactor.cpp
//
// Description: The render shim for the snapshot ghost table: mirror
// actors, local animation, smoothing, the render cull, near-tier collision,
// hiding the legacy copies, cosmetic event copies, mirror spawns, the client
// report and the fua_csnap_ghostinfo command. See ghostactor.h.
//
//-----------------------------------------------------------------------------

#include <stdio.h>
#include <string.h>
#include <math.h>
#include <climits>	// [Doruk-Aksoy] INT_MAX, the end of a stay that never does
#include <cstdint>	// [Doruk-Aksoy] int64_t, a lap's 16.16 duration
#include <algorithm>	// [Kaori-Chani] std::remove_if, for the early calls a later one drops
#include <functional>
#include <map>	// [Kaori-Chani] the kept model texts
#include <string>
#include <utility>
#include <vector>


#include "doomdef.h"
#include "doomstat.h"
#include "actor.h"
#include "r_data/renderstyle.h"
#include "r_data/sprites.h"	// sprite names for fua_csnap_ghostinfo
#include "r_state.h"
#include "d_player.h"
#include "d_event.h"	// [Kaori-Chani] BT_ATTACK, which a psprite record tells
#include "p_local.h"
#include "po_man.h"	// [Kaori-Chani] FPolyObj, whose moves walk a cached trace again
#include "statnums.h"
#include "c_cvars.h"
#include "c_dispatch.h"
#include "c_console.h"
#include "i_system.h"
#include "r_utility.h"	// [Kaori-Chani] r_NoInterpolate, which forces the frac to 1
#include "i_tictime.h"
#include "p_effect.h"	// [Kaori-Chani] P_RegisterEffectActor, for the mirrors
#include "features/net-snapshot/computation/heldactor_compute.h"	// [Doruk-Aksoy] held actors
#include "features/framephase/framephase.h"	// [Kaori-Chani] the phase names telemetry totals
#include "features/handoff/gamethread.h"	// [Kaori-Chani] TakeBackFill, a take-back's fill
#include "features/telemetry/telemetry.h"	// [Kaori-Chani] the ghost frame's zones and counts
#include "network.h"
#include "cl_main.h"		// CLIENT_MoveThing, for the real player actors
#include "m_random.h"		// [Kaori-Chani] FRandom::StaticDrawMark, for a setter that drew
#include "tables.h"
#include "tarray.h"
#include "zstring.h"
#include "s_sound.h"	// the respawn sound a mirrored item makes at its ghost
#include "a_pickups.h"	// AInventory::DoRespawn, for the same
#include "r_renderer.h"	// [Kaori-Chani] StateChanged, for a hidden copy's lights
#include "g_level.h"	// [Kaori-Chani] level.DefaultSkybox, which a mirror never takes itself ([Doruk-Aksoy] now features/portals' slot 0)
#include "features/portals/portals.h"	// [Doruk-Aksoy] the default skybox and sector skyboxes
#include "g_shared/a_sharedglobal.h"	// [Kaori-Chani] ASkyViewpoint, the default's class
#include "g_shared/a_artifacts.h"	// [Kaori-Chani] APowerSpeed, whose trail a mirror leaves
#include "features/actormaterials/actormaterials.h"	// a mirror's material
#include "features/reverse-gravity/reversegravity.h"	// [MGOOOOOO] a player mirror's reversed gravity and a hanging player's feet
#include "features/net-snapshot/format.h"
#include "features/net-snapshot/entities.h"
#include "features/net-snapshot/apply.h"
#include "features/net-snapshot/ghostactor.h"
#include "features/net-snapshot/viewpoints.h"	// [Kaori-Chani] GatherViews
#include "features/net-snapshot/movers.h"
#include "features/net-snapshot/polyobj.h"
#include "features/net-snapshot/computation/anim_compute.h"
#include "features/net-snapshot/computation/detour_compute.h"	// [Doruk-Aksoy] a zero-tic detour's mirror walk
#include "features/net-snapshot/computation/mirrorcheck_compute.h"	// [Doruk-Aksoy] a mirror's range and sight checks
#include "features/net-snapshot/computation/skybox_compute.h"	// [Kaori-Chani] the kept planes
#include "features/net-snapshot/computation/modeltext_compute.h"	// [Kaori-Chani] the kept models
#include "features/net-snapshot/computation/mover_compute.h"
#include "features/net-snapshot/computation/sample_compute.h"
#include "features/net-snapshot/computation/flags_compute.h"
#include "features/net-snapshot/computation/statecode_compute.h"	// [Doruk-Aksoy] frames by DeHackEd number
#include "features/net-snapshot/computation/clientscript_compute.h"	// [Doruk-Aksoy] ComputeMirrorEntryRun
#include "features/actor-sync/actorsync.h"	// [Doruk-Aksoy] a mirror's synced keys
#include "features/client-setup/clientsetup.h"	// [Doruk-Aksoy] a new mirror's ClientSetup walk
#include "features/net-snapshot/computation/toldrender_compute.h"	// [Kaori-Chani] told looks
#include "features/net-snapshot/computation/uvreapply_compute.h"	// [Kaori-Chani] its writes' log
#include "d_dehacked.h"	// [Doruk-Aksoy] DEH_FrameByNumber
#include "features/net-snapshot/capture.h"	// [Kaori-Chani] ReadFlagWords, the words' one reader
#include "features/net-snapshot/computation/smooth_compute.h"
#include "features/net-snapshot/computation/replay_compute.h"	// [Kaori-Chani] ComputeCensusAdd
#include "features/net-snapshot/computation/wall_compute.h"
#include "features/blockmap-filter/cellarrays.h"
#include "features/net-snapshot/computation/turn_compute.h"
#include "features/net-snapshot/computation/boxplane_compute.h"	// [Kaori-Chani] the box's planes
#include "features/net-snapshot/computation/segtime_compute.h"	// [Kaori-Chani] the parts' times
#include "features/net-snapshot/computation/rest_compute.h"	// [Kaori-Chani] mirrors at rest
#include "features/net-snapshot/computation/freeze_compute.h"	// [Kaori-Chani] frozen tics
#include "features/net-snapshot/computation/drawntic_compute.h"	// [Kaori-Chani] the tic drawn
#include "features/net-snapshot/computation/stand_compute.h"	// [Kaori-Chani] standing players
#include "features/net-snapshot/computation/missilerun_compute.h"	// [Kaori-Chani] flights
#include "features/net-snapshot/computation/ended_compute.h"	// [Kaori-Chani] an actor's end
#include "features/net-snapshot/computation/entryage_compute.h"	// [Kaori-Chani] a head's second
#include "features/net-snapshot/computation/watchplay_compute.h"	// [Kaori-Chani] who is watched
#include "features/net-snapshot/computation/shownlog_compute.h"	// [Kaori-Chani] frames shown
#include "features/net-snapshot/computation/legacy_compute.h"	// [rc4l] who plays a new actor's sounds
#include "features/net-snapshot/computation/lead_compute.h"	// [Kaori-Chani] players a tic on
#include "features/net-snapshot/lead.h"
#include "features/net-snapshot/missilelog.h"
#include "features/plane-impact/computation/planeimpact_compute.h"	// [Kaori-Chani] plane stops
#include "features/decorate-uzdoom/computation/spritelook_compute.h"	// [Kaori-Chani] blend flags
#include "features/thru-bits/computation/thrubits_compute.h"	// [Kaori-Chani] a projectile's stop
#include "features/testmobjz/computation/testmobjz_compute.h"	// [Kaori-Chani] its clip height
#include "deathmatch.h"	// [Kaori-Chani] the game mode, for shoot-through-allies
#include "m_bbox.h"	// [Kaori-Chani] FBoundingBox, a swept path's box
#include "team.h"
#include "gamemode.h"
#include "p_acs.h"	// [Kaori-Chani] ACS_IsCalledFromScript
#include "features/net-snapshot/computation/follow_compute.h"	// [Doruk-Aksoy] a hidden legacy copy's life
#include "features/net-snapshot/computation/earlycall_compute.h"	// [Kaori-Chani] early calls
#include "features/net-snapshot/computation/shot_compute.h"	// [Kaori-Chani] the [snap] shots line
#include "features/net-snapshot/computation/missileprobe_compute.h"	// [Kaori-Chani] the probe
#include "features/net-snapshot/computation/trail_compute.h"	// [Kaori-Chani] fast trails
#include "features/sound-overlap/computation/sound_overlap_compute.h"	// [Kaori-Chani] kept loops
#include "features/net-snapshot/computation/sound_compute.h"	// [Kaori-Chani] a quiet miss
#include "features/net-snapshot/capture.h"
#include "features/net-snapshot/record.h"
#include "features/net-snapshot/selftest.h"
#include "features/actor-refs/computation/actorrefs_compute.h"	// [Doruk-Aksoy] ComputeGivenTid
#include "features/actor-refs/computation/actorindex_compute.h"	// [Doruk-Aksoy] ComputeIndexOnMirror
#include "features/subtic/subtic.h"	// [Doruk-Aksoy] SetActorCarry, a record set's carry
#include "features/net-snapshot/computation/subticwire_compute.h"	// [Doruk-Aksoy] told phase, carry and timing values
#include "networkshared.h"	// BYTESTREAM_s, for SVC2_SNAPCOSMETIC
#include "network/servercommands.h"	// [MGOOOOOO] EndedState
#include "r_data/r_translate.h"	// TRANSLATION, for SVC2_SNAPCOSMETIC

using namespace zx::netsnapshot;

static void cos_RunEntryScripts(AActor* pCopy, FState* pState);

// Master enable for ghost mirroring; GhostsFromNetwork turns it on.
// [Doruk-Aksoy] An engine flag, since a player turning it off only dropped the mirrors until the next snapshot (fua_csnap_remake drops them once).
static bool g_ghostsOn = false;

// Presentation settings the mirror applies on this client's behalf.
EXTERN_CVAR(Int, cl_rockettrails)
EXTERN_CVAR(Bool, fua_csnap_nolocalsound)
EXTERN_CVAR(Int, fua_csnap_missile_extrap)
EXTERN_CVAR(Bool, fua_snap_debug_jumplog)
EXTERN_CVAR(Bool, nomonsterinterpolation)
EXTERN_CVAR(Bool, cl_capfps)

static void ghost_ForgetPsprites();

// Set by the network path when live snapshot traffic is arriving, so
// ghosts appear without the player having to enable anything.
void zx::netsnapshot::GhostsFromNetwork(bool active)
{
	// [Kaori-Chani] With no snapshots, MovePlayer tells the buttons.
	if (active == false)
		ghost_ForgetPsprites();
	if (active && (g_ghostsOn == false))
		g_ghostsOn = true;
	else if ((active == false) && g_ghostsOn)
	{
		g_ghostsOn = false;
		GhostClearAll();
	}
}

bool zx::netsnapshot::GhostsOn()
{
	return g_ghostsOn;
}

//*****************************************************************************
//	MIRROR ACTOR TABLE

struct GhostShadow
{
	FState * state;
	int		tics;
	bool	valid;
};

static GhostShadow * g_shadow = NULL;

// The state index the wire last reported, so the census scores once per
// server animation change.
static WORD * g_shadowLastState = NULL;

// The drawn sprite and frame last written to the .csnap, so CSNAP_MIRROR
// fires only on a change.
static DWORD * g_recLastDrawn = NULL;

// The gametic each ghost was last scored, bucketing a score by its own gap.
static int* g_shadowLastTic = NULL;

static TObjPtr<AActor>* g_mirror = NULL;

// An entity's properties as the server last sent them, by NetID: held rather than applied
// and forgotten, so a mirror made later is built with them.
static TMap<unsigned int, SnapProps> g_ghostProps;
// [Kaori-Chani] And each id's user-variable words as last told, packed as they travel.
static TMap<unsigned int, TArray<BYTE> > g_ghostWords;
// [Doruk-Aksoy] features/subtic: and each id's timing values as last told, packed as they travel.
static TMap<unsigned int, TArray<BYTE> > g_ghostTiming;
// [Kaori-Chani] A mirror's write of a user variable, kept to go again over a later told set: by
// its re-run where it has one, else by the value it wrote.
struct UvRun
{
	UvRerunFn fn;
	const void* pWhat;
	int index;
	unsigned int offset;
	unsigned int bytes;
	BYTE value[8];
};
// [Kaori-Chani] An id's user words: the tic of those kept, the tic of those on its mirror, whether
// a set waited for its clock, and the mirror's writes since, logged by tic (uvreapply_compute).
struct UvMirror
{
	SnapUvLog log;
	UvRun runs[SNAP_UV_LOG_MAX];
	bool bKept;
	int keptTic;
	bool bTold;
	int toldTic;
	bool bWaited;
	UvMirror() { memset(this, 0, sizeof(*this)); }
};
static TMap<unsigned int, UvMirror> g_uvMirrors;
// [Kaori-Chani] Since the map began: writes logged, writes left to the told words, those kept by
// value and of them those that drew, sets applied, held for the clock and older ones passed over.
static unsigned int g_uvLogged = 0, g_uvSkipped = 0, g_uvValueRuns = 0, g_uvDrew = 0;
static unsigned int g_uvApplied = 0, g_uvHeld = 0;
// [Kaori-Chani] And the writes the sets' replays ran again or put back, and replays a full log cut.
static unsigned int g_uvRerun = 0, g_uvByValue = 0, g_uvShort = 0;
// [Kaori-Chani] Up while a replay runs a mirror's writes again, neither logged nor skipped then.
static bool g_uvReplaying = false;
// [Kaori-Chani] The draws' mark as the running setter started (MarkMirrorUserWrite).
static DWORD g_uvMark = 0;
static unsigned int g_propsToMirror = 0, g_propsHeld = 0;
// [Kaori-Chani] Each id's told exact alpha, ExactAlphaOf's, for the render word's HeldAlpha.
static WORD g_ghostAlpha[SNAP_MAXID];
// [Kaori-Chani] Each id's told copied sprite, drawn while the pose is in the qstate it names.
// [MGOOOOOO] Or a player's kept look (SNAP_STATE_KEPT), drawn while its state keeps its picture.
namespace {
struct SnapGhostSprite
{
	WORD	sprite;
	BYTE	frame;
	BYTE	held;
	WORD	state;
	bool	bNew;	// [MGOOOOOO] told since its mirror was last drawn
};
}
static SnapGhostSprite g_ghostSprite[SNAP_MAXID];
// [Doruk-Aksoy] Whether a mirror wears its told sprite, which its state's picture replaces once it is told no more.
static BYTE g_toldWorn[SNAP_MAXID];
enum { SNAP_WORN_NOT, SNAP_WORN_EXACT, SNAP_WORN_KEPT };
// [MGOOOOOO] That look as it was told, the parts it doesn't wear at 0xFFFF and 0xFF, the state it was worn in as it came, and, for one that came while its actor was held, as a pose does, the newest game tic it was still held on.
namespace {
struct SnapWornLook
{
	WORD	sprite;
	BYTE	frame;
	bool	bInHold;
	WORD	state;
	WORD	heldTic;
};
}
static SnapWornLook g_worn[SNAP_MAXID];
// [MGOOOOOO] The mirror whose frame is drawn, the state its record names and the kept look its actor had there, for a set to that state to put on before it walks on, pActor NULL for none.
static struct { const AActor* pActor; const FState* pState; StateLook look; } g_keptAt;
// [Doruk-Aksoy] features/actor-hold: whether each mirror was held when last drawn.
static BYTE g_wasHeld[SNAP_MAXID];
// [Kaori-Chani] Each id's told scripted-marine sprite override, 0 for none.
static WORD g_ghostMarine[SNAP_MAXID];
// [MGOOOOOO] The players whose ghost this client holds without a mirror, themselves or one it watches through, whose told look goes with the ghost all the same.
static bool g_unmirrored[MAXPLAYERS + 1];
// [MGOOOOOO] The class each id was last drawn as by a mirror on this map, 0 for none, by which a legacy copy that comes after it left is known.
static WORD g_drawnClass[SNAP_MAXID];
// [MGOOOOOO] The skin's sprite of each body its player has left, by net id.
static TMap<unsigned int, WORD> g_bodySkins;
// [Kaori-Chani] A blend-flagged mirror's looks as last shown, its next tic's starts, the roll and
// scale told and not yet shown, and the yaw, pitch and alpha held for this tic.
namespace {
struct GhostShown
{
	const AActor *	pMirror;
	angle_t			angle, roll, heldRoll, ticAngle;
	fixed_t			pitch, scaleX, scaleY, alpha, heldScaleX, heldScaleY, ticPitch, ticAlpha;
	int				startTic, looksTic;
	bool			rollHeld, scaleHeld;
	// [Kaori-Chani] Its told looks by tic, the tic it shows and the last, the newest record and
	// alpha taken into them, and whether this tic's looks reached a moved alpha (netinterplooks).
	SnapToldLooks	told;
	int				looksAt, looksWas, syncTic;
	fixed_t			syncAlpha;
	bool			bLooksAt, alphaMoved;
};
}
static TMap<unsigned int, GhostShown> g_shown;
// [Kaori-Chani] The g_shown lookups and the states animation advances entered since the last ghost
// frame, for its ghost/ counts.
static unsigned int g_shownLookups = 0, g_walkSteps = 0;

// [Kaori-Chani] id's shown looks, NULL for none, the lookup counted.
static GhostShown * ghost_ShownOf(unsigned int id)
{
	++g_shownLookups;
	return g_shown.CheckKey(id);
}

// [Kaori-Chani] Who sets a mirror's attached lights (SetMirrorLights), none until attach-light
// installs it.
static zx::netsnapshot::MirrorLightsFn g_mirrorLights = NULL;

void zx::netsnapshot::SetMirrorLights(MirrorLightsFn lights)
{
	g_mirrorLights = lights;
}

// [Doruk-Aksoy] Who gives an actor its server index (SetMirrorIndex), none until actor-refs installs it.
static zx::netsnapshot::MirrorIndexFn g_mirrorIndex = NULL;

void zx::netsnapshot::SetMirrorIndex(MirrorIndexFn take)
{
	g_mirrorIndex = take;
}

// [Kaori-Chani] A told name tag, set only where its text moved since each set allocates, a told
// tag of no text being none, and else the class's.
static void ghost_TakeTag(AActor * pMirror, const SnapProps & props)
{
	if ((props.flags3 & SNAP_PROPS3_TAG) == 0)
	{
		pMirror->SetExt(&ZxActorExt::Tag, pMirror->GetDefault()->Ext().Tag);
		return;
	}
	char tag[SNAP_PROPS_TAG_MAX + 1];
	memcpy(tag, props.tag, props.tagLen);
	tag[props.tagLen] = '\0';
	const FString * const pHeld = pMirror->Ext().Tag;
	if ((pHeld == NULL) ? (tag[0] != '\0') : (strcmp(pHeld->GetChars(), tag) != 0))
		pMirror->SetTag(tag);
}

// [Kaori-Chani] The members a set tells onto a mirror, a fixed_t from its raw, the bounce factors
// into the actor's own (#669).
static void ghost_TakeMembers(AActor * pMirror, const SnapProps & props)
{
	const BYTE set = props.memberSet;
	if (set & SNAP_PROPSM_SPEED)
		pMirror->Speed = (fixed_t)(long long)props.members[0];
	if (set & SNAP_PROPSM_FRICTION)
		pMirror->Friction = (fixed_t)(long long)props.members[1];
	if (set & SNAP_PROPSM_STEPHEIGHT)
		pMirror->MaxStepHeight = (fixed_t)(long long)props.members[2];
	if (set & SNAP_PROPSM_DROPHEIGHT)
		pMirror->MaxDropOffHeight = (fixed_t)(long long)props.members[3];
	if (set & SNAP_PROPSM_SPECIAL)
		pMirror->special = props.members[4];
	if (set & SNAP_PROPSM_REACTION)
		pMirror->reactiontime = props.members[5];
	if (set & SNAP_PROPSM_BOUNCE)
		pMirror->SetExt(&ZxActorExt::bouncefactor, fixed_t::FromRaw(props.members[6]));
	if (set & SNAP_PROPSM_WALLBOUNCE)
		pMirror->SetExt(&ZxActorExt::wallbouncefactor, fixed_t::FromRaw(props.members[7]));
}

// [Kaori-Chani] The user-variable words an id was last told onto its mirror, each one they leave
// out back at the class's, as a mirror of a class whose words props carry never steps its own.
static void ghost_TakeUserVars(AActor * pMirror, unsigned int id)
{
	unsigned int first = 0, words = 0;
	if (UserVarWords(pMirror->GetClass(), first, words) == false)
		return;
	BYTE * const pTo = (BYTE *)pMirror + first;
	memcpy(pTo, (const BYTE *)pMirror->GetDefault() + first, 4 * words);
	const TArray<BYTE> * const pTold = g_ghostWords.CheckKey(id);
	for (unsigned int t = 0; (pTold != NULL) && (6 * t + 6 <= pTold->Size()); ++t)
	{
		const unsigned int at = Read16(&(*pTold)[6 * t]);
		const DWORD v = Read32(&(*pTold)[6 * t + 2]);
		if (at < words)
			memcpy(pTo + 4 * at, &v, 4);
	}
}

// [Kaori-Chani] Whether PropsMoved's word names a flag of the set's flags byte `byte` (0 to 3).
static inline bool ghost_PropMoved(DWORD moved, unsigned int flag, unsigned int byte)
{
	return (moved & ((DWORD)flag << (8 * byte))) != 0;
}

// [Kaori-Chani] A props set's roll or scale onto a flagged mirror's told looks, dated by the newest
// snapshot's tic, which brought it (netinterplooks).
static void ghost_TellProps(GhostShown& shown, unsigned int field, angle_t roll, fixed_t scaleX,
	fixed_t scaleY)
{
	SnapToldLook told = {};
	told.tic = NewestGameTic();
	told.mask = field;
	told.roll = (DWORD)roll;
	told.scaleX = scaleX;
	told.scaleY = scaleY;
	ComputeLooksTell(shown.told, told);
}

// [MGOOOOOO] What says whose a thing is and what passes it, and its arguments, the class's where not told: onto its mirror and, below level 3, onto the hidden copy that shots and bodies meet and scripts ask there, which no legacy command tells.
static void ghost_ApplyKinTo(AActor * pActor, const SnapProps & props, DWORD moved)
{
	const AActor * const pDef = pActor->GetDefault();
	if (ghost_PropMoved(moved, SNAP_PROPS_ARGS, 0))
		for (unsigned int a = 0; a < SNAP_PROPS_ARG_COUNT; ++a)
			pActor->args[a] = ((props.argSet & (1u << a)) != 0) ? props.args[a] : pDef->args[a];
	// [Kaori-Chani] A non-player's team and friend player, the class's where not told.
	if (ghost_PropMoved(moved, SNAP_PROPS2_TEAM, 1))
		pActor->SetExt(&ZxActorExt::DesignatedTeam,
			(props.flags2 & SNAP_PROPS2_TEAM) ? (int)props.team : pDef->Ext().DesignatedTeam);
	if (ghost_PropMoved(moved, SNAP_PROPS2_FRIEND, 1))
		pActor->FriendPlayer = (props.flags2 & SNAP_PROPS2_FRIEND) ? props.friendPlayer
			: pDef->FriendPlayer;
	// [Kaori-Chani] A species told by name, else none, which GetSpecies takes as the class's.
	const bool bSpecies = ghost_PropMoved(moved, SNAP_PROPS3_SPECIES, 2);
	if (bSpecies && (props.flags3 & SNAP_PROPS3_SPECIES))
	{
		char species[SNAP_PROPS_SPECIES_MAX + 1];
		memcpy(species, props.species, props.speciesLen);
		species[props.speciesLen] = '\0';
		pActor->Species = FName(species);
	}
	else if (bSpecies)
		pActor->Species = NAME_None;
	// [Kaori-Chani] Its ThruBits groups, the class's where not told.
	if (ghost_PropMoved(moved, SNAP_PROPS3_THRUBITS, 2))
		pActor->ThruBits = (props.flags3 & SNAP_PROPS3_THRUBITS) ? props.thruBits
			: pDef->ThruBits;
}

// [MGOOOOOO] A set's fields onto the hidden copy behind id's mirror, another player's own body going by its player.
static void ghost_TellCopy(unsigned int id, const SnapProps & props, DWORD moved)
{
	AActor * const pCopy = g_ActorNetIDList.findPointerByID((unsigned short)id);
	if ((pCopy == NULL) || (pCopy->player != NULL) || ((pCopy->STFlags & STFL_SNAPGHOSTHIDDEN) == 0))
		return;
	ghost_ApplyKinTo(pCopy, props, moved);
	// [MGOOOOOO] Its special too, which a death clears with no command (NoteMemberCleared); the other members come by commands of their own.
	if (((props.flags4 & SNAP_PROPS4_MEMBERS) != 0) && ((props.memberSet & SNAP_PROPSM_SPECIAL) != 0)
		&& ghost_PropMoved(moved, SNAP_PROPS4_MEMBERS, 3))
		pCopy->special = props.members[4];
}

// Scale, roll and material onto one mirror. A flag the set leaves out is the class
// default, which a mirror spawned from that class already has.
// [Kaori-Chani] A shown mirror's kept looks, where given, hold the scale and roll its flags blend.
// [Kaori-Chani] Only the fields `moved` names (PropsMoved), so a client script's own write
// holds until the server's value moves, as on a legacy client's copy.
static void ghost_ApplyPropsTo(AActor * pMirror, const SnapProps & props,
	GhostShown * pShown = NULL, DWORD moved = 0xFFFFFFFFu)
{
	if (pMirror == NULL)
		return;
	const AActor * pDef = pMirror->GetDefault();
	const fixed_t scaleX = (props.flags & SNAP_PROPS_SCALE)
		? DequantScale(props.scaleX) : pDef->scaleX;
	const fixed_t scaleY = (props.flags & SNAP_PROPS_SCALE)
		? DequantScale(props.scaleY) : pDef->scaleY;
	const angle_t roll = (props.flags & SNAP_PROPS_ROLL)
		? (((angle_t)props.roll) << 16) : pDef->roll;
	// [Kaori-Chani] Each held for the next tic while its flag blends it, so it changes only where a
	// tic starts, as the pose does; else taken at once.
	const bool bScale = ghost_PropMoved(moved, SNAP_PROPS_SCALE, 0);
	if (bScale && (pShown != NULL) && (pMirror->renderflags2 & RF2_INTERPOLATESCALE))
	{
		pShown->heldScaleX = scaleX;
		pShown->heldScaleY = scaleY;
		pShown->scaleHeld = true;
		ghost_TellProps(*pShown, SNAP_LOOK_SCALE, roll, scaleX, scaleY);
	}
	else if (bScale)
	{
		pMirror->scaleX = scaleX;
		pMirror->scaleY = scaleY;
		if (pShown != NULL)
			pShown->scaleHeld = false;
	}
	const bool bRoll = ghost_PropMoved(moved, SNAP_PROPS_ROLL, 0);
	if (bRoll && (pShown != NULL) && (pMirror->renderflags & RF_INTERPOLATEANGLES))
	{
		pShown->heldRoll = roll;
		pShown->rollHeld = true;
		ghost_TellProps(*pShown, SNAP_LOOK_ROLL, roll, scaleX, scaleY);
	}
	else if (bRoll)
	{
		// [Kaori-Chani] With its start, as stock's SetThingSpriteOrientation sets both.
		pMirror->roll = roll;
		pMirror->PrevRoll = roll;
		if (pShown != NULL)
			pShown->rollHeld = false;
	}
	ghost_ApplyKinTo(pMirror, props, moved);
	// [Kaori-Chani] SetShade picks the palette index from the colour, as the server's did.
	const bool bStencil = ghost_PropMoved(moved, SNAP_PROPS_STENCIL, 0);
	if (bStencil && (props.flags & SNAP_PROPS_STENCIL))
		pMirror->SetShade(props.stencil);
	else if (bStencil)
		pMirror->SetExt(&ZxActorExt::fillcolor, pDef->Ext().fillcolor);
	if (ghost_PropMoved(moved, SNAP_PROPS_GRAVITY, 0))
		pMirror->gravity = (props.flags & SNAP_PROPS_GRAVITY)
			? DequantGravity(props.gravity) : pDef->gravity;
	// [Kaori-Chani] The sprite offset, view angles and sprite angles, the class's where not told.
	const ZxActorExt & def = pDef->Ext();
	const bool bOffset = (props.flags2 & SNAP_PROPS2_OFFSET) != 0;
	if (ghost_PropMoved(moved, SNAP_PROPS2_OFFSET, 1))
	{
		pMirror->SetExt(&ZxActorExt::SpriteOffsetX, bOffset ? props.offsetX : def.SpriteOffsetX);
		pMirror->SetExt(&ZxActorExt::SpriteOffsetY, bOffset ? props.offsetY : def.SpriteOffsetY);
	}
	const bool bView = (props.flags2 & SNAP_PROPS2_VIEW) != 0;
	if (ghost_PropMoved(moved, SNAP_PROPS2_VIEW, 1))
	{
		pMirror->SetExt(&ZxActorExt::ViewYaw,
			bView ? DequantViewAngle(props.viewYaw) : def.ViewYaw);
		pMirror->SetExt(&ZxActorExt::ViewPitch,
			bView ? DequantViewAngle(props.viewPitch) : def.ViewPitch);
		pMirror->SetExt(&ZxActorExt::ViewRoll,
			bView ? DequantViewAngle(props.viewRoll) : def.ViewRoll);
	}
	const bool bAngles = (props.flags2 & SNAP_PROPS2_SPRITEANGLES) != 0;
	if (ghost_PropMoved(moved, SNAP_PROPS2_SPRITEANGLES, 1))
	{
		pMirror->SetExt(&ZxActorExt::SpriteAngle,
			bAngles ? DequantDegrees(props.spriteAngle) : def.SpriteAngle);
		pMirror->SetExt(&ZxActorExt::SpriteRotation,
			bAngles ? DequantDegrees(props.spriteRotation) : def.SpriteRotation);
	}
	// [Kaori-Chani] Its name tag, the class's where not told.
	if (ghost_PropMoved(moved, SNAP_PROPS3_TAG, 2))
		ghost_TakeTag(pMirror, props);
	// [Kaori-Chani] Its visible rotation, #644's four angles, the class's where not told.
	const bool bVisible = (props.flags3 & SNAP_PROPS3_VISIBLE) != 0;
	if (ghost_PropMoved(moved, SNAP_PROPS3_VISIBLE, 2))
	{
		pMirror->SetExt(&ZxActorExt::VisibleStartAngle,
			bVisible ? (float)DequantDegrees(props.visible[0]) : def.VisibleStartAngle);
		pMirror->SetExt(&ZxActorExt::VisibleEndAngle,
			bVisible ? (float)DequantDegrees(props.visible[1]) : def.VisibleEndAngle);
		pMirror->SetExt(&ZxActorExt::VisibleStartPitch,
			bVisible ? (float)DequantDegrees(props.visible[2]) : def.VisibleStartPitch);
		pMirror->SetExt(&ZxActorExt::VisibleEndPitch,
			bVisible ? (float)DequantDegrees(props.visible[3]) : def.VisibleEndPitch);
	}
	// [Kaori-Chani] The members a block or script set; one never told keeps the mirror's own, as a
	// legacy client's copy kept its own.
	if (((props.flags4 & SNAP_PROPS4_MEMBERS) != 0)
		&& ghost_PropMoved(moved, SNAP_PROPS4_MEMBERS, 3))
		ghost_TakeMembers(pMirror, props);
	// [MGOOOOOO] The flag goes with the master told for it (MirrorHiddenFrom), whatever set it on the server.
	if (ghost_PropMoved(moved, SNAP_PROPS4_HIDDENFROM, 3))
		pMirror->flags8 = (props.flags4 & SNAP_PROPS4_HIDDENFROM) ? (pMirror->flags8 | MF8_MASTERNOSEE)
			: ((pMirror->flags8 & ~MF8_MASTERNOSEE) | (pDef->flags8 & MF8_MASTERNOSEE));
	// [Kaori-Chani] A material moved takes its uniforms again, as it let the old ones go.
	const bool bMaterial = ghost_PropMoved(moved, SNAP_PROPS_MATERIAL, 0);
	if (bMaterial && (props.flags & SNAP_PROPS_MATERIAL))
	{
		char name[SNAP_PROPS_MATNAME_MAX + 1];
		memcpy(name, props.material, props.matLen);
		name[props.matLen] = '\0';
		zx::actormaterials::ApplyActorMaterial(pMirror, name);
	}
	else if (bMaterial)
		zx::actormaterials::ApplyActorMaterial(pMirror, pDef->Ext().fua_MaterialName.GetChars());

	// After the material, which is what decides whether a uniform index exists at
	// all; kind 4, as the joiner path sends an actor's own rows.
	// [Kaori-Chani] Its own values let go first, so a slot the set leaves out is the material's.
	const bool bUniforms = bMaterial || ghost_PropMoved(moved, SNAP_PROPS_UNIFORMS, 0);
	if (bUniforms)
		zx::actormaterials::ReleaseActor(pMirror);
	if (bUniforms && (props.flags & SNAP_PROPS_UNIFORMS))
	{
		for (unsigned int u = 0; u < SNAP_PROPS_UNIFORM_SLOTS; ++u)
		{
			if ((props.uniSet & (1u << u)) == 0)
				continue;
			const zx::acsshaders::UniformValue value = { 4, { props.uni[u][0],
				props.uni[u][1], props.uni[u][2], props.uni[u][3] } };
			zx::actormaterials::ApplyActorUniform(pMirror, (int)u, value);
		}
	}
	// [Kaori-Chani] Its attached lights, which the listener sets again only where they moved.
	if (g_mirrorLights != NULL)
		g_mirrorLights(pMirror, props);
}

// [Doruk-Aksoy] features/subtic: the player whose pawn holds a props id, -1 for an id no player's.
static int ghost_PlayerOfId(unsigned int id)
{
	for (int p = 0; (id < IDList<AActor>::firstDynamicID()) && (p < MAXPLAYERS); ++p)
		if (playeringame[p] && ((unsigned int)IDList<AActor>::reservedIDForPlayer(p) == id))
			return p;
	return -1;
}

// [Doruk-Aksoy] features/subtic: told speeds and minimums onto one actor, a frame's kept where the actor's own frame set it, none told clearing the told ones.
static void ghost_PutTiming(AActor* pTo, const SnapPhaseValues& speeds, const SnapPhaseValues& minTics)
{
	int32_t own[2][zx::subtic::PHASE_Count];
	ComputeSpeedsFromWire(speeds, own[0]);
	ComputeMinTicsFromWire(minTics, own[1]);
	zx::subtic::SetServerTiming(pTo, ComputeToldBlock(speeds, own[0]), ComputeToldBlock(minTics, own[1]));
}

// [Doruk-Aksoy] features/subtic: each player's pawn and the held weapons its told timing was last put on, so a pawn or weapon arriving later takes it.
static AActor* g_timedPawn[MAXPLAYERS];
static uintptr_t g_timedHeld[MAXPLAYERS];

// [Doruk-Aksoy] features/subtic: a pawn's held weapons, as one word that changes when any comes or goes.
static uintptr_t ghost_HeldSignature(AActor* pPawn)
{
	uintptr_t sig = 0;
	for (AInventory* pItem = (pPawn != NULL) ? (AInventory*)pPawn->Inventory : NULL; pItem != NULL; pItem = pItem->Inventory)
		if (pItem->IsKindOf(RUNTIME_CLASS(AWeapon)))
			sig = (sig * 31u) ^ (uintptr_t)pItem;
	return sig;
}

// [Doruk-Aksoy] features/subtic: an id's told timing onto its mirror, and a player's onto its pawn and each weapon it holds, one a full list leaves out cleared.
static void ghost_TakeTiming(AActor* pMirror, unsigned int id)
{
	SnapTiming t;
	memset(&t, 0, sizeof(t));
	const SnapProps* const pProps = g_ghostProps.CheckKey(id);
	const TArray<BYTE>* const pBytes = g_ghostTiming.CheckKey(id);
	unsigned int n = 0;
	if ((pProps != NULL) && (pBytes != NULL) && (pBytes->Size() != 0)
		&& (ReadTiming(&(*pBytes)[0], pBytes->Size(), pProps->flags4, n, t) == false))
		memset(&t, 0, sizeof(t));
	if (pMirror != NULL)
		ghost_PutTiming(pMirror, t.speeds, t.minTics);
	const int pl = ghost_PlayerOfId(id);
	AActor* const pPawn = (pl >= 0) ? (AActor*)players[pl].mo : NULL;
	if ((pPawn == NULL) || (pPawn == pMirror))
		return;
	g_timedPawn[pl] = pPawn;
	g_timedHeld[pl] = ghost_HeldSignature(pPawn);
	ghost_PutTiming(pPawn, t.speeds, t.minTics);
	for (AInventory* pItem = pPawn->Inventory; pItem != NULL; pItem = pItem->Inventory)
	{
		if (pItem->IsKindOf(RUNTIME_CLASS(AWeapon)) == false)
			continue;
		const int w = ComputeToldWeapon(t, (WORD)pItem->GetClass()->getActorNetworkIndex());
		if (w >= 0)
			ghost_PutTiming(pItem, t.weapons[w].speeds, t.weapons[w].minTics);
		else if (t.more == false)
		{
			const zx::subtic::TimingTold none = { NULL, 0, 0 };
			zx::subtic::SetServerTiming(pItem, none, none);
		}
	}
}

// [Doruk-Aksoy] features/subtic: a player's kept timing onto a pawn or held weapon that came after the set did, as after a respawn or a pickup whose command came late.
static void ghost_RetakePlayerTiming()
{
	for (int pl = 0; pl < MAXPLAYERS; ++pl)
	{
		AActor* const pPawn = playeringame[pl] ? (AActor*)players[pl].mo : NULL;
		if (pPawn == NULL)
			continue;
		// [Doruk-Aksoy] First whether any was told, as this runs on every snapshot and the held signature walks the inventory.
		const unsigned int id = (unsigned int)IDList<AActor>::reservedIDForPlayer(pl);
		const TArray<BYTE>* const pBytes = g_ghostTiming.CheckKey(id);
		if ((pBytes == NULL) || (pBytes->Size() == 0)
			|| ((pPawn == g_timedPawn[pl]) && (ghost_HeldSignature(pPawn) == g_timedHeld[pl])))
			continue;
		ghost_TakeTiming(NULL, id);
	}
}

static void ghost_UvReach(AActor* pMirror, unsigned int id, int tic);
static int ghost_UvTic(const AActor* pMirror, unsigned int id, const char** ppFrom = NULL);
static int ghost_UvDone(const AActor* pMirror, unsigned int id);
static void ghost_UvSetLog(unsigned int id, int gameTic);
static void ghost_WakeRest(unsigned int id, bool bEarly = true);

// From the event: kept for this id, and onto its mirror where one stands.
// [Kaori-Chani] Its user-variable words kept with the game tic they were true at.
static void ghost_ApplyProps(unsigned int id, const SnapProps & props, const SnapUserWords & words,
	const SnapTimingBytes & timing, int gameTic)
{
	ghost_WakeRest(id);
	// [Kaori-Chani] Against the set kept before it, or none told for an id first told now.
	const SnapProps * const pWas = g_ghostProps.CheckKey(id);
	SnapProps none;
	memset(&none, 0, sizeof(none));
	const DWORD moved = PropsMoved((pWas != NULL) ? *pWas : none, props);
	g_ghostProps[id] = props;
	// [Kaori-Chani] Its words kept with their tic, for an id with words told or written.
	UvMirror * const pUv = (words.count != 0) ? &g_uvMirrors[id] : g_uvMirrors.CheckKey(id);
	if (pUv != NULL)
	{
		TArray<BYTE> & told = g_ghostWords[id];
		told.Resize(6 * words.count);
		if (words.count != 0)
			memcpy(&told[0], words.p, 6 * words.count);
		pUv->bKept = true;
		pUv->keptTic = gameTic;
		ghost_UvSetLog(id, gameTic);
	}
	if (id < SNAP_MAXID)
	{
		g_ghostAlpha[id] = (props.flags2 & SNAP_PROPS2_ALPHA) ? props.alpha : (WORD)0;
		SnapGhostSprite & told = g_ghostSprite[id];
		const BYTE held = ((props.flags2 & SNAP_PROPS2_SPRITE) != 0) ? 1 : 0;
		told.bNew = told.bNew || (told.held != held) || (told.sprite != props.sprite) || (told.frame != props.frame) || (told.state != props.spriteState);
		told.held = held;
		told.sprite = props.sprite;
		told.frame = props.frame;
		told.state = props.spriteState;
		g_ghostMarine[id] = (props.flags4 & SNAP_PROPS4_MARINE) ? props.marineSprite : (WORD)0;
	}
	ghost_TellCopy(id, props, moved);
	// [Doruk-Aksoy] features/subtic: its timing values kept and put on its mirror, and on a player's pawn, which has no mirror on its own client.
	{
		TArray<BYTE> & told = g_ghostTiming[id];
		told.Resize(timing.count);
		if (timing.count != 0)
			memcpy(&told[0], timing.p, timing.count);
		ghost_TakeTiming(((g_mirror != NULL) && (id < SNAP_MAXID)) ? (AActor*)g_mirror[id] : NULL, id);
	}
	if ((g_mirror != NULL) && (id < SNAP_MAXID) && (g_mirror[id] != NULL))
	{
		// [Kaori-Chani] A mirror already shown holds what its flags blend for its next tic.
		GhostShown * const pShown = (g_shown.CountUsed() > 0) ? ghost_ShownOf(id) : NULL;
		ghost_ApplyPropsTo(g_mirror[id], props,
			((pShown != NULL) && (pShown->pMirror == g_mirror[id])) ? pShown : NULL, moved);
		ghost_UvReach(g_mirror[id], id, ghost_UvDone(g_mirror[id], id));
		++g_propsToMirror;
	}
	else
		++g_propsHeld;
}

// Every property event this client has been told about, for the census line.
unsigned int zx::netsnapshot::PropsKept()
{
	return g_ghostProps.CountUsed();
}

void zx::netsnapshot::PropsStats(unsigned int & toMirror, unsigned int & held, bool reset)
{
	toMirror = g_propsToMirror;
	held = g_propsHeld;
	if (reset)
		g_propsToMirror = g_propsHeld = 0;
}

static BYTE* g_hadMirror = NULL;		// diag: id had a live mirror last frame

// The ids with a mirror, so the sweep and the teardown cost the population.
static TArray<unsigned int> g_mirrorIds;
// [Kaori-Chani] The occupancy of its id each mirror was made for (GhostOccupancy, B.11).
static WORD g_mirrorOccupancy[SNAP_MAXID];
// [MGOOOOOO] The ids whose mirrors a client's script removed, and their occupancies, whose told sets are still to be forgotten as their actors leave.
static TMap<unsigned int, WORD> g_scriptDropped;
// [Kaori-Chani] And its generation, which one sent again keeps.
static unsigned int g_mirrorGen[SNAP_MAXID];
// [Kaori-Chani] Each mirror's snapshot id, g_mirror read backwards, since a mirror's NetID is 0.
static TMap<const AActor*, unsigned int> g_mirrorIdOf;

// [Kaori-Chani] A script call whose activator's mirror hadn't entered when it arrived, with the
// client tic and applied payload it arrived at, run again from RunEarlyCalls.
struct GhostEarlyCall
{
	unsigned int netID;
	int tic;
	unsigned int frame;
	std::function<void(AActor*)> run;
	unsigned int key;	// [Kaori-Chani] what a later call drops it by, 0 for none
	std::function<bool()> ready;	// [Doruk-Aksoy] features/actor-refs: whether its ref arguments' actors are in, empty for none
	bool joining;		// [Kaori-Chani] made before the first snapshot, which it waits for
};
static std::vector<GhostEarlyCall> g_earlyCalls;
// [Kaori-Chani] The id the last script command's parse found nothing for, which its Execute takes,
// and whether a waiting call is running now, when nothing may queue.
static unsigned int g_earlyPendingID = 0;
static bool g_earlyReplaying = false;
// [Kaori-Chani] Payloads applied on this client, the stream frames a waiting call's bound counts.
static unsigned int g_payloadsApplied = 0;
static unsigned int g_earlyQueued = 0, g_earlyFound = 0, g_earlyLeft = 0, g_earlyExpired = 0;
static unsigned int g_earlyRefused = 0, g_earlyDropped = 0;
// [Kaori-Chani] Calls for an id a client script removed, dropped rather than held for a mirror.
static unsigned int g_earlyHidden = 0;
// [Kaori-Chani] Waiting calls a later one of their key dropped, a camera's.
static unsigned int g_earlySuperseded = 0;
static unsigned int g_earlyWaitTics = 0, g_earlyWaitFrames = 0;
// [Kaori-Chani] Remade mirrors whose old actor held an ACS handle, and with it any actor data.
static unsigned int g_recreateHandles = 0;

// The wire state index each mirror was last synced to, so a resync waits for
// the server's animation to change.
static WORD* g_mirrorSyncedState = NULL;

// The wire frame the hard resync last corrected each id to.
static WORD * g_mirrorHardFrame = NULL;

// The wall clamp's trace cached per mirror on its path, `stop` in map units
// along it (negative: no wall within reach).
struct GhostWallTrace
{
	fixed_t	ox, oy, oz, vx, vy, vz;
	float	accelZ;
	// [Kaori-Chani] The path's turn a tic, 0 for a straight one (turn_compute).
	double	turn;
	WORD	capMS;
	float	stop;
	// [Kaori-Chani] The lines' stop and the actors', and what the walks over the actors settled.
	float	lineStop, thingStop;
	SnapThingWalk	things;
	// [MGOOOOOO] Whether its burrowing class meets a face ahead the server's missile stops at (SetMirrorStopsAhead).
	bool	stopsAhead;
	// [Kaori-Chani] Where its box first touches the floor or ceiling under it (ghost_PlaneStop).
	float	planeStop;
	// [Kaori-Chani] The tic steps of its path whose box planes the plane stop read into
	// g_stepPlanes, and the path's speed a tic.
	unsigned int	planeSteps;
	double	planeSpeed;
	// [Kaori-Chani] The plane-move count when it was walked (g_planeMoves), and the xy box, raw,
	// its sweep read planes in, which a later move is matched against.
	unsigned int	planeMoves;
	int64_t	box[4];
	// [Kaori-Chani] Its flag words' summary when the stops were found (SummarizeFlagWords).
	WORD	flagMask;
	DWORD	flagDigest;
	// [Kaori-Chani] Its wire missile bits and size then, the tics its stops may still be reused for
	// (0: sweep in full), and whether it can stop at an actor, which the tic's scan looks for.
	bool	bMisBits;
	fixed_t	radius;
	BYTE	aheadLeft;
	bool	bThingWalk;
	// [Kaori-Chani] How much of capMS its lines and planes were swept to (ghost_SweepRest).
	WORD	sweptMS;
};
static GhostWallTrace * g_wallTrace = NULL;
static unsigned int g_wallTraces = 0, g_wallClamped = 0, g_ceilClamped = 0;
// [Kaori-Chani] The actors this run's scans found in their boxes, and those their paths met.
static unsigned int g_thingsSeen = 0, g_thingsMet = 0;
// [Kaori-Chani] The window's held mirrors whose frame kept the tic's end sample, those of them
// fua_csnap_heldcheck checked, and those it found drawn elsewhere.
static unsigned int g_heldKept = 0, g_heldChecks = 0, g_heldDiffs = 0;
// [Kaori-Chani] The mirrors whose drawn place moved within the tic at their last visit, as a bit
// an id and a list, which a packet pass visits beside the ids touched since the last run.
static BYTE g_drift[SNAP_MAXID];
static TArray<unsigned int> g_driftIds;
// [Kaori-Chani] The mirrors an advance left holding tics (A14), as a bit an id and a list, with the
// tics held and the run that last held them or skipped the mirror whole.
static BYTE g_held[SNAP_MAXID];
static TArray<unsigned int> g_heldIds;
static WORD g_heldTics[SNAP_MAXID];
static WORD g_heldRun[SNAP_MAXID];

// [Kaori-Chani] What a mirror's last visit left for a frame's pose: its kind, whether the frame may
// pose it, and the fill's floor and ceiling for an extrapolated pose's clamps.
struct GhostPoseVisit
{
	fixed_t	floorZ;
	fixed_t	ceilZ;		// the highest its z stands: the ceiling less its height
	BYTE	kind;		// SNAP_POSE_*
	BYTE	bits;		// GHOST_POSEV_*
};
#define GHOST_POSEV_POSED	1	// neither sliding nor placed by a higher feature
#define GHOST_POSEV_FLOOR	2
#define GHOST_POSEV_CEIL	4
#define GHOST_POSEV_HELD	8	// [Kaori-Chani] its tic's end held at its path's stop
static GhostPoseVisit * g_poseVisit = NULL;
// [Kaori-Chani] One mirror a frame's pose places, as the fill left it, with its last frame's pose
// and drawn place for the measure.
struct GhostPoseEntry
{
	unsigned int	id;
	int				record;
	unsigned int	serial;
	BYTE			kind;
	BYTE			bits;
	fixed_t			floorZ, ceilZ;
	SnapPosedIn		in;
	bool			bHaveLast;
	fixed_t			lastPose[3], lastDrawn[3];
	bool			bWrite;		// a held leave the frame poses, one not sliding
	bool			bLogged;	// [Kaori-Chani] fua_csnap_pauselog told of it since the fill
};
// [Kaori-Chani] The fill's pose list and the one before, which last places carry over from, with
// the fill each id was last listed at and its place in that list.
static TArray<GhostPoseEntry> g_poseLists[2];
static unsigned int g_poseCur = 0, g_poseGen = 0;
static unsigned int * g_poseStamp = NULL;
static unsigned int * g_poseAt = NULL;
// [Kaori-Chani] The window's counts by kind, its frames posed, the mirrors measured and their time.
static SnapPoseCounts g_poseCounts[SNAP_POSE_KINDS];
static unsigned int g_poseFramesWin = 0, g_poseMeasuredWin = 0;
static QWORD g_poseRawWin = 0;
// [Kaori-Chani] The newest game tic heard as the last fill was taken, whether a newer one has come
// since, and the window's fills and those one came after.
static int g_poseFillNewest = 0;
static bool g_bPoseFillLate = false;
static unsigned int g_poseFillsWin = 0, g_poseLateWin = 0;

// [Kaori-Chani] Both pass lists emptied, as a reset, a map change or a cleared table leaves them,
// and the frame pose's lists with them.
static void ghost_ClearPassLists()
{
	memset(g_drift, 0, sizeof(g_drift));
	g_driftIds.Clear();
	memset(g_held, 0, sizeof(g_held));
	memset(g_heldTics, 0, sizeof(g_heldTics));
	g_heldIds.Clear();
	g_poseLists[0].Clear();
	g_poseLists[1].Clear();
}

// [Kaori-Chani] A visited mirror's kind, for the frame pose's counts.
static int ghost_PoseKind(const AActor * pActor, WORD misc)
{
	const AActor * const pDef = pActor->GetDefault();
	return ComputePoseKind(false, MissileFlagged(misc), (pDef->flags & MF_MISSILE) != 0,
		(pDef->flags3 & MF3_ISMONSTER) != 0);
}
// [Kaori-Chani] A packet pass's visits, and the round each id was last listed for.
static TArray<unsigned int> g_visitIds;
// [Kaori-Chani] The ids whose mirror a run's held leaves or remakes took, for its loop to remake.
static TArray<unsigned int> g_passMade;
static unsigned int g_visitRound = 0;
static unsigned int g_visitPass[SNAP_MAXID];
// [Kaori-Chani] Why the round listed each id (SNAP_VISIT_*), for the passcheck's first mirror.
static BYTE g_visitWhy[SNAP_MAXID];
// [Kaori-Chani] The full-run stamp, the tic's end and the camera the last run took, which a packet
// pass needs unchanged.
static unsigned int g_passFullStamp = 0, g_passTickEnd = 0;
static const AActor * g_passCam = NULL;
// [Kaori-Chani] The window's runs, its packet passes, their visits and the mirrors they stood
// among, for the [snap] packet passes line.
static unsigned int g_passRuns = 0, g_passPartial = 0;
static unsigned long long g_passVisited = 0, g_passMirrors = 0;
// [Kaori-Chani] fua_csnap_passcheck's window: the passes checked, the mirrors drawn otherwise by
// part, those whose looks only wait for their next visit's catch-up, and the first that differed.
static unsigned int g_checkRuns = 0, g_checkDiffs = 0, g_checkPose = 0, g_checkAnchor = 0;
static unsigned int g_checkLooks = 0, g_checkWaits = 0, g_checkFirstId = 0;
// [Kaori-Chani] The first's class, its parts (SNAP_CHECK_*), its visit (-1 for none), its tier,
// and whether the full round set it a record.
struct GhostCheckFirst
{
	const PClass *	type;
	unsigned int	parts;
	int				why, tier;
	bool			bRecord;
	// [Kaori-Chani] The tics the packet pass left it holding, those the full round paid and still
	// holds, and the mirror clock's tics past the confirmed tic, the newest told's less one.
	unsigned int	heldTics, paidTics, heldAfter;
	int				clockPast;
	// [Kaori-Chani] Where its walk's own clock stood as the full round began, past the confirmed
	// tic and past the mirror's tic, where it has a ring.
	bool			bWalk;
	int				walkPast, walkAhead;
};
static GhostCheckFirst g_checkFirst;
// [Kaori-Chani] The window's visits whose animation waited for the tic, for the same line.
static unsigned int g_animHeldWin = 0;
// [Kaori-Chani] The window's tic fill visits, those of them that found the mirror resting, and the
// touched ids a far skip passed over.
static unsigned int g_ticVisitsWin = 0, g_ticIdleWin = 0, g_touchedFarWin = 0;
// [Kaori-Chani] The window's held tics a pass within the tic left unpaid, and the check's holds
// that the full round paid a frame early.
static unsigned int g_heldUnpaidWin = 0, g_checkHeldPaid = 0;
// [Kaori-Chani] The window's first mirror with held tics unpaid: its id, its tics, its class, and
// whether the run visited it.
static unsigned int g_unpaidFirstId = 0, g_unpaidFirstTics = 0;
static const PClass * g_unpaidFirstType = NULL;
static bool g_bUnpaidFirstVisited = false;
// [Kaori-Chani] The window's traced mirrors, full sweeps and the records that reused stops instead.
static unsigned int g_wallTraced = 0, g_wallSweeps = 0, g_wallReuses = 0, g_wallRests = 0;
// [Kaori-Chani] The tics a clean sweep's stops may be reused for, the sweep looking one further.
static const int GHOST_WALL_AHEAD = 4;
// [Kaori-Chani] Each mirror's step planes (GhostWallTrace's planeSteps), and their reads' cost.
static TArray<SnapStepPlanes> * g_stepPlanes = NULL;
static SnapPlaneReadCost g_planeReads;
// [Kaori-Chani] The tics a plane or polyobject moved on, the heights and places they were last seen
// at, the tic they were, and the window's tics and the walks a move forced.
static unsigned int g_planeMoves = 0;
static TArray<int64_t> g_planeKept;
static int g_planeScanTic = -1;
static unsigned int g_planeScanTics = 0, g_planeRewalks = 0;
// [Kaori-Chani] Each of the last plane-move tics' moved boxes by its count, and the window's walks
// a move's boxes spared.
static SnapMovedBoxes g_movedGens[SNAP_MOVED_GENS];
static unsigned int g_planeSpared = 0;

static SnapSmooth * g_smooth = NULL;
// [Kaori-Chani] The ground each player's mirror stands on, by net id.
static SnapStand g_stand[MAXPLAYERS + 1];
// [Kaori-Chani] Where each player's newest record has them a tic on.
static SnapLeadStill g_leadStill[MAXPLAYERS];
// [MGOOOOOO] The step a player's newest record guesses for their next tic, and the place it is from, by which PlaceCopies stands an unplayed one's own actor under their mirror.
struct GhostNextStep
{
	fixed_t	from[3], step[3];
};
static GhostNextStep g_nextStep[MAXPLAYERS];
static SnapLeadPlace g_lead[MAXPLAYERS];
static void ghost_ForgetStands();
// [Kaori-Chani] The remote players' records and the one tic they are played at; the player this
// client watches, the height they were last put at and the packets' newest news of their view.
static struct GhostPlayed
{
	SnapPlay		play;
	SnapWatch		at[MAXPLAYERS];
	bool			bOn;		// this client holds records back
	unsigned int	epoch;		// the stream they are of
	int				heardTic;	// the gametic a snapshot last came in
	int				watched;	// -1 for nobody
	fixed_t			z;
	bool			bTold;		// a view waits for the snapshot sent after it
	SnapWatchView	told;
} g_played = { SnapPlay(), {}, false, 0, 0, -1 };
static bool ghost_IsPlayed(int pl);
static int * g_slideTic = NULL;		// the game tic each mirror last moved for, for the slide
static int g_slideFrameTic = -1;	// the game tic the slides were last ended for
// [Kaori-Chani] Whether the last tic start had a trusted clock model, for the jumplog's line.
static bool g_bLooksModelWas = false;
static unsigned int g_smoothEpoch = 0;
static bool g_smoothInReset = false;

// [Kaori-Chani] A mirror whose ghost left, held until it lands: when the hold began, the render
// delay it began with, the frames drawn landed, and the frames held and x last drawn (the log's).
struct GhostHeldLeave
{
	unsigned int	startMS;
	unsigned int	delayMS;
	unsigned int	landedFrames;
	unsigned int	frames;
	fixed_t			lastX;
	bool			bSlides;	// slid home on the copy's blend, which the frame pose leaves alone
	int				homeTic;	// a played one's first slide to where they were told, 0 before it
};
static TMap<unsigned int, GhostHeldLeave> g_heldLeaves;

// [Kaori-Chani] A line in the log for each mirror whose ghost leaves or which is dropped: the way,
// where its newest record stood, and how a hold began and ended (dev mode, B.21).
CVAR(Bool, fua_csnap_leavelog, false, CVAR_NOSETBYACS | CVAR_FUA_DEV_MODE)

// [Kaori-Chani] A line in the log for each mirror drawn still on a frame its pose moved, once a
// fill, and each missile held at the end of its carry, with what each was placed by (dev mode).
CVAR(Bool, fua_csnap_pauselog, false, CVAR_NOSETBYACS | CVAR_FUA_DEV_MODE)

// [Kaori-Chani] A fixed-point x in units, for the log.
static double ghost_LogUnits(fixed_t v)
{
	return (double)v / 65536.0;
}

// [Kaori-Chani] fua_csnap_leavelog's line for a mirror going by `pszWay` while its ghost may stay,
// with where it was drawn and its newest record.
static void ghost_LeaveLogDrop(unsigned int id, const char * pszWay)
{
	if ((fua_csnap_leavelog == false) || (g_mirror == NULL) || (g_mirror[id] == NULL))
		return;
	fixed_t newX = 0;
	int posTic = 0;
	const bool bNewest = GhostNewestPos(id, newX, posTic);
	Printf("leavelog: id %u %s at tic %d: present %d, drawn x %.2f, newest x %.2f at tic %d%s\n",
		id, pszWay, gametic, GhostPresent(id) ? 1 : 0, ghost_LogUnits(g_mirror[id]->x),
		ghost_LogUnits(newX), posTic, bNewest ? "" : " (no record)");
}

// [Kaori-Chani] fua_csnap_leavelog's line for a held mirror's end: why, the frames held, and the x
// it was last drawn at.
static void ghost_LeaveLogEnd(unsigned int id, const char * pszWhy, const GhostHeldLeave & held)
{
	if (fua_csnap_leavelog == false)
		return;
	Printf("leavelog: id %u hold ends (%s) at tic %d after %u frames, last drawn x %.2f\n", id,
		pszWhy, gametic, held.frames, ghost_LogUnits(held.lastX));
}

// Threshold in units per tic of the record gap (up to 4) for stepped ghosts:
// over p99 running (21) with room for strafe-running and knockback; a teleport
// or respawn still snaps. 0 off.
CVAR(Int, fua_csnap_smooth_step, 32, CVAR_NOSETBYACS)
// The units of a correction to a turning or unproven missile outside the
// record's rounding cell that are smoothed, past which it lands (0 off).
CVAR(Int, fua_csnap_smooth_nonballistic, 1, CVAR_NOSETBYACS)
// The same threshold for an extrapolated ballistic missile, 0, as easing its
// small corrections only cost it accuracy (design doc, Error smoothing).
CVAR(Int, fua_csnap_smooth_ballistic, 0, CVAR_NOSETBYACS)
// Stepped ghosts smoothed: 0 none, 1 remote players, 2 all, which relinks a moving monster
// every frame instead of once per record.
CVAR(Int, fua_csnap_smooth_entities, 1, CVAR_NOSETBYACS)

// The smoothing census, window totals (SnapSmoothStats).
static SnapSmoothStats g_sm;

// [Kaori-Chani] The census describes a tic, taken from the last refill in it: a packet's
// fold is held until the tic turns over, so a second packet's replaces the first's.
static SnapSmoothStats g_smTic;
static int g_smTicCounted = -1;

// The last event sequence applied to each mirror, as an event changes no frame.
static BYTE * g_mirrorEventSeq = NULL;
// [Doruk-Aksoy] Each id's last detour run, its server tic plus one, 0 for none.
static int* g_detourRan = NULL;
// [Kaori-Chani] A detour told since the last frame, for the mirror its id had, which this frame
// runs once its own tics have gone.
struct GhostDetour
{
	unsigned int	id;
	unsigned int	gen;
	int				tic;
	WORD			qstate;
};
static TArray<GhostDetour> g_detours;

static WORD g_ghostFrames = 0;
// [Kaori-Chani] The tic mirrors advance to (ComputeMirrorClock), and the gametic it was taken on.
static int g_mirrorClock = 0, g_mirrorClockGametic = 0;
// [Kaori-Chani] The newest tic fill and the one before, which a waking mirror is paid up to
// (ghost_WakeRest): the mirror clock, the gametic and the frame each ran on.
struct GhostRestRun { int clock; int tic; WORD frame; };
static GhostRestRun g_restNow = { 0, 0, 0 }, g_restWas = { 0, 0, 0 };
static BYTE g_restFill = 0;
// [Kaori-Chani] The mirrors at rest, the rests begun, and for the counts those ended early and
// those a model's blend kept from resting.
static unsigned int g_restCount = 0, g_restTurn = 0, g_restWakes = 0, g_restModels = 0;
// [Kaori-Chani] The tics to that clock the mirrors skipped for a freezer, as told or guessed, each
// wrong guess put right in every mirror once the server tells (ghost_MendFreeze).
static SnapFreezeHist g_walkFreeze = { false, 0, 0, { 0 } };
// [Kaori-Chani] And those this client's level stood still on, whose wrong guesses are paid back by
// later tics (ComputeFreezeWalk), as what it ran can't be taken back.
static SnapFreezeHist g_levelFreeze = { false, 0, 0, { 0 } };
static SnapFreezeDebt g_levelDebt = { 0, 0 };
// [Kaori-Chani] The client's tics in the frame the clock was last taken on (ComputeMsRingRestarts).
static int g_mirrorFrameTics = 0;
// [Kaori-Chani] How far the server was past the mirrors' clock as the frame came, in its tics, as
// the net layer runs no more than 34 of the client's after a freeze of any length.
static int g_mirrorFrameBehind = 0;
// [Kaori-Chani] The TID each mirror last took from the wire, SNAP_TID_UNTAKEN for one not yet
// given any, so a client script's own change holds until the server's next one.
static SDWORD* g_mirrorWireTid = NULL;
static const SDWORD SNAP_TID_UNTAKEN = (SDWORD)0x80000000;
// [Kaori-Chani] The flag words' summary each mirror last took, so a client script's own change
// holds until the server's next one, as the TID's does.
struct SnapMirrorFlagsTaken { bool taken; WORD mask; DWORD digest; };
static SnapMirrorFlagsTaken* g_mirrorWireFlags = NULL;
// [Kaori-Chani] The size each mirror last took, so it is set only when the server's changes.
struct SnapMirrorSizeTaken { bool taken; SWORD r; SWORD h; };
static SnapMirrorSizeTaken* g_mirrorWireSize = NULL;
// [Kaori-Chani] The render word and exact alpha each mirror last took, an alpha told but not yet
// written and whether a fade was held, so a client script's own looks hold till the server's next.
struct SnapMirrorLooksTaken { bool taken; DWORD word; WORD exact; bool alphaOwed; bool faded; };
static SnapMirrorLooksTaken* g_mirrorWireLooks = NULL;

// The server tic of each id's previous APPEAR record, for the gap census.
static int * g_stLastAppearTic = NULL;

// The client-side render cull's tiers by distance, with hysteresis
// (ghostactor.md, A frame).

// Records drawn-state changes to the .csnap for one id in N, by id modulo
// (0 records none, 1 all).
CVAR(Int, fua_csnap_recmirror, 0, CVAR_NOSETBYACS | CVAR_FUA_DEV_MODE)

// Near-tier collision, mirrors inside fua_csnap_collide_dist of the
// local player blocking movement.
CVAR(Bool, fua_csnap_collide, true, CVAR_NOSETBYACS|CVAR_ARCHIVE)

// The collision radius in map units, covering the local player's reach within
// a prediction replay.
CVAR(Int, fua_csnap_collide_dist, 512, CVAR_NOSETBYACS| CVAR_ARCHIVE)

CVAR(Bool, fua_csnap_rendercull, true, CVAR_ARCHIVE | CVAR_NOSETBYACS)
// [Kaori-Chani] Full work within the near radius, and skip-most beyond the far one.
CVAR(Int, fua_csnap_cull_near, 3000, CVAR_ARCHIVE | CVAR_NOSETBYACS)
CVAR(Int, fua_csnap_cull_far, 6000, CVAR_ARCHIVE | CVAR_NOSETBYACS)
// [Kaori-Chani] The most places those two are measured from, the camera one of them: the nearest
// portals, mirrors, stacks and skyboxes it sees. 1 is the camera alone.
CVAR(Int, fua_csnap_views, 16, CVAR_ARCHIVE | CVAR_NOSETBYACS)
EXTERN_CVAR(Bool, r_mirrors)
EXTERN_CVAR(Int, r_mirror_recursions)

// A hidden legacy actor also leaves the sector lists the renderer walks.

// Hysteresis band: a ghost must cross a threshold by this much to change tier,
// so one sitting exactly on a boundary does not oscillate.
#define GHOST_CULL_HYST 256

// Per-mirror work tier, so hysteresis has state to compare against.
enum { GTIER_NEAR = 0, GTIER_MID = 1, GTIER_FAR = 2 };
static_assert(GTIER_NEAR == 0, "a zeroed GhostHot is a NEAR mirror");

// [Kaori-Chani] What the earlier far skip reads of a mirror, packed by id so it never reads the
// mirror's own actor; all zero is a NEAR mirror with its clocks at 0.
struct GhostHot
{
	// [Kaori-Chani] Where its last full visit left it, and whether it was solid then.
	fixed_t	x, y;
	// [Kaori-Chani] The mirror clock's tic its animation last advanced to, and the GhostFrame it
	// did, which the catch-up cap counts from, low 16 bits each.
	WORD	animTic;
	WORD	animFrame;
	// [Kaori-Chani] Its work tier (GTIER_), whether it may turn solid if its class does, and while
	// it rests whether it is linked.
	BYTE	tier : 2;
	BYTE	bSolid : 1;
	BYTE	bCollides : 1;
	BYTE	bLinked : 1;
	// [Kaori-Chani] The tics it rests from animTic (ComputeRestTics), 0 while awake, the one its
	// check visits it on, and the tic fill that last passed over it, low 8 bits.
	BYTE	restTics;
	BYTE	restCheck;
	BYTE	restFill;
};
static_assert(sizeof(GhostHot) == 24, "the passes over resting mirrors read this alone");
static GhostHot* g_hot = NULL;

// Rotating cursor so the FAR tier still refreshes a slice each frame.
static unsigned int g_cullRotor = 0;

// Which ids we have hidden a client-spawned legacy actor for.
static BYTE* g_hidLegacy = NULL;

// The MF_ bits this module added to each hidden actor, the only
// ones the un-hide clears.
static DWORD* g_hidAddedFlags = NULL;

// Ids whose linkage waits for the frame loop, out of the packet path.
static BYTE* g_hidRelinkPending = NULL;

// [Kaori-Chani] Ids whose newest pose says a non-player is burrowing (SNAPMISC_BURROWING).
static BYTE* g_mirrorBurrowing = NULL;
// [Kaori-Chani] Each id's death entry its newest pose gives (SNAPDEATH_*), a non-player's alone.
static BYTE* g_mirrorDeathEntry = NULL;

// How many actors we hold hidden.
static unsigned int g_hidCount = 0;

// AActor::Tick early-outs vs real ticks, per window.
unsigned long long g_tickSkipped = 0, g_tickRan = 0;

// Prediction replay census: calls, depth, and the split between player logic
// and movement/collision.
unsigned long long g_predCalls = 0, g_predTicsSum = 0, g_predTicsMax = 0;
unsigned long long g_predThinkRaw = 0, g_predMoveRaw = 0;
static void ghost_ShowLegacy(unsigned int id, bool reveal);
static void ghost_ShowAllLegacy();
static void ghost_HideLegacy(unsigned int id, const AActor* pMirror, bool allowRelink);
static unsigned int		g_mirrorCount = 0;

static void ghost_Init()
{
	if (g_mirror == NULL)
	{
		g_mirror = new TObjPtr<AActor>[SNAP_MAXID];
		g_shadow = new GhostShadow[SNAP_MAXID];
		g_shadowLastState = new WORD[SNAP_MAXID];
		memset(g_shadowLastState, 0xFF, SNAP_MAXID * sizeof(WORD));
		g_recLastDrawn = new DWORD[SNAP_MAXID];
		memset(g_recLastDrawn, 0xFF, SNAP_MAXID * sizeof(DWORD));
		g_shadowLastTic = new int[SNAP_MAXID];
		memset(g_shadowLastTic, 0, SNAP_MAXID * sizeof(int));
		memset(g_shadow, 0, SNAP_MAXID * sizeof(GhostShadow));
		g_hadMirror = new BYTE[SNAP_MAXID];
		memset(g_hadMirror, 0, SNAP_MAXID);
		g_mirrorSyncedState = new WORD[SNAP_MAXID];
		memset(g_mirrorSyncedState, 0, SNAP_MAXID * sizeof(WORD));
		g_mirrorHardFrame = new WORD[SNAP_MAXID];
		memset(g_mirrorHardFrame, 0xFF, SNAP_MAXID * sizeof(WORD));
		g_wallTrace = new GhostWallTrace[SNAP_MAXID];
		memset(g_wallTrace, 0, SNAP_MAXID * sizeof(GhostWallTrace));
		g_stepPlanes = new TArray<SnapStepPlanes>[SNAP_MAXID];
		g_smooth = new SnapSmooth[SNAP_MAXID];
		memset(g_smooth, 0, SNAP_MAXID * sizeof(SnapSmooth));
		g_poseVisit = new GhostPoseVisit[SNAP_MAXID];
		memset(g_poseVisit, 0, SNAP_MAXID * sizeof(GhostPoseVisit));
		g_poseStamp = new unsigned int[SNAP_MAXID];
		memset(g_poseStamp, 0, SNAP_MAXID * sizeof(unsigned int));
		g_poseAt = new unsigned int[SNAP_MAXID];
		memset(g_poseAt, 0, SNAP_MAXID * sizeof(unsigned int));
		g_slideTic = new int[SNAP_MAXID];
		memset(g_slideTic, 0, SNAP_MAXID * sizeof(int));
		g_mirrorEventSeq = new BYTE[SNAP_MAXID];
		memset(g_mirrorEventSeq, 0, SNAP_MAXID);
		g_hidLegacy = new BYTE[SNAP_MAXID];
		memset(g_hidLegacy, 0, SNAP_MAXID);
		g_hidAddedFlags = new DWORD[SNAP_MAXID];
		memset(g_hidAddedFlags, 0, SNAP_MAXID * sizeof(DWORD));
		g_hidRelinkPending = new BYTE[SNAP_MAXID];
		memset(g_hidRelinkPending, 0, SNAP_MAXID);
		g_mirrorBurrowing = new BYTE[SNAP_MAXID];
		memset(g_mirrorBurrowing, 0, SNAP_MAXID);
		g_mirrorDeathEntry = new BYTE[SNAP_MAXID];
		memset(g_mirrorDeathEntry, 0, SNAP_MAXID);
		g_hot = new GhostHot[SNAP_MAXID];
		memset(g_hot, 0, SNAP_MAXID * sizeof(GhostHot));
		g_mirrorWireTid = new SDWORD[SNAP_MAXID];
		for (unsigned int i = 0; i < SNAP_MAXID; ++i)
			g_mirrorWireTid[i] = SNAP_TID_UNTAKEN;
		g_mirrorWireFlags = new SnapMirrorFlagsTaken[SNAP_MAXID];
		memset(g_mirrorWireFlags, 0, SNAP_MAXID * sizeof(SnapMirrorFlagsTaken));
		g_mirrorWireSize = new SnapMirrorSizeTaken[SNAP_MAXID];
		memset(g_mirrorWireSize, 0, SNAP_MAXID * sizeof(SnapMirrorSizeTaken));
		g_mirrorWireLooks = new SnapMirrorLooksTaken[SNAP_MAXID];
		memset(g_mirrorWireLooks, 0, SNAP_MAXID * sizeof(SnapMirrorLooksTaken));
		g_stLastAppearTic = new int[SNAP_MAXID];
		memset(g_stLastAppearTic, 0, SNAP_MAXID * sizeof(int));
		for (unsigned int i = 0; i < SNAP_MAXID; ++i)
			g_mirror[i] = NULL;
	}
}

// A pending snapshot point sound, by NetID and point, never a pointer.
struct GhostPointSound
{
	unsigned int	netID;
	fixed_t			x, y, z;
	int				channel;
	int				soundId;
	int				queuedTic;
};
static TArray<GhostPointSound> g_pointSounds;

//*****************************************************************************
//	COSMETIC EVENTS (design doc 6.3)
//
// The client's own copy of each routed spawn, run forward by its age.

static TMap<DThinker*, BYTE>	g_cosOwed;			// fresh copies still owed their age
static unsigned int				g_cosOwedNext = 0;	// what a spawn now is owed
static bool						g_cosFlagNext = false;	// the next spawn is a flagged copy
bool							g_bSnapCatchUp = false;
static unsigned int				g_cosSoundsHeld = 0;
struct CosSoundStarted
{
	AActor*	actor;
	int		soundId;
};
static TArray<CosSoundStarted>	g_cosSoundsStarted;	// this catch-up's CHAN_AUTO starts
static unsigned int				g_cosEvents = 0, g_cosCopies = 0, g_cosPlain = 0, g_cosBloodEvents = 0;
static unsigned int				g_cosNoClass = 0, g_cosBadState = 0, g_cosNoOriginator = 0, g_cosOtherMap = 0;
static unsigned int				g_cosCatchUpTicks = 0;
static TMap<const PClass*, unsigned int>	g_cosByClass;	// copies this window

// TMap leaves a new plain value uninitialized.
static void ghost_CountClass(TMap<const PClass*, unsigned int>& counts, const PClass* pType)
{
	unsigned int* pCount = counts.CheckKey(pType);
	if (pCount != NULL)
		++*pCount;
	else
		counts[pType] = 1;
}

// The three largest counts, " Name n" each, and the map cleared.
static FString ghost_TopClasses(TMap<const PClass*, unsigned int>& counts)
{
	FString top;
	for (unsigned int n = 0; n < 3; ++n)
	{
		const PClass* pBest = NULL;
		unsigned int best = 0;
		TMapIterator<const PClass*, unsigned int> it(counts);
		TMap<const PClass*, unsigned int>::Pair* pPair;
		while (it.NextPair(pPair))
			if (pPair->Value > best)
			{
				best = pPair->Value;
				pBest = pPair->Key;
			}
		if (pBest == NULL)
			break;
		top.AppendFormat(" %s %u", pBest->TypeName.GetChars(), best);
		counts.Remove(pBest);
	}
	counts.Clear();
	return top.IsEmpty() ? FString(" none") : top;
}

static void cos_Owe(AActor* pActor, unsigned int age)
{
	if ((pActor != NULL) && (age > 0))
		g_cosOwed.Insert(pActor, (BYTE)age);
}

//*****************************************************************************
//	MIRROR SPAWNS (design doc 6.3)
//
// A mirror runs the client-side spawner actions of the states it enters.

bool g_bSnapMirrorSpawns = false;

static const unsigned int MS_MAXOWED = 8;	// as the per-frame advance's clamp

// [Kaori-Chani] What a step on server tic `tic` spawns is owed: by the mirrors' clock, as the
// newest snapshot's tic halts and leaps where datagrams are lost or late.
static unsigned int ms_Owed(int tic)
{
	return ComputeStepOwed(g_mirrorClock, tic, MS_MAXOWED);
}

// The ring (SnapMsRing) and what the mirror needs beside it.
struct MsRing : SnapMsRing<const FState*>
{
	const PClass*	type;
	int				lastAnim;		// gametic of the last per-frame advance
	bool			bSeed;			// not animating until now: the next record seeds
	bool			bFresh;			// [Kaori-Chani] made this life, no gap re-seeding it since
	int				seedTic;		// [Kaori-Chani] gametic of its last seed
	int				seedClock;		// [Kaori-Chani] and the newest server tic told by then
	int				clockTic;		// [Kaori-Chani] its animation's server tic, for draws
	int				firstTic;		// [MGOOOOOO] the last server tic of its actor's first one's entries
	// [Kaori-Chani] Its actor's first mirror here, with no copy before it, no record having set it.
	bool			bFirst;
	SnapMsReplay<const FState*>	replay;	// [Kaori-Chani] a resync's entries entered again
	unsigned int	id;				// [Kaori-Chani] the id it is kept for
	// [Doruk-Aksoy] The state its last record set and that record's own entry tic, exact where a walk's may be off.
	const FState*	toldState;
	int				toldEntry;
	// [Doruk-Aksoy] The entry tic of the newest record ms_Classify called an entry of its own, no resync.
	int				passTic;
	// [Kaori-Chani] The state its walk stopped in as a Stop came next, and the tic it was due.
	const FState*	stopState;
	int				stopTic;
	int				overTic;		// [MGOOOOOO] the tic the server told its actor ended on, 0 for none (TakeEnded)
	// [Kaori-Chani] What it ran before its ring last started over, or its actor's last mirror did
	// (ComputeMsKeepRuns).
	SnapMsRing<const FState*>	kept;
};
// [Kaori-Chani] Each id's ring, for mirror-run classes, made once and kept at its address.
static MsRing **							g_msRingOf = NULL;
// [Kaori-Chani] The rings in use, and those an id let go, kept for the next made.
static unsigned int							g_msRingCount = 0;
static TArray<MsRing *>						g_msRingFree;

// [Kaori-Chani] An id's ring, NULL for none.
static inline MsRing * ms_RingOf(unsigned int id)
{
	return ((g_msRingOf != NULL) && (id < SNAP_MAXID)) ? g_msRingOf[id] : NULL;
}

// [Kaori-Chani] A zeroed ring for an id, its own or a kept one where there is one.
static MsRing * ms_RingMake(unsigned int id)
{
	if (g_msRingOf == NULL)
	{
		g_msRingOf = new MsRing *[SNAP_MAXID];
		memset(g_msRingOf, 0, SNAP_MAXID * sizeof(MsRing *));
	}
	MsRing * pRing = g_msRingOf[id];
	if (pRing == NULL)
	{
		if (g_msRingFree.Pop(pRing) == false)
			pRing = new MsRing;
		g_msRingOf[id] = pRing;
		++g_msRingCount;
	}
	memset(pRing, 0, sizeof(*pRing));
	pRing->id = id;
	return pRing;
}

// [Kaori-Chani] What a mirror that went had run, for one made again for the same actor, by id: the
// occupant's generation, the last pass's tic and when it went.
struct MsRunsWere
{
	const PClass*				type;
	unsigned int				gen;
	int							passTic;
	int							wentTic;
	SnapMsRing<const FState*>	kept;
};
static TMap<unsigned int, MsRunsWere>		g_msRunsWere;
// [Kaori-Chani] For as long as an end tells its way back and is kept to tell, and some to spare.
static const int MS_RUNS_KEPT = 5 * TICRATE;

// [Kaori-Chani] An id's ring let go, kept for the next made.
static void ms_RingDrop(unsigned int id)
{
	MsRing * const pRing = ms_RingOf(id);
	if (pRing == NULL)
		return;
	g_msRingOf[id] = NULL;
	g_msRingFree.Push(pRing);
	--g_msRingCount;
}

// [Kaori-Chani] Every id's ring let go, as a map's end or a cleared table does.
static void ms_RingClearAll()
{
	for (unsigned int id = 0; (g_msRingCount > 0) && (id < SNAP_MAXID); ++id)
		ms_RingDrop(id);
}
// [Doruk-Aksoy] The entry chain a new mirror of each id ran the client scripts of, so a mirror made again for it runs that entry no second time.
struct MsEntryRan
{
	const PClass*	type;
	bool			bDeath;
	int				entryTic;
};
static TMap<unsigned int, MsEntryRan> g_msEntryRan;

// [MGOOOOOO] The actor whose first tic each id's mirrors last answered for, so one made again for it runs that tic no second time.
struct MsLeadInRan
{
	const PClass*	type;
	unsigned int	generation;
};
static TMap<unsigned int, MsLeadInRan> g_msLeadInRan;

// [MGOOOOOO] The spawner actions legacy copies ran before their mirrors came, the newest MS_COPYRUNS of them, each with the gametic it ran on.
struct MsCopyRun
{
	const AActor*	pCopy;
	const FState*	state;
	int				tic;
	unsigned int	id;
};
static const unsigned int MS_COPYRUNS = 256;
static MsCopyRun g_msCopyRuns[MS_COPYRUNS];
static unsigned int g_msCopyRunCount = 0;	// all ever noted, the k-th kept at k % MS_COPYRUNS
bool g_bSnapCopyWatch = false;

// [Doruk-Aksoy] features/client-setup: each mirror made this frame whose class has a ClientSetup walk, by id, run once its first record is taken.
static TMap<unsigned int, AActor*> g_csDue;


// [Kaori-Chani] A fast projectile or smoking mirror's trail: the mirror it is kept for, where and
// on which tic its last drawn advance ended, the distance past its last spawn, and the smoke count.
struct GhostTrail
{
	const AActor*	pMirror;
	fixed_t			from[3];
	int				tic;
	double			carry;
	int				smoke;
	// [Kaori-Chani] Whether it flew then, and which way it went.
	bool			bFlew;
	double			went[2];
	bool			bHeld;		// [Kaori-Chani] at its path's stop then
};
static TMap<unsigned int, GhostTrail>		g_trails;		// by id, fast projectiles and smoke

// [Kaori-Chani] A mirror of a missile run through its shooter's lag: its flight, how far back the
// muzzle was from its first place, when, whether it had died, and the tic it got to its path, or 0.
struct GhostFlightAt
{
	const AActor*	pMirror;
	SnapGhostFlight	told;
	double			lag[3];
	unsigned int	startMS;
	bool			bDied;
	int				overTic;
};
static TMap<unsigned int, GhostFlightAt>	g_flights;		// by id, till they get there
// [Kaori-Chani] By id, the generation of the occupant whose end a mirror last ran, and the mirror
// running one now (ended.md).
static TMap<unsigned int, unsigned int>		g_endsRan;
// [Kaori-Chani] The generation of each id's last mirror that went, as one made again for the same
// actor may have its Death run already.
static TMap<unsigned int, unsigned int>		g_msAgain;
// [MGOOOOOO] The gametic each id was given to a body that had another (NoteBodyMoved), whose Death this client saw under that.
static TMap<unsigned int, int>				g_msMoved;
// [Doruk-Aksoy] The server tic of the last Death each id ran the told way of (ms_RunWay).
static TMap<unsigned int, int>				g_waysRan;
// [Doruk-Aksoy] The mirror whose set goes on from a told way, whose jumps the server took none of until it rests.
static const AActor*						g_msWayDone = NULL;
static const AActor*						g_msEnding = NULL;
// [Kaori-Chani] Its turns still to take, whether its record told any, and whether it met its Stop.
static unsigned int							g_msTurns = 0;
static bool									g_msTurnsTold = false, g_msEndOver = false;
// [Kaori-Chani] Set while a flight's tics are replayed, whose marks are as new as the mirror.
static bool									g_msFresh = false;

static GhostFlightAt* ghost_FlightOf(unsigned int id, const AActor* pMirror)
{
	GhostFlightAt* const pFlight = (g_flights.CountUsed() > 0) ? g_flights.CheckKey(id) : NULL;
	return ((pFlight != NULL) && (pFlight->pMirror == pMirror)) ? pFlight : NULL;
}
static TMap<const PClass*, unsigned int>	g_msByClass;	// spawned this window
static int									g_msSetOwed = -1;	// ghost_SetStateSafe spawns, owed this
static bool									g_msSetOnPath = false;	// [Kaori-Chani] by MsSetPlace
// [Doruk-Aksoy] features/subtic: the phase and carry of the record being handled (subPhase 0 for none told), whether a set took them, and the state its set enters.
struct GhostToldSubTic
{
	bool			bOn;
	bool			bTaken;
	BYTE			subPhase;
	BYTE			subCarry;
	const FState*	pState;
};
static GhostToldSubTic						g_toldSubTic = { false, false, 0, 0, NULL };
// [Doruk-Aksoy] features/subtic: ghost_SetStateSafe enters the state the record rests in.
static bool									g_bToldRests = false;

// [Doruk-Aksoy] features/subtic: the record's told phase and carry onto a mirror on its state, a record telling none leaving no carry; bExact keeps a carry the wire's rounding agrees with.
static void ghost_TakeToldSubTic(AActor* pActor, bool bExact)
{
	if ((g_toldSubTic.bOn == false) || g_toldSubTic.bTaken)
		return;
	g_toldSubTic.bTaken = true;
	const int carry = (g_toldSubTic.subPhase != 0) ? ComputeToldCarry(g_toldSubTic.subCarry) : 0;
	if (g_toldSubTic.subPhase != 0)
		zx::subtic::SetActorPhase(pActor, ComputeToldPhase(g_toldSubTic.subPhase));
	const int now = zx::subtic::ActorCarry(pActor);
	if ((now != carry) && ((bExact == false) || ComputeCarryOffTold(now, (BYTE)(carry >> 8))))
		zx::subtic::SetActorCarry(pActor, carry);
}
static unsigned int g_msActions = 0, g_msSpawned = 0, g_msOwedTics = 0;
static unsigned int g_msJump = 0, g_msResync = 0, g_msHold = 0, g_msSeed = 0;
static unsigned int g_msBehind = 0, g_msUndecided = 0, g_msHard = 0, g_msUnnamed = 0;
// [Kaori-Chani] Runs a mirror refused as made already for their state's server tic.
static unsigned int g_msOnce = 0;

// The missile's target (design doc 9.3, Known limits): resolutions, and
// A_CustomMissile run by a mirror with none, by caster.
static AActor*								g_msSelf = NULL;	// the mirror ms_SetStateSpawning runs
static bool									g_msRunTurns = false;	// [MGOOOOOO] and whether it takes its run's turns too
// [Kaori-Chani] The mirror whose advance step may draw a synced A_Jump, that step's server tic,
// and the mirror's id, 0 where the step's caller had none to give.
static AActor*								g_msDrawFor = NULL;
static int									g_msDrawTic = 0;
// [Kaori-Chani] The server tic the last set of a mirror with no ring left its walk at, or INT_MIN.
static int									g_msSetClock = INT_MIN;
// [Kaori-Chani] The tic of the capture behind the record ms_RecordSet sets, whose tics left in the
// state count the frozen ones to it.
static int									g_msToldTic = 0;
static unsigned int							g_msDrawId = 0;

// [Kaori-Chani] The id of the mirror a step draws for, the step's own, else looked up; NULL: none.
static const unsigned int * ms_DrawId(const AActor * pActor)
{
	return (g_msDrawId != 0) ? &g_msDrawId : g_mirrorIdOf.CheckKey(pActor);
}
static unsigned int g_tgtAtEnter = 0, g_tgtLate = 0, g_tgtNever = 0;
static unsigned int g_tgtNoneMissile = 0, g_tgtNoneOther = 0, g_tgtNoneUnknown = 0;
// [Kaori-Chani] A missile action aimed at a pointer the snapshot never carries (ComputeAimNeed).
static unsigned int g_tgtNeverHeld = 0;
// [Kaori-Chani] A trail aimed back along its missile for a target gone (MirrorTrailAim).
static unsigned int g_tgtFellBack = 0;
// [Kaori-Chani] The point a fallen-back trail aims at, a hidden MapSpot kept for the map.
static TObjPtr<AActor> g_msAimPoint;
// [Kaori-Chani] How far back along the missile the point stands, so a spawn offset barely bends it.
static const int64_t SNAP_TRAIL_REACH = (int64_t)4096 << FRACBITS;
static TMap<const PClass*, unsigned int>	g_tgtNoneByClass;

enum { MS_SEED, MS_RESYNC, MS_BEHIND, MS_UNDECIDED, MS_JUMP };

// [Kaori-Chani] The trail fallback's verdict for the mirror running its action, by its aim.
static SnapTrailAim ms_TrailAim(AActor* pSelf, int need)
{
	return ComputeTrailFallback((pSelf != NULL) && (pSelf == g_msSelf),
		(pSelf != NULL) && ((pSelf->flags & MF_MISSILE) != 0), need,
		(pSelf != NULL) && (pSelf->target != NULL), (pSelf != NULL) ? pSelf->velx.Raw() : 0,
		(pSelf != NULL) ? pSelf->vely.Raw() : 0, (pSelf != NULL) ? pSelf->velz.Raw() : 0,
		SNAP_TRAIL_REACH);
}

AActor* zx::netsnapshot::MirrorTrailAim(AActor* pSelf, int aimMode, int ptr)
{
	const SnapTrailAim aim = ms_TrailAim(pSelf, ComputeAimNeed(true, aimMode, true, ptr));
	if (aim.use == false)
		return NULL;
	AActor* pPoint = g_msAimPoint;
	if (pPoint == NULL)
	{
		// [Kaori-Chani] Made outside the mirror's spawn scope, so neither counted nor owed tics.
		const bool bSpawns = g_bSnapMirrorSpawns;
		const unsigned int owed = g_cosOwedNext;
		g_bSnapMirrorSpawns = false;
		g_cosOwedNext = 0;
		pPoint = Spawn("MapSpot", pSelf->x, pSelf->y, pSelf->z, NO_REPLACE);
		g_bSnapMirrorSpawns = bSpawns;
		g_cosOwedNext = owed;
		if (pPoint == NULL)
			return NULL;
		pPoint->NetworkFlags |= NETFL_CLIENTSIDEONLY;
		g_msAimPoint = pPoint;
	}
	// [Kaori-Chani] Unlinked (+NOSECTOR, +NOBLOCKMAP), so it moves by its coordinates alone.
	pPoint->x = pSelf->x + fixed_t::FromRaw(aim.dx);
	pPoint->y = pSelf->y + fixed_t::FromRaw(aim.dy);
	pPoint->z = pSelf->z + fixed_t::FromRaw(aim.dz);
	++g_tgtFellBack;
	return pPoint;
}

AActor* zx::netsnapshot::MirrorAimRef(AActor* pSelf, AActor* pRef, int aimMode, int ptr)
{
	if (pRef == NULL)
		return MirrorTrailAim(pSelf, aimMode, ptr);
	if ((pRef->player == NULL) || (pSelf == NULL) || ((pSelf->NetworkFlags & NETFL_MIRROR) == 0))
		return pRef;
	AActor* const pDrawn = DrawnPlayerActor((int)(pRef->player - players));
	return (pDrawn != NULL) ? pDrawn : pRef;
}

// [Doruk-Aksoy] features/subtic: a state pTimed plays sped in its fewest whole tics, so a doubt still reaches.
static int ms_SpedTics(const AActor* pTimed, const FState* p)
{
	return ((p->Tics >= 0) && zx::subtic::ActorStateSped(pTimed, p))
		? (int)(zx::subtic::ActorStateRaw(pTimed, p) >> 16) : p->Tics;
}

namespace {
// [Doruk-Aksoy] The engine's states for ComputeMsReachesBranching, a synced A_Jump's targets those its drawer may jump to.
struct MsBranchOps
{
	AActor* pDrawer;
	const FState* Next(const FState* p) const { return p->GetNextState(); }
	int Tics(const FState* p) const { return ms_SpedTics(pDrawer, p); }
	bool Timed(const FState* p) const { return p->IsTimed(); }
	int Targets(const FState* p, const FState** pOut, int max) const
	{
		if (IsJumpDrawState(p) == false)
			return 0;
		FState* targets[SNAP_MS_BRANCH_TARGETS];
		const int n = JumpDrawStates(p, pDrawer, targets, MIN(max, SNAP_MS_BRANCH_TARGETS));
		for (int k = 0; k < n; ++k)
			pOut[k] = targets[k];
		return n;
	}
};

// [MGOOOOOO] The same in no more tics than written, as a run from another phase plays a state below a slowed label at its own speed.
struct MsShortestOps : MsBranchOps
{
	int Tics(const FState* p) const { return MIN(p->Tics, MsBranchOps::Tics(p)); }
};
}

// [Kaori-Chani] The fewest tics between two entries of p by its own walk: its duration, or a
// zero-tic state's next timed one's, negative for one that never ends.
// [MGOOOOOO] With pDrawer, of all a synced A_Jump on that chain may lead it to, as a loop such a jump shortens comes round sooner.
static int ms_Shortest(const FState* p, AActor* pDrawer)
{
	MsShortestOps ops;
	ops.pDrawer = pDrawer;
	int steps = 0;
	const int least = ComputeMsFirstStay(p, INT_MAX, ops, SNAP_MS_BRANCH_DEPTH, steps);
	return (least < SNAP_MS_FOREVER) ? least : ((least == SNAP_MS_FOREVER) ? -1 : 0);
}

// [Kaori-Chani] Whether entering p runs an action a mirror makes, in p or the zero-tic states
// SetState passes after it, a setter of pActor's told user variables among them.
// [Doruk-Aksoy] features/subtic: walked by real time at the mirror's speeds from its carry, as far as this tic's SetState goes.
static bool ms_RunsAhead(const FState* p, const AActor* pActor)
{
	zx::subtic::FrameWalk walk(pActor, zx::subtic::FrameWalk::FromCarry);
	for (unsigned int n = 0; (n < SNAP_MS_RING) && (p != NULL); ++n, p = p->GetNextState())
	{
		// [Doruk-Aksoy] A range check's frame holds too, as its jump runs the target's spawners.
		if (IsSpawnerState(p) || IsJumpDrawState(p) || IsMirrorCheckState(p) || MirrorRunsSetter(pActor, p))
			return true;
		if (walk.Passes(p) == false)
			return false;
	}
	return false;
}

static bool ms_LapsWithin(const AActor* pActor, const FState* p, int apart, bool bTold = false);
static int ms_TicsApart(const AActor* pActor, int from, int to);

// [Doruk-Aksoy] ms_RunsOnce's slack for pState, under the lap of a loop only a jump closes, asked only of a run it would refuse from before the pass a record told or on its entry's tic, as on one pass the full slack stops a second run.
// [Kaori-Chani] `runs` its own or those it kept, `passTic` its last pass's.
static int ms_RunSlack(const SnapMsRing<const FState*>& runs, int passTic, const AActor* pActor,
	const FState* pState)
{
	const int slack = ComputeMsRunSlack(ms_Shortest(pState, g_msSelf));
	const int ran = ComputeMsRanClock(runs, pState);
	const bool bLapped = (ran <= passTic) && (g_msDrawTic >= passTic)
		&& (ran < g_msDrawTic) && (ran >= g_msDrawTic - slack)
		&& ms_LapsWithin(pActor, pState, g_msDrawTic - ran);
	return ComputeMsLappedSlack(slack, ran, g_msDrawTic, bLapped);
}

// [Kaori-Chani] Whether the mirror a step or a record's set runs takes pState's actions, once for
// the server tic its draw clock gives (ComputeMsRunOnce); any other run takes them.
static bool ms_RunsOnce(const FState* pState)
{
	if ((g_msSelf == NULL) || (g_msSelf != g_msDrawFor))
		return true;
	const unsigned int* const pId = ms_DrawId(g_msSelf);
	MsRing* const pRing = (pId != NULL) ? ms_RingOf(*pId) : NULL;
	if ((pRing == NULL) || (pRing->type != g_msSelf->GetClass()))
		return true;
	if (ComputeMsPastEnd(pRing->overTic, g_msDrawTic))
		return false;
	// [Doruk-Aksoy] features/subtic: at its place in the tic, so a fraction's second lap of one tic runs too.
	const int place = ComputeMsEntryPlace(g_bToldRests && (pState == g_toldSubTic.pState),
		zx::subtic::g_enteredPlace);
	// [Kaori-Chani] Nor one it ran before its ring started over, or its actor's last mirror did.
	SnapMsReplay<const FState*> none;
	none.next = none.count = 0;
	const bool bRuns = ComputeMsRunOnce(*pRing, pRing->replay, pState, g_msDrawTic,
			ms_RunSlack(*pRing, pRing->passTic, g_msSelf, pState), place)
		&& ((pRing->kept.count == 0) || ComputeMsRunOnce(pRing->kept, none, pState, g_msDrawTic,
			ms_RunSlack(pRing->kept, pRing->passTic, g_msSelf, pState), place));
	// [Kaori-Chani] The decision's line for fua_snap_debug_jumplog, the state with its draw tic.
	if (fua_snap_debug_jumplog)
		Printf("[jumpdraw] mirror id %u gametic %d once state %d clock %d runs %d\n", *pId,
			gametic, (int)QStateForState(g_msSelf->GetClass(), const_cast<FState*>(pState)),
			g_msDrawTic, bRuns ? 1 : 0);
	return bRuns;
}

// [Doruk-Aksoy] Whether a mirror may work a frame's parameters out: they run no special, or the frame is a CLIENTSIDE script's.
static bool ms_ParamsSafe(const FState* pState)
{
	return IsClientScriptState(pState) || (StateRunsSpecial(pState) == false);
}

// [Doruk-Aksoy] Counts the A_Jump calls of a frame this mirror refuses, but for a ClientSetup's own, which the server never runs.
static void ms_SkipDraws(const FState* pState)
{
	unsigned int id = 0;
	int tic = 0;
	if ((pState->FuaClientSetup == 0) && MirrorDrawTic(g_msSelf, id, tic))
		SkipJumpDraws(id, tic, pState);
}

bool zx::netsnapshot::MirrorSpawnAction(const FState* pState)
{
	// [Kaori-Chani] Asked of every state entered, so a resync's replay keeps its place.
	const bool bOnce = ms_RunsOnce(pState);
	// [MGOOOOOO] A turn between its spawns, whether or not those run again.
	if (g_msRunTurns && IsTurnState(pState))
		return true;
	// [Kaori-Chani] And a synced A_Jump's frame, whose draw jumps where the server's did, and a
	// setter of the user variables props carry, as its readers read its write.
	const bool bSetter = (g_msSelf != NULL) && MirrorRunsSetter(g_msSelf, pState);
	// [Doruk-Aksoy] And a range check a 3.3 client ran on its own copy.
	const bool bCheck = IsMirrorCheckState(pState);
	const bool bSpawner = (bCheck == false)
		&& (IsSpawnerState(pState) || IsJumpDrawState(pState) || bSetter);
	const bool bRuns = bSpawner || bCheck;
	const bool bOk = bRuns && ComputeMirrorRunsAction(bSpawner, bCheck, ms_ParamsSafe(pState));
	// [Doruk-Aksoy] One refused as run already was counted by that run.
	if ((bOk == false) && bOnce)
		ms_SkipDraws(pState);
	if (bRuns == false)
		return false;
	// [Kaori-Chani] A run the mirror made already for this state's server tic is refused, counted.
	if (bOk && (bOnce == false))
	{
		++g_msOnce;
		return false;
	}
	if (bOk)
	{
		// [Kaori-Chani] A set held for the clock goes on before an action past its tic reads it.
		const unsigned int* const pUvId = ((g_msSelf != NULL) && (g_uvMirrors.CountUsed() != 0))
			? g_mirrorIdOf.CheckKey(g_msSelf) : NULL;
		if (pUvId != NULL)
			ghost_UvReach(g_msSelf, *pUvId, ghost_UvDone(g_msSelf, *pUvId));
		// [Kaori-Chani] A setter's draws are marked before its parameters are worked out.
		if (bSetter)
			MarkMirrorUserWrite();
		++g_msActions;
		// [Doruk-Aksoy] A range or sight check aims at nothing.
		if (bCheck)
			return true;
		// Counted only where the action would have spawned with what it aims at.
		if (g_msSelf != NULL)
		{
			const int need = MissileNeedsAim(g_msSelf, pState);
			const bool bNoTarget = (g_msSelf->target == NULL);
			// [Kaori-Chani] A moving missile falls back instead, counted in MirrorTrailAim.
			const bool bFallsBack = (need == SNAP_AIM_TARGET) && ms_TrailAim(g_msSelf, need).use;
			if ((need == SNAP_AIM_TARGET) && bNoTarget && (bFallsBack == false))
			{
				if (g_msSelf->flags & MF_MISSILE)
					++g_tgtNoneMissile;
				else
					++g_tgtNoneOther;
				ghost_CountClass(g_tgtNoneByClass, g_msSelf->GetClass());
			}
			else if (need == SNAP_AIM_NEVER)
			{
				++g_tgtNeverHeld;
				ghost_CountClass(g_tgtNoneByClass, g_msSelf->GetClass());
			}
			else if ((need == SNAP_AIM_UNKNOWN) && bNoTarget)
				++g_tgtNoneUnknown;
		}
	}
	return bOk;
}

bool zx::netsnapshot::CopyLeavesToMirror(const AActor* pCopy, const FState* pState)
{
	if ((pCopy->NetID == 0) || (IsSpawnerState(pState) == false) || (ms_ParamsSafe(pState) == false))
		return false;
	// [MGOOOOOO] One spawned behind its mirror, as a resent command makes it, is hidden only by the next frame.
	if (((pCopy->STFlags & STFL_SNAPGHOSTHIDDEN) != 0) || (MirrorForNetID(pCopy->NetID, false) != NULL))
		return true;
	const MsCopyRun run = { pCopy, pState, gametic, pCopy->NetID };
	g_msCopyRuns[g_msCopyRunCount++ % MS_COPYRUNS] = run;
	return false;
}

// [MGOOOOOO] Whether id's legacy copy ran pState itself lately, as one whose enter never came goes on doing.
static bool ms_CopyRan(unsigned int id, const FState* pState)
{
	const unsigned int kept = MIN<unsigned int>(g_msCopyRunCount, MS_COPYRUNS);
	for (unsigned int k = g_msCopyRunCount - kept; k != g_msCopyRunCount; ++k)
	{
		const MsCopyRun& run = g_msCopyRuns[k % MS_COPYRUNS];
		if ((run.id == id) && (run.state == pState) && (gametic - run.tic <= SNAP_MS_CATCHUP))
			return true;
	}
	return false;
}

// [MGOOOOOO] What id's legacy copy ran lately, before this new mirror came, goes in its ring as run on the server tics it was told for.
static void ms_TakeCopyRuns(unsigned int id, MsRing& ring)
{
	const AActor* const pCopy = g_ActorNetIDList.findPointerByID((unsigned short)id);
	if (pCopy == NULL)
		return;
	const unsigned int kept = MIN<unsigned int>(g_msCopyRunCount, MS_COPYRUNS);
	for (unsigned int k = g_msCopyRunCount - kept; k != g_msCopyRunCount; ++k)
	{
		const MsCopyRun& run = g_msCopyRuns[k % MS_COPYRUNS];
		if ((run.pCopy == pCopy) && (run.tic >= pCopy->fua_spawnTic) && (gametic - run.tic <= SNAP_MS_CATCHUP))
			ComputeMsPush(ring, run.state, run.tic, NewestGameTic() - 1 - (gametic - run.tic), true);
	}
}

// [MGOOOOOO] Whether id's legacy copy ran its own first tic, shown until a mirror came, as PostBeginPlay marks an actor until its tick; a fast projectile's tick leaves that mark, its runs known by the notes above.
static bool ms_CopyTicked(unsigned int id)
{
	const AActor* const pCopy = g_ActorNetIDList.findPointerByID((unsigned short)id);
	return (pCopy != NULL) && ((pCopy->ObjectFlags & OF_JustSpawned) == 0) && ((pCopy->flags7 & MF7_HANDLENODELAY) == 0);
}

bool zx::netsnapshot::MirrorDrawTic(const AActor* pActor, unsigned int& id, int& tic)
{
	if ((g_bSnapMirrorSpawns == false) || (pActor == NULL) || (pActor != g_msDrawFor))
		return false;
	const unsigned int* const pId = ms_DrawId(pActor);
	if ((pId == NULL) || (*pId == 0) || (*pId >= SNAP_MAXID))
		return false;
	id = *pId;
	tic = g_msDrawTic;
	return true;
}

// [Kaori-Chani] The game tic a mirror's user-variable write stands at: its step's or record set's,
// else its clock's, else the newest told, with which of the three in ppFrom.
static int ghost_UvTic(const AActor* pMirror, unsigned int id, const char** ppFrom)
{
	unsigned int drawId = 0;
	int tic = 0;
	const char* pFrom = "draw";
	const MsRing* const pRing = ms_RingOf(id);
	if (MirrorDrawTic(pMirror, drawId, tic) == false)
	{
		const bool bClock = (pRing != NULL) && (pRing->type == pMirror->GetClass());
		pFrom = bClock ? "clock" : "newest";
		tic = bClock ? pRing->clockTic : NewestGameTic();
	}
	if (ppFrom != NULL)
		*ppFrom = pFrom;
	return tic;
}

// [Kaori-Chani] Whether a mirror's told words wait for its clock to reach their tic.
static bool ghost_UvWaits(unsigned int id)
{
	const UvMirror* const pUv = (g_uvMirrors.CountUsed() > 0) ? g_uvMirrors.CheckKey(id) : NULL;
	return (pUv != NULL) && pUv->bKept && ((pUv->bTold == false) || (pUv->toldTic < pUv->keptTic));
}

// [Kaori-Chani] The last game tic a mirror's actions ran through, which a set true at it waits for:
// the one before its step's or record set's, its clock's, or the one before the newest told.
static int ghost_UvDone(const AActor* pMirror, unsigned int id)
{
	const char* pFrom = NULL;
	const int tic = ghost_UvTic(pMirror, id, &pFrom);
	return (strcmp(pFrom, "clock") == 0) ? tic : tic - 1;
}

// [Kaori-Chani] A mirror's ring clock for the user-word lines, -1 for one without a ring.
static int ghost_UvClock(const AActor* pMirror, unsigned int id)
{
	const MsRing* const pRing = ms_RingOf(id);
	return ((pRing != NULL) && (pRing->type == pMirror->GetClass())) ? pRing->clockTic : -1;
}

// [Kaori-Chani] A mirror's state as the user-word lines name it, -1 for none.
static int ghost_UvState(const AActor* pMirror)
{
	return (pMirror->state != NULL)
		? (int)QStateForState(pMirror->GetClass(), (FState*)pMirror->state) : -1;
}

// [Kaori-Chani] An id's kept words as index=value pairs for the user-word lines, the first 16.
static FString ghost_UvWordsText(unsigned int id)
{
	FString text;
	const TArray<BYTE>* const pWords = g_ghostWords.CheckKey(id);
	const unsigned int n = (pWords != NULL) ? pWords->Size() / 6 : 0;
	for (unsigned int t = 0; (t < n) && (t < 16); ++t)
		text.AppendFormat(" %u=%d", (unsigned int)Read16(&(*pWords)[6 * t]),
			(int)Read32(&(*pWords)[6 * t + 2]));
	if (n > 16)
		text.AppendFormat(" (+%u)", n - 16);
	return (n != 0) ? text : FString(" none");
}

// [Kaori-Chani] A set's line for fua_snap_debug_jumplog as it comes: its tic, the mirror's clock,
// the newest told, and the words kept.
static void ghost_UvSetLog(unsigned int id, int gameTic)
{
	if (fua_snap_debug_jumplog == false)
		return;
	AActor* const pMirror = ((g_mirror != NULL) && (id < SNAP_MAXID))
		? (AActor*)g_mirror[id] : NULL;
	Printf("[jumpdraw] mirror id %u gametic %d user set tic %d clock %d newest %d kept, words%s\n",
		id, gametic, gameTic, (pMirror != NULL) ? ghost_UvClock(pMirror, id) : -1,
		NewestGameTic(), ghost_UvWordsText(id).GetChars());
}

// [Kaori-Chani] Puts an id's kept words on its mirror once tic reaches theirs: the class's words,
// the told ones over them, then the mirror's own writes since that tic, again in order.
static void ghost_UvReach(AActor* pMirror, unsigned int id, int tic)
{
	UvMirror* const pUv = g_uvMirrors.CheckKey(id);
	if ((pUv == NULL) || (pUv->bKept == false) || (pUv->bTold && (pUv->toldTic >= pUv->keptTic)))
		return;
	if (ComputeUvHolds(pUv->keptTic, tic))
	{
		if (fua_snap_debug_jumplog && (pUv->bWaited == false))
			Printf("[jumpdraw] mirror id %u gametic %d user set tic %d held at %d\n", id, gametic,
				pUv->keptTic, tic);
		pUv->bWaited = true;
		return;
	}
	ghost_TakeUserVars(pMirror, id);
	SnapUvReplay replay;
	ComputeUvReplay(pUv->log, pUv->keptTic, replay);
	if (replay.bShort)
		++g_uvShort;
	g_uvReplaying = true;
	for (unsigned int k = 0; k < replay.count; ++k)
	{
		const UvRun& run = pUv->runs[replay.slot[k]];
		if (run.fn != NULL)
		{
			run.fn(pMirror, run.pWhat, run.index);
			++g_uvRerun;
		}
		else
		{
			memcpy((BYTE*)pMirror + run.offset, run.value, run.bytes);
			++g_uvByValue;
		}
	}
	g_uvReplaying = false;
	pUv->bTold = true;
	pUv->toldTic = pUv->keptTic;
	if (fua_snap_debug_jumplog)
		Printf("[jumpdraw] mirror id %u gametic %d user set tic %d applied at %d state %d, %u"
			" replayed%s\n", id, gametic, pUv->keptTic, tic, ghost_UvState(pMirror), replay.count,
			replay.bShort ? ", short" : "");
	if (pUv->bWaited)
		++g_uvHeld;
	pUv->bWaited = false;
	++g_uvApplied;
}

// [Kaori-Chani] A new mirror's words, told through the kept set's tic, with no writes of its own.
static void ghost_UvFresh(unsigned int id)
{
	UvMirror* const pUv = g_uvMirrors.CheckKey(id);
	if (pUv == NULL)
		return;
	ComputeUvLogClear(pUv->log);
	pUv->bTold = pUv->bKept;
	pUv->toldTic = pUv->keptTic;
	pUv->bWaited = false;
}

bool zx::netsnapshot::MirrorWritesUserVar(const AActor* pActor)
{
	if ((pActor == NULL) || ((pActor->NetworkFlags & NETFL_MIRROR) == 0) || g_uvReplaying)
		return true;
	const unsigned int* const pId = g_mirrorIdOf.CheckKey(pActor);
	const UvMirror* const pUv = (pId != NULL) ? g_uvMirrors.CheckKey(*pId) : NULL;
	if (pUv == NULL)
		return true;
	const char* pFrom = NULL;
	const int tic = ghost_UvTic(pActor, *pId, &pFrom);
	if (ComputeUvRuns(pUv->bTold, pUv->toldTic, tic))
		return true;
	++g_uvSkipped;
	if (fua_snap_debug_jumplog)
		Printf("[jumpdraw] mirror id %u gametic %d user write state %d tic %d (%s) told %d clock %d"
			" newest %d skipped\n", *pId, gametic, ghost_UvState(pActor), tic, pFrom,
			pUv->toldTic, ghost_UvClock(pActor, *pId), NewestGameTic());
	return false;
}

void zx::netsnapshot::MarkMirrorUserWrite()
{
	g_uvMark = FRandom::StaticDrawMark();
}

void zx::netsnapshot::NoteMirrorUserWrite(AActor* pActor, const void* pAt, unsigned int bytes,
	UvRerunFn fn, const void* pWhat, int index)
{
	if ((pActor == NULL) || ((pActor->NetworkFlags & NETFL_MIRROR) == 0) || g_uvReplaying)
		return;
	unsigned int first = 0, words = 0;
	const unsigned int* const pId = g_mirrorIdOf.CheckKey(pActor);
	if ((pId == NULL) || (UserVarWords(pActor->GetClass(), first, words) == false))
		return;
	const char* pFrom = NULL;
	const int tic = ghost_UvTic(pActor, *pId, &pFrom);
	UvMirror& uv = g_uvMirrors[*pId];
	UvRun& run = uv.runs[ComputeUvLogAdd(uv.log, tic)];
	// [Kaori-Chani] A value that drew is put back as it came, as a re-run would draw another.
	const bool bDrew = (FRandom::StaticDrawMark() != g_uvMark);
	run.fn = bDrew ? NULL : fn;
	run.pWhat = pWhat;
	run.index = index;
	run.offset = (unsigned int)((const BYTE*)pAt - (const BYTE*)pActor);
	run.bytes = (bytes < sizeof(run.value)) ? bytes : (unsigned int)sizeof(run.value);
	memcpy(run.value, pAt, run.bytes);
	++g_uvLogged;
	if (run.fn == NULL)
		++g_uvValueRuns;
	if (bDrew)
		++g_uvDrew;
	if (fua_snap_debug_jumplog)
	{
		DWORD v = 0;
		memcpy(&v, pAt, 4);
		Printf("[jumpdraw] mirror id %u gametic %d user write state %d tic %d (%s) told %d clock %d"
			" newest %d ran word %d value %d%s\n", *pId, gametic, ghost_UvState(pActor), tic, pFrom,
			uv.bTold ? uv.toldTic : -1, ghost_UvClock(pActor, *pId), NewestGameTic(),
			(int)((run.offset - first) / 4), (int)v,
			(run.fn != NULL) ? "" : (bDrew ? ", by value, drew" : ", by value"));
	}
}

// [Kaori-Chani] A spawn replay's tics for fua_snap_debug_jumplog, which nettracersmoke orders.
static void ms_JumpLog(unsigned int id, const char* pszWhat, int value)
{
	if (fua_snap_debug_jumplog)
		Printf("[jumpdraw] mirror id %u gametic %d %s %d\n", id, gametic, pszWhat, value);
}

// The mirror's ring, for a spawner class; NULL for any other.
// [Kaori-Chani] And a class with a frame it may draw A_Jump in, as its looks follow the draw.
static MsRing* ms_Ring(unsigned int id, const AActor* pActor)
{
	const PClass* const pType = pActor->GetClass();
	if (ClassMirrorRuns(pType) == false)
		return NULL;
	MsRing* pRing = ms_RingOf(id);
	if ((pRing != NULL) && (pRing->type == pType))
		return pRing;
	MsRing& ring = *ms_RingMake(id);
	ring.type = pType;
	ring.bSeed = true;
	ring.bFresh = true;
	ring.firstTic = SNAP_MS_NORUN;
	ring.toldState = NULL;
	ring.stopState = NULL;
	ring.passTic = INT_MIN;
	// [Kaori-Chani] One made again for the same actor has run what its last mirror did.
	const MsRunsWere* const pWere = g_msRunsWere.CheckKey(id);
	if ((pWere != NULL) && (pWere->gen == g_mirrorGen[id]) && (pWere->type == pType))
	{
		ring.kept = pWere->kept;
		ring.passTic = pWere->passTic;
	}
	return &ring;
}

// [MGOOOOOO] A walk's entry, which may push a run the server told of out of the ring.
static void ms_PushWalked(MsRing& ring, const FState* pState, int tic, int clock, bool ran, int pos = SNAP_MS_NOPOS)
{
	ComputeMsSpareTold(ring, ring.kept, pState);
	ComputeMsPush(ring, pState, tic, clock, ran, pos);
}

// pState and the zero-tic states SetState walked from it to pLand.
// [Kaori-Chani] Each on server tic clock, with whether its actions ran.
// [Doruk-Aksoy] With pPassed, the frames SetState reported it entered, as a fraction of a tic is passed or not by its carry.
// [MGOOOOOO] On whole tics too, as a synced A_Jump leaves the chain: the states past the jump never ran, and the ones it led to did.
static void ms_PushChain(MsRing& ring, const FState* pState, const FState* pLand, int tic,
	int clock, bool ran, const zx::subtic::PassedList* pPassed = NULL)
{
	if ((pPassed != NULL) && (pPassed->count > 0) && (pPassed->overflow == false)
		&& (pPassed->states[0] == pState))
	{
		for (int k = 0; k < pPassed->count; ++k)
			ms_PushWalked(ring, (const FState*)pPassed->states[k], tic, clock, ran,
				pPassed->subTic ? pPassed->positions[k] : SNAP_MS_NOPOS);
		return;
	}
	for (unsigned int n = 0; (n < SNAP_MS_RING) && (pState != NULL); ++n)
	{
		ms_PushWalked(ring, pState, tic, clock, ran);
		if ((pState == pLand) || pState->IsTimedWhole())
			break;
		pState = pState->GetNextState();
	}
	// [Kaori-Chani] A synced A_Jump's jump lands off the chain, where the record will name it, and
	// what ran on the way there is kept too, or a way its last record tells would run it again.
	if ((pLand == NULL) || (pState == pLand))
		return;
	for (int k = 0; ran && (pPassed != NULL) && (k < pPassed->count); ++k)
		if (ComputeMsRanClock(ring, (const FState*)pPassed->states[k]) < clock)
			ms_PushWalked(ring, (const FState*)pPassed->states[k], tic, clock, true);
	ms_PushWalked(ring, pLand, tic, clock, ran);
}

// [Kaori-Chani] The jump targets one early test has read, by state, as its walks cross the same
// states for the same mirror; emptied as each test begins.
struct MsDrawMemo
{
	const FState*	p;
	int				n;
	FState*			t[SNAP_MS_RING];
};
static const unsigned int MS_DRAWMEMO = 16;
static MsDrawMemo g_msDrawMemo[MS_DRAWMEMO];
static unsigned int g_msDrawMemoN = 0;

// [Kaori-Chani] Whether p's synced A_Jump can land on pTo, by a state it names or that state's
// zero-tic chain.
static bool ms_DrawReaches(const FState* p, const FState* pTo, AActor* pDrawer)
{
	if (IsJumpDrawState(p) == false)
		return false;
	const MsDrawMemo* pMemo = NULL;
	for (unsigned int m = 0; (m < g_msDrawMemoN) && (pMemo == NULL); ++m)
		if (g_msDrawMemo[m].p == p)
			pMemo = &g_msDrawMemo[m];
	MsDrawMemo read;
	if (pMemo == NULL)
	{
		read.p = p;
		read.n = JumpDrawStates(p, pDrawer, read.t, (int)SNAP_MS_RING);
		if (g_msDrawMemoN < MS_DRAWMEMO)
			g_msDrawMemo[g_msDrawMemoN++] = read;
		pMemo = &read;
	}
	const int n = pMemo->n;
	for (int k = 0; k < n; ++k)
	{
		// [Doruk-Aksoy] features/subtic: a jump's carry is not known here, so as far as one tic can pass at the drawer's speeds.
		zx::subtic::FrameWalk walk(pDrawer, zx::subtic::FrameWalk::MostATic);
		const FState* t = pMemo->t[k];
		for (unsigned int s = 0; (s < SNAP_MS_RING) && (t != NULL); ++s, t = t->GetNextState())
		{
			if (t == pTo)
				return true;
			if (walk.Passes(t) == false)
				break;
		}
	}
	return false;
}

namespace {
// [Kaori-Chani] The engine's states for ComputeMsReaches, a synced A_Jump reaching what it may
// jump to where a drawer is given.
struct MsReachOps
{
	AActor* pDrawer;
	const AActor* pTimed;
	const FState* Next(const FState* p) const { return p->GetNextState(); }
	int Tics(const FState* p) const { return ms_SpedTics(pTimed, p); }
	bool Lands(const FState* p, const FState* pTo) const
	{
		return (pDrawer != NULL) && ms_DrawReaches(p, pTo, pDrawer);
	}
};
}

// Whether the default chain from pFrom can enter pTo within budget tics, a
// doubt counting as reachable.
// [Kaori-Chani] With pDrawer, a synced A_Jump on the way reaches what it may jump to.
// [Doruk-Aksoy] pTimed, the mirror, times the states it plays sped.
static bool ms_Reaches(const FState* pFrom, int ticsLeft, const FState* pTo, int budget,
	const AActor* pTimed, AActor* pDrawer = NULL)
{
	const MsReachOps ops = { pDrawer, pTimed };
	return ComputeMsReaches(pFrom, ticsLeft, pTo, budget, ops);
}

namespace {
// [Kaori-Chani] The engine's states for ComputeMirrorLeaves.
struct MsWalkOps
{
	FState* Next(FState* p) const { return p->GetNextState(); }
	int Tics(FState* p) const { return p->Tics; }
	int Range(FState* p) const { return p->TicRange; }
	bool Fast(FState* p) const { return p->Fast != 0; }
	bool Slow(FState* p) const { return p->Slow != 0; }
};
// [Doruk-Aksoy] features/subtic: the same, each state's time at pActor's speeds for ComputeMsSpawnStay.
struct MsSpawnOps : MsWalkOps
{
	const AActor* pActor;
	int64_t Raw(FState* p) const { return zx::subtic::ActorStateRaw(pActor, p); }
};
}

// [Kaori-Chani] Whether an id's actor moves through a freeze, as this client knows it: its class's
// flag with the wire's change, or a player its own freezer or a teammate's exempts.
static bool ghost_ClassFreezeExempt(unsigned int id, const PClass* pType)
{
	// [Kaori-Chani] Only an id under the dynamic ones is a player's, so a monster's asks no slot.
	for (int p = 0; (id < IDList<AActor>::firstDynamicID()) && (p < MAXPLAYERS); ++p)
	{
		if ((unsigned int)IDList<AActor>::reservedIDForPlayer(p) == id)
			return ComputeFreezeExempt(false, true, players[p].timefreezer != 0,
				players[p].bSpectating);
	}
	if (pType == NULL)
		return false;
	DWORD flags5 = GetDefaultByType(pType)->flags5.GetValue();
	const SnapFlagWords* const pWire = GhostFlagWords(id);
	if (pWire != NULL)
		flags5 = ComputeFlagServerWord(SNAPFW_FLAGS5, flags5, pWire->w[SNAPFW_FLAGS5]);
	return ComputeFreezeExempt((flags5 & MF5_NOTIMEFREEZE) != 0, false, false, false);
}

// [Kaori-Chani] The sampler's lookup, by the class its record names.
static bool ghost_FreezeExempt(unsigned int id, unsigned int classId)
{
	return ghost_ClassFreezeExempt(id, NETWORK_GetClassFromIdentification((WORD)classId));
}

// [Kaori-Chani] A record's state's end, put back by the tics a freezer held it past `toldTics` ago.
static int ghost_FrozenLeaves(unsigned int id, const AActor* pActor, unsigned int toldTics,
	int leaves)
{
	const int end = ComputeFreezeLeaves(g_walkFreeze, NewestGameTic() - (int)toldTics - 1, leaves,
		g_mirrorClock);
	return ((end != leaves) && ghost_ClassFreezeExempt(id, pActor->GetClass())) ? leaves : end;
}

// [Kaori-Chani] The clock tic a mirror leaves pWire on its own walk, reached within the behind
// test's tics past the record's age (ComputeMirrorLeaves), -1 where its walk can't say.
static int ms_MirrorLeaves(AActor* pActor, FState* pWire, unsigned int ageTics)
{
	if ((pActor->state == NULL) || (pWire == NULL))
		return -1;
	return ComputeMirrorLeaves(pActor->state, pActor->tics, pWire, g_mirrorClock,
		(int)ageTics + SNAP_MS_BEHIND, pActor->isFast(), pActor->isSlow(), MsWalkOps());
}

namespace {
// [Doruk-Aksoy] The engine's states for ComputeMsDiesBefore.
struct MsDieOps
{
	const FState* Next(const FState* p) const { return p->GetNextState(); }
	bool Timed(const FState* p) const { return p->IsTimed(); }
	bool Dies(const FState* p) const { return IsServerDeathState(p); }
};

}

// [Kaori-Chani] Whether a mirror walked on past a stale wire's state, ended by its clock or the
// slack after, to one its chain reaches by then, a told 255 taking the state's longest stay.
// [Doruk-Aksoy] Its walk follows the synced draws it drew on the way, as a mirror past a round's A_Jump is on a branch the chain never names (netjumpdraw).
static bool ms_WalkedOn(unsigned int id, AActor* pActor, const FState* pWire,
	BYTE wireTics, unsigned int ageTics, unsigned int toldTics)
{
	if ((pWire == NULL) || (pActor->state == NULL))
		return false;
	const int longest = zx::subtic::ComputeLongestStay(pWire->Tics, pWire->TicRange, pWire->TicFrac);
	// [Kaori-Chani] A told stay is held past its capture, a state's own from its entry.
	const int leaves = ghost_FrozenLeaves(id, pActor, (wireTics != 255) ? toldTics : ageTics,
		ComputeRecordLeaves(NewestGameTic() - (int)ageTics - 1, wireTics, longest));
	const MsBranchOps ops = { pActor };
	const MsRing* const pRing = ms_RingOf(id);
	const bool bKnown = (pRing != NULL) && (pRing->count > 0)
		&& (pRing->e[pRing->head].state == pActor->state);
	return ComputeMsWalkedOn(pWire, (const FState*)pActor->state, leaves, g_mirrorClock,
		bKnown ? pRing->e[pRing->head].clock : INT_MIN, ops);
}

// [Kaori-Chani] The tics a mirror's state has left for the behind test, none where it can't jump,
// as the server may have cut it short by a call a mirror skips, such as A_SetTics.
static int ms_BehindTicsLeft(const AActor* pActor)
{
	FState* target[1];
	return ComputeMsBehindTicsLeft(
		StateJumpTargets(pActor->state, pActor->GetClass(), target, 1) > 0, pActor->tics);
}

// [Kaori-Chani] The tics p's default chain takes to enter it again, 0 where it doesn't come back.
// [Doruk-Aksoy] features/subtic: summed with their fractions at the actor's speeds, the fewest whole tics a lap takes.
static int ms_Lap(const AActor* pActor, const FState* p)
{
	int64_t lap = (p != NULL) ? zx::subtic::ActorStateRaw(pActor, p) : 0;
	const FState* q = (p != NULL) ? p->GetNextState() : NULL;
	for (unsigned int n = 0; (n < 64) && (q != NULL) && (q->Tics >= 0); ++n)
	{
		if (q == p)
			return zx::subtic::ComputeShortestLap(lap);
		lap += zx::subtic::ActorStateRaw(pActor, q);
		q = q->GetNextState();
	}
	return 0;
}

namespace {
// [Doruk-Aksoy] The engine's states with every jump their frames name, for a loop's lap and a jump's path.
struct MsJumpOps
{
	const PClass* pType;
	// [Doruk-Aksoy] features/subtic: the mirror, whose sped states and fractions of a tic its walks time.
	const AActor* pTimed;
	const FState* Next(const FState* p) const { return p->GetNextState(); }
	int Tics(const FState* p) const { return ms_SpedTics(pTimed, p); }
	bool Timed(const FState* p) const { return p->IsTimed(); }
	int Targets(const FState* p, const FState** pOut, int max) const
	{
		FState* targets[SNAP_MS_BRANCH_TARGETS];
		const int n = StateJumpTargets(p, pType, targets, MIN(max, SNAP_MS_BRANCH_TARGETS));
		for (int k = 0; k < n; ++k)
			pOut[k] = targets[k];
		return n;
	}
};
}

// [Doruk-Aksoy] Whether p can be entered again within `apart` tics of an entry, by its chain or a jump on it, such as an A_JumpIfInventory closing a loop, which ms_Lap can't see.
static bool ms_LapsWithin(const AActor* pActor, const FState* p, int apart, bool bTold)
{
	const MsJumpOps ops = { pActor->GetClass(), pActor };
	// [Doruk-Aksoy] Its longest stay for an entry the mirror walked to, as a random one puts it off the server's, and its shortest for one a record told.
	return (apart > 0) && ComputeMsReachesBranching(p, ops.Tics(p) + (bTold ? 0 : p->TicRange), p, apart, ops);
}

// [Doruk-Aksoy] Whether a record's entry of pWire on entryTic is another pass than the ring's own on `at`, which counts its shortest stay where a record told it.
static bool ms_AnotherPass(const MsRing& ring, const AActor* pActor, const FState* pWire, int at,
	int entryTic)
{
	return ms_LapsWithin(pActor, pWire,
		ms_TicsApart(pActor, MIN(at, entryTic), MAX(at, entryTic)),
		(ring.toldState == pWire) && (ring.toldEntry == at));
}

// [Doruk-Aksoy] features/subtic: whether a mirror on a record's state is in another pass of it than the one entered on entryTic, as after tics that came together, whose carry is not the record's; false with no entry kept.
static bool ms_OnOtherPass(const MsRing* pRing, const AActor* pActor, const FState* pWire,
	int entryTic)
{
	return (pRing != NULL) && (pWire != NULL) && (pRing->count > 0)
		&& (pRing->e[pRing->head].state == pWire)
		&& ms_AnotherPass(*pRing, pActor, pWire, pRing->e[pRing->head].clock, entryTic);
}

// The note's order, after the terminal hold its callers apply.
// [Kaori-Chani] A resync writes its entry's place to matched (ComputeMsResyncAt).
// [Doruk-Aksoy] bHeld is a record whose age is capped (ComputeAppearAgeHeld), always the pass the ring holds.
static int ms_Classify(const MsRing& ring, AActor* pActor, const FState* pWire, int recTic,
	int entryTic, int age, bool bHeld, int& matched)
{
	if (ComputeMsRecordSeeded(ring.bSeed, ring.bFresh, ring.seedTic == gametic,
		bHeld ? INT_MIN : entryTic, ring.seedClock))
		return MS_SEED;
	const int longest = zx::subtic::ComputeLongestStay(pWire->Tics, pWire->TicRange, pWire->TicFrac);
	// [Kaori-Chani] By the tics that ran since the ring's newest entry of it, as a mirror may walk
	// into a state on a freeze's first tic that the server enters after it.
	const int last = ComputeMsResyncAt(ring, pWire, -1, 0);
	const int newest = (last >= 0) ? ComputeMsEntryAt(ring, (unsigned int)last).clock : entryTic;
	const int held = ComputeMsHeldBetween(newest, entryTic,
		ms_TicsApart(pActor, MIN(newest, entryTic), MAX(newest, entryTic)));
	matched = ComputeMsResyncAt(ring, pWire, bHeld ? -1 : longest, recTic - held);
	if (bHeld && ((matched >= 0) || (ring.toldState == pWire)))
		return MS_RESYNC;
	// [Kaori-Chani] Only the record's own entry, not one a loop made before (ComputeMsSameRun).
	// [Doruk-Aksoy] Nor one a loop closed by a jump made, a lap or more before (netmirrorloops).
	const int at = (matched >= 0) ? ComputeMsEntryAt(ring, (unsigned int)matched).clock : entryTic;
	if ((matched >= 0) && ComputeMsSameRun(at, entryTic - held, longest, ms_Lap(pActor, pWire))
		&& (ms_AnotherPass(ring, pActor, pWire, at, entryTic) == false))
		return MS_RESYNC;
	// [Kaori-Chani] And the lap the record names, where the mirror has gone on to a later one.
	matched = ComputeMsEntryOn(ring, pWire, entryTic);
	if (matched >= 0)
		return MS_RESYNC;
	const MsBranchOps ops = { pActor };
	// [MGOOOOOO] By a synced draw too, or the start of each lap of a loop its jump shortens would be passed over.
	if (ms_Reaches(pActor->state, ms_BehindTicsLeft(pActor), pWire, age + SNAP_MS_BEHIND, pActor)
		|| ComputeMsReachesBranching((const FState*)pActor->state, ms_BehindTicsLeft(pActor), pWire, age + SNAP_MS_BEHIND, ops))
		return MS_BEHIND;
	// [Kaori-Chani] A fresh ring left empty has entered only the state the behind test walked from.
	if (ring.count == 0)
		return MS_JUMP;
	const SnapMsEntry<const FState*>& oldest = ComputeMsOldest(ring);
	if (ms_Reaches(oldest.state, oldest.state->Tics, pWire, age + SNAP_MS_SLACK, pActor))
		return MS_UNDECIDED;
	return MS_JUMP;
}

// [Doruk-Aksoy] The mirror ms_RunFrameAlone runs a frame of, NULL for none.
static const AActor* g_msAlone = NULL;

bool zx::netsnapshot::MirrorRunsAlone(const AActor* pActor)
{
	return (pActor != NULL) && (g_msAlone == pActor);
}

// [MGOOOOOO] The picture an actor that showed `look` in pFrom shows in pTo, by AActor::SetState's rules for the parts a state keeps and for skins.
static StateLook ghost_StepLook(const AActor* pActor, const FState* pFrom, const FState* pTo, const StateLook& look)
{
	if (pTo == NULL)
		return look;
	LookKeeps keeps = StateKeeps(pTo);
	keeps.sprite = keeps.sprite || (SkinKept(pActor, pFrom) && SkinKept(pActor, pTo));
	return ComputeShownLook({ (WORD)pTo->sprite, (BYTE)pTo->GetFrame() }, keeps, look);
}

// [MGOOOOOO] The picture of the frame ms_RunLast is at, as the mirror's own stays the one it left its state with, NULL elsewhere.
static const StateLook* g_msPathLook = NULL;

// [MGOOOOOO] pState's action alone, in the state and picture the server's actor ran it in, both put back after.
static void ms_CallState(AActor* pActor, FState* pState)
{
	FState* const pWas = pActor->state;
	const StateLook was = { (WORD)pActor->sprite, (BYTE)pActor->frame };
	const StateLook look = (g_msPathLook != NULL) ? *g_msPathLook : ghost_StepLook(pActor, pWas, pState, was);
	pActor->state = pState;
	pActor->sprite = look.sprite;
	pActor->frame = look.frame;
	pState->CallAction(pActor, pActor);
	pActor->state = pWas;
	pActor->sprite = was.sprite;
	pActor->frame = was.frame;
}

// [Doruk-Aksoy] Runs one frame's action as SetState would on a mirror, its state left as it is and its jump refused, false where the action ended it.
static bool ms_RunFrameAlone(AActor* pActor, FState* pState)
{
	const AActor* const pWas = g_msAlone;
	g_msAlone = pActor;
	if (MirrorSpawnAction(pState))
		ms_CallState(pActor, pState);
	g_msAlone = pWas;
	return (pActor->ObjectFlags & OF_EuthanizeMe) == 0;
}

// [Kaori-Chani] Whether a sampled mirror's animation can start the time it runs what its states do
// (ghost/seg_anim_run), the start, true where it did, and the end; defined with the loop's parts.
static bool ghost_RunTimeOpen();
static bool ghost_RunTimeStart();
static void ghost_RunTimeEnd(bool bStarted);

static bool ms_AngleAfter(unsigned int id, int tic, angle_t& angle, fixed_t& pitch, int& toldTic, bool bLeft = false);

// [MGOOOOOO] Puts id's mirror at the angle and pitch the frames of `path` and pState's run on server tic `tic` began at, by the ones told of that tic, else to end at its own; false, and it stands at those told, where that can't be told or no turn follows a spawn.
// [MGOOOOOO] With bLeft one that left, whose runs go on from the last one's angle, of server tic ranTic, unless one was told since.
static bool ms_TurnToStart(AActor* pActor, unsigned int id, int tic, const FState* const* path,
	unsigned int count, FState* pState, bool bLeft = false, int ranTic = INT_MIN)
{
	angle_t after = pActor->angle;
	fixed_t afterPitch = pActor->pitch;
	int toldTic = 0;
	if (ms_AngleAfter(id, tic, after, afterPitch, toldTic, bLeft) == false)
		toldTic = bLeft ? tic : tic + 1;
	else if (toldTic <= ranTic)
	{
		after = pActor->angle;
		afterPitch = pActor->pitch;
	}
	pActor->angle = after;
	pActor->pitch = afterPitch;
	const bool bTold = ((count > 0) || RunTurnsAfterSpawn(pActor->GetClass(), pState)) && TurnAsRun(pActor, path, count, pState);
	pActor->angle = bTold ? ComputeRunFrom(after, pActor->angle, toldTic, tic) : after;
	pActor->pitch = bTold ? ComputeRunFrom(afterPitch, pActor->pitch, toldTic, tic) : afterPitch;
	return bTold;
}

// [Kaori-Chani] SetState with the mirror's spawners run, owed tics ago: the mirror stands where it
// was then, unless a step's path placed it there, and its spawns run forward by the rest (c44h).
// [Doruk-Aksoy] With bAlone, the frame's action alone (ms_RunFrameAlone).
static bool ms_SetStateSpawning(AActor* pActor, FState* pState, unsigned int owed,
	bool bOnPath = false, bool bAlone = false)
{
	// [Kaori-Chani] A record's set and the states between two, as a step's time has begun already.
	const bool bTimed = ghost_RunTimeOpen() && ms_RunsAhead(pState, pActor)
		&& ghost_RunTimeStart();
	const fixed_t x = pActor->x, y = pActor->y, z = pActor->z;
	const int back = bOnPath ? 0 : (int)owed;
	pActor->x -= pActor->velx * back;
	pActor->y -= pActor->vely * back;
	pActor->z -= pActor->velz * back;
	const unsigned int owedNext = g_cosOwedNext;
	g_cosOwedNext = owed;
	// [MGOOOOOO] The wire has the angle a run ended at, so it is run at that, or from the one that leads there, and the mirror then turned back.
	const angle_t angle = pActor->angle;
	const fixed_t pitch = pActor->pitch;
	const bool bTurns = (bAlone == false) && ms_TurnToStart(pActor, (g_msDrawFor == pActor) ? g_msDrawId : (unsigned int)SNAP_MAXID,
			g_msDrawTic, NULL, 0, pState);
	const bool bTurnsWas = g_msRunTurns;
	g_msRunTurns = bTurns || (bAlone && bTurnsWas);
	g_bSnapMirrorSpawns = true;
	g_msSelf = pActor;
	const bool bAlive = bAlone ? ms_RunFrameAlone(pActor, pState) : pActor->SetState(pState, true);
	g_msSelf = NULL;
	g_bSnapMirrorSpawns = false;
	g_msRunTurns = bTurnsWas;
	if (bAlone == false)
	{
		pActor->angle = angle;
		pActor->pitch = pitch;
	}
	g_cosOwedNext = owedNext;
	pActor->x = x;
	pActor->y = y;
	pActor->z = z;
	ghost_RunTimeEnd(bTimed);
	return bAlive;
}

// [Kaori-Chani] A dev-mode probe of missile mirrors, their stops, Death, MF_MISSILE clear, trail,
// gravity and turns, on the [snap] missile lines (ghostactor.md, The missile probe).
CVAR(Bool, fua_csnap_missileprobe, false, CVAR_NOSETBYACS | CVAR_FUA_DEV_MODE)

// [Kaori-Chani] One missile mirror's probe: its track, the mirror and class it follows, the
// MF_MISSILE the last frame left it, and the places it was drawn at.
struct GhostProbe
{
	SnapProbeTrack	t;
	const AActor*	pMirror;
	const PClass*	pType;
	bool			bMissile;
	bool			bDone;		// [Kaori-Chani] judged, its mirror perhaps still standing
	SnapProbeDrawn	drawn[SNAP_PROBE_DRAWN];
	unsigned int	nDrawn;
};
static TMap<unsigned int, GhostProbe>		g_probes;
static SnapProbeTotals						g_probeTot;
static TMap<const PClass*, unsigned int>	g_probeLateByClass, g_probeOffByClass;
static TMap<const PClass*, unsigned int>	g_probeTurnByClass, g_probeLawByClass;
static TArray<FString>						g_probeStopLines;

// [Kaori-Chani] Every track and count dropped, as the probe is turned off.
static void probe_Clear()
{
	g_probes.Clear();
	g_probeTot = SnapProbeTotals();
	g_probeStopLines.Clear();
	g_probeLateByClass.Clear();
	g_probeOffByClass.Clear();
	g_probeTurnByClass.Clear();
	g_probeLawByClass.Clear();
}

// [Kaori-Chani] Whether pState is reached from pStart within a run of states, a loop ending it.
static bool probe_InRun(FState* pStart, const FState* pState)
{
	FState* p = pStart;
	for (int n = 0; (n < 64) && (p != NULL); ++n)
	{
		if (p == pState)
			return true;
		p = p->GetNextState();
		if (p == pStart)
			break;
	}
	return false;
}

// [Kaori-Chani] Whether pState is in the class's Death sequence, a Death.* one, or Burrow.DeadEnd.
static bool probe_InDeath(const AActor* pActor, const FState* pState)
{
	if ((pActor == NULL) || (pState == NULL) || (pActor->GetClass()->ActorInfo == NULL))
		return false;
	FStateLabels* const pList = pActor->GetClass()->ActorInfo->StateList;
	FStateLabel* const pDeath = (pList != NULL) ? pList->FindLabel(NAME_Death) : NULL;
	if (pDeath != NULL)
	{
		if (probe_InRun(pDeath->State, pState))
			return true;
		for (int i = 0; (pDeath->Children != NULL) && (i < pDeath->Children->NumLabels); ++i)
			if (probe_InRun(pDeath->Children->Labels[i].State, pState))
				return true;
	}
	FName names[] = { NAME_Burrow, NAME_DeadEnd };
	return probe_InRun(pActor->FindState(2, names, true), pState);
}

// [Kaori-Chani] A spawn by a probed mirror's own action, its trail when it stopped short of Death.
static void probe_TrailSpawn(const AActor* pSelf)
{
	const unsigned int* const pId = (pSelf != NULL) ? g_mirrorIdOf.CheckKey(pSelf) : NULL;
	GhostProbe* const pP = (pId != NULL) ? g_probes.CheckKey(*pId) : NULL;
	if ((pP != NULL) && (pP->pMirror == pSelf))
		ComputeProbeTrailSpawn(pP->t, probe_InDeath(pSelf, pSelf->state));
}

// [Kaori-Chani] Adds id's stop to the window once, with its own line for a late or missing Death
// or a trail.
static void probe_Judge(unsigned int id, GhostProbe& p)
{
	if (p.bDone)
		return;
	p.bDone = true;
	if (ComputeProbeFinish(p.t, g_probeTot) == false)
		return;
	ghost_CountClass(g_probeLateByClass, p.pType);
	if (g_probeStopLines.Size() >= SNAP_PROBE_STOP_LINES)
		return;
	char text[512];
	ComputeProbeStopText(p.t, id, p.pType->TypeName.GetChars(), text, sizeof(text));
	g_probeStopLines.Push(text);
}

// [Kaori-Chani] Leaves what id's mirror ran for one made again for its actor, of generation `gen`.
static void ms_LeaveRuns(unsigned int id, unsigned int gen)
{
	MsRing* const pRing = ms_RingOf(id);
	if (pRing == NULL)
		return;
	ComputeMsKeepRuns(*pRing, pRing->kept);
	if (pRing->kept.count == 0)
		return;
	MsRunsWere& were = g_msRunsWere[id];
	were.type = pRing->type;
	were.gen = gen;
	were.passTic = pRing->passTic;
	were.wentTic = gametic;
	were.kept = pRing->kept;
}

// [Kaori-Chani] The runs no mirror came back for in their time go, looked over once a second.
static void ms_SweepRuns()
{
	static int s_nextTic = 0;
	if ((g_msRunsWere.CountUsed() == 0)
		|| ((gametic < s_nextTic) && (s_nextTic - gametic <= TICRATE)))
		return;
	s_nextTic = gametic + TICRATE;
	TArray<unsigned int> old;
	TMapIterator<unsigned int, MsRunsWere> it(g_msRunsWere);
	TMap<unsigned int, MsRunsWere>::Pair* pPair;
	while (it.NextPair(pPair))
		if (abs(gametic - pPair->Value.wentTic) > MS_RUNS_KEPT)
			old.Push(pPair->Key);
	for (unsigned int k = 0; k < old.Size(); ++k)
		g_msRunsWere.Remove(old[k]);
}

// [Kaori-Chani] Ends a mirror's rest, paying it at once the tics a visit each fill would have, up
// to the fill that last passed over it or the one before.
static void ghost_WakeRest(unsigned int id, bool bEarly)
{
	if ((g_restCount == 0) || (id >= SNAP_MAXID) || (g_hot[id].restTics == 0))
		return;
	GhostHot & h = g_hot[id];
	h.restTics = 0;
	--g_restCount;
	g_restWakes += bEarly ? 1u : 0u;
	AActor * const pActor = g_mirror[id];
	if (pActor == NULL)
		return;
	pActor->NetworkFlags &= ~NETFL_RESTING;
	const GhostRestRun & to = (h.restFill == g_restFill) ? g_restNow : g_restWas;
	const int slept = ComputeWalkSince(to.clock, h.animTic);
	if (slept <= 0)
		return;
	pActor->tics = ComputeRestPaid(pActor->tics, slept);
	h.animTic = (WORD)to.clock;
	h.animFrame = to.frame;
	MsRing * const pRing = ms_RingOf(id);
	if ((pRing != NULL) && (pRing->type == pActor->GetClass()))
	{
		pRing->clockTic += slept;
		pRing->lastAnim = to.tic;
	}
}

void zx::netsnapshot::WakeResting(AActor * pActor)
{
	const unsigned int * const pId = g_mirrorIdOf.CheckKey(pActor);
	if (pId != NULL)
		ghost_WakeRest(*pId);
	pActor->NetworkFlags &= ~NETFL_RESTING;
}

static void ghost_WakeAll()
{
	for (unsigned int k = 0; (g_restCount > 0) && (k < g_mirrorIds.Size()); ++k)
		ghost_WakeRest(g_mirrorIds[k]);
}

static void ms_Forget(unsigned int id)
{
	ghost_WakeRest(id);
	ms_RingDrop(id);
	// [Kaori-Chani] And its place in the pass lists, which a later mirror at the id earns anew.
	g_drift[id] = 0;
	g_held[id] = 0;
	g_heldTics[id] = 0;
	// [Kaori-Chani] And its kept looks, with any roll or scale held for its next tic.
	if (g_shown.CountUsed() > 0)
		g_shown.Remove(id);
	// [Kaori-Chani] And its trail and smoke count, so a mirror later made at the id starts its own.
	if (g_trails.CountUsed() > 0)
		g_trails.Remove(id);
	if (g_flights.CountUsed() > 0)
		g_flights.Remove(id);
	// [Doruk-Aksoy] features/client-setup: and a ClientSetup walk it was due, which a later mirror at the id is listed for anew.
	if (g_csDue.CountUsed() > 0)
		g_csDue.Remove(id);
	// [Kaori-Chani] Every way a mirror goes forgets its ring, so its probe is judged and dropped
	// here.
	GhostProbe* const pP = (g_probes.CountUsed() > 0) ? g_probes.CheckKey(id) : NULL;
	if (pP != NULL)
	{
		probe_Judge(id, *pP);
		g_probes.Remove(id);
	}
}

// [Doruk-Aksoy] The class id's mirror is made of: the legacy actor's holding the id, which the legacy spawns keep current below level 3 when a new body takes a player's id, else the wire's, which an entity's enter alone carries.
static unsigned short ghost_MirrorClassId(unsigned int id)
{
	AActor* const pLegacy = g_ActorNetIDList.findPointerByID((unsigned short)id);
	if (pLegacy != NULL)
		return pLegacy->GetClass()->getActorNetworkIndex();
	return GhostClassId(id);
}

// [Doruk-Aksoy] Destroys id's mirror and takes it off the mirror list, leaving its legacy copy and the props the server sent as they are.
static void ghost_DropMirror(unsigned int id)
{
	ghost_WakeRest(id);
	g_mirrorIdOf.Remove(g_mirror[id]);
	g_mirror[id]->ObjectFlags &= ~OF_Fixed;
	g_mirror[id]->Destroy();
	g_mirror[id] = NULL;
	ms_LeaveRuns(id, g_mirrorGen[id]);
	ms_Forget(id);
	if (g_mirrorCount > 0)
		--g_mirrorCount;
	for (unsigned int k = 0; k < g_mirrorIds.Size(); ++k)
	{
		if (g_mirrorIds[k] != id)
			continue;
		g_mirrorIds[k] = g_mirrorIds[g_mirrorIds.Size() - 1];
		unsigned int popped;
		g_mirrorIds.Pop(popped);
		break;
	}
}

void zx::netsnapshot::CosmeticSpawn(AActor* pActor)
{
	if (g_cosFlagNext && (pActor != NULL))
	{
		pActor->NetworkFlags |= NETFL_CLIENTSIDEONLY;
		g_cosFlagNext = false;
	}
	if (g_bSnapMirrorSpawns && (pActor != NULL))
	{
		++g_msSpawned;
		g_msOwedTics += g_cosOwedNext;
		ghost_CountClass(g_msByClass, pActor->GetClass());
		// [Kaori-Chani] The probe counts a stopped missile mirror's trail.
		if (fua_csnap_missileprobe)
			probe_TrailSpawn(g_msSelf);
	}
	cos_Owe(pActor, g_cosOwedNext);
}

void zx::netsnapshot::CosmeticForget(AActor* pActor)
{
	if ((pActor != NULL) && (pActor == g_msAimPoint))
		g_msAimPoint = NULL;
	if (g_cosOwed.CountUsed() > 0)
		g_cosOwed.Remove(pActor);
}

void zx::netsnapshot::CosmeticFirstTick(DThinker* pThinker)
{
	if (g_cosOwed.CountUsed() == 0)
		return;
	const BYTE* pAge = g_cosOwed.CheckKey(pThinker);
	if (pAge == NULL)
		return;
	const unsigned int age = *pAge;
	g_cosOwed.Remove(pThinker);
	if (pThinker->ObjectFlags & OF_EuthanizeMe)
		return;

	// TickThinkers' own Tick follows, so the copy ends the tic age tics older.
	AActor* const pActor = static_cast<AActor*>(pThinker);	// only actors are owed
	const bool bCatchUp = g_bSnapCatchUp;
	const unsigned int owedNext = g_cosOwedNext;
	const unsigned int started = g_cosSoundsStarted.Size();
	g_bSnapCatchUp = true;
	for (unsigned int k = 0; (k < age) && ((pActor->ObjectFlags & OF_EuthanizeMe) == 0); ++k)
	{
		g_cosOwedNext = age - k - 1;
		pActor->Tick();
		++g_cosCatchUpTicks;
	}
	g_cosOwedNext = owedNext;
	g_bSnapCatchUp = bCatchUp;
	g_cosSoundsStarted.Resize(started);
}

// By the actor making the sound: a missile spawned in the catch-up plays its
// own SeeSound.
// Counted in cl_main.cpp beside the report that prints them, so the declaration sits at file
// scope here rather than inside the namespace below.
extern unsigned int g_sndLocalGhost, g_sndLocalOther, g_sndLocalUngated;

// Item respawns answered behind a mirror, for the census line.
static unsigned int g_respawnOnMirror = 0;

bool zx::netsnapshot::RespawnBehindMirror(AActor* pActor, bool bFog)
{
	if ((pActor == NULL) || ((pActor->STFlags & STFL_SNAPGHOSTHIDDEN) == 0))
		return false;

	// The record draws this item, so the hidden copy keeps its state and its flags:
	// only the sound and the fog are made, at the ghost it sits behind.
	if (pActor->IsKindOf(RUNTIME_CLASS(AInventory)) == false
		|| static_cast<AInventory *>(pActor)->DoRespawn() == false)
		return true;
	++g_respawnOnMirror;
	if (bFog)
	{
		fixed_t x = pActor->x, y = pActor->y, z = pActor->z;
		GhostPosition(pActor->NetID, x, y, z);
		// [MGOOOOOO] Unless the server sends the item's sounds, this one with them.
		if (ServerPlaysActorSound(pActor) == false)
			S_Sound(x, y, z, CHAN_VOICE, "misc/spawn", 1, ATTN_IDLE);
		Spawn("ItemFog", x, y, z, ALLOW_REPLACE);
	}
	return true;
}

AActor* zx::netsnapshot::ActorBehindMirror(const AActor* pMirror)
{
	if ((g_mirror == NULL) || (pMirror == NULL) || ((pMirror->NetworkFlags & NETFL_MIRROR) == 0))
		return NULL;
	const unsigned int* const pId = g_mirrorIdOf.CheckKey(pMirror);
	if (pId == NULL)
		return NULL;
	// [Doruk-Aksoy] A player's mirror sits at the player's reserved id, which its pawn holds too.
	AActor* const pReal = g_ActorNetIDList.findPointerByID((unsigned short)*pId);
	return ((pReal != NULL) && ((pReal->NetworkFlags & NETFL_MIRROR) == 0)) ? pReal : NULL;
}

AActor* zx::netsnapshot::MirrorHiddenFrom(const AActor* pMirror)
{
	const SnapProps* const pTold = g_ghostProps.CheckKey(NetIDOf(pMirror));
	if ((pTold == NULL) || ((pTold->flags4 & SNAP_PROPS4_HIDDENFROM) == 0))
		return NULL;
	AActor* const pCopy = g_ActorNetIDList.findPointerByID(pTold->hiddenFrom);
	return (pCopy != NULL) ? pCopy : MirrorForNetID(pTold->hiddenFrom, false);
}

// [MGOOOOOO] A mirror's user variables onto the copy behind it, which never sets its own.
static void ghost_CopyUserVars(AActor* pCopy, const AActor* pMirror)
{
	unsigned int first = 0, words = 0;
	if ((pCopy->GetClass() == pMirror->GetClass()) && UserVarWords(pMirror->GetClass(), first, words))
		memcpy((BYTE *)pCopy + first, (const BYTE *)pMirror + first, 4 * words);
}

AActor* zx::netsnapshot::ScriptActivator(AActor* pMirror)
{
	AActor* const pBehind = ActorBehindMirror(pMirror);
	if (pBehind == NULL)
		return pMirror;
	ghost_CopyUserVars(pBehind, pMirror);
	return pBehind;
}

bool zx::netsnapshot::MissilePassesOwnCopy(AActor* pMissile, const AActor* pThing)
{
	if ((pMissile == NULL) || (pThing == NULL))
		return false;
	const AActor* const pTarget = pMissile->target;
	const bool targetIsMirror = (pTarget != NULL) && ((pTarget->NetworkFlags & NETFL_MIRROR) != 0);
	return ComputeMissilePassesCopy(targetIsMirror, (pThing->STFlags & STFL_SNAPGHOSTHIDDEN) != 0,
		targetIsMirror && (ActorBehindMirror(pTarget) == pThing),
		(pMissile->flags8 & MF8_HITOWNER) != 0);
}

unsigned int zx::netsnapshot::NetIDOf(const AActor* pActor)
{
	if (pActor == NULL)
		return 0;
	if ((pActor->NetworkFlags & NETFL_MIRROR) == 0)
		return pActor->NetID;
	const unsigned int* const pId = g_mirrorIdOf.CheckKey(pActor);
	return (pId != NULL) ? *pId : 0;
}

bool zx::netsnapshot::MirrorRemovedByScript(AActor* pActor)
{
	if (pActor == NULL)
		return false;
	if ((pActor->NetworkFlags & NETFL_MIRROR) == 0)
	{
		// Below level 3 a client script removes the legacy copy, and the mirror behind it goes too.
		const unsigned int legacyId = pActor->NetID;
		if (NETWORK_InClientMode() && ACS_IsCalledFromScript() && (legacyId != 0)
			&& GhostPresent(legacyId)
			&& (g_ActorNetIDList.findPointerByID((unsigned short)legacyId) == pActor))
		{
			HideGhostByScript(legacyId);
			g_scriptDropped.Insert(legacyId, GhostOccupancy(legacyId));
			if (MirrorForNetID(legacyId, false) != NULL)
			{
				ghost_LeaveLogDrop(legacyId, "dropped, its legacy copy removed by a script");
				ghost_DropMirror(legacyId);
			}
		}
		return false;
	}
	// Anything else that removes a mirror, such as a child's A_RemoveMaster, is refused as before.
	const unsigned int* const pId = g_mirrorIdOf.CheckKey(pActor);
	if (ACS_IsCalledFromScript() && (pId != NULL) && MirrorStandsIn(pActor) && GhostPresent(*pId))
	{
		const unsigned int id = *pId;
		HideGhostByScript(id);
		ghost_LeaveLogDrop(id, "dropped, removed by a script");
		ghost_DropMirror(id);
		g_scriptDropped.Insert(id, GhostOccupancy(id));
	}
	return true;
}

bool zx::netsnapshot::MirrorStandsIn(const AActor* pActor)
{
	if ((pActor == NULL) || ((pActor->NetworkFlags & NETFL_MIRROR) == 0))
		return false;
	const unsigned int* const pId = g_mirrorIdOf.CheckKey(pActor);
	if (pId == NULL)
		return false;
	AActor* const pLegacy = g_ActorNetIDList.findPointerByID((unsigned short)*pId);
	return ComputeMirrorMayCollide((pLegacy != NULL) && (pLegacy != pActor));
}

// [MGOOOOOO] The legacy copy a server's command has act by itself, or NULL.
static const AActor* g_pCopyActs = NULL;

zx::netsnapshot::CopyActsScope::CopyActsScope(const AActor* pCopy) : m_pOuter(g_pCopyActs)
{
	g_pCopyActs = pCopy;
}

zx::netsnapshot::CopyActsScope::~CopyActsScope()
{
	g_pCopyActs = m_pOuter;
}

// The server sends this entity's sounds, so a client playing them itself would double them.
// True to skip: the role test, the counters and the switch all live here.
bool zx::netsnapshot::GhostSoundHandled(AActor* pActor)
{
	if ((NETWORK_InClientMode() == false) || (pActor == NULL)
		|| (pActor->NetID == 0) || (pActor->player != NULL))
		return false;

	if (GhostPresent(pActor->NetID) == false)
	{
		++g_sndLocalOther;
		return false;
	}

	// Only while the server routes this entity's sounds, which is level 3 alone: below it
	// stock still sends them, and its own Execute plays them through this very path.
	// [MGOOOOOO] But for those a copy makes acting by itself, sent as events from level 2.
	const bool bActs = (pActor == g_pCopyActs) && ServerPlaysActorSound(pActor);
	// [MGOOOOOO] Nor for one that acts on each client, whose sounds a server plays to nobody, as a sound sequence's.
	const bool bGated = ServerGatesLegacy() && (pActor->ActsOnClient() == false);
	if (((bGated == false) && (bActs == false)) || (fua_csnap_nolocalsound == false))
	{
		++g_sndLocalUngated;
		return false;
	}

	++g_sndLocalGhost;
	return true;
}

bool zx::netsnapshot::ServerPlaysActorSound(const AActor* pActor, bool bCarried)
{
	BYTE stamp = 0;
	return NETWORK_InClientMode() && (pActor != NULL) && (pActor->NetID != 0)
		&& (pActor->player == NULL) && JoinedStamp(stamp) && (LegacyLevel() >= SNAPLEGACY_ANIM)
		&& (ComputeAnimGoesBeforeCarry(LegacyLevel() < SNAPLEGACY_EXISTENCE, bCarried) == false);
}

bool zx::netsnapshot::ServerPlaysPlayerStates(const AActor* pActor)
{
	BYTE stamp = 0;
	return NETWORK_InClientMode() && (pActor != NULL) && (pActor->player != NULL)
		&& (pActor->player != &players[consoleplayer]) && JoinedStamp(stamp) && (LegacyLevel() >= SNAPLEGACY_ANIM);
}

bool zx::netsnapshot::CatchUpHoldsSound(AActor* pActor, int channel, int soundId)
{
	// Only while an actor is being run forward by its age, and only its CHAN_AUTO sound: the
	// flag and the channel test live here so the s_sound.cpp site is one call.
	if ((g_bSnapCatchUp == false) || (pActor == NULL) || ((channel & 7) != CHAN_AUTO))
		return false;

	for (unsigned int i = 0; i < g_cosSoundsStarted.Size(); ++i)
	{
		if ((g_cosSoundsStarted[i].actor == pActor) && (g_cosSoundsStarted[i].soundId == soundId))
		{
			++g_cosSoundsHeld;
			return true;
		}
	}
	CosSoundStarted s;
	s.actor = pActor;
	s.soundId = soundId;
	g_cosSoundsStarted.Push(s);
	return false;
}

// The originator as SpawnBlood resolves it: the real actor, else the mirror.
static AActor* cos_Originator(unsigned int netID)
{
	if (netID == 0)
		return NULL;
	AActor* pActor = CLIENT_FindThingByNetID((unsigned short)netID);
	return (pActor != NULL) ? pActor : MirrorForNetID(netID);
}

void zx::netsnapshot::CosmeticEvents(BYTESTREAM_s* pByteStream)
{
	// [Kaori-Chani] New input, though GhostFrame reads none of its spawns, as the safe side of a
	// rare datagram.
	BumpGhostInput();
	// Read whole either way; a datagram from another map makes nothing.
	const BYTE stamp = (BYTE)pByteStream->ReadByte();
	const unsigned int count = (WORD)pByteStream->ReadShort();
	const bool bMake = (gamestate == GS_LEVEL) && MapStampCurrent(stamp);
	for (unsigned int e = 0; e < count; ++e)
	{
		const int flags = pByteStream->ReadByte();
		const int kind = flags & SNAP_COSE_KIND_MASK;
		const unsigned int age = (flags & SNAP_COSE_AGE_MASK) >> SNAP_COSE_AGE_SHIFT;

		if ((kind == SNAP_COSE_COPY) || (kind == SNAP_COSE_PLAIN))
		{
			SnapCosGeneric g;
			SnapCosCursor cur = { pByteStream->pbStream, pByteStream->pbStreamEnd };
			CosReadGeneric(cur, ClientMapFrame(), flags, g);
			pByteStream->pbStream += cur.p - pByteStream->pbStream;
			if (pByteStream->pbStream > pByteStream->pbStreamEnd)
				break;
			++g_cosEvents;
			if (bMake == false)
			{
				++g_cosOtherMap;
				continue;
			}

			const PClass* pType = NETWORK_GetClassFromIdentification(g.classId);
			if ((pType == NULL) || (pType->IsDescendantOf(RUNTIME_CLASS(AActor)) == false))
			{
				++g_cosNoClass;
				continue;
			}
			// [MGOOOOOO] Unless this client's options draw it as particles.
			AActor* pCopy = CLIENT_DrawnAsParticles(pType, g.x, g.y, g.z) ? NULL : Spawn(pType, g.x, g.y, g.z, NO_REPLACE);
			if (pCopy == NULL)
				continue;
			if (kind == SNAP_COSE_COPY)
				pCopy->NetworkFlags |= NETFL_CLIENTSIDEONLY;
			else
				++g_cosPlain;
			pCopy->angle = g.angle;
			pCopy->velx = g.vel[0];
			pCopy->vely = g.vel[1];
			pCopy->velz = g.vel[2];
			if (g.extras & SNAP_COSX_TRANSLATION)
				pCopy->Translation = TRANSLATION(g.transType, g.transIndex);
			if (g.extras & SNAP_COSX_ALPHA)
				pCopy->alpha = g.alpha;
			if (g.extras & SNAP_COSX_SCALE)
			{
				pCopy->scaleX = g.scaleX;
				pCopy->scaleY = g.scaleY;
			}
			if (g.extras & SNAP_COSX_STYLE)
				pCopy->RenderStyle.AsDWORD = g.style;
			// [Doruk-Aksoy] Before any of its states runs, since the first may read it.
			if (g.extras & SNAP_COSX_TID)
			{
				pCopy->tid = g.tid;
				pCopy->AddToHash();
			}
			// With its action, owed the copy's age, but not after a hold.
			if (g.stateCode >= 0)
			{
				FState* const pState = StateFromCode(kCosStateLayout, pType, (unsigned int)g.stateCode);
				if (pState == NULL)
					++g_cosBadState;
				else
				{
					cos_RunEntryScripts(pCopy, pState);
					const unsigned int owedNext = g_cosOwedNext;
					g_cosOwedNext = age;
					const bool bAlive = pCopy->SetState(pState, (g.extras & SNAP_COSX_ACTED) != 0);
					g_cosOwedNext = owedNext;
					if (bAlive == false)
						continue;
				}
			}
			++g_cosCopies;
			ghost_CountClass(g_cosByClass, pType);
			NoteServerPuff(pCopy);
			cos_Owe(pCopy, age);
		}
		else
		{
			SnapCosBlood b;
			SnapCosCursor cur = { pByteStream->pbStream, pByteStream->pbStreamEnd };
			CosReadBlood(cur, ClientMapFrame(), flags, b);
			pByteStream->pbStream += cur.p - pByteStream->pbStream;
			if (pByteStream->pbStream > pByteStream->pbStreamEnd)
				break;
			++g_cosEvents;
			++g_cosBloodEvents;
			if (bMake == false)
			{
				++g_cosOtherMap;
				continue;
			}

			AActor* const pOriginator = cos_Originator(b.originator);
			if (pOriginator == NULL)
			{
				++g_cosNoOriginator;
				continue;
			}
			// Flagged and owed as it spawns: P_SpawnBlood picks the state by
			// damage with SetState, whose action runs at once.
			const unsigned int owedNext = g_cosOwedNext;
			g_cosFlagNext = ((flags & SNAP_COSE_BLOODPLAIN) == 0);
			g_cosOwedNext = age;
			AActor* const pBlood = (kind == SNAP_COSE_BLOOD)
				? P_SpawnBlood(b.x, b.y, b.z, b.dir, b.damage, pOriginator)
				: (flags & SNAP_COSE_SPLATTER2) ? P_BloodSplatter2(b.x, b.y, b.z, pOriginator)
				: P_BloodSplatter(b.x, b.y, b.z, pOriginator);
			g_cosFlagNext = false;
			g_cosOwedNext = owedNext;
			if (pBlood == NULL)
				continue;	// cl_bloodtype drew particles only
			if (flags & SNAP_COSE_BLOODPLAIN)
				++g_cosPlain;
			++g_cosCopies;
			ghost_CountClass(g_cosByClass, pBlood->GetClass());
		}
	}
	if (pByteStream->pbStream > pByteStream->pbStreamEnd)
		CLIENT_PrintWarning("SnapCosmetic: Packet contained %td too few bytes\n",
			pByteStream->pbStream - pByteStream->pbStreamEnd);
}

void zx::netsnapshot::CosmeticCountsReset()
{
	g_cosEvents = g_cosBloodEvents = g_cosCopies = g_cosPlain = 0;
	g_cosNoClass = g_cosNoOriginator = g_cosOtherMap = g_cosBadState = 0;
	g_cosByClass.Clear();
}

void zx::netsnapshot::ForgetMirrorClassData()
{
	g_cosByClass.Clear();
	g_msByClass.Clear();
	g_tgtNoneByClass.Clear();
	probe_Clear();
	g_checkFirst.type = NULL;
	g_unpaidFirstType = NULL;
}

// [Kaori-Chani] The server's default skybox by net id (SetDefaultSkybox), kept until the map goes,
// so a mirror that enters with it later, or again after a leave, takes it.
static unsigned int g_defaultSkyboxID = 0;

// [Kaori-Chani] The server's sector skyboxes by net id (FuaSectorSkybox), kept the same way.
static std::vector<SkyboxPlaneKept> g_skyboxPlanes;

// [Kaori-Chani] The server's model text by net id (FuaThingModelData), kept until the id leaves or
// the map goes, so a mirror that enters later, or again after a reset, takes it.
static std::map<unsigned int, std::string> g_keptModels;

// [Kaori-Chani] The net id the last FuaThingModelData parse named, which its Execute keeps.
static unsigned int g_modelTextID = 0;

// [Kaori-Chani] Loops started on a net id with no actor here yet, kept by that id under the rules
// of the server's own registry, for its mirror to take as it enters.
static std::vector<ZxLoopingSound> g_keptLoops;

// [Kaori-Chani] The id the last sound command's parse found no actor for, which its Execute keeps.
static unsigned int g_keptMissID = 0;

// [Kaori-Chani] A kept loop's key: its net id, where the server's registry holds an actor.
static void* ghost_KeptKey(unsigned int netID)
{
	return reinterpret_cast<void*>(static_cast<size_t>(netID));
}

// [Kaori-Chani] Starts an id's kept loops on its mirror, as the full update starts the server's,
// then forgets them, since from here the commands find the mirror.
static void ghost_PlayKeptLoops(unsigned int netID, AActor *pMirror)
{
	void* const key = ghost_KeptKey(netID);
	for (const ZxLoopingSound &loop : g_keptLoops)
	{
		if (loop.actor == key)
			S_Sound(pMirror, loop.channel | loop.flags | CHAN_LOOP, FSoundID(loop.soundId),
				loop.volume, loop.attenuation, false, loop.pitch);
	}
	ComputeForgetLooping(g_keptLoops, key);
}

// [Kaori-Chani] Drops the kept loops of each id that has just left, before its mirror entered.
static void ghost_ForgetLeftLoops();

static void ghost_ClearOwnLooks();

// [MGOOOOOO] What ghost_ForgetTold drops of one id, dropped of them all.
static void ghost_ForgetAllTold()
{
	g_ghostProps.Clear();
	g_ghostWords.Clear();
	g_ghostTiming.Clear();
	memset(g_timedPawn, 0, sizeof(g_timedPawn));
	memset(g_timedHeld, 0, sizeof(g_timedHeld));
	g_uvMirrors.Clear();
	memset(g_ghostAlpha, 0, sizeof(g_ghostAlpha));
	memset(g_ghostSprite, 0, sizeof(g_ghostSprite));
	memset(g_toldWorn, 0, sizeof(g_toldWorn));
	memset(g_wasHeld, 0, sizeof(g_wasHeld));
	memset(g_ghostMarine, 0, sizeof(g_ghostMarine));
	memset(g_unmirrored, 0, sizeof(g_unmirrored));
	g_scriptDropped.Clear();
	memset(g_drawnClass, 0, sizeof(g_drawnClass));
	g_bodySkins.Clear();
}

void zx::netsnapshot::LevelUnloaded()
{
	// [Kaori-Chani] An unload is new input, so GhostFrame's next run isn't skipped.
	BumpGhostInput();
	// [Kaori-Chani] And a full one.
	BumpGhostFull();
	// [Kaori-Chani] The next map's full update sends its own default skybox and sector table.
	g_defaultSkyboxID = 0;
	g_skyboxPlanes.clear();
	// [Kaori-Chani] And the kept loops, whose ids the next map reissues.
	g_keptLoops.clear();
	g_keptMissID = 0;
	// [Kaori-Chani] And the kept model texts, for the same reason.
	g_keptModels.clear();
	g_modelTextID = 0;
	// [Kaori-Chani] And the psprite records, which the next map tells afresh.
	ghost_ForgetPsprites();
	// [MGOOOOOO] And what scripts wrote on this map's actors, for the same reason.
	ghost_ClearOwnLooks();
	// [Kaori-Chani] Held sets too: the next map reissues the ids, and a set kept here would
	// dress the mirror that takes one.
	ghost_ForgetAllTold();
	g_heldLeaves.Clear();
	// [Kaori-Chani] The writes line counts a map, so its counts start again with the next.
	g_uvLogged = g_uvSkipped = g_uvValueRuns = g_uvDrew = g_uvApplied = g_uvHeld = 0;
	g_uvRerun = g_uvByValue = g_uvShort = 0;
	g_pointSounds.Clear();
	g_cosOwed.Clear();
	ms_RingClearAll();
	g_msCopyRunCount = 0;
	g_msEntryRan.Clear();
	g_msLeadInRan.Clear();
	g_csDue.Clear();
	g_trails.Clear();
	g_flights.Clear();
	g_endsRan.Clear();
	g_msAgain.Clear();
	g_msMoved.Clear();
	g_msRunsWere.Clear();
	g_waysRan.Clear();
	g_shown.Clear();
	g_probes.Clear();
	g_msAimPoint = NULL;

	// The teardown goes into any recording first (9.2).
	if (RecorderActive())
		RecorderReset("level unloaded");

	// Shadows are keyed by id, and must not outlive the map (9.2).
	if (g_shadow != NULL)
	{
		memset(g_shadow, 0, SNAP_MAXID * sizeof(GhostShadow));
		memset(g_shadowLastState, 0xFF, SNAP_MAXID * sizeof(WORD));
		if (g_recLastDrawn != NULL)
			memset(g_recLastDrawn, 0xFF, SNAP_MAXID * sizeof(DWORD));
		memset(g_shadowLastTic, 0, SNAP_MAXID * sizeof(int));
	}

	if (g_mirror != NULL)
	{
		// Only the listed entries, as the pointers cannot be inspected now.
		for (unsigned int k = 0; k < g_mirrorIds.Size(); ++k)
			*(&g_mirror[g_mirrorIds[k]]) = NULL;
	}
	g_mirrorIds.Clear();
	g_mirrorIdOf.Clear();
	g_mirrorCount = 0;
	g_cullRotor = 0;

	// [Kaori-Chani] The waiting calls belong to the map going away.
	g_earlyDropped += (unsigned int)g_earlyCalls.size();
	g_earlyCalls.clear();
	g_earlyPendingID = 0;

	// Anything keyed on entity id has a map lifetime (9.2).
	if (g_mirrorHardFrame != NULL)
		 memset(g_mirrorHardFrame, 0xFF, SNAP_MAXID * sizeof(WORD));
	// The map's lines, not the ids, are what a cached trace depends on.
	if (g_wallTrace != NULL)
		memset(g_wallTrace, 0, SNAP_MAXID * sizeof(GhostWallTrace));
	if (g_smooth != NULL)
		memset(g_smooth, 0, SNAP_MAXID * sizeof(SnapSmooth));
	ghost_ForgetStands();
	if (g_mirrorEventSeq != NULL)
		 memset(g_mirrorEventSeq, 0, SNAP_MAXID);
	if (g_detourRan != NULL)
		memset(g_detourRan, 0, SNAP_MAXID * sizeof(int));
	g_detours.Clear();
	
	if (g_mirrorSyncedState != NULL)
		memset(g_mirrorSyncedState, 0, SNAP_MAXID * sizeof(WORD));

	// No un-hiding here: these actors are about to be destroyed with the
	// level, and their pointers must not be touched (see above).
	if (g_hidLegacy != NULL)
		memset(g_hidLegacy, 0, SNAP_MAXID);
	if (g_hot != NULL)
		memset(g_hot, 0, SNAP_MAXID * sizeof(GhostHot));
	g_restCount = 0;
	// [Kaori-Chani] The mirror clock starts again at the next map's newest server tic.
	g_mirrorClock = 0;
	g_mirrorClockGametic = 0;
	g_mirrorFrameTics = 0;
	g_mirrorFrameBehind = 0;
	ComputeFreezeReset(g_walkFreeze);
	ComputeFreezeReset(g_levelFreeze);
	if (g_mirrorBurrowing != NULL)
		memset(g_mirrorBurrowing, 0, SNAP_MAXID);
	if (g_mirrorDeathEntry != NULL)
		memset(g_mirrorDeathEntry, 0, SNAP_MAXID);

	// The ghost table is keyed on NetIDs that the server is about to reissue to
	// entirely different actors, so it has to go at the same moment.
	ForgetWorld();
}

// Tics after which a pending sound's re-attach counts as late,
// kept until the sound ends.
#define GHOST_POINTSOUND_LATE	35
#define GHOST_POINTSOUND_MAX	1024
static unsigned int g_ptSndOnMirror = 0, g_ptSndAttached = 0, g_ptSndAttachedLate = 0;
static unsigned int g_ptSndRefused = 0, g_ptSndEnded = 0, g_ptSndCap = 0, g_ptSndBusy = 0;

void CLIENT_TraceSoundEvent(int soundId, int channel, const char *result);	// cl_main.cpp

void zx::netsnapshot::PointSoundPending(unsigned int netID, fixed_t x, fixed_t y, fixed_t z,
	int channel, int soundId, bool bStarted)
{
	if ((netID == 0) || (netID >= SNAP_MAXID))
		return;
	// Not started by the S_Sound just made: refused at the start (the near
	// limit, or anything else S_StartSound turns away), so nothing to move.
	if (bStarted == false)
	{
		++g_ptSndRefused;
		CLIENT_TraceSoundEvent(soundId, channel, "refused at the start");
		return;
	}
	if (g_pointSounds.Size() >= GHOST_POINTSOUND_MAX)
	{
		++g_ptSndCap;	// not tracked; it plays out at the point
		CLIENT_TraceSoundEvent(soundId, channel, "not tracked, list full");
		return;
	}
	GhostPointSound ps;
	ps.netID = netID;
	ps.x = x;
	ps.y = y;
	ps.z = z;
	ps.channel = channel;
	ps.soundId = soundId;
	ps.queuedTic = gametic;
	g_pointSounds.Push(ps);
}

void zx::netsnapshot::CountPointSoundOnMirror()
{
	++g_ptSndOnMirror;
}

static void ghost_AttachPointSounds()
{
	ZX_ZONE("ghost/sounds");
	for (unsigned int i = 0; i < g_pointSounds.Size(); )
	{
		const GhostPointSound &ps = g_pointSounds[i];
		AActor *pMirror = MirrorForNetID(ps.netID, false);
		const char *pszResult = NULL;
		if (pMirror != NULL)
		{
			const int r = S_AttachPointSound(ps.x, ps.y, ps.z, ps.channel, ps.soundId, pMirror);
			if (r > 0)
			{
				if (gametic - ps.queuedTic > GHOST_POINTSOUND_LATE)
				{
					++g_ptSndAttachedLate;
					pszResult = "re-attached to the mirror, late";
				}
				else
				{
					++g_ptSndAttached;
					pszResult = "re-attached to the mirror";
				}
			}
			else if (r < 0)
			{
				++g_ptSndBusy;
				pszResult = "left at the point, mirror channel busy";
			}
			else
			{
				++g_ptSndEnded;
				pszResult = "ended at the point";
			}
		}
		else if (S_AttachPointSound(ps.x, ps.y, ps.z, ps.channel, ps.soundId, NULL) == 0)
		{
			++g_ptSndEnded;
			pszResult = "ended at the point";
		}

		if (pszResult == NULL)
		{
			++i;
			continue;
		}
		CLIENT_TraceSoundEvent(ps.soundId, ps.channel, pszResult);
		g_pointSounds.Delete(i);
	}
}

// [Kaori-Chani] Whether a fill has drawn the mirrors; what the newest command told and the tic it
// answered; and the commands since fua_csnap_drawn's reset.
static bool g_bDrawnHave = false;
static SnapDrawnTold g_drawnTold;
static int g_drawnEcho = 0;
static SnapDrawnStats g_drawnStats;
static_assert(MAXPLAYERS <= SNAP_DRAWN_PLAYERS, "a player the move command can't tell of");

// [Kaori-Chani] When the last frame was drawn and the places it showed, and those the newest
// command was built after, as frames go on beside its tic on the game thread.
struct GhostFrameShown
{
	bool	bFrame;
	int		tic;
	fixed_t	frac;
	bool	bHave[MAXPLAYERS];
	fixed_t	at[MAXPLAYERS][3];
};
static GhostFrameShown g_frameShown, g_commandShown;
// [Kaori-Chani] The frames kept for the bridge, whose reads run on the drawing thread as notes do.
static SnapShownLog g_shownLog;
static SnapShownTolds g_shownTold[MAXPLAYERS];
static fixed_t g_commandBack = 0;
// [Kaori-Chani] The tic each of the last plays showed the world on.
static SnapPlayShown g_playShown;

// [Doruk-Aksoy] Destroys every mirror and what each one's life kept, leaving what the server told this client, so GhostFrame's next run makes each again from it.
static void ghost_DropMirrors()
{
	// [Kaori-Chani] The mirrors cleared are new input, so GhostFrame's next run makes them again.
	BumpGhostInput();
	// [Kaori-Chani] In full, with nothing left drifting.
	BumpGhostFull();
	ghost_ClearPassLists();
	g_bDrawnHave = false;
	g_frameShown = GhostFrameShown();
	g_drawnTold = SnapDrawnTold();
	g_heldLeaves.Clear();
	// [Kaori-Chani] What each ran and the ends and ways it ran stay for one made again, as here
	// every actor keeps its generation (GhostClearAll).
	for (unsigned int k = 0; k < g_mirrorIds.Size(); ++k)
		ms_LeaveRuns(g_mirrorIds[k], g_mirrorGen[g_mirrorIds[k]]);
	ms_RingClearAll();
	g_msEntryRan.Clear();
	g_csDue.Clear();
	g_trails.Clear();
	g_flights.Clear();
	g_shown.Clear();
	g_probes.Clear();
	if (g_mirror == NULL)
		return;

	ghost_ShowAllLegacy();

	for (unsigned int k = 0; k < g_mirrorIds.Size(); ++k)
	{
		const unsigned int id = g_mirrorIds[k];
		if (g_mirror[id] != NULL)
		{
			// Clear the GC pin (set in ghost_CreateMirror) so this actor we are
			// deliberately destroying can actually be collected.
			g_mirror[id]->ObjectFlags &= ~OF_Fixed;
			g_mirror[id]->Destroy();
			g_mirror[id] = NULL;
			g_msAgain[id] = g_mirrorGen[id];
		}
	}
	g_mirrorIds.Clear();
	g_mirrorIdOf.Clear();
	g_mirrorCount = 0;
}

void zx::netsnapshot::GhostClearAll()
{
	// [Doruk-Aksoy] The told sets cleared are new input too, beside the mirrors ghost_DropMirrors bumps for.
	BumpGhostInput();
	// With the ghosts: across a map change an id is handed out again, and a set left here
	// would dress whatever takes it.
	ghost_ForgetAllTold();
	g_pointSounds.Clear();
	g_msLeadInRan.Clear();
	ghost_DropMirrors();
	g_msAgain.Clear();
	g_endsRan.Clear();
	g_waysRan.Clear();
	g_msRunsWere.Clear();
}

// Each class's Speed in map units a tic, cached by classId (0 unknown).
static TArray<unsigned int> g_classSpeedCache;

// Whether the real actor of this class would be solid and in the blockmap, from
// the class defaults, since every mirror's own flags say no.
static bool ghost_ClassCollides(unsigned int classId)
{
	const PClass * pType = NETWORK_GetClassFromIdentification((unsigned short)classId);
	if ((pType == NULL) || (pType->IsDescendantOf(RUNTIME_CLASS(AActor)) == false))
		return false;
	const AActor * pDef = GetDefaultByType(pType);
	if (pDef == NULL)
		return false;
	return ((pDef->flags & MF_SOLID) != 0)
		&& ((pDef->flags & (MF_NOBLOCKMAP | MF_NOCLIP)) == 0);
}

// [Kaori-Chani] Box scans ghost_SettleFloor ran, a window total for the ghostframe line.
static QWORD g_ghostFloorScans = 0;

// [Kaori-Chani] A mirror's floor and ceiling where it now stands, which no relink sets: the centre
// sector's planes, and the box's for a walker standing above that floor (ComputeMirrorFloorScan).
static void ghost_SettleFloor(AActor* pActor)
{
	sector_t* const pSec = pActor->Sector;
	pActor->floorz = pActor->dropoffz = pSec->floorplane.ZatPoint(pActor->x, pActor->y);
	pActor->ceilingz = pSec->ceilingplane.ZatPoint(pActor->x, pActor->y);
	pActor->floorsector = pActor->ceilingsector = pSec;
	pActor->floorpic = pSec->GetTexture(sector_t::floor);
	pActor->ceilingpic = pSec->GetTexture(sector_t::ceiling);
	const bool walker = (pActor->GetDefault()->flags & (MF_NOGRAVITY | MF_FLOAT)) == 0;
	if (ComputeMirrorFloorScan(walker, pActor->z.Raw(), pActor->floorz.Raw(), (int64_t)FRACUNIT))
	{
		P_FindFloorCeiling(pActor, 0);
		++g_ghostFloorScans;
	}
}

// [Kaori-Chani] Where the body stood as the mirrors' solidity was last judged (SolidAhead).
static fixed_t g_solidFrom[2] = { 0, 0 };

static void ghost_JudgedFrom(const AActor * pSelf)
{
	g_solidFrom[0] = pSelf->x;
	g_solidFrom[1] = pSelf->y;
}

static long long ghost_BodyDistSq(const AActor * pSelf, fixed_t x, fixed_t y)
{
	const long long dx = (long long)(x - pSelf->x) >> FRACBITS;
	const long long dy = (long long)(y - pSelf->y) >> FRACBITS;
	return dx * dx + dy * dy;
}

// [Kaori-Chani] The mirrors a body walked up to since the last run turn solid, as a frame that
// makes up a stall's tics can walk it past the band; the next run drops those it left.
void zx::netsnapshot::SolidAhead()
{
	const AActor * const pSelf = ((consoleplayer >= 0) && (consoleplayer < MAXPLAYERS))
		? players[consoleplayer].mo : NULL;
	if ((g_hot == NULL) || (pSelf == NULL) || (fua_csnap_collide == false)
		|| (ComputeSolidStale(ghost_BodyDistSq(pSelf, g_solidFrom[0], g_solidFrom[1]),
			fua_csnap_collide_dist) == false))
		return;
	ghost_JudgedFrom(pSelf);
	const long long in = (long long)fua_csnap_collide_dist * (long long)fua_csnap_collide_dist;
	for (unsigned int k = 0; k < g_mirrorIds.Size(); ++k)
	{
		const unsigned int id = g_mirrorIds[k];
		GhostHot & h = g_hot[id];
		if (h.bSolid || (h.bCollides == 0) || (g_mirror[id] == NULL)
			|| (ghost_BodyDistSq(pSelf, h.x, h.y) > in)
			|| (ghost_ClassCollides(GhostClassId(id)) == false))
			continue;
		// [Kaori-Chani] One with no legacy copy is linked as its class is, so only this changes.
		g_mirror[id]->flags &= ~MF_NOCLIP;
		h.bSolid = 1;
	}
}

static unsigned int ghost_SpeedForClass(unsigned int classId)
{
	if (classId >= g_classSpeedCache.Size())
	{
		const unsigned int was = g_classSpeedCache.Size();
		g_classSpeedCache.Resize(classId + 64);
		for (unsigned int i = was; i < g_classSpeedCache.Size(); ++i)
			g_classSpeedCache[i] = 0xFFFFFFFF;		// not yet resolved
	}

	unsigned int& slot = g_classSpeedCache[classId];
	if (slot != 0xFFFFFFFF)
		return slot;

	slot = 0;
	const PClass * pType = NETWORK_GetClassFromIdentification((unsigned short)classId);
	if ((pType != NULL) && (pType->IsDescendantOf(RUNTIME_CLASS(AActor))))
	{
		const AActor * pDef = GetDefaultByType(pType);
		if (pDef != NULL)
		{
			// Speed bounds how far it could move, a missile's or a walker's
			// step, 0 falling back to the time test.
			// [Kaori-Chani] >> keeps the fixed type; the whole units are what is wanted.
			const int units = (int)(pDef->Speed >> FRACBITS);
			if (units > 0)
				slot = (unsigned int)units;
		}
	}
	return slot;
}

// Public wrapper, for the replay's glide census.
unsigned int zx::netsnapshot::SpeedForClass(unsigned int classId)
{
	return ghost_SpeedForClass(classId);
}

// Creates one ghost's hollow mirror at its current position, as a far mirror
// may wait for its pose.
// [Kaori-Chani] Makes `pActor` the level's default skybox if it is a sky viewpoint.
static void ghost_TakeSkybox(AActor* pActor)
{
	if ((pActor != NULL) && pActor->IsKindOf(RUNTIME_CLASS(ASkyViewpoint)))
		P_SetDefaultSkybox(static_cast<ASkyViewpoint*>(pActor));	// [Doruk-Aksoy] features/portals: slot 0
}

// [Kaori-Chani] Points one sector plane at `pActor` if it is a sky viewpoint.
static void ghost_TakeSkyboxPlane(const SkyboxPlaneKept& plane, AActor* pActor)
{
	if ((pActor == NULL) || !pActor->IsKindOf(RUNTIME_CLASS(ASkyViewpoint))
		|| (plane.sector < 0) || (plane.sector >= numsectors))
		return;
	ASkyViewpoint* const pBox = static_cast<ASkyViewpoint*>(pActor);
	sectors[plane.sector].SetSkyBox(plane.ceiling ? sector_t::ceiling : sector_t::floor, pBox);	// [Doruk-Aksoy] which features/gamecopy notes
}

// [Kaori-Chani] The actor holding a net id: its legacy copy, else a mirror already here.
static AActor* ghost_HolderOf(unsigned int netID)
{
	AActor* const pFound = g_ActorNetIDList.findPointerByID((unsigned short)netID);
	return (pFound != NULL) ? pFound : MirrorForNetID(netID, false);
}

// [Doruk-Aksoy] features/actor-sync: id's mirror takes the synced keys the server told of it, unless
// it is still the id's last occupant's.
static void ghost_GiveSyncKeys(unsigned int id)
{
	const zx::actorsync::Store* const pStore = zx::actorsync::GetStore();
	if ((g_mirror == NULL) || (id >= SNAP_MAXID) || (g_mirror[id] == NULL) || (pStore == NULL)
		|| (g_mirrorOccupancy[id] != GhostOccupancy(id)))
		return;
	BYTE set = 0;
	const SnapSyncValues* const pValues = GhostSyncValues(id, set);
	if (pValues != NULL)
		pStore->give(g_mirror[id], set, pValues->v);
}

// [Kaori-Chani] A mirror made for another actor than its id's last takes nothing that one ran: its
// end, its way, or its detour clock, which would refuse this one's earlier tics.
static void ms_NewOccupant(unsigned int id, unsigned int gen)
{
	const unsigned int* const pAgain = g_msAgain.CheckKey(id);
	if ((pAgain == NULL) || (*pAgain == gen))
		return;
	g_endsRan.Remove(id);
	g_waysRan.Remove(id);
	g_msRunsWere.Remove(id);
	if (g_detourRan != NULL)
		g_detourRan[id] = 0;
}

// [MGOOOOOO] An actor of pType that leaves the level's totals and default skybox as they were, or NULL.
static AActor* ghost_SpawnUncounted(const PClass* pType, fixed_t x, fixed_t y, fixed_t z)
{
	// [Kaori-Chani] Its BeginPlay runs at tid 0 and net id 0, where a sky viewpoint takes an empty
	// default skybox, so the default is put back: the server's id says which one it is.
	ASkyViewpoint* const pDefaultSkybox = P_GetDefaultSkybox();
	AActor* const pActor = Spawn(pType, x, y, z, NO_REPLACE);
	P_SetDefaultSkybox(pDefaultSkybox);
	if (pActor == NULL)
		return NULL;
	// [Doruk-Aksoy] The totals come from the legacy copy or the server's totals each tic they move (features/net-replication), so the mirror's spawn takes its own count back.
	level.total_monsters -= pActor->CountsAsKill();
	level.total_items -= ((pActor->flags & MF_COUNTITEM) != 0);
	return pActor;
}

static AActor* ghost_CreateMirror(unsigned int id, unsigned short classId,
	fixed_t x, fixed_t y, fixed_t z)
{
	const PClass* pType = NETWORK_GetClassFromIdentification(classId);
	if (pType == NULL)
		return NULL;

	AActor* const pActor = ghost_SpawnUncounted(pType, x, y, z);
	if (pActor == NULL)
		return NULL;
	if (id < SNAP_MAXID)
		g_drawnClass[id] = classId;
	// A new mirror, including one recreated after a hard resync, draws its
	// target: nothing to interpolate from.
	if ((g_smooth != NULL) && (id < SNAP_MAXID))
		g_smooth[id].valid = false;

	// Parked where the thinker loop never runs it.
	pActor->ChangeStatNum(STAT_INFO);

	// Unlinked before MF_NOBLOCKMAP is set, which gates the unlink, keeping
	// only the sector link.
	pActor->UnlinkFromWorld();
	pActor->flags |= MF_NOBLOCKMAP | MF_NOGRAVITY | MF_NOCLIP;
	pActor->flags5 |= MF5_NOINTERACTION;
	pActor->LinkToWorld();
	ghost_SettleFloor(pActor);

	// The gameplay guards' mark, apart from the flags collision clears.
	pActor->NetworkFlags |= NETFL_MIRROR;

	// A mirror has no network identity of its own; it must never be confused
	// with a server-driven actor or free a net ID belonging to something else.
	pActor->NetID = 0;

	// Pinned against the collector, as g_mirror is no root, until a
	// deliberate Destroy clears it.
	pActor->ObjectFlags |= OF_Fixed;

	// Built with whatever the server has already said about this entity, which is what a
	// joiner and a re-enter need: the event may be long past.
	{
		const SnapProps * pProps = g_ghostProps.CheckKey(id);
		if (pProps != NULL)
		{
			ghost_ApplyPropsTo(pActor, *pProps);
			ghost_TakeUserVars(pActor, id);
			ghost_TakeTiming(pActor, id);
			++g_propsToMirror;
		}
	}
	// [Kaori-Chani] Its words told through the kept set's tic, with no writes of its own yet.
	ghost_UvFresh(id);

	g_mirror[id] = pActor;
	g_mirrorIds.Push(id);
	g_mirrorOccupancy[id] = GhostOccupancy(id);
	GhostGeneration(id, g_mirrorGen[id]);
	ms_NewOccupant(id, g_mirrorGen[id]);
	const int* const pMoved = g_msMoved.CheckKey(id);
	if ((pMoved != NULL) && (gametic - *pMoved <= TICRATE))
		g_msAgain[id] = g_mirrorGen[id];
	g_msMoved.Remove(id);
	g_mirrorIdOf[pActor] = id;
	ms_Forget(id);
	// [Doruk-Aksoy] Before any script of its own, its ClientSetup's first of all.
	ghost_GiveSyncKeys(id);
	if (zx::clientsetup::HasSetup(pActor))
		g_csDue[id] = pActor;
	// [Kaori-Chani] At level 3 a puff with a net id reaches the shooter as a mirror, not SpawnPuff.
	NoteServerPuff(pActor);

	// Fresh mirror, fresh tier: a recycled id must not inherit FAR and be
	// skipped by the rotor on its first frame.
	if (g_hot != NULL)
	{
		g_hot[id].tier = GTIER_NEAR;
		// [Kaori-Chani] It is made as at the newest tic, which the clock may still be behind.
		const int madeTic = NewestGameTic() - 1;
		g_hot[id].animTic = (WORD)((madeTic > g_mirrorClock) ? madeTic : g_mirrorClock);
		g_hot[id].animFrame = g_ghostFrames;
	}
	// [Kaori-Chani] A new mirror takes the wire's TID at its first sample, whatever it was before.
	if (g_mirrorWireTid != NULL)
		g_mirrorWireTid[id] = SNAP_TID_UNTAKEN;
	if (g_mirrorWireFlags != NULL)
		g_mirrorWireFlags[id].taken = false;
	if (g_mirrorWireSize != NULL)
		g_mirrorWireSize[id].taken = false;
	if (g_mirrorWireLooks != NULL)
		g_mirrorWireLooks[id].taken = false;
	// Instruments have lifetimes too: a gap differenced across a slot reuse
	// describes two unrelated actors.
	if (g_stLastAppearTic != NULL)
		g_stLastAppearTic[id] = 0;

	// The spawn state is the synced one, as a state index.
	g_mirrorSyncedState[id] = QStateForState(pActor->GetClass(), pActor->state);
	// [Kaori-Chani] It is the default skybox when the server's has its id and no legacy copy does.
	if ((g_defaultSkyboxID != 0) && (g_defaultSkyboxID == id)
		&& (g_ActorNetIDList.findPointerByID((unsigned short)id) == NULL))
		ghost_TakeSkybox(pActor);
	// [Kaori-Chani] And the sector planes the server points at its id, on the same terms.
	if (!g_skyboxPlanes.empty() && (g_ActorNetIDList.findPointerByID((unsigned short)id) == NULL))
	{
		const std::vector<SkyboxPlaneKept> planes =
			ComputeSkyboxPlanesOf(g_skyboxPlanes, (unsigned short)id);
		for (const SkyboxPlaneKept& plane : planes)
			ghost_TakeSkyboxPlane(plane, pActor);
	}
	// [Kaori-Chani] And the loops kept for its id, which it plays from here.
	if (!g_keptLoops.empty())
		ghost_PlayKeptLoops(id, pActor);
	// [Kaori-Chani] And the models the server changed on its id, which no record carries.
	if (const char *pszModels = ComputeKeptModelText(g_keptModels, id))
		CLIENT_TakeModelText(pActor, pszModels);
	// [MGOOOOOO] And its lights, which no PostBeginPlay gives it here, or a lamp that never leaves its first state shines for nobody (netdrawnlooks).
	if (Renderer != NULL)
		Renderer->StateChanged(pActor);
	++g_mirrorCount;
	return pActor;
}

void zx::netsnapshot::TakeDefaultSkybox(unsigned int netID)
{
	g_defaultSkyboxID = netID;
	if (netID == 0)
	{
		P_SetDefaultSkybox(NULL);
		return;
	}
	// [Kaori-Chani] Its legacy copy where there is one, as stock found it, else a mirror already
	// here; with neither, the mirror takes it as it enters.
	ghost_TakeSkybox(ghost_HolderOf(netID));
}

void zx::netsnapshot::TakeSectorSkybox(sector_t* pSector, unsigned int ceiling, unsigned int floor,
	bool noCeiling, bool noFloor)
{
	if (pSector == NULL)
		return;
	const int index = (int)(pSector - sectors);
	// [Kaori-Chani] The bits a SkyPicker with no viewpoint sets, so the sector ignores the default.
	// [Doruk-Aksoy] features/portals: the plain sky's slot now.
	if (noCeiling)
		pSector->SetSkyBox(sector_t::ceiling, NULL);
	if (noFloor)
		pSector->SetSkyBox(sector_t::floor, NULL);
	pSector->NoteChanged();	// [Doruk-Aksoy] features/gamecopy
	ComputeKeepSkyboxPlane(g_skyboxPlanes, index, true, (unsigned short)ceiling);
	ComputeKeepSkyboxPlane(g_skyboxPlanes, index, false, (unsigned short)floor);
	if (ceiling != 0)
		ghost_TakeSkyboxPlane(SkyboxPlaneKept{ index, true, (unsigned short)ceiling },
			ghost_HolderOf(ceiling));
	if (floor != 0)
		ghost_TakeSkyboxPlane(SkyboxPlaneKept{ index, false, (unsigned short)floor },
			ghost_HolderOf(floor));
}

//*****************************************************************************
//	HIDING THE LEGACY COPY
//
// Below level 3 a server-made legacy copy stands beside each ghost, hidden
// rather than destroyed, since the server still addresses it.

// Whether a player ghost must keep its own actor, as two do.
static bool ghost_ExcludedPlayer(unsigned int id)
{
	if ((id == 0) || (id > MAXPLAYERS))
		return false;

	// The local player, whose prediction ticks it, or every player when
	// it cannot be identified.
	const unsigned int local = IDList<AActor>::reservedIDForPlayer(consoleplayer);
	if ((local == 0) || (id == local))
		return true;

	// And whoever is viewed through, whose real actor the camera hides.
	const AActor* pCam = players[consoleplayer].camera;
	if ((pCam != NULL) && (pCam->player != NULL))
	{
		const int viewed = (int)(pCam->player - players);
		return (id == IDList<AActor>::reservedIDForPlayer(viewed));
	}
	return false;
}

// Player ghosts seen and skipped on the last frame.
static unsigned int g_playerGhostSeen = 0, g_playerGhostExcluded = 0;

// Ends a legacy copy's hide, showing it only when `reveal` (not for
// a ghost that has left).
static void ghost_ShowLegacy(unsigned int id, bool reveal)
{
	if ((g_hidLegacy == NULL) || (g_hidLegacy[id] == 0))
		return;

	AActor* pReal = (reveal) ? g_ActorNetIDList.findPointerByID((unsigned short)id) : NULL;
	if (pReal != NULL)
	{
		// Resume ticking: the actor is authoritative again.
		pReal->STFlags &= ~STFL_SNAPGHOSTHIDDEN;
		// Relinked, clearing only the bits the hide added.
		const DWORD added = (g_hidAddedFlags != NULL) ? g_hidAddedFlags[id] : 0;
		if (added != 0)
		{
			pReal->UnlinkFromWorld();
			// [Kaori-Chani] flags is a typed set here, so the recorded mask is named as one, as in
			// the matching add below.
			pReal->flags &= ~ActorFlags::FromInt(added);
			pReal->LinkToWorld();
		}
		// [Kaori-Chani] Its lights wake with it, as ghost_HideLegacy left them dormant.
		if (Renderer != NULL)
			Renderer->StateChanged(pReal);
	}
	if (g_hidAddedFlags != NULL)
		g_hidAddedFlags[id] = 0;
	if (g_hidRelinkPending != NULL)
		g_hidRelinkPending[id] = 0;
	if (g_hidLegacy[id] && (g_hidCount > 0))
		--g_hidCount;
	g_hidLegacy[id] = 0;
}

// [MGOOOOOO] The body of whoever is watched, which stands hidden from while the server kept them from this client, by its mirror's hide and by its MovePlayer without a place.
static void ghost_ShowWatched(unsigned int id, const SnapGhostPose& pose)
{
	AActor* const pReal = g_ActorNetIDList.findPointerByID((unsigned short)id);
	if ((pReal == NULL) || (id == IDList<AActor>::reservedIDForPlayer(consoleplayer)))
		return;
	ghost_ShowLegacy(id, true);
	if (pose.misc & SNAPMISC_INVISIBLE)
		pReal->renderflags |= RF_INVISIBLE;
	else
		pReal->renderflags &= ~RF_INVISIBLE;
}

static void ghost_ShowAllLegacy()
{
	if (g_hidLegacy == NULL)
		return;
	for (unsigned int id = 0; id < SNAP_MAXID; ++id)
	{
		if (g_hidLegacy[id])
			ghost_ShowLegacy(id, true);
	}
}

// Hides one legacy actor a ghost draws, `allowRelink` false deferring the
// linkage to the frame loop.
static void ghost_HideLegacy(unsigned int id, const AActor* pMirror, bool allowRelink)
{
	if (g_hidLegacy == NULL)
		return;

	AActor* pReal = g_ActorNetIDList.findPointerByID((unsigned short)id);

	if ((pReal == NULL) || (pReal == pMirror) || ghost_ExcludedPlayer(id))
		return;

	// [Doruk-Aksoy] Hidden by STFL_SNAPGHOSTHIDDEN alone, which the draw paths skip: an RF_INVISIBLE here read as the actor's own to every CheckFlag and A_CheckFlag on a client.

	// [Kaori-Chani] Whether this call hides it, so its lights go dormant once, below.
	const bool bNewlyHidden = (pReal->STFlags & STFL_SNAPGHOSTHIDDEN) == 0;

	// Stop it ticking: the mirror carries its motion and animation,
	// so its own Tick is pure cost.
	pReal->STFlags |= STFL_SNAPGHOSTHIDDEN;

	// [Kaori-Chani] Its lights go dormant, as the mirror attaches its own (netmirrorlights).
	if (bNewlyHidden && (Renderer != NULL))
		Renderer->StateChanged(pReal);

	// [MGOOOOOO] What was told before it came or was hidden, as a new mirror takes it.
	const SnapProps * const pProps = bNewlyHidden ? g_ghostProps.CheckKey(id) : NULL;
	if (pProps != NULL)
	{
		SnapProps none;
		memset(&none, 0, sizeof(none));
		ghost_TellCopy(id, *pProps, PropsMoved(none, *pProps));
	}

	if (g_hidLegacy[id] == 0)
	{
		g_hidLegacy[id] = 1;
		++g_hidCount;
	}

	// Out of the sector and blockmap lists, by only the bits the
	// actor did not already have.
	DWORD add = 0;
	if ((pReal->flags & MF_NOSECTOR) == 0)
		add |= MF_NOSECTOR;

	if (add == 0)
		return;

	// The list surgery waits for the frame loop.
	if (allowRelink == false)
	{
		if (g_hidRelinkPending != NULL)
			g_hidRelinkPending[id] = 1;
		return;
	}

	// One relink for both bits: LinkToWorld reads the flags, so the
	// unlink/modify/link sequence has to bracket every change.
	pReal->UnlinkFromWorld();
	pReal->flags |= ActorFlags::FromInt(add);	// [Kaori-Chani] a typed set, not a DWORD
	pReal->LinkToWorld();
	// [Kaori-Chani] The unlink saved touching_sectorlist for a relink MF_NOSECTOR then
	// skips: freed here, or the actor stays in every sector's touching list.
	P_DelSector_List();
	if (g_hidAddedFlags != NULL)
		g_hidAddedFlags[id] |= add;
	if (g_hidRelinkPending != NULL)
		g_hidRelinkPending[id] = 0;
}

// [Doruk-Aksoy] Legacy copies a mirror moved, re-posed or changed the life of, for the report.
static unsigned int g_legacyFollowed = 0;

// [MGOOOOOO] A coasting pose held at the wall, floor or thing its mirror's last visit found on this same record's way, as the mirror is.
static void ghost_StopAsMirror(unsigned int id, const SnapGhostPose& pose, fixed_t at[3])
{
	if ((pose.extrapolated == false) || (g_wallTrace == NULL))
		return;
	const GhostWallTrace& wt = g_wallTrace[id];
	const fixed_t from[3] = { pose.ox, pose.oy, pose.oz }, vel[3] = { pose.vx, pose.vy, pose.vz };
	if ((wt.ox == from[0]) && (wt.oy == from[1]) && (wt.oz == from[2])
		&& (wt.vx == vel[0]) && (wt.vy == vel[1]) && (wt.vz == vel[2]))
		ComputeStopClamp(wt.stop, from, vel, pose.exAccelZ, at);
}

// [MGOOOOOO] The place and heading this client gave a thing itself, and the server's then, for the actor scripts find by that id, or its mirror at level 3.
struct GhostOwnPose
{
	const AActor*	pOf;		// compared, never read
	int				spawnTic;
	unsigned int	own;		// SNAP_OWN_X on
	SnapPoseTold	told, given;
};
static TMap<unsigned int, GhostOwnPose> g_ownPoses;	// by net id, most maps holding none

static SnapPoseTold ghost_PoseTold(const SnapGhostPose& pose)
{
	const SnapPoseTold told = { { pose.x, pose.y, pose.z }, (DWORD)pose.angle, pose.pitch };
	return told;
}

static const AActor* ghost_PoseHolder(unsigned int id, const AActor* pMirror)
{
	const AActor* const pReal = g_ActorNetIDList.findPointerByID((unsigned short)id);
	return (pReal != NULL) ? pReal : pMirror;
}

// [MGOOOOOO] What is left of that pose against the server's sampled now, or NULL.
static const GhostOwnPose* ghost_OwnPose(unsigned int id, const AActor* pMirror, const SnapPoseTold& now)
{
	GhostOwnPose* const pOwn = (g_ownPoses.CountUsed() != 0) ? g_ownPoses.CheckKey(id) : NULL;
	if (pOwn == NULL)
		return NULL;
	const AActor* const pOf = ghost_PoseHolder(id, pMirror);
	pOwn->own = ((pOwn->pOf == pOf) && (pOwn->spawnTic == pOf->fua_spawnTic)) ? ComputeOwnPoseLeft(pOwn->own, pOwn->told, now) : 0;
	if (pOwn->own != 0)
		return pOwn;
	g_ownPoses.Remove(id);
	return NULL;
}

// [MGOOOOOO] The angle and pitch the server told id's actor had after server tic `tic` and when (GhostAngleAt), unless this client's own script gave its mirror others.
static bool ms_AngleAfter(unsigned int id, int tic, angle_t& angle, fixed_t& pitch, int& toldTic, bool bLeft)
{
	const GhostOwnPose* const pOwn = (g_ownPoses.CountUsed() != 0) ? g_ownPoses.CheckKey(id) : NULL;
	return ((pOwn == NULL) || ((pOwn->own & (SNAP_OWN_ANGLE | SNAP_OWN_PITCH)) == 0)) && GhostAngleAt(id, tic, angle, pitch, toldTic, bLeft);
}

void zx::netsnapshot::NoteOwnPose(const AActor* pActor, unsigned int own)
{
	BYTE stamp = 0;
	if ((NETWORK_InClientMode() == false) || (pActor == NULL) || (pActor->player != NULL) || (JoinedStamp(stamp) == false) || (LegacyLevel() < SNAPLEGACY_MOTION))
		return;
	const unsigned int id = NetIDOf(pActor);
	SnapGhostPose pose;
	if ((id <= MAXPLAYERS) || (id >= SNAP_MAXID) || (SampleGhostQuiet(id, NowMS(), pose) == false))
		return;
	const SnapPoseTold now = ghost_PoseTold(pose);
	GhostOwnPose row = {};
	if (const GhostOwnPose* const pLeft = ghost_OwnPose(id, pActor, now))
		row = *pLeft;
	const AActor* const pOf = ghost_PoseHolder(id, pActor);
	row.pOf = pOf;
	row.spawnTic = pOf->fua_spawnTic;
	row.told = now;
	row.own |= own;
	const fixed_t at[3] = { pActor->x, pActor->y, pActor->z };
	for (int k = 0; k < 3; ++k)
	{
		if (own & (SNAP_OWN_X << k))
			row.given.at[k] = at[k];
	}
	if (own & SNAP_OWN_ANGLE)
		row.given.angle = pActor->angle;
	if (own & SNAP_OWN_PITCH)
		row.given.pitch = pActor->pitch;
	g_ownPoses[id] = row;
}

// [Doruk-Aksoy] Below level 3 the hidden legacy copy is what a client's scripts and DECORATE reach (by TID, net id or pointer), and the commands that moved, animated and killed it are suppressed from level 1, so it takes its mirror's pose, state and life.
// [MGOOOOOO] Sampled quietly, as the drawn jumps are the frame's own sample's to measure and a tic asks twice, and for the tic's end, where the mirror is drawn by then and legacy's own move had a missile.
static void ghost_FollowLegacy(unsigned int id, const AActor* pMirror, unsigned int tickEndMS)
{
	if ((g_hidLegacy == NULL) || (g_hidLegacy[id] == 0) || ((g_hidRelinkPending != NULL) && g_hidRelinkPending[id]))
		return;
	AActor* pReal = g_ActorNetIDList.findPointerByID((unsigned short)id);
	if ((pReal == NULL) || (pReal == pMirror) || (pReal->player != NULL))
		return;
	SnapGhostPose pose;
	if (SampleGhostQuiet(id, tickEndMS, pose) == false)
		return;
	const GhostOwnPose* const pOwn = ghost_OwnPose(id, pMirror, ghost_PoseTold(pose));
	const unsigned int own = (pOwn != NULL) ? pOwn->own : 0;
	fixed_t at[3] = { pose.x, pose.y, pose.z };
	ghost_StopAsMirror(id, pose, at);
	for (int k = 0; k < 3; ++k)
	{
		if (own & (SNAP_OWN_X << k))
			at[k] = pOwn->given.at[k];
	}

	// Moved as a legacy MoveThing moved it, only when it moved: CLIENT_MoveThing holds the box floor the server does, where the mirror's floor is the one under its centre (netmonsterstairs).
	if ((pReal->x != at[0]) || (pReal->y != at[1]) || (pReal->z != at[2]))
		CLIENT_MoveThing(pReal, at[0], at[1], at[2]);
	pReal->angle = (own & SNAP_OWN_ANGLE) ? (angle_t)pOwn->given.angle : pose.angle;
	pReal->pitch = (own & SNAP_OWN_PITCH) ? pOwn->given.pitch : pose.pitch;
	ghost_CopyUserVars(pReal, pMirror);
	// [Doruk-Aksoy] The exact velocity its spawn command gave it is kept while the wire's quarter-unit step agrees, as a client's scripts read it.
	pReal->velx = ComputeHeldVelocity(pReal->velx, pose.vx);
	pReal->vely = ComputeHeldVelocity(pReal->vely, pose.vy);
	pReal->velz = ComputeHeldVelocity(pReal->velz, pose.vz);

	// The mirror's state assigned, not entered: the copy does not tick, and SetState would run the state's action, and its sound, a second time.
	if (pMirror->state != NULL)
	{
		pReal->state = pMirror->state;
		pReal->tics = pMirror->tics;
		pReal->sprite = pMirror->sprite;
		pReal->frame = pMirror->frame;
	}

	DWORD lifeBits = 0;
	lifeBits |= MF_SHOOTABLE;
	lifeBits |= MF_SOLID;
	lifeBits |= MF_FLOAT;
	lifeBits |= MF_SKULLFLY;
	switch (ComputeLegacyLife((pReal->flags & MF_CORPSE) != 0, (pose.misc & SNAPMISC_CORPSE) != 0))
	{
	case kSnapLifeDied:
		pReal->flags = ActorFlags::FromInt(ComputeLegacyDeathFlags(pReal->flags, MF_CORPSE, lifeBits));
		pReal->health = ComputeLegacyDeathHealth(pReal->health);
		break;
	case kSnapLifeRaised:
		pReal->flags = ActorFlags::FromInt(ComputeLegacyRaisedFlags(pReal->flags, pReal->GetDefault()->flags, MF_CORPSE, lifeBits));
		pReal->health = pReal->GetDefault()->health;
		break;
	default:
		break;
	}
	++g_legacyFollowed;
}

// [MGOOOOOO] Another player's copy, whose states stood still behind its mirror, goes on from the mirror's as it is shown again, or whoever turns to a player long dead sees and hears the death over again (netskullwatch).
static void ghost_CopyGoesOn(unsigned int id, const AActor* pMirror)
{
	AActor* const pReal = g_ActorNetIDList.findPointerByID((unsigned short)id);
	if ((pReal == NULL) || (pReal == pMirror) || (pReal->player == NULL) || (pReal->player == &players[consoleplayer])
		|| (pMirror->state == NULL) || (pReal->GetClass() != pMirror->GetClass()))
		return;
	pReal->SetState(pMirror->state, true);
	pReal->tics = pMirror->tics;
	// [MGOOOOOO] And the A_NoBlocking it missed.
	if (pReal->flags & MF_CORPSE)
		pReal->flags &= ~MF_SOLID;
}

// [MGOOOOOO] The copy of another player's body that broke, which the server has no more: theirs until they respawn, as whoever watches them looks from it until the head is here, but out of sight, out of the world and without the net id their next body takes.
void zx::netsnapshot::PutAwayBody(AActor* pCopy)
{
	pCopy->STFlags |= STFL_SNAPGHOSTHIDDEN;
	pCopy->UnlinkFromWorld();
	pCopy->flags |= MF_NOSECTOR|MF_NOBLOCKMAP;
	P_DelSector_List();
	ReleaseNetID(pCopy->NetID);
	pCopy->NetID = 0;
}

void zx::netsnapshot::NoteBodyMoved(unsigned int id)
{
	g_msMoved[id] = gametic;
}

AActor* zx::netsnapshot::TakeBackBody(unsigned int id)
{
	if ((id == 0) || (id > (unsigned int)MAXPLAYERS))
		return NULL;
	AActor* const pBody = players[id - 1].mo;
	if ((pBody == NULL) || (pBody->NetID != 0) || ((pBody->STFlags & STFL_SNAPGHOSTHIDDEN) == 0))
		return NULL;
	pBody->flags &= ~ActorFlags::FromInt((MF_NOSECTOR | MF_NOBLOCKMAP) & ~pBody->GetDefault()->flags.GetValue());
	pBody->LinkToWorld();
	return pBody;
}

static void ghost_WriteFlagWords(AActor* pActor, const DWORD words[SNAP_FLAGWORDS]);

// [MGOOOOOO] Each word's bits a mirror takes from its copy (ComputeFlagFollowed), worked out once as a frame asks for every mirror.
struct GhostFollowedBits
{
	DWORD w[SNAP_FLAGWORDS];
	GhostFollowedBits() { for (int k = 0; k < SNAP_FLAGWORDS; ++k) w[k] = ComputeFlagFollowed(k); }
};
static const GhostFollowedBits g_followedBits;

// [Doruk-Aksoy] Below level 3 the flag commands (A_ChangeFlag's SetThingFlags) still reach the hidden legacy copy, so the mirror the client draws takes its render words each frame, before the snapshot's own bits, keeping the RF_INVISIBLE the snapshot drives.
// [MGOOOOOO] And every other word, whose corpse, BRIGHT, FLOATBOB or FRIENDLY its picture, its lights and the automap's mark go by; another player's pawn is told them at every level.
static void ghost_FollowFlags(unsigned int id, AActor* pMirror)
{
	if ((g_hidLegacy == NULL) || (g_hidLegacy[id] == 0))
		return;
	const AActor* pReal = g_ActorNetIDList.findPointerByID((unsigned short)id);
	if ((pReal == NULL) || (pReal == pMirror))
		return;
	DWORD copy[SNAP_FLAGWORDS], now[SNAP_FLAGWORDS];
	ReadFlagWords(pReal, copy);
	ReadFlagWords(pMirror, now);
	DWORD changed = 0;
	for (int k = 0; k < SNAP_FLAGWORDS; ++k)
	{
		const DWORD next = ComputeMirrorRenderWord(now[k], copy[k], ~g_followedBits.w[k]);
		changed |= next ^ now[k];
		now[k] = next;
	}
	if (changed != 0)
		ghost_WriteFlagWords(pMirror, now);
}

// Mirror actor for a NetID, or NULL.
unsigned int g_mirrorLookupNoTable = 0, g_mirrorLookupBadId = 0;
unsigned int g_mirrorLookupEmpty = 0, g_mirrorLookupOk = 0;

// Measure local animation against what the server sent.
static unsigned int g_animPredictOk = 0, g_animPredictMiss = 0;

// Event-triggered phase refreshes the frame test would have skipped.
static unsigned int g_evPhaseForced = 0;

// Remote players' own actors repositioned from their ghost, and the tic that
// last happened on.
static unsigned int g_realPosed = 0;
static int g_realPoseTic = -1;
// [Kaori-Chani] The players whose pawn holds a velocity from their ghost, to stop once it is gone.
static BYTE g_pawnMoving[MAXPLAYERS];
// The same populations by render tier.
static unsigned int g_animTierOk[3] = { 0, 0, 0 };
static unsigned int g_animTierMiss[3] = { 0, 0, 0 };
static unsigned int g_animBehind[5] = { 0, 0, 0, 0, 0 };	// index 1..4, 4 = "4 or more"
static unsigned int g_animOffChain = 0;
static unsigned int g_animAhead = 0;		// mirror ran past the wire's frame
// Corrections withheld from a mirror resting in a final state the wire's
// state leads to, by the normal resync and by the hard one.
static unsigned int g_animTerminalHeld = 0, g_animTerminalHeldHard = 0;

void zx::netsnapshot::NoteBodyLeft(const AActor* pBody)
{
	if ((pBody == NULL) || (pBody->NetID <= MAXPLAYERS) || (pBody->NetID >= SNAP_MAXID) || (pBody->state == NULL))
		return;
	// [MGOOOOOO] SetState leaves a body the skin it wears for as long as its states show its class's own sprite.
	const FState* const pSpawn = pBody->GetDefault()->SpawnState;
	if ((pSpawn != NULL) && (pBody->state->sprite == pSpawn->sprite) && (pBody->sprite != pSpawn->sprite))
		g_bodySkins[pBody->NetID] = (WORD)pBody->sprite;
	else
		g_bodySkins.Remove(pBody->NetID);
}

// [MGOOOOOO] A told translation as this client has it: a left body's names a slot each machine fills by its own count, so it is the one this client's own copy of it was given.
static DWORD ghost_OwnTranslation(unsigned int id, const AActor* pMirror, DWORD told)
{
	if (GetTranslationType(told) != TRANSLATION_PlayerCorpses)
		return told;
	const AActor* const pReal = g_ActorNetIDList.findPointerByID((unsigned short)id);
	return ((pReal != NULL) && (pReal != pMirror) && pReal->IsKindOf(RUNTIME_CLASS(APlayerPawn))) ? pReal->Translation : told;
}

// The player a mirror stands in for, or -1, by walking the reserved range.
int zx::netsnapshot::MirrorPlayerNum(const AActor* pActor)
{
	if ((g_mirror == NULL) || (pActor == NULL))
		return -1;
	for (unsigned int p = 0; p < (unsigned int)MAXPLAYERS; ++p)
	{
		if (g_mirror[p + 1] == pActor)
			return (int)p;
	}
	return -1;
}

AActor* zx::netsnapshot::DrawnPlayerActor(int player)
{
	if ((player < 0) || (player >= MAXPLAYERS))
		return NULL;
	AActor* const pMirror = (g_mirror != NULL)
		? (AActor*)g_mirror[IDList<AActor>::reservedIDForPlayer(player)] : NULL;
	return ComputeReadsPlayerMirror(LegacyLevel(), SNAPLEGACY_ANIM, pMirror != NULL)
		? pMirror : players[player].mo;
}

// [MGOOOOOO] By player, the net id of what they look from once their body let go of them.
static WORD g_headOf[MAXPLAYERS];

void zx::netsnapshot::TakeHead(unsigned int player, unsigned int netID)
{
	if (player < (unsigned int)MAXPLAYERS)
		g_headOf[player] = (WORD)netID;
}

AActor* zx::netsnapshot::SeenFrom(int player)
{
	AActor* const pHead = (g_headOf[player] != 0) ? MirrorForNetID(g_headOf[player], false) : NULL;
	return ((pHead != NULL) && pHead->IsKindOf(RUNTIME_CLASS(APlayerChunk))) ? pHead : players[player].mo;
}

int zx::netsnapshot::PlayerSeenFrom(const AActor* pCamera)
{
	if ((pCamera != NULL) && (pCamera->player != NULL))
		return (int)(pCamera->player - players);
	return ComputeHeadOwner(g_headOf, MAXPLAYERS, NetIDOf(pCamera));
}

void zx::netsnapshot::NoteShownFrame(int tic, fixed_t frac)
{
	g_frameShown = GhostFrameShown();
	g_frameShown.bFrame = true;
	g_frameShown.tic = tic;
	g_frameShown.frac = frac;
}

void zx::netsnapshot::NoteShownPlayer(int player, const fixed_t at[3])
{
	g_frameShown.bHave[player] = true;
	for (int a = 0; a < 3; ++a)
		g_frameShown.at[player][a] = at[a];
	SnapShownFrame frame = { g_frameShown.tic, g_frameShown.frac, { at[0], at[1], at[2] }, -1 };
	ComputeShownFill(g_shownTold[player], frame.tic - 1, frame);
	ComputeShownNote(g_shownLog, player, frame);
}

// [Kaori-Chani] Where the newest snapshot has each played player as this tic is played, for the
// frames that draw it.
static void ghost_KeepShownTold()
{
	for (int pl = 0; pl < MAXPLAYERS; ++pl)
	{
		SnapShownTold told;
		SnapWatchRecord r;
		told.tic = gametic;
		if (ghost_IsPlayed(pl) && ComputeWatchNewest(g_played.at[pl], r))
		{
			told.waits = MAX(r.tic - g_played.at[pl].shown, 0);
			told.at[0] = r.told[0];
			told.at[1] = r.told[1];
			told.at[2] = ComputeStandTurn(r.told[2], r.hang);
		}
		ComputeShownTold(g_shownTold[pl], told);
	}
}

unsigned int zx::netsnapshot::TakeShownFrames(int player, std::vector<SnapShownFrame>& out)
{
	return ComputeShownTake(g_shownLog, player, out);
}

bool zx::netsnapshot::ShownAtCommand(int player, fixed_t at[3], fixed_t& back)
{
	back = g_commandBack;
	if ((player < 0) || (player >= MAXPLAYERS) || (g_commandShown.bHave[player] == false))
		return false;
	for (int a = 0; a < 3; ++a)
		at[a] = g_commandShown.at[player][a];
	return true;
}

// [Kaori-Chani] Where each of the others was on the screen as this command was made: in its last
// frame or, with none in SNAP_DRAWN_BACK tics, as the mirrors stand.
static unsigned int ghost_ListShown(SnapDrawnEntry* e)
{
	const bool bFrame = g_commandShown.bFrame
		&& (gametic - g_commandShown.tic <= SNAP_DRAWN_BACK);
	unsigned int count = 0;
	for (int p = 0; p < MAXPLAYERS; ++p)
	{
		const AActor* pShown = ((p != consoleplayer) && (g_mirror != NULL))
			? (AActor*)g_mirror[IDList<AActor>::reservedIDForPlayer(p)] : NULL;
		// [Kaori-Chani] The watched one has no mirror, and is drawn on a tic of their own.
		if ((pShown == NULL) && (p == g_played.watched))
			pShown = players[p].mo;
		if ((pShown == NULL) || (bFrame && (g_commandShown.bHave[p] == false)))
			continue;
		const fixed_t stands[3] = { pShown->x, pShown->y, pShown->z };
		const fixed_t* const on = bFrame ? g_commandShown.at[p] : stands;
		// [Kaori-Chani] One who hangs is looked for turned over as the record they are shown at is,
		// since on the tic they die the newest may be a corpse's already.
		const SnapPast& past = ClientPlayerPast(p);
		const int tic = ghost_IsPlayed(p) ? g_played.at[p].shown + 1 : past.newest;
		const fixed_t at[3] = { on[0], on[1],
			ComputeStandTurn(on[2], ComputePastHangAt(past, tic, pShown->height)) };
		if (ComputeDrawnPlace(past, at, e[count], g_played.play.ahead))
			e[count++].player = p;
	}
	return count;
}

// [Kaori-Chani] The tic the last frame showed everyone on, for a command made with nobody moving to
// tell it by, else the one the newest place held is under.
static double ghost_StillTic(int newest)
{
	if ((g_played.bOn == false) || (g_played.play.bHave == false))
		return (double)(newest + 1);
	const bool bFrame = g_commandShown.bFrame
		&& (gametic - g_commandShown.tic <= SNAP_DRAWN_BACK);
	const double now = ComputePlayShown(g_played.play);
	return bFrame ? ComputePlayShownAt(g_playShown, g_commandShown.tic, g_commandShown.frac, now)
		: now;
}

SnapDrawnTold zx::netsnapshot::DrawnTics(int echoTic, int ownReach)
{
	g_commandShown = g_frameShown;
	g_commandBack = ComputeFrameBack(gametic, g_commandShown.tic, g_commandShown.frac);
	g_drawnTold = SnapDrawnTold();
	g_drawnEcho = echoTic;
	if (g_bDrawnHave == false)
		return g_drawnTold;
	SnapDrawnEntry shown[MAXPLAYERS];
	const unsigned int count = ghost_ListShown(shown);
	const int newest = NewestGameTic();
	SnapDrawnFit fit;
	const bool bMoving = ComputeDrawnFit(shown, count, fit);
	if (bMoving)
		ComputeDrawnCount(g_drawnStats, fit, newest);
	g_drawnTold = ComputeDrawnTell(echoTic, bMoving ? fit.tic : ghost_StillTic(newest), shown,
		count, g_played.play.ahead);
	g_drawnTold.frame = g_commandShown.bFrame ? ComputeOwnByte(g_commandBack, ownReach) : 0;
	ComputeDrawnCountTold(g_drawnStats, shown, count, echoTic, g_drawnTold);
	return g_drawnTold;
}

int zx::netsnapshot::ToldOwnBack()
{
	return g_drawnTold.frame;
}

// [Kaori-Chani] The bodies RewindShownPlayers moved, from where and to where.
struct GhostRewound
{
	AActor*	pActor;
	fixed_t	was[3], put[3];
};
static TArray<GhostRewound> g_rewound;

// [Kaori-Chani] Relinked where it is put, its floor and all else unread, as it goes back at once.
static void ghost_PutForShot(AActor* pActor, const fixed_t at[3])
{
	pActor->UnlinkFromWorld();
	pActor->x = at[0];
	pActor->y = at[1];
	pActor->z = at[2];
	pActor->LinkToWorld();
}

bool zx::netsnapshot::RewindShownPlayers()
{
	g_rewound.Clear();
	if (g_drawnTold.all == 0)
		return false;
	for (int p = 0; p < MAXPLAYERS; ++p)
	{
		SnapPastPlace at;
		if ((p == consoleplayer) || (playeringame[p] == false)
			|| (ComputePastAt(ClientPlayerPast(p), g_drawnEcho * SNAP_DRAWN_STEPS
				- ComputeDrawnBehind(ComputeDrawnToldOf(g_drawnTold, p)), at,
				ComputeDrawnAheadOf(g_drawnTold, g_drawnEcho, p)) == false))
			continue;
		// [Kaori-Chani] A trace meets the pawn or the mirror, whichever the blockmap holds.
		AActor* const bodies[2] = { players[p].mo, DrawnPlayerActor(p) };
		for (int k = 0; k < 2; ++k)
		{
			AActor* const pActor = bodies[k];
			if ((pActor == NULL) || (pActor->flags & MF_NOBLOCKMAP) || (k && (pActor == bodies[0])))
				continue;
			const fixed_t z = ComputeStandTurn(at.z, ComputePastHang(at, pActor->height));
			const GhostRewound r = { pActor, { pActor->x, pActor->y, pActor->z },
				{ at.x, at.y, z } };
			g_rewound.Push(r);
			ghost_PutForShot(pActor, r.put);
		}
	}
	return true;
}

void zx::netsnapshot::RestoreShownPlayers()
{
	for (unsigned int k = 0; k < g_rewound.Size(); ++k)
		ghost_PutForShot(g_rewound[k].pActor, g_rewound[k].was);
	g_rewound.Clear();
}

void zx::netsnapshot::RewoundOffset(const AActor* pActor, fixed_t by[3])
{
	for (unsigned int k = 0; k < g_rewound.Size(); ++k)
	{
		if (g_rewound[k].pActor != pActor)
			continue;
		for (int a = 0; a < 3; ++a)
			by[a] = g_rewound[k].was[a] - g_rewound[k].put[a];
	}
}

unsigned int zx::netsnapshot::MirrorCount()
{
	return g_mirrorIds.Size();
}

AActor* zx::netsnapshot::MirrorAt(unsigned int k, unsigned int& id)
{
	id = 0;
	if ((g_mirror == NULL) || (k >= g_mirrorIds.Size()))
		return NULL;
	id = g_mirrorIds[k];
	return g_mirror[id];
}

void zx::netsnapshot::GiveMirrorsSyncKeys()
{
	unsigned int id = 0;
	for (unsigned int k = 0; k < MirrorCount(); ++k)
		if (MirrorAt(k, id) != NULL)
			ghost_GiveSyncKeys(id);
}

AActor* zx::netsnapshot::StandingMirrorAt(unsigned int k, unsigned int& id)
{
	AActor* const pMirror = MirrorAt(k, id);
	return MirrorStandsIn(pMirror) ? pMirror : NULL;
}

// [Kaori-Chani] The standing mirrors fua_actormaterials' listing adds after its thinker walk,
// installed from here since actormaterials sits below this module.
static void ghost_ListStandingMirrors(std::vector<AActor*>& out)
{
	unsigned int id = 0;
	for (unsigned int k = 0; k < zx::netsnapshot::MirrorCount(); ++k)
		if (AActor* const pMirror = zx::netsnapshot::StandingMirrorAt(k, id))
			out.push_back(pMirror);
}
static const bool s_listsMirrors =
	(zx::actormaterials::SetExtraActorWalk(&ghost_ListStandingMirrors), true);

// [Kaori-Chani] A round reset let every material instance go: each mirror forgets its slot, which
// would name another's, and takes its material and uniforms again, which may not come again.
static void ghost_RedressMirrors()
{
	unsigned int id = 0;
	for (unsigned int k = 0; k < zx::netsnapshot::MirrorCount(); ++k)
	{
		AActor* const pMirror = zx::netsnapshot::MirrorAt(k, id);
		if (pMirror == NULL)
			continue;
		zx::actormaterials::InitActor(pMirror);
		const SnapProps* const pProps = g_ghostProps.CheckKey(id);
		if (pProps != NULL)
			ghost_ApplyPropsTo(pMirror, *pProps, NULL, SNAP_PROPS_MATERIAL | SNAP_PROPS_UNIFORMS);
	}
}
static const bool s_redressesMirrors =
	(zx::actormaterials::SetExtraActorReset(&ghost_RedressMirrors), true);

bool zx::netsnapshot::MirrorIsDead(const AActor* pActor)
{
	if ((pActor == NULL) || ((pActor->NetworkFlags & NETFL_MIRROR) == 0))
		return false;
	const unsigned int id = NetIDOf(pActor);
	return (id != 0) && GhostCorpse(id);
}

int zx::netsnapshot::CountStandingMirrors(const std::function<bool(AActor*)>& counts)
{
	int n = 0;
	unsigned int id = 0;
	for (unsigned int k = 0; k < MirrorCount(); ++k)
	{
		AActor* const pMirror = StandingMirrorAt(k, id);
		if ((pMirror != NULL) && (MirrorIsDead(pMirror) == false) && counts(pMirror))
			++n;
	}
	return n;
}

AActor* zx::netsnapshot::FirstStandingMirrorIn(const PClass* type, const sector_t* pSector)
{
	unsigned int id = 0;
	for (unsigned int k = 0; k < MirrorCount(); ++k)
	{
		AActor* const pMirror = StandingMirrorAt(k, id);
		if ((pMirror != NULL) && (pMirror->Sector == pSector) && pMirror->IsKindOf(type))
			return pMirror;
	}
	return NULL;
}

// [Kaori-Chani] The [snap] shots line: this client's own traces and predicted puffs against the
// server's puffs, copies and new mirrors, [0] on legacy actors and [1] on mirrors.
static SnapShotPuff g_shotPuffs[kSnapShotPuffs];
static unsigned int g_shotPuffNext = 0, g_shotPuffCount = 0;
static unsigned int g_shotTraces = 0, g_shotHits[2] = { 0, 0 }, g_shotPredicted[2] = { 0, 0 };
static unsigned int g_shotServer = 0, g_shotDoubles[2] = { 0, 0 };

// [Kaori-Chani] Whether `pShooter` is this client's own player, whose shots the line follows.
static bool shot_Local(const AActor* pShooter)
{
	return (NETWORK_GetState() == NETSTATE_CLIENT) && (pShooter != NULL)
		&& (consoleplayer >= 0) && (consoleplayer < MAXPLAYERS)
		&& (pShooter == players[consoleplayer].mo);
}

int zx::netsnapshot::ClientShotHit(const AActor* pShooter, const AActor* pHit)
{
	if (shot_Local(pShooter))
	{
		++g_shotTraces;
		if (pHit != NULL)
			++g_shotHits[((pHit->NetworkFlags & NETFL_MIRROR) != 0) ? 1 : 0];
	}
	return (pHit != NULL) ? (int)NetIDOf(pHit) : -1;
}

void zx::netsnapshot::NotePredictedPuff(const AActor* pPuff, const AActor* pSource,
	const AActor* pVictim)
{
	if ((pPuff == NULL) || (pVictim == NULL) || (shot_Local(pSource) == false))
		return;
	SnapShotPuff& p = g_shotPuffs[g_shotPuffNext];
	g_shotPuffNext = (g_shotPuffNext + 1) % kSnapShotPuffs;
	if (g_shotPuffCount < kSnapShotPuffs)
		++g_shotPuffCount;
	p.classId = pPuff->GetClass()->getActorNetworkIndex();
	p.x = FIXED2DBL(pPuff->x);
	p.y = FIXED2DBL(pPuff->y);
	p.z = FIXED2DBL(pPuff->z);
	p.tic = gametic;
	p.onMirror = ((pVictim->NetworkFlags & NETFL_MIRROR) != 0);
	p.paired = false;
	++g_shotPredicted[p.onMirror ? 1 : 0];
}

void zx::netsnapshot::NoteServerPuff(const AActor* pPuff)
{
	if ((pPuff == NULL) || (NETWORK_GetState() != NETSTATE_CLIENT))
		return;
	const unsigned int classId = pPuff->GetClass()->getActorNetworkIndex();
	if (ComputeShotPuffCandidate(g_shotPuffs, g_shotPuffCount, classId, gametic) == false)
		return;
	++g_shotServer;
	const int k = ComputeShotPuffPair(g_shotPuffs, g_shotPuffCount, classId,
		FIXED2DBL(pPuff->x), FIXED2DBL(pPuff->y), FIXED2DBL(pPuff->z), gametic);
	if (k < 0)
		return;
	g_shotPuffs[k].paired = true;
	++g_shotDoubles[g_shotPuffs[k].onMirror ? 1 : 0];
}

AActor* zx::netsnapshot::MirrorForNetID(unsigned int id, bool bCount)
{
	if (g_mirror == NULL)
	{
		if (bCount)
			++g_mirrorLookupNoTable;
		return NULL;
	}
	if (id >= SNAP_MAXID)
	{
		if (bCount)
			++g_mirrorLookupBadId;
		return NULL;
	}

	// Read through TObjPtr's barrier once and keep the result: calling the
	// conversion operator twice can legitimately give two different answers.
	AActor* pMirror = g_mirror[id];
	if (bCount == false)
		return pMirror;
	if (pMirror == NULL)
		++g_mirrorLookupEmpty;
	else
		++g_mirrorLookupOk;
	return pMirror;
}

// Hides the legacy actors for what the delta just applied brought.
void zx::netsnapshot::HideEnteredLegacy()
{
	if ((g_hidLegacy == NULL) || (g_ghostsOn == false))
		return;

	unsigned int count = 0;
	const unsigned int* pIds = EnteredIds(count);
	if (pIds == NULL)
		return;

	// Flags only, the next GhostFrame taking the linkage.
	for (unsigned int i = 0; i < count; ++i)
		ghost_HideLegacy(pIds[i], NULL, false);
}

//*****************************************************************************
//	LOCAL ANIMATION
//
// Each mirror runs its own state machine between records, with no action
// functions but the spawners, the wire resyncing it.

// The highest render tier running the local state machine: 0 off, 1 NEAR,
// 2 NEAR and MID, 3 all.
CVAR(Int, fua_csnap_localanim, 3, CVAR_NOSETBYACS)

// The loop-hint census, off by default, as it walks a shadow state machine.
CVAR(Bool, fua_csnap_loopcensus, false, CVAR_NOSETBYACS | CVAR_FUA_DEV_MODE)

// Whether a mirror runs the state machine, which events are gated on too.
static bool ghost_MirrorAnimates(unsigned int id)
{
	if ((g_hot == NULL) || (id >= SNAP_MAXID))
		return false;

	return ((int)g_hot[id].tier < fua_csnap_localanim);
}

// How long the wire may be quiet before a disagreeing mirror takes its frame.
#define GHOST_ANIM_RESYNC_MS	1000



// "TROO C" rather than a packed integer, so a client reading and a server
// reading can be compared by eye.
static void ghost_DescribeFrame(WORD sprite, BYTE frame, char* pszOut, size_t len)
{
	const char* pszName = (sprite < sprites.Size()) ? sprites[sprite].name : "????";
	mysnprintf(pszOut, len, "%.4s %c", pszName, (char)('A' + (frame & 31)));
}

static bool ghost_StateMatches(const FState* pState, WORD wantSprite, BYTE wantFrame)
{
	if (pState->GetFrame() != (int)wantFrame)
		return false;

	// SPR_NOCHANGE and SPR_FIXED states inherit the actor's current sprite, so
	// they match on frame alone.
	return (pState->sprite == (int)wantSprite) ||
		(pState->sprite == SPR_NOCHANGE) ||
		(pState->sprite == SPR_FIXED);
}

// Records resolved by state this window, which gates the event and missile
// report block.
static unsigned int g_stateRecs = 0;

// Defined in capture.cpp: on a client too, the report's interval in seconds, 0 off.
EXTERN_CVAR(Int, fua_snap_stats)

// Set while the report runs with fua_snap_stats at 0, which still clears its counts on the
// same cadence so a report turned on later covers its own window, but prints nothing.
static bool g_ghostReportQuiet = false;

// A report line, unless the report is running quiet.
static void ghost_Print(const char* fmt, ...) GCCPRINTF(1, 2);
static void ghost_Print(const char* fmt, ...)
{
	if (g_ghostReportQuiet)
		return;
	va_list ap;
	va_start(ap, fmt);
	VPrintf(PRINT_HIGH, fmt, ap);
	va_end(ap);
}

// Prints a census by tier, each percentage beside its count.
static void ghost_PrintTierSplit(const char* pszWhat, const unsigned int* pOk,
	const unsigned int* pMiss)
{
	double pct[3];
	unsigned int tot[3];
	for (unsigned int t = 0; t < 3; ++t)
	{
		tot[t] = pOk[t] + pMiss[t];
		pct[t] = (tot[t] > 0) ? (100.0 * (double)pOk[t] / (double)tot[t]) : 0.0;
	}
	ghost_Print("[snap] %s by tier: near %.0f%% (%u) | mid %.0f%% (%u) | far %.0f%% (%u)\n",
		pszWhat, pct[0], tot[0], pct[1], tot[1], pct[2], tot[2]);
}

// bystate counts samples and agreements rather than ok/miss; convert.
static void ghost_PrintTierAgree(const char* pszWhat, const unsigned int* pAgree,
	const unsigned int* pSamp)
{
	unsigned int miss[3];
	for (unsigned int t = 0; t < 3; ++t)
		miss[t] = (pSamp[t] >= pAgree[t]) ? (pSamp[t] - pAgree[t]) : 0;
	ghost_PrintTierSplit(pszWhat, pAgree, miss);
}

// The same census by state identity rather than the drawn frame, which
// monsters share across states.
unsigned int g_stAgree = 0;
unsigned int g_stTierAgree[3] = { 0, 0, 0 };
unsigned int g_stTierSamp[3] = { 0, 0, 0 };
unsigned int g_stBehind[5] = { 0,0,0,0,0 };
unsigned int g_stAhead = 0;
unsigned int g_stOffChain = 0;
unsigned int g_stNoIdx = 0;

// The control-group split [exempt][tier], telling suppression's selection from
// its damage within one run.
unsigned int g_stSplitAgree[2][3] = { { 0,0,0 }, { 0,0,0 } };
unsigned int g_stSplitSamp[2][3] = { { 0,0,0 }, { 0,0,0 } };

// The mirror against the state the wire named, within four steps or diverged,
// by tics animated unaided (read with suppression off).
#define GST_GAPS 5
static const int g_stGapMax[GST_GAPS] = { 2, 5, 10, 20, 0x7FFFFFFF };
static unsigned int g_stGapSamp[GST_GAPS] = { 0,0,0,0,0 };
static unsigned int g_stGapAgree[GST_GAPS] = { 0,0,0,0,0 };

static void ghost_CensusGap(const AActor * pActor, FState * pWire, int gapTics)
{
	if ((pWire == NULL) || (gapTics <= 0))
		return;
	int b = 0;
	while ((b < GST_GAPS - 1) && (gapTics > g_stGapMax[b]))
		++b;
	++g_stGapSamp[b];
	if (pActor->state == pWire)
		++g_stGapAgree[b];
}

static void ghost_CensusByState(const AActor * pActor, FState * pWire, BYTE tier,
	unsigned int id)
{
	if (pWire == NULL) { ++g_stNoIdx; return; }
	const BYTE t = (tier < 3) ? tier : 2;

	// Control-group split, before the early return below so both columns count
	// the agreeing case.
	{
		const unsigned int ex = AppearExempt((WORD)id) ? 1u : 0u;
		++g_stSplitSamp[ex][t];
		if (pActor->state == pWire)
			++g_stSplitAgree[ex][t];
	}

	++g_stTierSamp[t];
	if (pActor->state == pWire) { ++g_stAgree; ++g_stTierAgree[t]; return; }
	const FState * pWalk = pActor->state;
	for (int step = 0; (step < 4) && (pWalk != NULL); ++step)
	{
		pWalk = pWalk->GetNextState();
		if (pWalk == pWire) { ++g_stBehind[step]; return; }
	}

	// And the other direction, bounded the same way, so a mirror that ran a
	// step or two past the wire is not counted as a full divergence.
	pWalk = pWire;
	for (int step = 0; (step < 4) && (pWalk != NULL); ++step)
	{
		pWalk = pWalk->GetNextState();
		if (pWalk == pActor->state) { ++g_stAhead; return; }
	}
	++g_stOffChain;
}



// The state the wire names through the server's resolver, or NULL, a psprite's
// against the weapon's class.
static FState * ghost_StateFromType(const PClass * pType, WORD idx)
{
	return StateFromQState(pType, idx);
}

static FState * ghost_StateFromIndex(const AActor * pActor, WORD idx)
{
	return StateFromQState(pActor->GetClass(), idx);
}

// [Kaori-Chani] A psprite state's default successor, for a record's walks.
static FState* ghost_PsprNext(FState* pState)
{
	return pState->GetNextState();
}

// [Kaori-Chani] A psprite state's duration on its layer, for a record's walks.
// [Doruk-Aksoy] features/subtic: at the speeds of player's layer.
struct GhostPsprTics
{
	const player_t* player;
	int position;
	int operator()(FState* pState) const { return PSpriteStay(player, pState, position); }
};

// [Kaori-Chani] Runs a psprite state's action for a remote player where it spawns, the pawn acting
// and the layer's owner owning it, as the local advance would.
static void ghost_PsprSpawn(player_t& player, int position, FState* pState)
{
	if ((IsSpawnerState(pState, false) == false) || StateRunsSpecial(pState))
		return;
	const pspdef_t* const pPsp = player.psprites.Find(position);
	AActor* const pOwner = ((pPsp != NULL) && pPsp->pawnOwned) ? static_cast<AActor*>(player.mo)
		: static_cast<AActor*>(player.ReadyWeapon);
	if ((player.mo != NULL) && (pOwner != NULL))
		pState->CallAction(player.mo, pOwner, NULL, true, position);
}

// [Kaori-Chani] Runs the spawners from pFrom, a jump's entry, through pTo along the default chain.
static void ghost_PsprWalk(player_t& player, int position, FState* pFrom, FState* pTo)
{
	FState* p = pFrom;
	for (int n = 0; (n < SNAP_MS_ENTRY_STEPS) && (p != NULL); ++n)
	{
		ghost_PsprSpawn(player, position, p);
		if (p == pTo)
			return;
		p = p->GetNextState();
	}
}

// [Kaori-Chani] Where a jump to pState runs from: the first weapon label whose zero-tic chain
// lands there, else pState itself, with the label's place in the list or -1.
static const int GHOST_PSPR_FIRES = 4;	// [Kaori-Chani] the labels that fire, first in the list
static const int GHOST_PSPR_IDLES = 12;	// [Kaori-Chani] and the first of Select, Deselect, Ready
static const int GHOST_PSPR_READY = 14;	// [Kaori-Chani] Ready's place there, its last
static FState* ghost_PsprEntry(const player_t& player, const PClass* pType, FState* pState, int position, int& label)
{
	static const ENamedName labels[] = { NAME_Fire, NAME_AltFire, NAME_Hold, NAME_AltHold,
		NAME_Flash, NAME_AltFlash, NAME_Reload, NAME_Zoom, NAME_User1, NAME_User2, NAME_User3,
		NAME_User4, NAME_Select, NAME_Deselect, NAME_Ready };
	const GhostPsprTics tics = { &player, position };
	label = -1;
	if (pType->ActorInfo == NULL)
		return pState;
	for (unsigned int i = 0; i < sizeof(labels) / sizeof(labels[0]); ++i)
	{
		FState* const pEntry = pType->ActorInfo->FindState(labels[i]);
		if ((pEntry != NULL) && (ComputePsprEntryWalk(pEntry, pState, ghost_PsprNext, tics) >= 0))
		{
			label = (int)i;
			return pEntry;
		}
	}
	return pState;
}

// [Kaori-Chani] A shot the server fired and the layer didn't, run as P_FireWeapon runs one, every
// action once: false where this client doesn't hold that weapon up.
static bool ghost_PsprFire(player_t& player, const PClass* pType, FState* pEntry, bool bAlt)
{
	AWeapon* const pWeapon = player.ReadyWeapon;
	if ((player.mo == NULL) || (pWeapon == NULL) || (pWeapon->GetClass() != pType))
		return false;
	pWeapon->bAltFire = bAlt;
	player.attackdown = true;
	P_SetPsprite(&player, ps_weapon, pEntry);
	return true;
}

// [Kaori-Chani] Psprite records wait for their player's own think, after whose step the weapon goes
// from each to the next as the server's did, running every action the server ran, once.

static unsigned int g_psprApply = 0, g_psprBadClass = 0, g_psprBadState = 0;

struct GhostPsprRecord
{
	SnapPSpriteState st;
	int tic;
};
// [Kaori-Chani] A jump the server's weapon or flash took, which no client's own action takes.
struct GhostPsprJump
{
	int position;
	const PClass* weapon;
	FState* from;
	FState* to;
	BYTE number;		// the player's count of them, as a record tells it
};
// [Kaori-Chani] A remote player's records and where they have its weapon's layer.
struct GhostPsprTrack
{
	bool bTold;			// whether one has come, this map and this player
	bool bSettled;		// and one been settled, so the fields from `at` hold
	bool bCounted;		// and that one told the server's count of entries
	BYTE buttons;		// SNAP_PSPR_* the newest told
	int toldTic;		// and the server tic it was captured on
	WORD toldClass;		// its weapon's, and that layer's state
	WORD toldState;
	int classTic;		// and the tic of the first record in a row with that weapon
	int think;			// the gametic of the player's last think
	int at;				// the server tic the layer is carried to
	int due;			// the one its state runs out on
	int flashDue;		// and the flash's
	BYTE atButtons;		// the buttons held there
	FState* pFrom;		// the state a missing frame's step left, till a record comes
	const PClass* pUp;	// the weapon the last record settled has up, NULL while it is raised
	BYTE jumped;		// the last jump the records settled include
	BYTE heard;			// the last to come
	BYTE upTo;			// the last to take now
	int late;			// the thinks a record has waited for its jump
	int taken[2];		// the jumps taken, by layer
	bool bPassing;		// whether `passed` is noted
	TArray<FState*> passed;		// the states missing frames' steps ran since the last record
	TArray<GhostPsprJump> jumps;
	TArray<GhostPsprRecord> waiting;
};
static GhostPsprTrack g_psprTrack[MAXPLAYERS];
static int g_psprSettling = -1;	// [Kaori-Chani] the player whose layers take told jumps now
// [Kaori-Chani] Whether a remote player's weapon was brought up here and hasn't been to Ready
// since, apart from its records, as a joiner's raise starts before the first of them.
static bool g_psprRaising[MAXPLAYERS];
// [Kaori-Chani] The newest server tic heard as each remote player's last switch was told, which the
// switch came after.
static int g_psprSwitchTic[MAXPLAYERS];
// [Kaori-Chani] Records kept for a player who isn't thinking, past which the oldest is settled, the
// jumps kept, and the thinks a record waits for a jump it includes that is still on its way.
static const unsigned int GHOST_PSPR_WAITING = 40, GHOST_PSPR_JUMPS = 64;
static const int GHOST_PSPR_PATIENCE = 35;

void zx::netsnapshot::ForgetPlayerWeapon(unsigned int player)
{
	if (player >= (unsigned int)MAXPLAYERS)
		return;
	g_psprTrack[player] = GhostPsprTrack();
	g_psprSwitchTic[player] = 0;
}

static void ghost_ForgetPsprites()
{
	for (unsigned int pl = 0; pl < (unsigned int)MAXPLAYERS; ++pl)
		ForgetPlayerWeapon(pl);
}

void zx::netsnapshot::NoteWeaponSwitch(const player_t *player)
{
	if ((player >= players) && (player < players + MAXPLAYERS))
		g_psprSwitchTic[player - players] = NewestGameTic();
}

void zx::netsnapshot::NoteWeaponRaise(const player_t *player, const PClass *pAway)
{
	if ((NETWORK_InClientMode() == false) || (player < players) || (player >= players + MAXPLAYERS))
		return;
	const int pl = (int)(player - players);
	g_psprRaising[pl] = (pl != consoleplayer);
	if (player->ReadyWeapon == NULL)
		return;
	// [Kaori-Chani] A record from before the switch would bring back the weapon put away, but one
	// of a further switch, whose own raise is still to come, is told once and stays.
	TArray<GhostPsprRecord>& waiting = g_psprTrack[pl].waiting;
	unsigned int stale = 0;
	for (; stale < waiting.Size(); ++stale)
	{
		const PClass* const pType =
			NETWORK_GetClassFromIdentification((SWORD)waiting[stale].st.weaponClass);
		if (ComputePsprStale(pType == player->ReadyWeapon->GetClass(),
			(pAway == NULL) || (pType == pAway), waiting[stale].tic, g_psprSwitchTic[pl]) == false)
			break;
	}
	waiting.Delete(0, (int)stale);
}

void zx::netsnapshot::NoteWeaponState(const player_t *player, const FState *state)
{
	if ((player < players) || (player >= players + MAXPLAYERS))
		return;
	bool& bRaising = g_psprRaising[player - players];
	if (bRaising && (player->ReadyWeapon != NULL))
		bRaising = (state != player->ReadyWeapon->GetReadyState());
}

static void ghost_PsprHold(player_t& player, BYTE buttons)
{
	player.cmd.ucmd.buttons &= ~(BT_ATTACK | BT_ALTATTACK);
	if (buttons & SNAP_PSPR_ATTACK)
		player.cmd.ucmd.buttons |= BT_ATTACK;
	if (buttons & SNAP_PSPR_ALTATTACK)
		player.cmd.ucmd.buttons |= BT_ALTATTACK;
}

static bool ghost_PsprLoops(const player_t& player, FState* pState, int position)
{
	const GhostPsprTics tics = { &player, position };
	return ComputePsprLoops(pState, ghost_PsprNext, tics);
}

static FState* ghost_PsprState(player_t& player, int position = ps_weapon)
{
	const pspdef_t* const pPsp = player.psprites.Find(position);
	return (pPsp != NULL) ? pPsp->state : NULL;
}

// [Kaori-Chani] The tics of a stay the player's thinks take, none for one held for good.
static int ghost_PsprLeft(const player_t& player, int tics)
{
	return ComputePsprLeft(tics, (player.cheats & CF_DOUBLEFIRINGSPEED) != 0);
}

static int& ghost_PsprTaken(unsigned int pl, int position)
{
	return g_psprTrack[pl].taken[(position == ps_flash) ? 1 : 0];
}

FState* zx::netsnapshot::TakeToldJump(const player_t *player, int position, FState *state)
{
	if ((g_psprSettling < 0) || (player != &players[g_psprSettling]))
		return NULL;
	GhostPsprTrack& t = g_psprTrack[g_psprSettling];
	if (t.bPassing && (position == ps_weapon))
		t.passed.Push(state);
	for (unsigned int i = 0; i < t.jumps.Size(); ++i)
	{
		const GhostPsprJump j = t.jumps[i];
		if (j.position != position)
			continue;
		if ((j.from != state) || (ComputeJumpWithin(j.number, t.upTo) == false)
			|| (player->ReadyWeapon == NULL) || (player->ReadyWeapon->GetClass() != j.weapon))
			return NULL;
		t.jumps.Delete(i);
		++ghost_PsprTaken((unsigned int)g_psprSettling, position);
		return j.to;
	}
	return NULL;
}

// [Kaori-Chani] Steps a layer behind its record up to pTo, at least one state, every action run as
// a tic runs it, with no attack button held: the server took the default chain there.
static void ghost_PsprCatchUp(player_t& player, int position, FState* pTo)
{
	const GhostPsprTics tics = { &player, position };
	const unsigned int pl = (unsigned int)(&player - players);
	const int taken = ghost_PsprTaken(pl, position);
	const DWORD held = player.cmd.ucmd.buttons & (BT_ATTACK | BT_ALTATTACK);
	player.cmd.ucmd.buttons &= ~(BT_ATTACK | BT_ALTATTACK);
	for (int n = 0; n < SNAP_MS_ENTRY_STEPS; ++n)
	{
		FState* const pState = ghost_PsprState(player, position);
		if (pState == NULL)
			break;
		FState* const pNext = pState->GetNextState();
		const FState* const pLands = ComputePsprLanding(pNext, ghost_PsprNext, tics);
		P_SetPsprite(&player, position, pNext);
		// [Kaori-Chani] An action or a told jump that took the layer elsewhere ends it.
		const FState* const pNow = ghost_PsprState(player, position);
		if ((pNow == pTo) || (pNow != pLands) || (ghost_PsprTaken(pl, position) != taken))
			break;
	}
	player.cmd.ucmd.buttons |= held;
}

// [Kaori-Chani] The weapon's layer one state on, as the server's step takes it with those buttons,
// so a refire or an action's own jump goes where it went there.
static void ghost_PsprStep(player_t& player, BYTE buttons)
{
	FState* const pState = ghost_PsprState(player);
	if (pState == NULL)
		return;
	ghost_PsprHold(player, buttons);
	P_SetPsprite(&player, ps_weapon, pState->GetNextState());
}

// [Kaori-Chani] A step and, where it comes to Ready with a button held, the shot the server's
// P_CheckWeaponFire starts the same tic.
static void ghost_PsprRound(player_t& player, const PClass* pType, BYTE buttons)
{
	ghost_PsprStep(player, buttons);
	const bool bFire = (player.WeaponState & WF_WEAPONREADY) && (buttons & SNAP_PSPR_ATTACK);
	const bool bAlt = (player.WeaponState & WF_WEAPONREADYALT) && (buttons & SNAP_PSPR_ALTATTACK);
	if ((bFire == false) && (bAlt == false))
		return;
	FState* const pEntry = pType->ActorInfo->FindState(bFire ? NAME_Fire : NAME_AltFire);
	if (pEntry != NULL)
		ghost_PsprFire(player, pType, pEntry, bFire == false);
}

// [Kaori-Chani] Carries the weapon's layer through the tics up to `to` whose frames, or part of
// them, are missing. One that came whole with no record says the layer's state is still its own.
static void ghost_PsprAdvance(unsigned int pl, int to)
{
	GhostPsprTrack& t = g_psprTrack[pl];
	player_t& player = players[pl];
	// [Kaori-Chani] The newest frame isn't missing while the rest of it is still coming.
	to = MIN(to, EndedGameTic());
	t.bPassing = true;
	for (int tic = MAX(t.at + 1, to - SNAP_PSPR_MAXAGE); tic <= to; ++tic)
	{
		FState* const pWas = ghost_PsprState(player);
		if (HeardGameTic(tic) || (t.due > tic) || ghost_PsprLoops(player, pWas, ps_weapon))
			continue;
		ghost_PsprStep(player, t.atButtons);
		FState* const pNow = ghost_PsprState(player);
		const int stay = (pNow != NULL) ? player.psprites[ps_weapon].tics : 0;
		t.due = tic + ghost_PsprLeft(player, stay);
		t.pFrom = (pNow != pWas) ? pWas : NULL;
	}
	t.bPassing = false;
	t.at = MAX(t.at, to);
}

static bool ghost_PsprReaches(player_t& player, int position, FState* pTo)
{
	const GhostPsprTics tics = { &player, position };
	return ComputePsprReach(ghost_PsprState(player, position), 1, pTo, SNAP_PSPR_MAXAGE + 1,
		ghost_PsprNext, tics) >= 0;
}

// [Kaori-Chani] The weapon's layer on to its record's state, or to the one a told jump left: along
// the default chain, by a step with the record's buttons, or by a shot.
static void ghost_PsprFollow(unsigned int pl, const PClass* pType, FState* pTo, BYTE buttons)
{
	player_t& player = players[pl];
	const int taken = ghost_PsprTaken(pl, ps_weapon);
	const auto bThere = [&] { return (ghost_PsprState(player) == pTo)
		|| (ghost_PsprTaken(pl, ps_weapon) != taken); };
	if (ghost_PsprReaches(player, ps_weapon, pTo))
	{
		ghost_PsprCatchUp(player, ps_weapon, pTo);
		return;
	}
	if (ghost_PsprLoops(player, ghost_PsprState(player), ps_weapon) == false)
	{
		ghost_PsprStep(player, buttons);
		if (bThere())
			return;
		if (ghost_PsprReaches(player, ps_weapon, pTo))
		{
			ghost_PsprCatchUp(player, ps_weapon, pTo);
			return;
		}
	}
	int label;
	FState* pEntry = ghost_PsprEntry(player, pType, pTo, ps_weapon, label);
	const bool bFires = (label >= 0) && (label < GHOST_PSPR_FIRES);
	// [Kaori-Chani] A weapon still on its raise is up on the server, so Ready's entry runs once as
	// A_Raise would run it, its own jumps too, and nothing between there and the record's state.
	AWeapon* const pHeld = player.ReadyWeapon;
	const bool bRaising = g_psprRaising[pl] && (pHeld != NULL) && (player.PendingWeapon != pHeld);
	const auto Up = [&] {
		player.psprites[ps_weapon].sy = WEAPONTOP;
		P_SetPsprite(&player, ps_weapon, pHeld->GetReadyState());
	};
	if (ComputePsprRaised(bRaising, bFires, bRaising ? pHeld->GetReadyState() : NULL,
		bRaising ? pHeld->GetUpState() : NULL, pTo, ghost_PsprNext, IsWeaponMoveState))
	{
		Up();
		return;
	}
	// [Kaori-Chani] A shot told while the raise waits here came out of Ready, whose entry it left.
	if (bRaising && bFires)
		Up();
	bool bAlt = (label & 1) != 0;	// AltFire and AltHold are the list's odd ones
	// [Kaori-Chani] No label lands there by default, so a shot from Ready may jump its own way.
	const bool bGuess = (label < 0) && (buttons != 0)
		&& ((player.WeaponState & (WF_WEAPONREADY | WF_WEAPONREADYALT)) != 0);
	if (bGuess)
	{
		bAlt = (buttons & SNAP_PSPR_ATTACK) == 0;
		pEntry = pType->ActorInfo->FindState(bAlt ? NAME_AltFire : NAME_Fire);
	}
	if ((bGuess || bFires) && (pEntry != NULL))
	{
		ghost_PsprHold(player, buttons);
		if (ghost_PsprFire(player, pType, pEntry, bAlt))
		{
			if ((bThere() == false) && ghost_PsprReaches(player, ps_weapon, pTo))
				ghost_PsprCatchUp(player, ps_weapon, pTo);
			return;
		}
	}
	// [Kaori-Chani] An entry that fires nothing runs its spawners alone.
	ghost_PsprWalk(player, ps_weapon, (label >= 0) ? pEntry : pTo, pTo);
}

// [Kaori-Chani] A layer through the jumps its record includes, each taken as its state runs, or
// straight away where the layer has run it already or can't be brought to it.
static void ghost_PsprJumps(unsigned int pl, const PClass* pType, int position, BYTE buttons)
{
	GhostPsprTrack& t = g_psprTrack[pl];
	player_t& player = players[pl];
	int& taken = ghost_PsprTaken(pl, position);
	for (unsigned int n = 0; n < GHOST_PSPR_JUMPS; ++n)
	{
		unsigned int i = 0;
		while ((i < t.jumps.Size()) && (t.jumps[i].position != position))
			++i;
		if ((i == t.jumps.Size()) || (ComputeJumpWithin(t.jumps[i].number, t.upTo) == false))
			return;
		const GhostPsprJump j = t.jumps[i];
		if (j.weapon != pType)
		{
			t.jumps.Delete(i);
			continue;
		}
		// [Kaori-Chani] A loop of the layer's own runs that state on this client's tics.
		bool bRan = (j.from == NULL) || (ghost_PsprReaches(player, position, j.from)
			&& ghost_PsprLoops(player, ghost_PsprState(player, position), position));
		for (unsigned int k = 0; (position == ps_weapon) && (k < t.passed.Size()); ++k)
			bRan |= (t.passed[k] == j.from);
		const int was = taken;
		if ((bRan == false) && (position == ps_weapon))
			ghost_PsprFollow(pl, pType, j.from, buttons);
		else if ((bRan == false) && ghost_PsprReaches(player, position, j.from))
			ghost_PsprCatchUp(player, position, j.from);
		if (taken != was)
			continue;
		for (i = 0; i < t.jumps.Size(); ++i)
		{
			if (t.jumps[i].number == j.number)
			{
				t.jumps.Delete(i);
				break;
			}
		}
		++taken;
		P_SetPsprite(&player, position, j.to);
		PSpriteEntered(&player, position);	// [Kaori-Chani] the jumping state's own, as DoJump's
	}
}

// [MGOOOOOO] Puts a layer in its record's state, with the look the server's took on entering it where no step here led there, as past a jump by an item this client isn't told of.
static void ghost_PsprPut(player_t& player, int position, FState* pState)
{
	pspdef_t& layer = player.psprites[position];
	if (layer.state != pState)
	{
		P_SetPspriteLook(&layer, pState);
		if ((position == ps_weapon) && IsWeaponReadyState(pState))
			DoReadyWeaponToBob(player.mo);
	}
	layer.state = pState;
}

// [Doruk-Aksoy] Whether P_BringUpWeapon would raise a weapon of this class: the pending one, or its powered sister.
static bool ghost_PsprPends(const player_t& player, const PClass* pType)
{
	AWeapon* const pPending = player.PendingWeapon;
	if ((pPending == WP_NOCHANGE) || (pPending == NULL))
		return false;
	AWeapon* const pSister = pPending->SisterWeapon;
	return (pPending->GetClass() == pType) || ((pSister != NULL)
		&& (pSister->WeaponFlags & WIF_POWERED_UP) && (pSister->GetClass() == pType));
}

// [Kaori-Chani] Both layers to one record, false where it is older than a step already made.
static bool ghost_SettleLayers(unsigned int pl, const GhostPsprRecord& rec)
{
	const SnapPSpriteState& st = rec.st;
	player_t& player = players[pl];
	GhostPsprTrack& t = g_psprTrack[pl];
	// [Kaori-Chani] A reference that outlives the actions below: a reserved layer never goes.
	pspdef_t& weapon = player.psprites[ps_weapon];
	pspdef_t& flash = player.psprites[ps_flash];
	// weaponClass 0 is no weapon, which blanks both layers.
	if (st.weaponClass == 0)
	{
		weapon.state = NULL;
		flash.state = NULL;
		t.bSettled = false;
		++g_psprApply;
		return true;
	}
	const PClass* const pType = NETWORK_GetClassFromIdentification((SWORD)st.weaponClass);
	if (pType == NULL)
	{
		// Two ends disagreeing about their classes, or a class this client's
		// WADs lack: counted, and the layer left where it was.
		++g_psprBadClass;
		return true;
	}

	// [Doruk-Aksoy] Else its state would replace the lowering that ends in the raise, which A_Raise then starts over.
	if (ComputePsprBringsUp((player.ReadyWeapon != NULL) && (player.ReadyWeapon->GetClass() == pType),
		ghost_PsprPends(player, pType), t.toldClass == st.weaponClass, rec.tic, t.classTic))
	{
		t.bSettled = false;
		P_BringUpWeapon(&player);
	}

	const bool bHolds = (player.ReadyWeapon != NULL) && (player.ReadyWeapon->GetClass() == pType)
		&& (weapon.state != NULL);
	const bool bWasSettled = bHolds && t.bSettled;
	const int wasTaken = t.taken[0];
	if (bWasSettled)
		ghost_PsprAdvance(pl, rec.tic - 1);
	FState* const pState = ghost_StateFromType(pType, st.qstate[0]);
	const int recTics = (st.qtics[0] == 255) ? -1 : (int)st.qtics[0];
	const int recDue = rec.tic + ghost_PsprLeft(player, recTics);
	const bool bEarly = t.bSettled && (pState != NULL) && (pState == t.pFrom)
		&& (pState != weapon.state) && (t.due > rec.tic) && (st.jumps == t.jumped);
	t.at = MAX(t.at, rec.tic);
	t.atButtons = st.buttons;
	// [Kaori-Chani] A missing frame's step may be a tic early where the server stood still.
	if (bEarly)
		return false;
	if (bHolds)
		ghost_PsprJumps(pl, pType, ps_weapon, st.buttons);
	if (st.qstate[0] == SNAP_STATE_UNKNOWN)
		weapon.state = NULL;	// Genuinely unset.
	else if (pState == NULL)
		// Not this class's state, so left alone rather than overwritten.
		++g_psprBadState;
	else
	{
		if (weapon.state != pState)
		{
			if (bHolds)
				ghost_PsprFollow(pl, pType, pState, st.buttons);
			else
			{
				int label;
				FState* const pEntry = ghost_PsprEntry(player, pType, pState, ps_weapon, label);
				const bool bHeld = (player.ReadyWeapon != NULL)
					&& (player.ReadyWeapon->GetClass() == pType);
				if (ComputePsprEntryRuns(label == GHOST_PSPR_READY, bHeld))
					ghost_PsprWalk(player, ps_weapon, pEntry, pState);
			}
		}
		// [Kaori-Chani] A loop came round to the state it left, so its actions run once more, but a
		// jump that brought the layer here has run them.
		else if (bWasSettled && (t.taken[0] == wasTaken) && !ghost_PsprLoops(player, pState, ps_weapon))
		{
			const bool bCount = t.bCounted && (st.counted != 0);
			const int stay = ghost_PsprLeft(player, PSpriteStay(&player, pState, ps_weapon));
			bool bRound = bCount || ComputePsprReentered(t.due, recDue, stay);
			for (int n = 0; bRound && (n < SNAP_PSPR_ENTRIES / 2); ++n)
			{
				if (bCount && (ComputeEntriesMissed(st.entries, PSpriteEntries(pl)) == 0))
					break;
				ghost_PsprRound(player, pType, st.buttons);
				bRound = (ghost_PsprLoops(player, weapon.state, ps_weapon) == false)
					&& (bCount || ((weapon.state != pState) && (n + 1 < SNAP_PSPR_MAXAGE)));
			}
		}
		ghost_PsprPut(player, ps_weapon, pState);
		weapon.tics = recTics;
		t.due = recDue;
		t.pFrom = NULL;
		t.bSettled = bHolds;
		t.bCounted = st.counted != 0;
		PSpriteEntries(pl) = st.entries;
	}
	// [Kaori-Chani] After the layer's steps, whose A_Raise waits by the records before this one.
	int upLabel;
	ghost_PsprEntry(player, pType, pState, ps_weapon, upLabel);
	t.pUp = ComputePsprUp((upLabel >= 0) && (upLabel < GHOST_PSPR_FIRES),
		pType->ActorInfo->FindState(NAME_Ready), pType->ActorInfo->FindState(NAME_Select), pState,
		ghost_PsprNext, IsWeaponMoveState) ? pType : NULL;

	if (bHolds)
		ghost_PsprJumps(pl, pType, ps_flash, st.buttons);
	if (st.qstate[1] == SNAP_STATE_UNKNOWN)
	{
		// [Kaori-Chani] A flash whose tics ran out since the last record runs on to its end.
		for (int n = 0; bWasSettled && (n < SNAP_PSPR_MAXAGE) && (t.flashDue <= rec.tic)
			&& (ghost_PsprLoops(player, flash.state, ps_flash) == false); ++n)
		{
			P_SetPsprite(&player, ps_flash, flash.state->GetNextState());
			t.flashDue += (flash.state != NULL) ? ghost_PsprLeft(player, flash.tics) : 0;
		}
		// Genuinely unset - an empty flash layer is the common case.
		flash.state = NULL;
	}
	else if (FState* const pFlash = ghost_StateFromType(pType, st.qstate[1]))
	{
		if ((flash.state != pFlash) && ghost_PsprReaches(player, ps_flash, pFlash))
			ghost_PsprCatchUp(player, ps_flash, pFlash);
		else if (flash.state != pFlash)
		{
			int label;
			FState* const pEntry = ghost_PsprEntry(player, pType, pFlash, ps_flash, label);
			ghost_PsprWalk(player, ps_flash, pEntry, pFlash);
		}
		ghost_PsprPut(player, ps_flash, pFlash);
		flash.tics = (st.qtics[1] == 255) ? -1 : (int)st.qtics[1];
		t.flashDue = rec.tic + ghost_PsprLeft(player, flash.tics);
	}
	else
		++g_psprBadState;
	++g_psprApply;
	return true;
}

static void ghost_SettlePSprite(unsigned int pl, const GhostPsprRecord& rec)
{
	GhostPsprTrack& t = g_psprTrack[pl];
	g_psprSettling = (int)pl;
	t.upTo = rec.st.jumps;
	const bool bTook = ghost_SettleLayers(pl, rec);
	g_psprSettling = -1;
	if (bTook == false)
		return;
	t.passed.Clear();
	t.jumped = rec.st.jumps;
	if (ComputeJumpWithin(t.heard, t.jumped))
		t.heard = t.jumped;
	while ((t.jumps.Size() > 0) && ComputeJumpWithin(t.jumps[0].number, t.jumped))
		t.jumps.Delete(0);
}

static void ghost_TakePSprite(unsigned int id, const SnapPSpriteState & st, unsigned int ageTics)
{
	if ((id == 0) || (id > (unsigned int)MAXPLAYERS))
		return;

	// Invert the reserved id through the same rule that made it, rather than
	// assuming the arithmetic (3.1).
	unsigned int pl = MAXPLAYERS;
	for (unsigned int p = 0; p < (unsigned int)MAXPLAYERS; ++p)
	{
		if ((unsigned int)IDList<AActor>::reservedIDForPlayer((int)p) == id)
		{
			pl = p;
			break;
		}
	}
	if (pl >= (unsigned int)MAXPLAYERS)
		return;

	// The local player's psprites are predicted, never overwritten (4.2).
	if ((int)pl == consoleplayer)
		return;
	if ((playeringame[pl] == false) || (players[pl].mo == NULL))
		return;

	// [Kaori-Chani] A frame that comes late still hands its records over, and one older than what
	// this player last told would hold a button they have let go.
	GhostPsprTrack& t = g_psprTrack[pl];
	GhostPsprRecord rec;
	rec.st = st;
	rec.tic = NewestGameTic() - (int)ageTics;
	if (t.bTold && (rec.tic < t.toldTic))
		return;
	if (t.bTold == false)
		t.jumped = t.heard = st.jumps;	// [Kaori-Chani] the jumps before it ran as they came
	if ((t.bTold == false) || (t.toldClass != st.weaponClass))
		t.classTic = rec.tic;
	t.toldClass = st.weaponClass;
	t.toldState = st.qstate[0];
	t.toldTic = rec.tic;
	t.buttons = st.buttons;
	t.bTold = true;
	if (t.waiting.Size() >= GHOST_PSPR_WAITING)
	{
		const GhostPsprRecord oldest = t.waiting[0];
		t.waiting.Delete(0);
		ghost_SettlePSprite(pl, oldest);
	}
	t.waiting.Push(rec);
}

// [Kaori-Chani] The slot of a remote player whose records this client takes, or -1.
static int ghost_PsprSlot(const player_t* player)
{
	if ((NETWORK_InClientMode() == false) || (player < players) || (player >= players + MAXPLAYERS))
		return -1;
	const int pl = (int)(player - players);
	return ((pl == consoleplayer) || (g_psprTrack[pl].bTold == false)) ? -1 : pl;
}

bool zx::netsnapshot::RecordsFire(const player_t *player)
{
	return ghost_PsprSlot(player) >= 0;
}

const PClass* zx::netsnapshot::ShotWeaponClass(const player_t *player)
{
	const int pl = (player != NULL) ? ghost_PsprSlot(player) : -1;
	const WORD told = (pl >= 0) ? g_psprTrack[pl].toldClass : (WORD)0;
	const PClass* const pType = (told != 0)
		? NETWORK_GetClassFromIdentification((SWORD)told) : NULL;
	if ((pType == NULL) || (pType->ActorInfo == NULL))
		return NULL;
	const GhostPsprTrack& t = g_psprTrack[pl];
	FState* const pState = (t.toldState != SNAP_STATE_UNKNOWN)
		? ghost_StateFromType(pType, t.toldState) : NULL;
	int label = -1;
	if (pState != NULL)
		ghost_PsprEntry(*player, pType, pState, ps_weapon, label);
	// [Kaori-Chani] A Ready of several frames has only its first by the label.
	const bool bIdle = (label >= GHOST_PSPR_IDLES) || ((pState != NULL)
		&& (IsWeaponMoveState(pState) || ((label < 0) && ComputePsprOnChain(
			pType->ActorInfo->FindState(NAME_Ready), pState, ghost_PsprNext))));
	// [Kaori-Chani] The last switch told of, by command, till it is brought up here and after.
	const AWeapon* const pTold = ((player->PendingWeapon != WP_NOCHANGE)
		&& (player->PendingWeapon != NULL)) ? player->PendingWeapon : player->ReadyWeapon;
	return ((pTold != NULL) && ComputeShotIsTold(bIdle, t.classTic, g_psprSwitchTic[pl]))
		? pTold->GetClass() : pType;
}

bool zx::netsnapshot::RaiseWaits(const player_t *player)
{
	const int pl = ghost_PsprSlot(player);
	const AWeapon* const pHeld = (pl >= 0) ? player->ReadyWeapon : NULL;
	return ComputeRaiseWaits(pl >= 0, pHeld != NULL,
		(pHeld != NULL) && (g_psprTrack[pl].pUp == pHeld->GetClass()));
}

void zx::netsnapshot::OnWeaponJump(player_t *player, int position, const PClass *weapon,
	WORD fromState, WORD toState, BYTE number)
{
	FState* const pTo = StateFromQState(weapon, toState);
	if (pTo == NULL)
		return;
	const int pl = ghost_PsprSlot(player);
	if (pl < 0)
	{
		// [Kaori-Chani] A client a weapon switch behind may still hold one that has the state too.
		const AWeapon* const pWeapon = player->ReadyWeapon;
		if ((pWeapon != NULL)
			&& (QStateForState(pWeapon->GetClass(), pTo) != SNAP_STATE_UNKNOWN))
			P_SetPsprite(player, position, pTo);
		return;
	}
	GhostPsprTrack& t = g_psprTrack[pl];
	// [Kaori-Chani] A record that includes it was settled without it, so it must not pull it back.
	if (ComputeJumpWithin(number, t.jumped))
		return;
	if (t.jumps.Size() >= GHOST_PSPR_JUMPS)
		t.jumps.Delete(0);
	FState* const pFrom = StateFromQState(weapon, fromState);
	const GhostPsprJump jump = { position, weapon, pFrom, pTo, number };
	t.jumps.Push(jump);
	t.heard = number;
}

// [Kaori-Chani] Whether a player's records are shown as they are played, not as they come: all
// where PlaysPlayers, as a server rewinds shots to what was drawn, else the watched one's.
static bool ghost_IsPlayed(int pl)
{
	return g_played.bOn && (pl >= 0) && g_played.at[pl].bHave
		&& ((pl == g_played.watched) || PlaysPlayers());
}

// [Kaori-Chani] The tic a player's weapon goes up to: the one they are shown at, never one drawn
// ahead of it, but the newest for one whose weapon a death or a time freeze stopped here at once.
static int ghost_WeaponTic(int pl)
{
	const player_t& player = players[pl];
	const bool bStopped = (player.playerstate != PST_LIVE)
		|| ((level.flags2 & LEVEL2_FROZEN) && (player.timefreezer == 0));
	return (ghost_IsPlayed(pl) && (bStopped == false)) ? g_played.at[pl].shown : NewestGameTic();
}

// [Kaori-Chani] The buttons of the last record up to that tic.
static BYTE ghost_ToldButtons(int pl)
{
	const GhostPsprTrack& t = g_psprTrack[pl];
	const int to = ghost_WeaponTic(pl);
	BYTE buttons = (t.waiting.Size() == 0) ? t.buttons : t.atButtons;
	for (unsigned int k = 0; (k < t.waiting.Size()) && (t.waiting[k].tic <= to); ++k)
		buttons = t.waiting[k].st.buttons;
	return buttons;
}

// [Kaori-Chani] Each tic, not once a record: a frozen player's think clears its command.
void zx::netsnapshot::TakeToldButtons(player_t *player)
{
	const int pl = ghost_PsprSlot(player);
	if (pl < 0)
		return;
	GhostPsprTrack& t = g_psprTrack[pl];
	ghost_PsprHold(*player, ghost_ToldButtons(pl));
	// [Kaori-Chani] A player who wasn't thinking stood still on the server too: no tic was missed.
	const int stood = ComputePsprStood(gametic, t.think);
	t.think = gametic;
	t.at += stood;
	t.due += stood;
	t.flashDue += stood;
	// [Kaori-Chani] A layer whose state runs out waits for its record, but for a loop of its own or
	// a raise before its first.
	for (int L = 0; L < 2; ++L)
	{
		const int position = (L == 0) ? ps_weapon : ps_flash;
		pspdef_t* const pPsp = player->psprites.Find(position);
		if ((pPsp != NULL) && ComputePsprWaits(ghost_PsprLoops(*player, pPsp->state, position),
			g_psprRaising[pl], t.bSettled))
		{
			pPsp->processPending = false;
		}
	}
}

void zx::netsnapshot::SettlePsprites(player_t *player)
{
	const int pl = ghost_PsprSlot(player);
	if ((pl < 0) || (player->mo == NULL))
		return;
	GhostPsprTrack& t = g_psprTrack[pl];
	const int to = ghost_WeaponTic(pl);
	while ((t.waiting.Size() > 0) && (t.waiting[0].tic <= to))
	{
		const GhostPsprRecord rec = t.waiting[0];
		// [Kaori-Chani] A record that includes a jump still on its way waits for it.
		if (t.bSettled && (ComputeJumpWithin(rec.st.jumps, t.heard) == false)
			&& (++t.late < GHOST_PSPR_PATIENCE))
			break;
		t.late = 0;
		// [Doruk-Aksoy] Off the list first, as a raise it starts drops stale records from it (NoteWeaponRaise).
		t.waiting.Delete(0);
		ghost_SettlePSprite((unsigned int)pl, rec);
	}
	if (t.bSettled && (player->ReadyWeapon != NULL)
		&& ((t.waiting.Size() == 0) || (t.waiting[0].tic > to)))
	{
		g_psprSettling = pl;
		t.upTo = t.heard;
		ghost_PsprAdvance((unsigned int)pl, to);
		g_psprSettling = -1;
	}
	ghost_PsprHold(*player, ghost_ToldButtons(pl));
}

// The state with the wire's sprite and frame, searched in the mirror's own
// sequence first, since monsters reuse frames across sequences.
static FState* ghost_FindState(const AActor* pActor, WORD wantSprite, BYTE wantFrame, int* outSteps = NULL)
{
	if (outSteps != NULL)
		*outSteps = -1;

	const PClass* pType = pActor->GetClass();
	if ((pType == NULL) || (pType->ActorInfo == NULL))
		return NULL;

	// Forward from where we are, far enough to cross any plausible animation
	// loop but bounded, since these chains are usually cyclic.
	const FState* pStart = pActor->state;
	FState* pWalk = (pStart != NULL) ? pStart->GetNextState() : NULL;
	for (int step = 0; (step < 16) && (pWalk != NULL); ++step)
	{
		if (ghost_StateMatches(pWalk, wantSprite, wantFrame))
		{
			if (outSteps != NULL)
				*outSteps = step + 1;

			return pWalk;
		}
		if (pWalk == pStart)
			break;			// closed the loop; the frame is not in this one
		pWalk = pWalk->GetNextState();
	}

	FState* pStates = pType->ActorInfo->OwnedStates;
	const int count = pType->ActorInfo->NumOwnedStates;
	if ((pStates == NULL) || (count <= 0))
		return NULL;

	for (int i = 0; i < count; ++i)
	{
		if (ghost_StateMatches(&pStates[i], wantSprite, wantFrame))
			return &pStates[i];
	}
	return NULL;
}

// Whether a state's zero-duration chain dead-ends, where SetState would destroy
// the mirror, which instead holds its sprite and frame.
// [Doruk-Aksoy] features/subtic: SetState's walk by its exact times, from the mirror's carry or, for a state a record rests in, from none.
static bool ghost_StateChainDeadEnds(AActor* pActor, FState* pState,
	zx::subtic::FrameWalk::Start start = zx::subtic::FrameWalk::FromCarry)
{
	zx::subtic::FrameWalk walk(pActor, start);
	return ComputeDeadEnds(pState, [](FState* p) { return p->GetNextState(); }, [&](FState* p)
	{
		// [Doruk-Aksoy] A random stay may still roll none.
		return walk.Passes(p) || ((p->TicFrac == 0) && (pActor->GetTics(p) == 0));
	});
}

// [Doruk-Aksoy] pState entered on server tic `tic`, defined with the advance below.
static bool ms_SpawnAt(AActor* pActor, unsigned int id, FState* pState, int tic, unsigned int owed,
	bool bAlone = false);

// [Kaori-Chani] Keeps a detour told of a mirror for the frame, as a packet is read before the
// frame's own tics, which would age what it spawns past the server's.
static void ghost_TakeDetour(unsigned int id, WORD qstate, int tic)
{
	if ((id >= SNAP_MAXID) || (MirrorForNetID(id, false) == NULL))
		return;
	if (g_detourRan == NULL)
	{
		g_detourRan = new int[SNAP_MAXID];
		memset(g_detourRan, 0, SNAP_MAXID * sizeof(int));
	}
	if (ComputeDetourApplies(tic, g_detourRan[id] != 0, g_detourRan[id] - 1) == false)
		return;
	g_detourRan[id] = tic + 1;
	const GhostDetour detour = { id, g_mirrorGen[id], tic, qstate };
	g_detours.Push(detour);
}

// [Kaori-Chani] The state a detour's SetState goes on from, defined with the jump's path below.
static FState* ms_DetourFrom(MsRing& ring, AActor* pActor, FState* pEntry, int tic,
	unsigned int owed);

// [Doruk-Aksoy] A detour its server copy took within a tic: the mirror goes through the same SetState on that tic, running only its spawners and each once, onto the state the server came back to.
static void ghost_RunDetour(const GhostDetour& detour)
{
	const unsigned int id = detour.id;
	AActor* const pActor = MirrorForNetID(id, false);
	if ((pActor == NULL) || (g_mirrorGen[id] != detour.gen))
		return;
	FState* const pEntry = ghost_StateFromIndex(pActor, detour.qstate);
	if (pEntry == NULL)
		return;
	// [MGOOOOOO] Told before the frame poses the mirror, so it takes the angle of that tic for itself.
	int toldTic = 0;
	ms_AngleAfter(id, detour.tic, pActor->angle, pActor->pitch, toldTic);
	MsRing* const pRing = ms_Ring(id, pActor);
	// [Doruk-Aksoy] Owed the tics the mirror's clock stands past it, as an advance's step entered that long ago is.
	const unsigned int owed = ms_Owed(detour.tic);
	FState* const pFrom = (pRing != NULL)
		? ms_DetourFrom(*pRing, pActor, pEntry, detour.tic, owed) : pEntry;
	if ((pFrom == NULL) || ghost_StateChainDeadEnds(pActor, pFrom))
		return;
	// [Doruk-Aksoy] features/subtic: opened past the way's own frames, which ms_RunPath notes itself.
	const zx::subtic::PassedReport passed(pActor);
	if (ms_SpawnAt(pActor, id, pFrom, detour.tic, owed) == false)
		return;
	if (pRing == NULL)
		return;
	ms_PushChain(*pRing, pFrom, pActor->state, gametic - (int)owed, detour.tic, true,
		&passed.List());
	// [Kaori-Chani] The walk goes on from the detour's tic, owing the tics since and not those the
	// mirror stood before it, or a client that froze runs what follows before the server did.
	pRing->clockTic = detour.tic;
	if (g_hot != NULL)
		g_hot[id].animTic = (WORD)(g_mirrorClock - ComputeSetOwed(ComputeWalkSince(g_mirrorClock,
			g_hot[id].animTic), g_mirrorClock, pRing->clockTic));
}

// [Kaori-Chani] The detours told since the last frame, in the order they came.
static void ghost_RunDetours()
{
	for (unsigned int k = 0; k < g_detours.Size(); ++k)
		ghost_RunDetour(g_detours[k]);
	g_detours.Clear();
}

// [Kaori-Chani] A check the ending mirror made for itself in pState, which sent it to pTo: gone
// another way than the server's, the turns left are another branch's, and it draws for itself.
static void ghost_CheckTurn(const AActor* pActor, FState* pState, FState* pTo)
{
	FState* named[SNAP_JUMP_TARGETS];
	const int n = StateJumpTargets(pState, pActor->GetClass(), named, SNAP_JUMP_TARGETS);
	g_msTurnsTold = ComputeTurnsTake(g_msTurns, (unsigned int)n)
		== ComputeTurnTo(pTo, pState->GetNextState(), named, n);
}

bool zx::netsnapshot::MirrorTakesJump(AActor* pActor, FState* pJump)
{
	const bool bMirror = (pActor != NULL) && ((pActor->NetworkFlags & NETFL_MIRROR) != 0);
	if (bMirror && (g_msWayDone == pActor))
		return false;
	if (bMirror && (g_msEnding == pActor))
	{
		FState* named[SNAP_JUMP_TARGETS];
		if (g_msTurnsTold && MirrorsOwnJump(pActor->state))
			ghost_CheckTurn(pActor, pActor->state, pJump);
		// [Kaori-Chani] One at its end leaves a jump its record told to MirrorTakesTurn.
		else if (g_msTurnsTold
			&& (StateJumpTargets(pActor->state, pActor->GetClass(), named, 1) > 0))
			return false;
		return true;
	}
	return ComputeMirrorTakesJump(bMirror, bMirror
		&& (ghost_StateChainDeadEnds(pActor, pJump) == false));
}

bool zx::netsnapshot::MirrorOutlivesEnd(const AActor* pActor)
{
	if ((g_msEnding == NULL) || (g_msEnding != pActor))
		return false;
	g_msEndOver = true;
	return true;
}

bool zx::netsnapshot::MirrorTakesTurn(AActor* pActor, FState* pState)
{
	if ((g_msEnding == NULL) || (g_msEnding != pActor))
		return false;
	if (g_msEndOver || (g_msTurnsTold == false))
		return g_msEndOver;
	if (MirrorsOwnJump(pState))
	{
		// [Kaori-Chani] Its own check, told already where it jumped (MirrorTakesJump).
		if (pActor->state == pState)
			ghost_CheckTurn(pActor, pState, pState->GetNextState());
		return false;
	}
	FState* named[SNAP_JUMP_TARGETS];
	const int n = StateJumpTargets(pState, pActor->GetClass(), named, SNAP_JUMP_TARGETS);
	const unsigned int taken = (n > 0) ? ComputeTurnsTake(g_msTurns, (unsigned int)n) : 0;
	if (taken > 0)
		pActor->SetState(named[taken - 1], true);
	return g_msEndOver;
}

// Whether a mirror rests in a final state the wire's state reaches, ahead of
// the wire rather than wrong.
static bool ghost_RestsAhead(const AActor * pActor, const FState * pWire)
{
	if ((pActor->tics >= 0) || (pWire == NULL) || (pActor->state == NULL)
		|| (pActor->sprite != pActor->state->sprite)
		|| (pActor->frame != pActor->state->GetFrame()))
		return false;
	const FState * pWalk = pWire;
	for (int step = 0; (step < 64) && (pWalk != NULL); ++step)
	{
		pWalk = pWalk->GetNextState();
		if (pWalk == pActor->state)
			return true;
	}
	return false;
}

// [Doruk-Aksoy] ghost_RestsAhead, let go once the wire went back up the chain the previous wire state was on toward the rest (ComputeTerminalHold).
static bool ghost_HoldsTerminal(const AActor * pActor, const FState * pPrevWire, const FState * pWire)
{
	return ComputeTerminalHold(ghost_RestsAhead(pActor, pWire), (const FState *)pActor->state, pPrevWire, pWire,
		[](const FState * p) { return (const FState *)p->GetNextState(); },
		[](const FState * p) { return p->Tics < 0; });
}

// [Doruk-Aksoy] Whether an event's entry is a pass after the one its mirror walked to its rest from (ComputeTerminalReentry), read from the ring, so false without one and for a capped age, whose entry isn't known.
static bool ms_ReentersRest(const MsRing* pRing, const AActor* pActor, const FState* pWire,
	int entryTic, int toldAge, BYTE stampedTics)
{
	if ((pWire == NULL) || ComputeAppearAgeHeld(toldAge, stampedTics, pWire->Tics)
		|| (pRing == NULL) || (pRing->count == 0)
		|| (ComputeMsEntryAt(*pRing, 0).state != pActor->state))
		return false;
	const int at = ComputeMsResyncAt(*pRing, pWire, -1, 0);
	const int clock = (at >= 0) ? ComputeMsEntryAt(*pRing, (unsigned int)at).clock : entryTic;
	return ComputeTerminalReentry(ComputeMsEntryAt(*pRing, 0).clock, entryTic,
		(clock < entryTic) && ms_AnotherPass(*pRing, pActor, pWire, clock, entryTic));
}

// [Kaori-Chani] A confirmed tic past every advance's, for one that holds before no action.
static const int MS_ANY_TIC = 0x7fffffff;

// Advances a mirror's animation, with a ring as the per-frame advance.
// [Kaori-Chani] Returns the tics it held back before an action whose tic no snapshot confirmed.
// [Kaori-Chani] A freezer's tics past `floorTic` move its clock and not its state.
static int ghost_AdvanceAnim(AActor * pActor, int tics, MsRing * pRing = NULL, bool bHold = false,
	int confirmed = MS_ANY_TIC, int floorTic = INT_MIN);

// Whether this line stops a body of the class defaults touching it at (sx, sy),
// by PIT_CheckLine's flags and P_TryMove's plane openings.
// [Kaori-Chani] The opening is the mirror's at height z with the server missile's MF_MISSILE and
// bounce flags, as 3D floors and an impassable 3D midtexture read them, put back after.
static bool ghost_LineBlocks(AActor * pActor, DWORD bounce, const SnapBodyFlags & body,
	bool bProjectile, const line_t * ld, fixed_t sx, fixed_t sy, fixed_t refx, fixed_t refy,
	double z)
{
	if (ld->backsector == NULL)
		return true;
	SnapLineFlags lf;
	lf.bBlockEverything = (ld->flags & ML_BLOCKEVERYTHING) != 0;
	lf.bBlockProjectile = (ld->flags & ML_BLOCKPROJECTILE) != 0;
	lf.bRailing = (ld->flags & ML_RAILING) != 0;
	lf.bBlocking = (ld->flags & ML_BLOCKING) != 0;
	lf.bBlockMonsters = (ld->flags & ML_BLOCKMONSTERS) != 0;
	lf.bBlockFloaters = (ld->flags & ML_BLOCK_FLOATERS) != 0;
	bool bRail = false;
	if (ComputeLineFlagsBlock(lf, body, bProjectile, bRail))
		return true;
	FLineOpening open;
	const fixed_t oldZ = pActor->z;
	const ActorFlags oldFlags = pActor->flags;
	const DWORD oldBounce = pActor->BounceFlags;
	pActor->z = fixed_t::FromRaw((int64_t)z);
	if (body.bMissile)
		pActor->flags |= MF_MISSILE;
	else
		pActor->flags &= ~MF_MISSILE;
	pActor->BounceFlags = bounce;
	P_LineOpening(open, pActor, ld, sx, sy, refx, refy);
	pActor->z = oldZ;
	pActor->flags = oldFlags;
	pActor->BounceFlags = oldBounce;
	double bottom = (double)open.bottom;
	if (bRail)
	{
		// 32 up, or with the hack only from the high side (its own floor).
		const sector_t * const pSec = P_PointInSector(refx, refy);
		if (((level.flags2 & LEVEL2_RAILINGHACK) == 0)
			|| ((pSec != NULL) && (open.bottom == pSec->floorplane.ZatPoint(sx, sy))))
			bottom += 32.0 * (double)FRACUNIT;	// [Kaori-Chani] double arithmetic, as before
	}
	return ComputeOpeningBlocks(body, (double)open.top, bottom, z);
}

// [Kaori-Chani] A body's player: its own, or the one the wire names a mirror's, else -1.
static int ghost_PlayerOf(const AActor * pActor)
{
	if (pActor->player != NULL)
		return (int)(pActor->player - players);
	return zx::netsnapshot::MirrorPlayerNum(pActor);
}

// [Kaori-Chani] Whether a mirror is a monster's, whose target is no shooter.
static bool ghost_IsMonster(const AActor * pActor)
{
	return (pActor != NULL)
		&& (((pActor->flags & MF_COUNTKILL) != 0) || ((pActor->flags3 & MF3_ISMONSTER) != 0));
}

// [Kaori-Chani] What a mirror's target id resolves to, its mirror first, but a monster's player
// as the pawn, which a script reads as the player.
static AActor * ghost_ResolveTarget(unsigned short tid, bool bMonster)
{
	AActor * const pReal = CLIENT_FindThingByNetID(tid);
	if (bMonster && (pReal != NULL) && (pReal->player != NULL))
		return pReal;
	AActor * const pMirror = zx::netsnapshot::MirrorForNetID(tid, false);
	return (pMirror != NULL) ? pMirror : pReal;
}

// [Kaori-Chani] A player's team, -1 for none or no player.
static int ghost_TeamOf(int player)
{
	if ((player < 0) || (player >= MAXPLAYERS) || (players[player].bOnTeam == false))
		return -1;
	return (int)players[player].Team;
}

// [Kaori-Chani] A body's designated team, -1 for none.
static int ghost_DesignatedOf(const AActor * pActor)
{
	const int team = pActor->Ext().DesignatedTeam;
	return (team == TEAM_None) ? -1 : team;
}

// [Kaori-Chani] A body's friend player, 1-based, a player being its own as P_SpawnPlayer has.
static int ghost_FriendPlayerOf(const AActor * pActor, int player)
{
	return (player >= 0) ? (player + 1) : (int)pActor->FriendPlayer;
}

// [Kaori-Chani] What shoot-through-allies reads of a projectile mirror, its shooter, which a NULL
// leaves none where known and else unknown, and an actor in its path.
static SnapAllies ghost_Allies(const AActor * pMirror, const AActor * pShooter, bool bShooterKnown,
	const AActor * th)
{
	SnapAllies a;
	memset(&a, 0, sizeof(a));
	a.bOn = (zadmflags & ZADF_SHOOT_THROUGH_ALLIES) != 0;
	a.bForced = ((pMirror->STFlags | pMirror->GetDefault()->STFlags)
		& STFL_FORCEALLYCOLLISION) != 0;
	a.bDoll = (th->player != NULL) && (th->player->mo != th);
	a.bCoop = (!deathmatch) && (!teamgame);
	a.bTeams = (GAMEMODE_GetCurrentFlags() & GMF_PLAYERSONTEAMS) != 0;
	a.shooter = (pShooter != NULL) ? ghost_PlayerOf(pShooter)
		: (bShooterKnown ? kSnapAllyNone : kSnapAllyUnknown);
	a.thing = ghost_PlayerOf(th);
	a.shooterTeam = ghost_TeamOf(a.shooter);
	a.thingTeam = ghost_TeamOf(a.thing);
	a.bShooterFriendly = (pShooter != NULL) && ((pShooter->flags & MF_FRIENDLY) != 0);
	a.bThingFriendly = (th->flags & MF_FRIENDLY) != 0;
	a.shooterDesignated = (pShooter != NULL) ? ghost_DesignatedOf(pShooter) : -1;
	a.thingDesignated = ghost_DesignatedOf(th);
	a.shooterFriendPlayer = (pShooter != NULL) ? ghost_FriendPlayerOf(pShooter, a.shooter) : 0;
	a.thingFriendPlayer = ghost_FriendPlayerOf(th, a.thing);
	a.shooterFriendTeam = ghost_TeamOf(a.shooterFriendPlayer - 1);
	a.thingFriendTeam = ghost_TeamOf(a.thingFriendPlayer - 1);
	return a;
}

// [Kaori-Chani] Whether an actor is burrowing (ComputeMayBurrow), a mirror by its id's wire bit.
static bool ghost_MayBurrow(const AActor * pActor)
{
	const unsigned int * pId = g_mirrorIdOf.CheckKey(pActor);
	const bool bWire = (pId != NULL) && (*pId < SNAP_MAXID) && (g_mirrorBurrowing != NULL)
		&& (g_mirrorBurrowing[*pId] != 0);
	return ComputeMayBurrow((pActor->flags & MF_MISSILE) != 0, pId != NULL, bWire,
		pActor->Ext().BurrowRun.plan.outcome != zx::burrow::OUT_NothingSolid);
}

// [Kaori-Chani] Whether two actors are one body (SetOneBody), none until sticky installs it.
static zx::netsnapshot::OneBodyFn g_oneBody = NULL;

void zx::netsnapshot::SetOneBody(OneBodyFn oneBody)
{
	g_oneBody = oneBody;
}

// [Kaori-Chani] Whether an actor rides a host or carries a rider, so a shooter may share its body.
static bool ghost_InChain(const AActor * pActor)
{
	return (pActor->Ext().StuckCount > 0) || ((AActor *)pActor->Ext().StickHost != NULL);
}

// [Kaori-Chani] Whether something rides the actor at a net id, by its legacy copy's stuck count or
// its mirror's at level 3, where sticky counts a host (SetRiddenLookup).
static bool ghost_Ridden(unsigned int id)
{
	const AActor* pLegacy = (id < 65536)
		? g_ActorNetIDList.findPointerByID((unsigned short)id) : NULL;
	const AActor* pActor = (pLegacy != NULL) ? pLegacy
		: zx::netsnapshot::MirrorForNetID(id, false);
	return (pActor != NULL) && (pActor->Ext().StuckCount > 0);
}

// [Kaori-Chani] Whether a class's record may be a homing missile's (SetHomingLookup), told from a
// monster's charge, which has the same bit, and from one that falls.
static bool ghost_Homing(unsigned int classId)
{
	const PClass* const pType = NETWORK_GetClassFromIdentification((WORD)classId);
	if ((pType == NULL) || (pType->ActorInfo == NULL))
		return false;
	const AActor* const pDefault = GetDefaultByType(pType);
	return (pDefault->flags & MF_MISSILE) && (pDefault->flags & MF_NOGRAVITY);
}

// [Kaori-Chani] Whether a class or an ancestor overrides SpecialMissileHit.
static bool ghost_OverridesMissileHit(const PClass * pType)
{
	for (const PClass * p = pType; (p != NULL) && (p != RUNTIME_CLASS(AActor)); p = p->ParentClass)
	{
		if (ComputeOverridesMissileHit(p->TypeName.GetChars()))
			return true;
	}
	return false;
}

// [Kaori-Chani] A mirror's flag words as its stops read them, its own where FLAGS carries a
// script's change and the server's where the module forces a bit (ComputeStopWord).
static void ghost_StopWords(const AActor * pMirror, DWORD words[SNAP_FLAGWORDS])
{
	DWORD cls[SNAP_FLAGWORDS];
	ReadFlagWords(pMirror->GetDefault(), cls);
	ReadFlagWords(pMirror, words);
	const unsigned int * const pId = g_mirrorIdOf.CheckKey(pMirror);
	const SnapFlagWords * const pWire = (pId != NULL) ? GhostFlagWords(*pId) : NULL;
	for (int k = 0; k < SNAP_FLAGWORDS; ++k)
		words[k] = ComputeStopWord(k, words[k], cls[k], (pWire != NULL) ? pWire->w[k] : 0);
}

// [Kaori-Chani] Whether a projectile mirror stops at an actor as the server's missile would: their
// flags, and itself and its shooter by pointer or by id, which a hidden legacy copy holds.
static bool ghost_ThingStops(const AActor * pMirror, unsigned int selfId, const AActor * th)
{
	DWORD w[SNAP_FLAGWORDS];
	ghost_StopWords(pMirror, w);
	// [Kaori-Chani] A TObjPtr reads only on a non-const actor, as its barrier may clear it.
	const AActor * const pShooter = const_cast<AActor *>(pMirror)->target;
	const unsigned int * const pShooterMirror =
		(pShooter != NULL) ? g_mirrorIdOf.CheckKey(pShooter) : NULL;
	const unsigned int shooterId = (pShooterMirror != NULL) ? *pShooterMirror
		: ((pShooter != NULL) ? (unsigned int)pShooter->NetID : 0);
	SnapThingHit h;
	memset(&h, 0, sizeof(h));
	h.bSolid = (th->flags & MF_SOLID) != 0;
	h.bShootable = (th->flags & MF_SHOOTABLE) != 0;
	h.bNonShootable = (th->flags2 & MF2_NONSHOOTABLE) != 0;
	h.bGhost = (th->flags3 & MF3_GHOST) != 0;
	h.bSpectral = (th->flags4 & MF4_SPECTRAL) != 0;
	h.bReflective = (th->flags2 & MF2_REFLECTIVE) != 0;
	h.bSelf = (th == pMirror) || ((selfId != 0) && (th->NetID == selfId));
	h.bShooter = (th == pShooter) || ((shooterId != 0) && (th->NetID == shooterId));
	h.bThruActors = ((th->flags2 | w[SNAPFW_FLAGS2]) & MF2_THRUACTORS) != 0;
	// [Kaori-Chani] The mirror's own ThruBits, which ACS changes through SetThingProperty.
	h.bMayPass = (pMirror->ThruBits != 0) && zx::thrubits::ComputeThruBitsPass(pMirror->ThruBits,
		pMirror->flags8.GetValue(), th->ThruBits, th->flags8.GetValue());
	h.bBurrows = ghost_MayBurrow(pMirror);
	h.bThingBurrows = ghost_MayBurrow(th);
	// [Kaori-Chani] Known once resolved, or where the enter named none, as each missile's names it.
	h.bShooterKnown = (pShooter != NULL) || (GhostShooterSent(selfId) == 0);
	// [Kaori-Chani] GetSpecies caches the class's species, so it reads only on a non-const actor.
	const FName thingSpecies = const_cast<AActor *>(th)->GetSpecies();
	h.bThruSpecies = (w[SNAPFW_FLAGS6] & MF6_THRUSPECIES) != 0;
	h.bSameSpecies = (const_cast<AActor *>(pMirror)->GetSpecies() == thingSpecies);
	h.bMThruSpecies = (w[SNAPFW_FLAGS6] & MF6_MTHRUSPECIES) != 0;
	h.bShooterSpecies = (pShooter != NULL)
		&& (const_cast<AActor *>(pShooter)->GetSpecies() == thingSpecies);
	// [Kaori-Chani] One body by sticky's chains, which a client without sticky has none of.
	if (g_oneBody != NULL)
	{
		h.bOneBody = g_oneBody(pMirror, th);
		h.bShooterBody = h.bShooterKnown && g_oneBody(th, pShooter);
		h.bInChain = ghost_InChain(th);
	}
	h.bSpecialHit = ghost_OverridesMissileHit(pMirror->GetClass());
	h.bAllies = ComputeAlliesPass(ghost_Allies(pMirror, pShooter, h.bShooterKnown, th));
	h.bThruGhost = (w[SNAPFW_FLAGS2] & MF2_THRUGHOST) != 0;
	h.bRipper = (w[SNAPFW_FLAGS2] & MF2_RIP) != 0;
	h.bBounceActors = (w[SNAPFW_BOUNCEFLAGS] & BOUNCE_Actors) != 0;
	h.bSpectralMissile = (w[SNAPFW_FLAGS4] & MF4_SPECTRAL) != 0;
	h.bHitOwner = (w[SNAPFW_FLAGS8] & MF8_HITOWNER) != 0;
	return ComputeThingStops(h);
}

// [Kaori-Chani] A projectile mirror's walk over the actors in its way: its path and the tic it is
// counted from, the steps it looks at, and the nearest stop, its step 0 for none.
struct GhostThingWalk
{
	// [Kaori-Chani] The path, or the leg of a turning one it is on, begun as far back as the whole.
	SnapWallPath	path;
	SnapWallPath	whole;
	double			turn;
	unsigned int	selfId;
	int				baseTic;
	int				first, last;
	// [Kaori-Chani] The first step whose tic wasn't heard whole, which alone can hold a hit.
	int				open;
	double			best;
	int				hitStep;
	unsigned int	hitId;
};

// [Kaori-Chani] How far from where it is drawn an actor's place on a tic of the walk may be, in
// units, past which only this client's own player is, who is predicted ahead.
#define GHOST_THING_DRIFT	64.0

// [Kaori-Chani] The ghost an actor's place on a tic is read from: its mirror's, a player's, or its
// NetID's, none of them present for one the records never told of.
static unsigned int ghost_ThingGhost(const AActor * th)
{
	const unsigned int * const pId = g_mirrorIdOf.CheckKey(th);
	if (pId != NULL)
		return *pId;
	if ((th->player != NULL) && (th->player->mo == th))
		return (unsigned int)(th->player - players) + 1;
	return (unsigned int)th->NetID;
}

// [Kaori-Chani] The height a server's missile clips an actor to, the lower of compat_missileclip's
// two, unsure being no stop, and the z it is counted from.
static void ghost_ThingClip(const AActor * th, fixed_t & clip, fixed_t & clipZ)
{
	const long long pass = th->projectilepassheight.Raw();
	const long long attack = (pass > 0) ? th->GetAttackHeight().Raw() : 0;
	const long long clipOn = zx::testmobjz::ComputeProjectileClipHeight(pass, attack,
		th->height.Raw(), true);
	const long long clipOff = zx::testmobjz::ComputeProjectileClipHeight(pass, attack,
		th->height.Raw(), false);
	clip = fixed_t::FromRaw((clipOn < clipOff) ? clipOn : clipOff);
	// [MGOOOOOO] features/reverse-gravity: counted from its feet, a reversed player's top.
	clipZ = zx::reversegravity::HitZ(th, clip);
}

// [Kaori-Chani] A walk against one actor, each tic's stretch of the path against its place then:
// `best` moves to where it enters one the server's missile would stop at; true where it meets it.
static bool ghost_ThingStop(GhostThingWalk & walk, const AActor * pMirror, const AActor * th,
	const SnapGhostPose & pose, bool bAnywhere)
{
	if (th == NULL)
		return false;
	const double F = 65536.0;
	const double speed = walk.path.speed;
	// [Kaori-Chani] A widened attack box needs a sight check the client can't make, so the body's.
	const fixed_t hitRadius = th->AttackHitboxEnlarged() ? th->radius : th->GetAttackRadius();
	if ((bAnywhere == false) && (ComputeThingNear(walk.path, (double)th->x / F, (double)th->y / F,
		(double)hitRadius / F, speed * (walk.first - 1), speed * walk.last, GHOST_THING_DRIFT)
		== false))
		return false;
	// [Kaori-Chani] Its heights, read once it is met across the map (ghost_ThingClip).
	bool bClip = false;
	fixed_t clip = 0, clipZ = 0;
	const unsigned int ghostId = ghost_ThingGhost(th);
	for (int k = walk.open; k <= walk.last; ++k)
	{
		// [Kaori-Chani] A hit comes in its own tic's frame, so one here whole told of a miss.
		if ((walk.baseTic + k <= NewestGameTic()) && HeardGameTic(walk.baseTic + k))
			continue;
		fixed_t at[3] = { th->x, th->y, th->z };
		// [Kaori-Chani] One no record tells of stands where it is, so its whole way is one stretch.
		const bool bTold = GhostPathAt(ghostId, walk.baseTic + k, at[0], at[1], at[2]);
		const double from = speed * (k - 1), to = speed * (bTold ? k : walk.last);
		if (ComputeThingNear(walk.path, (double)at[0] / F, (double)at[1] / F,
			(double)hitRadius / F, from, to, 0.0) == false)
		{
			if (bTold == false)
				break;
			continue;
		}
		if (bClip == false)
		{
			ghost_ThingClip(th, clip, clipZ);
			bClip = true;
		}
		const double z = (double)clipZ + ((double)at[2] - (double)th->z);
		// [Kaori-Chani] One a turning path starts inside is passed on every leg, as the contact
		// passes a straight one's.
		if ((walk.turn != 0.0) && ComputeStartsInside(walk.whole, (double)at[0] / F,
			(double)at[1] / F, (double)hitRadius / F))
			continue;
		SnapWallContact c;
		// [Kaori-Chani] The shape before the flags, which cost far more and pass or fail it alike.
		if (ComputeThingContact(walk.path, (double)at[0] / F, (double)at[1] / F,
			(double)hitRadius / F, th->GetAttackSides(), z - (double)pMirror->height,
			z + (double)clip, walk.best, (double)pose.oz, (double)pose.vz, pose.exAccelZ, c, from,
			to))
		{
			if (ghost_ThingStops(pMirror, walk.selfId, th))
			{
				walk.best = c.s;
				walk.hitStep = bTold ? k : ComputeStepOf(c.s, speed);
				walk.hitId = ghostId;
			}
			return true;
		}
		if (bTold == false)
			break;
	}
	return false;
}

// [Kaori-Chani] What the walks below share: the mirror's path, its body, and whether it is a
// projectile, which stops at actors, and meets lines; false where neither walk runs.
static bool ghost_TracePath(const AActor * pActor, const SnapGhostPose & pose, SnapWallPath & path,
	SnapBodyFlags & body, bool & bProjectile, bool & bLines, bool bStopsAhead = false)
{
	// [Kaori-Chani] The mirror's own size, which SIZE and a crouch set, not the class's.
	if (ComputeWallPath(pose.vx, pose.vy, pose.exCapMS, pActor->radius, pose.ox, pose.oy, path)
		== false)
		return false;
	DWORD w[SNAP_FLAGWORDS];
	ghost_StopWords(pActor, w);
	if ((w[SNAPFW_FLAGS] & MF_NOCLIP) || (w[SNAPFW_FLAGS5] & MF5_NOINTERACTION))
		return false;
	// A projectile by its flags or by the wire's bits, except a monster.
	bProjectile = ComputeWallProjectile((w[SNAPFW_FLAGS] & MF_MISSILE) != 0,
		(w[SNAPFW_BOUNCEFLAGS] & BOUNCE_MBF) != 0, (w[SNAPFW_FLAGS3] & MF3_ISMONSTER) != 0,
		pose.misc);
	// [Kaori-Chani] A class that burrows walls goes through one, as the server's missile does, but
	// still stops at an actor.
	// [MGOOOOOO] Unless the server's stops at a face ahead (refused, too thick, its burrows spent).
	bLines = !ComputeMirrorBurrows((w[SNAPFW_FUAFLAGS] & FUAF_CANBURROWWALLS) != 0, bStopsAhead);
	body.bNoBlockMonst = (w[SNAPFW_FLAGS3] & MF3_NOBLOCKMONST) != 0;
	body.bFloat = (w[SNAPFW_FLAGS] & MF_FLOAT) != 0;
	body.bCeilingHugger = (w[SNAPFW_FLAGS3] & MF3_CEILINGHUGGER) != 0;
	body.bFloorHugger = (w[SNAPFW_FLAGS3] & MF3_FLOORHUGGER) != 0;
	body.bMissile = (w[SNAPFW_FLAGS] & MF_MISSILE) != 0;
	body.bStepMissile = (w[SNAPFW_FLAGS6] & MF6_STEPMISSILE) != 0;
	body.height = (double)pActor->height;
	body.maxStep = (double)pActor->GetDefault()->MaxStepHeight;
	return bLines || bProjectile;
}

// [Kaori-Chani] The blockmap box a path's own box sweeps over a block's length from `from`, which
// the server's missile finds its lines and actors by, rather than its centre's line.
static FBoundingBox ghost_SweptBox(const SnapWallPath & path, double from,
	double most = (double)MAPBLOCKUNITS)
{
	const double F = 65536.0;
	double left = 0.0, bottom = 0.0, right = 0.0, top = 0.0;
	ComputeSweptBox(path, from, from + most, left, bottom, right, top);
	return FBoundingBox((fixed_t)(left * F), (fixed_t)(bottom * F), (fixed_t)(right * F),
		(fixed_t)(top * F));
}

// How far an extrapolated ghost goes before its box touches a wall, negative
// if nothing blocks within its cap (ghostactor.md).
// [Kaori-Chani] The lines come from its swept box, so one the box clips beside its centre counts.
// [Kaori-Chani] With widen above 0, bClean says whether the path widened by it touched no line but
// the solid one it stops at (ComputeCorridorClean), so its stops may be reused.
// [Kaori-Chani] It looks from `start` along the path on, an earlier sweep having met none before.
static float ghost_WallStop(AActor * pActor, const SnapGhostPose & pose, bool bStopsAhead,
	double widen, double start, bool & bClean)
{
	const double F = 65536.0;
	bClean = false;
	SnapWallPath whole;
	SnapBodyFlags body;
	bool bProjectile = false, bLines = false;
	if ((ghost_TracePath(pActor, pose, whole, body, bProjectile, bLines, bStopsAhead) == false)
		|| (bLines == false))
		return -1.0f;
	++g_wallTraces;
	DWORD w[SNAP_FLAGWORDS];
	ghost_StopWords(pActor, w);
	double best = -1.0;
	const line_t * pStop = NULL;
	const line_t * pFirst = NULL;
	bool bOther = false;
	// [Kaori-Chani] A turning path leg by leg, up to the first a line stops it on; the next record
	// turns it again, so its stops are never reused.
	if (pose.exTurn != 0.0)
		widen = 0.0;
	SnapLegWalk legs = ComputeLegsOf(whole, pose.exTurn);
	SnapPathLeg leg;
	while ((best < 0.0) && ComputeNextLeg(legs, leg))
	{
		const SnapWallPath & path = leg.path;
		SnapWallPath wide = path;
		wide.r += widen;
		wide.traceLen = wide.reach + wide.r * 1.41421356;
		const SnapWallPath & walked = (widen > 0.0) ? wide : path;
		const double legStart = MAX(start - leg.from, 0.0);
		const double legZ = (double)pose.oz + (double)pose.vz * (double)leg.fromTic;
		// [Kaori-Chani] A block's length at a time, so a slanting path walks the cells along it,
		// not its whole bounding square; a line met twice only repeats its test.
		// [Kaori-Chani] And no further than the nearest that blocks, or, where the stops may be
		// reused, than the box is on that one.
		double until = walked.traceLen;
		for (double from = legStart; from < until; from += (double)MAPBLOCKUNITS)
		{
			FBlockLinesIterator it(ghost_SweptBox(walked, from));
			line_t * ld;
			while ((ld = it.Next()) != NULL)
			{
				if ((widen > 0.0) && ComputeCorridorTouches(wide, (double)ld->v1->x / F,
					(double)ld->v1->y / F, (double)(ld->v1->x + ld->dx) / F,
					(double)(ld->v1->y + ld->dy) / F))
				{
					if (pFirst == NULL)
						pFirst = ld;
					else if (ld != pFirst)
						bOther = true;
				}
				SnapWallContact c;
				if ((ComputeWallContact(path, (double)ld->v1->x / F, (double)ld->v1->y / F,
					(double)ld->dx / F, (double)ld->dy / F, best, legZ, (double)pose.vz,
					pose.exAccelZ, c) == false) || (c.s < legStart))
					continue;
				if (ghost_LineBlocks(pActor, w[SNAPFW_BOUNCEFLAGS], body, bProjectile, ld,
					(fixed_t)(c.px * F), (fixed_t)(c.py * F), (fixed_t)(c.cx * F),
					(fixed_t)(c.cy * F), c.z))
				{
					best = c.s;
					pStop = ld;
					until = (widen > 0.0) ? ComputeStopSearched(wide, best, (double)ld->v1->x / F,
						(double)ld->v1->y / F, (double)(ld->v1->x + ld->dx) / F,
						(double)(ld->v1->y + ld->dy) / F) : best;
				}
			}
		}
	}
	bClean = (widen > 0.0) && ComputeCorridorClean((pFirst == NULL) ? 0 : (bOther ? 2 : 1),
		pFirst == pStop, (pStop != NULL) && (pStop->backsector == NULL));
	return (best < 0.0) ? -1.0f : (float)(leg.from + best);
}

// [Kaori-Chani] How far a projectile mirror goes before its box touches the floor or ceiling it
// finds at a tic's end, where #628 ends the server's flight, negative for none.
// [Kaori-Chani] Each step's box planes up to there, or to a line's stop at `lineStop`, go into
// `planes`, `steps` of them, on a path of `speed` a tic, which the plane clamps read.
// [Kaori-Chani] The first `steps` it is called with are kept, an earlier sweep's that met none.
static float ghost_PlaneStop(AActor * pActor, const SnapGhostPose & pose, bool bStopsAhead,
	float lineStop, TArray<SnapStepPlanes> & planes, unsigned int & steps, double & speed)
{
	const unsigned int kept = steps;
	steps = 0;
	SnapWallPath path;
	SnapBodyFlags body;
	bool bProjectile = false, bLines = false;
	if ((ghost_TracePath(pActor, pose, path, body, bProjectile, bLines) == false)
		|| (bProjectile == false))
		return -1.0f;
	speed = path.speed;
	steps = kept;
	if ((kept > 0) && ComputeLineStopsStep((double)lineStop, path.speed, kept))
		return -1.0f;
	using zx::planeimpact::ComputeEndsOnPlane;
	using zx::planeimpact::ComputePlaneGap;
	DWORD w[SNAP_FLAGWORDS];
	ghost_StopWords(pActor, w);
	// [Kaori-Chani] Only a plane the server's flight ends on, and not one the mirror burrows.
	const bool bFloor = ComputeEndsOnPlane((w[SNAPFW_BOUNCEFLAGS] & BOUNCE_Floors) != 0,
		(w[SNAPFW_FLAGS3] & MF3_FLOORHUGGER) != 0, (w[SNAPFW_FLAGS3] & MF3_NOEXPLODEFLOOR) != 0)
		&& !ComputeMirrorBurrows((w[SNAPFW_FUAFLAGS] & FUAF_CANBURROWFLOORS) != 0, bStopsAhead);
	const bool bCeiling = ComputeEndsOnPlane((w[SNAPFW_BOUNCEFLAGS] & BOUNCE_Ceilings) != 0,
		(w[SNAPFW_FLAGS3] & MF3_CEILINGHUGGER) != 0, false)
		&& !ComputeMirrorBurrows((w[SNAPFW_FUAFLAGS] & FUAF_CANBURROWCEILINGS) != 0, bStopsAhead);
	const int64_t height = pActor->height.Raw();
	const double ox = (double)pose.ox, oy = (double)pose.oy, oz = (double)pose.oz;
	const double vx = (double)pose.vx, vy = (double)pose.vy, vz = (double)pose.vz;
	const double a = pose.exAccelZ;
	const unsigned int count = ComputePlaneSteps(path.speed, path.reach);
	if (planes.Size() < count)
		planes.Resize(count);
	for (unsigned int k = kept + 1; k <= count; ++k)
	{
		// [Kaori-Chani] The step's ends on the arc the wall clamp draws, in raw fixed units.
		const double t0 = (double)(k - 1), t1 = (double)k;
		double ax = 0.0, ay = 0.0, bx = 0.0, by = 0.0;
		ComputeTurnedBy(vx, vy, pose.exTurn, t0, ax, ay);
		ComputeTurnedBy(vx, vy, pose.exTurn, t1, bx, by);
		const fixed_t x0 = fixed_t::FromRaw((int64_t)(ox + ax));
		const fixed_t y0 = fixed_t::FromRaw((int64_t)(oy + ay));
		const fixed_t x1 = fixed_t::FromRaw((int64_t)(ox + bx));
		const fixed_t y1 = fixed_t::FromRaw((int64_t)(oy + by));
		const int64_t z0 = (int64_t)(oz + vz * t0 + 0.5 * a * t0 * t0);
		const int64_t z1 = (int64_t)(oz + vz * t1 + 0.5 * a * t1 * t1);
		// [Kaori-Chani] The box's planes at the step's end, its bottom where the step began, as the
		// server's move finds them before its z moves; a slope's struck plane is read at both ends.
		int64_t floorZ = 0, ceilZ = 0;
		const secplane_t * pFloor = NULL;
		const secplane_t * pCeil = NULL;
		// [Kaori-Chani] In a step a line stops it in, at the start, as the server's explodes before
		// its z moves over what lies past the line, and a unit in, as whole units may overlap it.
		const bool bLineStops = ComputeLineStopsStep((double)lineStop, path.speed, k);
		++g_planeReads.now;
		FindBoxPlanes(pActor, bLineStops ? x0 : x1, bLineStops ? y0 : y1, fixed_t::FromRaw(z0),
			bLineStops ? (fixed_t)FRACUNIT : (fixed_t)0, floorZ, ceilZ, pFloor, pCeil);
		SnapStepPlanes & st = planes[k - 1];
		st.floorTo = (pFloor != NULL) ? pFloor->ZatPoint(x1, y1).Raw() : floorZ;
		st.ceilTo = (pCeil != NULL) ? pCeil->ZatPoint(x1, y1).Raw() : ceilZ;
		st.floorFrom = (pFloor != NULL) ? pFloor->ZatPoint(x0, y0).Raw() : floorZ;
		st.ceilFrom = (pCeil != NULL) ? pCeil->ZatPoint(x0, y0).Raw() : ceilZ;
		steps = k;
		double s = -1.0;
		if (bFloor)
			s = ComputePlaneStop(path, k, ComputePlaneGap(false, z0, height, st.floorFrom),
				ComputePlaneGap(false, z1, height, st.floorTo));
		if ((s < 0.0) && bCeiling)
			s = ComputePlaneStop(path, k, ComputePlaneGap(true, z0, height, st.ceilFrom),
				ComputePlaneGap(true, z1, height, st.ceilTo));
		if ((s >= 0.0) || bLineStops)
			return (float)s;
	}
	return -1.0f;
}

// [Kaori-Chani] A sector's xy box, raw, from its lines' boxes, empty for one with none.
static void ghost_SectorBox(const sector_t * pSec, int64_t box[4])
{
	box[0] = box[1] = INT64_MAX;
	box[2] = box[3] = INT64_MIN;
	for (int i = 0; i < pSec->linecount; ++i)
	{
		const fixed_t * const bb = pSec->lines[i]->bbox;
		box[0] = (bb[BOXLEFT].Raw() < box[0]) ? bb[BOXLEFT].Raw() : box[0];
		box[1] = (bb[BOXBOTTOM].Raw() < box[1]) ? bb[BOXBOTTOM].Raw() : box[1];
		box[2] = (bb[BOXRIGHT].Raw() > box[2]) ? bb[BOXRIGHT].Raw() : box[2];
		box[3] = (bb[BOXTOP].Raw() > box[3]) ? bb[BOXTOP].Raw() : box[3];
	}
}

// [Kaori-Chani] Notes a moved sector's box, and those of the sectors its planes also stand in: its
// 3D floors' targets, its 3D midtextures' sides and the sectors taking its heights.
static void ghost_NoteMovedSector(SnapMovedBoxes & moved, const sector_t * pSec)
{
	if (moved.bWhole)
		return;
	int64_t box[4];
	ghost_SectorBox(pSec, box);
	ComputeMovedBoxAdd(moved, box);
	if (pSec->e == NULL)
		return;
	const TArray<sector_t *> * const reached[4] = { &pSec->e->XFloor.attached,
		&pSec->e->Midtex.Floor.AttachedSectors, &pSec->e->Midtex.Ceiling.AttachedSectors,
		&pSec->e->FakeFloor.Sectors };
	for (unsigned int j = 0; j < 4; ++j)
	{
		for (unsigned int k = 0; k < reached[j]->Size(); ++k)
		{
			ghost_SectorBox((*reached[j])[k], box);
			ComputeMovedBoxAdd(moved, box);
		}
	}
}

// [Kaori-Chani] Whether any sector's floor or ceiling, or a polyobject, moved since the last call,
// the moved sectors' boxes going into `moved`, the whole map for a polyobject or a new count.
static bool ghost_PlanesMoved(SnapMovedBoxes & moved)
{
	ZX_ZONE("ghost/planes");
	const unsigned int count = (unsigned int)numsectors * 2 + (unsigned int)po_NumPolyobjs * 3;
	bool bMoved = false;
	if (g_planeKept.Size() != count)
	{
		g_planeKept.Resize(count);
		bMoved = true;
		moved.bWhole = true;
	}
	unsigned int k = 0;
	for (int i = 0; i < numsectors; ++i)
	{
		const bool bFloor = ComputeKeptMoved(g_planeKept[k++], sectors[i].floorplane.d.Raw());
		const bool bCeiling = ComputeKeptMoved(g_planeKept[k++], sectors[i].ceilingplane.d.Raw());
		if (bFloor || bCeiling)
		{
			bMoved = true;
			ghost_NoteMovedSector(moved, &sectors[i]);
		}
	}
	for (int i = 0; i < po_NumPolyobjs; ++i)
	{
		bool bPoly = ComputeKeptMoved(g_planeKept[k++], polyobjs[i].CenterSpot.x.Raw());
		bPoly |= ComputeKeptMoved(g_planeKept[k++], polyobjs[i].CenterSpot.y.Raw());
		bPoly |= ComputeKeptMoved(g_planeKept[k++], (int64_t)polyobjs[i].angle);
		if (bPoly)
		{
			bMoved = true;
			moved.bWhole = true;
		}
	}
	return bMoved;
}

// [Kaori-Chani] The xy box, raw, a sweep along `swept` read planes in (ComputeTraceBox), the whole
// map for a class that burrows, whose stops the hook finds, and empty for a path that stands.
static void ghost_TraceBox(const AActor * pActor, const SnapGhostPose & swept, double widen,
	bool bBurrows, int64_t box[4])
{
	SnapWallPath path;
	box[0] = box[1] = bBurrows ? INT64_MIN : INT64_MAX;
	box[2] = box[3] = bBurrows ? INT64_MAX : INT64_MIN;
	if (bBurrows || (ComputeWallPath(swept.vx, swept.vy, swept.exCapMS, pActor->radius, swept.ox,
		swept.oy, path) == false))
		return;
	SnapLegWalk legs = ComputeLegsOf(path, swept.exTurn);
	SnapPathLeg leg;
	while (ComputeNextLeg(legs, leg))
	{
		int64_t one[4];
		ComputeTraceBox(leg.path, widen, one);
		for (int k = 0; k < 4; ++k)
			box[k] = ((k < 2) == (one[k] < box[k])) ? one[k] : box[k];
	}
}

// [Kaori-Chani] Whether its class burrows, whose stops the hook finds anywhere on the map.
static bool ghost_Burrows(const AActor * pActor)
{
	return (ComputeStopWord(SNAPFW_FUAFLAGS, pActor->fua_flags,
		pActor->GetDefault()->fua_flags, 0) & FUAF_CANBURROW) != 0;
}

// [Kaori-Chani] Sweeps the rest of a mirror's path, past what its record's first sweep looked to,
// for one no newer record reached in time; its stops are then not reused.
static void ghost_SweepRest(AActor * pActor, unsigned int id, const SnapGhostPose & pose,
	double speed, GhostWallTrace & wt)
{
	bool bClean = false;
	if (wt.lineStop < 0.0f)
		wt.lineStop = ghost_WallStop(pActor, pose, wt.stopsAhead, 0.0,
			speed * (double)wt.sweptMS * (double)TICRATE / 1000.0, bClean);
	if (wt.planeStop < 0.0f)
		wt.planeStop = ghost_PlaneStop(pActor, pose, wt.stopsAhead, wt.lineStop, g_stepPlanes[id],
			wt.planeSteps, wt.planeSpeed);
	wt.sweptMS = (WORD)pose.exCapMS;
	wt.aheadLeft = 0;
	ghost_TraceBox(pActor, pose, 0.0, ghost_Burrows(pActor), wt.box);
}

// [Kaori-Chani] The floor (ceiling true: ceiling) a plane clamp holds a pose to: the centre's, and
// for a projectile this frame traced, its box's at its step along the path (ComputeClampPlane).
static fixed_t ghost_ClampPlane(const sector_t * pSec, const GhostWallTrace * pTraced,
	unsigned int id, const SnapGhostPose & pose, bool ceiling)
{
	const fixed_t centre = ceiling ? pSec->ceilingplane.ZatPoint(pose.x, pose.y)
		: pSec->floorplane.ZatPoint(pose.x, pose.y);
	if ((pTraced == NULL) || (pTraced->planeSteps == 0))
		return centre;
	const double ex = ((double)pose.x - (double)pTraced->ox) / 65536.0;
	const double ey = ((double)pose.y - (double)pTraced->oy) / 65536.0;
	double along = sqrt(ex * ex + ey * ey);
	SnapWallPath path;
	if ((pTraced->turn != 0.0) && ComputeWallPath(pTraced->vx, pTraced->vy, pTraced->sweptMS,
		pTraced->radius, pTraced->ox, pTraced->oy, path))
		along = ComputeTurnedAlong(path, pTraced->turn, (double)pose.x / 65536.0,
			(double)pose.y / 65536.0);
	return fixed_t::FromRaw(ComputeClampPlane(&g_stepPlanes[id][0], pTraced->planeSteps,
		pTraced->planeSpeed, along, ceiling, centre.Raw()));
}

// [Kaori-Chani] The same plane where a frame draws a pose whose tic's end was held to its own.
static fixed_t ghost_PlaneAt(const GhostWallTrace * pTraced, unsigned int id, const fixed_t at[3],
	bool ceiling)
{
	SnapGhostPose here;
	here.x = at[0];
	here.y = at[1];
	here.z = at[2];
	return ghost_ClampPlane(P_PointInSector(at[0], at[1]), pTraced, id, here, ceiling);
}

// [Kaori-Chani] ComputeThingHold at this client's ping, as the server tells it.
static int ghost_ThingHold()
{
	return ComputeThingHold((unsigned int)players[consoleplayer].ulPing);
}

// [Kaori-Chani] Where this client's own player's records have it on a tic, read once a run.
struct GhostOwnPlace
{
	unsigned int	run;
	int				tic;
	double			x, y;
};
static GhostOwnPlace g_ownPlaces[64];

// [Kaori-Chani] Whether a walk may meet this client's own player, by the box around its places on
// the walk's tics (ComputeBoxNear).
static bool ghost_OwnNear(const GhostThingWalk & walk, const AActor * pOwn)
{
	double left = 1e30, bottom = 1e30, right = -1e30, top = -1e30;
	for (int k = walk.open; k <= walk.last; ++k)
	{
		const int tic = walk.baseTic + k;
		GhostOwnPlace & p = g_ownPlaces[(unsigned int)tic % countof(g_ownPlaces)];
		if ((p.run != g_ghostFrames) || (p.tic != tic))
		{
			fixed_t at[3] = { pOwn->x, pOwn->y, pOwn->z };
			GhostPathAt(ghost_ThingGhost(pOwn), tic, at[0], at[1], at[2]);
			p.run = g_ghostFrames;
			p.tic = tic;
			p.x = (double)at[0] / 65536.0;
			p.y = (double)at[1] / 65536.0;
		}
		left = MIN(left, p.x);
		bottom = MIN(bottom, p.y);
		right = MAX(right, p.x);
		top = MAX(top, p.y);
	}
	const fixed_t radius = MAX<fixed_t>(pOwn->radius, pOwn->GetAttackRadius());
	return ComputeBoxNear(walk.path, left, bottom, right, top, (double)radius / 65536.0,
		walk.path.speed * (walk.open - 1), walk.path.speed * walk.last);
}

// [Kaori-Chani] What a walk's steps have looked at, the last one's blocks and the first actors met
// that stand in several, so none is looked at again.
struct GhostBlocksSeen
{
	int				minx, miny, maxx, maxy;
	unsigned int	count;
	const void *	multi[16];
};

// [Kaori-Chani] Whether an actor in several blocks was looked at before, noting it while there is
// room; one past that is looked at again, which changes nothing.
static bool ghost_SeenBefore(GhostBlocksSeen & seen, const void * th)
{
	for (unsigned int k = 0; k < seen.count; ++k)
	{
		if (seen.multi[k] == th)
			return true;
	}
	if (seen.count < countof(seen.multi))
		seen.multi[seen.count++] = th;
	return false;
}

// [Kaori-Chani] A walk against the actors linked in a box's blocks, in FBlockThingsIterator's
// order, those far off passed by the places the blocks keep (features/blockmap-filter).
static void ghost_ThingBlocks(GhostThingWalk & walk, const AActor * pActor,
	const SnapGhostPose & pose, const FBoundingBox & box, const AActor * pOwn,
	const AActor * pMet, GhostBlocksSeen & seen)
{
	const double F = 65536.0;
	const double from = walk.path.speed * (walk.first - 1), to = walk.path.speed * walk.last;
	const int minx = MAX(GetSafeBlockX(box.Left() - bmaporgx), 0);
	const int maxx = MIN(GetSafeBlockX(box.Right() - bmaporgx), bmapwidth - 1);
	const int miny = MAX(GetSafeBlockY(box.Bottom() - bmaporgy), 0);
	const int maxy = MIN(GetSafeBlockY(box.Top() - bmaporgy), bmapheight - 1);
	for (int y = miny; y <= maxy; ++y)
	{
		for (int x = minx; x <= maxx; ++x)
		{
			if ((x >= seen.minx) && (x <= seen.maxx) && (y >= seen.miny) && (y <= seen.maxy))
				continue;
			const std::vector<zx::cells::ThingEntry> & cell = zx::cells::Things(y * bmapwidth + x);
			g_thingsSeen += (unsigned int)cell.size();
			for (size_t n = cell.size(); n-- > 0; )
			{
				const zx::cells::ThingEntry & e = cell[n];
				const double radius = (double)MAX(e.radius, e.attackRadius) / F;
				if (ComputeThingNear(walk.path, (double)e.x / F, (double)e.y / F, radius, from, to,
					GHOST_THING_DRIFT) == false)
					continue;
				if (e.multi && ghost_SeenBefore(seen, e.actor))
					continue;
				const AActor * const th = static_cast<const AActor *>(e.actor);
				if ((th != pOwn) && (th != pMet) && ghost_ThingStop(walk, pActor, th, pose, false))
					++g_thingsMet;
			}
		}
	}
	seen.minx = minx;
	seen.miny = miny;
	seen.maxx = maxx;
	seen.maxy = maxy;
}

// [Kaori-Chani] How far a projectile mirror goes before it stops at an actor, over the steps its
// walks haven't settled, `along` of its path drawn at the tic's end; negative for none.
static float ghost_ThingScan(const AActor * pActor, const SnapGhostPose & pose, double along,
	SnapThingWalk & things)
{
	GhostThingWalk walk;
	SnapBodyFlags body;
	bool bProjectile = false, bLines = false;
	const unsigned int * const pSelfId = g_mirrorIdOf.CheckKey(pActor);
	walk.selfId = (pSelfId != NULL) ? *pSelfId : 0;
	if ((ghost_TracePath(pActor, pose, walk.whole, body, bProjectile, bLines) == false)
		|| (bProjectile == false) || (GhostPathTic(walk.selfId, walk.baseTic) == false))
		return -1.0f;
	const int newest = NewestGameTic();
	const double speed = walk.whole.speed;
	walk.turn = pose.exTurn;
	walk.best = -1.0;
	walk.hitStep = 0;
	walk.hitId = 0;
	int first = 0;
	const int last = ComputeThingSteps(things, walk.baseTic, SettledGameTic(ghost_ThingHold()),
		along, speed, first);
	++g_wallTraces;
	// [Kaori-Chani] This client's own player is drawn ahead of the server, so is met by the records
	// alone, wherever drawn.
	const AActor * const pOwn = players[consoleplayer].mo;
	// [Kaori-Chani] So is the one it stopped at, which may be drawn past there by now.
	const AActor * const pMet = things.bHit ? MirrorForNetID(things.hitId, false) : NULL;
	// [Kaori-Chani] A turning path leg by leg, up to the first an actor stops it on.
	SnapLegWalk legs = ComputeLegsOf(walk.whole, walk.turn);
	SnapPathLeg leg;
	while ((walk.best < 0.0) && ComputeNextLeg(legs, leg))
	{
		walk.path = ComputeLegBack(leg);
		walk.first = MAX(first, leg.fromTic + 1);
		walk.last = MIN(last, leg.toTic);
		walk.open = walk.first;
		while ((walk.open <= walk.last) && (walk.baseTic + walk.open <= newest)
			&& HeardGameTic(walk.baseTic + walk.open))
			++walk.open;
		if (walk.open > walk.last)
			continue;
		if ((pOwn != NULL) && ghost_OwnNear(walk, pOwn))
			g_thingsMet += ghost_ThingStop(walk, pActor, pOwn, pose, true) ? 1u : 0u;
		if ((pMet != NULL) && (pMet != pOwn))
			g_thingsMet += ghost_ThingStop(walk, pActor, pMet, pose, true) ? 1u : 0u;
		// [Kaori-Chani] A block's length at a time, as the lines are walked, an actor's drift
		// wider.
		SnapWallPath wide = walk.path;
		wide.r += GHOST_THING_DRIFT;
		const double end = speed * walk.last;
		GhostBlocksSeen seen;
		seen.minx = seen.miny = seen.count = 0;
		seen.maxx = seen.maxy = -1;
		for (double from = speed * (walk.first - 1); (from < end) && (from < walk.path.traceLen);
			from += (double)MAPBLOCKUNITS)
			ghost_ThingBlocks(walk, pActor, pose, ghost_SweptBox(wide, from,
				MIN(end - from, (double)MAPBLOCKUNITS)), pOwn, pMet, seen);
	}
	ComputeThingWalked(things, walk.baseTic, newest, gametic, along, speed, walk.hitStep);
	things.hitId = walk.hitId;
	return (float)walk.best;
}

// [Kaori-Chani] Whether ghost_ThingScan can find an actor for this pose at all: a path, and a
// projectile's, which only the flags, the wire's missile bits and the velocity decide.
static bool ghost_ThingWalks(const AActor * pActor, const SnapGhostPose & pose)
{
	SnapWallPath path;
	SnapBodyFlags body;
	bool bProjectile = false, bLines = false;
	return ghost_TracePath(pActor, pose, path, body, bProjectile, bLines) && bProjectile;
}

// [Kaori-Chani] The settings every one of the three below reads, so none of them can
// disagree about what the smoothing was configured to do.
static SnapSmoothCfg ghost_SmoothCfg(unsigned int id)
{
	SnapSmoothCfg cfg;
	cfg.stepLimit = fua_csnap_smooth_step;
	cfg.extrapLimit = fua_csnap_smooth_nonballistic;
	cfg.missileLimit = fua_csnap_smooth_ballistic;
	cfg.bStepPop = ComputeSmoothStepPop(fua_csnap_smooth_entities, id, consoleplayer, MAXPLAYERS);
	cfg.bInReset = g_smoothInReset;
	cfg.ticRate = TICRATE;
	return cfg;
}

// [Kaori-Chani] A player's legacy pawn where it is not the mirror itself, whose size SetThingSize
// keeps, since a player's record carries no SIZE; NULL for none.
static const APlayerPawn* ghost_PlayerPawn(int player, const AActor* pMirror)
{
	if ((player < 0) || (player >= MAXPLAYERS) || (playeringame[player] == false))
		return NULL;
	const APlayerPawn* const pPawn = players[player].mo;
	return (pPawn != pMirror) ? pPawn : NULL;
}

// [MGOOOOOO] A record's crouch factor.
static fixed_t ghost_CrouchFactor(WORD misc)
{
	return (fixed_t)CrouchFromWire((WORD)((misc & SNAPMISC_CROUCH_MASK) >> SNAPMISC_CROUCH_SHIFT),
		(int)FRACUNIT);	// [Kaori-Chani] the raw unit, as the codec wants
}

// [MGOOOOOO] A player mirror's height by a record: its crouch of the legacy pawn's standing height, which SetThingSize keeps, or for a corpse what its death left that pawn.
static fixed_t ghost_PlayerHeight(int player, const AActor* pMirror, WORD misc)
{
	const APlayerPawn* const pPawn = ghost_PlayerPawn(player, pMirror);
	if ((pPawn != NULL) && (pPawn->health <= 0) && ((misc & SNAPMISC_CORPSE) != 0))
		return pPawn->height;
	return FixedMul((pPawn != NULL) ? pPawn->FullHeight : pMirror->GetDefault()->height,
		ghost_CrouchFactor(misc));
}

// [MGOOOOOO] features/reverse-gravity: the height a record gives a player's mirror that hangs, whose feet, its top, the smoothing eases; 0 for any other.
static fixed_t ghost_HungHeight(unsigned int id, const SnapGhostPose & pose)
{
	if ((id == 0) || (id > MAXPLAYERS) || (g_mirror == NULL) || (g_mirror[id] == NULL)
		|| (zx::reversegravity::Reversed(g_mirror[id]) == false))
		return 0;
	return ghost_PlayerHeight((int)id - 1, g_mirror[id], pose.misc);
}

// [Kaori-Chani] The floor a mirror's whole box finds at `at`, 3D floors included, `inset` less in
// radius, or its ceiling, turned over as `at` is, for one who hangs `hang` tall; and how far its
// plane rises a unit along x and y together.
static fixed_t ghost_StandFloor(AActor * pActor, const fixed_t at[3], fixed_t hang, fixed_t inset,
	double & tilt)
{
	int64_t floorZ = 0, ceilZ = 0;
	const secplane_t * pFloor = NULL;
	const secplane_t * pCeil = NULL;
	FindBoxPlanes(pActor, at[0], at[1], ComputeStandTurn(at[2], hang), inset, floorZ, ceilZ,
		pFloor, pCeil);
	const secplane_t * const pGround = (hang != 0) ? pCeil : pFloor;
	tilt = 0.0;
	if ((pGround != NULL) && (pGround->c != 0))
	{
		tilt = (fabs((double)pGround->a) + fabs((double)pGround->b))
			/ fabs((double)pGround->c);
	}
	return fixed_t::FromRaw((hang != 0) ? -ceilZ : floorZ);
}

// [Kaori-Chani] Whether a solid thing under a mirror's box, a bridge or another player, or over one
// who hangs, is what its record stands on, which P_FindFloorCeiling doesn't see and none tells.
static bool ghost_StandsOnThing(const AActor * pActor, const SnapStand & s, const fixed_t at[3],
	fixed_t floorZ)
{
	FBlockThingsIterator it(FBoundingBox(at[0], at[1], pActor->radius));
	AActor * th;
	while ((th = it.Next()) != NULL)
	{
		const fixed_t reach = th->radius + pActor->radius;
		if ((th == pActor) || ((th->flags & MF_SOLID) == 0) || (abs(th->x - at[0]) >= reach)
			|| (abs(th->y - at[1]) >= reach))
			continue;
		if (ComputeStandsOnTop(s, at[2], floorZ, (s.hang != 0) ? -th->z : th->z + th->height))
			return true;
	}
	return false;
}

// [Kaori-Chani] The height to draw a player's record at: the floor's where they stand on this
// client's own, or the ceiling's, turned over, where they hang, which carries them and any
// smoothing between records, else the record's.
static fixed_t ghost_StandOn(SnapStand & s, AActor * pActor, SnapSmooth * pSmooth,
	const SnapLeadTold & told, int serverTic)
{
	const fixed_t at[3] = { told.at[0], told.at[1], ComputeStandTurn(told.at[2], told.hang) };
	const bool bLevel = (told.vel[2] == 0);
	double tilt = 0.0;
	if ((s.hang != 0) != (told.hang != 0))
		ComputeStandReset(s);
	if (s.bHave && (s.tic != gametic))
	{
		const fixed_t carried = ComputeStandCarry(s, gametic,
			ghost_StandFloor(pActor, s.at, s.hang, s.inset, tilt));
		if (pSmooth != NULL)
			pSmooth->tz = pSmooth->tz + carried;
	}
	if (ComputeStandKnown(s, at, serverTic))
		return s.z;
	ComputeStandLevel(s, bLevel);
	s.hang = told.hang;
	const double loose = ComputeLeadLoose(told.hang, told.misc);
	fixed_t inset = 0;
	fixed_t floorZ = ghost_StandFloor(pActor, at, s.hang, inset, tilt);
	bool bStands = ComputeStandsOn(s, at[2], floorZ, tilt + loose);
	if (bLevel && (bStands == false))
	{
		// [Kaori-Chani] A rounded place can graze a ledge or a wall the server's box only touches.
		inset = FRACUNIT;
		floorZ = ghost_StandFloor(pActor, at, s.hang, inset, tilt);
		bStands = ComputeStandsOn(s, at[2], floorZ, tilt + loose);
	}
	// [Kaori-Chani] Asked too where the last height might be kept, which a thing's top is not at.
	const bool bOnThing = bLevel && (bStands || (s.at[2] == at[2]))
		&& ghost_StandsOnThing(pActor, s, at, floorZ);
	return ComputeStandTake(s, at, serverTic, gametic, bStands && (bOnThing == false), bOnThing,
		floorZ, inset);
}

// [Kaori-Chani] The same by the player's mirror, or the watched one's own pawn, as records come.
static void ghost_StandHeight(unsigned int id, SnapLeadTold& told, int serverTic)
{
	if ((id == 0) || (id > MAXPLAYERS))
		return;
	told.hang = LeadHang(players[id - 1].mo, told.misc);
	told.z = ComputeStandTurn(told.at[2], told.hang);
	AActor * pActor = (g_mirror != NULL) ? (AActor*)g_mirror[id] : NULL;
	if ((pActor == NULL) && ((int)id - 1 == g_played.watched))
		pActor = players[id - 1].mo;
	if (pActor == NULL)
	{
		ComputeStandReset(g_stand[id]);
		return;
	}
	told.z = ghost_StandOn(g_stand[id], pActor, (g_smooth != NULL) ? &g_smooth[id] : NULL, told,
		serverTic);
}

// [Kaori-Chani] Takes a sample's record as a player's ground, ahead of its folds.
static void ghost_TakeStand(unsigned int id, const SnapGhostPose & pose)
{
	SnapLeadTold told = { pose.serverTic, { pose.x, pose.y, pose.z }, pose.z,
		{ pose.vx, pose.vy, pose.vz }, pose.misc, 0 };
	ghost_StandHeight(id, told, pose.serverTic);
}

// [Kaori-Chani] A player's places a tic and two on from their newest record, kept for the screen,
// by their own actor's size; one nobody plays is left on it.
static void ghost_LeadRecord(unsigned int id, const SnapLeadTold& told, SnapLeadPlace& lead)
{
	const int pl = (int)id - 1;
	APlayerPawn* const pBody = playeringame[pl] ? players[pl].mo : NULL;
	const bool bPlays = (pl != consoleplayer)
		&& ((pl == g_played.watched) || PlaysPlayers());
	const SnapLeadPlace next = (pl == consoleplayer) ? ComputeLeadStays(told)
		: LeadPlayer(g_leadStill[pl], pBody, told);
	lead = bPlays ? next : ComputeLeadStays(told);
	g_lead[pl] = lead;
	// [MGOOOOOO] Heights turned back over for one who hangs, as the guess's are the record's drawn one's.
	GhostNextStep& to = g_nextStep[pl];
	for (int a = 0; a < 3; ++a)
		to.from[a] = told.at[a];
	to.step[0] = next.at[0] - told.at[0];
	to.step[1] = next.at[1] - told.at[1];
	to.step[2] = ComputeStandTurn(next.at[2], next.hang) - ComputeStandTurn(told.z, told.hang);
}

static void ghost_ForgetStands()
{
	for (int id = 0; id <= MAXPLAYERS; ++id)
		ComputeStandReset(g_stand[id]);
}

// [Kaori-Chani] Whether a player's ground was last read for a height as the wire has it.
static bool ghost_StandIsFor(const SnapStand& s, fixed_t z)
{
	return s.bHave && (s.at[2] == ComputeStandTurn(z, s.hang));
}

// [Kaori-Chani] What a fold reads of a sample, a standing player's height being their floor's and
// a hanging one's feet being eased.
static SnapSmoothIn ghost_SmoothIn(unsigned int id, const SnapGhostPose & pose)
{
	SnapSmoothIn in = ComputeSmoothIn(pose, ghost_HungHeight(id, pose));
	if ((id <= MAXPLAYERS) && ghost_StandIsFor(g_stand[id], pose.z))
		in.z = ComputeStandTurn(g_stand[id].z, g_stand[id].hang);
	return in;
}

// [Kaori-Chani] The fold, and the only thing that takes a mirror's smoothing to write it:
// a packet's records fold in at the moment it arrived, and that state is what carries
// forward, so a second packet in the same tic starts from the first.
static void ghost_Fold(SnapSmooth & s, unsigned int id, const SnapGhostPose & pose,
	unsigned int nowMS, SnapSmoothStats & st, fixed_t & outX, fixed_t & outY, fixed_t & outZ)
{
	ComputeSmooth(s, ghost_SmoothIn(id, pose), ghost_SmoothCfg(id), nowMS, st, outX, outY, outZ);
}

// [Kaori-Chani] A fold into a copy the caller owns, so the frame can fold at its own
// moment and then on to the tic's end from that same state, as the replay does.
static void ghost_FoldCopy(SnapSmooth & copy, unsigned int id, const SnapGhostPose & pose,
	unsigned int atMS, fixed_t & outX, fixed_t & outY, fixed_t & outZ)
{
	// A scratch census: the counts that are the tic's are the carried fold's alone.
	SnapSmoothStats scratch;
	memset(&scratch, 0, sizeof(scratch));
	ComputeSmooth(copy, ghost_SmoothIn(id, pose), ghost_SmoothCfg(id), atMS, scratch,
		outX, outY, outZ);
}

// [Kaori-Chani] A pose's speed along its path, in units a tic.
static double ghost_PathSpeed(const SnapGhostPose & pose)
{
	return sqrt((double)pose.vx * (double)pose.vx + (double)pose.vy * (double)pose.vy) / 65536.0;
}

// [Kaori-Chani] A pose past where its path stops, `stop` along it, held there.
static bool ghost_HoldAtStop(SnapGhostPose & pose, float stop)
{
	fixed_t at[3] = { pose.x, pose.y, pose.z };
	const fixed_t from[3] = { pose.ox, pose.oy, pose.oz };
	const fixed_t vel[3] = { pose.vx, pose.vy, pose.vz };
	if (pose.exTurn != 0.0)
	{
		const double speed = ghost_PathSpeed(pose);
		if (ComputeTurnedClamp(stop, from, vel, pose.exTurn, speed * pose.exTics, at) == false)
			return false;
		// [Kaori-Chani] Its heading as it was there, not still turning.
		pose.angle += ComputeTurnedAngle(pose.exTurn, (double)stop / speed - pose.exTics);
		pose.exTics = (double)stop / speed;
	}
	else if (ComputeStopClamp(stop, from, vel, pose.exAccelZ, at) == false)
		return false;
	pose.x = at[0];
	pose.y = at[1];
	pose.z = at[2];
	return true;
}

// [Kaori-Chani] Whether a trace is of a pose's own record, so its stop is that pose's.
static bool ghost_TraceIsOf(const GhostWallTrace & wt, const SnapGhostPose & pose)
{
	return (wt.capMS > 0) && (wt.ox == pose.ox) && (wt.oy == pose.oy) && (wt.oz == pose.oz)
		&& (wt.vx == pose.vx) && (wt.vy == pose.vy) && (wt.vz == pose.vz)
		&& (wt.turn == pose.exTurn);
}

// [Kaori-Chani] The model at a frame's own moment, held at the stop the tic's trace found, if any,
// as the tic's end is, or a mirror waiting there would start each tic past it.
static bool ghost_SampleFrame(unsigned int id, unsigned int renderMS,
	const GhostWallTrace * pTraced, SnapGhostPose & atFrame)
{
	if (SampleGhostQuiet(id, renderMS, atFrame) == false)
		return false;
	if ((pTraced != NULL) && atFrame.extrapolated && ghost_TraceIsOf(*pTraced, atFrame))
		ghost_HoldAtStop(atFrame, pTraced->stop);
	return true;
}

// [Kaori-Chani] fua_csnap_heldcheck: the frame's fold from a second sample, as before, and the
// tic's end folded on from each chain; true where the mirror would be drawn elsewhere.
static bool ghost_HeldDiffers(const SnapSmooth & carried, const SnapSmooth & kept,
	unsigned int id, const SnapGhostPose & pose, unsigned int renderMS, unsigned int tickEndMS,
	const GhostWallTrace * pTraced, const fixed_t here[3])
{
	SnapSmooth chain = carried;
	SnapGhostPose atFrame;
	fixed_t was[3] = { pose.x, pose.y, pose.z };
	const bool bSampled = ghost_SampleFrame(id, renderMS, pTraced, atFrame);
	if (bSampled)
		ghost_FoldCopy(chain, id, atFrame, renderMS, was[0], was[1], was[2]);
	SnapSmooth endWas = chain, endNow = kept;
	fixed_t a[3] = { pose.x, pose.y, pose.z }, b[3] = { pose.x, pose.y, pose.z };
	ghost_FoldCopy(endWas, id, pose, tickEndMS, a[0], a[1], a[2]);
	ghost_FoldCopy(endNow, id, pose, tickEndMS, b[0], b[1], b[2]);
	return (bSampled == false) || (was[0] != here[0]) || (was[1] != here[1])
		|| (was[2] != here[2]) || (a[0] != b[0]) || (a[1] != b[1]) || (a[2] != b[2]);
}

// [Kaori-Chani] A mirror's health is the class base plus the wire's difference, 0 wherever the
// server sends SetThingHealth instead, so there it keeps its base; a player's mirror is left alone.
static void ghost_TakeHealth(unsigned int id, const SnapGhostPose& pose)
{
	if ((id <= MAXPLAYERS) || (id >= SNAP_MAXID) || (g_mirror == NULL))
		return;
	AActor* const pActor = g_mirror[id];
	if (pActor == NULL)
		return;
	const int health = HealthBase(pActor->GetClass()) + pose.health;
	// [MGOOOOOO] One that died has none left either way, as its death command says in the old netcode; a class of corpses keeps its own.
	const bool bDied = ((pose.misc & SNAPMISC_CORPSE) != 0) && ((pActor->GetDefault()->flags & MF_CORPSE) == 0);
	pActor->health = bDied ? ComputeLegacyDeathHealth(health) : health;
}

// [Kaori-Chani] A mirror's TID is the server's, taken through the TID hash as SetThingTID's Execute
// does, when it changes or the mirror is new; a player's mirror is left alone.
static void ghost_TakeTID(unsigned int id, const SnapGhostPose& pose)
{
	if ((id <= MAXPLAYERS) || (id >= SNAP_MAXID) || (g_mirror == NULL) || (g_mirrorWireTid == NULL))
		return;
	AActor* const pActor = g_mirror[id];
	if ((pActor == NULL) || (g_mirrorWireTid[id] == pose.tid))
		return;
	g_mirrorWireTid[id] = pose.tid;
	// [Doruk-Aksoy] A wire TID in the actor-ref range is taken as 0, as SetThingTID's Execute refuses it.
	const int tid = zx::actorrefs::ComputeGivenTid(pose.tid);
	if (pActor->tid == tid)
		return;
	pActor->RemoveFromHash();
	pActor->tid = tid;
	pActor->AddToHash();
}

// [Kaori-Chani] MF_FRIENDLY from the wire's misc bit where the server carries it (level 3), the
// class's own below it; a player's mirror is left alone.
static void ghost_TakeFriendly(unsigned int id, const SnapGhostPose& pose)
{
	if ((id <= MAXPLAYERS) || (id >= SNAP_MAXID) || (g_mirror == NULL))
		return;
	AActor* const pActor = g_mirror[id];
	if (pActor == NULL)
		return;
	const bool bCarried = (LegacyLevel() >= SNAPLEGACY_EXISTENCE);
	pActor->flags = ActorFlags::FromInt(ComputeMirrorCarriedFlag(pActor->flags,
		(uint32_t)MF_FRIENDLY, bCarried, (pose.misc & SNAPMISC_FRIENDLY) != 0));
}

// [Kaori-Chani] Writes an actor's 14 flag words, in ReadFlagWords' order.
static void ghost_WriteFlagWords(AActor* pActor, const DWORD words[SNAP_FLAGWORDS])
{
	pActor->flags = ActorFlags::FromInt(words[SNAPFW_FLAGS]);
	pActor->flags2 = ActorFlags2::FromInt(words[SNAPFW_FLAGS2]);
	pActor->flags3 = ActorFlags3::FromInt(words[SNAPFW_FLAGS3]);
	pActor->flags4 = ActorFlags4::FromInt(words[SNAPFW_FLAGS4]);
	pActor->flags5 = ActorFlags5::FromInt(words[SNAPFW_FLAGS5]);
	pActor->flags6 = ActorFlags6::FromInt(words[SNAPFW_FLAGS6]);
	pActor->flags7 = ActorFlags7::FromInt(words[SNAPFW_FLAGS7]);
	pActor->flags8 = ActorFlags8::FromInt(words[SNAPFW_FLAGS8]);
	pActor->flags9 = ActorFlags9::FromInt(words[SNAPFW_FLAGS9]);
	pActor->mvFlags = words[SNAPFW_MVFLAGS];
	pActor->fua_flags = words[SNAPFW_FUAFLAGS];
	pActor->renderflags = ActorRenderFlags::FromInt(words[SNAPFW_RENDERFLAGS]);
	pActor->BounceFlags = words[SNAPFW_BOUNCEFLAGS];
	pActor->renderflags2 = ActorRenderFlags2::FromInt(words[SNAPFW_RENDERFLAGS2]);
}

// [Kaori-Chani] The flag words where the server carries them (level 3), taken when the newest FLAGS
// changes them, the module's own bits and MF_FRIENDLY kept (ComputeFlagApply).
static void ghost_TakeFlags(unsigned int id)
{
	if ((id <= MAXPLAYERS) || (id >= SNAP_MAXID) || (g_mirror == NULL)
		|| (g_mirrorWireFlags == NULL) || (LegacyLevel() < SNAPLEGACY_EXISTENCE))
		return;
	AActor* const pActor = g_mirror[id];
	const SnapFlagWords* const pWire = GhostFlagWords(id);
	if ((pActor == NULL) || (pWire == NULL))
		return;
	WORD mask = 0;
	DWORD digest = 0;
	SummarizeFlagWords(*pWire, mask, digest);
	SnapMirrorFlagsTaken& was = g_mirrorWireFlags[id];
	if (was.taken && (was.mask == mask) && (was.digest == digest))
		return;
	was.taken = true;
	was.mask = mask;
	was.digest = digest;

	DWORD cls[SNAP_FLAGWORDS], now[SNAP_FLAGWORDS], next[SNAP_FLAGWORDS];
	ReadFlagWords(pActor->GetDefault(), cls);
	ReadFlagWords(pActor, now);
	for (int k = 0; k < SNAP_FLAGWORDS; ++k)
		next[k] = ComputeFlagApply(k, now[k], cls[k], pWire->w[k]);
	if (memcmp(next, now, sizeof(next)) == 0)
		return;
	// [Kaori-Chani] Unlinked by the old flags and linked by the new, as legacy's SetThingFlags is.
	const bool relink = ((next[SNAPFW_FLAGS] ^ now[SNAPFW_FLAGS])
		& (MF_NOBLOCKMAP | MF_NOSECTOR)) != 0;
	if (relink)
		pActor->UnlinkFromWorld();
	ghost_WriteFlagWords(pActor, next);
	if (relink)
		pActor->LinkToWorld();
}

// [Kaori-Chani] A remote player's crouch as the wire tells it, assigned rather than integrated,
// with the view height P_CrouchMove would leave a living one's pawn.
static void ghost_TakeCrouch(player_t& player, const APlayerPawn* pPawn, WORD misc)
{
	const fixed_t factor = ghost_CrouchFactor(misc);
	player.crouchfactor = factor;
	if ((pPawn == NULL) || (player.playerstate != PST_LIVE))
		return;
	const fixed_t view = FixedMul(pPawn->ViewHeight, factor);
	// [Kaori-Chani] Only where it changed, as a landing's dip moves the view height too.
	if (player.crouchviewdelta != view - pPawn->ViewHeight)
	{
		player.viewheight = view;
		player.crouchviewdelta = view - pPawn->ViewHeight;
	}
}

// [Kaori-Chani] A player's pawn's velocity from its record, or none once the ghost is gone, where
// a watched pawn, which ticks, would go on by the last it was given.
static void ghost_TakePawnVelocity(unsigned int pl, AActor* pPawn, const fixed_t* pVel)
{
	if ((pVel == NULL) && (g_pawnMoving[pl] == 0))
		return;
	const fixed_t none = 0;
	pPawn->velx = ComputePawnVelocity(pPawn->velx, (pVel != NULL) ? pVel[0] : none);
	pPawn->vely = ComputePawnVelocity(pPawn->vely, (pVel != NULL) ? pVel[1] : none);
	pPawn->velz = ComputePawnVelocity(pPawn->velz, (pVel != NULL) ? pVel[2] : none);
	g_pawnMoving[pl] = (pVel != NULL) ? 1 : 0;
}

// [Kaori-Chani] The player this client watches, while records are held back.
static int ghost_WatchedPlayer()
{
	const AActor* const pCam = players[consoleplayer].camera;
	if ((g_played.bOn == false) || (pCam == NULL) || (pCam->player == NULL)
		|| (pCam->player->mo != pCam) || pCam->player->bSpectating)
		return -1;
	const int pl = (int)(pCam->player - players);
	const unsigned int id = (unsigned int)IDList<AActor>::reservedIDForPlayer(pl);
	return ((pl != consoleplayer) && playeringame[pl] && GhostPresent(id)) ? pl : -1;
}

// [Kaori-Chani] One player's record as of the newest snapshot and their place a tic on, with the
// watched one's view, which the server sends just before each snapshot and names no tic.
static void ghost_NotePlayer(int pl, int last, unsigned int nowMS)
{
	const unsigned int id = (unsigned int)IDList<AActor>::reservedIDForPlayer(pl);
	SnapGhostPose pose;
	if ((GhostPresent(id) == false) || (SampleGhostQuiet(id, nowMS, pose) == false))
		return;
	ghost_TakeStand(id, pose);
	const SnapStand& stand = g_stand[id];
	SnapWatchRecord r = SnapWatchRecord();
	r.tic = NewestGameTic();
	r.hang = LeadHang(players[pl].mo, pose.misc);
	const bool bStand = ghost_StandIsFor(stand, pose.z) && (stand.hang == r.hang);
	r.told[0] = pose.x;
	r.told[1] = pose.y;
	r.told[2] = bStand ? stand.z : ComputeStandTurn(pose.z, r.hang);
	const SnapLeadPlace& lead = g_lead[pl];
	const bool bLeads = lead.bMoved && (lead.tic == r.tic);
	for (int a = 0; a < 3; ++a)
		r.at[a] = bLeads ? lead.at[a] : r.told[a];
	r.bStands = bLeads ? lead.bStands : (bStand && stand.bStands);
	r.inset = bLeads ? lead.inset : stand.inset;
	for (int a = 0; a < 3; ++a)
		r.ahead[a] = bLeads ? lead.ahead[a] : r.told[a];
	r.bAheadStands = bLeads ? lead.bAheadStands : r.bStands;
	r.vel[0] = pose.vx;
	r.vel[1] = pose.vy;
	r.vel[2] = pose.vz;
	r.angle = pose.angle;
	r.pitch = (angle_t)pose.pitch;
	r.misc = pose.misc;
	r.floorclip = pose.floorclip;
	r.bLanded = ComputePastLanded(ClientPlayerPast(pl), r.tic + 1);
	if (pl == g_played.watched)
	{
		r.bView = g_played.bTold;
		r.view = g_played.told;
		g_played.bTold = false;
	}
	ComputeWatchNote(g_played.at[pl], r, last);
}

static void ghost_NotePlayers(unsigned int nowMS)
{
	if (g_played.bOn == false)
		return;
	const int last = g_played.play.bHave ? g_played.play.newest : NewestGameTic();
	ComputePlayNote(g_played.play, NewestGameTic());
	for (int pl = 0; pl < MAXPLAYERS; ++pl)
	{
		if (pl != consoleplayer)
			ghost_NotePlayer(pl, last, nowMS);
	}
}

// [MGOOOOOO] Whoever watches a player goes with the head their body lets go of, as that player's own view does, once its mirror is here; the server tells the view from there.
static void ghost_GoWithHead()
{
	const AActor* const pCam = players[consoleplayer].camera;
	if (NETWORK_InClientMode() && (pCam != NULL) && (pCam->player != NULL) && (pCam->player != &players[consoleplayer]) && (pCam->player->mo == pCam))
		players[consoleplayer].camera = zx::netsnapshot::SeenFrom((int)(pCam->player - players));
}

void zx::netsnapshot::PlayTic(bool bBuffers)
{
	ghost_GoWithHead();
	const bool bOn = bBuffers && NETWORK_InClientMode()
		&& (gametic - g_played.heardTic <= TICRATE);
	if ((bOn != g_played.bOn) || (StreamEpoch() != g_played.epoch))
	{
		g_played.play = SnapPlay();
		g_playShown = SnapPlayShown();
		for (int pl = 0; pl < MAXPLAYERS; ++pl)
			ComputeWatchReset(g_played.at[pl]);
		g_played.bOn = bOn;
		g_played.epoch = StreamEpoch();
		g_played.watched = -1;
		ghost_NotePlayers(NowMS());
	}
	const int watched = ghost_WatchedPlayer();
	if (watched != g_played.watched)
	{
		g_played.watched = watched;
		g_played.bTold = false;
		if (watched >= 0)
			g_played.z = players[watched].mo->z;
		// [Kaori-Chani] Who was shown on the newest goes on from there, not back to the played.
		if ((watched >= 0) && (PlaysPlayers() == false))
		{
			ComputeWatchReset(g_played.at[watched]);
			ghost_NotePlayer(watched, g_played.play.newest, NowMS());
		}
	}
	ComputePlayTic(g_played.play, gametic, TICRATE);
	if (g_played.play.bHave)
		ComputePlayShownNote(g_playShown, gametic, ComputePlayShown(g_played.play));
	for (int pl = 0; pl < MAXPLAYERS; ++pl)
		ComputeWatchStep(g_played.at[pl], g_played.play);
	ghost_KeepShownTold();
}

bool zx::netsnapshot::TakeWatchedView(const player_t *player, const SnapWatchView &view)
{
	if ((g_played.watched < 0) || (player != &players[g_played.watched]))
		return false;
	g_played.told = view;
	g_played.bTold = true;
	return true;
}

void zx::netsnapshot::PlayerMoved(player_t *player)
{
	const int pl = (int)(player - players);
	APlayerPawn* const pPawn = player->mo;
	if ((g_played.bOn == false) || (pPawn == NULL))
		return;
	ComputeWatchMoved(g_played.at[pl]);
	if (pl != g_played.watched)
		return;
	g_played.z = pPawn->z;
	player->viewz = zx::reversegravity::HeightFromFeet(zx::reversegravity::Reversed(pPawn), pPawn,
		pPawn->z, pPawn->ViewHeight + player->crouchviewdelta);
	R_ResetViewInterpolation();
}

// [Kaori-Chani] The height a shown record is drawn at, by the floor under it now, or the ceiling
// over one who hangs.
static fixed_t ghost_PlayedHeight(int pl, AActor* pActor, const SnapWatchRecord& r)
{
	double tilt = 0.0;
	const fixed_t floorZ = r.bStands ? ghost_StandFloor(pActor, r.at, r.hang, r.inset, tilt)
		: r.at[2];
	return ComputeStandTurn(ComputeWatchHeight(r, floorZ,
		g_played.play.newest - g_played.at[pl].shown), r.hang);
}

// [Kaori-Chani] A mirror's pose where its player's shown record says, or while a command's move
// stands where that put their pawn; false for one whose records aren't played.
static bool ghost_PlayPose(int pl, AActor* pActor, SnapGhostPose& pose)
{
	if (ghost_IsPlayed(pl) == false)
		return false;
	SnapWatchRecord r;
	const AActor* const pPawn = players[pl].mo;
	const bool bShown = ComputeWatchShown(g_played.at[pl], r);
	if ((bShown == false) && (pPawn == NULL))
		return false;
	pose.extrapolated = false;
	pose.x = bShown ? r.at[0] : pPawn->x;
	pose.y = bShown ? r.at[1] : pPawn->y;
	pose.z = bShown ? ghost_PlayedHeight(pl, pActor, r) : pPawn->z;
	pose.vx = bShown ? r.vel[0] : (fixed_t)0;
	pose.vy = bShown ? r.vel[1] : (fixed_t)0;
	pose.vz = bShown ? r.vel[2] : (fixed_t)0;
	if (bShown == false)
		return true;
	pose.angle = r.angle;
	pose.pitch = (fixed_t)(int)r.pitch;
	pose.floorclip = r.floorclip;
	pose.misc = (WORD)((pose.misc & ~SNAPMISC_CROUCH_MASK) | (r.misc & SNAPMISC_CROUCH_MASK));
	return true;
}

// [Kaori-Chani] A played player's mirror slides from where their last shown record had it over the
// tic however far that is, at once only where it is new or a move they were told of put them there.
static void ghost_PlaySlide(int pl, bool bNew, bool bNewTic, const fixed_t want[3],
	fixed_t pos[3], fixed_t prev[3])
{
	const SnapWatch& w = g_played.at[pl];
	const bool bLands = bNew || w.bLands || w.bMoved;
	ComputeSlideFrame(bLands == false, bNewTic, want, 1, pos, prev, true);
}

// [Kaori-Chani] A player's own actor put where their shown record says, a watched one's view with
// it, or kept over their feet where none was told; false for one whose records aren't played.
static bool ghost_PutPlayed(unsigned int pl, APlayerPawn* pPawn)
{
	if (ghost_IsPlayed((int)pl) == false)
		return false;
	SnapWatchRecord r;
	if (ComputeWatchShown(g_played.at[pl], r) == false)
	{
		ghost_TakePawnVelocity(pl, pPawn, NULL);
		return true;
	}
	player_t& player = players[pl];
	ghost_TakePawnVelocity(pl, pPawn, r.vel);
	ghost_TakeCrouch(player, pPawn, r.misc);
	pPawn->angle = r.angle;
	// [Kaori-Chani] One who hangs by their top, as their own tic then crouches them from there; a
	// corpse, whose height is its class's to say, where the record has it.
	const bool bByTop = (r.hang != 0) && ((r.misc & SNAPMISC_CORPSE) == 0);
	const fixed_t z = ghost_PlayedHeight((int)pl, pPawn, r)
		+ (bByTop ? r.hang - pPawn->height : (fixed_t)0);
	const bool bWatched = ((int)pl == g_played.watched);
	if (bWatched && r.bView)
		CLIENT_ApplyWatchedView(&player, r.view);
	else if (bWatched)
		player.viewz += z - g_played.z;
	if (bWatched)
		g_played.z = z;
	if ((pPawn->x != r.at[0]) || (pPawn->y != r.at[1]) || (pPawn->z != z))
	{
		CLIENT_MoveThing(pPawn, r.at[0], r.at[1], z);
		++g_realPosed;
	}
	if (g_played.at[pl].bLands)
	{
		pPawn->PrevX = pPawn->x;
		pPawn->PrevY = pPawn->y;
		pPawn->PrevZ = pPawn->z;
		pPawn->PrevAngle = pPawn->angle;
		if (bWatched)
			R_ResetViewInterpolation();
	}
	return true;
}

void zx::netsnapshot::PlacePlayed()
{
	if ((g_played.bOn == false) || (PlaysPlayers() == false))
		return;
	for (int pl = 0; pl < MAXPLAYERS; ++pl)
	{
		// [Kaori-Chani] The watched one's ticks, and so moves on by itself, as legacy's does.
		if ((pl == consoleplayer) || (pl == g_played.watched) || (playeringame[pl] == false)
			|| (players[pl].mo == NULL)
			|| (GhostPresent((unsigned int)IDList<AActor>::reservedIDForPlayer(pl)) == false))
			continue;
		ghost_PutPlayed((unsigned int)pl, players[pl].mo);
	}
}

static void ghost_TakeIndex(unsigned int id, const SnapGhostPose& pose);

// [MGOOOOOO] How much of the guessed next step a player's mirror will be drawn at by the tic's end, none where no frame has folded their newest record yet.
static double ghost_NextShare(unsigned int id, int serverTic, unsigned int tickEndMS)
{
	unsigned int landsMS = 0;
	if ((g_smooth == NULL) || (g_smooth[id].serverTic != serverTic)
		|| (ComputeSmoothLands(g_smooth[id], landsMS) == false))
		return 0.0;
	return ComputeLeadShare(landsMS, tickEndMS, TICRATE);
}

// [MGOOOOOO] A remote player's own actor, as players[].mo is what everything else reads, put where their newest record has it and as far on as their mirror will be drawn by the tic's end.
static void ghost_FollowPawn(unsigned int pl, unsigned int renderMS, unsigned int tickEndMS)
{
	if (((int)pl == consoleplayer) || (playeringame[pl] == false) || (players[pl].mo == NULL))
		return;
	const unsigned int rid = (unsigned int)IDList<AActor>::reservedIDForPlayer((int)pl);
	if ((rid == 0) || (rid >= SNAP_MAXID))
		return;

	SnapGhostPose rpose;
	APlayerPawn * const pReal = players[pl].mo;
	if (SampleGhostQuiet(rid, renderMS, rpose) == false)
	{
		ghost_TakePawnVelocity(pl, pReal, NULL);
		return;
	}

	// [Doruk-Aksoy] A watched player has no mirror, so its pawn takes the index here, even while it stands still.
	ghost_TakeIndex(rid, rpose);
	// [Kaori-Chani] A watched pawn moves by its velocity within its tic, as legacy's did,
	// then stands here again, so its drawn steps are its records' alone.
	if (ghost_PutPlayed(pl, pReal))
		return;
	const fixed_t vel[3] = { rpose.vx, rpose.vy, rpose.vz };
	ghost_TakePawnVelocity(pl, pReal, vel);
	// [Kaori-Chani] And a watched player has no mirror, whose visit takes the others'.
	ghost_TakeCrouch(players[pl], pReal, rpose.misc);
	// [Doruk-Aksoy] Turned even when it stands still: a player who reconnected and never moved kept the facing they joined with (netonetime).
	pReal->angle = rpose.angle;
	// [MGOOOOOO] features/reverse-gravity: a z for the record's crouch, which its own tic then takes.
	fixed_t at[3] = { rpose.x, rpose.y, zx::reversegravity::ServerZ(players[pl].mo, rpose.z,
		ghost_CrouchFactor(rpose.misc)) };
	const GhostNextStep& next = g_nextStep[pl];
	if ((next.from[0] == rpose.x) && (next.from[1] == rpose.y) && (next.from[2] == rpose.z))
	{
		const double share = ghost_NextShare(rid, rpose.serverTic, tickEndMS);
		for (int a = 0; a < 3; ++a)
			at[a] = at[a] + FLOAT2FIXED(FIXED2DBL(next.step[a]) * share);
	}
	if ((pReal->x == at[0]) && (pReal->y == at[1]) && (pReal->z == at[2]))
		return;

	CLIENT_MoveThing(pReal, at[0], at[1], at[2]);
	++g_realPosed;
}

// [MGOOOOOO] The hidden copies but players' that a record touched since the pass lists were last taken, and those of things that move on between records.
static void ghost_FollowMoved(unsigned int tickEndMS)
{
	unsigned int n = 0;
	const unsigned int* const pTouched = PassTouchedIds(n);
	for (unsigned int k = 0; k < n; ++k)
	{
		const unsigned int id = pTouched[k];
		if ((id > MAXPLAYERS) && (id < SNAP_MAXID) && (g_mirror[id] != NULL) && PassTouchedRecord(id))
			ghost_FollowLegacy(id, g_mirror[id], tickEndMS);
	}
	for (unsigned int k = 0; k < g_driftIds.Size(); ++k)
	{
		const unsigned int id = g_driftIds[k];
		if ((id > MAXPLAYERS) && (g_mirror[id] != NULL))
			ghost_FollowLegacy(id, g_mirror[id], tickEndMS);
	}
}

void zx::netsnapshot::PlaceCopies()
{
	if ((g_mirror == NULL) || (gamestate != GS_LEVEL))
		return;
	const unsigned int nowMS = NowMS();
	uint32 ticEnd32 = 0;
	I_GetTimeFrac(&ticEnd32);
	ghost_FollowMoved((unsigned int)ticEnd32);
	for (unsigned int pl = 0; pl < (unsigned int)MAXPLAYERS; ++pl)
	{
		// [MGOOOOOO] One whose records are played as well, whom below level 3 a legacy move just read puts back, but for the watched one, who ticks on by itself.
		if (((int)pl != g_played.watched) || (ghost_IsPlayed((int)pl) == false))
			ghost_FollowPawn(pl, nowMS, (unsigned int)ticEnd32);
	}
}

// [MGOOOOOO] Each other player's icon over their drawn body, at its start and its end, which a packet moves on within the tic where the icon's own tick can't follow.
static void ghost_PutIcons()
{
	for (int pl = 0; pl < MAXPLAYERS; ++pl)
	{
		AFloatyIcon* const pIcon = playeringame[pl] ? (AFloatyIcon*)players[pl].pIcon : NULL;
		const unsigned int id = (unsigned int)IDList<AActor>::reservedIDForPlayer(pl);
		const AActor* const pBody = ((pIcon != NULL) && (pl != consoleplayer) && (id < SNAP_MAXID))
			? g_mirror[id] : NULL;
		if (pBody == NULL)
			continue;
		pIcon->StandOver(pBody);
		pIcon->PrevX = pBody->PrevX;
		pIcon->PrevY = pBody->PrevY;
		pIcon->PrevZ = pBody->PrevZ + (pIcon->z - pBody->z);
	}
}

// [Kaori-Chani] A mirror's size through SetSize, a non-player's the class's plus the wire's when
// that changes or the mirror is new, a player's radius its legacy pawn's (its height the crouch's).
static void ghost_TakeSize(unsigned int id, const SnapGhostPose& pose)
{
	if ((id == 0) || (id >= SNAP_MAXID) || (g_mirror == NULL) || (g_mirrorWireSize == NULL))
		return;
	AActor* const pActor = g_mirror[id];
	if (pActor == NULL)
		return;
	if (id <= MAXPLAYERS)
	{
		const APlayerPawn* const pPawn = ghost_PlayerPawn((int)id - 1, pActor);
		if ((pPawn != NULL) && (pPawn->radius != pActor->radius))
			pActor->SetSize(pPawn->radius, pActor->height);
		return;
	}
	SnapMirrorSizeTaken& was = g_mirrorWireSize[id];
	if (was.taken && (was.r == pose.sizeR) && (was.h == pose.sizeH))
		return;
	was.taken = true;
	was.r = pose.sizeR;
	was.h = pose.sizeH;
	const AActor* const def = pActor->GetDefault();
	const fixed_t r = SizeFromWire(def->radius, pose.sizeR);
	const fixed_t h = SizeFromWire(def->height, pose.sizeH);
	if ((r != pActor->radius) || (h != pActor->height))
		pActor->SetSize(r, h);
}

// [MGOOOOOO] A player's mirror takes reversed gravity from its legacy pawn, as it has no player to be asked by, so it hangs and spawns its effects as the pawn would (features/reverse-gravity).
static void ghost_TakeReversedGravity(unsigned int id)
{
	if ((id == 0) || (id > MAXPLAYERS) || (g_mirror == NULL) || (g_mirror[id] == NULL))
		return;
	const APlayerPawn* const pPawn = ghost_PlayerPawn((int)id - 1, g_mirror[id]);
	if (pPawn != NULL)
		zx::reversegravity::TakeFrom(pPawn, g_mirror[id]);
}

// [Kaori-Chani] A mirror's floorclip, the server's, over any its sector's AdjustFloorClip gave it,
// since no mirror runs P_HitWater or the sinking actions.
static void ghost_TakeFloorClip(unsigned int id, const SnapGhostPose& pose)
{
	if ((id == 0) || (id >= SNAP_MAXID) || (g_mirror == NULL))
		return;
	AActor* const pActor = g_mirror[id];
	if (pActor != NULL)
		pActor->floorclip = FloorClipFromWire(pose.floorclip);
}

// [Kaori-Chani] A non-player's burrow run from the misc word, read by the projectile stop; a
// player's bit 12 is its crouch.
static void ghost_TakeBurrowing(unsigned int id, const SnapGhostPose& pose)
{
	if ((id <= MAXPLAYERS) || (id >= SNAP_MAXID) || (g_mirrorBurrowing == NULL))
		return;
	g_mirrorBurrowing[id] = (((pose.misc & SNAPMISC_BURROWING) != 0)
		&& MissileFlagged(pose.misc)) ? 1 : 0;
}

// [Kaori-Chani] A non-player's death entry from the misc word, read by its death's jump.
static void ghost_TakeDeathEntry(unsigned int id, const SnapGhostPose& pose)
{
	if ((id <= MAXPLAYERS) || (id >= SNAP_MAXID) || (g_mirrorDeathEntry == NULL))
		return;
	g_mirrorDeathEntry[id] = (BYTE)((pose.misc & SNAPMISC_DEATHENTRY_MASK)
		>> SNAPMISC_DEATHENTRY_SHIFT);
}

// [Doruk-Aksoy] The server's actor index, on the client's own actor for the id, a player's pawn among them, else on the mirror standing in for it.
static void ghost_TakeIndex(unsigned int id, const SnapGhostPose& pose)
{
	if ((id == 0) || (id >= SNAP_MAXID) || (g_mirrorIndex == NULL))
		return;
	AActor* const pMirror = (g_mirror != NULL) ? (AActor*)g_mirror[id] : NULL;
	AActor* pLegacy = g_ActorNetIDList.findPointerByID((unsigned short)id);
	if ((pLegacy != NULL) && (pLegacy->NetworkFlags & NETFL_MIRROR))
		pLegacy = NULL;
	const bool bOnMirror = zx::actorrefs::ComputeIndexOnMirror(pMirror != NULL, pLegacy != NULL);
	g_mirrorIndex(bOnMirror ? pMirror : pLegacy, pose.fuaIndex);
}

// [Kaori-Chani] What a mirror takes from the server beside its pose: health, TID, MF_FRIENDLY, the
// burrow bit, the death entry, the flag words, its size, a player's reversed gravity and its floorclip.
// [Doruk-Aksoy] And the actor index, for the mirror or the actor behind it.
static void ghost_TakeCarried(unsigned int id, const SnapGhostPose& pose)
{
	ghost_TakeIndex(id, pose);
	ghost_TakeHealth(id, pose);
	ghost_TakeTID(id, pose);
	ghost_TakeFriendly(id, pose);
	ghost_TakeBurrowing(id, pose);
	ghost_TakeDeathEntry(id, pose);
	ghost_TakeFlags(id);
	ghost_TakeSize(id, pose);
	ghost_TakeReversedGravity(id);
	ghost_TakeFloorClip(id, pose);
}

// [Kaori-Chani] features/net-snapshot: the fold, on the packet clock. Every id this
// payload wrote a record for folds into its own carried smoothing at the moment the
// payload arrived, so two packets inside one tic fold in turn rather than both from the
// tic's end, and the frame draws where the newest one left the mirror.
void zx::netsnapshot::GhostFoldApplied(unsigned int nowMS)
{
	++g_payloadsApplied;
	// [Kaori-Chani] Ahead of the ids, as a snapshot with no record of a player says they stood.
	g_played.heardTic = gametic;
	ghost_NotePlayers(nowMS);
	ghost_RetakePlayerTiming();
	// [Doruk-Aksoy] features/actor-sync: changed synced keys first, whatever the pose does.
	unsigned int changedId = 0;
	while (TakeGhostSyncChange(changedId))
		ghost_GiveSyncKeys(changedId);
	unsigned int n = 0;
	const unsigned int * pIds = TouchedIds(n);
	if ((pIds == NULL) || (n == 0))
		return;

	// [Kaori-Chani] Health on the packet clock too, so a script run in the tic its record lands
	// reads it however seldom the client draws.
	if (g_smooth == NULL)
	{
		for (unsigned int k = 0; k < n; ++k)
		{
			SnapGhostPose pose;
			if ((pIds[k] < SNAP_MAXID) && SampleGhostQuiet(pIds[k], nowMS, pose))
				ghost_TakeCarried(pIds[k], pose);
		}
		return;
	}

	// The tic before this one is counted now, so what is held is always the newest
	// refill of the tic in hand.
	if (gametic != g_smTicCounted)
	{
		ComputeCensusAdd(g_sm, g_smTic, false);
		g_smTicCounted = gametic;
	}
	SnapSmoothStats thisRefill;
	memset(&thisRefill, 0, sizeof(thisRefill));

	for (unsigned int k = 0; k < n; ++k)
	{
		const unsigned int id = pIds[k];
		if (id >= SNAP_MAXID)
			continue;

		// Quietly: the drawn jump is the tic-end sample's to measure, not this one's.
		SnapGhostPose pose;
		if (SampleGhostQuiet(id, nowMS, pose) == false)
			continue;
		ghost_TakeCarried(id, pose);

		ghost_TakeStand(id, pose);
		fixed_t hx = pose.x, hy = pose.y, hz = pose.z;
		ghost_Fold(g_smooth[id], id, pose, nowMS, thisRefill, hx, hy, hz);
	}

	g_smTic = thisRefill;
}

// [Kaori-Chani] Whether the renderer slides this one, read from the folded state.
static bool ghost_Slides(const SnapSmooth & s, unsigned int id, const SnapGhostPose & pose,
	bool bRawWalk)
{
	return ComputeSmoothSlides(s, ComputeSmoothIn(pose), ghost_SmoothCfg(id), bRawWalk);
}

// Sets the mirror's state with the wire's remaining tics (255 unknown), aged
// forward by `ageMS`, holding where the chain dead-ends.
// [Kaori-Chani] Returns the tics it aged the state by, 0 where it set no tics to age.
// [Kaori-Chani] With pAgeRing the set enters that ring at pushTic, and the aging runs the actions
// of the states it enters as an advance's steps do, from the ring's clock.
static unsigned int ghost_SetStateSafe(AActor* pActor, FState* pState, WORD wantSprite,
	BYTE wantFrame, BYTE wireTics = 255, unsigned int ageTics = 0, MsRing* pAgeRing = NULL,
	int pushTic = 0)
{
	// [Doruk-Aksoy] features/subtic: the record's state entered from no carry, as the server rests in it, a walk's carry passing it through; the told one follows.
	const bool bRested = g_toldSubTic.bOn && (g_toldSubTic.bTaken == false)
		&& (pState == g_toldSubTic.pState);
	if ((pState != NULL) && (ghost_StateChainDeadEnds(pActor, pState,
		bRested ? zx::subtic::FrameWalk::FromNone : zx::subtic::FrameWalk::FromCarry) == false))
	{
		const zx::subtic::PassedReport passed(pActor);
		if (bRested)
			zx::subtic::SetActorCarry(pActor, 0);
		g_bToldRests = bRested;
		// [Kaori-Chani] A record's state runs its actions where ms_RecordSet owes them.
		if (g_msSetOwed >= 0)
			ms_SetStateSpawning(pActor, pState, (unsigned int)g_msSetOwed, g_msSetOnPath);
		else
			pActor->SetState(pState, true);
		g_bToldRests = false;
		g_msWayDone = NULL;
		// [MGOOOOOO] And the look its actor had there, which the walk on from it keeps as the server's did.
		if ((g_keptAt.pActor == pActor) && (g_keptAt.pState == pState) && (pActor->state == pState))
		{
			pActor->sprite = g_keptAt.look.sprite;
			pActor->frame = g_keptAt.look.frame;
		}
		// [Doruk-Aksoy] features/subtic: the server's phase and carry on its state, before the aging walks on from them.
		if (pActor->state == pState)
			ghost_TakeToldSubTic(pActor, false);
		if (pAgeRing != NULL)
			ms_PushChain(*pAgeRing, pState, pActor->state, pushTic, pAgeRing->clockTic, true, &passed.List());

		if ((wireTics != 255) && (pActor->tics > 0))
		{
			pActor->tics = (wireTics > 0) ? (int)wireTics : 1;
			// The age arrives in TICS and is used as tics, with no
			// conversion.
			if (ageTics > 0)
				ghost_AdvanceAnim(pActor, (int)ageTics, pAgeRing, false, MS_ANY_TIC, g_msToldTic);
			return ageTics;
		}
	}
	else
	{
		// Would dead-end into destruction; show the frame verbatim and hold.
		pActor->sprite = wantSprite;
		pActor->frame = wantFrame;
		pActor->tics = -1;
		// [Kaori-Chani] The ring takes a dead end's state unrun, as it did before.
		if (pAgeRing != NULL)
			ms_PushChain(*pAgeRing, pState, NULL, pushTic, pAgeRing->clockTic, false);
	}
	return 0;
}


// LOOP HINT CENSUS
//
// Whether a shadow state machine, never drawn, reaches the server's next state
// unaided, [gap bucket][exact, behind, ahead, off-chain].
#define GHOST_LC_BUCKETS	SNAP_SHADOW_BUCKETS
#define GHOST_LC_OUTCOMES	SNAP_SHADOW_OUTCOMES

static unsigned int g_lcBucket[GHOST_LC_BUCKETS][GHOST_LC_OUTCOMES] = { { 0 } };
static unsigned int g_lcNoIndex = 0;	// wire state unresolvable

static const char* const g_szLcBucket[GHOST_LC_BUCKETS] =
{ "<100ms", "<250", "<500", "<1s", "1s+" };

// Walks the shadow, skipping zero-duration states as SetState does, with no
// actor or action.
static void ghost_ShadowAdvance(GhostShadow & sh, int tics)
{
	for (int i = 0; i < tics; ++i)
	{
		if ((sh.state == NULL) || (sh.tics <= 0))
			return;
		if (--sh.tics > 0)
			continue;

		FState * pNext = sh.state->GetNextState();
		unsigned int guard = 0;
		while ((pNext != NULL) && (pNext->GetTics() == 0) && (guard++ < 64))
			pNext = pNext->GetNextState();
		if ((pNext == NULL) || (guard >= 64))
		{
			sh.tics = -1;			// terminal: hold, as the mirror would
			return;
		}
		sh.state = pNext;
		sh.tics = pNext->GetTics();
	}
}

// A state's default successor, for the census's walks.
static FState* ghost_NextState(FState* pState)
{
	return pState->GetNextState();
}

// Scores the shadow against the state the wire just named, in
// server tics, then resyncs it.
static void ghost_ShadowScore(unsigned int id, FState * pWire, int wireTics, int gapTics)
{
	if (g_shadow == NULL)
		return;
	GhostShadow & sh = g_shadow[id];

	if (pWire == NULL)
	{
		++g_lcNoIndex;
		sh.valid = false;
		return;
	}

	// Bucket by the entity's own update gap (ComputeShadowBucket).
	const unsigned int b = ComputeShadowBucket(gapTics);

	if (sh.valid == false)
	{
		sh.state = pWire;
		sh.tics = wireTics;
		sh.valid = true;
		return;					// first sighting: nothing to predict from
	}

	// From the previous record by the server tics between the captures.
	ghost_ShadowAdvance(sh, gapTics);

	// Exact, behind, ahead or off-chain, each walk bounded (ComputeShadowVerdict).
	++g_lcBucket[b][ComputeShadowVerdict(sh.state, pWire, ghost_NextState)];

	sh.state = pWire;
	sh.tics = wireTics;
}

// [Kaori-Chani] Spawner states an advance held back for a jump its record had already made, and
// the early test's runs and time, for the [snap] mirror spawns line.
static unsigned int g_msAfterJump = 0, g_msEarlyTests = 0;
static QWORD g_msEarlyRaw = 0;

// [Kaori-Chani] Whether the record waiting to be set is a jump: today's later verdict, taken
// before the advance with every reach widened by the tics it owes (ComputeMsEarlyBudget).
static bool ms_EarlyJump(const MsRing* pRing, AActor* pActor, FState* pWire, unsigned int age,
	int owed, int& earlyCase)
{
	if ((pRing == NULL) || (pActor->state == NULL))
		return false;
	const tictime_raw_t start = TIC_GetRawCounter();
	g_msDrawMemoN = 0;
	const int budget = ComputeMsEarlyBudget((int)age, owed);
	bool bResyncs = false, bReach = false;
	if (pWire != NULL)
	{
		const int longest = zx::subtic::ComputeLongestStay(pWire->Tics, pWire->TicRange, pWire->TicFrac);
		bResyncs = ComputeMsResync(*pRing, (const FState*)pWire, longest, gametic - (int)age);
		bReach = (pActor->state == pWire)
			|| ms_Reaches(pActor->state, pActor->tics, pWire, budget, pActor, pActor);
		for (unsigned int k = 0; (k < pRing->count) && (bReach == false); ++k)
		{
			const FState* pFrom = pRing->e[(pRing->head + SNAP_MS_RING - k) % SNAP_MS_RING].state;
			bReach = (pFrom == pWire) || ms_Reaches(pFrom, pFrom->Tics, pWire, budget, pActor, pActor);
		}
	}
	const bool bRests = ghost_RestsAhead(pActor, pWire);
	const bool bSpawns = ComputeMsAdvanceSpawns(true, pWire != NULL,
		ComputeMsEarlySeeded(pRing->bSeed, pRing->bFresh), bRests, bResyncs, bReach);
	if (fua_csnap_missileprobe)
	{
		earlyCase = ComputeProbeEarlyCase(bSpawns, pWire != NULL, pRing->bFresh, bRests, bResyncs,
			bReach);
	}
	++g_msEarlyTests;
	g_msEarlyRaw += (QWORD)(TIC_GetRawCounter() - start);
	return bSpawns == false;
}

// [Kaori-Chani] Moves a mirror to x, y, z, linked again, as the frame's own move relinks it.
static void ms_PlaceAt(AActor* pActor, fixed_t x, fixed_t y, fixed_t z)
{
	pActor->UnlinkFromWorld();
	pActor->x = x;
	pActor->y = y;
	pActor->z = z;
	pActor->LinkToWorld();
}

// [Kaori-Chani] The mirror that runs its last frames, and whether its id is another actor's now, as
// it then stands where it is and has no path to read.
static const AActor* g_msLast = NULL;
static bool g_msLastReplaced = false;

// [Kaori-Chani] Where a mirror's recorded path had it on a step's server tic, the record a tic on
// as an entry is dated a tic before its record's, false with no ghost to read (c44d16).
static bool ms_PathAt(const AActor* pActor, int stepTic, fixed_t* pAt)
{
	const unsigned int* const pId = ms_DrawId(pActor);
	const bool bLast = (g_msLast == pActor);
	if ((pId == NULL) || (bLast && g_msLastReplaced))
		return false;
	// [Kaori-Chani] On a tic of its flight along that, from the muzzle, which no record tells of.
	const GhostFlightAt* const pFlight = ghost_FlightOf(*pId, pActor);
	const int flown = (pFlight != NULL) ? stepTic + 1 - pFlight->told.origin : 0;
	if ((pFlight != NULL) && (flown <= pFlight->told.tics))
	{
		for (int a = 0; a < 3; ++a)
			pAt[a] = (fixed_t)ComputeFlightAt((double)pFlight->told.muzzle[a],
				(double)pFlight->told.told[a], flown, pFlight->told.tics);
		return true;
	}
	return GhostPathAt(*pId, stepTic + 1, pAt[0], pAt[1], pAt[2], bLast);
}

static bool ms_SpawnAt(AActor* pActor, unsigned int id, FState* pState, int tic, unsigned int owed,
	bool bAlone)
{
	// [Kaori-Chani] The server tic this step ran on, for a synced A_Jump the mirror reaches.
	AActor* const pWas = g_msDrawFor;
	const int wasTic = g_msDrawTic;
	const unsigned int wasId = g_msDrawId;
	g_msDrawFor = pActor;
	g_msDrawTic = tic;
	g_msDrawId = id;
	// [Kaori-Chani] A step runs where the recorded path had the mirror on its tic, whatever
	// frame runs it, a spawn replay's, a walk's or a catch-up's (c44d16).
	const fixed_t here[3] = { pActor->x, pActor->y, pActor->z };
	fixed_t at[3];
	// [Kaori-Chani] Moved only for a step that runs an action and off the path, as a relink is
	// not free and a still mirror reads no place.
	const bool bRuns = ms_RunsAhead(pState, pActor);
	const bool bTimed = bRuns && ghost_RunTimeStart();
	const bool bOnPath = bRuns && ms_PathAt(pActor, tic, at);
	const bool bPlaced = bOnPath
		&& ((at[0] != here[0]) || (at[1] != here[1]) || (at[2] != here[2]));
	if (bPlaced)
		ms_PlaceAt(pActor, at[0], at[1], at[2]);
	const bool bAlive = ms_SetStateSpawning(pActor, pState, owed, bOnPath, bAlone);
	g_msDrawFor = pWas;
	g_msDrawTic = wasTic;
	g_msDrawId = wasId;
	if (bAlive && bPlaced)
		ms_PlaceAt(pActor, here[0], here[1], here[2]);
	ghost_RunTimeEnd(bTimed);
	return bAlive;
}

// [MGOOOOOO] The states told of the actors that ended on one server tic, as one told again, in the same message or another, is another lap's.
struct MsEndTold
{
	unsigned int	id;
	const FState*	state;
};
static TArray<MsEndTold>	g_msEndTold;
static int					g_msEndToldTic = 0;

// [MGOOOOOO] How often a state was told before.
static int ms_ToldBefore(unsigned int id, const FState* pState, int tic)
{
	if (g_msEndToldTic != tic)
		g_msEndTold.Clear();
	g_msEndToldTic = tic;
	int before = 0;
	for (unsigned int k = 0; k < g_msEndTold.Size(); ++k)
		before += ((g_msEndTold[k].id == id) && (g_msEndTold[k].state == pState)) ? 1 : 0;
	const MsEndTold told = { id, pState };
	g_msEndTold.Push(told);
	return before;
}

// [MGOOOOOO] The runs that have pState's on server tic `tic` already, the mirror's own or those from before its ring started over, NULL for neither.
static SnapMsRing<const FState*>* ms_RanIn(MsRing& ring, const FState* pState, int tic, int slack)
{
	if (ComputeMsRunOnce(ring, ring.replay, pState, tic, slack) == false)
		return &ring;
	SnapMsReplay<const FState*> none;
	none.next = none.count = 0;
	return ((ring.kept.count != 0) && (ComputeMsRunOnce(ring.kept, none, pState, tic, slack) == false)) ? &ring.kept : NULL;
}

void zx::netsnapshot::TakeEnded(unsigned int netID, const PClass* pType, WORD stamp, const fixed_t* at, bool bStill,
	const TArray<ServerCommands::EndedState>& states)
{
	if ((gamestate != GS_LEVEL) || (pType == NULL))
		return;
	const auto ofType = [pType](AActor* p) { return ((p != NULL) && (p->GetClass() == pType)) ? p : (AActor*)NULL; };
	AActor* const pCopy = ofType((netID != 0) ? g_ActorNetIDList.findPointerByID((unsigned short)netID) : NULL);
	AActor* const pMirror = ofType((netID != 0) ? MirrorForNetID(netID, false) : NULL);
	const bool bHidden = (pCopy != NULL) && ((pCopy->STFlags & STFL_SNAPGHOSTHIDDEN) != 0);
	const bool bStandIn = (pCopy == NULL) && (pMirror == NULL);
	AActor* const pActor = (pCopy != NULL) ? pCopy : (pMirror != NULL) ? pMirror : ghost_SpawnUncounted(pType, at[0], at[1], at[2]);
	if (pActor == NULL)
		return;
	if (bStandIn)
		pActor->NetworkFlags |= NETFL_MIRROR;
	const int tic = ComputeDetourTic((int)NewestGameTic(), stamp);
	MsRing* const pRing = (pMirror != NULL) ? ms_RingOf(netID) : NULL;
	const bool bRing = (pRing != NULL) && (pRing->type == pType);
	// [MGOOOOOO] Its walk stops there too, however late its last record comes.
	if (bRing)
		pRing->overTic = tic;
	const fixed_t here[3] = { pActor->x, pActor->y, pActor->z };
	const angle_t angle = pActor->angle;
	const fixed_t vel[3] = { pActor->velx, pActor->vely, pActor->velz };
	ms_PlaceAt(pActor, at[0], at[1], at[2]);
	if (bStill)
		pActor->velx = pActor->vely = pActor->velz = 0;
	for (unsigned int k = 0; (k < states.Size()) && ((pActor->ObjectFlags & OF_EuthanizeMe) == 0); ++k)
	{
		FState* const pState = StateFromQState(pType, (WORD)states[k].state);
		if (IsSpawnerState(pState) == false)
			continue;
		// [MGOOOOOO] Not one the mirror was at already, or a copy still running its own states.
		const int before = (netID != 0) ? ms_ToldBefore(netID, pState, tic) : 0;
		// [MGOOOOOO] Nor another lap, but one of parts of a tic, which the mirror went as well.
		if ((before > 0) && bRing && (ComputeMsRunsOn(*pRing, (const FState*)pState, tic) + ComputeMsRunsOn(pRing->kept, (const FState*)pState, tic) > before))
			continue;
		if ((netID != 0) && (before == 0))
		{
			if ((bHidden == false) && ms_CopyRan(netID, pState))
				continue;
			if (SnapMsRing<const FState*>* const pRan = bRing ? ms_RanIn(*pRing, pState, tic, ComputeMsRunSlack(ms_Shortest(pState, pActor))) : NULL)
			{
				ComputeMsMarkTold(*pRan, (const FState*)pState);
				continue;
			}
		}
		pActor->angle = states[k].angle;
		// [MGOOOOOO] A copy works out any parameter, and a mirror or a stand-in what a mirror may.
		if (pCopy != NULL)
			ms_CallState(pActor, pState);
		else if (ms_ParamsSafe(pState))
			ms_SetStateSpawning(pActor, pState, 0, true, true);
		else
			continue;
		// [MGOOOOOO] In its mirror's ring too, or its walk would run it again where the leave is late.
		if (bRing)
			ComputeMsPushTold(*pRing, (const FState*)pState, gametic, tic);
	}
	if (pActor->ObjectFlags & OF_EuthanizeMe)
		return;
	if (bStandIn)
	{
		pActor->Destroy();
		return;
	}
	ms_PlaceAt(pActor, here[0], here[1], here[2]);
	pActor->angle = angle;
	pActor->velx = vel[0];
	pActor->vely = vel[1];
	pActor->velz = vel[2];
	// [MGOOOOOO] A copy no mirror came for ends here, as no leave will end it.
	if ((pCopy != NULL) && (pMirror == NULL) && (bHidden == false))
		pCopy->HideOrDestroyIfSafe();
}

// [Kaori-Chani] A mirror's end: the chain the server ran before it destroyed its actor, from pHead
// (NULL for none) to its Stop where the actor ended, once an occupant; the mirror looks as it did.
static void ghost_RunEnd(unsigned int id, AActor* pActor, FState* pHead, const SnapGhostPose& pose)
{
	pActor->tics = -1;
	g_mirrorSyncedState[id] = pose.stateIdx;
	unsigned int gen = 0;
	GhostGeneration(id, gen);
	const unsigned int* const pRan = g_endsRan.CheckKey(id);
	if (ComputeEndRuns(false, pRan != NULL, (pRan != NULL) ? *pRan : 0, gen) == false)
		return;
	g_endsRan[id] = gen;
	if (pHead == NULL)
		return;
	if (MsRing* const pRing = ms_RingOf(id))
	{
		ComputeMsForgetTold(*pRing);
		ComputeMsForgetTold(pRing->kept);
	}
	FState* const pWas = pActor->state;
	const int sprite = pActor->sprite;
	const BYTE frame = pActor->frame;
	const ActorRenderFlags look = pActor->renderflags;
	const fixed_t here[3] = { pActor->x, pActor->y, pActor->z };
	fixed_t at[3] = { here[0], here[1], here[2] };
	if (GhostPathAt(id, NewestGameTic(), at[0], at[1], at[2]))
		ms_PlaceAt(pActor, at[0], at[1], at[2]);
	AActor* const pDrawWas = g_msDrawFor;
	const int drawTicWas = g_msDrawTic;
	const unsigned int drawIdWas = g_msDrawId;
	g_msDrawFor = pActor;
	g_msDrawTic = NewestGameTic() - (int)pose.appearAgeTics - 1;
	g_msDrawId = id;
	g_msEnding = pActor;
	g_msEndOver = false;
	g_msTurnsTold = GhostEndTurns(id, g_msTurns);
	// [Kaori-Chani] A mirror that stood in the state before, or was in this one on its tic, runs
	// its last frames as old as they are; a Death it only now sees begin is as new as the run.
	const MsRing* const pRing = ms_RingOf(id);
	const bool bWent = (pRing != NULL) && (pRing->type == pActor->GetClass())
		&& (ComputeMsRanClock(*pRing, pHead) >= g_msDrawTic);
	// [MGOOOOOO] As does any mirror of one whose way began in an earlier tic.
	const unsigned int span = GhostEndSpan(id);
	const bool bLasted = bWent || (span > 0) || ((pWas != NULL) && (pWas->GetNextState() == pHead));
	// [Kaori-Chani] And where it was then, but for a missile, which stopped where it died.
	// [MGOOOOOO] Not one whose way began in an earlier tic, as that may have flown on.
	const bool bPlaced = bLasted && ((span > 0) || ((pActor->GetDefault()->flags & MF_MISSILE) == 0));
	// [Kaori-Chani] A chain that rests goes on from there on the tic it did on the server, as does
	// one held where the mirror's own jump was left to its turn.
	// [MGOOOOOO] But for its last tic where the server tells that one's frames by themselves (TakeEnded).
	const int until = (span & SNAP_END_APART) ? g_msDrawTic + ComputeSpanTics(span) : INT_MAX;
	FState* p = pHead;
	const bool bTimed = ghost_RunTimeStart();
	for (int step = 0; (step < SNAP_DETOUR_WALK) && (p != NULL) && (g_msDrawTic < until); ++step)
	{
		if (bPlaced && ms_PathAt(pActor, g_msDrawTic, at))
			ms_PlaceAt(pActor, at[0], at[1], at[2]);
		p = ms_SetStateSpawning(pActor, p, bLasted ? ms_Owed(g_msDrawTic) : 0, true)
			? pActor->state->GetNextState() : NULL;
		g_msDrawTic += (p != NULL) ? MAX<int>(pActor->tics, 0) : 0;
	}
	ghost_RunTimeEnd(bTimed);
	g_msEnding = NULL;
	g_msDrawFor = pDrawWas;
	g_msDrawTic = drawTicWas;
	g_msDrawId = drawIdWas;
	if (pActor->ObjectFlags & OF_EuthanizeMe)
		return;
	ms_PlaceAt(pActor, here[0], here[1], here[2]);
	pActor->state = pWas;
	pActor->tics = -1;
	pActor->sprite = sprite;
	pActor->frame = frame;
	pActor->renderflags = look;
}

// [Kaori-Chani] Whether any tic past `from` to `to` may be one a freezer held this mirror on.
static bool ghost_FreezeOver(const AActor* pActor, int from, int to)
{
	if ((ComputeFreezeCount(g_walkFreeze, from, to) == 0)
		&& (ComputeFreezeCount(ClientFreeze(), from, to) == 0))
		return false;
	const unsigned int* const pId = g_mirrorIdOf.CheckKey(pActor);
	return (pId == NULL) || (ghost_ClassFreezeExempt(*pId, pActor->GetClass()) == false);
}

// [Doruk-Aksoy] The server tics from one to another less those a freezer held this mirror, `from` past `to` as they stand.
static int ms_TicsApart(const AActor* pActor, int from, int to)
{
	return ((from < to) && ghost_FreezeOver(pActor, from, to))
		? to - from - ComputeFreezeCount(ClientFreeze(), from, to) : to - from;
}

static int ghost_AdvanceAnim(AActor* pActor, int tics, MsRing* pRing, bool bHold, int confirmed,
	int floorTic)
{
	// [Kaori-Chani] The draws' clock moves with the animation, each step's tic counted from it.
	// [Kaori-Chani] With no ring, a set's steps count from its entry, and a frame's end at the
	// mirrors' clock.
	const int clock = (pRing != NULL) ? pRing->clockTic
		: ((g_msDrawFor == pActor) ? g_msDrawTic : g_mirrorClock - tics);
	const bool bFreeze = ghost_FreezeOver(pActor, clock, clock + tics);
	// [Kaori-Chani] A set held for the clock goes on as an advance starts at or past its tic.
	const unsigned int* const pUvId = ((pRing != NULL) && (g_uvMirrors.CountUsed() != 0))
		? g_mirrorIdOf.CheckKey(pActor) : NULL;
	if (pUvId != NULL)
		ghost_UvReach(pActor, *pUvId, clock);
	if (pRing != NULL)
		pRing->clockTic += tics;

	for (int i = 0; i < tics; ++i)
	{
		// [Kaori-Chani] A tic a freezer held moves the clock and not the state.
		if (bFreeze && (clock + i + 1 > floorTic)
			&& ComputeFreezeStep(g_walkFreeze, ClientFreeze(), clock + i + 1))
			continue;
		// [Doruk-Aksoy] Negative tics is an infinite-duration state, and zero only a Spawn()'s zero-tic first frame, which the record moves the mirror off (ComputeMirrorAgrees).
		if (pActor->tics <= 0)
			return 0;

		if (--pActor->tics > 0)
			continue;
		++g_walkSteps;

		FState* pNext = (pActor->state != NULL) ? pActor->state->GetNextState() : NULL;
		if (pNext == NULL)
		{
			// The sequence's end, where a mirror holds its last frame.
			pActor->tics = -1;
			return 0;
		}

		// [Doruk-Aksoy] A death the server's run never leaves holds the frame for the record where A_Die can kill the actor, as a lost datagram's death comes late and the walk past it draws what the server never did (netjumpdraw's kill lanes).
		if (ComputeMsCouldDie((pActor->flags & MF_SHOOTABLE) != 0, (pActor->flags6 & MF6_VULNERABLE) != 0, pActor->health, (pActor->flags4 & MF4_SPECTRAL) != 0)
			&& ComputeMsDiesBefore((const FState*)pActor->state, (const FState*)pNext, MsDieOps()))
		{
			pActor->tics = -1;
			return 0;
		}

		// A chain that dead-ends holds the current frame.
		// [Kaori-Chani] What it would run waits for the leave (ms_RunLast).
		if (ghost_StateChainDeadEnds(pActor, pNext))
		{
			if (pRing != NULL)
			{
				pRing->stopState = pActor->state;
				pRing->stopTic = clock + i + 1;
			}
			pActor->tics = -1;
			return 0;
		}

		if (pRing == NULL)
		{
			if (pActor->SetState(pNext, true) == false)
				return 0;
			continue;
		}
		// [Kaori-Chani] The early test holds only a step past the tic the record confirms, as the
		// server ran those up to it (c44d7).
		const bool bHeld = ComputeMsStepHeld(bHold, clock + i + 1, confirmed);
		// [Kaori-Chani] An action a mirror runs waits on the frame before until a snapshot confirms
		// its tic (A14), the clock standing where the walk stopped.
		if ((bHeld == false) && (clock + i + 1 > confirmed) && ms_RunsAhead(pNext, pActor))
		{
			pActor->tics = 1;
			pRing->clockTic = clock + i;
			return tics - i;
		}
		// Entered at this step of the advance.
		const int behind = g_msFresh ? 0 : tics - 1 - i;
		const unsigned int owed = g_msFresh ? 0 : ms_Owed(clock + i + 1);
		// [Kaori-Chani] Ahead of a jump the server made, the states change and spawn nothing.
		if (bHeld)
		{
			// [Kaori-Chani] Unasked, its states leave a resync's replay behind, which ends here.
			ComputeMsReplayFrom(*pRing, -1, pRing->replay);
			const FState* p = pNext;
			for (unsigned int n = 0; (n < SNAP_MS_RING) && (p != NULL); ++n, p = p->GetNextState())
			{
				if (IsSpawnerState(p))
					++g_msAfterJump;
				if (p->IsTimed())
					break;
			}
		}
		// [Doruk-Aksoy] A held step's states change and spawn nothing; any other runs on its tic (ms_SpawnAt).
		const zx::subtic::PassedReport passed(pActor);
		const bool bAlive = bHeld ? pActor->SetState(pNext, true)
			: ms_SpawnAt(pActor, pRing->id, pNext, clock + i + 1, owed);
		if (bAlive == false)
			return 0;
		ms_PushChain(*pRing, pNext, pActor->state, gametic - behind, clock + i + 1,
			ComputeMsStepRan(bHeld, pRing->overTic, clock + i + 1), &passed.List());
	}
	return 0;
}

static void ms_RunLeft(MsRing& ring, AActor* pActor, FState* pFirst, const FState* pTo,
	int entryTic, bool bOwn);
static bool ms_SpawnRunsOwn(const AActor* pActor);

// [Kaori-Chani] The tics of a stall too long to make up: the state and the ring's clock go through
// them as the server's did, past a freeze too, with no effects, as those are long over (A13).
// [Kaori-Chani] But for the frames it left for good, up to pTold where a record tells one entered
// on toldTic, which run late rather than never (ms_RunLeft).
static void ghost_WalkPast(unsigned int id, AActor* pActor, MsRing* pRing, int pastTics,
	int& animTics, const FState* pTold, int toldTic)
{
	// [Kaori-Chani] One held still walks on from its record once it is released (ghost_HoldStep).
	if ((pRing != NULL) && (g_wasHeld[id] != 0))
		pRing->clockTic += pastTics;
	else if (pRing != NULL)
	{
		FState* const pNext = ((pActor->state != NULL) && (pActor->tics > 0))
			? pActor->state->GetNextState() : NULL;
		ghost_AdvanceAnim(pActor, pastTics, pRing, true, INT_MIN);
		const bool bWalked = (pRing->count > 0) && (pRing->e[pRing->head].state == pActor->state);
		ms_RunLeft(*pRing, pActor, pNext, (pTold != NULL) ? pTold : pActor->state,
			(pTold != NULL) ? toldTic : (bWalked ? pRing->e[pRing->head].clock : pRing->clockTic),
			true);
	}
	// [Kaori-Chani] With no ring there are no effects to leave out.
	else
		animTics += pastTics;
}

namespace {
// [Kaori-Chani] The engine's states for ComputeLastLeft, a mirror's.
struct MsLastOps
{
	AActor* pActor;
	mutable LastWay way;
	// [Doruk-Aksoy] features/subtic: each stay in turn from the mirror's own carry, as the server's SetState timed them.
	mutable zx::subtic::FrameWalk walk;
	FState* next(FState* p) const { return p->GetNextState(); }
	int tics(const FState* p) const { return walk.Rests(p); }
	bool passes(FState* p, int at, FState*& pOn) const { return way.Passes(p, pActor, at, pOn); }
};
}

// [Kaori-Chani] The tic a mirror leaves its state on, `tics` more from `clock`, past those a
// freezer holds it on.
static int ms_LeavesOn(const AActor* pActor, int clock, int tics)
{
	const int newest = NewestGameTic();
	if (ghost_FreezeOver(pActor, clock, newest) == false)
		return clock + tics;
	int at = clock;
	while (tics > 0)
	{
		++at;
		if ((at > newest) || (ComputeFreezeStep(g_walkFreeze, ClientFreeze(), at) == false))
			--tics;
	}
	return at;
}

static void ms_RecordSet(MsRing* pRing, AActor* pActor, FState* pState, bool bNamed, bool bHard,
	WORD wantSprite, BYTE wantFrame, BYTE wireTics, unsigned int ageTics, unsigned int toldTics,
	int route);

// [MGOOOOOO] Whether a leaving mirror's actor was held still to its end (features/actor-hold), by the last flag words and death told of it, or by its last frame once its id is another's.
static bool ghost_LeftHeld(unsigned int id, bool bReplaced)
{
	const SnapFlagWords* const pWords = bReplaced ? NULL : GhostFlagWords(id);
	return (pWords != NULL) ? GhostHeld(id, (pWords->w[SNAPFW_FUAFLAGS] & FUAF_HELD) != 0) : (g_wasHeld[id] != 0);
}

// [MGOOOOOO] Notes a told look a mirror puts on in the record's state, qstate.
static void ghost_NoteWorn(unsigned int id, const AActor* pActor, const LookKeeps& parts, BYTE how, WORD qstate, bool bNew)
{
	SnapWornLook& worn = g_worn[id];
	const SnapGhostSprite& told = g_ghostSprite[id];
	const bool bHeld = GhostHeld(id, (pActor->fua_flags & FUAF_HELD) != 0);
	if (bNew || (g_toldWorn[id] != how))
		worn = { (WORD)(parts.sprite ? told.sprite : 0xFFFF), (BYTE)(parts.frame ? told.frame : 0xFF), bHeld, qstate, 0 };
	if (bHeld)
		worn.heldTic = (WORD)NewestGameTic();
	g_toldWorn[id] = how;
}

// [MGOOOOOO] Takes a look told no more off a mirror, which may have walked on in it since: the parts it still shows are those of the state it was worn in, or of the states since by ghost_StepLook.
static void ghost_TakeOff(unsigned int id, AActor* pActor)
{
	const SnapWornLook& worn = g_worn[id];
	const FState* pAt = ghost_StateFromIndex(pActor, worn.state);
	g_toldWorn[id] = SNAP_WORN_NOT;
	if (pActor->state == NULL)
		return;
	if (pAt == NULL)
		pAt = pActor->state;
	// [MGOOOOOO] One whose own sprite is back in a state that keeps its frame shows the one it is written with, or it would have been told another.
	LookKeeps keeps = StateKeeps(pAt);
	keeps.frame = keeps.frame && keeps.sprite;
	StateLook look = ComputeShownLook({ (WORD)pAt->sprite, (BYTE)pAt->GetFrame() }, keeps,
		{ (WORD)pActor->sprite, (BYTE)pActor->frame });
	if (pAt != pActor->state)
		look = ghost_StepLook(pActor, pAt, pActor->state, look);
	if (pActor->sprite == worn.sprite)
		pActor->sprite = look.sprite;
	if (pActor->frame == worn.frame)
		pActor->frame = look.frame;
}

// [MGOOOOOO] Whether a leaving mirror wears a look its actor ran its last frames without: one told no more, or one that came in a hold that was over since, which no word may tell once the actor is gone.
static bool ghost_LeftWorn(unsigned int id, bool bReplaced)
{
	const SnapWornLook& worn = g_worn[id];
	return (g_toldWorn[id] != SNAP_WORN_NOT) && (((bReplaced == false) && (g_ghostSprite[id].held == 0))
		|| (worn.bInHold && ((WORD)((WORD)NewestGameTic() - worn.heldTic) <= SNAP_LAST_WITHIN)));
}

// [Kaori-Chani] A leaving mirror takes a record that came since its last frame, which that frame's
// visit would have taken, with the way it tells, had its leave not come with it.
// [MGOOOOOO] And one that tells no other state walks on to the last tic its actor was there on, as that visit would have it.
static void ms_TakeLeftRecord(unsigned int id, AActor* pActor, MsRing* pRing)
{
	SnapGhostPose pose;
	if (SampleGhostLeft(id, NowMS(), pose) == false)
		return;
	const bool bEvent = (pose.eventSeq != g_mirrorEventSeq[id]);
	const bool bNew = bEvent || (pose.stateIdx != g_mirrorSyncedState[id]);
	const bool bEnds = RecordEnds(false, pose.misc);
	FState* const pWas = ghost_StateFromIndex(pActor, g_mirrorSyncedState[id]);
	FState* const pWire = ghost_StateFromIndex(pActor, pose.stateIdx);
	if (bNew)
	{
		g_mirrorEventSeq[id] = pose.eventSeq;
		g_mirrorSyncedState[id] = pose.stateIdx;
		pActor->velx = ComputeHeldVelocity(pActor->velx, pose.vx);
		pActor->vely = ComputeHeldVelocity(pActor->vely, pose.vy);
		pActor->velz = ComputeHeldVelocity(pActor->velz, pose.vz);
	}
	const int last = GhostLeftTic(id) - 2;
	ReadLeftGhost(id);
	if (bEnds)
		ghost_RunEnd(id, pActor, pWire, pose);
	// [MGOOOOOO] An event tells of its own state entered again, by a way the mirror may not know.
	else if (bNew && (pWire != NULL) && (bEvent || (pWire != pActor->state))
		&& (ghost_HoldsTerminal(pActor, pWas, pWire) == false))
		ms_RecordSet(pRing, pActor, pWire, true, false, pWire->sprite, pWire->GetFrame(),
			pose.tics, pose.appearAgeTics, pose.appearToldTics,
			(pWire != pActor->state) ? SNAPPROBE_ROUTE_RECORD : SNAPPROBE_ROUTE_EVENT);
	// [MGOOOOOO] But for a held one, which stood in its state to the end.
	else if ((g_wasHeld[id] == 0) && (ghost_LeftHeld(id, false) == false) && (last > pRing->clockTic)
		&& (ComputeMsRingRestarts(false, true, gametic - pRing->lastAnim, g_mirrorFrameTics, g_mirrorFrameBehind) == false))
		ghost_AdvanceAnim(pActor, last - pRing->clockTic, pRing, false, last);
	ReadLeftGhost(0);
}

// [Kaori-Chani] As an actor's plain leave comes, what its mirror's walk had left to its Stop, each
// frame once on its tic and where the actor was then: the server ran them and no record shows them.
// Below level 3 its hidden legacy copy runs its own.
static void ms_RunLast(unsigned int id, bool bReplaced)
{
	ghost_WakeRest(id);
	AActor* const pActor = g_mirror[id];
	MsRing* const pRing = ms_RingOf(id);
	if ((id <= MAXPLAYERS) || (pActor == NULL) || (pActor->state == NULL) || (pRing == NULL)
		|| (pRing->type != pActor->GetClass()) || (pRing->lastAnim == 0)
		|| ((g_hidLegacy != NULL) && g_hidLegacy[id]))
		return;
	// [Kaori-Chani] Its records are the new actor's once its id is.
	const bool bHeld = ghost_LeftHeld(id, bReplaced);
	if ((bHeld == false) && ghost_LeftWorn(id, bReplaced))
		ghost_TakeOff(id, pActor);
	if (bReplaced == false)
		ms_TakeLeftRecord(id, pActor, pRing);
	const unsigned int* const pRan = g_endsRan.CheckKey(id);
	if (ComputeEndRuns(false, pRan != NULL, (pRan != NULL) ? *pRan : 0, g_mirrorGen[id]) == false)
		return;
	const bool bStopped = (pActor->tics < 0);
	if (bStopped && (pRing->stopState != pActor->state))
		return;
	int from = bStopped ? pRing->stopTic : ms_LeavesOn(pActor, pRing->clockTic, pActor->tics);
	// [Kaori-Chani] By its last record where that told of this state and its stay, as one A_SetTics
	// set may have come with the walk past it.
	SnapGhostPose pose;
	const bool bTold = (bReplaced == false) && SampleGhostLeft(id, NowMS(), pose)
		&& (pose.tics != 255) && (ghost_StateFromIndex(pActor, pose.stateIdx) == pActor->state);
	if (bTold)
		from = ghost_FrozenLeaves(id, pActor, pose.appearToldTics, ComputeRecordLeaves(
			NewestGameTic() - (int)pose.appearAgeTics - 1, pose.tics, -1));
	// [Kaori-Chani] Untold, by the stay its frame sets, whose A_SetTics a mirror doesn't run.
	else if ((StateSetsStay(pActor->state) > 0) && (pRing->count > 0)
		&& (pRing->e[pRing->head].state == pActor->state))
		from = ms_LeavesOn(pActor, pRing->e[pRing->head].clock, StateSetsStay(pActor->state));
	const int newest = GhostLeftTic(id) - 1;
	TArray<FState*> path;
	TArray<int> at;
	// [Kaori-Chani] Its jumps go by the draws of the walk's own tics, a leave found late or not.
	const auto walk = [&]()
	{
		const MsLastOps ops = { pActor, LastWay(id, from),
			zx::subtic::FrameWalk(pActor, zx::subtic::FrameWalk::FromCarry) };
		path.Clear();
		at.Clear();
		return ComputeLastLeft(pActor->state, 0, 255, ops, [&](FState* p, int tic)
		{
			path.Push(p);
			at.Push(from + tic);
		});
	};
	// [MGOOOOOO] One held to its end ran out on its last tic if it did, however long before that its state was told.
	if (bHeld)
		from = newest;
	int left = walk();
	if (bHeld && (left > 0))
	{
		from = newest - left;
		left = walk();
	}
	// [Kaori-Chani] Untold, the walk's end is held against the frames heard since.
	// [MGOOOOOO] One removed while a script held it ran nothing more, which the server tells of (snap_CutNearStop), but not of an item picked up.
	const bool bItem = pActor->IsKindOf(RUNTIME_CLASS(AInventory));
	if (bHeld && (left >= 0) && (ComputeHeldRunsLast((bTold ? (int)pose.tics : MAX((int)pActor->tics, 0)) + left,
		SNAP_LAST_WITHIN, bItem == false, GhostUnheardBefore(GhostLeftTic(id))) == false))
		return;
	const int late = (bTold || bReplaced || bHeld || (left < 0)) ? 0
		: (GhostLastOver(id, from + left) - (from + left));
	const bool bRuns = (left >= 0)
		&& ComputeLastRuns(from + left, newest, bItem);
	if (fua_snap_debug_jumplog)
		Printf("[jumpdraw] mirror id %u gametic %d leaves newest %d told %d over %d late %d"
			" frames %u runs %d\n",
			id, gametic, newest, bTold ? 1 : 0, from + left, late, path.Size(), bRuns ? 1 : 0);
	if (bRuns == false)
		return;
	g_endsRan[id] = g_mirrorGen[id];
	g_msLast = pActor;
	g_msLastReplaced = bReplaced;
	const angle_t angle = pActor->angle;
	const fixed_t pitch = pActor->pitch;
	bool bAlive = true;
	int ranTic = INT_MIN;
	if (ghost_LeftWorn(id, bReplaced))
		ghost_TakeOff(id, pActor);
	StateLook look = { (WORD)pActor->sprite, (BYTE)pActor->frame };
	const FState* pLooks = pActor->state;
	g_msPathLook = &look;
	for (unsigned int k = 0; bAlive && (k < path.Size()); )
	{
		const int tic = ComputeLastTic(at[k] + late, newest);
		unsigned int end = k + 1;
		while ((end < path.Size()) && (ComputeLastTic(at[end] + late, newest) == tic))
			++end;
		// [MGOOOOOO] Each tic's from the angle its records tell, as the server took it to (snap_RunsMoved), not the one it was drawn at last.
		g_msRunTurns = ms_TurnToStart(pActor, id, tic, &path[k], end - k - 1, path[end - 1], true, ranTic);
		for (; bAlive && (k < end); ++k)
		{
			look = ghost_StepLook(pActor, pLooks, path[k], look);
			pLooks = path[k];
			bAlive = ms_SpawnAt(pActor, id, path[k], tic, ms_Owed(tic), true);
		}
		ranTic = tic;
	}
	g_msPathLook = NULL;
	g_msRunTurns = false;
	if (bAlive)
	{
		pActor->angle = angle;
		pActor->pitch = pitch;
	}
	g_msLast = NULL;
}

// [Kaori-Chani] Takes id's fresh record into its probe before the animation runs its spawners, a
// missile mirror's probe begun at its first frame.
static void probe_Record(unsigned int id, AActor* pActor, const SnapGhostPose& pose)
{
	GhostProbe* pP = g_probes.CheckKey(id);
	if ((pP != NULL) && (pP->pMirror != pActor))
	{
		probe_Judge(id, *pP);
		g_probes.Remove(id);
		pP = NULL;
	}
	if (pP == NULL)
	{
		if (((pActor->flags & MF_MISSILE) == 0)
			&& ((pActor->GetDefault()->flags & MF_MISSILE) == 0))
			return;
		GhostProbe fresh;
		fresh.pMirror = pActor;
		fresh.pType = pActor->GetClass();
		fresh.bMissile = (pActor->flags & MF_MISSILE) != 0;
		fresh.bDone = false;
		fresh.nDrawn = 0;
		fresh.t.bornClientTic = gametic;
		g_probes[id] = fresh;
		pP = g_probes.CheckKey(id);
	}
	if (pP->bDone)
		return;
	// [Kaori-Chani] The flags group's MF_MISSILE clear, which ghost_TakeFlags has just taken.
	const bool bMissile = (pActor->flags & MF_MISSILE) != 0;
	if (pP->bMissile && (bMissile == false))
		ComputeProbeMissileClear(pP->t, pose.serverTic);
	pP->bMissile = bMissile;
	SnapGhostDebug dbg;
	if ((GhostDebug(id, dbg) == false) || (dbg.nextTic == pP->t.lastTic))
		return;
	const AActor* const pDef = pActor->GetDefault();
	SnapProbeRecord r;
	r.tic = dbg.nextTic;
	r.clientTic = gametic;
	r.v[0] = dbg.velX;
	r.v[1] = dbg.velY;
	r.v[2] = dbg.velZ;
	r.gravBits = IsGravBallistic(dbg.misc);
	r.straightBits = IsSuppressible(dbg.misc);
	r.classNoGravity = (pDef->flags & MF_NOGRAVITY) != 0;
	r.lawG = r.gravBits ? LawGravity(pActor->GetClass(), P_PointInSector(dbg.x, dbg.y)) : 0.0;
	r.offClassGravity = (pActor->gravity != pDef->gravity);
	r.inDeath = probe_InDeath(pActor, ghost_StateFromIndex(pActor, pose.stateIdx));
	r.drawnOff = 0;
	r.hasDrawnOff = ComputeProbeDrawnOff(pP->drawn, pP->nDrawn, r.tic, dbg.x, dbg.y, dbg.z,
		r.drawnOff);
	const bool bWasOff = pP->t.offCounted;
	const bool bWasLaw = pP->t.lawCounted;
	if (ComputeProbeRecord(pP->t, r, g_probeTot) & SNAPPROBE_TURNED)
		ghost_CountClass(g_probeTurnByClass, pP->pType);
	if (pP->t.offCounted && (bWasOff == false))
		ghost_CountClass(g_probeOffByClass, pP->pType);
	if (pP->t.lawCounted && (bWasLaw == false))
		ghost_CountClass(g_probeLawByClass, pP->pType);
}

// [Kaori-Chani] Keeps where id's mirror was drawn and the server tic it stood for, for the next
// record to be read against.
static void probe_Drawn(unsigned int id, const AActor* pActor, const SnapGhostPose& pose)
{
	GhostProbe* const pP = g_probes.CheckKey(id);
	if ((pP == NULL) || (pP->pMirror != pActor) || pP->bDone)
		return;
	SnapProbeDrawn d;
	d.tic = (double)pose.serverTic + ((double)pose.ageMS * TICRATE / 1000.0);
	d.x = pActor->x;
	d.y = pActor->y;
	d.z = pActor->z;
	ComputeProbeDrawnKeep(pP->drawn, pP->nDrawn, d);
}

// [Kaori-Chani] The probe's name for an ms_Classify verdict.
static int probe_Verdict(int verdict)
{
	switch (verdict)
	{
	case MS_JUMP:		return SNAPPROBE_V_JUMP;
	case MS_RESYNC:		return SNAPPROBE_V_RESYNC;
	case MS_BEHIND:		return SNAPPROBE_V_BEHIND;
	case MS_UNDECIDED:	return SNAPPROBE_V_UNDECIDED;
	default:			return SNAPPROBE_V_SEED;
	}
}

// [Kaori-Chani] Notes a Death state set on a probed mirror, by its route and its verdict.
static void probe_DeathSet(const AActor* pActor, const FState* pState, int route, int verdict)
{
	const unsigned int* const pId = g_mirrorIdOf.CheckKey(pActor);
	GhostProbe* const pP = (pId != NULL) ? g_probes.CheckKey(*pId) : NULL;
	if ((pP != NULL) && (pP->pMirror == pActor) && probe_InDeath(pActor, pState))
		ComputeProbeDeathSet(pP->t, route, verdict);
}

// [Kaori-Chani] The early test's case for id's probe, taken at the first frame its record names
// Death.
static void probe_Early(unsigned int id, const AActor* pActor, const FState* pWire, int earlyCase)
{
	GhostProbe* const pP = g_probes.CheckKey(id);
	if ((pP != NULL) && (pP->pMirror == pActor) && (pP->bDone == false)
		&& probe_InDeath(pActor, pWire))
		ComputeProbeEarly(pP->t, earlyCase);
}

// [Kaori-Chani] The probe's lines for the window, each settled stop judged first; they print
// whatever fua_snap_stats says, since the probe was asked for.
static void probe_Report()
{
	if (fua_csnap_missileprobe == false)
	{
		if (g_probes.CountUsed() > 0)
			probe_Clear();
		return;
	}
	TMapIterator<unsigned int, GhostProbe> it(g_probes);
	TMap<unsigned int, GhostProbe>::Pair* pPair;
	while (it.NextPair(pPair))
		if (ComputeProbeSettled(pPair->Value.t, gametic))
			probe_Judge(pPair->Key, pPair->Value);
	char text[1024];
	ComputeProbeStopsText(g_probeTot, ghost_TopClasses(g_probeLateByClass).GetChars(), text,
		sizeof(text));
	Printf("%s\n", text);
	for (unsigned int i = 0; i < g_probeStopLines.Size(); ++i)
		Printf("%s\n", g_probeStopLines[i].GetChars());
	ComputeProbeGravityText(g_probeTot, ghost_TopClasses(g_probeOffByClass).GetChars(),
		ghost_TopClasses(g_probeLawByClass).GetChars(), text, sizeof(text));
	Printf("%s\n", text);
	ComputeProbeSeekersText(g_probeTot, ghost_TopClasses(g_probeTurnByClass).GetChars(), text,
		sizeof(text));
	Printf("%s\n", text);
	g_probeTot = SnapProbeTotals();
	g_probeStopLines.Clear();
}

// [Kaori-Chani] Whether pEntry's default chain lands on pNamed through zero-tic states alone.
// [Doruk-Aksoy] features/subtic: walked by real time, from where walk starts (a spawn's carry is none).
static bool ms_LandsOn(const FState* pEntry, const FState* pNamed, zx::subtic::FrameWalk walk)
{
	SnapMsEntryStep step = SNAP_MS_STEP_PASSES;
	for (int n = 0; (pEntry != NULL) && (step == SNAP_MS_STEP_PASSES); ++n)
	{
		step = ComputeMsEntryStep(pEntry == pNamed, walk.Passes(pEntry) == false, n);
		pEntry = pEntry->GetNextState();
	}
	return step == SNAP_MS_STEP_LANDS;
}

// [Kaori-Chani] The death entry the server's explosion took, told for the mirror's id, else NULL.
static FState* ms_ToldEntry(AActor* pActor)
{
	const unsigned int * pId = g_mirrorIdOf.CheckKey(pActor);
	if ((pId == NULL) || (*pId >= SNAP_MAXID) || (g_mirrorDeathEntry == NULL))
		return NULL;
	FName burrowEnd[] = { NAME_Burrow, NAME_DeadEnd };
	switch (g_mirrorDeathEntry[*pId])
	{
	case SNAPDEATH_EXTREME:		return pActor->FindState(NAME_Death, NAME_Extreme);
	case SNAPDEATH_CRASH:		return pActor->FindState(NAME_Crash);
	case SNAPDEATH_BURROWEND:	return pActor->FindState(2, burrowEnd, true);
	default:					return NULL;
	}
}

static FState* ms_WireHead(const AActor* pActor, int& entryTic);

// [Doruk-Aksoy] The states a dying mirror's Death passed before its last branch as the wire told them, into `out`, and that branch's first; NULL and none where no way is told.
static FState* ms_WirePath(const AActor* pActor, FState** out, unsigned int& n, int& entryTic)
{
	n = 0;
	const unsigned int* const pId = g_mirrorIdOf.CheckKey(pActor);
	WORD idx = SNAP_STATE_UNKNOWN;
	unsigned int turns = 0;
	if ((pId == NULL) || (GhostWayTurns(*pId, turns) == false)
		|| (GhostHeadEntry(*pId, idx, entryTic) == false))
		return NULL;
	SnapTurnOps ops;
	ops.pType = pActor->GetClass();
	FState* const pLast = ComputeWayWalk(ghost_StateFromIndex(pActor, idx), turns, ops, out,
		SNAP_DEATH_WALK, n);
	n = (pLast != NULL) ? n : 0;
	return pLast;
}

// [Kaori-Chani] Runs the frames the server passed on server tic `tic`, each alone, false where one
// ended the mirror.
// [MGOOOOOO] The wire has the angle the run of pLast, set after them, ended at, so where they are the whole way there (bWhole) they go from the one that leads to it and take their turns, the mirror then turned back.
static bool ms_RunPath(MsRing& ring, AActor* pActor, const FState* const* path, int n,
	const FState* pLast, bool bWhole, int tic, unsigned int ageTics)
{
	if (n <= 0)
		return true;
	const angle_t angle = pActor->angle;
	const fixed_t pitch = pActor->pitch;
	bool bAlive = true;
	g_msRunTurns = bWhole && ms_TurnToStart(pActor, ring.id, tic, path, (unsigned int)n,
		const_cast<FState*>(pLast));
	for (int k = 0; bAlive && (k < n); ++k)
	{
		bAlive = ms_SpawnAt(pActor, ring.id, const_cast<FState*>(path[k]), tic, ms_Owed(tic), true);
		if (bAlive)
			ComputeMsPush(ring, path[k], gametic - (int)ageTics, tic, true);
	}
	g_msRunTurns = false;
	pActor->angle = angle;
	pActor->pitch = pitch;
	return bAlive;
}

// [Doruk-Aksoy] The told way run ahead of its last branch's set, each frame's action alone on the tic the Death began, once; whether one is told.
static bool ms_RunWay(MsRing& ring, AActor* pActor, bool bSeed, int tic, unsigned int ageTics)
{
	FState* path[SNAP_DEATH_WALK];
	unsigned int n = 0;
	int entryTic = 0;
	FState* const pLast = ms_WirePath(pActor, path, n, entryTic);
	if (pLast == NULL)
		return false;
	const int* const pRan = g_waysRan.CheckKey(ring.id);
	const bool bRuns = ComputeWayRuns(bSeed, pRan != NULL, (pRan != NULL) ? *pRan : 0, entryTic);
	g_waysRan[ring.id] = entryTic;
	if (bRuns)
		ms_RunPath(ring, pActor, path, (int)n, pLast, true, tic, ageTics);
	return true;
}

// [Kaori-Chani] Where a dying mirror's death chain that lands on pState begins: the head the wire
// told where its chain lands there, as a death can be any of its entries (B.50), and NULL none.
// [Kaori-Chani] A projectile's without that head is the entry the server's explosion took where
// its chain lands there, else the first of Death, Death.Extreme and Crash whose does.
static FState* ms_DeathChainEntry(AActor* pActor, FState* pState)
{
	if (pState == NULL)
		return NULL;
	int toldTic = 0;
	// [Doruk-Aksoy] features/subtic: a death's carry is not known, so as far as one tic can pass.
	const zx::subtic::FrameWalk walk(pActor, zx::subtic::FrameWalk::MostATic);
	FState* const pHead = ms_WireHead(pActor, toldTic);
	if ((pHead != NULL) && ms_LandsOn(pHead, pState, walk))
		return pHead;
	if ((pActor->GetDefault()->flags & MF_MISSILE) == 0)
		return NULL;
	FState* const pTold = ms_ToldEntry(pActor);
	if ((pTold != NULL) && ms_LandsOn(pTold, pState, walk))
		return pTold;
	FState* const pEntries[3] = { pActor->FindState(NAME_Death),
		pActor->FindState(NAME_Death, NAME_Extreme), pActor->FindState(NAME_Crash) };
	bool lands[3];
	for (int k = 0; k < 3; ++k)
		lands[k] = ms_LandsOn(pEntries[k], pState, walk);
	const int entry = ComputeMsDeathEntry(lands, 3);
	return (entry >= 0) ? pEntries[entry] : NULL;
}

// [Kaori-Chani] Where a jump to pState runs from: its death chain's entry, or pState.
static FState* ms_DeathEntry(AActor* pActor, FState* pState)
{
	FState* const pEntry = ms_DeathChainEntry(pActor, pState);
	return (pEntry != NULL) ? pEntry : pState;
}

// [Kaori-Chani] The chain head the wire told for a dying mirror, and the server tic it was entered
// on, NULL for none (c44d15).
static FState* ms_WireHead(const AActor* pActor, int& entryTic)
{
	const unsigned int* const pId = g_mirrorIdOf.CheckKey(pActor);
	WORD idx = SNAP_STATE_UNKNOWN;
	if ((pId == NULL) || (GhostHeadEntry(*pId, idx, entryTic) == false))
		return NULL;
	// [Doruk-Aksoy] A told way's head is where its last branch began, on the same tic.
	FState* path[SNAP_DEATH_WALK];
	unsigned int n = 0;
	FState* const pLast = ms_WirePath(pActor, path, n, entryTic);
	return (pLast != NULL) ? pLast : ghost_StateFromIndex(pActor, idx);
}

// [Kaori-Chani] The death entry, the wire's head (c44d15), the told one or Death, Death.Extreme or
// Crash, whose timed chain reaches pState in chainTics, NULL where none does or the mirror's on it.
static FState* ms_ChainHead(AActor* pActor, FState* pState, int& chainTics)
{
	chainTics = 0;
	if ((pActor->state == NULL) || (pState == NULL))
		return NULL;
	int toldTic = 0;
	FState* const pHeads[5] = { ms_WireHead(pActor, toldTic), ms_ToldEntry(pActor),
		pActor->FindState(NAME_Death), pActor->FindState(NAME_Death, NAME_Extreme),
		pActor->FindState(NAME_Crash) };
	// [Doruk-Aksoy] A told way's last branch is the one the server took, so no entry's default chain stands in for it.
	const unsigned int* const pId = g_mirrorIdOf.CheckKey(pActor);
	unsigned int turns = 0;
	const int heads = ((pId != NULL) && GhostWayTurns(*pId, turns)) ? 1 : 5;
	for (int k = 0; k < heads; ++k)
	{
		const int tics = (pHeads[k] != NULL)
			? ComputeMsChainTics(pHeads[k], pState, pActor->state, MsWalkOps()) : -1;
		if (tics > 0)
		{
			chainTics = tics;
			return pHeads[k];
		}
	}
	return NULL;
}

// [Kaori-Chani] Whether p is on pHead's chain up to pWire, so a record showing it leaves the actor
// on the way to pWire (c44d11).
static bool ms_OnChain(const FState* pHead, const FState* pWire, const FState* p)
{
	const FState* q = pHead;
	for (unsigned int n = 0; (n < SNAP_MS_ENTRY_STEPS) && (q != NULL); ++n, q = q->GetNextState())
	{
		if (q == p)
			return true;
		if (q == pWire)
			return false;
	}
	return false;
}

// [Kaori-Chani] The tics a jump cuts pHead's stay by, departing no earlier than the newest record
// that showed the actor off the chain to pWire, which a walk back by its full stay passes (c44d11),
// or on the tic the wire told it entered pHead (c44d15).
static int ms_DepartureCut(const AActor* pActor, const FState* pHead, const FState* pWire,
	int departure)
{
	int toldTic = 0;
	const bool bTold = (pHead != NULL) && (ms_WireHead(pActor, toldTic) == pHead);
	const unsigned int* const pId = g_mirrorIdOf.CheckKey(pActor);
	if ((pHead == NULL) || (pId == NULL))
		return 0;
	WORD idx[CLENT_GHOST_HISTORY];
	int tics[CLENT_GHOST_HISTORY];
	bool bElsewhere[CLENT_GHOST_HISTORY];
	const unsigned int n = GhostStateHistory(*pId, idx, tics, CLENT_GHOST_HISTORY);
	for (unsigned int k = 0; k < n; ++k)
	{
		const FState* const p = ghost_StateFromIndex(pActor, idx[k]);
		bElsewhere[k] = (p != NULL) && (ms_OnChain(pHead, pWire, p) == false);
	}
	return ComputeMsDepartureCut(departure,
		ComputeMsToldFloor(ComputeMsElsewhereTic(bElsewhere, tics, n), bTold, toldTic),
		ms_Shortest(pHead, NULL));
}

namespace {
// [Kaori-Chani] Stands one where its path was on the draw's tic while a record's frames run there,
// as its steps' do (ms_SpawnAt), as it may be drawn off that; not a missile in flight.
struct MsSetPlace
{
	AActor* const pActor;
	const fixed_t here[3];
	bool bOnPath;
	bool bPlaced;
	MsSetPlace(AActor* p, const FState* pState) : pActor(p), here{ p->x, p->y, p->z }
	{
		fixed_t at[3];
		bOnPath = ComputeMsSetOnPath((p->GetDefault()->flags & MF_MISSILE) != 0,
				(p->velx == 0) && (p->vely == 0) && (p->velz == 0))
			&& ms_RunsAhead(pState, p) && ms_PathAt(p, g_msDrawTic, at);
		bPlaced = bOnPath && ((at[0] != here[0]) || (at[1] != here[1]) || (at[2] != here[2]));
		if (bPlaced)
			ms_PlaceAt(p, at[0], at[1], at[2]);
	}
	~MsSetPlace()
	{
		if (bPlaced && ((pActor->ObjectFlags & OF_EuthanizeMe) == 0))
			ms_PlaceAt(pActor, here[0], here[1], here[2]);
	}
};
}

// [Kaori-Chani] A record's set, its state's action run on the server tic it was entered, as an
// advance step's runs on the step's (MirrorDrawTic), for the mirror at id (0: looked up); returns
// the tics it aged the state by.
static unsigned int ms_SetAtEntry(AActor* pActor, unsigned int id, FState* pState,
	WORD wantSprite, BYTE wantFrame, BYTE wireTics, unsigned int ageTics, int entryTic,
	MsRing* pAgeRing = NULL, int pushTic = 0)
{
	AActor* const pWas = g_msDrawFor;
	const int wasTic = g_msDrawTic;
	const unsigned int wasId = g_msDrawId;
	g_msDrawFor = pActor;
	g_msDrawTic = entryTic;
	g_msDrawId = id;
	const MsSetPlace place(pActor, pState);
	const bool bWasOnPath = g_msSetOnPath;
	g_msSetOnPath = place.bOnPath;
	const unsigned int aged = ghost_SetStateSafe(pActor, pState, wantSprite, wantFrame, wireTics,
		ageTics, pAgeRing, pushTic);
	g_msSetOnPath = bWasOnPath;
	g_msDrawFor = pWas;
	g_msDrawTic = wasTic;
	g_msDrawId = wasId;
	return aged;
}

// [Doruk-Aksoy] The default chain's states from p up to a record's and the server tic each was entered on, back from the record's by the durations between them; how many, or -1 where the chain doesn't lead there in SNAP_MS_RING.
// [MGOOOOOO] Where it doesn't and a budget is given, those its synced draws lead there by in that many tics, each marked in `jumped` that its draw left at once.
static int ms_ChainBack(AActor* pActor, const FState* p, const FState* pWire, int entryTic,
	const FState** pPath, bool* jumped, int* at, int budget = 0)
{
	const MsBranchOps ops = { pActor };
	int steps = 0;
	int n = ComputeMsPath(p, 0, pWire, SNAP_MS_FOREVER, ops, 0, steps, pPath, jumped, 0, (int)SNAP_MS_RING);
	steps = 0;
	if ((n < 0) && (budget > 0))
		n = ComputeMsPath(p, 0, pWire, budget, ops, SNAP_MS_BRANCH_DEPTH, steps, pPath, jumped, 0, (int)SNAP_MS_RING);
	if (n < 0)
		return -1;
	// [Doruk-Aksoy] features/subtic: dated by exact durations at the actor's speeds, so fractions of a tic between them land on their own tics.
	int64_t durations[SNAP_MS_RING];
	for (int k = 0; k < n; ++k)
		durations[k] = jumped[k] ? 0 : zx::subtic::ActorStateRaw(pActor, pPath[k]);
	zx::subtic::ComputeEntryTicsBack(durations, n, entryTic, at);
	return n;
}

// [MGOOOOOO] ms_ChainBack's states where each jump on the way goes by its draw of that tic, from the mirror's own state on: a loop's frame that jumps back to its first has a chain there too, which its server didn't take.
static int ms_DrawnWay(const MsRing& ring, AActor* pActor, const FState* pWire, int entryTic,
	const FState** pPath, bool* jumped, int* at)
{
	if ((pActor->state == NULL) || (pActor->tics < 0))
		return -1;
	const int leaves = ms_LeavesOn(pActor, ring.clockTic, pActor->tics);
	const MsLastOps ops = { pActor, LastWay(ring.id, leaves),
		zx::subtic::FrameWalk(pActor, zx::subtic::FrameWalk::FromCarry) };
	const int n = ComputeWayOn(pActor->state, pWire, entryTic - leaves, ops, pPath, jumped, at, SNAP_MS_WAY);
	for (int k = 0; k < n; ++k)
		at[k] += leaves;
	return n;
}

static bool ms_RunLaps(MsRing& ring, AActor* pActor, const FState* pWire, int entryTic,
	unsigned int ageTics);

// [Kaori-Chani] A mirror behind a record enters the default chain's states between its own and the
// record's, each on the server tic the durations after it put it at, owed from there.
// [MGOOOOOO] Or, where that chain doesn't lead there, the laps that fit the tics between (ms_RunLaps), else those on the shortest way its synced draws do.
// [Doruk-Aksoy] From pFirst, the state after its own, or the first of a loop's pass (ms_RunLoopPath).
static void ms_RunBetween(MsRing& ring, AActor* pActor, FState* pFirst, const FState* pWire,
	int entryTic, unsigned int ageTics, bool bOwn = false)
{
	const FState* pPath[SNAP_MS_WAY];
	bool jumped[SNAP_MS_WAY];
	int at[SNAP_MS_WAY];
	int n = bOwn ? ms_DrawnWay(ring, pActor, pWire, entryTic, pPath, jumped, at) : -1;
	if (n < 0)
		n = ms_ChainBack(pActor, pFirst, pWire, entryTic, pPath, jumped, at);
	if ((n < 0) && bOwn && ms_RunLaps(ring, pActor, pWire, entryTic, ageTics))
		return;
	if (n < 0)
		n = ms_ChainBack(pActor, pFirst, pWire, entryTic, pPath, jumped, at, (int)ageTics + SNAP_MS_BEHIND);
	AActor* const pWas = g_msDrawFor;
	const int wasTic = g_msDrawTic;
	const unsigned int wasId = g_msDrawId;
	zx::subtic::PassedList last = {};
	for (int k = 0; k < n; ++k)
	{
		// [Kaori-Chani] A zero-tic state's followers ran in its own SetState.
		// [Doruk-Aksoy] On the sub-tic path, those its SetState reported, as a fraction of a tic is passed or not by its carry.
		// [MGOOOOOO] And so did a synced draw's target.
		if ((k > 0) && (jumped[k - 1] || (last.subTic ? zx::subtic::ComputePassedHas(last, pPath[k]) : !pPath[k - 1]->IsTimedWhole())))
			continue;
		const zx::subtic::PassedReport passed(pActor);
		const int behind = (int)ageTics + (entryTic - at[k]);
		g_msDrawFor = pActor;
		g_msDrawTic = at[k];
		g_msDrawId = ring.id;
		const MsSetPlace place(pActor, pPath[k]);
		const bool bAlive = ms_SetStateSpawning(pActor, const_cast<FState*>(pPath[k]), ms_Owed(at[k]), place.bOnPath);
		g_msDrawFor = pWas;
		g_msDrawTic = wasTic;
		g_msDrawId = wasId;
		if (bAlive == false)
			return;
		ms_PushChain(ring, pPath[k], pActor->state, gametic - behind, at[k], true, &passed.List());
		last = passed.List();
	}
}

namespace {
// [Kaori-Chani] The engine's states for ComputeMsLeftForGood: a frame acts where its mirror would
// run it and hasn't, a moving actor's spawners left out as where it stood then isn't known.
struct MsLeftOps
{
	const AActor* pActor;
	const MsRing& ring;
	const FState* Next(const FState* p) const { return (p->Tics < 0) ? NULL : p->GetNextState(); }
	int Targets(const FState* p, const FState** pOut, int max) const
	{
		FState* targets[SNAP_MS_WAY_TARGETS];
		const int n = StateJumpTargets(p, pActor->GetClass(), targets,
			MIN(max, SNAP_MS_WAY_TARGETS));
		for (int k = 0; k < n; ++k)
			pOut[k] = targets[k];
		return n;
	}
	bool Acts(const FState* p) const
	{
		const bool bMoves = (pActor->velx != 0) || (pActor->vely != 0) || (pActor->velz != 0);
		return (MirrorRunsSetter(pActor, p) || IsSpawnerState(p)) && ms_ParamsSafe(p)
			&& (p->FuaClientSetup == 0) && ((bMoves && IsSpawnerState(p, false)) == false)
			&& ((p != pActor->SpawnState) || ms_SpawnRunsOwn(pActor))
			&& (ComputeMsRanClock(ring, p) == SNAP_MS_NORUN);
	}
};
}

// [Kaori-Chani] Runs the frames from pFirst to pTo, entered on entryTic, that the mirror's actor
// left for good, each once and in order, pTo's own only with bOwn: one a loop comes back to runs
// then, and one it doesn't would be lost, a script's variable among them.
static void ms_RunLeft(MsRing& ring, AActor* pActor, FState* pFirst, const FState* pTo,
	int entryTic, bool bOwn)
{
	if ((pFirst == NULL) || (pTo == NULL))
		return;
	const MsLeftOps ops = { pActor, ring };
	const FState* left[SNAP_MS_WAY];
	const int n = ComputeMsLeftForGood((const FState*)pFirst, pTo, ops, left);
	if (n == 0)
		return;
	const FState* path[SNAP_MS_RING];
	bool jumped[SNAP_MS_RING];
	int at[SNAP_MS_RING];
	const int dated = ms_ChainBack(pActor, pFirst, pTo, entryTic, path, jumped, at);
	for (int k = 0; k < n; ++k)
	{
		if ((left[k] == pTo) && (bOwn == false))
			continue;
		// [Kaori-Chani] On its own tic where the chain tells it, and as new where that is long ago.
		int tic = entryTic;
		for (int j = 0; j < dated; ++j)
			if (path[j] == left[k])
				tic = at[j];
		const int ago = MAX(g_mirrorClock - tic, 0);
		const unsigned int owed = (ago <= (int)MS_MAXOWED) ? (unsigned int)ago : 0;
		if (fua_snap_debug_jumplog)
			Printf("[jumpdraw] mirror id %u gametic %d left state %d for good, tic %d\n", ring.id,
				gametic, (int)QStateForState(pActor->GetClass(), const_cast<FState*>(left[k])),
				tic);
		if (ms_SpawnAt(pActor, ring.id, const_cast<FState*>(left[k]), tic, owed, true) == false)
			return;
		ComputeMsPush(ring, left[k], gametic - ago, tic, true);
	}
}

namespace {
// [Kaori-Chani] The engine's states for ComputeMsWays: every state a frame names, and an A_Jump's
// draw as its server made it for this mirror's actor on the tic.
struct MsWayOps
{
	AActor* pActor;
	unsigned int id;
	int tic;
	const FState* Next(const FState* p) const { return p->GetNextState(); }
	// [Doruk-Aksoy] features/subtic: a fraction of a tic counts, as in MsJumpOps.
	bool Timed(const FState* p) const { return p->IsTimed(); }
	int Targets(const FState* p, const FState** pOut, int max) const
	{
		FState* targets[SNAP_MS_WAY_TARGETS];
		const int n = StateJumpTargets(p, pActor->GetClass(), targets,
			MIN(max, SNAP_MS_WAY_TARGETS));
		for (int k = 0; k < n; ++k)
			pOut[k] = targets[k];
		return n;
	}
	bool Draw(const FState* p, int& call, const FState*& pOut) const
	{
		FState* pTo = NULL;
		const bool bTold = JumpDrawTells(p, pActor, id, tic, call, pTo);
		pOut = pTo;
		return bTold;
	}
	// [Kaori-Chani] A jump on along its own chain is no branch to the server (NoteStateEntry).
	bool Follows(const FState* p, const FState* pTo) const
	{
		return ms_LandsOn(p->GetNextState(), pTo,
			zx::subtic::FrameWalk(pActor, zx::subtic::FrameWalk::MostATic));
	}
	// [Kaori-Chani] A state's tics for ComputeMsLaps, 0 for one no tic can be told from.
	int Stay(const FState* p) const
	{
		return ((p->TicRange == 0) && (p->TicFrac == 0)) ? MAX(ms_SpedTics(pActor, p), 0) : 0;
	}
};
}

// [Kaori-Chani] The head told of a mirror's branch taken on server tic `tic`, NULL for none.
static const FState* ms_HeadOn(const AActor* pActor, int tic)
{
	int toldTic = 0;
	const FState* const pHead = ms_WireHead(pActor, toldTic);
	return (toldTic == tic) ? pHead : NULL;
}

// [Kaori-Chani] The tic a mirror's state ends. One stopped before a chain that ends left there on
// the tic it stopped.
static int ms_HeadEnds(const MsRing& ring, const AActor* pActor)
{
	return (pActor->tics >= 0) ? ring.clockTic + pActor->tics
		: ((ring.stopState == pActor->state) ? ring.stopTic : INT_MAX);
}

// [Kaori-Chani] A record laps on in a loop only a jump closes: the laps between, which none told
// in time, are run on their own tics, then the last one's way to the record; whether it was one.
// [Kaori-Chani] From the newest state the ring left that leads there, as ComputeMsRingPath does.
static bool ms_RunLaps(MsRing& ring, AActor* pActor, const FState* pWire, int entryTic,
	unsigned int ageTics)
{
	SnapMsStop<const FState*> stops[SNAP_MS_RING];
	const FState* from = NULL;
	int leaves = ms_HeadEnds(ring, pActor);
	int steps = SNAP_MS_WAY_STEPS;
	int n = -1;
	for (unsigned int k = 0; (k < ring.count) && (n <= 0) && (steps > 0); ++k)
	{
		const SnapMsEntry<const FState*>& e = ComputeMsEntryAt(ring, k);
		const MsWayOps ops = { pActor, ring.id, leaves };
		from = e.state->GetNextState();
		if (ops.Timed(e.state) && (leaves < entryTic)
			&& (ms_TicsApart(pActor, leaves, entryTic) == entryTic - leaves))
			n = ComputeMsLaps(from, leaves, pWire, entryTic, ops, steps, stops);
		leaves = e.clock;
	}
	for (int k = 0; (n > 0) && (k <= n); ++k)
	{
		const FState* const pTo = (k < n) ? stops[k].state : pWire;
		const int tic = (k < n) ? stops[k].tic : entryTic;
		const unsigned int owed = ageTics + (unsigned int)(entryTic - tic);
		const MsWayOps leg = { pActor, ring.id, tic };
		// [Kaori-Chani] Its runs are told from the lap's before by that tic (ms_RunSlack).
		ring.passTic = tic;
		SnapMsWays<const FState*> ways;
		if (ComputeMsWays<const FState*>(&from, 1, pTo, NULL, leg, ways) == false)
			ways.n = 0;
		// [MGOOOOOO] The wire has the last lap's angle alone, so the turns of those before are left out.
		if ((ms_RunPath(ring, pActor, ways.shared, ways.n, pTo, (k == n) && (ways.ways == 1), tic, owed) == false)
			|| ((k < n) && (ms_RunPath(ring, pActor, &pTo, 1, pTo, false, tic, owed) == false)))
			return true;
		from = pTo->GetNextState();
	}
	return n > 0;
}

// [Doruk-Aksoy] A record's jump a frame on the mirror's own way names, such as an A_JumpIfInventory closing a loop: the zero-tic frames the server passed to it that tic, which no record shows, run on that tic before the set; whether there is such a way.
static bool ms_RunJumpPath(MsRing& ring, AActor* pActor, const FState* pWire, int entryTic,
	unsigned int ageTics)
{
	const MsWayOps ops = { pActor, ring.id, entryTic };
	const FState* path[SNAP_MS_WAY];
	int ways = 0;
	const int n = ComputeMsRingPath(ring, ms_HeadEnds(ring, pActor), entryTic, pWire,
		ms_HeadOn(pActor, entryTic), ops,
		[pActor](int from, int to) { return ms_TicsApart(pActor, from, to); }, path, &ways);
	ms_RunPath(ring, pActor, path, n, pWire, ways == 1, entryTic, ageTics);
	return n >= 0;
}

// [Doruk-Aksoy] A loop's pass whose first frames no record showed, as the server left them before the client's next fill: from the label a jump on the mirror's own way names, each runs on its own tic before the record's set; whether there was such a pass.
static bool ms_RunLoopPath(MsRing& ring, AActor* pActor, const FState* pWire, int entryTic,
	unsigned int ageTics)
{
	const MsWayOps ops = { pActor, ring.id, entryTic };
	const FState* heads[SNAP_JUMP_TARGETS];
	const int n = ComputeMsLoopHeads(ring, ops, heads, SNAP_JUMP_TARGETS);
	for (int k = 0; k < n; ++k)
	{
		FState* const pHead = const_cast<FState*>(heads[k]);
		const FState* pPath[SNAP_MS_RING];
		bool jumped[SNAP_MS_RING];
		int at[SNAP_MS_RING];
		const int count = ms_ChainBack(pActor, pHead, pWire, entryTic, pPath, jumped, at);
		if ((count <= 0) || (ComputeMsLoopBegan(at[0], entryTic) == false))
			continue;
		// [Doruk-Aksoy] A random or endless stay between them tells no tic to begin on.
		bool bDated = true;
		for (int i = 0; i < count; ++i)
			bDated = bDated && (pPath[i]->TicRange == 0) && (pPath[i]->Tics >= 0);
		if (bDated == false)
			continue;
		// [Doruk-Aksoy] The pass began there, so its runs are told from the last pass's by that tic (ms_RunSlack).
		const int passWas = ring.passTic;
		ring.passTic = MIN(ring.passTic, at[0]);
		if (ms_RunJumpPath(ring, pActor, pHead, at[0], ageTics + (unsigned int)(entryTic - at[0])))
		{
			ms_RunBetween(ring, pActor, pHead, pWire, entryTic, ageTics);
			return true;
		}
		ring.passTic = passWas;
	}
	return false;
}

// [Kaori-Chani] The Deaths a mirror's actor may have entered: the one its explosion told, else
// Death with, for any but a missile, those of a damage type or an extreme one.
static int ms_DeathEntries(AActor* pActor, const FState** pOut, int max)
{
	const FState* const pTold = ms_ToldEntry(pActor);
	pOut[0] = (pTold != NULL) ? pTold : pActor->FindState(NAME_Death);
	int n = 1;
	FActorInfo* const pInfo = pActor->GetClass()->ActorInfo;
	if ((pTold != NULL) || (pActor->GetDefault()->flags & MF_MISSILE) || (pInfo == NULL)
		|| (pInfo->StateList == NULL))
		return n;
	const FStateLabel* const pDeath = pInfo->StateList->FindLabel(NAME_Death);
	for (int k = 0; (pDeath != NULL) && (pDeath->Children != NULL)
		&& (k < pDeath->Children->NumLabels) && (n < max); ++k)
		pOut[n++] = pDeath->Children->Labels[k].State;
	return n;
}

// [Kaori-Chani] The ways a dead actor went from its Death's start to pLand on server tic `tic`, a
// missile's by a jump and one not told dead, as a barrel, by none; false for a mirror in its Death.
static bool ms_DeathWays(unsigned int id, AActor* pActor, const FState* pLand, int tic,
	SnapMsWays<const FState*>& ways)
{
	const FState* const pHead = ms_HeadOn(pActor, tic);
	const bool bShot = (pActor->GetDefault()->flags & MF_MISSILE) != 0;
	const bool bTold = (pHead != NULL) || GhostDied(id, tic)
		|| (bShot && ((pActor->flags & MF_MISSILE) == 0));
	if (bShot && (bTold == false))
		return false;
	const FState* entries[SNAP_JUMP_TARGETS];
	const int n = ms_DeathEntries(pActor, entries, SNAP_JUMP_TARGETS);
	const MsJumpOps within = { pActor->GetClass(), pActor };
	for (int k = 0; k < n; ++k)
	{
		int steps = 0;
		if (ComputeMsBranchWalk(entries[k], 0, (const FState*)pActor->state, SNAP_HEAD_HORIZON,
			within, SNAP_MS_BRANCH_DEPTH, steps))
			return false;
	}
	const MsWayOps ops = { pActor, id, tic };
	return ComputeMsWays(entries, n, pLand, pHead, ops, ways)
		&& (ways.bJumps ? bTold : (bShot == false));
}

// [Kaori-Chani] A record's jump into a Death that jumped in its first tic: the frames the server
// passed there on its way to pLand, run before the set; whether there is such a way.
static bool ms_RunDeathPath(MsRing& ring, AActor* pActor, const FState* pLand, int tic,
	unsigned int ageTics)
{
	SnapMsWays<const FState*> ways;
	if (ms_DeathWays(ring.id, pActor, pLand, tic, ways) == false)
		return false;
	ms_RunPath(ring, pActor, ways.shared, ways.n, pLand, ways.ways == 1, tic, ageTics);
	return true;
}

// [Kaori-Chani] Where a detour went by a jump to the state a record told for its tic, or to that
// Death's last branch, the frames all ways there share are run and it goes on from there.
static FState* ms_DetourFrom(MsRing& ring, AActor* pActor, FState* pEntry, int tic,
	unsigned int owed)
{
	WORD idx = SNAP_STATE_UNKNOWN;
	int entryTic = 0;
	const FState* const pHead = ms_HeadOn(pActor, tic);
	const FState* const pLand = (GhostStateEntry(ring.id, idx, entryTic) && (entryTic == tic))
		? ghost_StateFromIndex(pActor, idx) : pHead;
	const FState* const pFrom = pEntry;
	const MsWayOps ops = { pActor, ring.id, tic };
	SnapMsWays<const FState*> ways;
	if ((pLand == NULL) || (ComputeMsWays(&pFrom, 1, pLand, pHead, ops, ways) == false)
		|| (ways.bJumps == false))
		return pEntry;
	return ms_RunPath(ring, pActor, ways.shared, ways.n, pLand, ways.ways == 1, tic, owed)
		? const_cast<FState*>(pLand) : NULL;
}

// [Kaori-Chani] For fua_snap_debug_jumplog, a record's set on a mirror whose words props carry: the
// setter frames between its state and the set's, which only a behind verdict's walk runs.
static void ms_UvRecordLog(const AActor* pActor, FState* pTo, int verdict, bool bNamed)
{
	unsigned int first = 0, words = 0;
	const unsigned int* const pId = g_mirrorIdOf.CheckKey(pActor);
	if ((pId == NULL) || (pTo == NULL) || (UserVarWords(pActor->GetClass(), first, words) == false))
		return;
	static const char* const verdicts[] = { "seed", "resync", "behind", "undecided", "jump" };
	unsigned int setters = 0;
	bool bReached = (pActor->state == pTo);
	const FState* p = (pActor->state != NULL) ? pActor->state->GetNextState() : NULL;
	for (unsigned int n = 0; (bReached == false) && (n < SNAP_MS_RING) && (p != NULL); ++n)
	{
		if (p == pTo)
			bReached = true;
		else if (MirrorRunsSetter(pActor, p))
			++setters;
		p = p->GetNextState();
	}
	Printf("[jumpdraw] mirror id %u gametic %d user record from state %d to %d verdict %s%s, %s"
		" %u setter frames%s\n", *pId, gametic, ghost_UvState(pActor),
		(int)QStateForState(pActor->GetClass(), pTo), verdicts[verdict], bNamed ? "" : " (unnamed)",
		bReached ? "passing" : "off its path, before it", setters,
		(bReached && (setters != 0) && (verdict != MS_BEHIND)) ? ", not run" : "");
}

// [Kaori-Chani] A record's verdict for fua_snap_debug_jumplog: the mirror, the record's state, its
// age and the newest server tic told.
static void ms_VerdictLog(const AActor* pActor, FState* pState, const char* pszVerdict,
	unsigned int ageTics)
{
	const unsigned int* const pId = g_mirrorIdOf.CheckKey(pActor);
	Printf("[jumpdraw] mirror id %u gametic %d verdict %s state %d age %u newest %d\n",
		(pId != NULL) ? *pId : 0u, gametic, pszVerdict,
		(int)QStateForState(pActor->GetClass(), pState), ageTics, NewestGameTic());
}

// [MGOOOOOO] Whether an entry's walk passes p at once, by its actor's own speeds: one whose time is up in the same tic, and a spawn's own state of a tic at most, which its actor's first tic leaves too.
static bool ms_PassesOn(zx::subtic::FrameWalk& walk, const FState* p, bool bSpawnState)
{
	if (bSpawnState == false)
		return walk.Passes(p);
	const int rests = walk.Rests(p);
	return (p->TicRange == 0) && ((rests == 0) || (rests == 1));
}

// [MGOOOOOO] The walk of an entry: a spawn carries nothing over, any other what isn't known here, so the most a tic can pass.
static zx::subtic::FrameWalk ms_EntryWalk(const AActor* pActor, bool bSpawn)
{
	return zx::subtic::FrameWalk(pActor, bSpawn ? zx::subtic::FrameWalk::FromNone : zx::subtic::FrameWalk::MostATic);
}

// [Doruk-Aksoy] The states whose actions the server ran entering pEntry to reach pWire through the states one tic passes and the jumps their actions name (the entry's own only when it ran its action); false when no path lands there.
// [MGOOOOOO] pEntered, where it isn't NULL, takes the walk each of them was entered with.
static bool ms_EntryPath(const AActor* pActor, FState* pEntry, const FState* pWire, bool bSpawn, bool bOwnAction, TArray<FState*>& out, TArray<zx::subtic::FrameWalk>* pEntered = NULL)
{
	enum { kNodes = SNAP_MS_ENTRY_STEPS, kJumps = SNAP_MS_ENTRY_STEPS * SNAP_JUMP_TARGETS };
	FState* states[kNodes];
	SnapEntryNode nodes[kNodes];
	int jumps[kJumps];
	int count = 0, jumpTotal = 0;
	// [MGOOOOOO] The time each state is entered with, a jump's target with that of the state it left.
	TArray<zx::subtic::FrameWalk> walks;
	// [Doruk-Aksoy] A state's node, added when new while there is room; the entry's own counts only once its action ran.
	auto nodeOf = [&](FState* pState, const zx::subtic::FrameWalk& walk) -> int
	{
		if (pState == NULL)
			return -1;
		for (int i = bOwnAction ? 0 : 1; i < count; ++i)
			if (states[i] == pState)
				return i;
		if (count >= kNodes)
			return -1;
		states[count] = pState;
		walks.Push(walk);
		return count++;
	};
	states[count++] = pEntry;
	walks.Push(ms_EntryWalk(pActor, bSpawn));
	for (int i = 0; i < count; ++i)
	{
		FState* const pState = states[i];
		SnapEntryNode& n = nodes[i];
		n.bWire = (pState == pWire);
		n.next = -1;
		n.firstJump = jumpTotal;
		n.jumpCount = 0;
		if (n.bWire)
			continue;
		const zx::subtic::FrameWalk entered = walks[i];
		zx::subtic::FrameWalk left = entered;
		if (ms_PassesOn(left, pState, bSpawn && (i == 0)))
			n.next = nodeOf(pState->GetNextState(), left);
		if ((i > 0) || bOwnAction)
		{
			FState* targets[SNAP_JUMP_TARGETS];
			const int named = StateJumpTargets(pState, pActor->GetClass(), targets, SNAP_JUMP_TARGETS);
			for (int k = 0; (k < named) && (jumpTotal < kJumps); ++k)
			{
				const int at = nodeOf(targets[k], entered);
				if (at >= 0)
					jumps[jumpTotal++] = at;
			}
			n.jumpCount = jumpTotal - n.firstJump;
		}
	}
	int path[kNodes];
	const int steps = ComputeEntryPath(nodes, count, jumps, jumpTotal, path, kNodes);
	for (int p = 0; p < steps; ++p)
	{
		if ((path[p] == 0) && (bOwnAction == false))
			continue;
		out.Push(states[path[p]]);
		if (pEntered != NULL)
			pEntered->Push(walks[path[p]]);
	}
	return steps > 0;
}

// [Doruk-Aksoy] The A_ClientsideACSExecute frames of that path, pWire's only with bWireOwn.
static bool ms_EntryScripts(const AActor* pActor, FState* pEntry, const FState* pWire, bool bSpawn, bool bOwnAction, bool bWireOwn, TArray<FState*>& out)
{
	TArray<FState*> path;
	if (ms_EntryPath(pActor, pEntry, pWire, bSpawn, bOwnAction, path) == false)
		return false;
	for (unsigned int k = 0; k < path.Size(); ++k)
		if (((path[k] != pWire) || bWireOwn) && IsClientScriptState(path[k]) && (path[k]->FuaClientSetup == 0))
			out.Push(path[k]);
	return true;
}

// [MGOOOOOO] Whether an actor's first tic runs its spawn state's own action, a NoDelay one's, which a fast projectile's tick never asks.
static bool ms_SpawnRunsOwn(const AActor* pActor)
{
	return pActor->SpawnState->GetNoDelay() && (pActor->IsKindOf(RUNTIME_CLASS(AFastProjectile)) == false);
}

// [MGOOOOOO] The states whose actions an actor's first tic ran: to pWire where that tic ended in it (bNamed), by the jumps that lead there, else down the default chain to a stay pWire's run went on from; false for a record of another run.
static bool ms_LeadInPath(const AActor* pActor, const FState* pWire, bool& bNamed, TArray<FState*>& out, TArray<zx::subtic::FrameWalk>& entered)
{
	FState* const pSpawn = pActor->SpawnState;
	bNamed = false;
	if ((pSpawn == NULL) || (pWire == NULL))
		return false;
	const bool bOwn = ms_SpawnRunsOwn(pActor);
	bNamed = ms_EntryPath(pActor, pSpawn, pWire, true, bOwn, out, &entered);
	if (bNamed)
		return true;
	FState* pStay = pSpawn;
	zx::subtic::FrameWalk walk = ms_EntryWalk(pActor, true);
	for (int n = 0; (n < SNAP_MS_ENTRY_STEPS) && (pStay != NULL) && ms_PassesOn(walk, pStay, n == 0); ++n)
		pStay = pStay->GetNextState();
	return (pStay != NULL) && probe_InRun(pStay, pWire)
		&& ms_EntryPath(pActor, pSpawn, pStay, true, bOwn, out, &entered);
}

namespace {
// [MGOOOOOO] The engine's states for ComputeMsBackNextTic, by the speeds of the walk it goes on from.
struct MsRestOps
{
	explicit MsRestOps(const zx::subtic::FrameWalk& from) : walk(from) {}
	const FState* Next(const FState* p) const { return p->GetNextState(); }
	int Range(const FState* p) const { return p->TicRange; }
	int Rests(const FState* p) { return walk.Rests(p); }
private:
	zx::subtic::FrameWalk walk;
};
}

// [MGOOOOOO] A new mirror runs the spawners of its actor's first tic, which its records tell only the end of (ComputeLeadIn), where its path had it then; client scripts go by ms_RunEntryScripts.
static void ms_RunLeadIn(unsigned int id, AActor* pActor, const FState* pWire, const SnapGhostPose& pose, MsRing& ring)
{
	unsigned int generation = 0;
	GhostGeneration(id, generation);
	const MsLeadInRan* const pRan = g_msLeadInRan.CheckKey(id);
	TArray<FState*> path;
	TArray<zx::subtic::FrameWalk> entered;
	SnapLeadInFacts facts;
	facts.bSeen = (pRan != NULL) && (pRan->type == pActor->GetClass()) && (pRan->generation == generation);
	facts.bCopyTicked = ms_CopyTicked(id);
	facts.bLands = ms_LeadInPath(pActor, pWire, facts.bNamed, path, entered);
	facts.bLaps = facts.bNamed && (entered.Size() > 0) && ComputeMsBackNextTic(pWire, MsRestOps(entered[entered.Size() - 1]));
	facts.bSpawn = (pWire == pActor->SpawnState);
	facts.bMoves = (pActor->velx != 0) || (pActor->vely != 0) || (pActor->velz != 0);
	facts.newestTic = NewestGameTic();
	facts.spawnAge = (int)pose.spawnAgeTics;
	facts.entryTic = NewestGameTic() - (int)pose.appearAgeTics - 1;
	const MsLeadInRan ran = { pActor->GetClass(), generation };
	g_msLeadInRan[id] = ran;
	// [MGOOOOOO] One still on its way from the muzzle makes them as new as it is, however long it flew (ghost_FlightReplay).
	const SnapLeadIn lead = ComputeLeadIn(facts, g_msFresh ? SNAP_SPAWNAGE_HORIZON : (int)MS_MAXOWED);
	const unsigned int owed = g_msFresh ? 0 : lead.owed;
	ring.firstTic = lead.lastEntry;
	ring.bFirst = (facts.bSeen == false) && (facts.bCopyTicked == false);
	if ((lead.bRuns == false) || (path.Size() == 0))
		return;
	const angle_t angle = pActor->angle;
	const fixed_t pitch = pActor->pitch;
	g_msRunTurns = ms_TurnToStart(pActor, id, lead.tic, &path[0], path.Size() - 1, path[path.Size() - 1]);
	for (unsigned int k = 0; k < path.Size(); ++k)
	{
		if (g_msRunTurns && IsTurnState(path[k]))
			ms_CallState(pActor, path[k]);
		if ((IsSpawnerState(path[k], false) == false) || (ms_ParamsSafe(path[k]) == false) || (path[k]->FuaClientSetup != 0)
			|| (ComputeMsRanClock(ring, path[k]) != SNAP_MS_NORUN))
			continue;
		ms_SpawnAt(pActor, id, path[k], lead.tic, owed, true);
		// [MGOOOOOO] At its place in that tic, so another pass of a loop shorter than a tic is still the replay's to run.
		ComputeMsPush(ring, path[k], gametic - (int)owed, (path[k] == pActor->SpawnState) ? ComputeMsFirstEntry(lead.tic, GhostSpawnCut(id)) : lead.tic, true,
			entered[k].Carry());
	}
	g_msRunTurns = false;
	pActor->angle = angle;
	pActor->pitch = pitch;
}

// [Doruk-Aksoy] features/client-setup: a mirror's ClientSetup action, a spawner, client mark or CLIENTSIDE script whose parameters run nothing of the server's.
static bool ms_SetupRuns(const FState* pState)
{
	return ComputeMirrorRunsAction(IsSpawnerState(pState), false, ms_ParamsSafe(pState));
}

// [Doruk-Aksoy] features/client-setup: each mirror made since the last run runs its ClientSetup walk once, its first record's values taken.
static void ms_RunClientSetups()
{
	if (g_csDue.CountUsed() == 0)
		return;
	// [Doruk-Aksoy] Taken out first, as a script it starts may drop or make mirrors.
	TArray<unsigned int> ids;
	TArray<AActor*> mirrors;
	TMapIterator<unsigned int, AActor*> it(g_csDue);
	TMap<unsigned int, AActor*>::Pair* pPair;
	while (it.NextPair(pPair))
	{
		ids.Push(pPair->Key);
		mirrors.Push(pPair->Value);
	}
	g_csDue.Clear();
	for (unsigned int k = 0; k < ids.Size(); ++k)
	{
		if ((g_mirror == NULL) || (g_mirror[ids[k]] != mirrors[k]))
			continue;
		g_bSnapMirrorSpawns = true;
		g_msSelf = mirrors[k];
		g_msActions += (unsigned int)zx::clientsetup::RunWalk(mirrors[k], ms_SetupRuns);
		g_msSelf = NULL;
		g_bSnapMirrorSpawns = false;
	}
}

// [Doruk-Aksoy] A cosmetic copy made in pState runs the client scripts of the chain the server's copy passed to it from its spawn, which SetState skips.
static void cos_RunEntryScripts(AActor* pCopy, FState* pState)
{
	FState* const pSpawn = pCopy->SpawnState;
	TArray<FState*> scripts;
	if ((pSpawn == NULL)
		|| (ms_EntryScripts(pCopy, pSpawn, pState, true, ms_SpawnRunsOwn(pCopy), false, scripts) == false))
		return;
	for (unsigned int k = 0; k < scripts.Size(); ++k)
		scripts[k]->CallAction(pCopy, pCopy);
}

// [Doruk-Aksoy] A new mirror runs the client scripts of the chain its first record's state ends, the spawn's (with a NoDelay frame's) or a missile's death entry's, which the server ran before the mirror came.
static void ms_RunEntryScripts(unsigned int id, AActor* pActor, FState* pWire, BYTE wireTics,
	unsigned int ageTics, MsRing* pRing)
{
	if ((pWire == NULL) || (pActor->SpawnState == NULL))
		return;
	TArray<FState*> scripts;
	bool bDeath = false;
	bool bLands = ms_EntryScripts(pActor, pActor->SpawnState, pWire, true, ms_SpawnRunsOwn(pActor), true, scripts);
	// [MGOOOOOO] Not a chain its legacy copy ran itself, shown until this mirror came.
	if (bLands && ms_CopyTicked(id))
		return;
	if ((bLands == false) && (pActor->GetDefault()->flags & MF_MISSILE))
	{
		FState* const pEntries[4] = { ms_ToldEntry(pActor), pActor->FindState(NAME_Death),
			pActor->FindState(NAME_Death, NAME_Extreme), pActor->FindState(NAME_Crash) };
		for (int k = 0; (k < 4) && (bLands == false); ++k)
		{
			scripts.Clear();
			bLands = (pEntries[k] != NULL) && ms_EntryScripts(pActor, pEntries[k], pWire, false, true, true, scripts);
		}
		bDeath = true;
	}
	const MsEntryRan* const pRan = g_msEntryRan.CheckKey(id);
	SnapEntryFacts facts;
	facts.bLands = bLands && (scripts.Size() > 0);
	facts.stateTics = pWire->Tics;
	facts.ticsLeft = wireTics;
	facts.ageTics = (int)ageTics;
	facts.nowTic = gametic;
	facts.bSeen = (pRan != NULL) && (pRan->type == pActor->GetClass()) && (pRan->bDeath == bDeath);
	facts.lastEntryTic = (pRan != NULL) ? pRan->entryTic : -1;
	const SnapEntryRun run = ComputeMirrorEntryRun(facts, SNAP_ENTRY_WINDOW);
	if (run.bRuns == false)
		return;
	const MsEntryRan ran = { pActor->GetClass(), bDeath, run.entryTic };
	g_msEntryRan[id] = ran;
	g_bSnapMirrorSpawns = true;
	g_msSelf = pActor;
	const bool bTimed = ghost_RunTimeStart();
	for (unsigned int k = 0; k < scripts.Size(); ++k)
	{
		if ((pRing != NULL) && (ComputeMsRanClock(*pRing, scripts[k]) != SNAP_MS_NORUN))
			continue;
		++g_msActions;
		scripts[k]->CallAction(pActor, pActor);
	}
	ghost_RunTimeEnd(bTimed);
	g_msSelf = NULL;
	g_bSnapMirrorSpawns = false;
	// [Kaori-Chani] Each run enters the ring as ran, on the entry tic the record's set takes, so a
	// resync of the same run replays it as run.
	if (pRing != NULL)
	{
		for (unsigned int k = 0; k < scripts.Size(); ++k)
			ComputeMsPush(*pRing, scripts[k], gametic, NewestGameTic() - (int)ageTics - 1, true);
	}
}

// [Kaori-Chani] Whether a synced draw in pNext's zero-tic chain may land on pWire, its own frame
// where it fires none or a state it names; the draw, not this, picks the branch (c44d6).
// [Doruk-Aksoy] features/subtic: walked by real time as far as one tic can pass, as the record says the server got there whatever its carry, a jump's targets entered with the carry its draw was.
static bool ms_DrawLands(const AActor* pActor, const FState* pNext, const FState* pWire)
{
	zx::subtic::FrameWalk walk(pActor, zx::subtic::FrameWalk::MostATic);
	for (unsigned int n = 0; (n < SNAP_MS_RING) && (pNext != NULL); ++n)
	{
		if (IsJumpDrawState(pNext))
		{
			FState* targets[SNAP_JUMP_TARGETS];
			const int named = StateJumpTargets(pNext, pActor->GetClass(), targets,
				SNAP_JUMP_TARGETS);
			bool bLands = ms_LandsOn(pNext, pWire, walk);
			for (int k = 0; (k < named) && (bLands == false); ++k)
				bLands = ms_LandsOn(targets[k], pWire, walk);
			return bLands;
		}
		if (walk.Passes(pNext) == false)
			return false;
		pNext = pNext->GetNextState();
	}
	return false;
}

// [Kaori-Chani] A record's walk of the mirror to the tic before its entry, each step on its tic,
// then into its state by its chain or a held synced draw; whether it lands (c44d6, c44d7).
static bool ms_WalkToEntry(MsRing* pRing, AActor* pActor, FState* pWire, int entryTic)
{
	const int catchUp = ComputeMsCatchUpTics(pRing->clockTic, entryTic);
	// [Kaori-Chani] Held past a death chain's head the mirror isn't on, as the frame's advance is,
	// so no step the server never ran runs before the jump sets the head (c44d13).
	int chainTics = 0;
	const FState* const pHead = ms_ChainHead(pActor, pWire, chainTics);
	const int departure = ComputeMsDepartureTic(entryTic, chainTics);
	const int confirmed = ComputeMsWalkConfirmed(entryTic,
		departure + ms_DepartureCut(pActor, pHead, pWire, departure), pHead != NULL);
	if (catchUp > 0)
		ghost_AdvanceAnim(pActor, catchUp, pRing, pHead != NULL, confirmed);
	const FState* const pNext = (pActor->state != NULL) ? pActor->state->GetNextState() : NULL;
	const bool bLands = (pNext != NULL)
		&& (ms_LandsOn(pNext, pWire, zx::subtic::FrameWalk(pActor, zx::subtic::FrameWalk::MostATic))
			|| ms_DrawLands(pActor, pNext, pWire));
	if (ComputeMsDrawsHeld(pRing->clockTic, entryTic, bLands) == false)
		return false;
	// [Kaori-Chani] Its frame ends before the entry whatever its tics left, as the
	// server's did, cut short by A_SetTics or a random stay.
	if (pActor->tics > 1)
		pActor->tics = 1;
	ghost_AdvanceAnim(pActor, 1, pRing, false, entryTic);
	return pActor->state == pWire;
}

// [Kaori-Chani] Whether a new mirror's first record runs its state, one the server entered lately
// by a walk (c44d6).
// [MGOOOOOO] Rather than on its actor's first tic, which ms_RunLeadIn ran.
static bool ms_SeedRuns(const MsRing& ring, int entryTic, unsigned int ageTics)
{
	return ComputeMsSeedRuns(ring.bFresh, ring.seedTic == gametic, (int)ageTics,
		entryTic <= ring.firstTic);
}

// [Kaori-Chani] Whether what a mirror's actor entered on `tic` can't have run on this client yet.
static bool ms_BeganHere(unsigned int id, int tic)
{
	const unsigned int* const pAgain = g_msAgain.CheckKey(id);
	const int detour = (g_detourRan != NULL) ? g_detourRan[id] : 0;
	return ComputeMsBeganHere(tic, FirstGameTic(),
		(pAgain != NULL) && (*pAgain == g_mirrorGen[id]), detour != 0, detour - 1);
}

// [Doruk-Aksoy] Keeps the state a record told and its entry tic, a held record keeping the entry its first one told.
static void ms_NoteTold(MsRing& ring, const FState* pState, int entryTic, bool bHeld)
{
	if ((bHeld == false) || (ring.toldState != pState))
		ring.toldEntry = entryTic;
		// [MGOOOOOO] One that entered a state since is here again.
		ring.overTic = ComputeMsPastEnd(ring.overTic, entryTic) ? 0 : ring.overTic;
	ring.toldState = pState;
}

// A record sets the mirror's state, a jump running its spawners.
static void ms_RecordSet(MsRing* pRing, AActor* pActor, FState* pState, bool bNamed, bool bHard,
	WORD wantSprite, BYTE wantFrame, BYTE wireTics, unsigned int ageTics, unsigned int toldTics,
	int route)
{
	g_msToldTic = NewestGameTic() - (int)toldTics - 1;
	g_toldSubTic.pState = pState;
	// [Kaori-Chani] The tic the server entered the state, its appearance's frame less one as a
	// frame is stamped past the tic it ran.
	const int entryTic = NewestGameTic() - (int)ageTics - 1;
	if (pRing == NULL)
	{
		// [Kaori-Chani] With no ring there is no verdict, only the route.
		if (fua_csnap_missileprobe)
			probe_DeathSet(pActor, pState, route, SNAPPROBE_V_NONE);
		g_msSetClock = entryTic + (int)ms_SetAtEntry(pActor, 0, pState, wantSprite, wantFrame,
			wireTics, ageTics, entryTic);
		return;
	}
	const int recTic = gametic - (int)ageTics;
	const bool bNamedSet = (bHard == false) && bNamed && (pState != NULL)
		&& (pActor->state != NULL);
	const bool bHeld = (pState != NULL)
		&& ComputeAppearAgeHeld((int)(ageTics - toldTics), wireTics, pState->Tics);
	// [Kaori-Chani] A named record on an unseeded ring first walks the mirror to its entry,
	// and where that lands on its state, only a set's aging is left (c44d6).
	if (bNamedSet && (route == SNAPPROBE_ROUTE_RECORD) && (pActor->state != pState)
		&& (ComputeMsRecordSeeded(pRing->bSeed, pRing->bFresh, pRing->seedTic == gametic,
			bHeld ? INT_MIN : entryTic, pRing->seedClock) == false)
		&& ms_WalkToEntry(pRing, pActor, pState, entryTic))
	{
		if (fua_snap_debug_jumplog)
			ms_VerdictLog(pActor, pState, "walked", ageTics);
		pRing->bSeed = false;
		if (pActor->state == pState)
			ghost_TakeToldSubTic(pActor, false);
		// [Doruk-Aksoy] Landed on the record's own entry tic, as exact as a set's.
		ms_NoteTold(*pRing, pState, entryTic, bHeld);
		if ((wireTics != 255) && (pActor->tics > 0))
		{
			pActor->tics = (wireTics > 0) ? (int)wireTics : 1;
			ghost_AdvanceAnim(pActor, ComputeLeftAge((int)ageTics, ReadLeftFor()), pRing, false, MS_ANY_TIC, g_msToldTic);
		}
		return;
	}
	int verdict = MS_SEED;
	int matched = -1;
	if (bHard)
		++g_msHard;
	else if (bNamedSet == false)
		++g_msUnnamed;
	else
	{
		verdict = ms_Classify(*pRing, pActor, pState, recTic, entryTic, (int)ageTics, bHeld, matched);
		if ((verdict != MS_SEED) && (verdict != MS_RESYNC))
			pRing->passTic = entryTic;
		// [Kaori-Chani] A seed into its death chain is the death it is, run from the chain's entry
		// through the ring as a jump's, or its death spawns would never run (B.48, B.50).
		// [Kaori-Chani] As is one into a state a jump in the Death's first tic led to, or a barrel's
		// or monster's whose detour was lost, which stood still, so its ring seeds.
		// [Kaori-Chani] And one whose way is told, by the tics since its Death began.
		SnapMsWays<const FState*> ways;
		FState* passed[SNAP_DEATH_WALK];
		unsigned int nPassed = 0;
		int diedTic = entryTic;
		const bool bTold = ms_WirePath(pActor, passed, nPassed, diedTic) != NULL;
		if ((verdict == MS_SEED) && ComputeMsSeedDies(bTold
			|| (ms_DeathChainEntry(pActor, pState) != NULL)
			|| ms_DeathWays(pRing->id, pActor, pState, entryTic, ways),
			ms_DeathChainEntry(pActor, pActor->state) != NULL,
			(int)ageTics + (bTold ? entryTic - diedTic : 0), pRing->bFresh,
			ms_BeganHere(pRing->id, bTold ? diedTic : entryTic)))
			verdict = MS_JUMP;
		if (verdict == MS_SEED)
			++g_msSeed;
	}
	switch (verdict)
	{
	case MS_SEED:		break;
	case MS_RESYNC:		++g_msResync;		break;
	case MS_BEHIND:		++g_msBehind;		break;
	case MS_UNDECIDED:	++g_msUndecided;	break;
	case MS_JUMP:		++g_msJump;			break;
	}
	if (fua_snap_debug_jumplog)
	{
		static const char* const verdicts[] = { "seed", "resync", "behind", "undecided", "jump" };
		const bool bUnnamed = (bNamed == false) || (pState == NULL) || (pActor->state == NULL);
		ms_VerdictLog(pActor, pState, bHard ? "hard" : (bUnnamed ? "unnamed" : verdicts[verdict]),
			ageTics);
	}
	// [Kaori-Chani] The probe takes the verdict, a hard or unnamed record's as its own.
	if (fua_csnap_missileprobe)
		probe_DeathSet(pActor, pState, route, bHard ? SNAPPROBE_V_HARD
			: ((bNamed == false) || (pState == NULL) || (pActor->state == NULL))
			? SNAPPROBE_V_UNNAMED : probe_Verdict(verdict));
	// [Kaori-Chani] A seed runs only a new mirror's first record of a state entered lately (c44d6).
	const bool bSeedRuns = (verdict == MS_SEED) && bNamedSet
		&& ms_SeedRuns(*pRing, entryTic, ageTics);
	// [Kaori-Chani] Every verdict but a seed's runs the record's state once on arrival, a resync
	// replaying the ring from its entry so the runs it made are not made again.
	// [Doruk-Aksoy] But not a held pass the ring no longer has, which ran when it was told.
	const bool bRuns = ((verdict != MS_SEED) || bSeedRuns)
		&& ((verdict != MS_RESYNC) || (matched >= 0));
	ComputeMsReplayFrom(*pRing, (verdict == MS_RESYNC) ? matched : -1, pRing->replay);
	// [Kaori-Chani] A jump to a later state of a death chain is set at the chain's head on the tic
	// the server left for it, its departure, and aged on through the chain (c44d7).
	int chainTics = 0;
	FState* const pHead = (verdict == MS_JUMP) ? ms_ChainHead(pActor, pState, chainTics) : NULL;
	// [Kaori-Chani] No earlier than the newest record that showed it off the chain (c44d11).
	const int cut = ms_DepartureCut(pActor, pHead, pState,
		ComputeMsDepartureTic(entryTic, chainTics));
	const int setTic = ComputeMsDepartureTic(entryTic, chainTics) + cut;
	const unsigned int setAge = ageTics + (unsigned int)(chainTics - cut);
	// [MGOOOOOO] One read with its actor's leave ages to the last tic that actor was there on.
	const unsigned int runAge = (unsigned int)ComputeLeftAge((int)setAge, ReadLeftFor());
	g_msSetOwed = bRuns ? (int)ms_Owed(setTic) : -1;
	const bool bWay = ms_RunWay(*pRing, pActor, verdict == MS_SEED, setTic, setAge);
	// [Kaori-Chani] A client that joined late runs what its actor left for good before this record.
	if ((verdict == MS_SEED) && bNamedSet && pRing->bFirst && (pRing->seedTic == gametic)
		&& (bWay == false) && (pActor->state == pActor->SpawnState))
		ms_RunLeft(*pRing, pActor, pActor->SpawnState, pState, entryTic, bSeedRuns == false);
	pRing->bFirst = false;
	if (verdict == MS_BEHIND)
		ms_RunBetween(*pRing, pActor, (pActor->state != NULL) ? pActor->state->GetNextState() : NULL,
			pState, entryTic, ageTics, true);
	// [Kaori-Chani] Up to where the set enters, a Death's last branch or the record's state.
	const FState* const pLand = (pHead != NULL) ? pHead : pState;
	const bool bLed = (bWay == false) && ((((verdict == MS_JUMP) || (verdict == MS_UNDECIDED))
			&& (((pHead == NULL) && ms_RunLaps(*pRing, pActor, pState, entryTic, ageTics))
				|| ms_RunJumpPath(*pRing, pActor, pLand, setTic, setAge)
				|| ((pHead == NULL) && ms_RunLoopPath(*pRing, pActor, pState, entryTic, ageTics))))
		|| ((verdict == MS_JUMP) && ms_RunDeathPath(*pRing, pActor, pLand, setTic, setAge)));
	// [Kaori-Chani] A jump into a death chain with no such way runs from the entry, so the spawners
	// of the zero-tic states before the named state run as the server's did.
	FState* const pFrom = (pHead != NULL) ? pHead
		: (((verdict == MS_JUMP) && (bLed == false)) ? ms_DeathEntry(pActor, pState) : pState);
	if (fua_snap_debug_jumplog)
		ms_UvRecordLog(pActor, pFrom, verdict, bNamedSet);
	ms_NoteTold(*pRing, pState, entryTic, bHeld);
	pRing->clockTic = setTic;
	// [Doruk-Aksoy] The branch the way ends in rests with no more jumps taken, whatever the mirror would draw.
	g_msWayDone = (bWay && bRuns) ? pActor : NULL;
	// [Doruk-Aksoy] features/subtic: a seed's carry is the mirror's own spawn's, off the server's run, so it enters from none and takes the told carry once in.
	if (verdict == MS_SEED)
		zx::subtic::SetActorCarry(pActor, 0);
	unsigned int aged = ms_SetAtEntry(pActor, pRing->id, pFrom, wantSprite, wantFrame,
		(pHead != NULL) ? (BYTE)255 : wireTics, runAge, setTic, bRuns ? pRing : NULL,
		recTic - chainTics + cut);
	if ((pHead != NULL) && (pActor->state != NULL))
	{
		// [Kaori-Chani] Its head's stay cut by as much, as P_ExplodeMissile cut the server's.
		if (pActor->tics > cut)
			pActor->tics -= cut;
		ghost_AdvanceAnim(pActor, (int)runAge, bRuns ? pRing : NULL);
		aged = runAge;
	}
	g_msSetOwed = -1;
	g_msWayDone = NULL;
	pRing->bSeed = false;
	// [Kaori-Chani] The clock stands at the entry tic plus the tics the set aged the state by.
	pRing->clockTic = setTic + (int)aged;
	// [Kaori-Chani] A set that ran nothing enters the ring here, one that ran before its aging.
	if ((bRuns == false) && (pState != NULL))
		ms_PushChain(*pRing, pFrom, NULL, recTic, entryTic, false);
	// [Kaori-Chani] The state the set left stands at this tic, keeping its entry's server tic.
	if ((pActor->state != NULL) && (pRing->count > 0)
		&& (pRing->e[pRing->head].state == pActor->state))
		pRing->e[pRing->head].tic = gametic;
	else if (pActor->state != NULL)
		ComputeMsPush(*pRing, pActor->state, gametic, pRing->clockTic, bRuns);
}

// [Doruk-Aksoy] A walk's tics with no limit but its steps.
static const unsigned int SNAP_HOLD_ANYWALK = 0xFFFF;

// [Doruk-Aksoy] features/actor-hold: a held mirror stands in the record's state on its tics left, and one just released walks on from there to the mirrors' clock; true while it stands, animTics being this frame's to run once released.
static bool ghost_HoldStep(unsigned int id, AActor* pActor, FState* pWireState, const SnapGhostPose& pose,
	MsRing* pRing, WORD wantSprite, BYTE wantFrame, int& animTics)
{
	const bool bHeld = GhostHeld(id, (pActor->fua_flags & FUAF_HELD) != 0);
	if ((bHeld == false) && (g_wasHeld[id] == 0))
		return false;
	g_wasHeld[id] = bHeld ? 1 : 0;
	if (pWireState == NULL)
		return bHeld;
	// [Doruk-Aksoy] features/subtic: the record's phase and carry, for the sets here to put on the mirror.
	g_toldSubTic = { true, false, pose.subPhase, pose.subCarry, NULL };
	if (bHeld)
	{
		// [MGOOOOOO] A new mirror's was entered before its hold, which its first tic's run may have made the effects of (ms_RunLeadIn).
		if ((pRing != NULL) && ComputeHeldStateRan(pRing->bFresh && (pRing->seedTic == gametic), ComputeMsRanClock(*pRing, pWireState) != SNAP_MS_NORUN,
			(int)pose.spawnAgeTics, (int)MS_MAXOWED))
			pRing->firstTic = NewestGameTic();
		// [Doruk-Aksoy] Entered as at the newest tic, so its aging runs it no further.
		if ((pActor->state != pWireState) || (g_mirrorEventSeq[id] != pose.eventSeq))
			ms_RecordSet(pRing, pActor, pWireState, true, false, wantSprite, wantFrame, pose.tics, 0, 0,
				SNAPPROBE_ROUTE_RECORD);
		if ((pActor->state == pWireState) && (pose.tics != 255))
			pActor->tics = ComputeMirrorHoldTics(pose.tics, pWireState->GetTics());
		if (pRing != NULL)
			pRing->clockTic += animTics;
	}
	else
	{
		const int leaves = ghost_FrozenLeaves(id, pActor, pose.appearToldTics,
			ComputeRecordLeaves(NewestGameTic() - (int)pose.appearAgeTics - 1, pose.tics, -1));
		const int walked = ms_MirrorLeaves(pActor, pWireState, pose.appearAgeTics);
		int run = ComputeReleasedRun(walked, leaves);
		// [Doruk-Aksoy] A release told late finds the server further round the same loop: back in the mirror's own state, whose stay it then takes, or in one the mirror enters and runs on from.
		const int stay = (pActor->state == pWireState) ? ComputeLappedStay(walked, leaves, g_mirrorClock) : -1;
		if (stay > 0)
		{
			pActor->tics = stay;
			run = 0;
		}
		else if ((run < 0) && (leaves >= 0) && (pActor->state != pWireState)
			&& (ms_MirrorLeaves(pActor, pWireState, SNAP_HOLD_ANYWALK) >= 0))
		{
			ms_RecordSet(pRing, pActor, pWireState, true, false, wantSprite, wantFrame, pose.tics, 0, 0,
				SNAPPROBE_ROUTE_RECORD);
			run = ComputeReleasedRun(ms_MirrorLeaves(pActor, pWireState, pose.appearAgeTics), leaves);
		}
		// [Doruk-Aksoy] One whose walk doesn't lead to the record's state is set by the record, as any mirror.
		if (run < 0)
		{
			g_toldSubTic.bOn = false;
			return false;
		}
		animTics = run;
		if (pRing != NULL)
			pRing->clockTic = g_mirrorClock - run;
	}
	// [Doruk-Aksoy] And onto one that stood in the record's state already.
	if (pActor->state == pWireState)
		ghost_TakeToldSubTic(pActor, true);
	g_toldSubTic.bOn = false;
	g_mirrorEventSeq[id] = pose.eventSeq;
	g_mirrorSyncedState[id] = pose.stateIdx;
	// [Kaori-Chani] What it did above counts from the mirrors' clock, whatever a set before left.
	if (g_hot != NULL)
		g_hot[id].animTic = (WORD)g_mirrorClock;
	return bHeld;
}

//*****************************************************************************
//	PER-FRAME SYNC

// The render cull's per-frame census by tier.
static QWORD g_ghostNearAccum = 0, g_ghostMidAccum = 0, g_ghostFarAccum = 0;
static QWORD g_ghostRelinkAccum = 0, g_ghostCreateAccum = 0, g_ghostRecreateAccum = 0;
// GC::AllocBytes across the window, the collector's pressure.
static size_t g_gcAllocMin = 0, g_gcAllocMax = 0;
static bool g_gcAllocSeen = false;
// GhostFrame's own time, in raw monotonic counts.
static QWORD g_ghostSelfRaw = 0;
unsigned long long g_frameTicsRun = 0;		// tics executed across the window
unsigned long long g_ticThinkersRaw = 0;		// RunThinkers time across the window
unsigned long long g_ticEffectsRaw = 0;		// P_RunEffects time across the window
unsigned long long g_applyDeltaRaw = 0;		// ApplyDelta (snapshot parse) time
unsigned long long g_gtickerRaw = 0;			// G_Ticker time across the window
unsigned long long g_netupdateRaw = 0;		// NetUpdate time across the window
extern unsigned int I_FPSTime();

// [Kaori-Chani] One timed call: the span goes to the window total its phase is reported from,
// so a site costs one line and this file keeps the counters.
zx::netsnapshot::CensusScope::CensusScope( ESnapCensusPhase phase )
	: m_phase( phase ), m_startRaw( (long long)TIC_GetRawCounter( ) )
{
}

zx::netsnapshot::CensusScope::~CensusScope()
{
	const long long now = (long long)TIC_GetRawCounter( );
	if ( now <= m_startRaw )
		return;
	const unsigned long long span = (unsigned long long)( now - m_startRaw );
	switch ( m_phase )
	{
	case SNAPCENSUS_THINKERS:	g_ticThinkersRaw += span;	break;
	case SNAPCENSUS_EFFECTS:	g_ticEffectsRaw += span;	break;
	case SNAPCENSUS_GTICKER:	g_gtickerRaw += span;		break;
	case SNAPCENSUS_NETUPDATE:	g_netupdateRaw += span;		break;
	case SNAPCENSUS_PREDTHINK:	g_predThinkRaw += span;		break;
	case SNAPCENSUS_PREDMOVE:	g_predMoveRaw += span;		break;
	default:												break;
	}
}

// Raw counts -> milliseconds, at microsecond resolution so a sub-ms phase is
// visible rather than truncated to zero.
static double ghost_RawToMS(QWORD raw)
{
	return (double)(QWORD)TIC_ScaleRaw((tictime_raw_t)raw, 1000000) / 1000.0;
}

static unsigned int g_ghostRelinkMax = 0;
static QWORD g_ghostSolidAccum = 0;
static QWORD g_ghostSolidChangeAccum = 0;
static unsigned int g_ghostSolidMax = 0;
static QWORD g_ghostSolidCorpseAccum = 0;
// [Kaori-Chani] Mirrors in the blockmap, their link changes, and the relinks' raw time.
static QWORD g_ghostLinkedAccum = 0, g_ghostLinkChangeAccum = 0, g_ghostRelinkRaw = 0;
// [Kaori-Chani] Fills, not drawn frames: GhostFrame runs from gamecopy's FillNow, so every
// `/f` on the lines below is per fill and a frame rate comes from `vid_fps`.
static unsigned int g_ghostCensusFills = 0;
// [Kaori-Chani] The gametic and input stamp of GhostFrame's last full run, whether it had one, and
// the report window's passes with nothing new and those of them skipped.
static int g_ghostRunTic = 0;
static unsigned int g_ghostRunStamp = 0;
static bool g_bGhostRan = false;
static unsigned int g_ghostNothingNew = 0, g_ghostSkips = 0;
// [Kaori-Chani] Runs every pass with nothing new in full, the skip's cost measured against itself.
CVAR(Bool, fua_csnap_noskip, false, CVAR_NOSETBYACS | CVAR_FUA_DEV_MODE)
// [Kaori-Chani] How far in units, 0 to 8, a record may stray from the path last swept and reuse
// its stops; 0 sweeps every record in full.
CVAR(Int, fua_csnap_wallreuse, 1, CVAR_NOSETBYACS | CVAR_FUA_DEV_MODE)
// [Kaori-Chani] A held mirror's frame folded from a second sample as well, counting the mirrors
// whose two folds draw them elsewhere, which should be none.
CVAR(Bool, fua_csnap_heldcheck, false, CVAR_NOSETBYACS | CVAR_FUA_DEV_MODE)
// [Kaori-Chani] Every pass at the last run's gametic run in full, as before the packet pass.
CVAR(Bool, fua_csnap_fullpass, false, CVAR_NOSETBYACS | CVAR_FUA_DEV_MODE)
// [Kaori-Chani] A packet pass run as it is and then in full, counting the mirrors drawn otherwise.
CVAR(Bool, fua_csnap_passcheck, false, CVAR_NOSETBYACS | CVAR_FUA_DEV_MODE)
// [Kaori-Chani] A visited mirror's animation advanced on every pass, not held for the tic.
CVAR(Bool, fua_csnap_packetanim, false, CVAR_NOSETBYACS | CVAR_FUA_DEV_MODE)
// [Kaori-Chani] Whether a tic fill passes over the mirrors at rest (ghostactor.md, Resting), and
// the one rest in so many that is visited part way to check the visit changes nothing, 0 for none.
CVAR(Bool, fua_csnap_rest, true, CVAR_NOSETBYACS | CVAR_FUA_DEV_MODE)
CVAR(Int, fua_csnap_restcheck, 0, CVAR_NOSETBYACS | CVAR_FUA_DEV_MODE)
// [Kaori-Chani] A plane move walks again only the traces whose sweep read planes where it moved;
// off, every trace on any move.
CVAR(Bool, fua_csnap_planelocal, true, CVAR_NOSETBYACS | CVAR_FUA_DEV_MODE)
static unsigned int g_ghostNearMax = 0;
static unsigned int g_ghostReportMS = 0;	// [Kaori-Chani] NowMS's width, so it wraps with it

static void ghost_Report();

// [Kaori-Chani] Whether a mirror's model blends into its next frame (SetMirrorModelBlends).
static zx::netsnapshot::MirrorModelBlendsFn g_modelBlends = NULL;

void zx::netsnapshot::SetMirrorModelBlends(MirrorModelBlendsFn blends)
{
	g_modelBlends = blends;
}

// [MGOOOOOO] Who poses a mirror whose legacy copy is held in place (SetMirrorPose).
static zx::netsnapshot::MirrorPoseFn g_mirrorPose = NULL;

void zx::netsnapshot::SetMirrorPose(MirrorPoseFn pose)
{
	g_mirrorPose = pose;
}

// [Doruk-Aksoy] Who moves what rides a mirror once every mirror is posed (SetMirrorsPosed).
static zx::netsnapshot::MirrorsPosedFn g_mirrorsPosed = NULL;

void zx::netsnapshot::SetMirrorsPosed(MirrorsPosedFn posed)
{
	g_mirrorsPosed = posed;
}

// [Kaori-Chani] The records a flagged mirror's history holds past those it took, oldest first, onto
// its told looks: each one's angle and pitch, and its alpha where that moved (netinterplooks).
static void ghost_SyncLooks(unsigned int id, GhostShown& shown)
{
	SnapGhostPose poses[CLENT_GHOST_HISTORY];
	int tics[CLENT_GHOST_HISTORY];
	const unsigned int n = GhostLooksHistory(id, poses, tics, CLENT_GHOST_HISTORY);
	for (unsigned int k = n; k > 0; --k)
	{
		const SnapGhostPose& pose = poses[k - 1];
		if (tics[k - 1] <= shown.syncTic)
			continue;
		SnapToldLook told = {};
		told.tic = tics[k - 1];
		told.mask = SNAP_LOOK_ANGLE | SNAP_LOOK_PITCH;
		told.angle = (DWORD)pose.angle;
		told.pitch = pose.pitch;
		// [Kaori-Chani] The exact alpha told is the newest record's, an older one's its 63rd.
		const fixed_t alpha = HeldAlpha(
			(BYTE)((pose.renderstate >> SNAP_RS_ALPHA_SHIFT) & SNAP_RS_ALPHA_MASK),
			(k == 1) ? g_ghostAlpha[id] : (WORD)0);
		if (alpha != shown.syncAlpha)
		{
			told.mask |= SNAP_LOOK_ALPHA;
			told.alpha = alpha;
			shown.syncAlpha = alpha;
		}
		ComputeLooksTell(shown.told, told);
		shown.syncTic = tics[k - 1];
	}
}

// [Kaori-Chani] A kept mirror's new tic: its yaw, roll, pitch, scale and alpha start where the last
// tic was shown, then the roll and scale told up to the tic its looks show become current.
static void ghost_StartShownTic(unsigned int id, AActor* pMirror, bool bModel, double modelTic,
	double spreadTics)
{
	GhostShown* const pShown = (g_shown.CountUsed() > 0) ? ghost_ShownOf(id) : NULL;
	if ((pShown == NULL) || (pShown->pMirror != pMirror))
		return;
	pMirror->PrevAngle = pShown->angle;
	pMirror->PrevRoll = pShown->roll;
	// [Kaori-Chani] Stamped with the tic just ended, which the render copy reads as this tic's
	// start, since the ticker has already moved the map's time on.
	ZxActorExt& ext = pMirror->ExtW();
	ext.PrevPitch = pShown->pitch;
	ext.PrevScaleX = pShown->scaleX;
	ext.PrevScaleY = pShown->scaleY;
	ext.PrevAlpha = pShown->alpha;
	ext.ShownStartTic = level.maptime - 1;
	// [Kaori-Chani] The client tics since its last start, more than one where a frame ran several.
	const int ticsSince = (pShown->bLooksAt && (pShown->startTic >= 0))
		? (gametic - pShown->startTic) : 1;
	pShown->startTic = gametic;
	// [Kaori-Chani] The tic whose told looks it shows, on with the client's tics, a tic and its
	// arrivals' spread behind the model's, so a late or early record neither holds nor doubles one.
	ghost_SyncLooks(id, *pShown);
	pShown->looksWas = pShown->bLooksAt ? pShown->looksAt : -1;
	pShown->looksAt = ComputeLooksTic(pShown->looksAt, pShown->bLooksAt, ticsSince, bModel,
		modelTic, spreadTics, NewestGameTic());
	pShown->bLooksAt = true;
	// [Kaori-Chani] The tic shown against the model's where it doesn't step on by the client tics
	// since, the first too, for fua_snap_debug_jumplog (netinterplooks).
	if (fua_snap_debug_jumplog && (pShown->looksAt != pShown->looksWas + ticsSince))
		Printf("[jumpdraw] mirror id %u gametic %d looks tic %d from %d after %d model %.2f"
			" spread %.2f newest %d\n", id, gametic, pShown->looksAt, pShown->looksWas, ticsSince,
			bModel ? modelTic : -1.0, bModel ? spreadTics : -1.0, NewestGameTic());
	const SnapToldLooks& told = pShown->told;
	const int iRoll = ComputeLooksPick(told, pShown->looksAt, SNAP_LOOK_ROLL);
	if (pShown->rollHeld && (iRoll >= 0) && (told.e[iRoll].tic > pShown->looksWas))
		pMirror->roll = (angle_t)told.e[iRoll].roll;
	pShown->rollHeld = pShown->rollHeld
		&& (iRoll != ComputeLooksPick(told, NewestGameTic(), SNAP_LOOK_ROLL));
	const int iScale = ComputeLooksPick(told, pShown->looksAt, SNAP_LOOK_SCALE);
	if (pShown->scaleHeld && (iScale >= 0) && (told.e[iScale].tic > pShown->looksWas))
	{
		pMirror->scaleX = told.e[iScale].scaleX;
		pMirror->scaleY = told.e[iScale].scaleY;
	}
	pShown->scaleHeld = pShown->scaleHeld
		&& (iScale != ComputeLooksPick(told, NewestGameTic(), SNAP_LOOK_SCALE));
}

// [Kaori-Chani] Whether a +INTERPOLATEANGLES mirror's yaw start was set where this tic started.
static bool ghost_YawStartHeld(unsigned int id, const AActor* pMirror)
{
	if (((pMirror->renderflags & RF_INTERPOLATEANGLES) == 0) || (g_shown.CountUsed() == 0))
		return false;
	const GhostShown* const pShown = ghost_ShownOf(id);
	return (pShown != NULL) && (pShown->pMirror == pMirror) && (pShown->startTic == gametic);
}

// [Kaori-Chani] A pose's alpha: a pulse's or fade's at the tic the mirror's animation is at, else
// its word's 63rd, or the exact alpha told for it while it is that 63rd.
static fixed_t ghost_PoseAlpha(unsigned int id, const SnapGhostPose& pose, const AActor* pMirror)
{
	SnapFade fade;
	if (GhostFade(id, fade))
	{
		// [Kaori-Chani] The fade's floor, the class's StealthAlpha as decorate-uzdoom reads it.
		const int floor = (fade.kind == kSnapFadeStealth)
			? (int)(long long)pMirror->GetClass()->Meta.GetMetaFixed(AMETA_StealthAlpha, 0) : 0;
		const int elapsed = (g_hot != NULL)
			? ComputeFadeElapsed(g_mirrorClock, g_hot[id].animTic, fade.tic)
			: NewestGameTic() - fade.tic;
		int alpha = 0, dir = 0;
		ComputeFadeAt(fade, elapsed, floor, alpha, dir);
		return (fixed_t)(long long)alpha;
	}
	return HeldAlpha((BYTE)((pose.renderstate >> SNAP_RS_ALPHA_SHIFT) & SNAP_RS_ALPHA_MASK),
		g_ghostAlpha[id]);
}

// [Kaori-Chani] A flagged mirror's angle, pitch and alpha as told by the tic it shows, each the
// pose's where none is kept, and a held fade's alpha left to the mirror clock (netinterplooks).
static void ghost_PickLooks(unsigned int id, GhostShown& shown)
{
	if (shown.bLooksAt == false)
		return;
	const int iAngle = ComputeLooksPick(shown.told, shown.looksAt, SNAP_LOOK_ANGLE);
	if (iAngle >= 0)
		shown.ticAngle = (angle_t)shown.told.e[iAngle].angle;
	const int iPitch = ComputeLooksPick(shown.told, shown.looksAt, SNAP_LOOK_PITCH);
	if (iPitch >= 0)
		shown.ticPitch = shown.told.e[iPitch].pitch;
	SnapFade fade;
	const int iAlpha = ComputeLooksPick(shown.told, shown.looksAt, SNAP_LOOK_ALPHA);
	if ((iAlpha >= 0) && (GhostFade(id, fade) == false))
	{
		shown.ticAlpha = shown.told.e[iAlpha].alpha;
		shown.alphaMoved = (shown.told.e[iAlpha].tic > shown.looksWas);
	}
}

// [Kaori-Chani] A shown mirror's entry, its yaw, pitch and alpha taken at its tic's first frame as
// told by the tic it shows, and held for the tic.
static GhostShown* ghost_TicLooks(unsigned int id, const AActor* pMirror, const SnapGhostPose& pose)
{
	if (g_shown.CountUsed() == 0)
		return NULL;
	GhostShown* const pShown = ghost_ShownOf(id);
	if ((pShown == NULL) || (pShown->pMirror != pMirror))
		return NULL;
	if (pShown->looksTic != gametic)
	{
		pShown->ticAngle = pose.angle;
		pShown->ticPitch = pose.pitch;
		pShown->ticAlpha = ghost_PoseAlpha(id, pose, pMirror);
		pShown->looksTic = gametic;
		pShown->alphaMoved = false;
		ghost_PickLooks(id, *pShown);
	}
	return pShown;
}

// [Kaori-Chani] A mirror's translation, alpha and render style, each written where the server's
// told value moved or the mirror is new (ComputeToldRender), as a legacy client's copy took them.
static void ghost_TakeLooks(unsigned int id, AActor* pActor, const SnapGhostPose& pose,
	GhostShown* pTicLooks)
{
	if ((id >= SNAP_MAXID) || (g_mirrorWireLooks == NULL))
		return;
	SnapMirrorLooksTaken& was = g_mirrorWireLooks[id];
	const unsigned int told = ComputeToldRender(was.taken == false, was.word,
		pose.renderstate, was.exact, g_ghostAlpha[id]);
	was.taken = true;
	was.word = pose.renderstate;
	was.exact = g_ghostAlpha[id];
	// [MGOOOOOO] A left body's is asked each time, as the command that gives this client's copy its slot may come after the record.
	const DWORD translation = TranslationFromState(pose.renderstate);
	if ((told & SNAP_TOLD_TRANSLATION) || (GetTranslationType(translation) == TRANSLATION_PlayerCorpses))
		pActor->Translation = ghost_OwnTranslation(id, pActor, translation);
	if (told & SNAP_TOLD_ALPHA)
		was.alphaOwed = true;
	// [Kaori-Chani] A held fade is the server's own motion, written each frame as a legacy client's
	// Tick stepped it, and the frame its anchor drops gives the told alpha back.
	SnapFade fade;
	const bool bFade = GhostFade(id, fade);
	const bool bFaded = bFade || was.faded;
	if (bFaded)
		was.alphaOwed = true;
	was.faded = bFade;
	// [Kaori-Chani] Under +INTERPOLATEALPHA a told alpha waits for the tic holding it, to blend.
	const bool bBlend = (pTicLooks != NULL)
		&& ((pActor->renderflags2 & RF2_INTERPOLATEALPHA) != 0);
	const fixed_t toldAlpha = ghost_PoseAlpha(id, pose, pActor);
	// [Kaori-Chani] Its looks a tic behind, a told alpha is paid where they reach a moved one, a
	// tic later than the owed rule's (netinterplooks); a fade's frames as before.
	const bool bLagged = bBlend && (bFaded == false) && pTicLooks->bLooksAt;
	if (bLagged && pTicLooks->alphaMoved)
	{
		pActor->alpha = pTicLooks->ticAlpha;
		pTicLooks->alphaMoved = false;
		was.alphaOwed = (pActor->alpha != toldAlpha);
	}
	else if ((bLagged == false) && ComputeToldAlphaPaid(was.alphaOwed, bBlend,
		bBlend && (pTicLooks->ticAlpha == toldAlpha)))
	{
		pActor->alpha = toldAlpha;
		was.alphaOwed = false;
	}
	if ((told & SNAP_TOLD_STYLE) == 0)
		return;
	BYTE styleIndex = StyleIndexFromState(pose.renderstate);
	// STYLE_None means do not draw, and a mirror holds a real renderstate
	// before it draws.
	if (styleIndex >= STYLE_Count)
		styleIndex = (BYTE)STYLE_Normal;
	pActor->RenderStyle = LegacyRenderStyles[styleIndex];
}

// [Kaori-Chani] The looks a client script wrote on another player's pawn, which its mirror shows
// for as long as a legacy client's pawn would: till the server's next, or the pawn's replacement.
// [MGOOOOOO] Below level 3 any actor's, whose hidden legacy copy is what a script finds.
struct GhostOwnLooks
{
	const AActor*	pPawn;		// compared, never read
	int				spawnTic;	// [MGOOOOOO] and when it was spawned, as an id and a place in memory are both given out again
	unsigned int	own;		// SNAP_OWN_*
	bool			bGiveBack;	// whether the mirror still shows a former pawn's
	bool			bTold;		// whether `told` is known
	SnapLooksTold	told;		// what the server told as they were last seen
	DWORD			translation, stencil;
	FRenderStyle	style;
	fixed_t			alpha, scaleX, scaleY;
};
static TMap<unsigned int, GhostOwnLooks> g_ownLooks;	// [MGOOOOOO] by net id, most maps holding none
static void ghost_ClearOwnLooks() { g_ownLooks.Clear(); g_ownPoses.Clear(); }

static SnapLooksTold ghost_LooksTold(unsigned int id, DWORD word, const AActor* pActor)
{
	const SnapProps* const pProps = g_ghostProps.CheckKey(id);
	const AActor* const pDef = pActor->GetDefault();
	SnapLooksTold told;
	told.word = word;
	told.exact = g_ghostAlpha[id];
	const bool bScale = (pProps != NULL) && ((pProps->flags & SNAP_PROPS_SCALE) != 0);
	told.scaleX = bScale ? pProps->scaleX : QuantScale(pDef->scaleX);
	told.scaleY = bScale ? pProps->scaleY : QuantScale(pDef->scaleY);
	told.stencil = ((pProps != NULL) && ((pProps->flags & SNAP_PROPS_STENCIL) != 0))
		? pProps->stencil : (pDef->Ext().fillcolor & 0xFFFFFF);
	return told;
}

// [MGOOOOOO] The looks a script wrote on id's actor, or NULL, asked for every mirror a frame.
static GhostOwnLooks* ghost_OwnLooks(unsigned int id)
{
	return (g_ownLooks.CountUsed() != 0) ? g_ownLooks.CheckKey(id) : NULL;
}

static bool ghost_LooksAreOf(const GhostOwnLooks& o, const AActor* pActor)
{
	return (o.pPawn == pActor) && ((pActor == NULL) || (o.spawnTic == pActor->fua_spawnTic));
}

static void ghost_ForgetLooks(GhostOwnLooks& o)
{
	// [Kaori-Chani] The mirror's next visit gives back the server's.
	const bool bGiveBack = o.bGiveBack || (o.own != 0);
	o = GhostOwnLooks();
	o.bGiveBack = bGiveBack;
}

void zx::netsnapshot::ForgetScriptLooks(unsigned int player)
{
	GhostOwnLooks* const pOwn = (player < (unsigned int)MAXPLAYERS) ? ghost_OwnLooks((unsigned int)IDList<AActor>::reservedIDForPlayer(player)) : NULL;
	if (pOwn != NULL)
		ghost_ForgetLooks(*pOwn);
}

// [MGOOOOOO] The id whose mirror shows what a client script writes on pActor: another player's own body, below level 3 any legacy copy, 0 for none.
static unsigned int ghost_ScriptLookID(const AActor* pActor)
{
	if (pActor->player != NULL)
	{
		const int pl = (int)(pActor->player - players);
		return ((pActor->player->mo == pActor) && (pl != consoleplayer)) ? (unsigned int)IDList<AActor>::reservedIDForPlayer(pl) : 0;
	}
	const bool bCopy = (LegacyLevel() >= SNAPLEGACY_MOTION) && (LegacyLevel() < SNAPLEGACY_EXISTENCE)
		&& ((pActor->NetworkFlags & NETFL_MIRROR) == 0) && (pActor->NetID > MAXPLAYERS) && (pActor->NetID < SNAP_MAXID);
	return bCopy ? pActor->NetID : 0;
}

void zx::netsnapshot::NoteScriptLook(const AActor* pActor, unsigned int look)
{
	if ((look == 0) || (NETWORK_InClientMode() == false) || (pActor == NULL))
		return;
	const unsigned int id = ghost_ScriptLookID(pActor);
	if (id == 0)
		return;
	if (g_ownLooks.CheckKey(id) == NULL)
		g_ownLooks[id] = GhostOwnLooks();
	GhostOwnLooks& o = g_ownLooks[id];
	if (ghost_LooksAreOf(o, pActor) == false)
		ghost_ForgetLooks(o);
	o.pPawn = pActor;
	o.spawnTic = pActor->fua_spawnTic;
	SnapGhostPose pose;
	const bool bKnown = SampleGhostQuiet(id, NowMS(), pose);
	const SnapLooksTold now = ghost_LooksTold(id, bKnown ? pose.renderstate : 0, pActor);
	if (bKnown && o.bTold)
		o.own = ComputeOwnLooksLeft(o.own, o.told, now);
	o.bTold = bKnown;
	o.told = now;
	o.own |= look;
	o.translation = pActor->Translation;
	o.stencil = pActor->Ext().fillcolor;
	o.style = pActor->RenderStyle;
	o.alpha = pActor->alpha;
	o.scaleX = pActor->scaleX;
	o.scaleY = pActor->scaleY;
}

// [Kaori-Chani] Before a player's mirror takes the told looks: one whose pawn was replaced takes
// them all again, over what a script wrote on the last.
static void ghost_EndOwnLooks(unsigned int id, AActor* pMirror)
{
	GhostOwnLooks* const pOwn = ghost_OwnLooks(id);
	if (pOwn == NULL)
		return;
	const bool bPlayer = (id <= (unsigned int)MAXPLAYERS);
	const AActor* const pNow = bPlayer ? (const AActor*)players[id - 1].mo : g_ActorNetIDList.findPointerByID((unsigned short)id);
	// [MGOOOOOO] A copy already gone leaves its looks to the mirror, which goes once it was drawn where it left.
	if ((bPlayer || (pNow != NULL)) && (ghost_LooksAreOf(*pOwn, pNow) == false))
		ghost_ForgetLooks(*pOwn);
	if (pOwn->bGiveBack == false)
		return;
	pOwn->bGiveBack = false;
	if (pOwn->own == 0)
		g_ownLooks.Remove(id);
	if (g_mirrorWireLooks != NULL)
		g_mirrorWireLooks[id].taken = false;
	const SnapProps* const pProps = g_ghostProps.CheckKey(id);
	ghost_ApplyPropsTo(pMirror, (pProps != NULL) ? *pProps : SnapProps(), NULL,
		SNAP_PROPS_SCALE | SNAP_PROPS_STENCIL);
}

// [Kaori-Chani] And after it has: a script's own over them, each till the server's moves, its alpha
// under a held fade, the server's own motion.
static void ghost_PutOwnLooks(unsigned int id, AActor* pMirror, DWORD word)
{
	GhostOwnLooks* const pOwn = ghost_OwnLooks(id);
	if ((pOwn == NULL) || (pOwn->own == 0))
		return;
	GhostOwnLooks& o = *pOwn;
	const SnapLooksTold now = ghost_LooksTold(id, word, pMirror);
	if (o.bTold)
		o.own = ComputeOwnLooksLeft(o.own, o.told, now);
	o.bTold = true;
	o.told = now;
	if (o.own & SNAP_OWN_TRANSLATION)
		pMirror->Translation = o.translation;
	if (o.own & SNAP_OWN_STYLE)
		pMirror->RenderStyle = o.style;
	if ((o.own & SNAP_OWN_ALPHA) && (g_mirrorWireLooks != NULL)
		&& (g_mirrorWireLooks[id].faded == false))
	{
		pMirror->alpha = o.alpha;
		g_mirrorWireLooks[id].alphaOwed = false;
	}
	if (o.own & SNAP_OWN_SCALEX)
		pMirror->scaleX = o.scaleX;
	if (o.own & SNAP_OWN_SCALEY)
		pMirror->scaleY = o.scaleY;
	if ((o.own & SNAP_OWN_STENCIL) && (pMirror->Ext().fillcolor != o.stencil))
		pMirror->SetExt(&ZxActorExt::fillcolor, o.stencil);
}

// [MGOOOOOO] What cl_respawninvuleffect marked the hidden pawn behind a player's mirror with, which its item clears as it ends and no server draws.
static DWORD ghost_RespawnEffect(unsigned int id)
{
	if ((id == 0) || (id > (unsigned int)MAXPLAYERS))
		return 0;
	const APlayerPawn* const pPawn = players[id - 1].mo;
	if ((pPawn == NULL) || ((pPawn->STFlags & STFL_SNAPGHOSTHIDDEN) == 0))
		return 0;
	return pPawn->effects & (FX_VISIBILITYFLICKER | FX_RESPAWNINVUL);
}

// [MGOOOOOO] The flicker each player's mirror shows this tic, which the pawn's own Tick would draw.
struct GhostFlicker
{
	const AActor*	pMirror;	// compared, never read
	fixed_t			alpha;
};
static GhostFlicker g_flicker[MAXPLAYERS];

static void ghost_PutFlicker(unsigned int id, AActor* pMirror)
{
	if ((id == 0) || (id > (unsigned int)MAXPLAYERS) || (g_flicker[id - 1].pMirror != pMirror))
		return;
	pMirror->RenderStyle = STYLE_Translucent;
	pMirror->alpha = g_flicker[id - 1].alpha;
}

// [MGOOOOOO] Once a tic: a new look while the protection lasts, and as it ends the told looks again.
static void ghost_DeriveFlicker(unsigned int id, AActor* pMirror)
{
	if ((id == 0) || (id > (unsigned int)MAXPLAYERS))
		return;
	GhostFlicker& f = g_flicker[id - 1];
	if (ghost_RespawnEffect(id) & FX_VISIBILITYFLICKER)
	{
		f.pMirror = pMirror;
		f.alpha = APowerRespawnInvulnerable::FlickerAlpha();
		ghost_PutFlicker(id, pMirror);
	}
	else if (f.pMirror != NULL)
	{
		f.pMirror = NULL;
		if (g_mirrorWireLooks != NULL)
			g_mirrorWireLooks[id].taken = false;
	}
}

// [Kaori-Chani] Each blend-flagged mirror's looks as this frame shows them, the next tic's starts,
// where one whose flag a set turned off takes what it held at once.
static void ghost_KeepShown()
{
	ZX_ZONE("ghost/keep_shown");
	for (unsigned int k = 0; k < g_mirrorIds.Size(); ++k)
	{
		const unsigned int id = g_mirrorIds[k];
		// [Kaori-Chani] One at rest has no looks to blend, its actor left unread.
		if (g_hot[id].restTics != 0)
			continue;
		AActor* const pM = g_mirror[id];
		if (pM == NULL)
			continue;
		GhostShown* pShown = (g_shown.CountUsed() > 0) ? ghost_ShownOf(id) : NULL;
		if ((pShown != NULL) && (pShown->pMirror != pM))
		{
			g_shown.Remove(id);
			pShown = NULL;
		}
		if ((pShown != NULL) && pShown->rollHeld && ((pM->renderflags & RF_INTERPOLATEANGLES) == 0))
		{
			pM->roll = pShown->heldRoll;
			pM->PrevRoll = pShown->heldRoll;
			pShown->rollHeld = false;
		}
		if ((pShown != NULL) && pShown->scaleHeld
			&& ((pM->renderflags2 & RF2_INTERPOLATESCALE) == 0))
		{
			pM->scaleX = pShown->heldScaleX;
			pM->scaleY = pShown->heldScaleY;
			pShown->scaleHeld = false;
		}
		if (zx::decorateuzdoom::ComputeKeepsShownStart(pM->renderflags, pM->renderflags2) == false)
		{
			if (pShown != NULL)
				g_shown.Remove(id);
			continue;
		}
		if (pShown == NULL)
		{
			GhostShown fresh = {};
			fresh.pMirror = pM;
			fresh.startTic = -1;
			// [Kaori-Chani] Its looks as this frame shows them hold for the rest of the tic.
			fresh.ticAngle = pM->angle;
			fresh.ticPitch = pM->pitch;
			fresh.ticAlpha = pM->alpha;
			fresh.looksTic = gametic;
			fresh.syncAlpha = pM->alpha;
			pShown = &g_shown.Insert(id, fresh);
		}
		pShown->angle = pM->angle;
		pShown->roll = pM->roll;
		pShown->pitch = pM->pitch;
		pShown->scaleX = pM->scaleX;
		pShown->scaleY = pM->scaleY;
		pShown->alpha = pM->alpha;
	}
}

// [Kaori-Chani] A flag word as this client knows the server's: the hidden copy's
// below level 3, else the class's with the wire's changes, NOINTERACTION's too.
static DWORD ghost_ServerWord(unsigned int id, const AActor* pMirror, const AActor* pLegacy, int word)
{
	DWORD words[SNAP_FLAGWORDS];
	if ((pLegacy != NULL) && (pLegacy != pMirror))
	{
		ReadFlagWords(pLegacy, words);
		return words[word];
	}
	ReadFlagWords(pMirror->GetDefault(), words);
	const SnapFlagWords* const pWire = GhostFlagWords(id);
	return (pWire != NULL) ? ComputeFlagServerWord(word, words[word], pWire->w[word]) : words[word];
}

DWORD zx::netsnapshot::ShownFlagWord(const AActor* pActor, int word)
{
	const unsigned int* const pId = ((pActor->NetworkFlags & NETFL_MIRROR) != 0) ? g_mirrorIdOf.CheckKey(pActor) : NULL;
	if (pId != NULL)
		return ghost_ServerWord(*pId, pActor, ActorBehindMirror(pActor), word);
	DWORD words[SNAP_FLAGWORDS];
	ReadFlagWords(pActor, words);
	return words[word];
}

// [Kaori-Chani] The flags the smoke's rule reads.
static void ghost_SmokeFlags(unsigned int id, const AActor* pMirror, const AActor* pLegacy,
	bool& bNoInteraction, bool& bNoTimeFreeze, bool& bUnmorphed)
{
	const DWORD flags5 = ghost_ServerWord(id, pMirror, pLegacy, SNAPFW_FLAGS5);
	bNoInteraction = (flags5 & MF5_NOINTERACTION) != 0;
	bNoTimeFreeze = (flags5 & MF5_NOTIMEFREEZE) != 0;
	bUnmorphed = (ghost_ServerWord(id, pMirror, pLegacy, SNAPFW_FLAGS) & MF_UNMORPHED) != 0;
}

// [Kaori-Chani] Whether the start of a tic may draw a trail or smoke behind a mirror, which smokes
// where it lies still too, so it never rests (ghost_DeriveTrail).
static bool ghost_Trails(const AActor* pMirror)
{
	return pMirror->IsKindOf(RUNTIME_CLASS(AFastProjectile))
		|| (ComputeSmokePeriod((pMirror->effects & FX_ROCKET) != 0,
			(pMirror->effects & FX_GRENADE) != 0) != 0);
}

// [Kaori-Chani] A mirror's trail step, by its flight where it lies dead at the end of one.
static double ghost_TrailStep(const AActor* pMirror, const GhostFlightAt* pFlight)
{
	double vel[2] = { (double)pMirror->velx, (double)pMirror->vely };
	for (int a = 0; (pFlight != NULL) && pFlight->bDied && (a < 2); ++a)
		vel[a] = ((double)pFlight->told.told[a] - (double)pFlight->told.muzzle[a])
			/ (double)pFlight->told.tics;
	return ComputeTrailStep(vel[0], vel[1], (double)pMirror->Speed);
}

// [Kaori-Chani] The most tics a drawn advance is taken as, and for one sliding from its muzzle the
// tics it is, which `elapsed` takes: as many as cover it.
static int ghost_TrailTics(const GhostFlightAt* pFlight, double length, double step, int& elapsed)
{
	if (pFlight == NULL)
		return SNAP_TRAIL_TICS;
	elapsed = ComputeFlightSmokeTics(length, step * 8.0, elapsed, SNAP_FLIGHT_TICS);
	return SNAP_FLIGHT_TICS;
}

// [Kaori-Chani] Smoke wherever stock's Tick would reach it, at its cadence and place, each due
// tic's start and velocity its share of the drawn advance, and hidden by this client's setting.
static void ghost_DeriveSmoke(unsigned int id, AActor* pMirror, const AActor* pLegacy,
	GhostTrail& trail, const fixed_t from[3], int elapsed, int period, bool bRocket,
	const GhostFlightAt* pFlight)
{
	const bool bWaited = trail.bHeld;
	trail.bHeld = (g_poseVisit != NULL) && ((g_poseVisit[id].bits & GHOST_POSEV_HELD) != 0);
	bool bNoInteraction = false, bNoTimeFreeze = false, bUnmorphed = false;
	ghost_SmokeFlags(id, pMirror, pLegacy, bNoInteraction, bNoTimeFreeze, bUnmorphed);
	if (ComputeSmokes(period, bNoInteraction, (level.flags2 & LEVEL2_FROZEN) != 0, bNoTimeFreeze,
		bUnmorphed) == false)
		return;
	const double advance[3] = { (double)pMirror->x - (double)from[0],
		(double)pMirror->y - (double)from[1], (double)pMirror->z - (double)from[2] };
	const double length = sqrt((advance[0] * advance[0]) + (advance[1] * advance[1]));
	const double step = ghost_TrailStep(pMirror, pFlight);
	const int most = ghost_TrailTics(pFlight, length, step, elapsed);
	const SnapSmokeTics run = ComputeSmokeTics(trail.smoke, period, elapsed, most);
	trail.smoke = run.counter;
	// [Kaori-Chani] A correction, by the fast trail's bound, runs the count but places no puff.
	if (ComputeTrailCorrection(length, step, elapsed, most))
		return;
	// [Kaori-Chani] Nor does a tic spent waiting at its stop.
	const int flown = ComputeTicsFlown(trail.bHeld, bWaited, length, step, run.tics);
	for (int t = 0; t < flown; ++t)
	{
		if ((run.due & (1u << t)) == 0)
			continue;
		const int tic = gametic - run.tics + t;
		double start[3], vel[3], at[3];
		for (int a = 0; a < 3; ++a)
		{
			vel[a] = advance[a] / (double)flown;
			start[a] = (double)from[a] + (vel[a] * (double)t);
		}
		// [Kaori-Chani] The hash gives every client the same puffs, though the spawn still takes
		// Spawn's own float-bob draw, through the old table under compat_oldrandom.
		if (bRocket)
			ComputeRocketSmokeAt(start, vel, at);
		else
			ComputeGrenadeSmokeAt(start, vel, (double)pMirror->radius, (double)pMirror->height,
				ComputeSmokeJitter(id, tic, 0), ComputeSmokeJitter(id, tic, 1), at);
		AActor* const pSmoke = Spawn(bRocket ? "RocketSmokeTrail" : "GrenadeSmokeTrail",
			(fixed_t)at[0], (fixed_t)at[1], (fixed_t)at[2], ALLOW_REPLACE);
		if (pSmoke == NULL)
			continue;
		pSmoke->tics -= (SDWORD)(ComputeSmokeJitter(id, tic, 2) & 3u);
		if (pSmoke->tics < 1)
			pSmoke->tics = 1;
		if ((cl_rockettrails & 2) == 0)
			pSmoke->renderflags |= RF_INVISIBLE;
	}
}

// [MGOOOOOO] A new mirror's trail goes on from where a legacy copy shown until now had left its own, or that copy or, with none, its path was spawned; one of a told flight from its muzzle (ghost_FlightStart).
static void ghost_SeedTrail(unsigned int id, const AActor* pMirror, const SnapGhostPose& pose)
{
	if ((pMirror->IsKindOf(RUNTIME_CLASS(AFastProjectile)) == false) || (ghost_FlightOf(id, pMirror) != NULL))
		return;
	GhostTrail trail = {};
	const AActor* const pCopy = g_ActorNetIDList.findPointerByID((unsigned short)id);
	if (pCopy != NULL)
	{
		trail.from[0] = pCopy->x;
		trail.from[1] = pCopy->y;
		trail.from[2] = pCopy->z;
	}
	else if ((pose.spawnAgeTics == 0) || (GhostPathAt(id, NewestGameTic() - (int)pose.spawnAgeTics,
		trail.from[0], trail.from[1], trail.from[2]) == false))
		return;
	trail.pMirror = pMirror;
	trail.tic = gametic;
	g_trails[id] = trail;
}

// [Kaori-Chani] A lone mirror makes along the tic's drawn advance what a legacy copy's Tick makes
// along its move: a flying fast projectile its Effect at stock's spacing, else its smoke.
static void ghost_DeriveTrail(unsigned int id, AActor* pMirror)
{
	const bool bFast = pMirror->IsKindOf(RUNTIME_CLASS(AFastProjectile));
	// [Kaori-Chani] A fast projectile's Tick never reaches AActor::Tick's smoke, so it makes none.
	// [Kaori-Chani] One that died on its way from the muzzle has lost its class's effects since.
	const GhostFlightAt* const pFlight = ghost_FlightOf(id, pMirror);
	// [Kaori-Chani] Nor is one a missile whose death event came before its record's flags.
	const bool bMissile = ((pMirror->flags & MF_MISSILE) != 0) && (GhostFlightOver(id) == false);
	const int effects = ((pFlight != NULL) && (bMissile == false))
		? pMirror->GetDefault()->effects : pMirror->effects;
	const int smokePeriod = bFast ? 0 : ComputeSmokePeriod((effects & FX_ROCKET) != 0,
		(effects & FX_GRENADE) != 0);
	if ((bFast == false) && (smokePeriod == 0))
		return;
	GhostTrail* pTrail = g_trails.CheckKey(id);
	if (pTrail == NULL)
	{
		const GhostTrail fresh = {};
		pTrail = &g_trails.Insert(id, fresh);
	}
	GhostTrail& trail = *pTrail;
	const bool bKnown = (trail.pMirror == pMirror);
	const fixed_t from[3] = { trail.from[0], trail.from[1], trail.from[2] };
	int elapsed = gametic - trail.tic;
	const double carry = trail.carry;
	const bool bFlew = trail.bFlew;
	const double went[2] = { trail.went[0], trail.went[1] };
	trail.bFlew = bMissile;
	trail.went[0] = (double)pMirror->x - (double)from[0];
	trail.went[1] = (double)pMirror->y - (double)from[1];
	trail.pMirror = pMirror;
	trail.from[0] = pMirror->x;
	trail.from[1] = pMirror->y;
	trail.from[2] = pMirror->z;
	trail.tic = gametic;
	trail.carry = 0.0;
	if (bKnown == false)
	{
		trail.smoke = 0;
		trail.bHeld = false;
		return;
	}

	// [Kaori-Chani] The legacy copy at the id, if any, which makes its own unless hidden: a hidden copy doesn't tick, so below level 3 its mirror makes them for it.
	const AActor* const pLegacy = g_ActorNetIDList.findPointerByID((unsigned short)id);
	const bool bAlone = (pLegacy == NULL) || (pLegacy == pMirror)
		|| ((pLegacy->STFlags & STFL_SNAPGHOSTHIDDEN) != 0);
	if (smokePeriod != 0)
	{
		if (bAlone)
			ghost_DeriveSmoke(id, pMirror, pLegacy, trail, from, elapsed, smokePeriod,
				(effects & FX_ROCKET) != 0, pFlight);
		return;
	}

	// [Kaori-Chani] In raw units throughout, the step's velocity and speed as much as the advance.
	const double dx = (double)pMirror->x - (double)from[0];
	const double dy = (double)pMirror->y - (double)from[1];
	const double dz = (double)pMirror->z - (double)from[2];
	// [Kaori-Chani] The tic it hit on still took it on to there.
	const bool bHit = (pFlight != NULL) || (bFlew && ((dx * went[0]) + (dy * went[1]) > 0.0));
	// [Kaori-Chani] Beside a legacy copy, which makes its own, the mirror makes none.
	const bool bFlying = bAlone && (bMissile || bHit);
	const double length = sqrt((dx * dx) + (dy * dy));
	const double step = ghost_TrailStep(pMirror, pFlight);
	const int most = ghost_TrailTics(pFlight, length, step, elapsed);
	const SnapTrailPoints points = ComputeTrailPoints(bFlying, length, step, carry, elapsed, most,
		ComputeTrailStraightOn(dx, dy, (double)pMirror->velx, (double)pMirror->vely));
	trail.carry = points.carry;
	if (points.count == 0)
		return;

	// [Kaori-Chani] Each Effect runs with the mirror stood at its point, then put back.
	const fixed_t x = pMirror->x, y = pMirror->y, z = pMirror->z, floorz = pMirror->floorz;
	for (unsigned int k = 0; k < points.count; ++k)
	{
		const double f = (points.first + (step * (double)k)) / length;
		pMirror->x = from[0] + (fixed_t)(dx * f);
		pMirror->y = from[1] + (fixed_t)(dy * f);
		pMirror->z = from[2] + (fixed_t)(dz * f);
		const sector_t * const pSec = P_PointInSector(pMirror->x, pMirror->y);
		if (pSec != NULL)
			pMirror->floorz = pSec->floorplane.ZatPoint(pMirror->x, pMirror->y);
		static_cast<AFastProjectile*>(pMirror)->Effect();
	}
	pMirror->x = x;
	pMirror->y = y;
	pMirror->z = z;
	pMirror->floorz = floorz;
}

// [Kaori-Chani] Forgets a flight whose mirror got to its own path, once its trail has too.
static void ghost_FlightOver(unsigned int id, const AActor* pMirror)
{
	const GhostFlightAt* const pFlight = ghost_FlightOf(id, pMirror);
	if ((pFlight != NULL) && (pFlight->overTic != 0) && (gametic > pFlight->overTic))
		g_flights.Remove(id);
}

// [Kaori-Chani] A new mirror's flight, if its enter told one, with its trail begun at the muzzle.
static void ghost_FlightStart(unsigned int id, const AActor* pMirror, const SnapGhostPose& pose,
	unsigned int renderMS)
{
	GhostFlightAt flight = {};
	// [Kaori-Chani] An end is drawn however late it came (ended.md).
	if ((TakeGhostFlight(id, flight.told) == false)
		|| ((pose.spawnAgeTics > (unsigned int)SNAP_SPAWNAGE_HORIZON)
			&& (RecordEnds(id <= MAXPLAYERS, pose.misc) == false)))
		return;
	flight.pMirror = pMirror;
	flight.startMS = renderMS;
	flight.bDied = (MissileFlagged(pose.misc) == false);
	// [Kaori-Chani] One that died after its enter went on to where it now lies.
	if (flight.bDied && (flight.told.bEnded == false))
	{
		flight.told.tics = MAX(flight.told.tics, NewestGameTic() - (int)pose.appearAgeTics
			- flight.told.origin);
		flight.told.told[0] = pose.x;
		flight.told.told[1] = pose.y;
		flight.told.told[2] = pose.z;
	}
	g_flights.Insert(id, flight);
	GhostTrail trail = {};
	trail.pMirror = pMirror;
	for (int a = 0; a < 3; ++a)
		trail.from[a] = flight.told.muzzle[a];
	trail.tic = gametic;
	g_trails.Insert(id, trail);
}

// [Kaori-Chani] The tics from a flight's first frame to a frame's moment.
static double ghost_FlightSince(const GhostFlightAt& flight, unsigned int atMS)
{
	return (double)(int)(atMS - flight.startMS) * (double)TICRATE / 1000.0;
}

// [Kaori-Chani] Where a sliding mirror is drawn at the tic's end and now; one that hit on its way
// gets there in a tic, and one that hits while it slides is there at once.
static void ghost_FlightSlide(GhostFlightAt& flight, bool bCreated, bool bFlies,
	unsigned int renderMS, unsigned int tickEndMS, fixed_t want[3], fixed_t here[3])
{
	if (flight.overTic != 0)
		return;
	for (int a = 0; bCreated && (a < 3); ++a)
		flight.lag[a] = (double)flight.told.muzzle[a] - (double)here[a];
	const double since = ghost_FlightSince(flight, renderMS);
	const double ends = ghost_FlightSince(flight, tickEndMS);
	bool bLeft = flight.bDied && (since < 1.0);
	for (int a = 0; (flight.bDied || bFlies) && (a < 3); ++a)
	{
		const double now = ComputeFlightSlide(flight.lag[a], since, flight.bDied);
		want[a] += (fixed_t)ComputeFlightSlide(flight.lag[a], ends, flight.bDied);
		here[a] += (fixed_t)now;
		bLeft = bLeft || (now != 0.0);
	}
	if (bLeft == false)
		flight.overTic = gametic;
}

// [MGOOOOOO] The stay a new mirror's replay gives its spawn state: less what a random start took off it, as told, or as fits the seed record's entry where that is none.
static int ms_SpawnStay(unsigned int id, AActor* pActor, int createdTics, FState* pWire, const SnapGhostPose& pose)
{
	const int cut = GhostSpawnCut(id);
	MsSpawnOps spawnOps;
	spawnOps.pActor = pActor;
	return ComputeMsSpawnStay(pActor->state, ComputeMsReplayTics(createdTics, cut),
		((cut == 0) && ((pActor->GetDefault()->flags4 & MF4_RANDOMIZE) != 0)) ? SNAP_MS_SPAWN_CUT : 0, pWire,
		(int)pose.spawnAgeTics - (int)pose.appearAgeTics - 1, spawnOps);
}

// [Kaori-Chani] Runs a new mirror through its flight's tics, each step's marks on the way from the
// muzzle, as its actor's own ran; one that died there runs those before the hit's alone.
static void ghost_FlightReplay(unsigned int id, AActor* pActor, const GhostFlightAt& flight, MsRing* pRing,
	int createdTics, FState* pWire, const SnapGhostPose& pose, int animTics)
{
	const int clock = pRing->clockTic;
	const int steps = flight.bDied ? flight.told.tics - 1 : ComputeMsSpawnReplay(pRing->bFresh
		&& (pRing->seedTic == gametic), (int)pose.spawnAgeTics, animTics, SNAP_SPAWNAGE_HORIZON);
	FState* const pFirst = pActor->state;
	// [MGOOOOOO] A NoDelay first frame's action ran on the flight's first tic, which the lead-in leaves out for a Death its chain doesn't lead to; one that ended on that tic is told of it, if it ran.
	const bool bFirst = flight.bDied && (steps > 0) && (pFirst != NULL) && (pFirst == pActor->SpawnState) && ms_SpawnRunsOwn(pActor)
		&& IsSpawnerState(pFirst) && ms_ParamsSafe(pFirst) && (pFirst->FuaClientSetup == 0)
		&& (ComputeMsRanClock(*pRing, (const FState*)pFirst) == SNAP_MS_NORUN);
	if (steps <= 0)
		return;
	pActor->tics = flight.bDied ? ComputeMsReplayTics(createdTics, flight.told.cut) : ms_SpawnStay(id, pActor, createdTics, pWire, pose);
	pRing->clockTic = flight.bDied ? flight.told.origin - 1 : clock - steps;
	// [Kaori-Chani] A dead one's actions read the missile it was.
	const ActorFlags flags = pActor->flags;
	const fixed_t vel[3] = { pActor->velx, pActor->vely, pActor->velz };
	if (flight.bDied)
	{
		const fixed_t* const m = flight.told.muzzle;
		const fixed_t* const t = flight.told.told;
		pActor->flags |= MF_MISSILE;
		pActor->velx = (t[0] - m[0]) / flight.told.tics;
		pActor->vely = (t[1] - m[1]) / flight.told.tics;
		pActor->velz = (t[2] - m[2]) / flight.told.tics;
	}
	g_msFresh = true;
	const bool bAlive = (bFirst == false) || ms_SpawnAt(pActor, id, pFirst, flight.told.origin, 0, true);
	if (bFirst && bAlive)
		ComputeMsPush(*pRing, pFirst, gametic, ComputeMsFirstEntry(flight.told.origin, flight.told.cut), true);
	if (bAlive)
		ghost_AdvanceAnim(pActor, steps, pRing, false, pRing->clockTic + steps);
	g_msFresh = false;
	if ((flight.bDied == false) || (bAlive == false))
		return;
	pActor->flags = flags;
	pActor->velx = vel[0];
	pActor->vely = vel[1];
	pActor->velz = vel[2];
	pRing->clockTic = clock;
}

// [Kaori-Chani] Where each player's mirror ended its last tic, by which it moved this one: its
// PrevX can be its place too, as a fill late in the tic starts it at the tic's end.
struct GhostSpeedAt
{
	const AActor*	pMirror;
	fixed_t			x, y;
};
static GhostSpeedAt g_speedAt[MAXPLAYERS];

// [Kaori-Chani] A player's speed trail, which their hidden pawn's Tick would leave: every other tic
// by the pawn's powerup and velocity, where the mirror that moved this tic is drawn.
static void ghost_DeriveSpeedTrail(unsigned int id, AActor* pMirror)
{
	if ((id == 0) || (id > (unsigned int)MAXPLAYERS))
		return;
	GhostSpeedAt& at = g_speedAt[id - 1];
	const bool bMoved = (at.pMirror == pMirror) && ((at.x != pMirror->x) || (at.y != pMirror->y));
	at.pMirror = pMirror;
	at.x = pMirror->x;
	at.y = pMirror->y;
	if ((level.time & 1) || (bMoved == false))
		return;
	// [Kaori-Chani] Not behind a player drawn faint or not at all, whom a trail would give away.
	if ((pMirror->alpha < OPAQUE) || ((pMirror->renderflags & RF_INVISIBLE) != 0))
		return;
	APlayerPawn* const pPawn = players[id - 1].mo;
	if ((pPawn == NULL) || ((pPawn->STFlags & STFL_SNAPGHOSTHIDDEN) == 0))
		return;
	for (AInventory* pItem = pPawn->Inventory; pItem != NULL; pItem = pItem->Inventory)
	{
		if (pItem->IsKindOf(RUNTIME_CLASS(APowerSpeed))
			&& ((static_cast<APowerSpeed*>(pItem)->SpeedFlags & PSF_NOTRAIL) == 0))
		{
			// [Kaori-Chani] Faded once at once, as a pawn's own is by the thinkers still to run.
			AActor* const pTrail = APowerSpeed::SpawnTrail(pPawn, pMirror);
			if (pTrail != NULL)
				pTrail->Tick();
			return;
		}
	}
}

// [MGOOOOOO] Who tells whether a burrowing mirror's flight meets a face the server's missile stops at (SetMirrorStopsAhead).
static zx::netsnapshot::MirrorStopsAheadFn g_mirrorStopsAhead = NULL;

void zx::netsnapshot::SetMirrorStopsAhead(MirrorStopsAheadFn stops)
{
	g_mirrorStopsAhead = stops;
}

// [MGOOOOOO] Whether an extrapolated mirror of a burrowing class meets, within its cap, a face the server's missile stops at, asked once a record.
static bool ghost_StopsAhead(AActor * pActor, const SnapGhostPose & pose)
{
	// [Kaori-Chani] The mirror's own burrow flags, as its stops read them (ComputeStopWord), a word
	// the module forces none of.
	if (!(ComputeStopWord(SNAPFW_FUAFLAGS, pActor->fua_flags, pActor->GetDefault()->fua_flags, 0)
		& FUAF_CANBURROW) || (g_mirrorStopsAhead == NULL))
		return false;
	const fixed_t pos[3] = { pose.ox, pose.oy, pose.oz };
	const fixed_t vel[3] = { pose.vx, pose.vy, pose.vz };
	return g_mirrorStopsAhead(pActor, pos, vel, (double)pose.exCapMS * TICRATE / 1000.0);
}

// An id is handed out again, so a set left here would dress whatever takes it next.
// [Doruk-Aksoy] What the server told this client of an id: forgotten as its mirror leaves, and by fua_csnap_remake for one already gone.
static void ghost_ForgetTold(unsigned int id)
{
	g_ghostProps.Remove(id);
	g_ghostWords.Remove(id);
	g_ghostTiming.Remove(id);
	g_uvMirrors.Remove(id);
	g_ghostAlpha[id] = 0;
	g_ghostSprite[id].held = 0;
	g_ghostMarine[id] = 0;
	g_bodySkins.Remove(id);
	g_toldWorn[id] = 0;
	g_wasHeld[id] = 0;
}

// [MGOOOOOO] Ends the legacy copy of an actor whose mirror has left, as the server has it no more: false where it stays, for inventory.
static bool ghost_EndCopy(AActor* pCopy)
{
	if (ComputeLeaveDestroysLegacy(pCopy->IsKindOf(RUNTIME_CLASS(AInventory))))
	{
		pCopy->Destroy();
		return true;
	}
	// [Doruk-Aksoy] Inventory ticks again, undrawn, for the pickup commands to take.
	pCopy->renderflags |= RF_INVISIBLE;
	pCopy->STFlags &= ~STFL_SNAPGHOSTHIDDEN;
	return false;
}

// [MGOOOOOO] How long after a mirror left its actor's spawn command may still come, as one sent again after a loss does.
static const unsigned int GHOST_LATE_COPY_MS = 10000;

AActor* zx::netsnapshot::TakeLateCopy(AActor* pCopy)
{
	if ((pCopy == NULL) || (g_drawnClass[pCopy->NetID] == 0) || (g_drawnClass[pCopy->NetID] != pCopy->GetClass()->getActorNetworkIndex())
		|| (LeftWithin(pCopy->NetID, GHOST_LATE_COPY_MS) == false))
		return pCopy;
	return ghost_EndCopy(pCopy) ? NULL : pCopy;
}

// [Kaori-Chani] Destroys a mirror whose ghost left, and its legacy copy and everything kept by its
// id, which a later occupant of the id must not inherit; a remake's legacy copy is the new one's.
static void ghost_DestroyLeft(unsigned int id, bool bRemake = false)
{
		{
			bool bResolved = false, bChanged = false;
			if ((GhostTarget(id, bResolved, bChanged) != 0) && (bResolved == false)
				&& (ghost_IsMonster(g_mirror[id]) == false))
				++g_tgtNever;
		}
		// [Doruk-Aksoy] The legacy copy of an actor the server removed goes with it; left hidden it outlived the server's for good, as an exploded rocket did (netbroadcast), since a client never explodes a server's missile itself.
		AActor* pLeft = g_ActorNetIDList.findPointerByID((unsigned short)id);
		// [MGOOOOOO] One spawned behind the mirror since, by a command sent again, counts as hidden too, which only the next frame would do.
		const bool bLeftHidden = (pLeft != NULL) && (pLeft != g_mirror[id]) && (pLeft->player == NULL)
			&& ((pLeft->STFlags & STFL_SNAPGHOSTHIDDEN) || (pLeft->fua_spawnTic >= g_mirror[id]->fua_spawnTic));
		// [Kaori-Chani] Not on a remake, whose id's legacy copy stays hidden for the new mirror.
		// [MGOOOOOO] Nor a living player's, kept from who isn't to see them, which whoever then watches them looks from.
		if ((bRemake == false) && ((pLeft == NULL) || (pLeft->player == NULL) || (pLeft->health <= 0)))
			ghost_ShowLegacy(id, false);
		if (bLeftHidden && (bRemake == false))
			ghost_EndCopy(pLeft);
		// [MGOOOOOO] A dead player's, whose body broke, or it floats on where the head does, unseen but there to be shot (netskullwatch).
		else if ((bRemake == false) && (pLeft != NULL) && (pLeft != g_mirror[id]) && (pLeft->player != NULL) && (pLeft->health <= 0))
			PutAwayBody(pLeft);
		ghost_ForgetTold(id);
		// [Kaori-Chani] Its kept models too, when a leave or a remake and not a reset took it.
		if (bRemake || LeftWithin(id, 0xFFFFFFFFu))
			g_keptModels.erase(id);
		// [Kaori-Chani] What it ran stays for one made again for the same actor (ms_NewOccupant).
		g_msAgain[id] = g_mirrorGen[id];
		ms_LeaveRuns(id, g_mirrorGen[id]);
		g_mirrorIdOf.Remove(g_mirror[id]);
		// Unpin before destroying (see ghost_CreateMirror): a mirror whose
		// ghost has genuinely left should be collectable again.
		g_mirror[id]->ObjectFlags &= ~OF_Fixed;
		g_mirror[id]->Destroy();
		g_mirror[id] = NULL;
		ms_Forget(id);
		--g_mirrorCount;
}

// [Kaori-Chani] Puts a held mirror where its hold has it this tic, sliding from `prev`.
static void ghost_PutHeld(AActor* pActor, const fixed_t pos[3], const fixed_t prev[3])
{
	if ((pActor->x != pos[0]) || (pActor->y != pos[1]) || (pActor->z != pos[2]))
	{
		pActor->UnlinkFromWorld();
		pActor->x = pos[0];
		pActor->y = pos[1];
		pActor->z = pos[2];
		pActor->LinkToWorld();
	}
	pActor->PrevX = prev[0];
	pActor->PrevY = prev[1];
	pActor->PrevZ = prev[2];
}

// [Kaori-Chani] Whether a leave has been drawn to its end: past the tic of the last record, one tic
// slid to where it told, or there already.
static bool ghost_LeftHome(const AActor * pActor, const GhostHeldLeave * pHeld,
	const SnapWatchRecord & last, bool bPast)
{
	if (bPast == false)
		return false;
	if ((pHeld != NULL) && (pHeld->homeTic != 0))
		return pHeld->homeTic != gametic;
	return (pActor->x == last.told[0]) && (pActor->y == last.told[1])
		&& (pActor->z == ComputeStandTurn(last.told[2], last.hang));
}

// [Kaori-Chani] A played player's leave: their mirror stays till it has been drawn where their last
// record told them, not a tic on, drawn only, as the server's player is gone.
static bool ghost_HoldPlayedLeave(unsigned int id)
{
	const int pl = (int)id - 1;
	const SnapWatch& w = g_played.at[pl];
	AActor * const pActor = g_mirror[id];
	GhostHeldLeave * pHeld = g_heldLeaves.CheckKey(id);
	SnapWatchRecord last, r;
	const bool bPast = (w.shown > w.newest);
	if ((ComputeWatchNewest(w, last) == false) || ghost_LeftHome(pActor, pHeld, last, bPast)
		|| ((bPast == false) && (ComputeWatchShown(w, r) == false)))
	{
		if (pHeld == NULL)
			ghost_LeaveLogDrop(id, "leaves, played out");
		else
		{
			ghost_LeaveLogEnd(id, "played out", *pHeld);
			g_heldLeaves.Remove(id);
		}
		return false;
	}
	if (pHeld == NULL)
	{
		pActor->flags = ActorFlags::FromInt(ComputeMirrorLifeFlags(pActor->flags,
			pActor->GetDefault()->flags, MF_SHOOTABLE | MF_SOLID, true));
		g_heldLeaves[id] = GhostHeldLeave();
		pHeld = g_heldLeaves.CheckKey(id);
		pHeld->startMS = NowMS();
		pHeld->bSlides = true;
	}
	const bool bNewTic = (g_slideTic == NULL) || (g_slideTic[id] != gametic);
	// [Kaori-Chani] From a tic's start, so one drawn part of the way on doesn't jump back.
	const bool bHome = bPast || (pHeld->homeTic != 0) || ((w.shown == w.newest) && bNewTic);
	const fixed_t want[3] = { bHome ? last.told[0] : r.at[0], bHome ? last.told[1] : r.at[1],
		bHome ? ComputeStandTurn(last.told[2], last.hang) : ghost_PlayedHeight(pl, pActor, r) };
	if (bHome && (pHeld->homeTic == 0))
		pHeld->homeTic = gametic;
	fixed_t pos[3] = { pActor->x, pActor->y, pActor->z };
	fixed_t prev[3] = { pActor->PrevX, pActor->PrevY, pActor->PrevZ };
	if (g_slideTic != NULL)
		g_slideTic[id] = gametic;
	ghost_PlaySlide(pl, false, bNewTic, want, pos, prev);
	++pHeld->frames;
	pHeld->lastX = pos[0];
	ghost_PutHeld(pActor, pos, prev);
	return true;
}

// [Kaori-Chani] Whether a mirror whose ghost left stays this frame, posed at the render time as a
// present one is; it runs nothing, as the frame's loop takes present ghosts alone.
static bool ghost_HoldLeave(unsigned int id, unsigned int renderMS)
{
	if ((id <= MAXPLAYERS) && (g_smoothInReset == false) && ghost_IsPlayed((int)id - 1))
		return ghost_HoldPlayedLeave(id);
	GhostHeldLeave * pHeld = g_heldLeaves.CheckKey(id);
	const bool bHeld = (pHeld != NULL);
	SnapGhostPose pose;
	if ((g_smooth == NULL) || g_smoothInReset || (SampleGhostLeft(id, renderMS, pose) == false))
	{
		if (bHeld)
		{
			ghost_LeaveLogEnd(id, "the sample failed", *pHeld);
			g_heldLeaves.Remove(id);
		}
		else
			ghost_LeaveLogDrop(id, (g_smooth == NULL) ? "leaves, no smoothing"
				: g_smoothInReset ? "leaves in a reset" : "leaves, its sample failing");
		return false;
	}
	GhostHeldLeave fresh;
	if (bHeld == false)
	{
		fresh.startMS = renderMS;
		fresh.delayMS = pose.posAheadMS;
		fresh.landedFrames = 0;
		fresh.frames = 0;
		fresh.lastX = g_mirror[id]->x;
		fresh.bSlides = false;
		fresh.homeTic = 0;
		pHeld = &fresh;
	}
	AActor * const pActor = g_mirror[id];
	// [Kaori-Chani] Whether it slides as a present one would, read before its fold as the frame's
	// loop reads it.
	const bool bSlides = (g_slideTic != NULL) && ghost_Slides(g_smooth[id], id, pose,
		nomonsterinterpolation && ((pActor->GetDefault()->flags3 & MF3_ISMONSTER) != 0));
	ghost_TakeStand(id, pose);
	SnapSmooth chain = g_smooth[id];
	fixed_t x = pose.x, y = pose.y, z = pose.z;
	ghost_FoldCopy(chain, id, pose, renderMS, x, y, z);
	const double dx = ((double)x - (double)pose.x) / 65536.0;
	const double dy = ((double)y - (double)pose.y) / 65536.0;
	const double dz = ((double)z - (double)pose.z) / 65536.0;
	const double owed = sqrt(dx * dx + dy * dy + dz * dz);
	// [Kaori-Chani] Where the copy draws it over its tic, against where the hold puts it, so one a
	// burst left short of its newest record waits for its drawn place too.
	const fixed_t at[3] = { x, y, z };
	fixed_t pos[3] = { pActor->x, pActor->y, pActor->z };
	fixed_t prev[3] = { pActor->PrevX, pActor->PrevY, pActor->PrevZ };
	const double drawnOff = ComputeLeaveDrawnOff(prev, pos, at);
	const bool bHolds = ComputeLeaveHolds(bHeld, pose.posAheadMS, owed, drawnOff,
		renderMS - pHeld->startMS, pHeld->delayMS, TICRATE, pHeld->landedFrames);
	if ((bHeld == false) && fua_csnap_leavelog)
	{
		fixed_t newX = 0;
		int posTic = 0;
		GhostNewestPos(id, newX, posTic);
		Printf("leavelog: id %u leaves at tic %d: newest x %.2f at tic %d, renderMS %u, posAheadMS "
			"%u, sampled x %.2f, offset %.2f (owed %.2f), drawn off %.2f, drawn x %.2f: %s\n", id,
			gametic, ghost_LogUnits(newX), posTic, renderMS, pose.posAheadMS,
			ghost_LogUnits(pose.x), ghost_LogUnits(x - pose.x), owed, drawnOff,
			ghost_LogUnits(g_mirror[id]->x), bHolds ? "held" : "never held");
	}
	if (bHolds == false)
	{
		if (bHeld)
		{
			ghost_LeaveLogEnd(id, (pHeld->landedFrames > 0) ? "landed" : "the cap", *pHeld);
			g_heldLeaves.Remove(id);
		}
		return false;
	}
	// [Kaori-Chani] Clears solid and shootable: the server's actor is gone, so the hold only draws.
	if (bHeld == false)
		pActor->flags = ActorFlags::FromInt(ComputeMirrorLifeFlags(pActor->flags,
			pActor->GetDefault()->flags, MF_SHOOTABLE | MF_SOLID, true));
	// [Kaori-Chani] Kept, as no packet folds a left ghost's chain again, so a record or event it
	// never folded glides once rather than starting again in every frame's copy.
	g_smooth[id] = chain;
	if (ComputeLeaveLanded(pose.posAheadMS, owed, drawnOff))
		++pHeld->landedFrames;
	++pHeld->frames;
	// [Kaori-Chani] One that slides goes on sliding home as a present slider does after the same
	// burst, over a tic and snapping past the slide's reach; any other lands where its fold is.
	if (bSlides)
	{
		const bool bNewTic = (g_slideTic[id] != gametic);
		g_slideTic[id] = gametic;
		ComputeSlideFrame(true, bNewTic, at, pose.posGapTics, pos, prev);
	}
	else
	{
		for (unsigned int a = 0; a < 3; ++a)
			pos[a] = prev[a] = at[a];
	}
	pHeld->lastX = pos[0];
	pHeld->bSlides = bSlides;
	if (bHeld == false)
		g_heldLeaves[id] = fresh;

	ghost_PutHeld(pActor, pos, prev);
	return true;
}

// [Kaori-Chani] An enter for a held mirror's id ends the hold before the frame, the id being
// reused: the old mirror goes, and the new occupant gets its own.
static void ghost_EndHeldLeaves()
{
	ZX_ZONE("ghost/held_leaves");
	TArray<unsigned int> ended;
	TMapIterator<unsigned int, GhostHeldLeave> it(g_heldLeaves);
	TMap<unsigned int, GhostHeldLeave>::Pair * pPair;
	while (it.NextPair(pPair))
	{
		if (GhostPresent(pPair->Key))
		{
			ghost_LeaveLogEnd(pPair->Key, "an enter", pPair->Value);
			ended.Push(pPair->Key);
		}
	}
	for (unsigned int e = 0; e < ended.Size(); ++e)
	{
		const unsigned int id = ended[e];
		g_heldLeaves.Remove(id);
		g_passMade.Push(id);
		if (g_mirror[id] == NULL)
			continue;
		ghost_DestroyLeft(id);
		for (unsigned int k = 0; k < g_mirrorIds.Size(); ++k)
		{
			if (g_mirrorIds[k] != id)
				continue;
			g_mirrorIds[k] = g_mirrorIds[g_mirrorIds.Size() - 1];
			unsigned int popped;
			g_mirrorIds.Pop(popped);
			break;
		}
	}
}

// [MGOOOOOO] What was told of the ones a script removed, and their kept models, forgotten as they leave.
static void ghost_ForgetScriptDropped()
{
	TArray<unsigned int> left;
	TMap<unsigned int, WORD>::Iterator it(g_scriptDropped);
	TMap<unsigned int, WORD>::Pair* pPair;
	while (it.NextPair(pPair))
		if ((GhostPresent(pPair->Key) == false) || (GhostOccupancy(pPair->Key) != pPair->Value))
			left.Push(pPair->Key);
	for (unsigned int k = 0; k < left.Size(); ++k)
	{
		const unsigned int id = left[k];
		g_scriptDropped.Remove(id);
		if (g_mirror[id] != NULL)
			continue;
		ghost_ForgetTold(id);
		if (GhostPresent(id) || LeftWithin(id, 0xFFFFFFFFu))
			g_keptModels.erase(id);
	}
}

// [Kaori-Chani] A mirror made for an occupant its id no longer holds goes before the frame, the new
// occupant getting its own, as a held one does above (B.11).
static void ghost_RemakeChanged()
{
	ZX_ZONE("ghost/remake");
	// [MGOOOOOO] And what was told of one a script removed goes as its actor leaves, as with any other.
	if (g_scriptDropped.CountUsed() != 0)
		ghost_ForgetScriptDropped();
	for (unsigned int k = 0; k < g_mirrorIds.Size(); )
	{
		const unsigned int id = g_mirrorIds[k];
		if ((g_mirror[id] == NULL) || (GhostOccupancy(id) == g_mirrorOccupancy[id]))
		{
			++k;
			continue;
		}
		// [Kaori-Chani] One whose id is another actor's already left all the same.
		unsigned int gen = 0;
		if (GhostGeneration(id, gen) && (gen != g_mirrorGen[id])
			&& (g_heldLeaves.CheckKey(id) == NULL))
			ms_RunLast(id, true);
		ghost_DestroyLeft(id, true);
		g_passMade.Push(id);
		g_mirrorIds[k] = g_mirrorIds[g_mirrorIds.Size() - 1];
		unsigned int popped;
		g_mirrorIds.Pop(popped);
	}
}

// [Kaori-Chani] The main loop's parts, in its order, each with a ghost/seg_ counter, the place's
// (kSegTier to kSegRelink) summed into ghost/seg_place, the wall's four into seg_place_wall, and
// the animation's two into seg_anim.
enum GhostSeg
{
	kSegFarCheck, kSegSample, kSegCreate, kSegPreSkip, kSegTier, kSegWallKeep, kSegWallSweep,
	kSegWallThings, kSegWall, kSegSmooth, kSegPlanes, kSegSlide, kSegRelink, kSegLooks,
	kSegAnimWalk, kSegAnimRun, kSegShow, kSegCount
};

// [Kaori-Chani] A run's sampled part times and marks, a mark adding the time since the last to its
// part while the mirror is one the run samples and telemetry times regions.
struct GhostSegClock
{
	int64_t ns[kSegCount] = {};
	int marks[kSegCount] = {};
	int64_t last = 0;
	long long markNs = 0;
	bool on = false;
	// [Kaori-Chani] The marks again by what their visit counts as, and the open visit's.
	int64_t visitNs[SNAP_VTIME_COUNT] = {};
	int visitMarks[SNAP_VTIME_COUNT] = {};
	int64_t openNs = 0;
	int openMarks = 0;
	SnapVisitTime visit = SNAP_VTIME_SKIP;
	// [Kaori-Chani] Whether the mirror is in its animation, and that is running what a state does.
	bool bAnim = false, bRun = false;

	// [Kaori-Chani] Ends the open visit, its marks going to what it counts as.
	void End()
	{
		visitNs[visit] += openNs;
		visitMarks[visit] += openMarks;
		openNs = 0;
		openMarks = 0;
		visit = SNAP_VTIME_SKIP;
		on = false;
	}
	void Start(bool bSampled)
	{
		End();
		on = bSampled && zx::telemetry::g_enabled;
		if (on)
			last = zx::telemetry::NowNs();
	}
	void Mark(GhostSeg seg)
	{
		if (on == false)
			return;
		const int64_t now = zx::telemetry::NowNs();
		ns[seg] += now - last;
		++marks[seg];
		openNs += now - last;
		++openMarks;
		last = now;
	}
};

// [Kaori-Chani] The run's clock, which a step deep in a mirror's animation marks too.
static GhostSegClock g_segs;

static bool ghost_RunTimeOpen()
{
	return g_segs.on && g_segs.bAnim && (g_segs.bRun == false);
}

static bool ghost_RunTimeStart()
{
	if (ghost_RunTimeOpen() == false)
		return false;
	g_segs.Mark(kSegAnimWalk);
	g_segs.bRun = true;
	return true;
}

static void ghost_RunTimeEnd(bool bStarted)
{
	if (bStarted == false)
		return;
	g_segs.Mark(kSegAnimRun);
	g_segs.bRun = false;
}

// [Kaori-Chani] An empty mark's cost in ns, SNAP_MARK_PROBES of them back to back on a clock of
// their own, 0 while regions aren't timed.
static long long ghost_MarkCostNs()
{
	GhostSegClock probe;
	probe.Start(true);
	const int64_t start = probe.last;
	for (int k = 0; k < SNAP_MARK_PROBES; ++k)
		probe.Mark(kSegSample);
	return ComputeMarkCostNs(probe.last - start, SNAP_MARK_PROBES);
}

// [Kaori-Chani] A timing counter in ms, registered on first use, for a part or a pass that is no
// scope of its own.
static zx::telemetry::Counter ghost_TimeCounter(const char * name)
{
	return zx::telemetry::Register(zx::telemetry::CounterSpec{ name, "ms",
		zx::telemetry::CounterKind::Time, 0 });
}

// [Kaori-Chani] A pass's start on telemetry's clock, 0 while regions aren't timed.
static int64_t ghost_SpanStart()
{
	return zx::telemetry::g_enabled ? zx::telemetry::NowNs() : 0;
}

// [Kaori-Chani] A pass from ghost_SpanStart into its counter, and the trace while one is captured.
static void ghost_SpanEnd(zx::telemetry::Counter counter, int64_t start)
{
	if (start != 0)
		zx::telemetry::Region(counter, start, zx::telemetry::NowNs());
}

// [Kaori-Chani] A run's sampled part times into their counters less their marks' cost, then
// SNAP_SEG_SAMPLE times over for the mirrors it didn't sample, ghost/seg_bias what came off.
static void ghost_SegFlush(const GhostSegClock & segs)
{
	static const zx::telemetry::Counter s_seg[kSegCount] = {
		ghost_TimeCounter("ghost/seg_farcheck"),
		ghost_TimeCounter("ghost/seg_sample"), ghost_TimeCounter("ghost/seg_create"),
		ghost_TimeCounter("ghost/seg_preskip"), ghost_TimeCounter("ghost/seg_place_tier"),
		ghost_TimeCounter("ghost/seg_place_wall_keep"),
		ghost_TimeCounter("ghost/seg_place_wall_sweep"),
		ghost_TimeCounter("ghost/seg_place_wall_things"),
		ghost_TimeCounter("ghost/seg_place_wall_clamp"),
		ghost_TimeCounter("ghost/seg_place_smooth"),
		ghost_TimeCounter("ghost/seg_place_planes"), ghost_TimeCounter("ghost/seg_place_slide"),
		ghost_TimeCounter("ghost/seg_place_relink"), ghost_TimeCounter("ghost/seg_looks"),
		ghost_TimeCounter("ghost/seg_anim_walk"), ghost_TimeCounter("ghost/seg_anim_run"),
		ghost_TimeCounter("ghost/seg_show") };
	static const zx::telemetry::Counter s_visit[SNAP_VTIME_COUNT] = {
		ghost_TimeCounter("ghost/visit_skip"), ghost_TimeCounter("ghost/visit_packet"),
		ghost_TimeCounter("ghost/visit_move"), ghost_TimeCounter("ghost/visit_rest"),
		ghost_TimeCounter("ghost/visit_sleep") };
	static const zx::telemetry::Counter s_place = ghost_TimeCounter("ghost/seg_place");
	static const zx::telemetry::Counter s_wall = ghost_TimeCounter("ghost/seg_place_wall");
	static const zx::telemetry::Counter s_anim = ghost_TimeCounter("ghost/seg_anim");
	static const zx::telemetry::Counter s_bias = ghost_TimeCounter("ghost/seg_bias");
	const double scale = (double)SNAP_SEG_SAMPLE / 1e6;
	long long place = 0, wall = 0, anim = 0, bias = 0;
	bool bPlaced = false, bWalled = false, bAnimated = false;
	for (int k = 0; k < kSegCount; ++k)
	{
		if (segs.marks[k] == 0)
			continue;
		const long long ns = ComputeSegNs(segs.ns[k], segs.marks[k], segs.markNs);
		zx::telemetry::Add(s_seg[k], (double)ns * scale);
		bias += segs.ns[k] - ns;
		if ((k >= kSegTier) && (k <= kSegRelink))
		{
			place += ns;
			bPlaced = true;
		}
		if ((k >= kSegWallKeep) && (k <= kSegWall))
		{
			wall += ns;
			bWalled = true;
		}
		if ((k == kSegAnimWalk) || (k == kSegAnimRun))
		{
			anim += ns;
			bAnimated = true;
		}
	}
	for (int k = 0; k < SNAP_VTIME_COUNT; ++k)
	{
		if (segs.visitMarks[k] != 0)
			zx::telemetry::Add(s_visit[k], (double)ComputeSegNs(segs.visitNs[k],
				segs.visitMarks[k], segs.markNs) * scale);
	}
	ZX_COUNT("ghost/anim_runs", "runs", segs.marks[kSegAnimRun] * SNAP_SEG_SAMPLE);
	if (bPlaced)
		zx::telemetry::Add(s_place, (double)place * scale);
	if (bWalled)
		zx::telemetry::Add(s_wall, (double)wall * scale);
	if (bAnimated)
		zx::telemetry::Add(s_anim, (double)anim * scale);
	if (bias != 0)
		zx::telemetry::Add(s_bias, (double)bias * scale);
}

// [Kaori-Chani] Where this client sees from this frame, for the tiers alone: its camera, and what
// that sees through portals and in mirrors, skyboxes and stacks (viewpoints.h).
static SnapViewSet g_camViews;

static void ghost_GatherCamViews(const AActor* pCam)
{
	SnapViewLimits limits;
	limits.cap = (unsigned int)MAX<int>(1, fua_csnap_views);
	limits.reach = fua_csnap_cull_far + GHOST_CULL_HYST;
	// [Kaori-Chani] Four until a setting for how deep portals are drawn is there to read.
	limits.portalDepth = SNAP_VIEW_DEPTH;
	limits.mirrorDepth = r_mirrors ? (unsigned int)MAX<int>(0, r_mirror_recursions) : 0;
	limits.stackDepth = SNAP_VIEW_STACKS;
	GatherViews(pCam, limits, g_camViews);
}

// [Kaori-Chani] A place's square distance in whole units from the nearest of those.
static long long ghost_CamDistSq(const AActor* pCam, fixed_t x, fixed_t y)
{
	const long long cdx = (long long)(x - pCam->x) >> FRACBITS;
	const long long cdy = (long long)(y - pCam->y) >> FRACBITS;
	if (g_camViews.count <= 1)
		return cdx * cdx + cdy * cdy;
	long long distSq = 0;
	ComputeNearestView(g_camViews.view, g_camViews.count, (long long)(x >> FRACBITS),
		(long long)(y >> FRACBITS), distSq);
	return distSq;
}

// [Kaori-Chani] ComputeFarSkipsEarly for a FAR mirror as its hot record has it, the camera's and
// the body's distances (pSelf NULL with collision off) measured from where it was last drawn.
static bool ghost_FarSkipsEarly(unsigned int id, const AActor *pCam, long long farIn,
	const AActor *pSelf, long long collideOut)
{
	const GhostHot & h = g_hot[id];
	if ((g_mirror[id] == NULL) || (h.tier != GTIER_FAR))
		return false;
	SnapFarEarly f;
	f.bStanding = true;
	f.bPlayer = (id <= MAXPLAYERS);
	f.bFar = true;
	f.bProbe = fua_csnap_missileprobe;
	f.bSolid = h.bSolid;
	f.camDistSq = ghost_CamDistSq(pCam, h.x, h.y);
	f.farIn = farIn;
	f.selfDistSq = -1;
	if (pSelf != NULL)
		f.selfDistSq = ghost_BodyDistSq(pSelf, h.x, h.y);
	f.collideOut = collideOut;
	f.bOffPhase = ((id & 1) != g_cullRotor);
	f.sinceTics = ComputeWalkSince(g_mirrorClock, h.animTic);
	f.framesSince = (int)(WORD)(g_ghostFrames - h.animFrame);
	return ComputeFarSkipsEarly(f);
}

// [Kaori-Chani] A rest's check: the mirror as a visit that changes nothing would leave it, and the
// window's checks, those that differed and the first of them.
static unsigned int g_restCheckId = 0;
static SnapRestPose g_restExpect;
static unsigned int g_restChecks = 0, g_restDiffs = 0, g_restFirst = 0;
static const PClass * g_restFirstType = NULL;
static unsigned int g_restSkipsWin = 0, g_restWakesWin = 0, g_restModelsWin = 0;

static void ghost_RestPose(unsigned int id, const AActor * p, SnapRestPose & out)
{
	memset(&out, 0, sizeof(out));
	const fixed_t at[3] = { p->x, p->y, p->z }, start[3] = { p->PrevX, p->PrevY, p->PrevZ };
	const fixed_t vel[3] = { p->velx, p->vely, p->velz };
	for (int a = 0; a < 3; ++a)
	{
		out.at[a] = at[a].Raw();
		out.start[a] = start[a].Raw();
		out.vel[a] = vel[a].Raw();
	}
	out.alpha = p->alpha.Raw();
	out.angle = p->angle;
	out.startAngle = p->PrevAngle;
	out.pitch = (unsigned int)p->pitch;
	SnapFlagWords fw;
	ReadFlagWords(p, fw.w);
	WORD mask = 0;
	DWORD digest = 0;
	SummarizeFlagWords(fw, mask, digest);
	out.flags = (unsigned int)p->flags ^ digest;
	out.renderflags = (unsigned int)p->renderflags ^ ((unsigned int)p->renderflags2 * 31u);
	out.effects = p->effects;
	out.state = p->state;
	out.sprite = p->sprite;
	out.frame = p->frame;
	out.tics = p->tics;
	const MsRing * const pRing = ms_RingOf(id);
	out.clock = (pRing != NULL) ? pRing->clockTic : 0;
}

// [Kaori-Chani] A mirror just woken for its check, as this fill's visit should leave it.
static void ghost_RestExpect(unsigned int id)
{
	const int owed = ComputeWalkSince(g_mirrorClock, g_hot[id].animTic);
	ghost_RestPose(id, g_mirror[id], g_restExpect);
	g_restExpect.tics = ComputeRestPaid(g_restExpect.tics, owed);
	g_restExpect.clock += (ms_RingOf(id) != NULL) ? owed : 0;
	// [Kaori-Chani] Its start where it stands, as the tics' starts it slept through would leave it.
	memcpy(g_restExpect.start, g_restExpect.at, sizeof(g_restExpect.start));
	g_restExpect.startAngle = g_restExpect.angle;
	g_restCheckId = id;
}

// [Kaori-Chani] And as it did, unless the far skip passed it over.
static void ghost_RestCompare()
{
	const unsigned int id = g_restCheckId;
	g_restCheckId = 0;
	if ((id == 0) || (g_mirror[id] == NULL) || (g_hot[id].animTic != (WORD)g_mirrorClock))
		return;
	SnapRestPose is;
	ghost_RestPose(id, g_mirror[id], is);
	++g_restChecks;
	const unsigned int parts = ComputeRestDiffers(g_restExpect, is);
	if (parts == 0)
		return;
	if (g_restDiffs++ > 0)
		return;
	g_restFirst = parts;
	g_restFirstType = g_mirror[id]->GetClass();
}

// [Kaori-Chani] The distances a resting mirror's tier and solidity are judged by.
struct GhostRestView
{
	const AActor *	pCam;		// [Kaori-Chani] NULL with the cull off
	const AActor *	pSelf;		// [Kaori-Chani] NULL with collision off
	SnapTierBands	bands;
	long long		collideIn, collideOut;
};

// [Kaori-Chani] What this run does with a mirror at rest, from its hot record alone: awake early
// where its tier or solidity would change, and only a tic fill looks at its time.
static SnapRestStep ghost_RestStep(unsigned int id, const GhostRestView & v, bool bFill)
{
	GhostHot & h = g_hot[id];
	bool bMoves = (v.pCam != NULL)
		&& (ComputeViewTier(h.tier, ghost_CamDistSq(v.pCam, h.x, h.y), v.bands) != (int)h.tier);
	bool bWant = false;
	if ((v.pSelf != NULL) && h.bCollides)
	{
		const long long distSq = ghost_BodyDistSq(v.pSelf, h.x, h.y);
		const bool bClass = (h.bSolid == 0) && (distSq <= v.collideIn)
			&& ghost_ClassCollides(GhostClassId(id));
		bWant = ComputeMirrorSolid(true, bClass, h.bSolid, distSq, v.collideIn, v.collideOut);
	}
	bMoves = bMoves || (bWant != (bool)h.bSolid);
	g_restWakes += bMoves ? 1u : 0u;
	if (bMoves || (bFill == false))
		return bMoves ? SNAP_REST_OVER : SNAP_REST_ON;
	const SnapRestStep step = ComputeRestStep(ComputeWalkSince(g_mirrorClock, h.animTic),
		h.restTics, h.restCheck);
	if (step == SNAP_REST_ON)
		h.restFill = g_restFill;
	return step;
}

// [Kaori-Chani] A visited mirror with nothing left to do falls asleep till its frame's end or its
// cap, which the fills then pass over.
static void ghost_TakeRest(unsigned int id, AActor * pActor, const SnapRestVisit & v)
{
	GhostHot & h = g_hot[id];
	const int rest = ComputeMayRest(v) ? ComputeRestTics(pActor->tics, ComputeRestCap(id)) : 0;
	if (rest == 0)
		return;
	// [Kaori-Chani] Nor over tics a freezer held, which its own clock, a few tics behind the
	// mirrors', still meets just after the freeze and a rest would pay as run.
	const MsRing * const pRing = ms_RingOf(id);
	if ((pActor->tics > 0) && (pRing != NULL)
		&& ghost_FreezeOver(pActor, pRing->clockTic, pRing->clockTic + rest))
		return;
	// [Kaori-Chani] A frame's tics are what its model blends by, so they can't stand still.
	if ((pActor->tics > 0) && (g_modelBlends != NULL) && g_modelBlends(pActor))
	{
		++g_restModels;
		return;
	}
	h.restTics = (BYTE)rest;
	h.restCheck = (BYTE)ComputeRestCheckAt(id, ++g_restTurn, rest, fua_csnap_restcheck);
	h.restFill = g_restFill;
	h.bLinked = ((pActor->flags & MF_NOBLOCKMAP) == 0);
	pActor->NetworkFlags |= NETFL_RESTING;
	++g_restCount;
}

// [Kaori-Chani] Whether mirrors may fall asleep this run, waking all where not or where something
// every visit reads has changed: a tic frozen since the last, a reset, or a setting.
static bool ghost_RestReady(bool bFill, bool bSmoothReset)
{
	static unsigned int s_stamp = 0;
	static int s_settings = 0;
	const int settings = (fua_csnap_rendercull ? 1 : 0) | (nomonsterinterpolation ? 2 : 0)
		| ((int)fua_csnap_localanim << 2) | ((int)LegacyLevel() << 8);
	bool bFrozen = false;
	for (int tic = MAX(g_restWas.clock, g_mirrorClock - SNAP_STALL_MOST) + 1;
		bFill && (tic <= g_mirrorClock); ++tic)
		bFrozen = bFrozen || ComputeFreezeFrozen(g_walkFreeze, tic);
	const bool bAllowed = fua_csnap_rest && (bFrozen == false) && (RecorderActive() == false)
		&& (fua_csnap_missileprobe == false) && (MissileLogOn() == false)
		&& (fua_csnap_loopcensus == false) && (fua_csnap_packetanim == false);
	const bool bMoved = bSmoothReset || (s_stamp != GhostFullStamp()) || (s_settings != settings);
	s_stamp = GhostFullStamp();
	s_settings = settings;
	if (bMoved || (bAllowed == false))
		ghost_WakeAll();
	// [Kaori-Chani] And each the packets since named, before anything of theirs runs.
	unsigned int n = 0;
	const unsigned int * const pTouched = PassTouchedIds(n);
	for (unsigned int k = 0; (g_restCount > 0) && (k < n); ++k)
		ghost_WakeRest(pTouched[k]);
	return bFill && bAllowed;
}

// [Kaori-Chani] Sets an id's bit in a pass list, listing it the first time it is set; the list is
// compacted after each run.
static void ghost_NoteListed(BYTE * pBits, TArray<unsigned int> & ids, unsigned int id, bool bOn)
{
	if (bOn && (pBits[id] == 0))
		ids.Push(id);
	pBits[id] = bOn ? 1 : 0;
}

// [Kaori-Chani] Notes whether a visited mirror's drawn place moves within the tic.
static void ghost_NoteDrift(unsigned int id, bool bDrifts)
{
	ghost_NoteListed(g_drift, g_driftIds, id, bDrifts);
}

// [Kaori-Chani] Notes the tics an advance left a mirror holding, and the run, for the next frame's.
static void ghost_NoteHeld(unsigned int id, int held)
{
	ghost_NoteListed(g_held, g_heldIds, id, held > 0);
	g_heldTics[id] = (WORD)((held > 0) ? held : 0);
	g_heldRun[id] = g_ghostFrames;
}

// [Kaori-Chani] A skip that leaves the whole mirror as it is, a far skip or no sample, answers for
// its held tics, which ghost/held_unpaid then leaves out.
static void ghost_HeldSkipped(unsigned int id)
{
	if (g_held[id] != 0)
		g_heldRun[id] = g_ghostFrames;
}

// [Kaori-Chani] A pass list down to the ids still set with a mirror, each once.
static void ghost_CompactListed(BYTE * pBits, TArray<unsigned int> & ids)
{
	unsigned int kept = 0;
	for (unsigned int k = 0; k < ids.Size(); ++k)
	{
		const unsigned int id = ids[k];
		if ((pBits[id] == 1) && (g_mirror != NULL) && (g_mirror[id] != NULL))
		{
			pBits[id] = 2;
			ids[kept++] = id;
		}
		else if (pBits[id] != 2)
			pBits[id] = 0;
	}
	ids.Resize(kept);
	for (unsigned int k = 0; k < kept; ++k)
		pBits[ids[k]] = 1;
}

// [Kaori-Chani] Lists a present id for this packet pass, once, as the full pass visits only those,
// with each reason it was listed for.
static void ghost_AddVisit(unsigned int id, BYTE why)
{
	if ((id >= SNAP_MAXID) || (GhostPresent(id) == false))
		return;
	if (g_visitPass[id] == g_visitRound)
	{
		g_visitWhy[id] |= why;
		return;
	}
	g_visitPass[id] = g_visitRound;
	g_visitWhy[id] = why;
	g_visitIds.Push(id);
}

// [Kaori-Chani] A packet pass's visits: the ids touched since the last run, the drifting, the made
// and those holding tics.
static unsigned int ghost_BuildVisits()
{
	++g_visitRound;
	g_visitIds.Clear();
	unsigned int n = 0;
	const unsigned int * const pTouched = PassTouchedIds(n);
	for (unsigned int k = 0; k < n; ++k)
		ghost_AddVisit(pTouched[k], SNAP_VISIT_TOUCHED);
	for (unsigned int k = 0; k < g_driftIds.Size(); ++k)
		ghost_AddVisit(g_driftIds[k], SNAP_VISIT_DRIFTING);
	for (unsigned int k = 0; k < g_passMade.Size(); ++k)
		ghost_AddVisit(g_passMade[k], SNAP_VISIT_REMADE);
	for (unsigned int k = 0; k < g_heldIds.Size(); ++k)
		ghost_AddVisit(g_heldIds[k], SNAP_VISIT_HELD);
	return g_visitIds.Size();
}

// [Kaori-Chani] A mirror as fua_csnap_passcheck compares it: its pose, its anchored start, its
// looks, and its animation's clock, which tells a catch-up owed to its next visit.
struct GhostCheckPose
{
	fixed_t		x, y, z, px, py, pz, alpha;
	FState *	state;
	const PClass * type;
	WORD		sprite, animTic, synced, held;
	BYTE		frame, tier;
	bool		bTaken;
	// [Kaori-Chani] Its walk's own clock, its ring's, where it has one.
	bool		bRing;
	int			walkClock;
};
static GhostCheckPose * g_checkSnap = NULL;
static TArray<unsigned int> g_checkIds;

// [Kaori-Chani] Every mirror as the packet pass left it, before the check's full round.
static void ghost_CheckTake()
{
	if (g_checkSnap == NULL)
	{
		g_checkSnap = new GhostCheckPose[SNAP_MAXID];
		memset(g_checkSnap, 0, SNAP_MAXID * sizeof(GhostCheckPose));
	}
	g_checkIds.Clear();
	for (unsigned int k = 0; k < g_mirrorIds.Size(); ++k)
	{
		const unsigned int id = g_mirrorIds[k];
		const AActor * const p = g_mirror[id];
		if (p == NULL)
			continue;
		GhostCheckPose & c = g_checkSnap[id];
		c.x = p->x; c.y = p->y; c.z = p->z;
		c.px = p->PrevX; c.py = p->PrevY; c.pz = p->PrevZ;
		c.alpha = p->alpha;
		c.state = p->state;
		c.sprite = (WORD)p->sprite;
		c.frame = (BYTE)p->frame;
		c.animTic = g_hot[id].animTic;
		c.type = p->GetClass();
		c.synced = (g_mirrorSyncedState != NULL) ? g_mirrorSyncedState[id] : 0;
		c.tier = g_hot[id].tier;
		c.held = (g_held[id] != 0) ? g_heldTics[id] : 0;
		const MsRing * const pRing = ms_RingOf(id);
		c.bRing = (pRing != NULL);
		c.walkClock = (pRing != NULL) ? pRing->clockTic : 0;
		c.bTaken = true;
		g_checkIds.Push(id);
	}
}

// [Kaori-Chani] The mirror clock's tics past the confirmed tic, the newest told's less one.
static int ghost_ClockPast()
{
	return g_mirrorClock - (NewestGameTic() - 1);
}

// [Kaori-Chani] One mirror drawn otherwise counted by its parts (SNAP_CHECK_*), the first noted
// with its class, its visit, its tier, whether the full round set it a record, its held tics, and
// its walk's clock as the packet pass left it.
static void ghost_CheckDiffer(unsigned int id, unsigned int parts, const PClass * pType, int tier,
	bool bRecord, unsigned int heldTics = 0, unsigned int paidTics = 0, unsigned int heldAfter = 0,
	const GhostCheckPose * pTaken = NULL)
{
	++g_checkDiffs;
	g_checkPose += ((parts & SNAP_CHECK_POSE) != 0) ? 1u : 0u;
	g_checkAnchor += ((parts & SNAP_CHECK_ANCHOR) != 0) ? 1u : 0u;
	g_checkLooks += ((parts & SNAP_CHECK_LOOKS) != 0) ? 1u : 0u;
	if (g_checkFirstId != 0)
		return;
	g_checkFirstId = id;
	g_checkFirst.type = pType;
	g_checkFirst.parts = parts;
	g_checkFirst.why = (g_visitPass[id] == g_visitRound) ? (int)g_visitWhy[id] : -1;
	g_checkFirst.tier = tier;
	g_checkFirst.bRecord = bRecord;
	g_checkFirst.heldTics = heldTics;
	g_checkFirst.paidTics = paidTics;
	g_checkFirst.heldAfter = heldAfter;
	g_checkFirst.clockPast = ghost_ClockPast();
	g_checkFirst.bWalk = (pTaken != NULL) && pTaken->bRing;
	if (g_checkFirst.bWalk == false)
		return;
	g_checkFirst.walkPast = pTaken->walkClock - (NewestGameTic() - 1);
	// [Kaori-Chani] The mirror's tic as a whole tic, from the clock and its WORD.
	g_checkFirst.walkAhead = pTaken->walkClock
		- (g_mirrorClock - (int)(WORD)((WORD)g_mirrorClock - pTaken->animTic));
}

// [Kaori-Chani] The full round against the pass: one only either has, or drawn otherwise, differs,
// unless only the looks differ on an unvisited mirror whose clock the full round moved.
static void ghost_CheckCompare()
{
	// [Kaori-Chani] A mirror only one round has counts in every part.
	const unsigned int oneRound = SNAP_CHECK_POSE | SNAP_CHECK_ANCHOR | SNAP_CHECK_LOOKS
		| SNAP_CHECK_ONEROUND;
	++g_checkRuns;
	for (unsigned int k = 0; k < g_mirrorIds.Size(); ++k)
	{
		const unsigned int id = g_mirrorIds[k];
		const AActor * const p = g_mirror[id];
		if ((p != NULL) && (g_checkSnap[id].bTaken == false))
			ghost_CheckDiffer(id, oneRound, p->GetClass(), g_hot[id].tier, false);
	}
	for (unsigned int k = 0; k < g_checkIds.Size(); ++k)
	{
		const unsigned int id = g_checkIds[k];
		GhostCheckPose & c = g_checkSnap[id];
		c.bTaken = false;
		const AActor * const p = g_mirror[id];
		if (p == NULL)
		{
			ghost_CheckDiffer(id, oneRound, c.type, c.tier, false);
			continue;
		}
		const bool bPose = (p->x != c.x) || (p->y != c.y) || (p->z != c.z);
		const bool bAnchor = (p->PrevX != c.px) || (p->PrevY != c.py) || (p->PrevZ != c.pz);
		const unsigned int parts = (bPose ? SNAP_CHECK_POSE : 0u)
			| (bAnchor ? SNAP_CHECK_ANCHOR : 0u)
			| ((p->state != c.state) ? SNAP_CHECK_STATE : 0u)
			| (((WORD)p->sprite != c.sprite) ? SNAP_CHECK_SPRITE : 0u)
			| (((BYTE)p->frame != c.frame) ? SNAP_CHECK_FRAME : 0u)
			| ((p->alpha != c.alpha) ? SNAP_CHECK_ALPHA : 0u);
		if (parts == 0)
			continue;
		// [Kaori-Chani] Held tics the packet pass left, which the full round paid a frame early.
		const unsigned int heldAfter = (g_held[id] != 0) ? g_heldTics[id] : 0;
		const unsigned int paid = (WORD)(g_hot[id].animTic - c.animTic);
		const bool bRecord = (g_mirrorSyncedState != NULL)
			&& (g_mirrorSyncedState[id] != c.synced);
		if (ComputeCheckHeldPaid(parts, c.held, heldAfter, paid, ghost_ClockPast(), bRecord))
		{
			++g_checkHeldPaid;
			continue;
		}
		if ((bPose == false) && (bAnchor == false) && (g_visitPass[id] != g_visitRound)
			&& (g_hot[id].animTic != c.animTic))
			++g_checkWaits;
		else
			ghost_CheckDiffer(id, parts, c.type, c.tier, bRecord, c.held, paid, heldAfter, &c);
	}
}

// [Kaori-Chani] How every GhostFrame run ends, a skipped one too: what rides a mirror onto its
// pose, point sounds onto their mirrors, and the report once its window is up.
static void ghost_FrameTail()
{
	// [Doruk-Aksoy] Every mirror is posed now, so what rides one moves onto the pose this fill
	// draws.
	if (g_mirrorsPosed != NULL)
	{
		ZX_ZONE("ghost/posed");
		g_mirrorsPosed();
	}

	// After this frame's mirrors exist, so a sound finds the one just created.
	ghost_AttachPointSounds();

	// [Kaori-Chani] Both at NowMS's width, so the subtraction wraps with it; widening to
	// 64 bits first breaks that.
	const unsigned int nowMS2 = NowMS();
	if (g_ghostReportMS == 0)
		g_ghostReportMS = nowMS2;
	const unsigned int reportMS = (fua_snap_stats > 0) ? (unsigned int)fua_snap_stats * 1000 : 5000;
	if ((nowMS2 - g_ghostReportMS) >= reportMS)
	{
		ZX_ZONE("ghost/report");
		g_ghostReportQuiet = (fua_snap_stats <= 0);
		ghost_Report();
		g_ghostReportQuiet = false;
		g_ghostReportMS = nowMS2;
	}
}

bool zx::netsnapshot::ServerTellsFreeze()
{
	// [MGOOOOOO] From level 2 on, where another player's hidden pawn no longer runs the powerup that would.
	return (NETWORK_GetState() == NETSTATE_CLIENT) && g_ghostsOn
		&& (LegacyLevel() >= SNAPLEGACY_ANIM);
}

// [Kaori-Chani] Puts right the tics walked on a guess the server has since told otherwise of: each
// mirror's frame by those it walked itself, so none acts on a tic the server was held on.
static void ghost_MendFreeze()
{
	const SnapFreezeHist & told = ClientFreeze();
	const int from = ComputeFreezeDiffers(told, g_walkFreeze);
	if (from == g_walkFreeze.last)
		return;
	ghost_WakeAll();
	for (unsigned int k = 0; k < g_mirrorIds.Size(); ++k)
	{
		const unsigned int id = g_mirrorIds[k];
		AActor * const pActor = g_mirror[id];
		if ((pActor == NULL) || (g_wasHeld[id] != 0)
			|| ghost_ClassFreezeExempt(id, pActor->GetClass()))
			continue;
		const MsRing * const pRing = ms_RingOf(id);
		const int clock = (pRing != NULL) ? pRing->clockTic
			: g_mirrorClock - ComputeWalkSince(g_mirrorClock, g_hot[id].animTic);
		pActor->tics = ComputeFreezeMended(pActor->tics,
			ComputeFreezeOwed(told, g_walkFreeze, from, MIN(clock, g_walkFreeze.last)));
	}
	ComputeFreezeRetake(g_walkFreeze, told, from);
}

// [Kaori-Chani] Takes each tic the mirrors' clock has reached since as told or guessed, and gives
// the level the newest one's freeze, which everything else this client runs goes by.
static void ghost_TakeFreeze()
{
	// [Kaori-Chani] A clock put back or far on is another stream's, whose tics start over.
	if ((g_mirrorClock < g_walkFreeze.last)
		|| (g_mirrorClock - g_walkFreeze.last > SNAP_STALL_MOST))
	{
		ComputeFreezeReset(g_walkFreeze);
		ComputeFreezeReset(g_levelFreeze);
	}
	else
		ghost_MendFreeze();
	for (int tic = g_walkFreeze.bHave ? g_walkFreeze.last + 1 : g_mirrorClock;
		tic <= g_mirrorClock; ++tic)
	{
		ComputeFreezeNote(g_walkFreeze, tic, ComputeFreezeFrozen(ClientFreeze(), tic));
		const bool bSkip = ComputeFreezeWalk(ClientFreeze(), g_levelFreeze, tic, g_levelDebt);
		ComputeFreezeNote(g_levelFreeze, tic, bSkip);
	}
	if (ServerTellsFreeze() == false)
		return;
	if (ComputeFreezeFrozen(g_levelFreeze, g_mirrorClock))
		level.flags2 |= LEVEL2_FROZEN;
	else
		level.flags2 &= ~LEVEL2_FROZEN;
}

void zx::netsnapshot::GhostFrame()
{
	// The hooks, here as this runs before any ghost is sampled.
	static bool s_hooksInstalled = false;
	if (s_hooksInstalled == false)
	{
		SetLawGravity(LawAt);
		SetRiddenLookup(ghost_Ridden);
		SetHomingLookup(ghost_Homing);
		SetFreezeExemptLookup(ghost_FreezeExempt);
		SetStandLookup(ghost_StandHeight);
		SetLeadLookup(ghost_LeadRecord);
		SetAnimatesLookup(ghost_MirrorAnimates);
		SetPSpriteSink(ghost_TakePSprite);
		SetPropsSink(ghost_ApplyProps);
		SetDetourSink(ghost_TakeDetour);
		s_hooksInstalled = true;
	}

	// Every frame, ahead of the gate, as consoleplayer changes on a reconnect.
	SetLocalPlayerId(IDList<AActor>::reservedIDForPlayer(consoleplayer));
	// [MGOOOOOO] Ahead of it too, as a joiner's copies run their first tics before any snapshot comes.
	g_bSnapCopyWatch = NETWORK_InClientMode();

	const tictime_raw_t ghostStartRaw = TIC_GetRawCounter();
	unsigned int nNear = 0, nMid = 0, nFar = 0;	// this frame's per-tier counts
	unsigned int nRelink = 0, nCreate = 0;		// SetOrigin + CreateMirror this frame
	unsigned int nRecreate = 0;					// diag: creates that were recreates
	// [Kaori-Chani] Far mirrors skipped, those of them before their sample, and mirrors with a
	// ring, for the ghost/ counts.
	unsigned int nFarSkip = 0, nEarlyFar = 0, nRing = 0;
	// [Kaori-Chani] The visits whose animation waited for the tic (ComputeAnimDue).
	unsigned int nAnimHeld = 0;
	// [Kaori-Chani] A tic fill's visits, those to a resting mirror (ComputeTicIdle), and the
	// touched ids a far skip passed over.
	unsigned int nTicVisits = 0, nTicIdle = 0, nTouchedFar = 0;
	// [Kaori-Chani] Mirrors traced for the wall clamp, their full sweeps and the records that
	// reused their stops, and the reuse's tolerance this run.
	unsigned int nWallTraced = 0, nWallSweep = 0, nWallReuse = 0, nWallRest = 0;
	const int wallTol = (fua_csnap_wallreuse < 0) ? 0
		: ((fua_csnap_wallreuse > 8) ? 8 : (int)fua_csnap_wallreuse);

	// sample GC allocation this frame for the pressure probe.
	{
		const size_t a = GC::AllocBytes;
		if (!g_gcAllocSeen) { g_gcAllocMin = g_gcAllocMax = a; g_gcAllocSeen = true; }
		else { if (a < g_gcAllocMin) g_gcAllocMin = a; if (a > g_gcAllocMax) g_gcAllocMax = a; }
	}

	if (g_ghostsOn == false)
	{
		if (g_mirrorCount != 0)
			GhostClearAll();
		return;
	}

	// [Kaori-Chani] A pass at the last full run's gametic with no input since would pose each
	// mirror as that run did, so only the tail runs, unless a recording keeps every frame.
	const unsigned int inputStamp = GhostInputStamp();
	const bool bNothingNew = ComputeGhostNothingNew(g_bGhostRan, g_ghostRunTic, gametic,
		g_ghostRunStamp, inputStamp);
	if (bNothingNew)
		++g_ghostNothingNew;
	if (bNothingNew && (fua_csnap_noskip == false) && (RecorderActive() == false))
	{
		++g_ghostSkips;
		ghost_FrameTail();
		return;
	}
	// [Kaori-Chani] Whether this run is at the last one's gametic, before the key below moves.
	const bool bSameTic = g_bGhostRan && (gametic == g_ghostRunTic);
	// [Kaori-Chani] This run's key, which the next compares with its own.
	g_bGhostRan = true;
	g_ghostRunTic = gametic;
	g_ghostRunStamp = inputStamp;

	ghost_Init();

	// Everything is sampled at now on the deltas' clock, once a frame.
	const unsigned int renderMS = NowMS();

	// [Kaori-Chani] The tic's end on that clock, and this frame's fraction of it: r_TicFrac
	// is set after the fill, so reading it here would give the frame before.
	uint32 ticEnd32 = 0;
	fixed_t ticFracNow = I_GetTimeFrac(&ticEnd32);
	unsigned int tickEndMS = (unsigned int)ticEnd32;
	// [Kaori-Chani] A take-back's fill runs before its frames' tic is saved, and reads that tic.
	if (zx::handoff::TakeBackFill())
		ComputeTakeBackTic(tickEndMS, renderMS, TICRATE, ticFracNow, tickEndMS);
	const fixed_t ticFrac = (cl_capfps || r_NoInterpolate) ? (fixed_t)FRACUNIT : ticFracNow;

	// [Kaori-Chani] Whether the smoothing starts over this run, which every mirror then draws.
	bool bSmoothReset = false;
	// Smoothing restarts with the stream and around a map reset.
	if (g_smooth != NULL)
	{
		const bool bInReset = MoverInReset();
		if ((StreamEpoch() != g_smoothEpoch) || (bInReset != g_smoothInReset))
		{
			memset(g_smooth, 0, SNAP_MAXID * sizeof(SnapSmooth));
			ghost_ForgetStands();
			g_smoothEpoch = StreamEpoch();
			bSmoothReset = true;
		}
		g_smoothInReset = bInReset;
	}

	// A mirror never ticks, so its slide ends here at each new tic.
	if (gametic != g_slideFrameTic)
	{
		ZX_ZONE("ghost/slide");
		g_slideFrameTic = gametic;
		// [Kaori-Chani] The trusted clock model's tic now and its arrivals' spread, which flagged
		// looks are shown behind.
		double looksModelTic = 0.0, looksSpread = 0.0;
		const bool bLooksModel = ClockFitTicAt(tickEndMS, looksModelTic, looksSpread);
		// [Kaori-Chani] The model's trust where it changes, for fua_snap_debug_jumplog.
		if (bLooksModel != g_bLooksModelWas)
		{
			g_bLooksModelWas = bLooksModel;
			if (fua_snap_debug_jumplog)
				Printf("[jumpdraw] gametic %d looks model trusted %d\n", gametic,
					bLooksModel ? 1 : 0);
		}
		for (unsigned int k = 0; k < g_mirrorIds.Size(); ++k)
		{
			// [Kaori-Chani] One at rest starts where it stands and makes nothing here
			// (ghost_TakeRest), its actor left unread.
			if (g_hot[g_mirrorIds[k]].restTics != 0)
				continue;
			AActor * const pM = g_mirror[g_mirrorIds[k]];
			if (pM == NULL)
				continue;
			// [Kaori-Chani] A fast trail or a rocket's smoke, along the drawn advance ending here.
			ghost_DeriveTrail(g_mirrorIds[k], pM);
			ghost_FlightOver(g_mirrorIds[k], pM);
			ghost_DeriveSpeedTrail(g_mirrorIds[k], pM);
			ghost_DeriveFlicker(g_mirrorIds[k], pM);
			pM->PrevX = pM->x;
			pM->PrevY = pM->y;
			pM->PrevZ = pM->z;
			// [Doruk-Aksoy] And its turn, for a far mirror the frame's pose skips, which a skybox drawn from it would turn by the tic fraction.
			pM->PrevAngle = pM->angle;
			// [Kaori-Chani] A flagged mirror's looks start where its last tic was shown.
			ghost_StartShownTic(g_mirrorIds[k], pM, bLooksModel, looksModelTic, looksSpread);
		}
	}

	// Local animation runs on the tic clock, per mirror, as a far one is
	// visited one frame in eight.

	// No age correction, which would compute zero at the tic rate.

	// The ghost table's compact present list and our own compact list of
	// mirrors, so the cost follows the population, not the id space.
	unsigned int count = 0;
	const unsigned int* pIds = PresentIds(count);

	// The camera for the render cull, which is off without one.
	const AActor* pCam = NULL;
	if ((consoleplayer >= 0) && (consoleplayer < MAXPLAYERS))
	{
		pCam = players[consoleplayer].camera;
		if (pCam == NULL)
			pCam = players[consoleplayer].mo;
	}
	const bool cullActive = fua_csnap_rendercull && (pCam != NULL);
	if (pCam != NULL)
		ghost_GatherCamViews(pCam);

	// Collision measures from the player's body, not the camera.
	const AActor* pSelf = ((consoleplayer >= 0) && (consoleplayer < MAXPLAYERS))
		? players[consoleplayer].mo : NULL;
	const bool collideActive = fua_csnap_collide && (pSelf != NULL);
	if (collideActive)
		ghost_JudgedFrom(pSelf);
	const long long collideIn = (long long)fua_csnap_collide_dist * (long long)fua_csnap_collide_dist;
	// Hysteresis: 25% further out to drop it again, or a mirror sitting on the
	// boundary relinks twice a frame forever.
	const long long collideOut = (collideIn * 25) / 16;
	unsigned int nSolid = 0, nSolidChange = 0, nSolidCorpse = 0;
	unsigned int nLinked = 0, nLinkChange = 0;
	QWORD relinkRaw = 0;

	// Camera for the missile census, which splits capped samples by distance.
		if (pCam != NULL)
		SetViewPoint(pCam->x, pCam->y);

	// The recorder's frame marker: the render clock and pCam's
	// pose, before any sampling.
	if (RecorderActive())
	{
		CsnapPlayerPose recPose;
		memset(&recPose, 0, sizeof(recPose));
		if (pCam != NULL)
		{
			recPose.x = pCam->x;
			recPose.y = pCam->y;
			recPose.z = pCam->z;
			recPose.angle = pCam->angle;
			recPose.pitch = (int)pCam->pitch;
			recPose.valid = true;
		}
		RecorderFrame(renderMS, recPose);
	}

	// Squared thresholds with the hysteresis band folded in.
	const long long nearIn  = (long long)(fua_csnap_cull_near - GHOST_CULL_HYST) * (fua_csnap_cull_near - GHOST_CULL_HYST);
	const long long nearOut = (long long)(fua_csnap_cull_near + GHOST_CULL_HYST) * (fua_csnap_cull_near + GHOST_CULL_HYST);
	const long long farIn   = (long long)(fua_csnap_cull_far  - GHOST_CULL_HYST) * (fua_csnap_cull_far  - GHOST_CULL_HYST);
	const long long farOut  = (long long)(fua_csnap_cull_far  + GHOST_CULL_HYST) * (fua_csnap_cull_far  + GHOST_CULL_HYST);

	// One rotating slice of FAR ghosts is refreshed per tic, which at distance is
	// invisible.
	// [Kaori-Chani] Two phases off the tic, not eight off the call: a tic of two packets
	// advanced it twice, and eight would refresh a far mirror far slower (README).
	g_cullRotor = (unsigned int)(gametic & 1);
	++g_ghostFrames;
	// [Kaori-Chani] The last frame's box plane reads, into the window's cost.
	ComputePlaneReadFrame(g_planeReads);
	// [Kaori-Chani] Once a tic, a moved plane or polyobject moves the count cached traces keep, its
	// moved boxes kept by the count.
	if (gametic != g_planeScanTic)
	{
		g_planeScanTic = gametic;
		++g_planeScanTics;
		SnapMovedBoxes moved;
		memset(&moved, 0, sizeof(moved));
		if (ghost_PlanesMoved(moved))
		{
			++g_planeMoves;
			g_movedGens[g_planeMoves % SNAP_MOVED_GENS] = moved;
		}
	}
	g_mirrorFrameBehind = NewestGameTic() - 1 - g_mirrorClock;
	// [Kaori-Chani] The mirrors' clock, which a server dilating its game time holds to its rate.
	g_mirrorClock = ComputeMirrorClock(g_mirrorClock, gametic - g_mirrorClockGametic,
		NewestGameTic());
	// [Kaori-Chani] The client's own tics this frame (ComputeMsRingRestarts).
	g_mirrorFrameTics = gametic - g_mirrorClockGametic;
	g_mirrorClockGametic = gametic;
	if (bSameTic == false)
	{
		g_restWas = g_restNow;
		g_restNow = { g_mirrorClock, gametic, g_ghostFrames };
		++g_restFill;
	}
	ghost_TakeFreeze();
	const bool bMayRest = ghost_RestReady(bSameTic == false, bSmoothReset);
	ghost_RunDetours();

	g_playerGhostSeen = g_playerGhostExcluded = 0;
	if (g_heldLeaves.CountUsed() > 0)
		ghost_EndHeldLeaves();
	ghost_RemakeChanged();
	ms_SweepRuns();

	// [Kaori-Chani] A run at the last one's gametic visits only what changed since, unless
	// something needs every mirror again (ghostactor.md, The packet pass).
	const bool bCamera = (pCam != g_passCam)
		|| ((pCam != NULL) && (g_mirrorIdOf.CheckKey(pCam) != NULL));
	const bool bPartial = ComputeGhostPartial(bSameTic,
		(GhostFullStamp() != g_passFullStamp) || (tickEndMS != g_passTickEnd) || bSmoothReset,
		fua_csnap_fullpass, RecorderActive(), bCamera);
	// [Kaori-Chani] A reset, a map change or a cleared table starts both pass lists over.
	if (GhostFullStamp() != g_passFullStamp)
		ghost_ClearPassLists();
	g_passFullStamp = GhostFullStamp();
	g_passTickEnd = tickEndMS;
	g_passCam = pCam;
	const bool bCheck = bPartial && fua_csnap_passcheck;
	const unsigned int nPartial = bPartial ? ghost_BuildVisits() : 0;
	g_passMade.Clear();
	const unsigned int nFull = (bPartial && (bCheck == false)) ? 0 : count;
	++g_passRuns;
	if (bPartial)
	{
		++g_passPartial;
		g_passVisited += nPartial;
		g_passMirrors += g_mirrorIds.Size();
	}

	static const zx::telemetry::Counter s_mirrorsTime = ghost_TimeCounter("ghost/mirrors");
	unsigned int nRestSkips = 0;
	const GhostRestView restView = { cullActive ? pCam : NULL, collideActive ? pSelf : NULL,
		{ nearIn, nearOut, farIn, farOut }, collideIn, collideOut };
	GhostSegClock & segs = g_segs;
	segs = GhostSegClock();
	segs.markNs = ghost_MarkCostNs();
	const int64_t mirrorsStart = ghost_SpanStart();
	for (unsigned int i = 0; i < nPartial + nFull; ++i)
	{
		// [Kaori-Chani] A check's full round starts from where the packet pass left the mirrors.
		if (bCheck && (i == nPartial))
			ghost_CheckTake();
		const unsigned int id = (i < nPartial) ? g_visitIds[i] : pIds[i - nPartial];
		ghost_RestCompare();
		segs.Start(ComputeSegSampled(id, g_ghostFrames));

		// [Kaori-Chani] One at rest is as a visit would leave it (ghostactor.md, Resting).
		if (g_hot[id].restTics != 0)
		{
			const GhostHot & h = g_hot[id];
			const SnapRestStep step = ghost_RestStep(id, restView, bSameTic == false);
			if (step == SNAP_REST_ON)
			{
				nNear += ((cullActive == false) || (h.tier == GTIER_NEAR)) ? 1u : 0u;
				nMid += (cullActive && (h.tier == GTIER_MID)) ? 1u : 0u;
				nFar += (cullActive && (h.tier == GTIER_FAR)) ? 1u : 0u;
				nSolid += h.bSolid;
				nLinked += h.bLinked;
				++nRestSkips;
				segs.visit = SNAP_VTIME_SLEEP;
				segs.Mark(kSegFarCheck);
				continue;
			}
			ghost_WakeRest(id, false);
			if (step == SNAP_REST_CHECK)
				ghost_RestExpect(id);
		}

		// [Kaori-Chani] A FAR mirror the rotor skips, which the sample's passes would leave as it
		// is, is skipped before its sample (ghostactor.md, Appearance and local animation).
		if (cullActive && ghost_FarSkipsEarly(id, pCam, farIn, collideActive ? pSelf : NULL,
			collideOut))
		{
			++nFar;
			++nFarSkip;
			++nEarlyFar;
			nTouchedFar += PassTouchedAny(id) ? 1u : 0u;
			ghost_HeldSkipped(id);
			segs.Mark(kSegFarCheck);
			continue;
		}
		segs.Mark(kSegFarCheck);

		SnapGhostPose pose;
		int sampleExit = SNAP_SAMPLE_ABSENT;
		if (SampleGhost(id, tickEndMS, pose, &sampleExit) == false)
		{
			ghost_HeldSkipped(id);
			continue;
		}

		// [MGOOOOOO] The server's word on it, which the smoothing below moves off.
		const SnapPoseTold poseTold = ghost_PoseTold(pose);

		// An excluded player gets no mirror, which would double it.
		if (id <= MAXPLAYERS)
		{
			++g_playerGhostSeen;
			if (ghost_ExcludedPlayer(id))
			{
				++g_playerGhostExcluded;
				g_unmirrored[id] = true;
				// [MGOOOOOO] What this one does here its own copy does, its Death among it.
				unsigned int generation = 0;
				if (GhostGeneration(id, generation))
				{
					ms_NewOccupant(id, generation);
					g_msAgain[id] = generation;
				}

				// A mirror an excluded player still has is cleared here.
				if (g_mirror[id] != NULL)
				{
					ghost_LeaveLogDrop(id, "dropped, an excluded player");
					ghost_CopyGoesOn(id, g_mirror[id]);
					ghost_ShowLegacy(id, true);
					ghost_DropMirror(id);
				}
				ghost_ShowWatched(id, pose);
				continue;
			}
		}
		segs.Mark(kSegSample);

		// [Doruk-Aksoy] An entity whose class changed under its id (a morphed player's body takes the player's id) gets a mirror of the new class.
		const unsigned short wantClass = ghost_MirrorClassId(id);
		if (g_mirror[id] != NULL)
		{
			const bool bKnown = (NETWORK_GetClassFromIdentification(wantClass) != NULL);
			if (ComputeRemakesMirror(bKnown, g_mirror[id]->GetClass()->getActorNetworkIndex(), wantClass))
			{
				if (g_mirror[id]->fua_handleSlot != 0)
					++g_recreateHandles;
				ghost_LeaveLogDrop(id, "dropped, its class changed");
				ghost_DropMirror(id);
			}
		}

		AActor* pActor = g_mirror[id];
		const bool bCreated = (pActor == NULL);
		// [Kaori-Chani] A new mirror's tics in its spawn state, where a spawn replay starts.
		int createdTics = 0;
		if (pActor == NULL)
		{
			// [Kaori-Chani] The one explicit test: no mirror for an id a client script removed.
			if (GhostHiddenByScript(id))
				continue;
			// diag: was this a RECREATE (had a mirror very recently -> the
			// destroy/recreate thrash) or a genuinely new ghost?
			if (g_hadMirror != NULL && g_hadMirror[id])
				++nRecreate;
			pActor = ghost_CreateMirror(id, wantClass, pose.x, pose.y, pose.z);
			++nCreate;
			if (pActor == NULL)
				continue;
			createdTics = pActor->tics;
			ghost_FlightStart(id, pActor, pose, renderMS);
			// [Kaori-Chani] In the state the wire names it takes its tics (ComputeNewMirrorTics).
			if ((pose.tics != 255)
				&& (QStateForState(pActor->GetClass(), pActor->state) == pose.stateIdx))
			{
				// [Kaori-Chani] Less the frozen tics since its capture, as a walk's.
				const int told = NewestGameTic() - (int)pose.appearToldTics - 1;
				const int frozen = ghost_FreezeOver(pActor, told, NewestGameTic() - 1)
					? ComputeFreezeCount(ClientFreeze(), told, NewestGameTic() - 1) : 0;
				pActor->tics = ComputeNewMirrorTics(pActor->tics, pose.tics,
					(int)pose.appearAgeTics - frozen);
			}
			ghost_SeedTrail(id, pActor, pose);
		}
		segs.Mark(kSegCreate);

		// [Kaori-Chani] A player is where their shown record has them, whatever has come since;
		// their state, looks and solidity are the newest's, as legacy sets those at once.
		const bool bPlayed = (id <= MAXPLAYERS) && ghost_PlayPose((int)id - 1, pActor, pose);

		// The shooter, or a monster's target, as target until one resolves,
		// a changed one dropping the old target.
		bool bTargetWaits = false;
		{
			bool bResolved = false, bChanged = false;
			const unsigned short tid = GhostTarget(id, bResolved, bChanged);
			if (bChanged)
				pActor->target = NULL;
			if ((tid != 0) && (bResolved == false))
			{
				const bool bMonster = ghost_IsMonster(pActor);
				AActor* pTarget = ghost_ResolveTarget(tid, bMonster);
				bTargetWaits = (pTarget == NULL);
				if (pTarget != NULL)
				{
					pActor->target = pTarget;
					GhostTargetResolved(id);
					// [Kaori-Chani] The missile target line counts shooters alone.
					if ((bMonster == false) && bCreated)
						++g_tgtAtEnter;
					else if (bMonster == false)
						++g_tgtLate;
				}
			}
		}

		// Camera distance for this mirror, for the tier logic.
		long long camDistSq = -1;
		if (pCam != NULL)
			camDistSq = ghost_CamDistSq(pCam, pose.x, pose.y);

		// Solidity before the tier logic, both directions unlinking first.
		{
			// [Doruk-Aksoy] Below level 3 the hidden legacy copy, which follows this mirror, is the one in the blockmap.
			const bool mayCollide = ComputeMirrorMayCollide((g_hidLegacy != NULL) && g_hidLegacy[id]);
			// A corpse, by the wire bit, is never solid.
			// [Kaori-Chani] Nor one its server destroyed, which no longer stands there (ended.md).
			const bool corpse = ((pose.misc & SNAPMISC_CORPSE) != 0)
				|| RecordEnds(id <= MAXPLAYERS, pose.misc);
			// [Kaori-Chani] Solid is MF_NOCLIP clear, the band's switch, apart from the link.
			const bool isSolid = ((pActor->flags & MF_NOCLIP) == 0);
			bool want = false;
			const bool bCollides = (corpse == false) && mayCollide;
			g_hot[id].bCollides = bCollides;
			if (collideActive)
			{
				const long long sdsq = ghost_BodyDistSq(pSelf, pose.x, pose.y);
				const bool bClass = (isSolid == false) && (sdsq <= collideIn)
					&& ghost_ClassCollides(GhostClassId(id));
				want = ComputeMirrorSolid(bCollides, bClass, isSolid, sdsq, collideIn, collideOut);
				if (corpse && isSolid)
					++nSolidCorpse;
			}

			// [Kaori-Chani] Unlinked before MF_NOBLOCKMAP changes and relinked after, since the
			// flag gates the unlink.
			const AActor* const pDef = pActor->GetDefault();
			const bool linked = ComputeMirrorLinked(mayCollide, (pDef->flags & MF_NOBLOCKMAP) == 0,
				want);
			if (linked != ((pActor->flags & MF_NOBLOCKMAP) == 0))
			{
				pActor->UnlinkFromWorld();
				if (linked)
					pActor->flags &= ~MF_NOBLOCKMAP;
				else
					pActor->flags |= MF_NOBLOCKMAP;
				pActor->LinkToWorld();
				++nLinkChange;
			}
			if (want != isSolid)
			{
				if (want)
					pActor->flags &= ~MF_NOCLIP;
				else
					pActor->flags |= MF_NOCLIP;
				++nSolidChange;
			}
			// [Kaori-Chani] A linked standing mirror's corpse is neither shootable nor solid, as
			// the server's is, so a trace passes it.
			pActor->flags = ActorFlags::FromInt(ComputeMirrorLifeFlags(pActor->flags, pDef->flags,
				MF_SHOOTABLE | MF_SOLID, mayCollide && corpse));
			if (want)
				++nSolid;
			if (linked)
				++nLinked;
		}

		ghost_TakeCarried(id, pose);
		// [Kaori-Chani] The missile probe reads a fresh record before the animation runs its
		// spawners.
		if (fua_csnap_missileprobe)
			probe_Record(id, pActor, pose);
		segs.Mark(kSegPreSkip);

		// This ghost's work tier by distance to the camera, with hysteresis.
		BYTE tier = GTIER_NEAR;
		bool promotedToNear = false;
		bool bWasAnimating = true;
		if (cullActive)
		{
			const long long dsq = camDistSq;

			const BYTE prev = g_hot[id].tier;
			bWasAnimating = ((int)prev < fua_csnap_localanim);
			// Promote toward NEAR at inner edges, demote toward FAR at outer.
			tier = (BYTE)ComputeViewTier(prev, dsq, restView.bands);
			// A promotion to NEAR resyncs the state a non-animating tier left.
			promotedToNear = (prev != GTIER_NEAR) && (tier == GTIER_NEAR);
			g_hot[id].tier = tier;
			// [Kaori-Chani] And where it stands, and whether solid, for a far skip of it to read.
			g_hot[id].x = pActor->x;
			g_hot[id].y = pActor->y;
			g_hot[id].bSolid = ((pActor->flags & MF_NOCLIP) == 0);

			// Census the tier for the diagnostic below.
			if (tier == GTIER_NEAR) ++nNear;
			else if (tier == GTIER_MID) ++nMid;
			else ++nFar;

			// A FAR ghost is refreshed only on its rotor phase, its id.
			// [Kaori-Chani] Or at 2 tics and 2 frames since its last, as two-tic frames hold it.
			const int farTics = (g_hot != NULL)
				? ComputeWalkSince(g_mirrorClock, g_hot[id].animTic) : 0;
			const int farSince = (g_hot != NULL)
				? (int)(WORD)(g_ghostFrames - g_hot[id].animFrame) : 0;
			// [MGOOOOOO] Nor on the frame that made it, the only one to run what came before it.
			if ((tier == GTIER_FAR) && (bPlayed == false) && (bCreated == false)
				&& ComputeFarSkips((id & 1) != g_cullRotor, farTics, farSince))
			{
				++nFarSkip;
				nTouchedFar += PassTouchedAny(id) ? 1u : 0u;
				ghost_HeldSkipped(id);
				continue;
			}
		}
		else
		{
			// Cull disabled: everything is full-work NEAR.
			++nNear;
		}
		segs.Mark(kSegTier);

		// [Kaori-Chani] The wall clamp on an extrapolated ghost's pose: its lines and planes swept
		// once a record, and its actors once a tic, each met where it stood on that tic.
		// [MGOOOOOO] With it, once a record, whether a burrowing class's flight meets a face the server's stops at, which the plane clamps below read too.
		bool bStopsAhead = false;
		bool bAtStop = false;
		// [Kaori-Chani] Its trace when this frame has one, whose step planes the plane clamps read.
		const GhostWallTrace * pTraced = NULL;
		if (pose.extrapolated && (pose.exCapMS > 0) && (g_wallTrace != NULL))
		{
			GhostWallTrace & wt = g_wallTrace[id];
			const float accel = (float)pose.exAccelZ;
			// [Kaori-Chani] A change of the mirror's flag words, as a script's, is a new record
			// for its stops too.
			SnapFlagWords fw;
			ReadFlagWords(pActor, fw.w);
			WORD flagMask = 0;
			DWORD flagDigest = 0;
			SummarizeFlagWords(fw, flagMask, flagDigest);
			++nWallTraced;
			const bool bMisBits = MissileFlagged(pose.misc);
			const bool bOwn = (wt.ox != pose.ox) || (wt.oy != pose.oy) || (wt.oz != pose.oz)
				|| (wt.vx != pose.vx) || (wt.vy != pose.vy) || (wt.vz != pose.vz)
				|| (wt.accelZ != accel) || (wt.turn != pose.exTurn)
				|| (wt.capMS != (WORD)pose.exCapMS)
				|| (wt.flagMask != flagMask) || (wt.flagDigest != flagDigest)
				|| (wt.bMisBits != bMisBits);
			// [Kaori-Chani] So is a plane or polyobject moved since it was walked, unless every one
			// lay off the box its sweep read planes in (fua_csnap_planelocal).
			bool bMoved = (wt.planeMoves != g_planeMoves);
			if (bMoved && fua_csnap_planelocal
				&& (ComputeMovesMeet(g_movedGens, wt.planeMoves, g_planeMoves, wt.box) == false))
			{
				g_planeSpared += bOwn ? 0u : 1u;
				wt.planeMoves = g_planeMoves;
				bMoved = false;
			}
			const bool bRecord = bOwn || bMoved;
			if (bMoved && (bOwn == false))
				++g_planeRewalks;
			segs.Mark(kSegWallKeep);
			// [Kaori-Chani] A record only moved along the path a clean sweep looked ahead on, its
			// arc straight, moves the stops back by the tics it went (ComputeWallContinues).
			const bool bSame = (bMoved == false) && (wt.vx == pose.vx) && (wt.vy == pose.vy)
				&& (wt.vz == pose.vz) && (accel == 0.0f) && (wt.accelZ == accel)
				&& (wt.turn == 0.0) && (pose.exTurn == 0.0)
				&& (wt.capMS == (WORD)pose.exCapMS) && (wt.flagMask == flagMask)
				&& (wt.flagDigest == flagDigest) && (wt.bMisBits == bMisBits)
				&& (wt.radius == pActor->radius);
			const int64_t was[3] = { wt.ox.Raw(), wt.oy.Raw(), wt.oz.Raw() };
			const int64_t now[3] = { pose.ox.Raw(), pose.oy.Raw(), pose.oz.Raw() };
			const int64_t vel[3] = { pose.vx.Raw(), pose.vy.Raw(), pose.vz.Raw() };
			const int ahead = bOwn ? ComputeWallContinues(was, now, vel, bSame, wt.aheadLeft,
				(int64_t)wallTol * 65536) : 0;
			const double pathSpeed = ghost_PathSpeed(pose);
			const fixed_t pathFrom[3] = { pose.ox, pose.oy, pose.oz };
			const fixed_t pathAt[3] = { pose.x, pose.y, pose.z };
			const double along = (pose.exTurn != 0.0) ? pathSpeed * pose.exTics
				: ComputePathAlong(pathFrom, pathAt);
			float lineStop = 0.0f, planeStop = 0.0f;
			if ((ahead > 0) && ComputeStopShift(wt.lineStop, pathSpeed * ahead, lineStop)
				&& ComputeStopShift(wt.planeStop, pathSpeed * ahead, planeStop))
			{
				const unsigned int n = (unsigned int)ahead;
				TArray<SnapStepPlanes> & steps = g_stepPlanes[id];
				for (unsigned int k = n; k < wt.planeSteps; ++k)
					steps[k - n] = steps[k];
				wt.planeSteps = (wt.planeSteps > n) ? wt.planeSteps - n : 0;
				wt.lineStop = lineStop;
				wt.planeStop = planeStop;
				wt.ox = pose.ox; wt.oy = pose.oy; wt.oz = pose.oz;
				wt.aheadLeft = (BYTE)(wt.aheadLeft - ahead);
				wt.sweptMS = (WORD)(wt.sweptMS - ComputeSweepCapMS(0, ahead));
				++nWallReuse;
			}
			else if (bRecord)
			{
				wt.planeMoves = g_planeMoves;
				wt.flagMask = flagMask;
				wt.flagDigest = flagDigest;
				wt.ox = pose.ox; wt.oy = pose.oy; wt.oz = pose.oz;
				wt.vx = pose.vx; wt.vy = pose.vy; wt.vz = pose.vz;
				wt.accelZ = accel;
				wt.turn = pose.exTurn;
				wt.capMS = (WORD)pose.exCapMS;
				wt.bMisBits = bMisBits;
				wt.radius = pActor->radius;
				wt.stopsAhead = ghost_StopsAhead(pActor, pose);
				// [Kaori-Chani] Only as far as the next record is due.
				SnapGhostPose first = pose;
				first.exCapMS = ComputeSweepFirstMS(pose.exCapMS, along, pathSpeed);
				// [Kaori-Chani] The lines looked for a tic past the reuse's lead, the path widened
				// by the tolerance, and the planes as far where nothing lies near it.
				SnapGhostPose swept = first;
				swept.exCapMS = ComputeSweepCapMS(first.exCapMS,
					(wallTol > 0) ? GHOST_WALL_AHEAD + 1 : 0);
				bool bClean = false;
				wt.lineStop = ghost_WallStop(pActor, swept, wt.stopsAhead, (double)wallTol, 0.0,
					bClean);
				wt.planeSteps = 0;
				wt.planeStop = ghost_PlaneStop(pActor, bClean ? swept : first, wt.stopsAhead,
					wt.lineStop, g_stepPlanes[id], wt.planeSteps, wt.planeSpeed);
				wt.sweptMS = (WORD)(bClean ? swept.exCapMS : first.exCapMS);
				// [Kaori-Chani] Not for a class that burrows, whose stops ask what lies ahead.
				const bool bBurrows = ghost_Burrows(pActor);
				wt.aheadLeft = (BYTE)((bClean && (bBurrows == false)) ? GHOST_WALL_AHEAD : 0);
				// [Kaori-Chani] The box those reads lay in, matched against later plane moves.
				ghost_TraceBox(pActor, swept, (double)wallTol, bBurrows, wt.box);
				wt.bThingWalk = ghost_ThingWalks(pActor, pose);
				++nWallSweep;
			}
			segs.Mark(kSegWallSweep);
			bStopsAhead = wt.stopsAhead;
			pTraced = &wt;
			// [Kaori-Chani] One that can't stop at an actor finds none without looking for it.
			if (wt.bThingWalk == false)
				wt.thingStop = -1.0f;
			else if (ComputeThingWalks(wt.things, bOwn, gametic, NewestGameTic(),
				HeardGameTic(wt.things.hitTic), SettledGameTic(ghost_ThingHold())))
				wt.thingStop = ghost_ThingScan(pActor, pose, along, wt.things);
			segs.Mark(kSegWallThings);
			wt.stop = ComputeNearerStop(ComputeNearerStop(wt.lineStop, wt.thingStop), wt.planeStop);
			// [Kaori-Chani] One whose next record is late looks along the rest of its path, once, a
			// FAR one a tic sooner, as the rotor may skip its next.
			if (ComputeSweepShort(wt.sweptMS, pose.exCapMS, wt.stop, along, pathSpeed,
				(tier == GTIER_FAR) ? 2 : 1))
			{
				ghost_SweepRest(pActor, id, pose, pathSpeed, wt);
				wt.stop = ComputeNearerStop(ComputeNearerStop(wt.lineStop, wt.thingStop),
					wt.planeStop);
				++nWallRest;
				segs.Mark(kSegWallSweep);
			}
			bAtStop = ghost_HoldAtStop(pose, wt.stop);
			g_wallClamped += bAtStop ? 1u : 0u;
		}
		segs.Mark(kSegWall);
		// [Kaori-Chani] Its kind and what the frame pose takes of this visit, its counts by kind.
		const int poseKind = ghost_PoseKind(pActor, pose.misc);
		SnapPoseCounts & poseCounts = g_poseCounts[poseKind];
		BYTE poseBits = bAtStop ? GHOST_POSEV_HELD : 0;
		fixed_t poseFloor = 0, poseCeil = 0;
		bool bStuck = false;

		// Smoothing after the wall clamp; under nomonsterinterpolation
		// a monster's walking steps land raw.
		// The fold at this frame's moment is what it draws, with the tic's end folded on from
		// that state; the carried one is const here, so only a packet's fold writes it.
		bool bSlides = false;
		bool bHere = false;
		fixed_t hereNow[3] = { pose.x, pose.y, pose.z };
		if ((g_smooth != NULL) && (bPlayed == false))
		{
			++poseCounts.visits;
			ghost_TakeStand(id, pose);
			const SnapSmooth & carried = g_smooth[id];
			SnapSmooth chain = carried;
			SnapGhostPose atFrame;
			// [Kaori-Chani] A held exit's pose is the same at the frame's moment, so it folds there
			// without a second sample (ComputeHeldSampleKeeps).
			if (ComputeHeldSampleKeeps(sampleExit, renderMS, GhostEnterMS(id)))
			{
				ghost_FoldCopy(chain, id, pose, renderMS, hereNow[0], hereNow[1], hereNow[2]);
				bHere = true;
				++g_heldKept;
				if (fua_csnap_heldcheck)
				{
					++g_heldChecks;
					if (ghost_HeldDiffers(carried, chain, id, pose, renderMS, tickEndMS, pTraced,
						hereNow))
						++g_heldDiffs;
				}
			}
			else if (ghost_SampleFrame(id, renderMS, pTraced, atFrame))
			{
				ghost_FoldCopy(chain, id, atFrame, renderMS,
					hereNow[0], hereNow[1], hereNow[2]);
				// [MGOOOOOO] For the height this tic's end draws it at, a hanging player's feet where that moment had them.
				hereNow[2] += ghost_HungHeight(id, atFrame) - ghost_HungHeight(id, pose);
				bHere = true;
			}
			else
				++poseCounts.unsampled;
			ghost_FoldCopy(chain, id, pose, tickEndMS, pose.x, pose.y, pose.z);
			bSlides = ghost_Slides(carried, id, pose,
				nomonsterinterpolation && ((pActor->GetDefault()->flags3 & MF3_ISMONSTER) != 0));
			// [Kaori-Chani] This frame draws a moving floor short of the tic's end, and its rider.
			if (id <= MAXPLAYERS)
				hereNow[2] = hereNow[2] - ComputeStandLag(g_stand[id], ticFrac);
		}
		segs.Mark(kSegSmooth);

		// [Kaori-Chani] Neither clamp below holds a mirror that burrows that plane, as the
		// server's goes through it.
		// [MGOOOOOO] Unless the server's stops at a face ahead.
		const int burrows = (int)ComputeStopWord(SNAPFW_FUAFLAGS, pActor->fua_flags,
			pActor->GetDefault()->fua_flags, 0);
		// [Kaori-Chani] A descending extrapolated pose stops at its sector's floor plane, a traced
		// projectile's at its box's floor too (ghost_ClampPlane).
		fixed_t useZ = pose.z;
		// [Kaori-Chani] The planes are taken for every extrapolated pose, either way it moves, for
		// the frame's pose to hold it to.
		const bool bFloorHolds = pose.extrapolated
			&& !ComputeMirrorBurrows((burrows & FUAF_CANBURROWFLOORS) != 0, bStopsAhead);
		const bool bCeilHolds = pose.extrapolated
			&& !ComputeMirrorBurrows((burrows & FUAF_CANBURROWCEILINGS) != 0, bStopsAhead);
		const sector_t * const pPlaneSec = (bFloorHolds || bCeilHolds)
			? P_PointInSector(pose.x, pose.y) : NULL;
		if ((pPlaneSec != NULL) && bFloorHolds)
		{
			const fixed_t floorZ = ghost_ClampPlane(pPlaneSec, pTraced, id, pose, false);
			if ((pose.z < pActor->z) && (useZ < floorZ))
			{
				useZ = floorZ;
				hereNow[2] = MAX(hereNow[2], ghost_PlaneAt(pTraced, id, hereNow, false));
			}
			poseFloor = floorZ;
			poseBits |= GHOST_POSEV_FLOOR;
		}
		// And the ceiling, for a rising one: the floor clamp mirrored.
		if ((pPlaneSec != NULL) && bCeilHolds)
		{
			const fixed_t ceilZ = ghost_ClampPlane(pPlaneSec, pTraced, id, pose, true);
			if ((pose.z > pActor->z) && (useZ + pActor->height > ceilZ))
			{
				useZ = ceilZ - pActor->height;
				hereNow[2] = MIN(hereNow[2],
					ghost_PlaneAt(pTraced, id, hereNow, true) - pActor->height);
				++g_ceilClamped;
			}
			poseCeil = ceilZ - pActor->height;
			poseBits |= GHOST_POSEV_CEIL;
		}
		segs.Mark(kSegPlanes);

		// A ghost the smoothing leaves alone slides over each tic, any other
		// drawn where the smoothing put it.
		const bool bNewTic = (g_slideTic != NULL) && (g_slideTic[id] != gametic);
		if (g_slideTic != NULL)
			g_slideTic[id] = gametic;
		fixed_t want[3] = { pose.x, pose.y, useZ };
		GhostFlightAt* const pFlight = ghost_FlightOf(id, pActor);
		if (pFlight != NULL)
			ghost_FlightSlide(*pFlight, bCreated, MissileFlagged(pose.misc), renderMS, tickEndMS,
				want, hereNow);
		// [Kaori-Chani] One that hit on its way is drawn in flight up to there, its death after.
		const bool bArrives = (pFlight != NULL) && pFlight->bDied && (pFlight->overTic == 0);
		// [Kaori-Chani] A record that says its actor ended is no state to set (ghost_RunEnd).
		const bool bEnds = RecordEnds(id <= MAXPLAYERS, pose.misc);
		fixed_t pos[3] = { pActor->x, pActor->y, pActor->z };
		fixed_t prev[3] = { pActor->PrevX, pActor->PrevY, pActor->PrevZ };
		if (bPlayed)
			ghost_PlaySlide((int)id - 1, bCreated, bNewTic, want, pos, prev);
		else
			ComputeSlideFrame(bSlides && (g_slideTic != NULL), bNewTic, want, pose.posGapTics,
				pos, prev);

		// [Kaori-Chani] The start that makes this frame draw the fold at its own moment;
		// without it the start is the end and the mirror steps as the copy refills.
		bool bAnchored = false;
		if ((bSlides == false) && bHere)
		{
			const double here[3] = { (double)hereNow[0], (double)hereNow[1],
				(double)hereNow[2] };
			++poseCounts.anchored;
			bAnchored = ComputeAnchorStart(want, here, ticFrac, prev);
			if (bAnchored == false)
				++poseCounts.gaveUp;
		}
		// [Kaori-Chani] A flight's first tic starts at its muzzle where nothing better holds it to.
		for (int a = 0; bCreated && (pFlight != NULL) && (bAnchored == false) && (a < 3); ++a)
			prev[a] = pFlight->told.muzzle[a];
		// [Kaori-Chani] Whether its drawn place moves within the tic, as a fold or an extrapolation
		// does, so a packet pass visits it too.
		ghost_NoteDrift(id, (bSlides == false) && (bPlayed == false)
			&& ((bHere == false) || pose.extrapolated
			|| (hereNow[0] != want[0]) || (hereNow[1] != want[1]) || (hereNow[2] != want[2])));
		// [MGOOOOOO] One held in place by a higher feature (features/sticky: stuck to this client's own body) is posed by it, not a ping behind.
		// [Kaori-Chani] At level 3 there is no legacy copy, and the mirror holds the stick itself.
		if (g_mirrorPose != NULL)
		{
			const AActor *pHeld = g_ActorNetIDList.findPointerByID((unsigned short)id);
			bStuck = g_mirrorPose((pHeld != NULL) ? pHeld : pActor, pos, prev);
		}
		// [MGOOOOOO] Nor is one this client's own script placed.
		const GhostOwnPose* const pOwnPose = ghost_OwnPose(id, pActor, poseTold);
		const unsigned int ownPose = (pOwnPose != NULL) ? pOwnPose->own : 0;
		for (int k = 0; k < 3; ++k)
		{
			if (ownPose & (SNAP_OWN_X << k))
			{
				pos[k] = prev[k] = pOwnPose->given.at[k];
				bStuck = true;
			}
		}
		// [Kaori-Chani] A frame poses neither a sliding mirror nor one a higher feature holds.
		if (g_poseVisit != NULL)
		{
			GhostPoseVisit & v = g_poseVisit[id];
			v.kind = (BYTE)poseKind;
			v.bits = (BYTE)(poseBits | ((bSlides || bPlayed || bStuck) ? 0 : GHOST_POSEV_POSED));
			v.floorZ = poseFloor;
			v.ceilZ = poseCeil;
		}
		segs.Mark(kSegSlide);
		// [Kaori-Chani] Whether it stands where it stood, its start there too, for ghost/tic_idle.
		const bool bStill = (pActor->x == pos[0]) && (pActor->y == pos[1]) && (pActor->z == pos[2])
			&& (prev[0] == pos[0]) && (prev[1] == pos[1]) && (prev[2] == pos[2]);
		// Relinked directly and only on a move, SetOrigin's floor scan unread.
		if ((pActor->x != pos[0]) || (pActor->y != pos[1]) || (pActor->z != pos[2]))
		{
#ifdef FUA_DIAGNOSTICS
			// [Kaori-Chani] The relink's own time, in a diagnostics build only, for the link A/B.
			const tictime_raw_t relinkStart = TIC_GetRawCounter();
#endif
			pActor->UnlinkFromWorld();
			pActor->x = pos[0];
			pActor->y = pos[1];
			pActor->z = pos[2];
			pActor->LinkToWorld();
			ghost_SettleFloor(pActor);
#ifdef FUA_DIAGNOSTICS
			relinkRaw += (QWORD)(TIC_GetRawCounter() - relinkStart);
#endif
			++nRelink;
		}
		pActor->PrevX = prev[0];
		pActor->PrevY = prev[1];
		pActor->PrevZ = prev[2];
		segs.Mark(kSegRelink);
		// [Kaori-Chani] A shown mirror's looks for the tic, held where its flags blend them.
		GhostShown* const pTicLooks = ghost_TicLooks(id, pActor, pose);
		const bool bHoldAngles = (pTicLooks != NULL)
			&& ((pActor->renderflags & RF_INTERPOLATEANGLES) != 0);
		const angle_t angleNow = (ownPose & SNAP_OWN_ANGLE) ? (angle_t)pOwnPose->given.angle
			: bHoldAngles ? pTicLooks->ticAngle : pose.angle;
		// [Kaori-Chani] Unless a flagged mirror's yaw start was set where this tic started.
		if (ghost_YawStartHeld(id, pActor) == false)
			pActor->PrevAngle = angleNow;

		pActor->angle = angleNow;
		pActor->pitch = (ownPose & SNAP_OWN_PITCH) ? pOwnPose->given.pitch
			: bHoldAngles ? pTicLooks->ticPitch : pose.pitch;
		// [Kaori-Chani] Where the probe's mirror was drawn, for the next record to be read against.
		if (fua_csnap_missileprobe)
			probe_Drawn(id, pActor, pose);
		// [Kaori-Chani] And every missile's for fua_missile_report, on the game tic its server's
		// part is told by, not the probe's frame number, less what a pose is short of its record.
		if (MissileLogOn())
			NoteMissileDrawn(id, pActor, (double)pose.gameTic + (((double)pose.ageMS
				- (double)pose.posAheadMS) * TICRATE / 1000.0), FIXED2DBL(ticFrac));

		// Velocity, which only particle trails read.
		// [Doruk-Aksoy] The hidden legacy copy's exact one where the wire's quarter-unit step agrees, else the mirror's own kept the same way.
		const AActor *pExactVel = g_ActorNetIDList.findPointerByID((unsigned short)id);
		if ((pExactVel == NULL) || (pExactVel == pActor) || (pExactVel->player != NULL))
			pExactVel = pActor;
		// [Kaori-Chani] A missile's enter at level 3 gives the mirror the exact velocity to keep.
		fixed_t exact[3];
		if (TakeGhostExactVelocity(id, exact[0], exact[1], exact[2]))
		{
			pActor->velx = exact[0];
			pActor->vely = exact[1];
			pActor->velz = exact[2];
		}
		pActor->velx = ComputeHeldVelocity(pExactVel->velx, pose.vx);
		pActor->vely = ComputeHeldVelocity(pExactVel->vely, pose.vy);
		pActor->velz = ComputeHeldVelocity(pExactVel->velz, pose.vz);
		segs.Mark(kSegLooks);
		segs.bAnim = true;

		// Appearance, from qstate, the mirror keeping its own if unresolved.
		FState * pWireState = ghost_StateFromIndex(pActor, pose.stateIdx);
		SnapGhostSprite & told = g_ghostSprite[id];
		// [MGOOOOOO] A look told no more is off before the mirror's walk goes on, as a pose is off the server's actor.
		if ((told.held == 0) && (g_toldWorn[id] != SNAP_WORN_NOT))
			ghost_TakeOff(id, pActor);
		// [MGOOOOOO] A state that keeps the picture it finds shows the look told for it, or without one what the mirror shows.
		const bool bKeptLook = (told.held != 0) && ((told.state == SNAP_STATE_KEPT) || (told.state == SNAP_STATE_KEPT_BARE)) && (told.sprite < sprites.Size());
		const StateLook shown = { (WORD)pActor->sprite, (BYTE)pActor->frame };
		const StateLook heldLook = bKeptLook ? StateLook{ told.sprite, told.frame } : shown;
		LookKeeps wireKeeps = StateKeeps(pWireState);
		// [MGOOOOOO] And one of its class's spawn sprite a look worn over it.
		wireKeeps.sprite = wireKeeps.sprite || (bKeptLook && (told.state == SNAP_STATE_KEPT) && SkinKept(pActor, pWireState));
		const StateLook wireLook = (pWireState != NULL)
			? ComputeShownLook({ (WORD)pWireState->sprite, (BYTE)pWireState->GetFrame() }, wireKeeps, heldLook) : shown;
		const WORD wantSprite = wireLook.sprite;
		const BYTE wantFrame = wireLook.frame;
		const bool bWears = bKeptLook && (wireKeeps.sprite || wireKeeps.frame);
		// [MGOOOOOO] But for a player's body, a mirror goes on in its look as the server's actor does, so it is put on in the record's own state and as it is first told, and no more past a state with another sprite.
		const bool bWalks = bWears && (pActor->IsKindOf(RUNTIME_CLASS(APlayerPawn)) == false);
		g_keptAt = { bWalks ? pActor : NULL, pWireState, wireLook };
		const bool bToldNew = told.bNew;
		if (bWalks && ((pActor->state == pWireState) || bToldNew || (g_toldWorn[id] != SNAP_WORN_KEPT)))
		{
			const StateLook look = (pActor->state == pWireState) ? wireLook : ghost_StepLook(pActor, pWireState, pActor->state, wireLook);
			pActor->sprite = look.sprite;
			pActor->frame = look.frame;
			ghost_NoteWorn(id, pActor, wireKeeps, SNAP_WORN_KEPT, pose.stateIdx, bToldNew);
		}
		told.bNew = false;

		// The loop census on every tier, before the gate below.
		if (fua_csnap_loopcensus)
		{
			// No per-frame advance: the shadow moves only when a record arrives,
			// by the server-tic delta between that record and the previous one.
			if (pose.stateIdx != g_shadowLastState[id])
			{
				const int gap = (g_shadowLastTic[id] > 0) ? (pose.serverTic - g_shadowLastTic[id]) : 0;
				if (gap >= 0)
					ghost_ShadowScore(id, pWireState, pose.tics, gap);
				g_shadowLastState[id] = pose.stateIdx;
				g_shadowLastTic[id] = pose.serverTic;
			}
		}

		// This mirror's elapsed tics, clamped, for the local state machine.
		int animTics = 0;
		// [Kaori-Chani] Or all of them where they are over 64, walked with no effects (A13).
		int pastTics = 0;
		// [Kaori-Chani] Within a tic, one with nothing new keeps its clock, which the tic's run
		// catches up (ghostactor.md, The packet pass).
		const bool bTouchedNew = PassTouchedRecord(id);
		const bool bAnimDue = ComputeAnimDue(bSameTic, bTouchedNew, g_held[id] != 0, bCreated,
			fua_csnap_packetanim);
		nAnimHeld += bAnimDue ? 0u : 1u;
		if ((g_hot != NULL) && bAnimDue)
		{
			// [Kaori-Chani] A walk set past the clock keeps its tic till the clock is there.
			const int since = ComputeWalkSince(g_mirrorClock, g_hot[id].animTic);
			animTics = ComputeAnimCatchUp(since);
			pastTics = bCreated ? 0 : ComputePastTics(since);
			if (since > 0)
				g_hot[id].animTic = (WORD)g_mirrorClock;
			g_hot[id].animFrame = g_ghostFrames;
		}
		// [Kaori-Chani] A tic fill's visit to a resting mirror, for ghost/tic_idle and what the
		// visit's time counts as.
		const bool bIdle = (bSameTic == false) && ComputeTicIdle(bTouchedNew, g_drift[id] != 0,
			bStill, bCreated, (int)tier < fua_csnap_localanim, pActor->tics, animTics);
		nTicVisits += bSameTic ? 0u : 1u;
		nTicIdle += bIdle ? 1u : 0u;
		segs.visit = ComputeVisitTime(true, bSameTic, bIdle);

		if ((int)tier < fua_csnap_localanim)
		{
			// Advanced to now before anything reads it, a ring that missed
			// advances starting over.
			MsRing* const pRing = ms_Ring(id, pActor);
			if (pRing != NULL)
			{
				++nRing;
				if (ComputeMsRingRestarts(pRing->lastAnim == 0, bWasAnimating,
					gametic - pRing->lastAnim, g_mirrorFrameTics, g_mirrorFrameBehind))
				{
					// [Kaori-Chani] Only a gap's re-seed is a loss, not a new ring's first.
					pRing->bFresh = pRing->bFresh && (pRing->lastAnim == 0);
					// [Kaori-Chani] But for what it ran, which an end may tell of (ended.md).
					ComputeMsKeepRuns(*pRing, pRing->kept);
					pRing->count = 0;
					// [Kaori-Chani] With nothing left to replay.
					ComputeMsReplayFrom(*pRing, -1, pRing->replay);
					// [Kaori-Chani] A resting actor gets no record to end the mark till it dies.
					pRing->bSeed = ComputeMsRestartSeeds(pRing->lastAnim == 0, pActor->tics < 0,
						(pActor->state == pWireState) && (g_mirrorEventSeq[id] == pose.eventSeq));
					pRing->seedTic = gametic;
					pRing->seedClock = NewestGameTic() - 1;
					// [Kaori-Chani] A new ring's clock, until a record sets it: the newest
					// tic less this frame's advance; a gap's keeps counting, as its animation.
					if (pRing->lastAnim == 0)
						pRing->clockTic = NewestGameTic() - 1 - animTics - pastTics;
				}
				pRing->lastAnim = gametic;
			}
			if (pastTics > 0)
			{
				const bool bTold = (pose.stateIdx != g_mirrorSyncedState[id])
					|| (g_mirrorEventSeq[id] != pose.eventSeq);
				ghost_WalkPast(id, pActor, pRing, pastTics, animTics, bTold ? pWireState : NULL,
					NewestGameTic() - (int)pose.appearAgeTics - 1);
			}
			// [MGOOOOOO] A new mirror has its told look before its first states run, as what they spawn may take it over.
			if (bCreated)
				ghost_TakeLooks(id, pActor, pose, pTicLooks);
			// [MGOOOOOO] It runs its actor's first tic, but for what a legacy copy shown until now ran.
			if (bCreated && (pRing != NULL))
			{
				ms_TakeCopyRuns(id, *pRing);
				g_msFresh = (pFlight != NULL);
				ms_RunLeadIn(id, pActor, pWireState, pose, *pRing);
				g_msFresh = false;
			}
			// [Doruk-Aksoy] A new mirror owes the client scripts its server copy ran on its first tic, or entering a missile's death, before the mirror came.
			if (bCreated && (bEnds == false))
				ms_RunEntryScripts(id, pActor, pWireState, pose.tics, pose.appearAgeTics,
					pRing);
			// [Doruk-Aksoy] features/actor-hold: a held mirror is set and run by nothing below, a late joiner's from its first frame.
			const bool bStands = (bArrives == false) && (bEnds == false)
				&& ghost_HoldStep(id, pActor, pWireState, pose, pRing, wantSprite, wantFrame, animTics);
			// [Kaori-Chani] A new mirror whose actor spawned earlier replays from its spawn,
			// each step's actions on its tic, as a stall's late tracer's gates (c44d7).
			if (bCreated && (bStands == false) && (pRing != NULL) && (pFlight != NULL))
				ghost_FlightReplay(id, pActor, *pFlight, pRing, createdTics, pWireState, pose,
					animTics);
			const int replay = (bCreated && (bStands == false) && (pRing != NULL) && (pFlight == NULL))
				? ComputeMsSpawnReplay(pRing->bFresh && (pRing->seedTic == gametic),
					(int)pose.spawnAgeTics, animTics) : 0;
			// [Kaori-Chani] Each step where the path had the mirror, back along its seed record's
			// velocity, and none where that isn't known, as each ran at one spot (c44d12).
			const bool bPlaced = ComputeMsReplayPlaced(
				(pActor->GetDefault()->flags & MF_MISSILE) != 0,
				(pActor->velx != 0) || (pActor->vely != 0) || (pActor->velz != 0));
			if ((replay > 0) && bPlaced)
			{
				// [Kaori-Chani] Its spawn stay as fits the seed record's entry, as +RANDOMIZE cut
				// the server's, its first step on the spawn's tic (c44d14).
				pActor->tics = ms_SpawnStay(id, pActor, createdTics, pWireState, pose);
				pRing->clockTic -= replay;
				ms_JumpLog(id, "spawn replay", replay);
				// [Kaori-Chani] An end's replay stops at its Death, which ghost_RunEnd runs.
				ghost_AdvanceAnim(pActor, replay, pRing, false, NewestGameTic()
					- (bEnds ? (int)pose.appearAgeTics + 2 : 1 + animTics));
			}
			// [Kaori-Chani] One whose first record is its spawn state's, which nothing below sets,
			// walks from when that was told, as its later frames may never be (ghostactor.md).
			else if (bCreated && (bStands == false) && (pRing != NULL) && (pFlight == NULL) && (bEnds == false)
				&& (bArrives == false) && (pose.stateIdx == g_mirrorSyncedState[id]))
			{
				const int late = ComputeMsFirstLate(pRing->bFresh && (pRing->seedTic == gametic),
					ms_LeavesOn(pActor, pRing->clockTic, pActor->tics),
					ghost_FrozenLeaves(id, pActor, pose.appearToldTics, ComputeRecordLeaves(
						NewestGameTic() - (int)pose.appearAgeTics - 1, pose.tics, pActor->tics)));
				if (late > 0)
				{
					pRing->clockTic -= late;
					ms_JumpLog(id, "first late", late);
					ghost_AdvanceAnim(pActor, late, pRing, false, NewestGameTic() - 1 - animTics);
				}
			}
			int earlyCase = SNAPPROBE_EARLY_UNTESTED;
			// [Kaori-Chani] A record naming a state the mirror's run can't explain, a hit's Death,
			// holds back the owed tics' spawners, which the server ran none of.
			// [Kaori-Chani] As does the end of a flight that hit, whose tics the replay ran.
			const bool bHold = (bStands == false) && (pose.stateIdx != g_mirrorSyncedState[id]) && (animTics > 0)
				&& (bArrives == false)
				&& (ms_EarlyJump(pRing, pActor, pWireState, pose.appearAgeTics, animTics, earlyCase)
					|| ((pFlight != NULL) && pFlight->bDied));
			if (fua_csnap_missileprobe)
				probe_Early(id, pActor, pWireState, earlyCase);
			// [Kaori-Chani] The last server tic a snapshot confirms the walk to: the newest
			// told's, or the tic before a new record's entry, its set running from there (A14).
			// [MGOOOOOO] An end is always one, as its way may begin in the state it was told in last, a timed frame that goes round.
			const bool bNewRecord = bEnds || (pose.stateIdx != g_mirrorSyncedState[id])
				|| (g_mirrorEventSeq[id] != pose.eventSeq);
			// [Kaori-Chani] Or before a death chain's head, for a record naming a later state
			// of it, as the server left its run there (c44d7).
			int chainTics = 0;
			FState* const pChainHead = (bNewRecord && (pWireState != NULL))
				? ms_ChainHead(pActor, pWireState, chainTics) : NULL;
			const int departure = ComputeMsDepartureTic(
				NewestGameTic() - (int)pose.appearAgeTics - 1, chainTics);
			// [Kaori-Chani] Its head as the set floors it, past the last record off it (c44d11).
			const int confirmed = bNewRecord
				? departure + ms_DepartureCut(pActor, pChainHead, pWireState, departure) - 1
				: NewestGameTic() - 1;
			const int held = bArrives ? animTics
				: (bStands ? 0 : ghost_AdvanceAnim(pActor, animTics, pRing, bHold, confirmed));
			// [Kaori-Chani] The tics it held are owed to the next frame's advance.
			if ((held > 0) && (g_hot != NULL))
				g_hot[id].animTic = (WORD)(g_mirrorClock - held);
			// [Kaori-Chani] Listed while it holds, from an advance that ran its due tics alone.
			if (bAnimDue)
				ghost_NoteHeld(id, held);
			// [Kaori-Chani] Where the walk stands, which a record set below moves to its told tic.
			const int walkWas = (pRing != NULL) ? pRing->clockTic : 0;
			g_msSetClock = INT_MIN;

			// A resync only on a server animation change or an event.
			const bool bEvent = (g_mirrorEventSeq[id] != pose.eventSeq);
			if (bArrives == false)
				g_mirrorEventSeq[id] = pose.eventSeq;

			// [Doruk-Aksoy] features/subtic: the record's phase and carry, for a set below to put on the mirror.
			g_toldSubTic = { true, false, pose.subPhase, pose.subCarry, NULL };
			if ((bArrives == false) && (bEnds == false) && (bStands == false)
				&& ((pose.stateIdx != g_mirrorSyncedState[id]) || promotedToNear || bEvent))
			{
				const FState * const pPrevWire = ghost_StateFromIndex(pActor, g_mirrorSyncedState[id]);
				g_mirrorSyncedState[id] = pose.stateIdx;

				// [Doruk-Aksoy] A mirror on the record's frame, along a chain that meets the wire's and not resting at zero tics, is tracking it with nothing to correct.
				bool bAgreed = ComputeMirrorAgrees((pActor->sprite == wantSprite) && (pActor->frame == wantFrame),
					(const FState *)pActor->state, pActor->tics, (const FState *)pWireState,
					[](const FState * p) { return (const FState *)p->GetNextState(); });

				// Not pulled back from a final state the wire's leads to, which
				// replayed the last transition, an event's included.
				// [Doruk-Aksoy] But let go by an event of a later pass, whose wire state is the same one again.
				const bool bHoldTerminal = ghost_HoldsTerminal(pActor, pPrevWire, pWireState)
					&& ((bEvent == false) || (ms_ReentersRest(pRing, pActor, pWireState,
						NewestGameTic() - (int)pose.appearAgeTics - 1,
						(int)(pose.appearAgeTics - pose.appearToldTics), pose.tics) == false));
				// [Doruk-Aksoy] A rest the server went back from is left on the wire's state, even on the rest's own frame (a See whose first frame is Spawn's).
				if (bAgreed && (bHoldTerminal == false) && (pActor->state != pWireState)
					&& ghost_RestsAhead(pActor, pWireState))
					bAgreed = false;
				if (bHoldTerminal && ((bAgreed == false) || bEvent))
				{
					++g_animTerminalHeld;
					if (pRing != NULL)
						++g_msHold;
				}

				if (promotedToNear == false)
				{
					ghost_CensusByState(pActor, pWireState, (BYTE)tier, id);
					if (g_stLastAppearTic != NULL)
					{
						const int gap = pose.serverTic - g_stLastAppearTic[id];
						ghost_CensusGap(pActor, pWireState, gap);
						g_stLastAppearTic[id] = pose.serverTic;
					}
				}

				if (promotedToNear == false)
				{
					const unsigned int t = (tier < 3) ? (unsigned int)tier : 2u;
					if (bAgreed)
					{
						++g_animPredictOk;
						++g_animTierOk[t];
					}
					else
					{
						++g_animPredictMiss;
						++g_animTierMiss[t];
					}
				}
				// An event agreeing on the frame still sets the phase, as a
				// state entered again (a weapon refiring) changes only that.
				if (bAgreed && bEvent && (bHoldTerminal == false))
				{
					FState * const pEvWire = ghost_StateFromIndex(pActor, pose.stateIdx);
					if (pEvWire != NULL)
					{
						// The APPEARANCE clock: qtics is as old as the thing that
						// carried it, not as old as the last record of any kind.
						ms_RecordSet(pRing, pActor, pEvWire, true, false, wantSprite, wantFrame,
							pose.tics, pose.appearAgeTics, pose.appearToldTics,
							SNAPPROBE_ROUTE_EVENT);
						++g_evPhaseForced;
					}
				}

				const int toldLeaves = ghost_FrozenLeaves(id, pActor, pose.appearToldTics,
					ComputeRecordLeaves(NewestGameTic() - (int)pose.appearAgeTics - 1,
						pose.tics, -1));
				// [Kaori-Chani] Or by frame alone, where the mirror's walk leaves the record's
				// state over a tic off its told tics, as the server derives what follows from them.
				// [Kaori-Chani] And a new one in its spawn state that can't reach it by then.
				const int mirrorLeaves = ms_MirrorLeaves(pActor, pWireState, pose.appearAgeTics);
				const bool bNewSets = (pWireState != NULL) && (pFlight == NULL)
					&& ComputeNewMirrorSets(bCreated, pActor->state == pActor->SpawnState,
						pActor->state == pWireState, mirrorLeaves);
				if (bAgreed && (bEvent == false) && (bHoldTerminal == false)
					&& (ComputeAgreedRecordSets(mirrorLeaves, toldLeaves) || bNewSets))
					ms_RecordSet(pRing, pActor, pWireState, true, false, wantSprite, wantFrame,
						pose.tics, pose.appearAgeTics, pose.appearToldTics,
						SNAPPROBE_ROUTE_RECORD);

				if ((bAgreed == false) && (bHoldTerminal == false))
				{
					int steps = -1;
					FState * pMatch = ghost_FindState(pActor, wantSprite, wantFrame, &steps);
					if (promotedToNear == false)
					{
						if (steps >= 0)
						{
							++g_animBehind[(steps < 4) ? steps : 4];
						}
						else
						{
							// Walking forward from the wire's frame finds a
							// mirror that ran past it.
							int back = -1;
							FState * pFromWire = ghost_FindState(pActor, wantSprite, wantFrame);
							if (pFromWire != NULL)
							{
								const FState * pWalk = pFromWire->GetNextState();
								for (int step = 0; (step < 8) && (pWalk != NULL); ++step)
								{
									if (pWalk == pActor->state) { back = step + 1; break; }
									pWalk = pWalk->GetNextState();
								}
							}
							if (back >= 0)
								++g_animAhead;
							else
								++g_animOffChain;
						}
					}

					// The state the wire names over the search's, which at a
					// branch favours the chain the client is on.
					FState * pWire = ghost_StateFromIndex(pActor, pose.stateIdx);
					++g_stateRecs;

					// ghost_SetStateSafe takes a NULL match and a dead end.
					ms_RecordSet(pRing, pActor, (pWire != NULL) ? pWire : pMatch, pWire != NULL, false,
						wantSprite, wantFrame, pose.tics, pose.appearAgeTics,
						pose.appearToldTics, SNAPPROBE_ROUTE_RECORD);
				}
				// [Doruk-Aksoy] features/subtic: a mirror agreeing on the record's state, with no set, keeps its own carry unless the told one is off it, or is another pass's of a loop the mirror is a lap off in.
				if ((pActor->state == pWireState) && (ms_OnOtherPass(pRing, pActor, pWireState,
					NewestGameTic() - (int)pose.appearAgeTics - 1) == false))
					ghost_TakeToldSubTic(pActor, true);
			}

			// A stale wire and a disagreeing mirror take the wire's frame, once
			// per wire frame (g_mirrorHardFrame).
			if ((pose.ageMS > (unsigned int)GHOST_ANIM_RESYNC_MS) && (bArrives == false)
				&& (bEnds == false) && (bStands == false)
				&& (pose.stateIdx != g_mirrorHardFrame[id])
				&& ((pActor->sprite != wantSprite) || (pActor->frame != wantFrame)))
			{
				g_mirrorHardFrame[id] = pose.stateIdx;
				FState* pHardWire = ghost_StateFromIndex(pActor, pose.stateIdx);
				// The same guard, with no frame forced after the set, which the
				// aging has moved on.
				if (ghost_RestsAhead(pActor, pHardWire))
				{
					++g_animTerminalHeldHard;
					if (pRing != NULL)
						++g_msHold;
				}
				// [Kaori-Chani] Nor is a mirror set past a wire's state that ended by its clock, on
				// its chain: the walk the server derived, which is why the wire went stale.
				else if (ms_WalkedOn(id, pActor, pHardWire, pose.tics, pose.appearAgeTics,
					pose.appearToldTics) == false)
					ms_RecordSet(pRing, pActor, (pHardWire != NULL) ? pHardWire
						: ghost_FindState(pActor, wantSprite, wantFrame), pHardWire != NULL, true,
						wantSprite, wantFrame, pose.tics, pose.appearAgeTics,
						pose.appearToldTics, SNAPPROBE_ROUTE_HARD);
				g_mirrorSyncedState[id] = pose.stateIdx;
			}
			g_toldSubTic.bOn = false;
			// [Kaori-Chani] A set aged the state to its told tic, so it owes only the clock's tics
			// past the walk, the fade's tic and the held list with it, the ring's clock unmoved.
			// [Kaori-Chani] One set past the clock, with a ring or none, waits for it instead.
			const int walkNow = (pRing != NULL) ? pRing->clockTic : g_msSetClock;
			if ((g_hot != NULL) && ((pRing != NULL) ? (walkNow != walkWas)
				: (walkNow > g_mirrorClock)))
			{
				const int owed = ComputeSetOwed(ComputeWalkSince(g_mirrorClock,
					g_hot[id].animTic), g_mirrorClock, walkNow);
				g_hot[id].animTic = (WORD)(g_mirrorClock - owed);
				if (bAnimDue)
					ghost_NoteHeld(id, (owed > 0) ? owed : 0);
			}
			// [MGOOOOOO] The mirror's own state keeps its picture too: each part told, only while the record's state keeps it, as a mirror ahead of it set its own.
			if (bWears && (bWalks == false))
			{
				const StateLook own = { (WORD)pActor->sprite, (BYTE)pActor->frame };
				const StateLook look = ComputeShownLook(own, StateKeeps(pActor->state), ComputeShownLook(own, wireKeeps, heldLook));
				pActor->sprite = look.sprite;
				pActor->frame = look.frame;
			}
		}
		else if (bEnds == false)
		{
			// At or above the level the wire frame, the synced marker kept in
			// step for a later promotion.
			pActor->sprite = wantSprite;
			pActor->frame = wantFrame;
			g_mirrorSyncedState[id] = pose.stateIdx;
			// [Kaori-Chani] A tier that draws the wire's frame holds nothing.
			ghost_NoteHeld(id, 0);
		}
		if (bEnds && (bArrives == false))
			ghost_RunEnd(id, pActor, pWireState, pose);
		g_keptAt.pActor = NULL;
		segs.Mark(kSegAnimWalk);
		segs.bAnim = false;

		// [Kaori-Chani] A copied sprite over the state's, while the pose is in the state it
		// names, before a recording reads what the mirror draws.
		if ((told.held != 0) && (bKeptLook == false) && (pose.stateIdx == told.state) && (told.sprite < sprites.Size()))
		{
			pActor->sprite = told.sprite;
			pActor->frame = told.frame;
			ghost_NoteWorn(id, pActor, { true, true }, SNAP_WORN_EXACT, told.state, bToldNew);
		}
		else if ((g_toldWorn[id] != SNAP_WORN_NOT) && (bWalks == false))
		{
			// [Doruk-Aksoy] Told no more, it goes back to its own state's picture, the parts that state keeps aside.
			// [MGOOOOOO] But one still told for the state before is worn till its end or another comes, for ghost_TakeOff to know those parts by.
			if (bKeptLook)
				g_toldWorn[id] = SNAP_WORN_NOT;
			if (pActor->state != NULL)
			{
				const StateLook look = ComputeShownLook({ (WORD)pActor->state->sprite, (BYTE)pActor->state->GetFrame() },
					StateKeeps(pActor->state), { (WORD)pActor->sprite, (BYTE)pActor->frame });
				pActor->sprite = look.sprite;
				pActor->frame = look.frame;
			}
		}
		// [Kaori-Chani] A scripted marine's override over its spawn sprite, by
		// AScriptedMarine::Tick's rule, which a mirror is never told otherwise.
		const WORD marine = g_ghostMarine[id];
		if ((marine != 0) && (marine < sprites.Size()) && (pActor->SpawnState != NULL)
			&& (pActor->sprite == pActor->SpawnState->sprite))
			pActor->sprite = marine;
		// [MGOOOOOO] And over the same a left body's skin.
		const WORD* const pSkin = (g_bodySkins.CountUsed() != 0) ? g_bodySkins.CheckKey(id) : NULL;
		if ((pSkin != NULL) && (pActor->SpawnState != NULL) && (pActor->sprite == pActor->SpawnState->sprite))
			pActor->sprite = *pSkin;

		// What the mirror draws after the advance and resync, on change.
		if ((g_recLastDrawn != NULL) && (fua_csnap_recmirror > 0)
			&& ((id % (unsigned int)(int)fua_csnap_recmirror) == 0))
		{
			// The drawn sprite and frame, as qstate is kept only where
			// local animation runs.
			const DWORD shown = ((DWORD)pActor->sprite << 8) | (DWORD)pActor->frame;
			if (shown != g_recLastDrawn[id])
			{
				g_recLastDrawn[id] = shown;
				RecorderMirror(id,
					QStateForState(pActor->GetClass(), pActor->state),
					pActor->sprite, pActor->frame,
					(pActor->tics >= 0 && pActor->tics < 255) ? (BYTE)pActor->tics : (BYTE)255);
			}
		}

		ghost_EndOwnLooks(id, pActor);
		ghost_TakeLooks(id, pActor, pose, pTicLooks);
		ghost_PutOwnLooks(id, pActor, pose.renderstate);
		ghost_PutFlicker(id, pActor);

		// The client's own copy hidden, catching any the packet path missed.
		ghost_HideLegacy(id, pActor, true);
		ghost_FollowFlags(id, pActor);

		// Particle effects, which only P_RunEffects reads.
		pActor->effects = UnpackEffects(pose.effects) | (ghost_RespawnEffect(id) & FX_RESPAWNINVUL);

		// Misc bits (see snap_CaptureActor).
		if ((pose.misc & SNAPMISC_INVISIBLE)
			|| (bEnds && ComputeEndHides(bArrives, pose.posAheadMS)))
			pActor->renderflags |= RF_INVISIBLE;
		else
			pActor->renderflags &= ~RF_INVISIBLE;

		// A player mirror's crouch, assigned rather than integrated, its
		// height following so the solid box is short.
		{
			const int crouchPlayer = MirrorPlayerNum(pActor);
			if ((crouchPlayer >= 0) && (crouchPlayer < MAXPLAYERS))
			{
				const APlayerPawn* const pPawn = ghost_PlayerPawn(crouchPlayer, pActor);
				ghost_TakeCrouch(players[crouchPlayer], pPawn, pose.misc);
				const fixed_t was = pActor->height;
				pActor->height = ghost_PlayerHeight(crouchPlayer, pActor, pose.misc);
				// [Kaori-Chani] One who hangs slides by their top, which a crouch leaves in place.
				if (bPlayed && (pActor->PrevZ != pActor->z) && (LeadHang(pPawn, pose.misc) != 0))
					pActor->PrevZ += was - pActor->height;
			}
		}
		// [Kaori-Chani] Where this visit leaves it, and whether solid, for the far skip to read.
		g_hot[id].x = pActor->x;
		g_hot[id].y = pActor->y;
		g_hot[id].bSolid = ((pActor->flags & MF_NOCLIP) == 0);
		if (bMayRest && bIdle)
		{
			SnapRestVisit rest;
			rest.bIdle = true;
			SnapFade fade;
			rest.bMoves = pose.extrapolated || GhostFade(id, fade) || (pTicLooks != NULL)
				|| (ComputeHeldSampleKeeps(sampleExit, renderMS, GhostEnterMS(id)) == false)
				|| g_mirrorWireLooks[id].alphaOwed || g_mirrorWireLooks[id].faded
				|| zx::decorateuzdoom::ComputeKeepsShownStart(pActor->renderflags,
					pActor->renderflags2)
				// [Kaori-Chani] A turn the next tic's start ends, or looks a flag just dropped.
				|| (pActor->PrevAngle != pActor->angle)
				|| ((g_shown.CountUsed() > 0) && (ghost_ShownOf(id) != NULL));
			rest.bOwed = bTargetWaits || ghost_UvWaits(id) || (g_held[id] != 0)
				|| (g_hot[id].animTic != (WORD)g_mirrorClock)
				|| ((pose.stateIdx != g_mirrorHardFrame[id])
					&& ((pActor->sprite != wantSprite) || (pActor->frame != wantFrame)));
			rest.bDriven = (id <= MAXPLAYERS) || (pFlight != NULL) || bEnds || bStuck
				|| ghost_InChain(pActor) || (g_wasHeld[id] != 0)
				|| ((pActor->fua_flags & FUAF_HELD) != 0) || (g_hidLegacy[id] != 0)
				|| ((pExactVel != NULL) && (pExactVel != pActor)) || ghost_Trails(pActor);
			ghost_TakeRest(id, pActor, rest);
		}
		segs.Mark(kSegShow);
	}
	ghost_RestCompare();
	segs.End();
	ghost_SpanEnd(s_mirrorsTime, mirrorsStart);
	ms_RunClientSetups();
	if (bCheck)
	{
		// [Kaori-Chani] With no present id the full round never started to take the mirrors.
		if (nFull == 0)
			ghost_CheckTake();
		ghost_CheckCompare();
	}
	ghost_CompactListed(g_drift, g_driftIds);
	ghost_CompactListed(g_held, g_heldIds);
	// [Kaori-Chani] On a run within the tic, the held tics an earlier run left that this one didn't
	// pay, for ghost/held_unpaid.
	unsigned int nHeldUnpaid = 0;
	for (unsigned int k = 0; bSameTic && (k < g_heldIds.Size()); ++k)
	{
		const unsigned int id = g_heldIds[k];
		// [Kaori-Chani] Not a mirror whose ghost left, which runs nothing while its leave holds and
		// whose tics go with it (B.21).
		const unsigned int unpaid = ((g_heldRun[id] != g_ghostFrames) && GhostPresent(id))
			? g_heldTics[id] : 0u;
		nHeldUnpaid += unpaid;
		// [Kaori-Chani] The window's first, as visited or not, a packet pass visiting only its list
		// and a full one every present ghost.
		if ((unpaid > 0) && (g_unpaidFirstId == 0))
		{
			g_unpaidFirstId = id;
			g_unpaidFirstTics = unpaid;
			g_unpaidFirstType = g_mirror[id]->GetClass();
			g_bUnpaidFirstVisited = (bPartial == false) || (g_visitPass[id] == g_visitRound);
		}
	}

	// Every remote player's own actor follows its ghost once a gametic, as
	// players[].mo is what everything else reads.
	if (g_realPoseTic != gametic)
	{
		ZX_ZONE("ghost/players");
		g_realPoseTic = gametic;
		for (unsigned int pl = 0; pl < (unsigned int)MAXPLAYERS; ++pl)
			ghost_FollowPawn(pl, renderMS, tickEndMS);

		// [Doruk-Aksoy] Every other hidden legacy copy follows its mirror the same once a gametic.
		for (unsigned int m = 0; m < g_mirrorIds.Size(); ++m)
		{
			const unsigned int mid = g_mirrorIds[m];
			if (g_mirror[mid] != NULL)
				ghost_FollowLegacy(mid, g_mirror[mid], tickEndMS);
		}
	}
	// [MGOOOOOO] And within a tic those a packet moved, whose touch this run takes before the next tic's PlaceCopies looks.
	else
		ghost_FollowMoved(tickEndMS);

	ghost_PutIcons();

	// [Kaori-Chani] Kept loops whose id left before its mirror entered go with it.
	if (!g_keptLoops.empty())
		ghost_ForgetLeftLoops();

	// Destroys mirrors whose ghost has left, by swap-with-last removal.
	static const zx::telemetry::Counter s_destroyTime = ghost_TimeCounter("ghost/destroy");
	const int64_t destroyStart = ghost_SpanStart();
	for (unsigned int id = 1; id <= MAXPLAYERS; ++id)
	{
		if ((g_unmirrored[id] == false) || GhostPresent(id))
			continue;
		g_unmirrored[id] = false;
		if (g_mirror[id] == NULL)
			ghost_ForgetTold(id);
	}
	for (unsigned int k = 0; k < g_mirrorIds.Size(); )
	{
		const unsigned int id = g_mirrorIds[k];
		// [Kaori-Chani] Its last frames as the leave comes, once, and none in a reset.
		if ((GhostPresent(id) == false) && (g_mirror[id] != NULL) && (g_smoothInReset == false)
			&& (g_heldLeaves.CheckKey(id) == NULL) && LeftWithin(id, 0xFFFFFFFFu))
			ms_RunLast(id, false);
		// [Kaori-Chani] Unless its smoothing still owes, when it stays until it lands (B.21).
		const bool leaving = (GhostPresent(id) == false) && (g_mirror[id] != NULL)
			&& (ghost_HoldLeave(id, renderMS) == false);

		if (leaving)
			ghost_DestroyLeft(id);
		else if (g_mirror[id] != NULL)
		{
			// Still present and alive: keep it, advance.
			++k;
			continue;
		}
		// else: reference already dropped elsewhere (level teardown) - fall
		// through and remove the dead entry.

		// Slot k takes the tail and is examined again.
		const unsigned int last = g_mirrorIds.Size() - 1;
		if (k != last)
			g_mirrorIds[k] = g_mirrorIds[last];
		unsigned int popped;
		g_mirrorIds.Pop(popped);
	}
	ghost_SpanEnd(s_destroyTime, destroyStart);

	// [Kaori-Chani] After placement and alpha: what each flagged mirror was shown with.
	ghost_KeepShown();

	// Which ids hold a mirror this frame, telling next frame's recreate from
	// a new ghost.
	if (g_hadMirror != NULL)
	{
		ZX_ZONE("ghost/had_mirror");
		memset(g_hadMirror, 0, SNAP_MAXID);
		for (unsigned int m = 0; m < g_mirrorIds.Size(); ++m)
			g_hadMirror[g_mirrorIds[m]] = 1;
	}

	// [Kaori-Chani] The run's sampled part times and its counts, the lookups and walk steps since
	// the last run's.
	ghost_SegFlush(segs);
	ZX_COUNT("ghost/far_skips", "mirrors", nFarSkip);
	ZX_COUNT("ghost/early_far_skips", "mirrors", nEarlyFar);
	ZX_COUNT("ghost/ring_mirrors", "mirrors", nRing);
	ZX_COUNT("ghost/relinks", "mirrors", nRelink);
	ZX_COUNT("ghost/wall_traced", "mirrors", nWallTraced);
	ZX_COUNT("ghost/wall_sweeps", "mirrors", nWallSweep);
	ZX_COUNT("ghost/wall_reuses", "mirrors", nWallReuse);
	ZX_COUNT("ghost/wall_rests", "mirrors", nWallRest);
	ZX_COUNT("ghost/wall_things_seen", "actors", g_thingsSeen);
	ZX_COUNT("ghost/wall_things_met", "actors", g_thingsMet);
	g_thingsSeen = 0;
	g_thingsMet = 0;
	// [Kaori-Chani] The ids touched since the last run, which a packet's pass would visit, by kind.
	SnapPassTouched touched;
	TakePassTouched(touched);
	ZX_COUNT("ghost/touched_ids", "ids", touched.ids);
	ZX_COUNT("ghost/touched_records", "ids", touched.records);
	ZX_COUNT("ghost/touched_events", "ids", touched.events);
	ZX_COUNT("ghost/touched_enters", "ids", touched.enters);
	ZX_COUNT("ghost/touched_leaves", "ids", touched.leaves);
	ZX_COUNT("ghost/touched_commands", "ids", touched.commands);
	ZX_COUNT("ghost/partial_visits", "mirrors", nPartial);
	ZX_COUNT("ghost/anim_held", "mirrors", nAnimHeld);
	ZX_COUNT("ghost/tic_visits", "mirrors", nTicVisits);
	ZX_COUNT("ghost/tic_idle", "mirrors", nTicIdle);
	ZX_COUNT("ghost/rest_skips", "mirrors", nRestSkips);
	ZX_COUNT("ghost/rest_wakes", "mirrors", g_restWakes);
	ZX_COUNT("ghost/rest_models", "mirrors", g_restModels);
	g_restSkipsWin += nRestSkips;
	g_restWakesWin += g_restWakes;
	g_restModelsWin += g_restModels;
	g_restWakes = g_restModels = 0;
	ZX_COUNT("ghost/touched_far_skips", "ids", nTouchedFar);
	ZX_COUNT("ghost/held_unpaid", "tics", nHeldUnpaid);
	g_heldUnpaidWin += nHeldUnpaid;
	g_animHeldWin += nAnimHeld;
	g_ticVisitsWin += nTicVisits;
	g_ticIdleWin += nTicIdle;
	g_touchedFarWin += nTouchedFar;
	g_wallTraced += nWallTraced;
	g_wallSweeps += nWallSweep;
	g_wallReuses += nWallReuse;
	g_wallRests += nWallRest;
	ZX_COUNT("ghost/shown_lookups", "lookups", g_shownLookups);
	ZX_COUNT("ghost/walk_steps", "steps", g_walkSteps);
	g_shownLookups = 0;
	g_walkSteps = 0;

	// This frame's per-tier counts and elapsed time, averaged in the report.
	g_ghostSelfRaw += (QWORD)(TIC_GetRawCounter() - ghostStartRaw);

	// [Kaori-Chani] The tics the loop ran since the last ghost frame, the gametic this one stands
	// at less the previous one's.
	{
		static int s_lastGametic = 0;
		if ((gametic > s_lastGametic) && (s_lastGametic != 0))
			g_frameTicsRun += (unsigned long long)(gametic - s_lastGametic);
		s_lastGametic = gametic;
	}

	g_ghostNearAccum += nNear;
	g_ghostMidAccum += nMid;
	g_ghostFarAccum += nFar;
	g_ghostRelinkAccum += nRelink;
	g_ghostSolidAccum += nSolid;
	g_ghostSolidCorpseAccum += nSolidCorpse;
	g_ghostSolidChangeAccum += nSolidChange;
	g_ghostLinkedAccum += nLinked;
	g_ghostLinkChangeAccum += nLinkChange;
	g_ghostRelinkRaw += relinkRaw;
	if (nSolid > g_ghostSolidMax)
		g_ghostSolidMax = nSolid;
	g_ghostCreateAccum += nCreate;
	g_ghostRecreateAccum += nRecreate;
	++g_ghostCensusFills;
	if (nNear > g_ghostNearMax)
		g_ghostNearMax = nNear;
	if (nRelink > g_ghostRelinkMax)
		g_ghostRelinkMax = nRelink;

	g_bDrawnHave = PlaysPlayers();

	// [Kaori-Chani] The tail, which a skipped run takes too.
	ghost_FrameTail();
}

//*****************************************************************************
// CLIENT_ReadActorFromNetID's mirror fallback, kept here with its counters.

// The sound counters, defined in cl_main.cpp beside the sound trace that reads them.
extern unsigned int g_ghostSndLegacy, g_ghostSndMirror, g_ghostSndLost;
extern unsigned int g_ghostSndWrongClass, g_ghostSndLostLeft;
extern unsigned int g_ghostSndLostNoMirror, g_ghostSndLostNoGhost;
extern char g_ghostSndLegacyClass[64];
// Blood and conversation resolve the same way but keep their own counters, so each family's
// figures stay comparable with what was measured for it.
unsigned int g_ghostBloodLegacy = 0, g_ghostBloodMirror = 0, g_ghostBloodLost = 0;
unsigned int g_ghostConvLegacy = 0, g_ghostConvMirror = 0, g_ghostConvLost = 0;
// [Kaori-Chani] The net ids a standing mirror may answer, scripts', a monster's rail and a quake's
// centre, with a miss's cause as the sound's are told apart.
static unsigned int g_netidLegacy = 0, g_netidMirror = 0, g_netidLost = 0;
static unsigned int g_netidLostLeft = 0, g_netidLostNoMirror = 0, g_netidLostNoGhost = 0;

// How recently an entity may have left and still have its sound counted against that
// departure rather than against never having been known.
#define CLIENT_DEPARTED_SOUND_MS	500

// The three families share this path and keep their own counters, and a miss records which
// of the three causes it was.
static void ghost_ResolveCounted( unsigned short netID, const PClass *subclass,
	AActor *&actor, const char *commandName )
{
	const bool bBlood = ( strnicmp( commandName, "SpawnBlood", 10 ) == 0 );
	const bool bConv = ( stricmp( commandName, "StartConversation" ) == 0 );

	if ( actor != NULL )
	{
		// [Kaori-Chani] From level 2 this actor's sound events play on its mirror, the one drawn,
		// so a sound command, a stop included, takes the mirror too and finds what plays there.
		AActor *pMirror = (( bBlood == false ) && ( bConv == false ) && ( actor->player == NULL )
			&& ( LegacyLevel( ) >= SNAPLEGACY_ANIM )) ? MirrorForNetID( netID, false ) : NULL;
		if (( pMirror != NULL ) && pMirror->IsKindOf( subclass ))
		{
			// [MGOOOOOO] What began on the copy before the mirror entered goes along, so a stop or a new sound finds it.
			S_RelinkSound( actor, pMirror );
			actor = pMirror;
			++g_ghostSndMirror;
			return;
		}
		if ( bBlood )
			++g_ghostBloodLegacy;
		else if ( bConv )
			++g_ghostConvLegacy;
		else
		{
			++g_ghostSndLegacy;
			if (( g_ghostSndLegacyClass[0] == '\0' ) && ( actor->GetClass( ) != NULL ))
			{
				// Copied rather than pointed at: a name table entry outlives this
				// call, but a copy cannot be wrong about that.
				strncpy( g_ghostSndLegacyClass, actor->GetClass( )->TypeName.GetChars( ),
					sizeof( g_ghostSndLegacyClass ) - 1 );
				g_ghostSndLegacyClass[sizeof( g_ghostSndLegacyClass ) - 1] = '\0';
			}
		}
		return;
	}

	actor = MirrorForNetID( netID );
	if ( actor == NULL )
	{
		if ( bBlood )
			++g_ghostBloodLost;
		else if ( bConv )
			++g_ghostConvLost;
		else
		{
			++g_ghostSndLost;
			// Three causes with opposite fixes, in this order because a departed
			// ghost is also absent and would otherwise read as never known.
			if ( LeftWithin( netID, CLIENT_DEPARTED_SOUND_MS ))
				++g_ghostSndLostLeft;
			else if ( GhostPresent( netID ))
				++g_ghostSndLostNoMirror;
			else
				++g_ghostSndLostNoGhost;
		}
		return;
	}

	if ( actor->IsKindOf( subclass ) == false )
	{
		++g_ghostSndWrongClass;		// rejected by the class test below
		return;
	}

	if ( bBlood )
		++g_ghostBloodMirror;
	else if ( bConv )
		++g_ghostConvMirror;
	else
		++g_ghostSndMirror;
}

// [Kaori-Chani] The commands whose actor a standing mirror may be: a script's activator, a
// monster's rail, a camera and what hurt or killed a player; below level 3 a hidden copy is it.
static bool ghost_StandInCommand( const char *commandName )
{
	return ( commandName != NULL ) && (( stricmp( commandName, "ACSScriptExecute" ) == 0 )
		|| ( stricmp( commandName, "ACSSendString" ) == 0 )
		|| ( stricmp( commandName, "FuaACSScriptExecuteRefs" ) == 0 )	// [Doruk-Aksoy] fua_NamedExecuteRefs, as ACSScriptExecute
		|| ( stricmp( commandName, "WeaponRailgun" ) == 0 )
		|| ( stricmp( commandName, "SetPlayerCamera" ) == 0 )
		|| ( stricmp( commandName, "DamagePlayer" ) == 0 )
		|| ( stricmp( commandName, "DamagePlayerWithType" ) == 0 )
		|| ( stricmp( commandName, "KillPlayer" ) == 0 ));
}

// [Kaori-Chani] The stand-ins whose Execute waits for a mirror yet to enter, a script's and a
// camera's; a rail, a hurt and a death run at once with what they find, as legacy's do.
static bool ghost_StandInWaits( const char *commandName )
{
	return ( stricmp( commandName, "ACSScriptExecute" ) == 0 )
		|| ( stricmp( commandName, "ACSSendString" ) == 0 )
		|| ( stricmp( commandName, "FuaACSScriptExecuteRefs" ) == 0 )
		|| ( stricmp( commandName, "SetPlayerCamera" ) == 0 );
}

// [Kaori-Chani] A net id a standing mirror may answer: the legacy actor holding it, else that
// mirror, each counted and a miss by its cause; net id 0 names no actor and is not counted.
static AActor* ghost_ResolveStandIn( unsigned int netID, AActor *pLegacy )
{
	if ( netID == 0 )
		return NULL;
	if ( pLegacy != NULL )
	{
		++g_netidLegacy;
		return pLegacy;
	}
	AActor *pMirror = zx::netsnapshot::MirrorForNetID( netID, false );
	if ( zx::netsnapshot::MirrorStandsIn( pMirror ))
	{
		++g_netidMirror;
		return pMirror;
	}
	++g_netidLost;
	if ( LeftWithin( netID, CLIENT_DEPARTED_SOUND_MS ))
		++g_netidLostLeft;
	else if ( GhostPresent( netID ))
		++g_netidLostNoMirror;
	else
		++g_netidLostNoGhost;
	return NULL;
}

AActor* zx::netsnapshot::ActorForNetID( unsigned int netID )
{
	AActor *pLegacy = ( netID < 65536 )
		? g_ActorNetIDList.findPointerByID( (unsigned short)netID ) : NULL;
	// [Kaori-Chani] Only a client holds mirrors; a server or single player keeps the legacy lookup.
	return NETWORK_InClientMode( ) ? ghost_ResolveStandIn( netID, pLegacy ) : pLegacy;
}

// The commands whose actor may be a mirror, every other
// one naming a snapshot-owned actor being dropped deliberately; see the module's README.
static bool ghost_CommandAcceptsGhost( const char *commandName )
{
	if ( commandName == NULL )
		return false;

	return ( stricmp( commandName, "SoundActor" ) == 0 )
		|| ( stricmp( commandName, "SoundActorIfNotPlaying" ) == 0 )
		|| ( stricmp( commandName, "StopSound" ) == 0 )
		|| ( stricmp( commandName, "FuaSoundVolume" ) == 0 )	// [Doruk-Aksoy] ACS SoundVolume, a channel change as StopSound is
		|| ( stricmp( commandName, "FuaSoundPitch" ) == 0 )	// [Doruk-Aksoy] A_SoundPitch, as FuaSoundVolume
		|| ( stricmp( commandName, "FuaSoundActorAt" ) == 0 )	// [Doruk-Aksoy] A_StartSound's startTime, as SoundActor
		|| ( stricmp( commandName, "SpawnBlood" ) == 0 )
		|| ( stricmp( commandName, "SpawnBloodSplatter" ) == 0 )
		|| ( stricmp( commandName, "SpawnBloodSplatter2" ) == 0 )
		|| ( stricmp( commandName, "StartConversation" ) == 0 );
}

// [Kaori-Chani] The commands a standing mirror takes when its id has no legacy copy: a stick, and
// a property set, which level 3 sends only for StickHostAlpha (SuppressesLegacyProperty).
static bool ghost_MirrorHoldsCommand( const char *commandName )
{
	return ( commandName != NULL ) && (( stricmp( commandName, "FuaThingStick" ) == 0 )
		|| ( stricmp( commandName, "SetThingProperty" ) == 0 ));
}

// [Kaori-Chani] The id a call that found no actor waits on, else 0: a named id not just gone, at
// level 3 with snapshot traffic flowing, so a mirror may still enter for it.
static unsigned int ghost_EarlyPendingFor( unsigned int netID )
{
	if ( netID == 0 )
		return 0;
	// [Kaori-Chani] An id a client script removed gets no mirror to wait for, so it is dropped.
	if ( GhostHiddenByScript( netID ))
	{
		++g_earlyHidden;
		return 0;
	}
	return zx::netsnapshot::MirrorMayEnter( netID ) ? netID : 0;
}

bool zx::netsnapshot::MirrorMayEnter( unsigned int netID )
{
	if (( netID == 0 ) || GhostHiddenByScript( netID ))
		return false;
	const bool bMirrors = g_ghostsOn && ( LegacyLevel( ) >= SNAPLEGACY_EXISTENCE );
	return bMirrors && ( LeftWithin( netID, CLIENT_DEPARTED_SOUND_MS ) == false );
}

static void ghost_ForgetLeftLoops()
{
	ZX_ZONE("ghost/forget_loops");
	g_keptLoops.erase(std::remove_if(g_keptLoops.begin(), g_keptLoops.end(),
		[](const ZxLoopingSound &loop)
		{
			const size_t netID = reinterpret_cast<size_t>(loop.actor);
			return LeftWithin((unsigned int)netID, CLIENT_DEPARTED_SOUND_MS);
		}), g_keptLoops.end());
}

// [Kaori-Chani] The sound commands whose actor may be null, so that a loop's start, stop, volume
// or pitch for a mirror yet to enter is kept for it.
static bool ghost_CommandKeepsSound( const char *commandName )
{
	return ( stricmp( commandName, "SoundActor" ) == 0 )
		|| ( stricmp( commandName, "SoundActorIfNotPlaying" ) == 0 )
		|| ( stricmp( commandName, "FuaSoundActorAt" ) == 0 )
		|| ( stricmp( commandName, "StopSound" ) == 0 )
		|| ( stricmp( commandName, "FuaSoundVolume" ) == 0 )
		|| ( stricmp( commandName, "FuaSoundPitch" ) == 0 );
}

// [Kaori-Chani] The sound commands, which leave GhostFrame's input alone: a sound plays at once,
// and a point sound waits for ghost_AttachPointSounds, which a skipped run runs too.
static bool ghost_SoundCommand( const char *commandName )
{
	return ( commandName != NULL ) && ghost_CommandKeepsSound( commandName );
}

void zx::netsnapshot::ResolveThroughMirror( unsigned short netID, const PClass *subclass,
	AActor *&actor, const char *commandName )
{
	// [Kaori-Chani] Any other command naming an actor is new input, so GhostFrame's next run isn't
	// skipped.
	if ( ghost_SoundCommand( commandName ) == false )
	{
		BumpGhostInput( );
		// [Kaori-Chani] And its id is the next packet pass's to visit.
		NotePassCommand( netID );
		ghost_WakeRest( netID );
	}
	// [Kaori-Chani] Each parse clears the last miss; a sound command that finds nothing notes it.
	g_keptMissID = 0;
	// [Kaori-Chani] And a model text notes its id, found or not, for its Execute to keep.
	const bool bModelText = ( commandName != NULL )
		&& ( stricmp( commandName, "FuaThingModelData" ) == 0 );
	g_modelTextID = bModelText ? netID : 0;
	if ( ghost_CommandAcceptsGhost( commandName ))
	{
		ghost_ResolveCounted( netID, subclass, actor, commandName );
		if (( actor == NULL ) && ghost_CommandKeepsSound( commandName ))
			g_keptMissID = netID;
	}
	else if (( actor == NULL ) && ghost_MirrorHoldsCommand( commandName ))
	{
		AActor *pMirror = MirrorForNetID( netID, false );
		if ( MirrorStandsIn( pMirror ) && pMirror->IsKindOf( subclass ))
			actor = pMirror;
	}
	else if ( ghost_StandInCommand( commandName ))
	{
		AActor *pFound = ghost_ResolveStandIn( netID, actor );
		actor = (( pFound != NULL ) && pFound->IsKindOf( subclass )) ? pFound : actor;
		// [Kaori-Chani] A script's or a camera's id naming an actor not here yet, nor just gone,
		// is noted for its Execute where a mirror may still enter; other parses clear it.
		const bool bWaits = ghost_StandInWaits( commandName );
		g_earlyPendingID = ( bWaits && ( pFound == NULL )) ? ghost_EarlyPendingFor( netID ) : 0;
	}
}

unsigned int zx::netsnapshot::RunGhostInputSelfTests()
{
	// [Kaori-Chani] Refused on a client, whose map the resets below would drop.
	if (NETWORK_InClientMode())
	{
		Printf("fua_snap_selftest: SKIPPED the ghost-input stamp block - this is a client, whose "
			"map its resets would drop. Run it before connecting.\n");
		return 0;
	}
	SelfTestBlock("ghost-input stamp");
	unsigned int failures = 0;
	unsigned int stamp = GhostInputStamp();
	// [Kaori-Chani] A writer's verdict: whether the stamp moved since the last, as it should.
	const auto expect = [&failures, &stamp](const char *pszWriter, bool bBumps)
	{
		const bool bMoved = (GhostInputStamp() != stamp);
		stamp = GhostInputStamp();
		if (bMoved != bBumps)
		{
			Printf("fua_snap_selftest [ghost input]: %s %s the stamp\n", pszWriter,
				bBumps ? "left" : "bumped");
			++failures;
		}
	};

	// [Kaori-Chani] A snapshot refused at its size of 0, then a cosmetic stream of no events.
	BYTE zeros[32];
	memset(zeros, 0, sizeof(zeros));
	BYTESTREAM_s stream;
	stream.pbStream = zeros;
	stream.pbStreamEnd = zeros + sizeof(zeros);
	OnSnapshot(&stream);
	expect("OnSnapshot", true);
	stream.pbStream = zeros;
	stream.pbStreamEnd = zeros + sizeof(zeros);
	CosmeticEvents(&stream);
	expect("CosmeticEvents", true);

	// [Kaori-Chani] A command naming no actor, then the sound commands' test, as resolving one
	// would count a lost sound.
	AActor *pNone = NULL;
	ResolveThroughMirror(0, RUNTIME_CLASS(AActor), pNone, "SetThingState");
	expect("ResolveThroughMirror", true);
	static const char * const s_sounds[] = { "SoundActor", "SoundActorIfNotPlaying", "StopSound",
		"FuaSoundVolume", "FuaSoundPitch", "FuaSoundActorAt" };
	for (unsigned int i = 0; i < sizeof(s_sounds) / sizeof(s_sounds[0]); ++i)
	{
		if (ghost_SoundCommand(s_sounds[i]) == false)
		{
			Printf("fua_snap_selftest [ghost input]: ResolveThroughMirror bumps for %s\n",
				s_sounds[i]);
			++failures;
		}
	}

	// [Kaori-Chani] The local resets, the last putting back the unjoined narrow map.
	LevelUnloaded();
	expect("LevelUnloaded", true);
	GhostClearAll();
	expect("GhostClearAll", true);
	SetMapFrame(0, 0, 0, SNAP_FRAME_NARROW, SNAP_FRAME_NARROW, SNAP_FRAME_NARROW,
		SNAPMV_INDEX_NARROW);
	expect("SetMapFrame", true);
	AnchorMapStamp(0);
	expect("AnchorMapStamp", true);
	ResetMapStamp();
	expect("ResetMapStamp", true);
	return failures;
}

// [Kaori-Chani] The id a sound command's Execute missed, and whether a mirror may still take it:
// not one just gone, nor one a client script removed.
static unsigned int ghost_TakeKeptMiss( bool &bKeeps )
{
	const unsigned int netID = g_keptMissID;
	g_keptMissID = 0;
	bKeeps = ( netID != 0 ) && ( GhostHiddenByScript( netID ) == false )
		&& ( LeftWithin( netID, CLIENT_DEPARTED_SOUND_MS ) == false );
	return netID;
}

// [Kaori-Chani] Stock's warning for a miss, which one kept for a mirror yet to enter doesn't give.
static void ghost_WarnUnkept( const char *commandName, unsigned int netID, bool bKept )
{
	if ( bKept == false )
		CLIENT_PrintWarning( "%s: couldn't find actor: %u\n", commandName, netID );
}

void zx::netsnapshot::KeepSoundStart( const char *commandName, int channel, const char *sound,
	float volume, float attenuation, int pitch )
{
	bool bKeeps = false;
	const unsigned int netID = ghost_TakeKeptMiss( bKeeps );
	const int soundId = bKeeps ? S_FindSound( sound ) : 0;
	const bool bLoop = ( channel & CHAN_LOOP ) != 0;
	const bool bCut = ( soundId != 0 ) && ComputeLoopingSoundStarted( g_keptLoops,
		ghost_KeptKey( netID ), channel, soundId, volume, attenuation, bLoop, pitch );
	// [Kaori-Chani] Only a loop is kept, so a one-shot warns as stock's did, unless it cut one.
	ghost_WarnUnkept( commandName, netID, ComputeKeptMissQuiet( soundId != 0, bLoop, bCut ));
}

void zx::netsnapshot::KeepSoundStop( const char *commandName, int channel )
{
	bool bKeeps = false;
	const unsigned int netID = ghost_TakeKeptMiss( bKeeps );
	ghost_WarnUnkept( commandName, netID, bKeeps );
	if ( bKeeps )
		ComputeLoopingSoundStopped( g_keptLoops, ghost_KeptKey( netID ),
			ComputeStopSlot( channel ));
}

void zx::netsnapshot::KeepSoundVolume( const char *commandName, int channel, float volume )
{
	bool bKeeps = false;
	const unsigned int netID = ghost_TakeKeptMiss( bKeeps );
	ghost_WarnUnkept( commandName, netID, bKeeps );
	if ( bKeeps )
		ComputeLoopingSoundVolume( g_keptLoops, ghost_KeptKey( netID ), ComputeStopSlot( channel ),
			volume );
}

AActor *zx::netsnapshot::KeepModelText( const char *text )
{
	const unsigned int netID = g_modelTextID;
	g_modelTextID = 0;
	if ( ComputeKeepModelText( g_keptModels, netID, text ) == false )
		return NULL;
	return MirrorForNetID( netID, false );
}

void zx::netsnapshot::KeepSoundPitch( const char *commandName, int channel, int pitch )
{
	bool bKeeps = false;
	const unsigned int netID = ghost_TakeKeptMiss( bKeeps );
	ghost_WarnUnkept( commandName, netID, bKeeps );
	if ( bKeeps )
		ComputeLoopingSoundPitch( g_keptLoops, ghost_KeptKey( netID ), channel, pitch );
}

bool zx::netsnapshot::DeferUntilMirrorFor( unsigned int netID, const AActor *pFound,
	const std::function<void(AActor*)> &run, unsigned int key )
{
	const bool bJoining = NETWORK_InClientMode( ) && ( g_ghostsOn == false );
	g_earlyPendingID = ( pFound != NULL ) ? 0
		: ( bJoining ? netID : ghost_EarlyPendingFor( netID ));
	return DeferUntilMirror( run, key );
}

void zx::netsnapshot::StopMirrorSounds( unsigned int netID )
{
	if ( AActor *pMirror = MirrorForNetID( netID, false ))
		S_StopAllSoundsFromActor( pMirror );
}

bool zx::netsnapshot::DeferUntilReady( const AActor *pActivator, const std::function<bool()> &ready,
	const std::function<void(AActor*)> &run )
{
	const unsigned int pendingID = g_earlyPendingID;
	g_earlyPendingID = 0;
	if ( g_earlyReplaying )
		return false;
	// [Doruk-Aksoy] The activator found is waited on by its id too, so the replay finds it again rather than keep a pointer.
	const unsigned int netID = ( pActivator != NULL ) ? NetIDOf( pActivator ) : pendingID;
	const bool bUnresolved = (( pActivator == NULL ) && ( pendingID != 0 )) || ( ready( ) == false );
	switch ( ComputeEarlyCallQueue( bUnresolved, (unsigned int)g_earlyCalls.size( )))
	{
	case kSnapEarlyWait:
		g_earlyCalls.push_back( GhostEarlyCall{ netID, gametic, g_payloadsApplied, run, 0, ready,
			false } );
		++g_earlyQueued;
		return true;
	case kSnapEarlyRefused:
		++g_earlyRefused;
		return false;
	default:
		return false;
	}
}

bool zx::netsnapshot::DeferUntilMirror( const std::function<void(AActor*)> &run, unsigned int key )
{
	// [Kaori-Chani] A keyed call drops any of its key still waiting, whether it waits or runs now.
	const size_t waiting = g_earlyCalls.size( );
	g_earlyCalls.erase( std::remove_if( g_earlyCalls.begin( ), g_earlyCalls.end( ),
		[key]( const GhostEarlyCall &call )
		{ return ComputeEarlyCallSuperseded( call.key, key ); } ), g_earlyCalls.end( ));
	g_earlySuperseded += (unsigned int)( waiting - g_earlyCalls.size( ));
	const unsigned int netID = g_earlyReplaying ? 0 : g_earlyPendingID;
	g_earlyPendingID = 0;
	switch ( ComputeEarlyCallQueue( netID != 0, (unsigned int)g_earlyCalls.size( )))
	{
	case kSnapEarlyWait:
		g_earlyCalls.push_back( GhostEarlyCall{ netID, gametic, g_payloadsApplied, run, key,
			nullptr, g_ghostsOn == false } );
		++g_earlyQueued;
		return true;
	case kSnapEarlyRefused:
		++g_earlyRefused;
		return false;
	default:
		return false;
	}
}

void zx::netsnapshot::RunEarlyCalls( )
{
	if (( NETWORK_InClientMode( ) == false ) || g_earlyCalls.empty( ))
		return;

	// Taken out first, so the walk holds its own list whatever a running call does.
	std::vector<GhostEarlyCall> calls;
	calls.swap( g_earlyCalls );
	for ( size_t k = 0; k < calls.size( ); ++k )
	{
		GhostEarlyCall &call = calls[k];
		AActor *pActor = g_ActorNetIDList.findPointerByID( (unsigned short)call.netID );
		if ( pActor == NULL )
		{
			AActor *pMirror = MirrorForNetID( call.netID, false );
			pActor = MirrorStandsIn( pMirror ) ? pMirror : NULL;
		}
		const unsigned int tics = (unsigned int)( gametic - call.tic );
		const unsigned int frames = g_payloadsApplied - call.frame;
		// [Doruk-Aksoy] features/actor-refs: a call with no activator waits on its refs alone, and on them as well as its activator.
		const bool bLeft = ( call.netID != 0 ) && LeftWithin( call.netID, CLIENT_DEPARTED_SOUND_MS );
		const bool bFound = (( call.netID == 0 ) || ( pActor != NULL )) && (( call.ready == nullptr ) || call.ready( ));
		const SnapEarlyCallFate fate = ComputeEarlyCallFate( bFound, bLeft, g_ghostsOn,
			call.joining, tics, frames );
		if ( fate == kSnapEarlyKeep )
		{
			g_earlyCalls.push_back( std::move( call ));
			continue;
		}
		if ( fate == kSnapEarlyFound )
		{
			++g_earlyFound;
			g_earlyWaitTics = ( tics > g_earlyWaitTics ) ? tics : g_earlyWaitTics;
			g_earlyWaitFrames = ( frames > g_earlyWaitFrames ) ? frames : g_earlyWaitFrames;
		}
		else if ( fate == kSnapEarlyLeft )
			++g_earlyLeft;
		else
			++g_earlyExpired;
		g_earlyReplaying = true;
		call.run( pActor );
		g_earlyReplaying = false;
	}
}

#ifdef FUA_DIAGNOSTICS
// [Kaori-Chani] A frame phase's nanoseconds in telemetry's total, every frame's whole time in it.
static int64_t ghost_PhaseNs(int phase)
{
	const std::string name = std::string("phase/") + zx::framephase::ComputePhaseName(phase);
	return zx::telemetry::TimedNs(zx::telemetry::Find(name.c_str()));
}
#endif

// [Kaori-Chani] The loop's sim and display since the last call, in ms a second, a fill's work in a
// tic counted once in the sim; untimed in a public build, which keeps no totals, and at first.
static void ghost_PhaseRates(char * pszSim, char * pszDisplay, size_t size)
{
	mysnprintf(pszSim, size, "untimed");
	mysnprintf(pszDisplay, size, "untimed");
#ifdef FUA_DIAGNOSTICS
	static int64_t s_atNs = 0, s_simNs = 0, s_displayNs = 0;
	const int64_t now = zx::telemetry::NowNs();
	const int64_t sim = ghost_PhaseNs(zx::framephase::kPhaseSim);
	const int64_t display = ghost_PhaseNs(zx::framephase::kPhaseDisplay);
	if ((s_atNs != 0) && (now > s_atNs))
	{
		const double msPerSecond = 1e3 / (double)(now - s_atNs);
		mysnprintf(pszSim, size, "%.0f ms/s", (double)(sim - s_simNs) * msPerSecond);
		mysnprintf(pszDisplay, size, "%.0f ms/s", (double)(display - s_displayNs) * msPerSecond);
	}
	s_atNs = now;
	s_simNs = sim;
	s_displayNs = display;
#endif
}

// [Kaori-Chani] A window's events and missiles, whether or not any animation was told in it, as a
// client that works out each state for itself is told of none.
static void ghost_ReportEvents()
{
	// Set here too, so an unwritten out-param reads 0.
	unsigned int evA = 0, evO = 0, evU = 0, evS = 0, evN = 0;
	unsigned int evSP = 0, evD = 0;
	ClientEventStats(evA, evO, evU, evS, evN, evSP, evD);
	if ((evA > 0) || (evO > 0) || (evU > 0) || (evS > 0) || (evN > 0) || (evD > 0))
		ghost_Print("[snap] events: %u applied | %u not animating (mirror"
			" cannot"
			" animate out) | %u STALE | %u stale POSITION only"
			" | %u ORPHAN | %u payloads ABANDONED on an unknown"
			" event type | %u duplicate copies\n",
			evA, evN, evS, evSP, evO, evU, evD);

	unsigned int evC = 0, evCP = 0, evCS = 0;
	EventCarryStats(evC, evCP, evCS);
	if ((evA > 0) || (evC > 0))
	{
		ghost_Print("[snap] event carry: %u pushes kept an event's"
			" values the model lacks (pos %u, state %u)\n",
			evC, evCP, evCS);
	}

	unsigned int remakes = 0, evBefore = 0;
	OccupantStats(remakes, evBefore);
	if ((remakes > 0) || (evBefore > 0))
	{
		ghost_Print("[snap] new occupants: %u ghosts remade | %u events"
			" refused as an earlier occupant's\n", remakes, evBefore);
	}

	unsigned int evAge[5], evDur[4], evExp = 0;
	EventAgeStats(evAge, evDur, evExp);
	if (evA > 0)
		ghost_Print("[snap] event age (tics): <2 %u | <4 %u | <7 %u | <12 %u"
			" | 12+ %u || state left: <3 %u <7 %u <15 %u 15+ %u"
			" || EXPIRED on arrival %u (%.0f%%)\n",
			evAge[0], evAge[1], evAge[2], evAge[3], evAge[4],
			evDur[0], evDur[1], evDur[2], evDur[3],
			evExp, 100.0 * (double)evExp / (double)evA);

	unsigned int mNo, mEx, mCap, mAge, mMinB, mMinN, mSB;
	MissileStats(mNo, mEx, mCap, mAge, mMinB, mMinN, mSB);
	char szMinB[16], szMinN[16];
	if (mMinB == 0xFFFFFFFF)	strcpy(szMinB, "none");
	else	mysnprintf(szMinB, 16, "%u", mMinB);
	if (mMinN == 0xFFFFFFFF)	strcpy(szMinN, "none");
	else	mysnprintf(szMinN, 16, "%u", mMinN);
	if ((mNo > 0) || (mEx > 0) || (mCap > 0))
		ghost_Print("[snap] missiles: %u stepped (no bit), %u extrap, "
			"%u FROZEN at cap %dms | age worst %u, min-bit %s, min-nobit %s"
			" | sampler: %u ballistic\n",
			mNo, mEx, mCap, (int)MissileCapMS(), mAge, szMinB, szMinN,
			mSB);

	// Fetched always, so no window carries into the next.
	SnapMissileCensus mc;
	MissileCensus(mc, true);
	if ((mc.ageBucket[0] | mc.ageBucket[1] | mc.ageBucket[2]
		| mc.ageBucket[3] | mc.ageBucket[4]) != 0)
	{
		// cappedFar is a scheduling result - outside the server's
		// missile band.
		char szAhead[128];
		szAhead[0] = '\0';
		if ((mc.aheadInterp | mc.aheadFirst | mc.aheadJump) != 0)
			mysnprintf(szAhead, sizeof(szAhead), " || dated ahead: %u between"
				" records, held %u with none earlier, %u at a jump",
				mc.aheadInterp, mc.aheadFirst, mc.aheadJump);
		ghost_Print("[snap] missile age (ballistic): <100 %u | <250 %u | "
			"<500 %u | <1000 %u | 1000+ %u || capped near %u far %u%s\n",
			mc.ageBucket[0], mc.ageBucket[1], mc.ageBucket[2],
			mc.ageBucket[3], mc.ageBucket[4],
			mc.cappedNear, mc.cappedFar, szAhead);
	}

	// Sized off the previous record, so it does not move
	// with the cap.
	{
		SnapBlindPredict bp;
		BlindPredict(bp, true);
		unsigned int bpTot = 0;
		for (int q = 0; q < CLENT_BLIND_BUCKETS; ++q)
			bpTot += bp.samples[q] + bp.turned[q];
		if (bpTot > 0)
		{
			double bpAvg[CLENT_BLIND_BUCKETS];
			double bpBad[CLENT_BLIND_BUCKETS];
			for (int q = 0; q < CLENT_BLIND_BUCKETS; ++q)
			{
				bpAvg[q] = (bp.samples[q] > 0)
					? (bp.errSum[q] / (double)bp.samples[q]) : 0.0;
				bpBad[q] = (bp.samples[q] > 0)
					? (100.0 * (double)bp.over64[q] / (double)bp.samples[q]) : 0.0;
			}
			ghost_Print("[snap] blind predict: <4t %u@%.0fu | 4-8t %u@%.0fu"
				" | 9-17t %u@%.0fu | 18-35t %u@%.0fu | 36t+ %u@%.0fu"
				"  (samples @ mean error, flying unaided from the"
				" previous record)\n",
				bp.samples[0], bpAvg[0], bp.samples[1], bpAvg[1],
				bp.samples[2], bpAvg[2], bp.samples[3], bpAvg[3],
				bp.samples[4], bpAvg[4]);
			ghost_Print("[snap] blind predict past 64u: <4t %.0f%% | 4-8t"
				" %.0f%%"
				" | 9-17t %.0f%% | 18-35t %.0f%% | 36t+ %.0f%%"
				" || bit cleared mid-gap: %u %u %u %u %u\n",
				bpBad[0], bpBad[1], bpBad[2], bpBad[3], bpBad[4],
				bp.turned[0], bp.turned[1], bp.turned[2],
				bp.turned[3], bp.turned[4]);
		}
	}

	MissileStatsReset();
	ClientEventStatsReset();
}

// The [snap] report, which clears the counts behind each line it prints.
static void ghost_Report()
{
	// [Kaori-Chani] The missile probe's lines, which print whatever fua_snap_stats says.
	probe_Report();
	// Read and reset once: the frame-order and movers lines both print it,
	// so neither may depend on which prints first.
	const unsigned int mvStale = MoverStaleRecords(true);
	const unsigned int mvBeforeReset = MoverBeforeResetRecords(true);
	const unsigned int tailRequested = CLIENT_TailPacketsRequested(true);

	if (g_ghostCensusFills > 0)
	{
		const double inv = 1.0 / (double)g_ghostCensusFills;
		// [Kaori-Chani] A public build takes no relink time, so the line says so instead.
		char szRelinkMS[32];
#ifdef FUA_DIAGNOSTICS
		mysnprintf(szRelinkMS, sizeof(szRelinkMS), "%.3f ms/f",
			ghost_RawToMS(g_ghostRelinkRaw) * inv);
#else
		mysnprintf(szRelinkMS, sizeof(szRelinkMS), "untimed");
#endif
		char szSim[32], szDisplay[32];
		ghost_PhaseRates(szSim, szDisplay, sizeof(szSim));
		ghost_Print("[snap] ghostframe: %u mirrors | near %.0f (max %u) mid %.0f far %.0f | "
			"relink %.0f (max %u, %s) linked %.0f box floors %.2f create %.1f (recreate %.1f) | "
			"gc %.0f-%.0fMB | "
			"ghostMS %.1f (%.2f/f) | sim %s display %s | "
			"tics %.2f/f runs %.2f/tic (%u nothing new, %u skipped) | "
			"think %.2f/f fx %.2f/f parse %.2f/f gtick %.2f/f netupd %.2f/f | %u fills/5s\n",
			g_mirrorCount,
			(double)g_ghostNearAccum * inv, g_ghostNearMax,
			(double)g_ghostMidAccum * inv, (double)g_ghostFarAccum * inv,
			(double)g_ghostRelinkAccum * inv, g_ghostRelinkMax, szRelinkMS,
			(double)g_ghostLinkedAccum * inv, (double)g_ghostFloorScans * inv,
			(double)g_ghostCreateAccum * inv,
			(double)g_ghostRecreateAccum * inv,
			(double)g_gcAllocMin / (1024.0 * 1024.0),
			(double)g_gcAllocMax / (1024.0 * 1024.0),
			ghost_RawToMS(g_ghostSelfRaw), ghost_RawToMS(g_ghostSelfRaw) * inv,
			szSim, szDisplay,
			(double)g_frameTicsRun * inv,
			(g_frameTicsRun > 0) ? (double)g_ghostCensusFills / (double)g_frameTicsRun : 0.0,
			g_ghostNothingNew, g_ghostSkips,
			ghost_RawToMS(g_ticThinkersRaw) * inv,
			ghost_RawToMS(g_ticEffectsRaw) * inv,
			ghost_RawToMS(g_applyDeltaRaw) * inv,
			ghost_RawToMS(g_gtickerRaw) * inv,
			ghost_RawToMS(g_netupdateRaw) * inv,
			g_ghostCensusFills);
		ghost_Print("[snap] player mirrors: %u player ghosts, %u excluded | %u legacy copies followed their mirror\n",
			g_playerGhostSeen, g_playerGhostExcluded, g_legacyFollowed);
		g_legacyFollowed = 0;
		{
			unsigned int gU = 0, gE = 0, gZ = 0, gR = 0, gN = 0;
			double gMean = 0.0, gWorst = 0.0;
			GravStats(gU, gE, gZ, gMean, gWorst, gR, gN, true);
			unsigned int lE = 0, lN = 0, lD = 0;
			ClientLawStats(lE, lN, lD, true);
			if ((gU | gE) != 0)
				ghost_Print("[snap] gravity ballistic: %u records, %u extrapolated"
					" (%u with no accel) | accel mean %.2f worst %.2f u/t/t"
					" | %u refused, %u unconfirmed | by the law %u, no law %u,"
					" measured disagreeing %u\n",
					gU, gE, gZ, gMean, gWorst, gR, gN, lE, lN, lD);
		}
		if ((g_sm.folds[0] | g_sm.folds[1] | g_sm.snaps[0] | g_sm.snaps[1]
			| g_sm.zero | g_sm.movingFrames) != 0)
		{
			ghost_Print("[snap] smoothing: stepped %u folds (mean %.1f u), %u snaps,"
				" residual <0.5 %u <2 %u <8 %u 8+ %u | extrapolated %u folds"
				" (mean %.2f u), %u snaps, residual <0.5 %u <2 %u <8 %u 8+ %u"
				" | %u tics off target, %u stepped drawn OUTSIDE its records | %u records"
				" moved nothing | extrapolated drawn REVERSED %u of %u moving tics\n",
				g_sm.folds[0], (g_sm.folds[0] > 0) ? g_sm.foldSum[0] / g_sm.folds[0] : 0.0,
				g_sm.snaps[0], g_sm.resid[0][0], g_sm.resid[0][1], g_sm.resid[0][2],
				g_sm.resid[0][3], g_sm.folds[1],
				(g_sm.folds[1] > 0) ? g_sm.foldSum[1] / g_sm.folds[1] : 0.0,
				g_sm.snaps[1], g_sm.resid[1][0], g_sm.resid[1][1], g_sm.resid[1][2],
				g_sm.resid[1][3], g_sm.offFrames, g_sm.past, g_sm.zero, g_sm.reversed,
				g_sm.movingFrames);
			// Ballistic, turning, then bodies, each dated by the model then by
			// arrival, an empty cell left out.
			static const unsigned int order[SNAP_SMOOTH_KINDS] =
				{ SNAP_SMOOTH_BALLISTIC, SNAP_SMOOTH_TURNING, SNAP_SMOOTH_BODY };
			char szCell[320];
			for (unsigned int i = 0; i < SNAP_SMOOTH_KINDS * 2; ++i)
			{
				if (ComputeSmoothCellText(g_sm, order[i / 2], 1 - (i & 1), "frames", szCell,
					sizeof(szCell)))
					ghost_Print("[snap] smoothing by kind: %s\n", szCell);
			}
		}
		memset(&g_sm, 0, sizeof(g_sm));
		if ((g_wallClamped | g_wallTraces | g_ceilClamped | g_planeReads.reads | g_planeRewalks
			| g_planeSpared | g_wallTraced | g_wallSweeps | g_wallReuses) != 0)
		{
			// [Kaori-Chani] With the box plane reads, their mean a frame and the most in a frame,
			// the walks a moved plane forced, with their mean a tic, and those its boxes spared,
			// the traced mirrors (frames), their sweeps, the records that reused stops, and the
			// sweeps that went on for a late record.
			ghost_Print("[snap] extrap clamps: %u wall, %u ceiling (frames) | %u wall traces"
				" | %u box plane reads, %.1f a frame, %u the worst | %u walks for a moved plane,"
				" %.2f a tic, %u spared by their boxes | %u traced: %u sweeps, %u reused"
				" (%.0f%%, %d units), %u swept on\n",
				g_wallClamped, g_ceilClamped, g_wallTraces, g_planeReads.reads,
				(g_planeReads.frames > 0)
				? (double)g_planeReads.reads / (double)g_planeReads.frames : 0.0,
				g_planeReads.worst, g_planeRewalks, (g_planeScanTics > 0)
				? (double)g_planeRewalks / (double)g_planeScanTics : 0.0, g_planeSpared,
				g_wallTraced, g_wallSweeps, g_wallReuses, ((g_wallSweeps + g_wallReuses) > 0)
				? 100.0 * (double)g_wallReuses / (double)(g_wallSweeps + g_wallReuses) : 0.0,
				(int)fua_csnap_wallreuse, g_wallRests);
			g_wallClamped = g_wallTraces = g_ceilClamped = 0;
		}
		g_wallTraced = g_wallSweeps = g_wallReuses = g_wallRests = 0;
		if ((g_heldKept | g_heldChecks) != 0)
		{
			ghost_Print("[snap] held frames: %u folded from the tic's end sample | heldcheck %u"
				" checked, %u drawn elsewhere\n", g_heldKept, g_heldChecks, g_heldDiffs);
		}
		g_heldKept = g_heldChecks = g_heldDiffs = 0;
		// [Kaori-Chani] The frame pose's measure: frames, mirrors and time, then each kind's cell.
		if (g_poseFramesWin > 0)
			ghost_Print("[snap] frame pose: %u frames, %.1f mirrors a frame, %.3f ms a frame\n",
				g_poseFramesWin, (double)g_poseMeasuredWin / (double)g_poseFramesWin,
				ghost_RawToMS(g_poseRawWin) / (double)g_poseFramesWin);
		if (g_poseFillsWin > 0)
			ghost_Print("[snap] late snapshots: %u of %u fills had a newer one before the next\n",
				g_poseLateWin, g_poseFillsWin);
		g_poseFillsWin = g_poseLateWin = 0;
		for (unsigned int k = 0; k < SNAP_POSE_KINDS; ++k)
		{
			char szPose[400];
			if (ComputePoseCellText(g_poseCounts[k], k, szPose, sizeof(szPose)))
				ghost_Print("[snap] frame pose %s\n", szPose);
		}
		memset(g_poseCounts, 0, sizeof(g_poseCounts));
		g_poseFramesWin = g_poseMeasuredWin = 0;
		g_poseRawWin = 0;
		if (g_passRuns != 0)
		{
			// [Kaori-Chani] The first mirror drawn otherwise, told after its id.
			FString first;
			if (g_checkFirstId != 0)
			{
				char text[192];
				ComputePassCheckText(g_checkFirst.parts, g_checkFirst.why, g_checkFirst.tier,
					g_checkFirst.bRecord, text, sizeof(text));
				FString walk = ", no ring";
				if (g_checkFirst.bWalk)
					walk.Format(", the walk's clock %+d past it and %+d past the mirror's tic",
						g_checkFirst.walkPast, g_checkFirst.walkAhead);
				first.Format(" (%s: %s; %u held, %u paid by the full round, %u held after it, the"
					" clock %+d past the confirmed tic%s)", (g_checkFirst.type != NULL)
					? g_checkFirst.type->TypeName.GetChars() : "no class", text,
					g_checkFirst.heldTics, g_checkFirst.paidTics, g_checkFirst.heldAfter,
					g_checkFirst.clockPast, walk.GetChars());
			}
			// [Kaori-Chani] And the first mirror whose held tics went unpaid, told after the count.
			FString unpaid;
			if (g_unpaidFirstId != 0)
				unpaid.Format(" (the first id %u, %s: %u tics, %s)", g_unpaidFirstId,
					(g_unpaidFirstType != NULL) ? g_unpaidFirstType->TypeName.GetChars()
					: "no class", g_unpaidFirstTics,
					g_bUnpaidFirstVisited ? "visited" : "not visited");
			ghost_Print("[snap] packet passes: %u of %u runs, %.1f visited of %.1f mirrors a pass,"
				" %u animations waiting for the tic, %u of %u tic fill visits resting,"
				" %u touched ids far-skipped, %u held tics unpaid at a later pass%s"
				" | passcheck %u passes: %u mirrors drawn otherwise (%u pose, %u anchor, %u looks),"
				" %u looks waiting for their next visit, %u holds paid a frame early,"
				" the first id %u%s\n", g_passPartial,
				g_passRuns, (g_passPartial > 0) ? (double)g_passVisited / (double)g_passPartial
				: 0.0, (g_passPartial > 0) ? (double)g_passMirrors / (double)g_passPartial : 0.0,
				g_animHeldWin, g_ticIdleWin, g_ticVisitsWin, g_touchedFarWin, g_heldUnpaidWin,
				unpaid.GetChars(), g_checkRuns, g_checkDiffs, g_checkPose, g_checkAnchor,
				g_checkLooks, g_checkWaits,
				g_checkHeldPaid, g_checkFirstId, first.GetChars());
		}
		if ((g_restSkipsWin | g_restWakesWin | g_restModelsWin | g_restChecks) != 0)
		{
			char parts[96];
			ComputeRestPartsText(g_restFirst, parts, sizeof(parts));
			ghost_Print("[snap] rests: %u visits passed over, %u resting now, %u woken early,"
				" %u kept up by a model's blend | restcheck %u checked, %u differed%s%s%s%s\n",
				g_restSkipsWin, g_restCount, g_restWakesWin, g_restModelsWin, g_restChecks,
				g_restDiffs, (g_restDiffs > 0) ? " (" : "", (g_restDiffs > 0)
				? g_restFirstType->TypeName.GetChars() : "", (g_restDiffs > 0) ? ": " : "",
				(g_restDiffs > 0) ? (FString(parts) + ")").GetChars() : "");
		}
		g_restSkipsWin = g_restWakesWin = g_restModelsWin = g_restChecks = g_restDiffs = 0;
		g_passRuns = g_passPartial = g_animHeldWin = 0;
		g_ticVisitsWin = g_ticIdleWin = g_touchedFarWin = g_heldUnpaidWin = g_checkHeldPaid = 0;
		g_passVisited = g_passMirrors = 0;
		g_checkRuns = g_checkDiffs = g_checkPose = g_checkAnchor = g_checkLooks = 0;
		g_checkWaits = g_checkFirstId = g_unpaidFirstId = 0;
		// [Kaori-Chani] A window's reads and walks start from none whether it printed or not.
		g_planeReads.reads = g_planeReads.frames = g_planeReads.worst = 0;
		g_planeRewalks = g_planeScanTics = g_planeSpared = 0;
		if (g_evPhaseForced != 0)
		{
			ghost_Print("[snap] event phase: %u refreshes the frame test would"
				" have skipped\n", g_evPhaseForced);
			g_evPhaseForced = 0;
		}
		{
			// What the decode routed against what the sink applied.
			unsigned int psApplied = 0, psNoSink = 0;
			ClientPSpriteStats(psApplied, psNoSink, true);
			if ((psApplied | psNoSink | g_psprApply | g_psprBadClass
				| g_psprBadState) != 0)
				ghost_Print("[snap] psprite apply: %u routed, %u applied"
					" | %u no sink, %u bad class, %u bad state\n",
					psApplied, g_psprApply,
					psNoSink, g_psprBadClass, g_psprBadState);
			g_psprApply = g_psprBadClass = g_psprBadState = 0;
		}
		ghost_ReportEvents();
		{
			const unsigned int tot = g_animPredictOk + g_animPredictMiss;
			if (tot > 0)
			{
				if (fua_csnap_loopcensus)
				{
					// One line per gap bucket, then the aggregate.
					unsigned int tot[GHOST_LC_OUTCOMES] = { 0, 0, 0, 0 };
					for (unsigned int b = 0; b < GHOST_LC_BUCKETS; ++b)
					{
						unsigned int n = 0;
						for (unsigned int o = 0; o < GHOST_LC_OUTCOMES; ++o)
						{
							n += g_lcBucket[b][o];
							tot[o] += g_lcBucket[b][o];
						}
						if (n == 0)
							continue;
						ghost_Print("[snap] loop census gap %-6s: %6u samples, %3.0f%% derivable"
							" | behind %u ahead %u OFF-CHAIN %u (%.0f%%)\n",
							g_szLcBucket[b], n,
							100.0 * (double)g_lcBucket[b][0] / (double)n,
							g_lcBucket[b][1], g_lcBucket[b][2], g_lcBucket[b][3],
							100.0 * (double)g_lcBucket[b][3] / (double)n);
					}
					const unsigned int lcTot = tot[0] + tot[1] + tot[2] + tot[3];
					if ((lcTot + g_lcNoIndex) > 0)
						ghost_Print("[snap] loop census ALL: %u samples, %.0f%% derivable,"
							" %u OFF-CHAIN, %u no index\n", lcTot,
							(lcTot > 0) ? (100.0 * (double)tot[0] / (double)lcTot) : 0.0,
							tot[3], g_lcNoIndex);
					memset(g_lcBucket, 0, sizeof(g_lcBucket));
					g_lcNoIndex = 0;
				}

				ghost_Print("[snap] localanim: %u predicted, %u missed (%.0f%% correct, level %d)"
					" | behind 1:%u 2:%u 3:%u 4+:%u ahead:%u offchain:%u"
					" | final state held %u, %u stale\n",
					g_animPredictOk, g_animPredictMiss, 100.0 * g_animPredictOk / (double)tot,
					(int)fua_csnap_localanim,
					g_animBehind[1], g_animBehind[2], g_animBehind[3], g_animBehind[4],
					g_animAhead, g_animOffChain, g_animTerminalHeld, g_animTerminalHeldHard);

				ghost_PrintTierSplit("localanim", g_animTierOk, g_animTierMiss);
				if (g_stateRecs > 0)
				{
					const unsigned int stTot = g_stAgree + g_stBehind[0] + g_stBehind[1]
						+ g_stBehind[2] + g_stBehind[3] + g_stAhead + g_stOffChain;
					if (stTot > 0)
						ghost_Print("[snap] bystate: %u samples, %.0f%% correct | behind 1:%u 2:%u"
							" 3:%u"
							" 4:%u | ahead<=4:%u DIVERGED:%u | %u no index\n",
							stTot, 100.0 * (double)g_stAgree / (double)stTot,
							g_stBehind[0], g_stBehind[1], g_stBehind[2], g_stBehind[3],
							g_stAhead, g_stOffChain, g_stNoIdx);
					if (stTot > 0)
						ghost_PrintTierAgree("bystate", g_stTierAgree, g_stTierSamp);

					// The control group against the selected population.
					{
						static const char * const szEx[2] = { "suppressible", "EXEMPT" };
						for (int ex = 0; ex < 2; ++ex)
						{
							const unsigned int tot = g_stSplitSamp[ex][0]
								+ g_stSplitSamp[ex][1] + g_stSplitSamp[ex][2];
							if (tot == 0)
								continue;
							ghost_Print("[snap] bystate %s: near %u%% (%u) | mid %u%% (%u)"
								" | far %u%% (%u)\n", szEx[ex],
								g_stSplitSamp[ex][0] ? g_stSplitAgree[ex][0] * 100
									/ g_stSplitSamp[ex][0] : 0, g_stSplitSamp[ex][0],
								g_stSplitSamp[ex][1] ? g_stSplitAgree[ex][1] * 100
									/ g_stSplitSamp[ex][1] : 0, g_stSplitSamp[ex][1],
								g_stSplitSamp[ex][2] ? g_stSplitAgree[ex][2] * 100
									/ g_stSplitSamp[ex][2] : 0, g_stSplitSamp[ex][2]);
						}
					}

					// Correctness against the wire by time run unaided.
					ghost_Print("[snap] bystate by gap:");
					for (int gb = 0; gb < GST_GAPS; ++gb)
					{
						if (g_stGapSamp[gb] == 0)
							continue;
						if (gb + 1 < GST_GAPS)
							ghost_Print(" <=%dt %u%% (%u)", g_stGapMax[gb],
								g_stGapAgree[gb] * 100 / g_stGapSamp[gb],
								g_stGapSamp[gb]);
						else
							ghost_Print(" >%dt %u%% (%u)", g_stGapMax[GST_GAPS - 2],
								g_stGapAgree[gb] * 100 / g_stGapSamp[gb],
								g_stGapSamp[gb]);
					}
					ghost_Print("\n");
				}
			}
			g_animPredictOk = g_animPredictMiss = 0;
			memset(g_animTierOk, 0, sizeof(g_animTierOk));
			memset(g_animTierMiss, 0, sizeof(g_animTierMiss));
			memset(g_animBehind, 0, sizeof(g_animBehind));
			g_animOffChain = g_animAhead = 0;
			g_animTerminalHeld = g_animTerminalHeldHard = 0;
			g_stateRecs = 0;
			g_stAgree = g_stAhead = g_stOffChain = g_stNoIdx = 0;
			memset(g_stTierAgree, 0, sizeof(g_stTierAgree));
			memset(g_stSplitAgree, 0, sizeof(g_stSplitAgree));
			memset(g_stSplitSamp, 0, sizeof(g_stSplitSamp));
			memset(g_stGapSamp, 0, sizeof(g_stGapSamp));
			memset(g_stGapAgree, 0, sizeof(g_stGapAgree));
			memset(g_stTierSamp, 0, sizeof(g_stTierSamp));
			memset(g_stBehind, 0, sizeof(g_stBehind));
		}

		// nb = how many of the hidden actors we actually unlinked from the
		// blockmap, so a dead gate is visible rather than inferred.
		ghost_Print("[snap] mirror lookup: %u ok, %u empty, %u badid, %u notable | mirrors %u\n",
			g_mirrorLookupOk, g_mirrorLookupEmpty, g_mirrorLookupBadId,
			g_mirrorLookupNoTable, g_mirrorCount);

		// Sound resolution and the double-play guard, as fua_csnap_soundinfo
		// (`suppressed`: local sounds dropped on a ghosted legacy actor).
		{
			extern unsigned int g_ghostSndLegacy, g_ghostSndMirror;
			extern unsigned int g_ghostSndWrongClass, g_ghostSndLost;
			extern unsigned int g_ghostSndLostLeft, g_ghostSndLostNoMirror;
			extern unsigned int g_ghostSndLostNoGhost, g_ghostSndPositional;
			extern char g_ghostSndLegacyClass[64];
			extern unsigned int g_sndLocalGhost, g_sndLocalOther, g_sndLocalUngated;
			extern unsigned int g_ghostBloodLegacy, g_ghostBloodMirror, g_ghostBloodLost;
			extern unsigned int g_ghostConvLegacy, g_ghostConvMirror, g_ghostConvLost;
			// The two unsuppressed counts among them, so the line prints where the guard looked
			// at sounds and suppressed none, which is what it reads below level 3.
			if ((g_ghostSndLegacy | g_ghostSndMirror | g_ghostSndWrongClass | g_ghostSndLost
				| g_sndLocalGhost | g_sndLocalOther | g_sndLocalUngated) != 0)
			{
				ghost_Print("[snap] sound: %u to mirror, %u legacy%s%s, %u wrong-class,"
					" %u LOST | local %u suppressed (%s), %u left to stock,"
					" %u other\n",
					g_ghostSndMirror, g_ghostSndLegacy,
					(g_ghostSndLegacyClass[0] != '\0') ? " first " : "",
					g_ghostSndLegacyClass,
					g_ghostSndWrongClass,
					g_ghostSndLost, g_sndLocalGhost,
					fua_csnap_nolocalsound ? "guard ON" : "GUARD OFF",
					g_sndLocalUngated, g_sndLocalOther);
				if (g_ghostSndLost != 0)
					ghost_Print("[snap] sound LOST detail: %u left recently "
						"(%u PLAYED positionally, %u still dropped), "
						"%u ghost but no mirror, %u never known\n",
						g_ghostSndLostLeft, g_ghostSndPositional,
						(g_ghostSndLostLeft >= g_ghostSndPositional)
							? (g_ghostSndLostLeft - g_ghostSndPositional) : 0,
						g_ghostSndLostNoMirror, g_ghostSndLostNoGhost);
			}
			g_ghostSndLegacy = g_ghostSndMirror = 0;
			g_ghostSndWrongClass = g_ghostSndLost = 0;
			g_ghostSndLostLeft = g_ghostSndLostNoMirror = g_ghostSndLostNoGhost = 0;
			g_ghostSndPositional = 0;
			g_ghostSndLegacyClass[0] = '\0';
			// Each family on its own line and reset with the sound's, so one window's figures
			// stay comparable across them.
			if (( g_ghostBloodLegacy | g_ghostBloodMirror | g_ghostBloodLost ) != 0 )
				ghost_Print("[snap] blood: %u to mirror, %u legacy, %u LOST\n",
					g_ghostBloodMirror, g_ghostBloodLegacy, g_ghostBloodLost);
			if (( g_ghostConvLegacy | g_ghostConvMirror | g_ghostConvLost ) != 0 )
				ghost_Print("[snap] conversation: %u to mirror, %u legacy, %u LOST\n",
					g_ghostConvMirror, g_ghostConvLegacy, g_ghostConvLost);
			if (( g_netidLegacy | g_netidMirror | g_netidLost ) != 0 )
				ghost_Print("[snap] netid: %u to mirror, %u legacy, %u LOST (%u left recently,"
					" %u ghost but no mirror, %u never known)\n", g_netidMirror, g_netidLegacy,
					g_netidLost, g_netidLostLeft, g_netidLostNoMirror, g_netidLostNoGhost);
			g_netidLegacy = g_netidMirror = g_netidLost = 0;
			g_netidLostLeft = g_netidLostNoMirror = g_netidLostNoGhost = 0;
			if (( g_earlyQueued | g_earlyFound | g_earlyLeft | g_earlyExpired | g_earlyRefused
				| g_earlyDropped | g_earlyHidden | g_earlySuperseded | g_recreateHandles ) != 0 )
				ghost_Print("[snap] early calls: %u queued, %u waiting, %u found (longest %u tics,"
					" %u frames), %u left, %u expired, %u refused, %u dropped, %u hidden by a"
					" script, %u superseded | %u recreates held a handle\n", g_earlyQueued,
					(unsigned int)g_earlyCalls.size(), g_earlyFound, g_earlyWaitTics,
					g_earlyWaitFrames, g_earlyLeft, g_earlyExpired, g_earlyRefused, g_earlyDropped,
					g_earlyHidden, g_earlySuperseded, g_recreateHandles);
			if (( g_shotTraces | g_shotPredicted[0] | g_shotPredicted[1] | g_shotDoubles[0]
				| g_shotDoubles[1] ) != 0 )
				ghost_Print("[snap] shots: %u traced, %u hit an actor (%u a mirror)"
					" | %u puffs predicted on actors (%u on mirrors) | %u server puffs"
					" | %u doubles (%u on mirrors)\n",
					g_shotTraces, g_shotHits[0] + g_shotHits[1], g_shotHits[1],
					g_shotPredicted[0] + g_shotPredicted[1], g_shotPredicted[1], g_shotServer,
					g_shotDoubles[0] + g_shotDoubles[1], g_shotDoubles[1]);
			g_shotTraces = g_shotServer = 0;
			g_shotHits[0] = g_shotHits[1] = g_shotPredicted[0] = g_shotPredicted[1] = 0;
			g_shotDoubles[0] = g_shotDoubles[1] = 0;
			g_earlyQueued = g_earlyFound = g_earlyLeft = g_earlyExpired = 0;
			g_earlyRefused = g_earlyDropped = g_earlyWaitTics = g_earlyWaitFrames = 0;
			g_earlyHidden = g_earlySuperseded = 0;
			g_recreateHandles = 0;
			g_ghostBloodLegacy = g_ghostBloodMirror = g_ghostBloodLost = 0;
			g_ghostConvLegacy = g_ghostConvMirror = g_ghostConvLost = 0;
			g_sndLocalGhost = g_sndLocalOther = g_sndLocalUngated = 0;
		}

		// Item respawns answered behind a mirror rather than on the hidden copy.
		if (g_respawnOnMirror != 0)
		{
			ghost_Print("[snap] item respawns: %u answered at the ghost, the hidden copy left"
				" as it was\n", g_respawnOnMirror);
			g_respawnOnMirror = 0;
		}

		// Properties off a class default: what arrived, and where it went.
		{
			unsigned int applied = 0, bad = 0, toMirror = 0, held = 0;
			PropsEventStats(applied, bad, true);
			PropsStats(toMirror, held, true);
			if ((applied | bad | toMirror | held) != 0)
				ghost_Print("[snap] properties: %u sets arrived (%u REFUSED) | %u onto a mirror,"
					" %u held for one not made yet | %u kept\n", applied, bad, toMirror, held,
					PropsKept());
		}

		// [Doruk-Aksoy] features/subtic: what the sub-tic fields took on the wire, printed at zero too so a reader can tell none from no report.
		{
			unsigned int records = 0, sets = 0, setBytes = 0;
			SubTicWireStats(records, sets, setBytes, true);
			ghost_Print("[snap] sub-tic wire: %u records told a phase and carry (%u B) | %u sets told timing values (%u B)\n",
				records, records * SNAP_RECORD_SUBTIC_BYTES, sets, setBytes);
		}

		// Point sounds: on the mirror, moved onto it, or left at the point.
		if ((g_ptSndOnMirror | g_ptSndAttached | g_ptSndAttachedLate | g_ptSndRefused
			| g_ptSndEnded | g_ptSndCap | g_ptSndBusy) != 0)
		{
			ghost_Print("[snap] point sounds: %u on the mirror at once, %u re-attached (+%u late),"
				" %u refused at the start, %u ended at the point, %u not tracked (list full),"
				" %u mirror channel busy | %u pending\n",
				g_ptSndOnMirror, g_ptSndAttached, g_ptSndAttachedLate, g_ptSndRefused,
				g_ptSndEnded, g_ptSndCap, g_ptSndBusy, g_pointSounds.Size());
			g_ptSndOnMirror = g_ptSndAttached = g_ptSndAttachedLate = g_ptSndRefused = 0;
			g_ptSndEnded = g_ptSndCap = g_ptSndBusy = 0;
		}

		// Whether this map's sounds come by index, and any index dropped
		// for arriving without a matched table (a protocol fault).
		{
			unsigned int idPlayed = 0, idDropped = 0, serverN = 0, localN = 0;
			bool bKnown = false, bMatch = false;
			SoundIdStats(idPlayed, idDropped, serverN, localN, bKnown, bMatch, true);
			const unsigned int idOtherMap = SoundOtherMap(true);
			if (bKnown || (idPlayed | idDropped | idOtherMap) != 0)
				ghost_Print("[snap] sound ids: table %s (server %u names, here %u)"
					" | %u played by id, %u DROPPED, %u for another map\n",
					bKnown ? (bMatch ? "matched" : "DIFFERS, names") : "not received",
					serverN, localN, idPlayed, idDropped, idOtherMap);
		}

		// [Kaori-Chani] Reliable packets that waited for an earlier one, and the sound commands
		// they held, printed at zero too, which is the finding on a clean link.
		{
			zx::netclient::ReliableHoldReport rh;
			CLIENT_ReliableHoldStats(rh, true);
			ghost_Print("[snap] reliable holds: %u of %u packets held, %u ms in all, longest %u ms"
				" | held %.1f%% of %u ms\n", rh.holds, rh.packets, rh.heldMS, rh.longestMS,
				rh.holdingShare, rh.windowMS);
			FString kinds;
			static const char *const names[zx::netclient::kHeldSoundKinds] = {
				"one-shots", "loop starts", "stops", "volume and pitch" };
			for (int k = 0; k < zx::netclient::kHeldSoundKinds; ++k)
			{
				const zx::netclient::HeldSoundFigures &f = rh.sounds[k];
				kinds.AppendFormat("%s%s %u of %u (p50 %u, p95 %u, max %u ms)",
					(k > 0) ? " | " : "", names[k], f.held, f.parsed, f.p50, f.p95, f.max);
			}
			ghost_Print("[snap] held sounds: %s\n", kinds.GetChars());
		}

		// Cosmetic events, and the catch-up, which also runs spawns' children.
		if ((g_cosEvents > 0) || (g_cosCatchUpTicks > 0))
		{
			ghost_Print("[snap] cosmetic events: %u received (%u blood), %u copies (%u plain) |"
				" dropped:"
				" %u unknown class, %u originator unknown, %u not this map | %u states not found | catch-up %u tics,"
				" %u sounds held back | copied most:%s\n", g_cosEvents, g_cosBloodEvents, g_cosCopies, g_cosPlain,
				g_cosNoClass, g_cosNoOriginator, g_cosOtherMap, g_cosBadState, g_cosCatchUpTicks, g_cosSoundsHeld,
				ghost_TopClasses(g_cosByClass).GetChars());
			g_cosEvents = g_cosBloodEvents = g_cosCopies = g_cosPlain = 0;
			g_cosNoClass = g_cosNoOriginator = g_cosOtherMap = g_cosBadState = g_cosCatchUpTicks = 0;
			g_cosSoundsHeld = 0;
		}

		// Mirror spawns: what ran, and how each record was judged.
		if ((g_msActions > 0) || (g_msJump + g_msResync + g_msSeed + g_msHard + g_msUnnamed
			+ g_msAfterJump + g_msOnce > 0))
		{
			const FString top = ghost_TopClasses(g_msByClass);
			ghost_Print("[snap] mirror spawns: %u actions, %u spawned, %u tics owed | records: %u"
				" jump, %u resync,"
				" %u held, %u seed, %u behind, %u undecided, %u hard, %u unnamed | %u rings"
				" | after a jump %u held back | %u runs made already | early test %u, %.3f ms"
				" | top:%s\n",
				g_msActions, g_msSpawned, g_msOwedTics, g_msJump, g_msResync, g_msHold, g_msSeed,
				g_msBehind, g_msUndecided, g_msHard, g_msUnnamed, g_msRingCount,
				g_msAfterJump, g_msOnce, g_msEarlyTests, ghost_RawToMS(g_msEarlyRaw),
				top.GetChars());
			g_msAfterJump = g_msEarlyTests = g_msOnce = 0;
			g_msEarlyRaw = 0;
			g_msActions = g_msSpawned = g_msOwedTics = 0;
			g_msJump = g_msResync = g_msHold = g_msSeed = g_msBehind = g_msUndecided = g_msHard = g_msUnnamed = 0;
		}
		// [Kaori-Chani] Mirrors' user-variable writes and the told sets that checked them over the
		// map, not cleared here, as the quiet 5 s report would leave a later line one window.
		if (g_uvLogged + g_uvSkipped + g_uvApplied + PropsLate() > 0)
		{
			ghost_Print("[snap] mirror user writes: %u run, %u left to the told words, %u kept by"
				" value (%u drew) | sets: %u applied, %u held for the clock, %u older passed over"
				" | replays: %u re-run, %u put back, %u short\n", g_uvLogged, g_uvSkipped,
				g_uvValueRuns, g_uvDrew, g_uvApplied, g_uvHeld, PropsLate(), g_uvRerun,
				g_uvByValue, g_uvShort);
		}
		if (g_tgtAtEnter + g_tgtLate + g_tgtNever + g_tgtNoneMissile + g_tgtNoneOther
			+ g_tgtNoneUnknown + g_tgtNeverHeld + g_tgtFellBack > 0)
		{
			const FString top = ghost_TopClasses(g_tgtNoneByClass);
			ghost_Print("[snap] missile target: resolved at enter %u, late %u, never %u"
				" | fell back %u | a missile action with nothing to aim at that would spawn:"
				" missile caster %u, other %u, never held %u, unknown %u | top:%s\n", g_tgtAtEnter,
				g_tgtLate, g_tgtNever, g_tgtFellBack, g_tgtNoneMissile, g_tgtNoneOther,
				g_tgtNeverHeld, g_tgtNoneUnknown, top.GetChars());
			g_tgtAtEnter = g_tgtLate = g_tgtNever = g_tgtNoneMissile = g_tgtNoneOther = g_tgtNoneUnknown = 0;
			g_tgtNeverHeld = g_tgtFellBack = 0;
			g_tgtNoneByClass.Clear();
		}

		// Effects on the wire against the mirror's, which P_RunEffects reads.
		unsigned int mirrorFx = 0;
		if (g_mirror != NULL)
		{
			for (unsigned int k = 0; k < g_mirrorIds.Size(); ++k)
			{
				const AActor * pM = (const AActor*)g_mirror[g_mirrorIds[k]];
				if ((pM != NULL) && (pM->effects != 0))
					++mirrorFx;
			}
		}
		ghost_Print("[snap] effects: %u ghosts carry effects | %u mirrors nonzero"
			" | %u mirrors total\n",
			GhostsWithEffects(), mirrorFx, g_mirrorCount);

		ghost_Print("[snap] hide: hidden %u"
			" | tick skipped %.0f/t ran %.0f/t\n",
			g_hidCount,
			(g_frameTicsRun > 0) ? (double)g_tickSkipped / (double)g_frameTicsRun : 0.0,
			(g_frameTicsRun > 0) ? (double)g_tickRan / (double)g_frameTicsRun : 0.0);

		// Worst single-frame rendered position jumps, with the sampler exit
		// that produced each one.
		{
			SnapJumpInfo jl[5];
			const unsigned int nj = TakeJumpLog(jl, 5);
			if (nj > 0)
			{
				FString line;
				for (unsigned int i = 0; i < nj; ++i)
				{
					const PClass* pT = NETWORK_GetClassFromIdentification((unsigned short)jl[i].classId);
					// The span since this ghost was rendered and its records.
					line.AppendFormat("%s%u:%s %uu %s pos %dt/%ums recs %u",
						(i > 0) ? " | " : "",
						jl[i].id, (pT != NULL) ? pT->TypeName.GetChars() : "?",
						jl[i].units, jl[i].branch, jl[i].gapTics,
						jl[i].posGapMS, jl[i].recs);
				}
				ghost_Print("[snap] jumps: %s\n", line.GetChars());
			}

			// Outside the jump-log gate, as both censuses reset on read.
			{
				unsigned int cChk = 0, cBad = 0, cId = 0;
				unsigned int cUns = 0, cUnsBad = 0, cLate = 0;
				ChecksumStats(cChk, cBad, cId, cUns, cUnsBad, cLate, true);
				if ((cChk + cUns + cLate) > 0)
				{
					// Two forms, so no divergence prints no id.
					if (cBad > 0)
						ghost_Print("[snap] checksum: %u verified, %u DIVERGED"
							" | %u unsettled (%u failed) | %u late, not checked"
							" | first bad id %u\n", cChk, cBad, cUns, cUnsBad, cLate, cId);
					else
						ghost_Print("[snap] checksum: %u verified, 0 DIVERGED"
							" | %u unsettled (%u failed) | %u late, not checked\n",
							cChk, cUns, cUnsBad, cLate);
				}
			}

			// Printed even when empty: a zero here is the finding, since it
			// says the link did not reorder.
			{
				unsigned int fOld = 0, fWorst = 0, fSame = 0;
				FrameOrderStats(fOld, fWorst, fSame, true);
				unsigned int sKept = 0, sHeld = 0, sLeave = 0, sEnter = 0;
				unsigned int sAbsent = 0, sAfter = 0;
				StampStats(sKept, sHeld, sLeave, sEnter, sAbsent, sAfter, true);
				// Stale beside its witness: without an older payload it can
				// only read zero.
				ghost_Print("[snap] frame order: %u older (worst %u frames back)"
					" | %u same-frame chunks | %u mover records refused stale"
					" | %u from a previous map, %u from a map not yet loaded,"
					" %u before the join, %u too late to count, %u past the ack history,"
					" %u ack-state resets at a join, %u after a run past the history"
					" | %u mover records from before a reset"
					" | %u reliable packets requested from a snapshot"
					" | %u groups kept from a late record, %u held back from the display"
					" | %u late leaves, %u late enters, %u enters after a leave for an id"
					" not held, %u late updates for an absent id,"
					" %u updates for an absent id at or after its leave\n",
					fOld, fWorst, fSame, mvStale, MapStampStale(true),
					MapStampAhead(true), BeforeJoin(true), TooLate(true),
					PastHistory(true), AckResets(true), AckRecoveries(true),
					mvBeforeReset, tailRequested,
					sKept, sHeld, sLeave, sEnter, LateEntersUnheld(true), sAbsent, sAfter);

				// The server clock model on live arrivals: its tic period, and the
				// spread of arrivals around its fit, which is the arrival jitter.
				SnapClockStats ck;
				ClockStats(ck, true);
				char szClock[384];
				ClockDescribe(ck, szClock, sizeof(szClock));
				ghost_Print("[snap] clock: %s\n", szClock);
			}

			// The attribution by population, `pos` the records with position.
			{
				unsigned int jc[CLENT_POP_COUNT][CLENT_INTERVAL_BUCKETS];
				unsigned int ju[CLENT_POP_COUNT][CLENT_INTERVAL_BUCKETS];
				unsigned int jtot[CLENT_POP_COUNT];
				unsigned int ih[CLENT_POP_COUNT][CLENT_INTERVAL_BUCKETS];
				unsigned int itot[CLENT_POP_COUNT], rtot[CLENT_POP_COUNT];
				JumpGapStats(jc, ju, jtot, true);
				IntervalStats(ih, itot, rtot, true);

				for (unsigned int p = 0; p < CLENT_POP_COUNT; ++p)
				{
					if ((rtot[p] == 0) && (itot[p] == 0) && (jtot[p] == 0))
						continue;

					FString recs, jumps;
					for (unsigned int b = 0; b < CLENT_INTERVAL_BUCKETS; ++b)
					{
						recs.AppendFormat("%s%s %.0f%%", (b > 0) ? " " : "",
							CLENT_IntervalNames[b], (itot[p] > 0)
							? 100.0 * (double)ih[p][b] / (double)itot[p] : 0.0);
					}

					unsigned int uSum = 0;
					for (unsigned int b = 0; b < CLENT_INTERVAL_BUCKETS; ++b)
					{
						uSum += ju[p][b];
						jumps.AppendFormat("%s%s %.0f%%", (b > 0) ? " " : "",
							CLENT_IntervalNames[b], (jtot[p] > 0)
							? 100.0 * (double)jc[p][b] / (double)jtot[p] : 0.0);
					}

					ghost_Print("[snap] pop %s: recs %u, pos %u (%s) | jumps64 %u (%s) avg %uu\n",
						CLENT_PopNames[p], rtot[p], itot[p], recs.GetChars(),
						jtot[p], jumps.GetChars(),
						(jtot[p] > 0) ? (uSum / jtot[p]) : 0u);
				}
			}
		}

		// High depth with low per-tic cost is a catch-up spiral, which a cap
		// fixes; the reverse is not.
		ghost_Print("[snap] predict: %.1f calls/f depth avg %.1f max %llu | think %.2f/f move"
			" %.2f/f\n",
			(double)g_predCalls * inv,
			(g_predCalls > 0) ? (double)g_predTicsSum / (double)g_predCalls : 0.0,
			(unsigned long long)g_predTicsMax,
			ghost_RawToMS(g_predThinkRaw) * inv,
			ghost_RawToMS(g_predMoveRaw) * inv);

		// Percentages over the active population, heldnew printed raw.
		{
			SnapSampleCensus sc;
			SampleCensus(sc, true);
			const double active = (double)(sc.held + sc.heldMoving +sc.extrapolated + sc.jumped);
			ghost_Print("[snap] sampler: active %.0f/f | held %.0f/f (%.0f%%, moving %.0f/f) "
				"extrap %.0f/f (velocity %.1f/f: %.1f/f at %dms cap, %.1f/f unproven missile,"
				" %.1f/f x/y in cell, %.1f/f at its edge)"
				" jump %.0f/f | heldnew %.0f/f (settled)\n",
				active * inv,
				(double)(sc.held + sc.heldMoving) * inv,
				(active > 0.0) ? 100.0 * (sc.held + sc.heldMoving) / active : 0.0,
				(double)sc.heldMoving * inv,
				(double)sc.extrapolated * inv,
				(double)sc.extrapVel * inv, (double)sc.extrapVelCapped * inv,
				(int)CLENT_VELEXTRAP_MS, (double)sc.extrapVelMissile * inv,
				(double)sc.extrapVelCell * inv, (double)sc.extrapVelCellEdge * inv,
				(double)sc.jumped * inv,
				(double)sc.heldNew* inv);

			// The age of each entity's newest record, dated as ageMS is.
			ghost_Print("[snap] age: <80ms %.0f/f | <150 %.0f/f | <300 %.0f/f | <500 %.0f/f | 500+"
				" %.0f/f\n",
				(double)sc.delayBucket[0] * inv, (double)sc.delayBucket[1] * inv,
				(double)sc.delayBucket[2] * inv, (double)sc.delayBucket[3] * inv,
				(double)sc.delayBucket[4] * inv);

			// What heldmove holds, top classes per side, still-moving buckets.
			{
				static SnapHeldMoveClass hm[512];
				unsigned int over[CLENT_HM_COUNT], players = 0;
				const unsigned int nc = HeldMoveCensus(hm, 512, over, players, true);
				unsigned int tot[CLENT_HM_COUNT], mon[CLENT_HM_COUNT];
				for (int b = 0; b < CLENT_HM_COUNT; ++b)
				{
					tot[b] = over[b];
					mon[b] = 0;
				}
				bool bMonster[512];
				for (unsigned int i = 0; i < nc; ++i)
				{
					const PClass* pT = NETWORK_GetClassFromIdentification(hm[i].classId);
					bMonster[i] = (pT != NULL) && (pT->Defaults != NULL)
						&& ((((AActor*)pT->Defaults)->flags3 & MF3_ISMONSTER) != 0);
					for (int b = 0; b < CLENT_HM_COUNT; ++b)
					{
						tot[b] += hm[i].n[b];
						if (bMonster[i])
							mon[b] += hm[i].n[b];
					}
				}
				unsigned int any = players;
				for (int b = 0; b < CLENT_HM_COUNT; ++b)
					any |= tot[b];
				if (any != 0)
				{
					// Shares are of heldmove, as the design reads them.
					const double hmAll = (sc.heldMoving > 0) ? (double)sc.heldMoving : 1.0;
					ghost_Print("[snap] held moving: wire velocity %.1f/f %.0f%% (%u%% monster),"
						" position only %.1f/f %.0f%% (%u%% monster),"
						" missile unproven %.1f/f %.0f%%, no position for %d tics %.1f/f %.0f%%"
						" | players %.1f/f %.0f%%\n",
						tot[CLENT_HM_VEL] * inv, 100.0 * tot[CLENT_HM_VEL] / hmAll,
						tot[CLENT_HM_VEL] ? 100u * mon[CLENT_HM_VEL] / tot[CLENT_HM_VEL] : 0u,
						tot[CLENT_HM_POSONLY] * inv, 100.0 * tot[CLENT_HM_POSONLY] / hmAll,
						tot[CLENT_HM_POSONLY] ? 100u * mon[CLENT_HM_POSONLY] / tot[CLENT_HM_POSONLY] : 0u,
						tot[CLENT_HM_UNPROVEN] * inv, 100.0 * tot[CLENT_HM_UNPROVEN] / hmAll,
						CLENT_HM_REST_TICS, tot[CLENT_HM_RESTED] * inv,
						100.0 * tot[CLENT_HM_RESTED] / hmAll,
						players * inv, 100.0 * players / hmAll);

					// Top four with a wire velocity, and top four non-monsters
					// moving by position alone.
					char buf[2][256];
					for (int side = 0; side < 2; ++side)
					{
						unsigned int at = 0, shown[4];
						unsigned int nShown = 0;
						buf[side][0] = '\0';
						for (int pick = 0; pick < 4; ++pick)
						{
							int best = -1;
							unsigned int bestN = 0;
							for (unsigned int i = 0; i < nc; ++i)
							{
								const unsigned int v = side
									? ( bMonster[i] ? 0 : hm[i].n[CLENT_HM_POSONLY] )
									: hm[i].n[CLENT_HM_VEL];
								bool bTaken = false;
								for (unsigned int s = 0; s < nShown; ++s)
									bTaken |= ( shown[s] == i );
								if (( bTaken == false ) && ( v > bestN ))
								{
									best = (int)i;
									bestN = v;
								}
							}
							if (best < 0)
								break;
							shown[nShown++] = (unsigned int)best;
							const PClass* pT = NETWORK_GetClassFromIdentification(hm[best].classId);
							const int w = mysnprintf(buf[side] + at, sizeof(buf[side]) - at, " %s %.1f",
								pT ? pT->TypeName.GetChars() : "?", bestN * inv);
							if ((w > 0) && (at + w < sizeof(buf[side])))
								at += w;
						}
					}
					ghost_Print("[snap] held moving, top:%s%s | position only, not monsters:%s\n",
						buf[0][0] ? "" : " none", buf[0], buf[1][0] ? buf[1] : " none");
				}
			}

			// Classification churn over the update counts, window totals.
			if ((sc.ballisticUpdates | sc.steeringUpdates | sc.classEnded | sc.classBegan | sc.classChanged) != 0)
			{
				ghost_Print("[snap] ballistic: %u updates ballistic, %u steering"
					" | began %u ended %u | CHANGED IN FLIGHT %u\n",
					sc.ballisticUpdates, sc.steeringUpdates,
					sc.classBegan, sc.classEnded, sc.classChanged);
			}
		}
	}
	// The local player's own projectiles, apart from the monster-fired ones.
	{
		unsigned int fh[CLENT_FIRE_BUCKETS], fs = 0, fw = 0, fu = 0, fd = 0;
		unsigned int wsum = 0, wworst = 0, fa = 0;
		unsigned int jn[4];
		double ja[4], jw[4];
		LocalFireStats(fh, fs, fw, fu, fd, wsum, wworst, fa, ja, jn, jw);
		if ((fs != 0) || (fu != 0) || (fa != 0))
		{
			char jbuf[160];
			unsigned int jat = 0;
			jbuf[0] = '\0';
			for (unsigned int k = 0; k < 4; ++k)
			{
				if (jat >= sizeof(jbuf) - 1)
					break;
				// The SAMPLE COUNT is printed, so an ordinal's figure says
				// whether it came from two shots or fifty.
				const int w = mysnprintf(jbuf + jat, sizeof(jbuf) - jat,
					" #%u %.0f/%.0f u/t x%u", k + 1,
					(jn[k] > 0) ? (ja[k] / (double)jn[k]) : 0.0,
					jw[k], jn[k]);
				if (w > 0)
					jat += (unsigned int)w;
			}
			const double finv = (fs > 0) ? (100.0 / (double)fs) : 0.0;
			ghost_Print("[snap] own fire: %u shots | to first draw <35ms %.0f%% "
				"<70 %.0f%% <105 %.0f%% <175 %.0f%% 175+ %.0f%% (worst %u ms)"
				" | fire to served %.1f tics (worst %u) | speed by record (mean/worst)%s"
				" | %u unmatched, %u untimed, %u double arms\n",
				fs, fh[0] * finv, fh[1] * finv, fh[2] * finv,
				fh[3] * finv, fh[4] * finv, fw, (fs > 0) ? ((double)wsum / (double)fs) : 0.0,
				wworst, jbuf, fu, fa, fd);
		}
	}

	// Reported whether or not it is on, so "off" and "on but reaching
	// nothing" are distinguishable.
	if (g_ghostCensusFills > 0)
	{
		// `solid` a per-fill mean, the other two window totals.
		const double cinv = 1.0 / (double)g_ghostCensusFills;
		ghost_Print("[snap] collide: %s | %.1f solid/fill (max %u)"
			" | %llu transitions, %llu corpse-released over %u fills | dist %d"
			" | %llu link changes\n",
			fua_csnap_collide ? "on" : "off",
			(double)(QWORD)g_ghostSolidAccum * cinv, g_ghostSolidMax,
			(unsigned long long)g_ghostSolidChangeAccum,
			(unsigned long long)g_ghostSolidCorpseAccum,
			g_ghostCensusFills,
			(int)fua_csnap_collide_dist,
			(unsigned long long)g_ghostLinkChangeAccum);
	}

	// Phase 5 movers every window, read as movers.md says.
	{
		unsigned int mvRecords = 0, mvNoSink = 0, mvBad = 0;
		SnapMoverClientStats mv;
		memset(&mv, 0, sizeof(mv));
		ClientMoverStats(mvRecords, mvNoSink, mvBad, true);
		MoverClientStats(mv, true);

		// Only the classes that corrected something, so the line does not
		// grow a zero column per class.
		char szRest[256];
		size_t nRest = 0;
		szRest[0] = '\0';
		for (int i = 0; i < SNAPMV_STATCLASSES; i++)
		{
			if ((mv.restPlane[i] == 0) || (nRest + 1 >= sizeof(szRest)))
				continue;
			mysnprintf(szRest + nRest, sizeof(szRest) - nRest,
				" %s %u worst %u", ComputeMoverClassName((BYTE)i),
				mv.restPlane[i], mv.restWorst[i]);
			// strlen, not the return: mysnprintf reports the IDEAL length,
			// so accumulating it walks past the buffer on truncation.
			nRest = strlen(szRest);
		}
		if (nRest == 0)
			mysnprintf(szRest, sizeof(szRest), " none");

		char szGone[256];
		size_t nGone = 0;
		szGone[0] = '\0';
		for (int i = 0; i < SNAPMV_STATCLASSES; i++)
		{
			if ((mv.gonePlane[i] == 0) || (nGone + 1 >= sizeof(szGone)))
				continue;
			mysnprintf(szGone + nGone, sizeof(szGone) - nGone,
				" %s %u worst %u", ComputeMoverClassName((BYTE)i),
				mv.gonePlane[i], mv.goneWorst[i]);
			nGone = strlen(szGone);
		}
		if (nGone == 0)
			mysnprintf(szGone, sizeof(szGone), " none");

		ghost_Print("[snap] movers: %u records (%u no sink, %u unreadable)"
			" | %u applied, %u gone (%u no local, %u of them moving the plane,"
			" %u superseded, %u with a plane stale),"
			" %u no level, %u unusable, %u stale"
			" | stale occupants evicted %u on create, %u on gone"
			" (%u by generation), %u for a waggle"
			" | vetoes overridden %u sector, %u attached (all movers)"
			" | %u plat crushes survived"
			" | plat waits: %u ended by record (%u left avg, %u worst),"
			" %u ran out, over %u tics counted down"
			" | door waits: %u ran out, %u ended by record within a tic,"
			" %u early (worst %u), over %u tics counted down"
			" | blocked %u records, %u tics held (%u on one plane),"
			" %u planes set (worst %u)"
			" | %u reversals derived"
			" | %u legacy calls suppressed"
			" | at-rest planes corrected:%s"
			" | on death:%s"
			" | %u plane verifications suppressed (%u met by the owner's gone),"
			" %u on linked planes"
			" | %u midtex offsets suppressed"
			" | map resets %u (%u closed, %u abandoned%s), generation %u%s"
			" | reset hold: %u deferred (%u ahead of a reset), %u replayed,"
			" %u dropped, %u coalesced, %u narrowed, peak %u of %u,"
			" %u advanced (%u tics, worst %u), %u past the cap\n",
			mvRecords, mvNoSink, mvBad,
			mv.applied, mv.gone, mv.goneNoLocal, mv.goneUnheldPlane, mv.goneSuperseded,
			mv.gonePlanesStale,
			mv.noLevel, mv.unusable, mvStale,
			mv.evicted, mv.goneEvicted, mv.genEvicted, mv.waggleEvicted,
			mv.noblock, mv.attached, mv.crushed,
			mv.waitEnded,
			mv.waitEnded ? ( mv.waitResid / mv.waitEnded ) : 0u,
			mv.waitWorst, mv.waitExpired, mv.waitTicks,
			mv.doorWaitExpired, mv.doorWaitEnded, mv.doorWaitEarly,
			mv.doorWaitEarlyWorst, mv.doorWaitTicks,
			mv.blockedRecv, mv.held, mv.heldOnePlane, mv.stallPlane, mv.stallWorst,
			mv.derivedReversals,
			mv.legacySuppressed,
			szRest, szGone, mv.planeSuppressed, mv.goneMetHeld, mv.linkSuppressed,
			mv.midtexSuppressed, mv.resetsOpened, mv.resetsClosed,
			mv.resetsAbandoned,
			mv.bResetOpen ? ", one OPEN" : "",
			mv.resetCount, mv.bHaveResetCount ? "" : " (none known)",
			mv.holdIn, mv.holdAhead, mv.holdReplayed, mv.holdDropped,
			mv.holdCoalesced, mv.holdNarrowed, mv.holdPeak, mv.holdBound,
			mv.holdAdvanced, mv.holdAdvanceTics, mv.holdAdvanceWorst,
			mv.holdAdvanceCapped);

		// The mover gate (7.1), what each flip dropped by class.
		SnapMoverGateStats gt;
		memset(&gt, 0, sizeof(gt));
		ClientMoverGateStats(gt, true);
		char szDrop[2][128];
		for (int k = 0; k < 2; ++k)
		{
			size_t nDrop = 0;
			szDrop[k][0] = '\0';
			for (int i = 0; i < SNAPMV_STATCLASSES; ++i)
			{
				if ((gt.dropped[k][i] == 0) || (nDrop + 1 >= sizeof(szDrop[k])))
					continue;
				mysnprintf(szDrop[k] + nDrop, sizeof(szDrop[k]) - nDrop, " %s %u",
					ComputeMoverClassName((BYTE)i), gt.dropped[k][i]);
				nDrop = strlen(szDrop[k]);
			}
			if (nDrop == 0)
				mysnprintf(szDrop[k], sizeof(szDrop[k]), " none");
		}
		ghost_Print("[snap] mover gate: legacy off %d | %u legacy movers left running |"
			" dropped: legacy-made%s, record-made%s | %u kept records applied | %u records refused"
			" below the gate floor (floor %d)"
			" | %u sector records refused with legacy live, %u kept for a gate-on\n",
			gt.bGate ? 1 : 0, gt.left, szDrop[0], szDrop[1], gt.keptApplied, gt.belowFloor,
			gt.floor, gt.ungated, gt.ungatedKept);

		// Polyobjects (7.1), read as polyobj.md says.
		SnapPolyClientStats po;
		memset(&po, 0, sizeof(po));
		PolyClientStats(po, true);
		ghost_Print("[snap] polys: %u records, %u actions created, %u evicted,"
			" %u gone (%u no local), %u stale, %u unusable,"
			" %u ignored with legacy live"
			" | tics held %u blocked, %u done"
			" | axes set: %u first, %u at rest, %u blocked, %u gone"
			" (worst %.2f units, %.2f deg)"
			" | resync %u records, %u corrected (worst %.2f deg)"
			" | %u legacy position writes suppressed\n",
			po.records, po.created, po.evicted, po.gone, po.goneNoLocal,
			po.stale, po.unusable, po.ungated, po.held, po.done,
			po.set[SNAPPO_SET_FIRST], po.set[SNAPPO_SET_REST],
			po.set[SNAPPO_SET_BLOCKED], po.set[SNAPPO_SET_GONE],
			po.setWorstMove / 65536.0, po.setWorstTurn * ( 360.0 / 4294967296.0 ),
			po.resyncs, po.set[SNAPPO_SET_RESYNC],
			po.resyncWorst * ( 360.0 / 4294967296.0 ),
			po.suppressed);

		// DoScroller and DoPusher (7), read as movers.md says.
		SnapScrollPushClientStats sp;
		memset(&sp, 0, sizeof(sp));
		SpecialClientStats(sp, true);
		ghost_Print("[snap] scrollers: %u joined (%u controlled, %u accelerative,"
			" %u moving) | point pushers: %u joined (%u no source),"
			" %u resolved (%u mirror), %u again, %u unresolved tics, %u gone"
			" | full update replaced %u scrollers, %u pushers, %u waggles, %u lights\n",
			sp.scrollers, sp.controlled, sp.accelerative, sp.moving,
			sp.points, sp.noSource, sp.resolved, sp.resolvedMirror,
			sp.reresolved, sp.unresolved, sp.gone, sp.replacedScrollers,
			sp.replacedPushers, sp.replacedWaggles, sp.replacedLights);

		// The join's own command, where every record must land on a mover.
		ghost_Print("[snap] special state: %u chunks | %u scroller + %u pusher records applied"
			" | %u echo mismatch (%u matched by search, %u unmatched)%s\n",
			sp.stateChunks, sp.stateScrollers, sp.statePushers,
			sp.stateEchoMismatch, sp.stateFallback, sp.stateUnmatched,
			( sp.stateUnmatched > 0 ) ? "  ** UNACCOUNTED **" : "");
	}

	g_ghostNearAccum = g_ghostMidAccum = g_ghostFarAccum = 0;
	g_ghostRelinkAccum = g_ghostCreateAccum = g_ghostRecreateAccum = 0;
	g_ghostSolidAccum = g_ghostSolidChangeAccum = g_ghostSolidCorpseAccum = 0;
	g_ghostLinkedAccum = g_ghostLinkChangeAccum = g_ghostRelinkRaw = g_ghostFloorScans = 0;
	g_ghostSolidMax = 0;
	g_gcAllocSeen = false;
	g_mirrorLookupOk = g_mirrorLookupEmpty = 0;
	g_mirrorLookupBadId = g_mirrorLookupNoTable = 0;
	g_tickSkipped = 0;
	g_tickRan = 0;
	g_predCalls = g_predTicsSum = g_predTicsMax = 0;
	g_predThinkRaw = g_predMoveRaw = 0;
	g_ghostSelfRaw = 0;
	g_frameTicsRun = 0;
	g_ticThinkersRaw = 0;
	g_ticEffectsRaw = 0;
	g_applyDeltaRaw = 0;
	g_gtickerRaw = 0;
	g_netupdateRaw = 0;
	g_ghostCensusFills = 0;
	g_ghostNothingNew = g_ghostSkips = 0;
	g_ghostNearMax = 0;
	g_ghostRelinkMax = 0;
}

// [Kaori-Chani] A mirror never ticks, so AActor::Tick's own registration never reaches one: the
// tic registers them here instead, and P_RunEffects then draws a mirror's trail as an actor's.
void zx::netsnapshot::RegisterMirrorEffects()
{
	if (g_mirror == NULL)
		return;
	for (unsigned int k = 0; k < g_mirrorIds.Size(); ++k)
	{
		AActor * pM = g_mirror[g_mirrorIds[k]];
		if ((pM != NULL) && (pM->effects != 0))
			P_RegisterEffectActor(pM);
	}
}

// [Kaori-Chani] Lists a mirror for the frame pose once a fill, its last frame's places carried
// from the fill before where it was listed there too.
static void ghost_PoseListAdd(unsigned int id, bool bLeft, const TArray<GhostPoseEntry> & was,
	TArray<GhostPoseEntry> & list, bool bWrite = false)
{
	if (g_poseStamp[id] == g_poseGen)
		return;
	AActor * const pMirror = g_mirror[id];
	const GhostPoseVisit & v = g_poseVisit[id];
	GhostPoseEntry e;
	e.id = id;
	e.record = pMirror->rcRecord;
	e.serial = pMirror->rcSerial;
	e.kind = (BYTE)(bLeft ? ComputePoseKind(true, false, false, false) : v.kind);
	// [Kaori-Chani] A leave keeps the planes of its last visit, which posed it before it left.
	e.bits = bLeft ? (BYTE)(v.bits & (GHOST_POSEV_FLOOR | GHOST_POSEV_CEIL)) : v.bits;
	e.floorZ = v.floorZ;
	e.ceilZ = v.ceilZ;
	GhostPosedIn(id, bLeft, e.in);
	e.bHaveLast = false;
	e.bWrite = bWrite;
	e.bLogged = false;
	const unsigned int at = g_poseAt[id];
	if ((g_poseStamp[id] == g_poseGen - 1) && (at < was.Size()) && (was[at].id == id))
	{
		e.bHaveLast = was[at].bHaveLast;
		for (unsigned int a = 0; a < 3; ++a)
		{
			e.lastPose[a] = was[at].lastPose[a];
			e.lastDrawn[a] = was[at].lastDrawn[a];
		}
	}
	g_poseStamp[id] = g_poseGen;
	g_poseAt[id] = list.Size();
	list.Push(e);
}

void zx::netsnapshot::GhostFillTaken()
{
	if ((g_mirror == NULL) || (g_poseVisit == NULL))
		return;
	ZX_ZONE("ghost/frame_pose_fill");
	const TArray<GhostPoseEntry> & was = g_poseLists[g_poseCur];
	g_poseCur ^= 1;
	TArray<GhostPoseEntry> & list = g_poseLists[g_poseCur];
	list.Clear();
	++g_poseFillsWin;
	g_poseFillNewest = NewestGameTic();
	g_bPoseFillLate = false;
	++g_poseGen;
	// [Kaori-Chani] The drifting list as the fill leaves it, less a host something rides, whose
	// riders a higher feature holds to the fill's place; only measured, so only with the stats on.
	for (unsigned int k = 0; (fua_snap_stats > 0) && (k < g_driftIds.Size()); ++k)
	{
		const unsigned int id = g_driftIds[k];
		if ((id < SNAP_MAXID) && (g_drift[id] != 0) && (g_mirror[id] != NULL) && GhostPresent(id)
			&& (GhostHiddenByScript(id) == false)
			&& ((g_poseVisit[id].bits & GHOST_POSEV_POSED) != 0) && (ghost_Ridden(id) == false))
			ghost_PoseListAdd(id, false, was, list);
	}
	TMapIterator<unsigned int, GhostHeldLeave> it(g_heldLeaves);
	TMap<unsigned int, GhostHeldLeave>::Pair * pPair;
	while (it.NextPair(pPair))
	{
		// [Kaori-Chani] One sliding home slides on the copy, so only the stats list it.
		const bool bWrite = (pPair->Value.bSlides == false);
		if ((pPair->Key < SNAP_MAXID) && (g_mirror[pPair->Key] != NULL)
			&& (bWrite || (fua_snap_stats > 0)))
			ghost_PoseListAdd(pPair->Key, true, was, list, bWrite);
	}
}

// [Kaori-Chani] A listed mirror's pose at the frame's time: sampled; held at its fill's wall stop
// or the trace's reach, or with no trace of its record at the record; folded on a copy of its
// smoothing; and an extrapolated one held to the fill's floor or ceiling, `frac` into its tic.
static bool ghost_PoseAt(const GhostPoseEntry & e, unsigned int renderMS, fixed_t frac,
	fixed_t at[3], SnapPoseCounts & c)
{
	SnapGhostPose p;
	if (SampleGhostPosed(e.id, renderMS, e.in, p) == false)
		return false;
	const GhostWallTrace * const pWt = (g_wallTrace != NULL) ? &g_wallTrace[e.id] : NULL;
	const bool bTraced = (pWt != NULL) && ghost_TraceIsOf(*pWt, p);
	if (p.extrapolated && (p.exCapMS > 0) && bTraced)
	{
		// [Kaori-Chani] The trace looked as far as it swept of its cap, and its actors' walk a tic
		// past the tic's end.
		SnapWallPath path;
		const bool bReach = ComputeWallPath(pWt->vx, pWt->vy, MIN(pWt->capMS, pWt->sweptMS),
			pWt->radius, pWt->ox, pWt->oy, path);
		const bool bStopNearer = (pWt->stop >= 0.0f)
			&& ((bReach == false) || ((double)pWt->stop <= path.reach));
		const float stop = bStopNearer ? pWt->stop : (bReach ? (float)path.reach : -1.0f);
		if (ghost_HoldAtStop(p, stop))
			c.heldReach += bStopNearer ? 0u : 1u;
	}
	else if (p.extrapolated && (p.exCapMS > 0))
	{
		p.x = p.ox;
		p.y = p.oy;
		p.z = p.oz;
		++c.heldRecord;
	}
	SnapSmooth chain = g_smooth[e.id];
	ghost_FoldCopy(chain, e.id, p, renderMS, at[0], at[1], at[2]);
	if (e.id <= MAXPLAYERS)
		at[2] = at[2] - ComputeStandLag(g_stand[e.id], frac);
	if (p.extrapolated && ((e.bits & GHOST_POSEV_FLOOR) != 0) && (at[2] < e.floorZ))
		at[2] = e.floorZ;
	else if (p.extrapolated && ((e.bits & GHOST_POSEV_CEIL) != 0) && (at[2] > e.ceilZ))
		at[2] = e.ceilZ;
	return true;
}

// [Kaori-Chani] fua_csnap_pauselog's line for a mirror drawn still on a frame its pose moved: its
// record, the fill's news, how it is posed now and where the two stand.
static void ghost_PauseLog(const GhostPoseEntry & e, unsigned int renderMS, const fixed_t at[3],
	const fixed_t seen[3])
{
	SnapGhostPose p;
	fixed_t recordX = 0;
	int placeTic = 0;
	if ((GhostNewestPos(e.id, recordX, placeTic) == false)
		|| (SampleGhostPosed(e.id, renderMS, e.in, p) == false))
		return;
	const GhostWallTrace * const pWt = (g_wallTrace != NULL) ? &g_wallTrace[e.id] : NULL;
	Printf("pauselog: id %u kind %d drawn still at tic %d: place from tic %d, newest %d, %d at the"
		" fill, %s, cap %u ms, trace %s, stop %.1f, bits %d, drawn %.2f %.2f, pose %.2f %.2f,"
		" record x %.2f\n",
		e.id, (int)e.kind, gametic, placeTic, NewestGameTic(), g_poseFillNewest,
		p.extrapolated ? "extrapolated" : "held", p.exCapMS,
		((pWt != NULL) && ghost_TraceIsOf(*pWt, p)) ? "its own" : "another's",
		(pWt != NULL) ? (double)pWt->stop : -1.0, (int)e.bits, ghost_LogUnits(seen[0]),
		ghost_LogUnits(seen[1]), ghost_LogUnits(at[0]), ghost_LogUnits(at[1]),
		ghost_LogUnits(recordX));
}

void zx::netsnapshot::GhostPoseFrame(GhostPoseDrawnFn drawn, GhostPoseWriteFn write)
{
	TArray<GhostPoseEntry> & list = g_poseLists[g_poseCur];
	if ((list.Size() == 0) || (g_smooth == NULL) || g_smoothInReset)
		return;
	ZX_ZONE("ghost/frame_pose");
	const tictime_raw_t start = TIC_GetRawCounter();
	const unsigned int renderMS = NowMS();
	const fixed_t frac = (cl_capfps || r_NoInterpolate) ? (fixed_t)FRACUNIT : I_GetTimeFrac(NULL);
	// [Kaori-Chani] The measure runs with the stats on, and reads what the frame then draws.
	const bool bMeasure = (fua_snap_stats > 0) && (drawn != NULL);
	unsigned int measured = 0, posed = 0;
	if ((g_bPoseFillLate == false) && (NewestGameTic() > g_poseFillNewest))
	{
		g_bPoseFillLate = true;
		++g_poseLateWin;
	}
	for (unsigned int k = 0; k < list.Size(); ++k)
	{
		GhostPoseEntry & e = list[k];
		SnapPoseCounts & c = g_poseCounts[e.kind];
		fixed_t at[3], seen[3];
		if (ghost_PoseAt(e, renderMS, frac, at, c) == false)
		{
			++c.poseUnsampled;
			e.bHaveLast = false;
			continue;
		}
		// [Kaori-Chani] A held leave not sliding home is drawn where its pose is this frame, as the
		// fill holds it.
		if (e.bWrite && (write != NULL))
		{
			if (write(e.record, e.serial, at[0], at[1], at[2]))
				++posed;
			else
				++c.posedMissed;
		}
		if (bMeasure == false)
			continue;
		if (drawn(e.record, e.serial, frac, seen) == false)
		{
			++c.drawnMissed;
			e.bHaveLast = false;
			continue;
		}
		const SnapPoseMeasure measure = ComputePoseMeasure(e.bHaveLast, at, e.lastPose, seen,
			e.lastDrawn);
		ComputePoseCount(c, measure);
		if (fua_csnap_pauselog && measure.bStill && (e.bLogged == false))
		{
			e.bLogged = true;
			ghost_PauseLog(e, renderMS, at, seen);
		}
		for (unsigned int a = 0; a < 3; ++a)
		{
			e.lastPose[a] = at[a];
			e.lastDrawn[a] = seen[a];
		}
		e.bHaveLast = true;
		++measured;
	}
	++g_poseFramesWin;
	g_poseMeasuredWin += measured;
	g_poseRawWin += (QWORD)(TIC_GetRawCounter() - start);
	ZX_COUNT("ghost/frame_posed", "mirrors", posed);
}

void zx::netsnapshot::GhostReportNow()
{
	// Most lines are per fill and print only over at least one.
	if (g_ghostCensusFills == 0)
		g_ghostCensusFills = 1;
	ghost_Report();
	// The report clears these only beside the localanim counts, which a fuzz
	// run leaves at zero.
	ClientEventStatsReset();
	MissileStatsReset();
	SnapBlindPredict bp;
	BlindPredict(bp, true);
}

//*****************************************************************************
//	CONSOLE COMMANDS

// [Kaori-Chani] How far behind the newest snapshot the fills drew the players, and how far apart
// from each other, how many each move command told apart, and how far off any player is as told, as
// the server reads it; `reset` starts the counts over.
DEV_MODE_CCMD(fua_csnap_drawn)
{
	if ((argv.argc() > 1) && (stricmp(argv[1], "reset") == 0))
		g_drawnStats = SnapDrawnStats();
	char text[512];
	ComputeDrawnText(g_drawnStats, text, sizeof(text));
	Printf("%s\n", text);
}

// [Doruk-Aksoy] Drops every mirror once and keeps what the server told this client, so the next ghost frame remakes each as a new copy from it.
DEV_MODE_CCMD(fua_csnap_remake)
{
	// [Doruk-Aksoy] Never a script's, whose ConsoleCommand runs inside a tic, and this destroys the mirrors at once.
	if (ACS_IsCalledFromConsoleCommand())
		return;
	if ((gamestate != GS_LEVEL) || (g_mirrorCount == 0))
	{
		Printf("fua_csnap_remake: no mirrors\n");
		return;
	}
	const unsigned int count = g_mirrorCount;
	// [Doruk-Aksoy] A mirror whose ghost already left (a held leave) is never made again, so its told state goes now, as ghost_DestroyLeft would have.
	for (unsigned int k = 0; k < g_mirrorIds.Size(); ++k)
	{
		const unsigned int id = g_mirrorIds[k];
		if ((g_mirror[id] == NULL) || GhostPresent(id))
			continue;
		ghost_ForgetTold(id);
		// [Doruk-Aksoy] And its kept model text, as ghost_DestroyLeft drops a left id's.
		if (LeftWithin(id, 0xFFFFFFFFu))
			g_keptModels.erase(id);
	}
	ghost_DropMirrors();
	Printf("fua_csnap_remake: %u mirrors dropped, made again at the next ghost frame\n", count);
}

// What the client holds for the ghosts nearest the camera, or every ghost of a
// class; `age` (ms since the newest state) is read as ghostactor.md says.
DEV_MODE_CCMD(fua_csnap_ghostinfo)
{
	// A class filter lists every ghost of that class, a duplicate's question.
	unsigned int want = 8;
	const char* pszFilter = NULL;
	if (argv.argc() > 1)
	{
		const int n = atoi(argv[1]);
		if ((n > 0) || (argv[1][0] == '0'))
			want = (n > 0) ? (unsigned int)n : 8;
		else
		{
			pszFilter = argv[1];
			want = 64;
		}
	}

	if ((consoleplayer < 0) || (consoleplayer >= MAXPLAYERS))
		return;

	const AActor* pCam = players[consoleplayer].camera;
	if (pCam == NULL)
		pCam = players[consoleplayer].mo;
	if (pCam == NULL)
	{
		Printf("fua_csnap_ghostinfo: no viewpoint.\n");
		return;
	}

	unsigned int count = 0;
	const unsigned int* pIds = PresentIds(count);
	if (count == 0)
	{
		Printf("fua_csnap_ghostinfo: no ghosts (present=0).\n");
		return;
	}

	const unsigned int nowMS = NowMS();

	// Selection sort over the nearest `want`: this is a console command, and
	// keeping it allocation-free matters more than the asymptotics.
	Printf("fua_csnap_ghostinfo: %u ghosts present, %u mirrors, localanim level %d.%s%s\n",
		count, g_mirrorCount, (int)fua_csnap_localanim,
		(pszFilter != NULL) ? " class=" : " Nearest.",
		(pszFilter != NULL) ? pszFilter : "");
	Printf("   id    class                 dist    age   window  wire   shown     fx  mfx        x       y\n");

	TArray<unsigned int> shown;
	for (unsigned int pick = 0; (pick < want) && (pick < count); ++pick)
	{
		double bestDist = 0.0;
		unsigned int bestId = 0;
		bool found = false;

		for (unsigned int i = 0; i < count; ++i)
		{
			const unsigned int id = pIds[i];

			bool already = false;
			for (unsigned int s = 0; s < shown.Size(); ++s)
			{
				if (shown[s] == id)
				{
					already = true;
					break;
				}
			}
			if (already)
				continue;

			SnapGhostDebug dbg;
			if (GhostDebug(id, dbg) == false)
				continue;

			if (pszFilter != NULL)
			{
				const PClass* pT = NETWORK_GetClassFromIdentification(dbg.classId);
				if ((pT == NULL) || (stricmp(pT->TypeName.GetChars(), pszFilter) != 0))
					continue;
			}

			const double dx = (double)(dbg.x - pCam->x) / 65536.0;
			const double dy = (double)(dbg.y - pCam->y) / 65536.0;
			const double d = sqrt(dx * dx + dy * dy);

			if ((found == false) || (d < bestDist))
			{
				bestDist = d;
				bestId = id;
				found = true;
			}
		}

		if (found == false)
			break;
		shown.Push(bestId);

		SnapGhostDebug dbg;
		if (GhostDebug(bestId, dbg) == false)
			continue;

		const PClass* pType = NETWORK_GetClassFromIdentification(dbg.classId);
		const char* pszName = (pType != NULL) ? pType->TypeName.GetChars() : "<unknown>";

		// Milliseconds since the newest state arrived, and how far apart the
		// two newest states arrived.
		const unsigned int age = (nowMS > dbg.nextMS) ? (nowMS - dbg.nextMS) : 0;
		const unsigned int window = (dbg.nextMS > dbg.prevMS) ? (dbg.nextMS - dbg.prevMS) : 0;

		// The frame the server reported beside the one the mirror shows.
		// [Kaori-Chani] From the state the wire carried: spriteframe is filled by the
		// capture for its own dumps and is 0 here, which read as TNT1 A for everything.
		char wire[16], shown[16];
		const FState * pWire = (pType != NULL) ? StateFromQState(pType, dbg.qstate) : NULL;
		if (pWire != NULL)
			ghost_DescribeFrame((WORD)pWire->sprite, (BYTE)pWire->GetFrame(), wire, sizeof(wire));
		else
			strcpy(wire, (dbg.qstate == SNAP_STATE_UNKNOWN) ? "other" : "?");

		const AActor* pMirror = (g_mirror != NULL) ? (const AActor*)g_mirror[bestId] : NULL;
		if (pMirror != NULL)
			ghost_DescribeFrame(pMirror->sprite, pMirror->frame, shown, sizeof(shown));
		else
			strcpy(shown, "-");

		// Position tells a duplicate from one drawn twice; fx is the wire's
		// effects byte, mfx the mirror's.
		Printf("%5u    %-20s %6.0f %6ums %6ums  %-6s %-8s  0x%02x 0x%02x %7.0f %7.0f\n",
			bestId, pszName, bestDist, age, window, wire, shown,
			(unsigned int)dbg.effects,
			(pMirror != NULL) ? (unsigned int)pMirror->effects : 0u,
			(double)dbg.x / 65536.0, (double)dbg.y / 65536.0);
	}
}
