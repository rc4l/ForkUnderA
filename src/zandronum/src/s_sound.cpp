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


#include <stdio.h>
#include <stdlib.h>
#include <cstring>
#ifdef _WIN32
#include <io.h>
#endif
#include <fcntl.h>

#include "i_system.h"
#include "i_sound.h"
#include "i_music.h"
#include "s_sound.h"
#include "s_sndseq.h"
#include "s_playlist.h"
#include "c_dispatch.h"
#include "m_random.h"
#include "w_wad.h"
#include "doomdef.h"
#include "p_local.h"
#include "features/portals/linkedgroups.h"	// [Doruk-Aksoy] sounds past linked portals
#include "doomstat.h"
#include "cmdlib.h"
#include "v_video.h"
#include "v_text.h"
#include "a_sharedglobal.h"
#include "gstrings.h"
#include "gi.h"
#include "templates.h"
#include "features/zmusic/music.h"
#include "g_level.h"
#include "po_man.h"
#include "farchive.h"
// [BB] New #includes.
#include "cl_demo.h"
#include "deathmatch.h"
#include "network.h"
#include "sv_commands.h"
#include "features/fua-caching/fua_caching.h"
#include "features/telemetry/telemetry.h"
#include "features/handoff/seam.h"   // [rc4l] the channels and music are game data
#include "features/reverse-gravity/reversegravity.h"   // [MGOOOOOO] a listener whose view is turned over
#include "features/handoff/effects.h"   // [rc4l] Deferring, QueueUI, QueuedForHandoff, QueuedBesideTic
#include "features/sound-amplify/computation/sound_amplify_compute.h"   // [Doruk-Aksoy] volume limits under $fua_allow_amplify
#include "features/sound-overlap/computation/sound_overlap_compute.h"   // [Doruk-Aksoy] several sounds on one channel
#include "features/openal-sound/computation/oal_playback_compute.h"   // [Doruk-Aksoy] ComputeNeverHeard
#include "features/music-cache/musiccache.h"   // [Doruk-Aksoy] the level's songs, inflated once

// [Doruk-Aksoy] sound_overlap_compute mirrors the channel values; keep them synced.
static_assert(ZX_CHAN_AUTO == CHAN_AUTO, "channel mirror out of sync");
static_assert(ZX_CHAN_LISTENERZ == CHAN_LISTENERZ, "channel mirror out of sync");
static_assert(ZX_CHAN_MAYBE_LOCAL == CHAN_MAYBE_LOCAL, "channel mirror out of sync");
static_assert(ZX_CHAN_UI == CHAN_UI, "channel mirror out of sync");
static_assert(ZX_CHAN_NOPAUSE == CHAN_NOPAUSE, "channel mirror out of sync");
static_assert(ZX_CHAN_LOOP == CHAN_LOOP, "channel mirror out of sync");
static_assert(ZX_CHAN_NOSTOP == CHAN_NOSTOP, "channel mirror out of sync");
static_assert(ZX_CHAN_OVERLAP == CHAN_OVERLAP, "channel mirror out of sync");
static_assert(ZX_CHAN_LOCAL == CHAN_LOCAL && ZX_CHAN_SINGULAR == CHAN_SINGULAR, "channel mirror out of sync");
static_assert(ZX_CHAN_EVICTED == CHAN_EVICTED && ZX_CHAN_QUEUED == CHAN_QUEUED && ZX_CHAN_TOLD == CHAN_TOLD
	&& ZX_CHAN_ANYSOUND == CHAN_ANYSOUND, "channel mirror out of sync");
static_assert(ZX_CHAN_FORGETTABLE == CHAN_FORGETTABLE && ZX_CHAN_TRANSIENT == CHAN_TRANSIENT && ZX_CHAN_FORCE == CHAN_FORCE, "channel mirror out of sync");
static_assert(ZX_CHAN_RUMBLE == CHAN_RUMBLE && ZX_CHAN_NORUMBLE == CHAN_NORUMBLE, "channel mirror out of sync");
static_assert(ZX_ROLLOFF_LOG == ROLLOFF_Log, "rolloff mirror out of sync");

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>
#include "features/net-snapshot/capture.h"   // [Kaori-Chani] the sound hooks
#include "features/net-session/netrole.h"   // [Kaori-Chani] the role a min/max ambient asks
#include "features/net-client/ownstops.h"   // [MGOOOOOO] the stops a client's own players ran before the server told them
#include "sv_main.h"   // [Kaori-Chani] the looping record every server actor sound reports to
#include "features/net-replication/effects.h"   // [Doruk-Aksoy] SendSoundAt
#include "features/net-replication/statesounds.h"   // [MGOOOOOO] StateSoundScope
#include "computation/soundlump_compute.h"   // [Doruk-Aksoy] which lumps reach a decoder
#include "features/jobs/jobs.h"   // [Doruk-Aksoy] a level's sounds decoded on the loading thread's pool
#include "features/lump-ahead/lumpahead.h"   // [Doruk-Aksoy] and their files read there
#include "features/effects/effects.h"   // [Doruk-Aksoy] IsStandIn

// MACROS ------------------------------------------------------------------

#ifdef NeXT
// NeXT doesn't need a binary flag in open call
#define O_BINARY 0
#endif

#ifndef O_BINARY
#define O_BINARY 0
#endif

#ifndef FIXED2FLOAT
#define FIXED2FLOAT(f)			(((float)(f))/(float)65536)
#endif

#define NORM_PITCH				128
#define NORM_PRIORITY			64
#define NORM_SEP				0

#define S_PITCH_PERTURB 		1
#define S_STEREO_SWING			0.75

// TYPES -------------------------------------------------------------------

enum
{
	SOURCE_None,		// Sound is always on top of the listener.
	SOURCE_Actor,		// Sound is coming from an actor.
	SOURCE_Sector,		// Sound is coming from a sector.
	SOURCE_Polyobj,		// Sound is coming from a polyobject.
	SOURCE_Unattached,	// Sound is not attached to any particular emitter.
};

// EXTERNAL FUNCTION PROTOTYPES --------------------------------------------

extern float S_GetMusicVolume (const char *music);

// PUBLIC FUNCTION PROTOTYPES ----------------------------------------------

// PRIVATE FUNCTION PROTOTYPES ---------------------------------------------

static bool S_CheckSoundLimit(sfxinfo_t *sfx, const FVector3 &pos, int near_limit, float limit_range, AActor *actor, int channel, bool countQueued = false);

// [Doruk-Aksoy] Marks an actor a channel now points at, which stays marked, so asking about one that never had a sound needs no walk over every channel.
static void NoteChannelActor (AActor *actor)
{
	if (actor != NULL) actor->ObjectFlags |= OF_FuaSoundChannel;
}

// [Doruk-Aksoy] Whether no channel can point at actor: one never marked, since a channel being forgotten keeps its actor type with no actor, which NULL must still find.
static bool NoChannelFor (const AActor *actor)
{
	return actor != NULL && !(actor->ObjectFlags & OF_FuaSoundChannel);
}

// [Doruk-Aksoy] features/sound-index: each sound's channels in the channel list's own order, and each actor's, so a walk about one visits only its own.
static ZxIndexHeads SoundChannels;
static ZxIndexHeads ActorChannels;

// [Doruk-Aksoy] Lists a channel under its sound and its actor, where it is not listed already.
static void IndexChannel (FSoundChan *chan)
{
	ComputeIndexAdd(SoundChannels, (int)chan->SoundID, &chan->SoundLink, chan);
	if (chan->SourceType == SOURCE_Actor && chan->Actor != NULL) ComputeIndexAdd(ActorChannels, (intptr_t)chan->Actor, &chan->ActorLink, chan);
}

static void UnindexSound (FSoundChan *chan)
{
	ComputeIndexRemove(SoundChannels, (int)chan->SoundID, &chan->SoundLink);
}

static void UnindexActor (FSoundChan *chan)
{
	ComputeIndexRemove(ActorChannels, (intptr_t)chan->Actor, &chan->ActorLink);
}

// [Doruk-Aksoy] Calls visit on each of actor's channels until it returns true, visit free to stop or move the one it is given; NULL walks every channel for the forgotten ones, which keep their actor type with no actor.
template <class Visit> static void ForActorChannels (const AActor *actor, Visit visit)
{
	if (actor == NULL)
	{
		for (FSoundChan *chan = Channels, *next; chan != NULL; chan = next)
		{
			next = chan->NextChan;
			if (chan->SourceType == SOURCE_Actor && chan->Actor == NULL && visit(chan)) return;
		}
		return;
	}
	if (NoChannelFor(actor)) return;
	for (ZxIndexLink *link = ComputeIndexFirst(ActorChannels, (intptr_t)actor), *next; link != NULL; link = next)
	{
		next = link->next;
		if (visit(static_cast<FSoundChan *>(link->owner))) return;
	}
}
static void S_ActivatePlayList(bool goBack);
static void CalcPosVel(FSoundChan *chan, FVector3 *pos, FVector3 *vel);
static void CalcPosVel(int type, const AActor *actor, const sector_t *sector, const FPolyObj *poly,
	const float pt[3], int channel, int chanflags, FVector3 *pos, FVector3 *vel);
static void CalcSectorSoundOrg(const sector_t *sec, int channum, fixed_t *x, fixed_t *y, fixed_t *z);
static void CalcPolyobjSoundOrg(const FPolyObj *poly, fixed_t *x, fixed_t *y, fixed_t *z);
static FSoundChan *S_StartSound(AActor *mover, const sector_t *sec, const FPolyObj *poly,
	const FVector3 *pt, int channel, FSoundID sound_id, float volume, float attenuation, FRolloffInfo *rolloff = NULL, int pitch_override = -1, float startTime = 0.f);
static void S_SetListener(SoundListener &listener, AActor *listenactor);

// [Doruk-Aksoy] The fastest a listener closes on a sound, in distance units a second: a running player covers about 600 to 830.
static const float kListenerCloseSpeed = 1000.f;

// [Doruk-Aksoy] Whether a one-shot starting at pos can never be heard before it ends, its listener and its source closing at their fastest; it is not started, since it would only take a voice to play nothing, and a crowd's tic queued hundreds such.
static bool S_NeverHeard(sfxinfo_t *sfx, int chanflags, const FRolloffInfo *rolloff, float distanceScale, int pitch,
	const FVector3 &pos, const FVector3 &vel, const SoundListener &listener)
{
	if (!listener.valid || !sfx->data.isValid()) return false;
	// [Doruk-Aksoy] Each sound's length kept by its loaded buffer, since asking the device costs a lock per query; none known (0) decides nothing.
	static std::unordered_map<const sfxinfo_t *, std::pair<void *, unsigned int>> lengths;
	std::pair<void *, unsigned int> &known = lengths[sfx];
	if (known.first != sfx->data.data) known = std::make_pair(sfx->data.data, GSnd->GetMSLength(sfx->data));
	if (known.second == 0) return false;
	const float seconds = known.second / 1000.f * (pitch > 0 ? float(NORM_PITCH) / pitch : 1.f);
	return ComputeNeverHeard((chanflags & CHAN_LOOP) != 0, (chanflags & CHAN_AREA) == 0, rolloff->RolloffType,
		(pos - listener.position).Length() * distanceScale, rolloff->MaxDistance, seconds, (kListenerCloseSpeed + vel.Length()) * distanceScale);
}

// [rc4l] uzdoom@3ea49a66d: dedicated pitch-variation stream -- see the use site in S_StartSound.
static FCRandom pr_soundpitch ("SoundPitch");	// [Doruk-Aksoy] uzdoom@3ea5be1ea7: a client stream

// PRIVATE DATA DEFINITIONS ------------------------------------------------

static bool		SoundPaused;		// whether sound is paused
static FString	 LastSong;			// last music that was played
static FPlayList *PlayList;
static int		RestartEvictionsAt;	// do not restart evicted channels before this level.time
static bool		g_bNewSoundCurve;
static BYTE		*g_aOriginalSoundCurve;

// PUBLIC DATA DEFINITIONS -------------------------------------------------

int sfx_empty;

// [Kaori-Chani] features/net-snapshot: channels S_StartSound handed out, which a point
// sound's pending record reads to know whether its sound actually started.
static unsigned int g_soundStarts = 0;

FSoundChan *Channels;
FSoundChan *FreeChannels;

FRolloffInfo S_Rolloff;
BYTE *S_SoundCurve;
int S_SoundCurveSize;

FBoolCVar noisedebug ("noise", false, 0);	// [RH] Print sound debugging info?
// [Doruk-Aksoy] uzdoom@005e6871f9 and uzdoom@2a489e7753: 128 by default, since overlapping sounds use more voices, and never under 8.
CUSTOM_CVAR (Int, snd_channels, 128, CVAR_ARCHIVE|CVAR_GLOBALCONFIG)	// number of channels available
{
	if (self < 8) self = 8;
}
CVAR (Bool, snd_flipstereo, false, CVAR_ARCHIVE|CVAR_GLOBALCONFIG)
EXTERN_CVAR (Bool, mus_enabled)	// [Doruk-Aksoy] music off records the song without opening it
EXTERN_CVAR (Bool, snd_pitched)	// [rc4l] gates the random PitchMask variation (see S_StartSound)

// [AK] Prevents any music changes as if a playlist was playing, originally from ZCC.
CVAR (Bool, snd_lockmusic, false, CVAR_ARCHIVE);

// [Kaori-Chani] features/net-snapshot: suppresses an actor's own sound where the server sends
// that sound as an event instead.
CVAR( Bool, fua_csnap_nolocalsound, true, CVAR_NOSETBYACS )

// CODE --------------------------------------------------------------------

//==========================================================================
//
// S_NoiseDebug
//
// [RH] Print sound debug info. Called by status bar.
//==========================================================================

void S_NoiseDebug (void)
{
	// [BB] On clients, only allow this when cheats are on.
	if ( NETWORK_InClientMode() && ( sv_cheats == false ) )
		return;

	FSoundChan *chan;
	FVector3 listener;
	FVector3 origin;
	int y, color;

	y = 32 * CleanYfac;
	screen->DrawText (SmallFont, CR_YELLOW, 0, y, "*** SOUND DEBUG INFO ***", TAG_DONE);
	y += 8;

	screen->DrawText (SmallFont, CR_GOLD, 0, y, "name", TAG_DONE);
	screen->DrawText (SmallFont, CR_GOLD, 70, y, "x", TAG_DONE);
	screen->DrawText (SmallFont, CR_GOLD, 120, y, "y", TAG_DONE);
	screen->DrawText (SmallFont, CR_GOLD, 170, y, "z", TAG_DONE);
	screen->DrawText (SmallFont, CR_GOLD, 220, y, "vol", TAG_DONE);
	screen->DrawText (SmallFont, CR_GOLD, 260, y, "dist", TAG_DONE);
	screen->DrawText (SmallFont, CR_GOLD, 300, y, "chan", TAG_DONE);
	screen->DrawText (SmallFont, CR_GOLD, 340, y, "pri", TAG_DONE);
	screen->DrawText (SmallFont, CR_GOLD, 380, y, "flags", TAG_DONE);
	screen->DrawText (SmallFont, CR_GOLD, 460, y, "aud", TAG_DONE);
	screen->DrawText (SmallFont, CR_GOLD, 520, y, "pos", TAG_DONE);
	y += 8;

	if (Channels == NULL)
	{
		return;
	}

	listener.X = FIXED2FLOAT(players[consoleplayer].camera->x);
	listener.Y = FIXED2FLOAT(players[consoleplayer].camera->z);
	listener.Z = FIXED2FLOAT(players[consoleplayer].camera->y);

	// Display the oldest channel first.
	for (chan = Channels; chan->NextChan != NULL; chan = chan->NextChan)
	{ }
	while (y < SCREENHEIGHT - 16)
	{
		char temp[32];

		CalcPosVel(chan, &origin, NULL);
		color = (chan->ChanFlags & CHAN_LOOP) ? CR_BROWN : CR_GREY;

		// Name
		Wads.GetLumpName (temp, S_sfx[chan->SoundID].lumpnum);
		temp[8] = 0;
		screen->DrawText (SmallFont, color, 0, y, temp, TAG_DONE);

		if (!(chan->ChanFlags & CHAN_IS3D))
		{
			screen->DrawText(SmallFont, color, 70, y, "---", TAG_DONE);		// X
			screen->DrawText(SmallFont, color, 120, y, "---", TAG_DONE);	// Y
			screen->DrawText(SmallFont, color, 170, y, "---", TAG_DONE);	// Z
			screen->DrawText(SmallFont, color, 260, y, "---", TAG_DONE);	// Distance
		}
		else
		{
			// X coordinate
			mysnprintf(temp, countof(temp), "%.0f", origin.X);
			screen->DrawText(SmallFont, color, 70, y, temp, TAG_DONE);

			// Y coordinate
			mysnprintf(temp, countof(temp), "%.0f", origin.Z);
			screen->DrawText(SmallFont, color, 120, y, temp, TAG_DONE);

			// Z coordinate
			mysnprintf(temp, countof(temp), "%.0f", origin.Y);
			screen->DrawText(SmallFont, color, 170, y, temp, TAG_DONE);

			// Distance
			if (chan->DistanceScale > 0)
			{
				mysnprintf(temp, countof(temp), "%.0f", (origin - listener).Length());
				screen->DrawText(SmallFont, color, 260, y, temp, TAG_DONE);
			}
			else
			{
				screen->DrawText(SmallFont, color, 260, y, "---", TAG_DONE);
			}
		}

		// Volume
		mysnprintf(temp, countof(temp), "%.2g", chan->Volume);
		screen->DrawText(SmallFont, color, 220, y, temp, TAG_DONE);

		// Channel
		mysnprintf(temp, countof(temp), "%d", chan->EntChannel);
		screen->DrawText(SmallFont, color, 300, y, temp, TAG_DONE);

		// Priority
		mysnprintf(temp, countof(temp), "%d", chan->Priority);
		screen->DrawText(SmallFont, color, 340, y, temp, TAG_DONE);

		// Flags
		mysnprintf(temp, countof(temp), "%s3%sZ%sU%sM%sN%sA%sL%sE%sV",
			(chan->ChanFlags & CHAN_IS3D)			? TEXTCOLOR_GREEN : TEXTCOLOR_BLACK,
			(chan->ChanFlags & CHAN_LISTENERZ)		? TEXTCOLOR_GREEN : TEXTCOLOR_BLACK,
			(chan->ChanFlags & CHAN_UI)				? TEXTCOLOR_GREEN : TEXTCOLOR_BLACK,
			(chan->ChanFlags & CHAN_MAYBE_LOCAL)	? TEXTCOLOR_GREEN : TEXTCOLOR_BLACK,
			(chan->ChanFlags & CHAN_NOPAUSE)		? TEXTCOLOR_GREEN : TEXTCOLOR_BLACK,
			(chan->ChanFlags & CHAN_AREA)			? TEXTCOLOR_GREEN : TEXTCOLOR_BLACK,
			(chan->ChanFlags & CHAN_LOOP)			? TEXTCOLOR_GREEN : TEXTCOLOR_BLACK,
			(chan->ChanFlags & CHAN_EVICTED)		? TEXTCOLOR_GREEN : TEXTCOLOR_BLACK,
			(chan->ChanFlags & CHAN_VIRTUAL)		? TEXTCOLOR_GREEN : TEXTCOLOR_BLACK);
		screen->DrawText(SmallFont, color, 380, y, temp, TAG_DONE);

		// Audibility
		mysnprintf(temp, countof(temp), "%.4f", GSnd->GetAudibility(chan));
		screen->DrawText(SmallFont, color, 460, y, temp, TAG_DONE);

		// Position
		mysnprintf(temp, countof(temp), "%u", GSnd->GetPosition(chan));
		screen->DrawText(SmallFont, color, 520, y, temp, TAG_DONE);


		y += 8;
		if (chan->PrevChan == &Channels)
		{
			break;
		}
		chan = (FSoundChan *)((size_t)chan->PrevChan - myoffsetof(FSoundChan, NextChan));
	}
	V_SetBorderNeedRefresh();
}

static FString LastLocalSndInfo;
static FString LastLocalSndSeq;
void S_AddLocalSndInfo(int lump);

//==========================================================================
//
// S_Init
//
// Initializes sound stuff, including volume. Sets channels, SFX and
// music volume, allocates channel buffer, and sets S_sfx lookup.
//==========================================================================

void S_Init ()
{
	ZX_ZONE("load/startup_sound");   // [Doruk-Aksoy] The sound system set up at startup.
	int curvelump;

	// [BC] Server doesn't use music/sound.
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		return;

	atterm (S_Shutdown);

	// remove old data (S_Init can be called multiple times!)
	if (S_SoundCurve != NULL)
	{
		delete[] S_SoundCurve;
		S_SoundCurve = NULL;
	}

	if ( g_aOriginalSoundCurve )
		delete [] ( g_aOriginalSoundCurve );

	g_bNewSoundCurve = false;
	g_aOriginalSoundCurve = NULL;

	// Heretic and Hexen have sound curve lookup tables. Doom does not.
	curvelump = Wads.CheckNumForName ("SNDCURVE");
	if (curvelump >= 0)
	{
		/*
		// We have a new custom sound curve.
		g_bNewSoundCurve = true;
		*/

		S_SoundCurveSize = Wads.LumpLength (curvelump);
		S_SoundCurve = new BYTE[S_SoundCurveSize];
		Wads.ReadLump(curvelump, S_SoundCurve);

		/*
		// Also, initialize the original sound curve.
		g_aOriginalSoundCurve = new BYTE[S_CLIPPING_DIST];
		for (i = 0; i < S_CLIPPING_DIST; ++i)
		{
			g_aOriginalSoundCurve[i] = (powf(10.f, MIN(1.f, (S_CLIPPING_DIST - i) / S_ATTENUATOR)) - 1.f) / 9.f;
		}
		*/
	}

	// Free all channels for use.
	while (Channels != NULL)
	{
		S_ReturnChannel(Channels);
	}
}

//==========================================================================
//
// S_InitData
//
//==========================================================================

void S_InitData ()
{
	ZX_ZONE("load/startup_sound_data");   // [Doruk-Aksoy] Sound definitions read at startup.
	LastLocalSndInfo = LastLocalSndSeq = "";
	S_ParseSndInfo (false);
	S_ParseSndSeq (-1);
}

//==========================================================================
//
// S_Shutdown
//
//==========================================================================

void S_Shutdown ()
{
	FSoundChan *chan, *next;

	chan = Channels;
	while (chan != NULL)
	{
		next = chan->NextChan;
		S_StopChannel(chan);
		chan = next;
	}

	GSnd->UpdateSounds();
	for (chan = FreeChannels; chan != NULL; chan = next)
	{
		next = chan->NextChan;
		delete chan;
	}
	FreeChannels = NULL;
	SoundChannels.clear();
	ActorChannels.clear();

	if (S_SoundCurve != NULL)
	{
		delete[] S_SoundCurve;
		S_SoundCurve = NULL;
	}
	if (PlayList != NULL)
	{
		delete PlayList;
		PlayList = NULL;
	}
	S_StopMusic (true);
	mus_playing.name = "";
	LastSong = "";

	// [BC/BB]
	if ( g_aOriginalSoundCurve )
	{
		delete[] ( g_aOriginalSoundCurve );
		g_aOriginalSoundCurve = NULL;
	}
}

//==========================================================================
//
// S_Start
//
// Per level startup code. Kills playing sounds at start of level
// and starts new music.
//==========================================================================

void S_Start ()
{
	if (GSnd)
	{
		// kill all playing sounds at start of level (trust me - a good idea)
		S_StopAllChannels();
		
		// Check for local sound definitions. Only reload if they differ
		// from the previous ones.
		FString LocalSndInfo;
		FString LocalSndSeq;
		
		// To be certain better check whether level is valid!
		if (level.info)
		{
			LocalSndInfo = level.info->SoundInfo;
		}

		if (level.info)
		{
			LocalSndSeq  = level.info->SndSeq;
		}

		bool parse_ss = false;

		// This level uses a different local SNDINFO
		if (LastLocalSndInfo.CompareNoCase(LocalSndInfo) != 0 || !level.info)
		{
			// First delete the old sound list
			for(unsigned i = 1; i < S_sfx.Size(); i++) 
			{
				S_UnloadSound(&S_sfx[i]);
			}
			
			// Parse the global SNDINFO
			S_ParseSndInfo(true);
		
			if (*LocalSndInfo)
			{
				// Now parse the local SNDINFO
				int j = Wads.CheckNumForFullName(LocalSndInfo, true);
				if (j>=0) S_AddLocalSndInfo(j);
			}

			// Also reload the SNDSEQ if the SNDINFO was replaced!
			parse_ss = true;
		}
		else if (LastLocalSndSeq.CompareNoCase(LocalSndSeq) != 0)
		{
			parse_ss = true;
		}

		if (parse_ss)
		{
			S_ParseSndSeq(*LocalSndSeq? Wads.CheckNumForFullName(LocalSndSeq, true) : -1);
		}
		
		LastLocalSndInfo = LocalSndInfo;
		LastLocalSndSeq = LocalSndSeq;
	}

	// stop the old music if it has been paused.
	// This ensures that the new music is started from the beginning
	// if it's the same as the last one and it has been paused.
	S_ResetMusic();

	// [BC] In client mode, let the server tell us what music to play.
	if ( NETWORK_InClientMode() && level.Music.IsNotEmpty() )
		return;

	// Don't start the music if loading a savegame, because the music is stored there.
	// Don't start the music if revisiting a level in a hub for the same reason.
	if (!savegamerestore && (level.info == NULL || level.info->snapshot == NULL || !level.info->isValid()))
	{
		if (level.cdtrack == 0 || !S_ChangeCDMusic (level.cdtrack, level.cdid))
		{
			S_ChangeMusic (level.Music, level.musicorder);

			// [BC] If we're the server, save this music selection so we can tell clients
			// what music to play when they connect.
			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
				SERVER_SetMapMusic( level.Music, level.musicorder );
		}
	}
}

//==========================================================================
//
// S_PrecacheLevel
//
// Like R_PrecacheLevel, but for sounds.
//
//==========================================================================

// [Doruk-Aksoy] A lump the precache read ahead, and its samples where a decoder took it, kept for one precache only.
struct PrecachedSound
{
	std::vector<BYTE> bytes;
	SoundRenderer::DecodedSound decoded;
	bool made = false;
};
// [Doruk-Aksoy] Sized once per precache and indexed by s_precachedAt, as a decoded sound's samples copy rather than move.
static std::vector<PrecachedSound> s_precached;
static std::unordered_map<int, size_t> s_precachedAt;

static void S_ClearPrecachedSounds ()
{
	std::vector<PrecachedSound>().swap(s_precached);
	s_precachedAt.clear();
}

// [Doruk-Aksoy] The precache's entry for a lump, or NULL.
static PrecachedSound *S_FindPrecached (int lump)
{
	auto it = s_precachedAt.find(lump);
	return it == s_precachedAt.end() ? NULL : &s_precached[it->second];
}

// [Doruk-Aksoy] The sounds S_CacheSound would load for sfx: each of a random header's choices, or the end of its links, and none for a player's reserved name.
static void S_CollectCachedSounds (sfxinfo_t *sfx, std::vector<sfxinfo_t *> &out)
{
	if (sfx->bPlayerReserve) return;
	if (sfx->bRandomHeader)
	{
		int count = 0;
		const WORD *choices = S_RandomSoundChoices(sfx, count);
		for (int i = 0; i < count; ++i) S_CollectCachedSounds(&S_sfx[choices[i]], out);
		return;
	}
	while (sfx->link != sfxinfo_t::NO_LINK) sfx = &S_sfx[sfx->link];
	out.push_back(sfx);
}

// [Doruk-Aksoy] The level's unloaded sound files read and decoded on the loading thread's pool before the precache loads them one by one, as decoding them in turn took a second of DnD's level start.
static void S_PredecodeSounds ()
{
	S_ClearPrecachedSounds();
	if (GSnd == NULL || GSnd->IsNull()) return;

	std::vector<sfxinfo_t *> cached;
	for (unsigned int i = 1; i < S_sfx.Size(); ++i)
	{
		if (S_sfx[i].bUsed) S_CollectCachedSounds(&S_sfx[i], cached);
	}

	// [Doruk-Aksoy] Each lump once, for S_LoadSound to take instead of reading it again.
	std::vector<int> lumps;
	std::vector<char> loadRaw;
	std::unordered_set<int> seen;
	for (sfxinfo_t *sfx : cached)
	{
		const int lump = sfx->lumpnum;
		if (sfx->data.isValid() || lump < 0 || !seen.insert(lump).second) continue;
		if (Wads.LumpLength(lump) <= 0) continue;
		lumps.push_back(lump);
		loadRaw.push_back(sfx->bLoadRAW);
	}
	if (lumps.empty()) return;

	// [Doruk-Aksoy] Read on the pool where it can be, else here as S_LoadSound reads it, and decoded where its decoder would take it.
	std::vector<zx::lumpahead::LumpBytes> files;
	zx::lumpahead::ReadLumpsAhead(lumps.data(), lumps.size(), -1, files);
	s_precached.resize(lumps.size());
	std::vector<size_t> toDecode;
	for (size_t i = 0; i < lumps.size(); i++)
	{
		std::vector<BYTE> &bytes = s_precached[i].bytes;
		if (files[i].read)
		{
			bytes.swap(files[i].bytes);
		}
		else
		{
			bytes.resize(Wads.LumpLength(lumps[i]));
			Wads.OpenLumpNum(lumps[i]).Read(bytes.data(), (long)bytes.size());
		}
		s_precachedAt[lumps[i]] = i;
		if (zx::sound::ComputeSoundLumpKind(bytes.data(), (int)bytes.size(), loadRaw[i] != 0) == zx::sound::SoundLumpKind::Decoded) toDecode.push_back(i);
	}
	if (toDecode.empty()) return;

	auto decode = [&](int k, int)
	{
		PrecachedSound &s = s_precached[toDecode[k]];
		s.made = GSnd->DecodeSound(s.bytes.data(), (int)s.bytes.size(), s.decoded);
	};
	// [Doruk-Aksoy] The first on this thread, so the decoders' libraries start here in their usual order before the pool's threads open files.
	decode(0, 0);
	const int rest = (int)toDecode.size() - 1;
	auto decodeRest = [&](int k, int lane) { decode(k + 1, lane); };
	if (s_precached[toDecode[0]].made && rest > 0)
	{
		zx::jobs::ParallelForHere(rest, decodeRest);
	}
}

// [Doruk-Aksoy] The lump's file as the precache read it, taken once; false when it has none.
static bool S_TakePrecachedBytes (int lump, std::vector<BYTE> &out)
{
	PrecachedSound *s = S_FindPrecached(lump);
	if (s == NULL || s->bytes.empty()) return false;
	out.swap(s->bytes);
	return true;
}

// [Doruk-Aksoy] A decoder's sound made into its buffer, from the precache's decode of the lump when there is one, else decoded here.
static SoundHandle S_LoadPredecoded (int lump, BYTE *sfxdata, int size)
{
	PrecachedSound *s = S_FindPrecached(lump);
	if (s == NULL || !s->made) return GSnd->LoadSound(sfxdata, size);
	const SoundHandle handle = GSnd->LoadDecodedSound(s->decoded);
	s->made = false;
	s->decoded = SoundRenderer::DecodedSound();
	return handle;
}

void S_PrecacheLevel ()
{
	ZX_ZONE("load/precache_sounds");   // [rc4l] the level's sounds loaded ahead
	unsigned int i;

	if (GSnd)
	{
		for (i = 0; i < S_sfx.Size(); ++i)
		{
			S_sfx[i].bUsed = false;
		}

		AActor *actor;
		TThinkerIterator<AActor> iterator;

		// Precache all sounds known to be used by the currently spawned actors.
		while ( (actor = iterator.Next()) != NULL )
		{
			actor->MarkPrecacheSounds();
		}
		// Precache all extra sounds requested by this map.
		for (i = 0; i < level.info->PrecacheSounds.Size(); ++i)
		{
			level.info->PrecacheSounds[i].MarkUsed();
		}

		// [ForkUnderA] cl_fua_caching: property sounds and constant
		// state-parameter sounds of the placed-class/spawn-closure set.
		// Must run before the cache/unload loops below.
		FUA_MarkCachedSounds();

		S_PredecodeSounds();
		unsigned int cached = 0;
		for (i = 1; i < S_sfx.Size(); ++i)
		{
			if (S_sfx[i].bUsed)
			{
				S_CacheSound (&S_sfx[i]);
				cached++;
			}
		}
		S_ClearPrecachedSounds();
		// [ForkUnderA]
		if (FUA_CachingMode() > 0)
			Printf ("FUA caching: %u sounds precached\n", cached);
		for (i = 1; i < S_sfx.Size(); ++i)
		{
			if (!S_sfx[i].bUsed && S_sfx[i].link == sfxinfo_t::NO_LINK)
			{
				S_UnloadSound (&S_sfx[i]);
			}
		}
	}
}

//==========================================================================
//
// S_CacheSound
//
//==========================================================================

void S_CacheSound (sfxinfo_t *sfx)
{
	if (GSnd)
	{
		if (sfx->bPlayerReserve)
		{
			return;
		}
		else if (sfx->bRandomHeader)
		{
			S_CacheRandomSound (sfx);
		}
		else
		{
			while (sfx->link != sfxinfo_t::NO_LINK)
			{
				sfx = &S_sfx[sfx->link];
			}
			sfx->bUsed = true;
			S_LoadSound (sfx);
		}
	}
}

//==========================================================================
//
// S_UnloadSound
//
//==========================================================================

void S_UnloadSound (sfxinfo_t *sfx)
{
	if (sfx->data.isValid())
	{
		GSnd->UnloadSound(sfx->data);
		sfx->data.Clear();
		DPrintf("Unloaded sound \"%s\" (%td)\n", sfx->name.GetChars(), sfx - &S_sfx[0]);
	}
}

//==========================================================================
//
// S_GetChannel
//
// Returns a free channel for the system sound interface.
//
//==========================================================================

FISoundChannel *S_GetChannel(void *syschan)
{
	FSoundChan *chan;

	if (FreeChannels != NULL)
	{
		chan = FreeChannels;
		S_UnlinkChannel(chan);
	}
	else
	{
		chan = new FSoundChan;
		memset(chan, 0, sizeof(*chan));
	}
	S_LinkChannel(chan, &Channels);
	chan->SysChannel = syschan;
	return chan;
}

//==========================================================================
//
// S_ReturnChannel
//
// Returns a channel to the free pool.
//
//==========================================================================

void S_ReturnChannel(FSoundChan *chan)
{
	UnindexSound(chan);
	UnindexActor(chan);
	S_UnlinkChannel(chan);
	memset(chan, 0, sizeof(*chan));
	S_LinkChannel(chan, &FreeChannels);
}

//==========================================================================
//
// S_UnlinkChannel
//
//==========================================================================

void S_UnlinkChannel(FSoundChan *chan)
{
	*(chan->PrevChan) = chan->NextChan;
	if (chan->NextChan != NULL)
	{
		chan->NextChan->PrevChan = chan->PrevChan;
	}
}

//==========================================================================
//
// S_LinkChannel
//
//==========================================================================

void S_LinkChannel(FSoundChan *chan, FSoundChan **head)
{
	chan->NextChan = *head;
	if (chan->NextChan != NULL)
	{
		chan->NextChan->PrevChan = &chan->NextChan;
	}
	*head = chan;
	chan->PrevChan = head;
}

// [RH] Split S_StartSoundAtVolume into multiple parts so that sounds can
//		be specified both by id and by name. Also borrowed some stuff from
//		Hexen and parameters from Quake.

//==========================================================================
//
// CalcPosVel
//
// Retrieves a sound's position and velocity for 3D sounds. This version
// is for an already playing sound.
//
//=========================================================================

static void CalcPosVel(FSoundChan *chan, FVector3 *pos, FVector3 *vel)
{
	CalcPosVel(chan->SourceType, chan->Actor, chan->Sector, chan->Poly, chan->Point,
		chan->EntChannel, chan->ChanFlags, pos, vel);
}

// [Doruk-Aksoy] features/portals: what takes the listener into the group a sound comes from, nothing within one.
static fixedvec2 ListenerAway(int type, const AActor *actor, const sector_t *sector, const FPolyObj *poly, const float pt[3])
{
	const AActor *const listener = players[consoleplayer].camera;
	const fixedvec2 none = { 0, 0 };
	if (!portalGroupsActive || listener == NULL) return none;
	const sector_t *from = NULL;
	if (type == SOURCE_Actor) from = actor != NULL ? actor->Sector : NULL;
	else if (type == SOURCE_Sector) from = sector;
	else if (type == SOURCE_Polyobj) from = poly->CenterSubsector != NULL ? poly->CenterSubsector->sector : NULL;
	else if (type == SOURCE_Unattached) from = P_PointInSector(FLOAT2FIXED(pt[0]), FLOAT2FIXED(pt[2]));
	return from != NULL ? P_GroupOffset(listener->Sector->PortalGroup, from->PortalGroup) : none;
}

//=========================================================================
//
// CalcPosVel
//
// This version is for sounds that haven't started yet so have no channel.
//
//=========================================================================

static void CalcPosVel(int type, const AActor *actor, const sector_t *sector,
	const FPolyObj *poly, const float pt[3], int channum, int chanflags, FVector3 *pos, FVector3 *vel)
{
	if (pos != NULL)
	{
		fixed_t x, y, z;

		if (players[consoleplayer].camera != NULL)
		{
			x = players[consoleplayer].camera->x;
			y = players[consoleplayer].camera->z;
			z = players[consoleplayer].camera->y;
		}
		else
		{
			z = y = x = 0;
		}
		// [Doruk-Aksoy] uzdoom: a sound past a linked portal is heard from where its group stands beside the listener's, found as if the listener were there.
		const fixedvec2 away = ListenerAway(type, actor, sector, poly, pt);
		x += away.x;
		z += away.y;

		switch (type)
		{
		case SOURCE_None:
		default:
			break;

		case SOURCE_Actor:
//			assert(actor != NULL);
			if (actor != NULL)
			{
				x = actor->x;
				y = actor->z;
				z = actor->y;
			}
			break;

		case SOURCE_Sector:
			assert(sector != NULL);
			if (sector != NULL)
			{
				if (chanflags & CHAN_AREA)
				{
					CalcSectorSoundOrg(sector, channum, &x, &z, &y);
				}
				else
				{
					x = sector->soundorg[0];
					z = sector->soundorg[1];
					chanflags |= CHAN_LISTENERZ;
				}
			}
			break;

		case SOURCE_Polyobj:
			assert(poly != NULL);
			CalcPolyobjSoundOrg(poly, &x, &z, &y);
			break;

		case SOURCE_Unattached:
			pos->X = pt[0] - FIXED2FLOAT(away.x);
			pos->Y = !(chanflags & CHAN_LISTENERZ) ? pt[1] : FIXED2FLOAT(y);
			pos->Z = pt[2] - FIXED2FLOAT(away.y);
			break;
		}
		if (type != SOURCE_Unattached)
		{
			if ((chanflags & CHAN_LISTENERZ) && players[consoleplayer].camera != NULL)
			{
				y = players[consoleplayer].camera != NULL ? players[consoleplayer].camera->z : 0;
			}
			pos->X = FIXED2FLOAT(x - away.x);
			pos->Y = FIXED2FLOAT(y);
			pos->Z = FIXED2FLOAT(z - away.y);
		}
	}
	if (vel != NULL)
	{
		// Only actors maintain velocity information.
		if (type == SOURCE_Actor && actor != NULL)
		{
			vel->X = FIXED2FLOAT(actor->velx) * TICRATE;
			vel->Y = FIXED2FLOAT(actor->velz) * TICRATE;
			vel->Z = FIXED2FLOAT(actor->vely) * TICRATE;
		}
		else
		{
			vel->Zero();
		}
	}
}

//==========================================================================
//
// CalcSectorSoundOrg
//
// Returns the perceived sound origin for a sector. If the listener is
// inside the sector, then the origin is their location. Otherwise, the
// origin is from the nearest wall on the sector.
//
//==========================================================================

static void CalcSectorSoundOrg(const sector_t *sec, int channum, fixed_t *x, fixed_t *y, fixed_t *z)
{
	if (!(i_compatflags & COMPATF_SECTORSOUNDS))
	{
		// Are we inside the sector? If yes, the closest point is the one we're on.
		// [BB] We need to check if players[consoleplayer].camera is valid.
		// [Doruk-Aksoy] And x and y are the listener's already, as the sector's group sees them.
		if ( (P_PointInSector(*x, *y) != sec) || (players[consoleplayer].camera == NULL) )
		{
			// Find the closest point on the sector's boundary lines and use
			// that as the perceived origin of the sound.
			sec->ClosestPoint(*x, *y, *x, *y);
		}
	}
	else
	{
		*x = sec->soundorg[0];
		*y = sec->soundorg[1];
	}

	// Set sound vertical position based on channel.
	if (channum == CHAN_FLOOR)
	{
		*z = MIN(sec->floorplane.ZatPoint(*x, *y), *z);
	}
	else if (channum == CHAN_CEILING)
	{
		*z = MAX(sec->ceilingplane.ZatPoint(*x, *y), *z);
	}
	else if (channum == CHAN_INTERIOR)
	{
		*z = clamp(*z, sec->floorplane.ZatPoint(*x, *y), sec->ceilingplane.ZatPoint(*x, *y));
	}
}

//==========================================================================
//
// CalcPolySoundOrg
//
// Returns the perceived sound origin for a polyobject. This is similar to
// CalcSectorSoundOrg, except there is no special case for being "inside"
// a polyobject, so the sound literally comes from the polyobject's walls.
// Vertical position of the sound always comes from the visible wall.
//
//==========================================================================

static void CalcPolyobjSoundOrg(const FPolyObj *poly, fixed_t *x, fixed_t *y, fixed_t *z)
{
	side_t *side;
	sector_t *sec;

	poly->ClosestPoint(*x, *y, *x, *y, &side);
	sec = side->sector;
	*z = clamp(*z, sec->floorplane.ZatPoint(*x, *y), sec->ceilingplane.ZatPoint(*x, *y));
}

//==========================================================================
//
// S_StartSound
//
// 0 attenuation means full volume over whole level.
// 0 < attenuation means to scale the distance by that amount when
//		calculating volume.
//
//==========================================================================

// [rc4l] features/handoff: what a tic on its own thread asked of the sound device, done in the handoff that takes it back (S_RunDeferredSounds) in this order: stops and volumes, then the starts.
static std::vector<FSoundChan *> DeferredStarts;
static std::vector<FSoundChan *> DeferredStops;
static std::vector<std::pair<FSoundChan *, float> > DeferredVolumes;
static std::vector<std::pair<FSoundChan *, int> > DeferredPitches;   // [Doruk-Aksoy] A_SoundPitch's, with the volumes

static FSoundChan *S_StartSound(AActor *actor, const sector_t *sec, const FPolyObj *poly,
	const FVector3 *pt, int channel, FSoundID sound_id, float volume, float attenuation,
	FRolloffInfo *forcedrolloff, int pitch_override, float startTime)
{
	ZX_SEAM_UNTIMED("sound/channels", GameData);   // [rc4l] features/handoff: the channels are game data, a tic's or the handoff's
	sfxinfo_t *sfx;
	int chanflags;
	int basepriority;
	int org_id;
	int pitch;
	FSoundChan *chan;
	FVector3 pos, vel;
	FRolloffInfo *rolloff;

	// [Doruk-Aksoy] features/effects: a record's sound plays where the record stands, as its stand-in serves every record of its class.
	FVector3 standInPoint;
	if ( zx::effects::IsStandIn( actor ))
	{
		standInPoint = FVector3( FIXED2FLOAT( actor->x ), FIXED2FLOAT( actor->z ), FIXED2FLOAT( actor->y ));
		pt = &standInPoint;
		actor = NULL;
	}

	// [Kaori-Chani] features/net-snapshot: an actor run forward by its age starts its CHAN_AUTO
	// sound once, not once a caught-up tic.
	if ( zx::netsnapshot::CatchUpHoldsSound( actor, channel, sound_id ))
		return NULL;

	// [BC] Server doesn't use music/sound.
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		return NULL;

	// [BB] Don't play sounds while skipping in a demo.
	if ( CLIENTDEMO_IsSkipping() == true )
		return NULL;

	if (sound_id <= 0 || volume <= 0 || nosfx || nosound )
		return NULL;

	int type;

	if (actor != NULL)
	{
		type = SOURCE_Actor;
	}
	else if (sec != NULL)
	{
		type = SOURCE_Sector;
	}
	else if (poly != NULL)
	{
		type = SOURCE_Polyobj;
	}
	else if (pt != NULL)
	{
		type = SOURCE_Unattached;
	}
	else
	{
		type = SOURCE_None;
	}

	org_id = sound_id;
	chanflags = channel & ~7;
	channel &= 7;

	CalcPosVel(type, actor, sec, poly, &pt->X, channel, chanflags, &pos, &vel);

	if (i_compatflags & COMPATF_MAGICSILENCE)
	{ // For people who just can't play without a silent BFG.
		channel = CHAN_WEAPON;
	}

	// [BB] COMPATF_SILENTPICKUP needs to be checked no matter if COMPATF_MAGICSILENCE is set or not.
	if ((chanflags & CHAN_MAYBE_LOCAL) && (i_compatflags & COMPATF_SILENTPICKUP))
	{
		if (actor != NULL && actor != players[consoleplayer].camera)
		{
			return NULL;
		}
	}

	// [TP] Spectating players shouldn't make any noise.
	if ( actor && actor->player && actor->player->bSpectating )
		return NULL;

	sfx = &S_sfx[sound_id];

	// Scale volume according to SNDINFO data.
	// [Doruk-Aksoy] Held to 1, or to 2 for a sound $fua_allow_amplify covers.
	const float asked = volume;
	volume = ComputeSoundVolume(volume, sfx->Volume, sfx->bAllowAmplify);
	if (volume <= 0)
		return NULL;

	// When resolving a link we do not want to get the NearLimit of
	// the referenced sound so some additional checks are required
	int near_limit = sfx->NearLimit;
	float limit_range = sfx->LimitRange;
	rolloff = &sfx->Rolloff;

	// Resolve player sounds, random sounds, and aliases
	while (sfx->link != sfxinfo_t::NO_LINK)
	{
		if (sfx->bPlayerReserve)
		{
			sound_id = FSoundID(S_FindSkinnedSound (actor, sound_id));
			if (chanflags & CHAN_SKINVOLUME)
			{
				volume = ComputeSoundVolume(asked, S_sfx[sound_id].Volume, S_sfx[sound_id].bAllowAmplify);
				if (volume <= 0)
					return NULL;
			}
			near_limit = S_sfx[sound_id].NearLimit;
			limit_range = S_sfx[sound_id].LimitRange;
			rolloff = &S_sfx[sound_id].Rolloff;
		}
		else if (sfx->bRandomHeader)
		{
			// Random sounds attenuate based on the original (random) sound as well as the chosen one.
			attenuation *= sfx->Attenuation;
			sound_id = FSoundID(S_PickReplacement (sound_id));
			if (near_limit < 0) 
			{
				near_limit = S_sfx[sound_id].NearLimit;
				limit_range = S_sfx[sound_id].LimitRange;
			}
			if (rolloff->MinDistance == 0)
			{
				rolloff = &S_sfx[sound_id].Rolloff;
			}
		}
		else
		{
			sound_id = FSoundID(sfx->link);
			if (near_limit < 0) 
			{
				near_limit = S_sfx[sound_id].NearLimit;
				limit_range = S_sfx[sound_id].LimitRange;
			}
			if (rolloff->MinDistance == 0)
			{
				rolloff = &S_sfx[sound_id].Rolloff;
			}
		}
		sfx = &S_sfx[sound_id];
	}

	// Attenuate the attenuation based on the sound.
	attenuation *= sfx->Attenuation;

	// The passed rolloff overrides any sound-specific rolloff.
	if (forcedrolloff != NULL && forcedrolloff->MinDistance != 0)
	{
		rolloff = forcedrolloff;
	}

	// If no valid rolloff was set, use the global default.
	if (rolloff->MinDistance == 0)
	{
		rolloff = &S_Rolloff;
	}

	// If this is a singular sound, don't play it if it's already playing.
	if (ComputeIsSingular(sfx->bSingular, chanflags) && S_CheckSingular(sound_id))
	{
		chanflags |= CHAN_EVICTED;
	}

	// If the sound is unpositioned or comes from the listener, it is
	// never limited.
	if (type == SOURCE_None || actor == players[consoleplayer].camera)
	{
		near_limit = 0;
	}

	// If this sound doesn't like playing near itself, don't play it if
	// that's what would happen.
	// [Doruk-Aksoy] Counting what this tic already queued, which plays as soon as the tic hands over, so a crowd sounding at once is held to the limit before a channel is made for each.
	if (near_limit > 0 && S_CheckSoundLimit(sfx, pos, near_limit, limit_range, actor, channel, true))
	{
		chanflags |= CHAN_EVICTED;
	}

	// If the sound is blocked and not looped, return now. If the sound
	// is blocked and looped, pretend to play it so that it can
	// eventually play for real.
	if ((chanflags & (CHAN_EVICTED | CHAN_LOOP)) == CHAN_EVICTED)
	{
		// [Kaori-Chani] Online the refused one-shot still ends its actor's loop on the channel, as
		// the server's record and every client that played it did.
		if (ComputeRefusedStartCutsLoop(channel, chanflags, type == SOURCE_Actor,
			zx::net::InClientMode()))
		{
			ForActorChannels(actor, [channel](FSoundChan *chan)
			{
				if (chan->EntChannel == channel && (chan->ChanFlags & CHAN_LOOP))
					S_StopChannel(chan);
				return false;
			});
		}
		return NULL;
	}

	// Make sure the sound is loaded.
	// [rc4l] features/handoff: a tic on its own thread loads nothing, since loading makes a device buffer; the handoff's start loads it.
	const bool deferred = zx::handoff::Deferring () && !GSnd->IsNull ();
	if (deferred)
	{
		if (sfx->link != sfxinfo_t::NO_LINK) sfx = &S_sfx[sfx->link];
		if (sfx->lumpnum == -1) return NULL;
	}
	else sfx = S_LoadSound(sfx);

	// The empty sound never plays.
	if (sfx->lumpnum == sfx_empty)
	{
		return NULL;
	}

	// Select priority.
	if (type == SOURCE_None || actor == players[consoleplayer].camera)
	{
		basepriority = 80;
	}
	else
	{
		basepriority = 0;
	}

	// [Doruk-Aksoy] uzdoom@4881ec257a: CHAN_AUTO overlaps on channel 0 instead of taking a free channel, so an actor's sounds are no longer capped at eight.
	chanflags = ComputeSoundChanFlags(channel, chanflags);

	// If this actor is already playing something on the selected channel, stop it.
	// [Doruk-Aksoy] uzdoom@e82565373f: all of it, since overlapping sounds share a channel, and nothing when this one overlaps.
	if (type == SOURCE_Actor && ComputeStartStopsChannel(chanflags, true))
	{
		ForActorChannels(actor, [channel](FSoundChan *chan) { if (chan->EntChannel == channel) S_StopChannel(chan); return false; });
	}
	else if (ComputeStartStopsChannel(chanflags, type != SOURCE_None))
	{
		for (chan = Channels; chan != NULL; )
		{
			FSoundChan *next = chan->NextChan;
			if (chan->SourceType == type && chan->EntChannel == channel)
			{
				bool foundit;

				switch (type)
				{
				case SOURCE_Sector:		foundit = (chan->Sector == sec);	break;
				case SOURCE_Polyobj:	foundit = (chan->Poly == poly);		break;
				case SOURCE_Unattached:	foundit = (chan->Point[0] == pt->X && chan->Point[2] == pt->Z && chan->Point[1] == pt->Y);		break;
				default:				foundit = false;					break;
				}
				if (foundit)
				{
					S_StopChannel(chan);
				}
			}
			chan = next;
		}
	}

	// sound is paused and a non-looped sound is being started.
	// Such a sound would play right after unpausing which wouldn't sound right.
	if (ComputePauseBlocksStart(chanflags, SoundPaused))
	{
		return NULL;
	}

	// [rc4l] An explicit pitch (e.g. from A_StartSound, or replicated from the server) always wins
	// and is applied unconditionally by the backend. The snd_pitched CVar only gates the random
	// PitchMask variation -- so with snd_pitched off we leave randomised sounds at NORM_PITCH but
	// still honour an explicit request. (Historically the random value was always computed here and
	// the OpenAL backend discarded it when snd_pitched was off; that gate now lives here instead.)
	if (pitch_override >= 0)
	{
		pitch = pitch_override;
	}
	else if (snd_pitched && sfx->PitchMask != 0)
	{
		// [rc4l] uzdoom@3ea49a66d: pitch variation draws from its OWN stream, not the shared
		// M_Random the simulation also uses. Whether and when a sound plays depends on
		// real-time audio channel availability, so drawing from a sim stream let audio timing
		// perturb gameplay RNG -- proven here: an identical scenario replayed differently with
		// sound on and identically with -nosound. Upstream walled this off for the same reason
		// (their FCRandom is explicitly the client-side, non-synced class).
		pitch = NORM_PITCH - (pr_soundpitch() & sfx->PitchMask) + (pr_soundpitch() & sfx->PitchMask);
	}
	else
	{
		pitch = NORM_PITCH;
	}

	if (chanflags & CHAN_EVICTED)
	{
		chan = NULL;
	}
	else if (deferred)
	{
		// [rc4l] features/handoff: the channel with no voice yet, which counts as playing for the rest of the tic as a started one would.
		chan = (FSoundChan*)S_GetChannel(NULL);
		chan->StartTime.AsOne = 0;
		chanflags |= CHAN_EVICTED | CHAN_QUEUED;
		DeferredStarts.push_back(chan);
	}
	else 
	{
		int startflags = 0;
		if (chanflags & CHAN_LOOP) startflags |= SNDF_LOOP;
		if (chanflags & CHAN_AREA) startflags |= SNDF_AREA;
		if (chanflags & (CHAN_UI|CHAN_NOPAUSE)) startflags |= SNDF_NOPAUSE;
		if (chanflags & CHAN_UI) startflags |= SNDF_NOREVERB;

		if (attenuation > 0)
		{
			SoundListener listener;
			S_SetListener(listener, players[consoleplayer].camera);
			if (S_NeverHeard(sfx, chanflags, rolloff, attenuation, pitch, pos, vel, listener)) return NULL;
			chan = (FSoundChan*)GSnd->StartSound3D (sfx->data, &listener, volume, rolloff, attenuation, pitch, basepriority, pos, vel, channel, startflags, NULL, startTime);
		}
		else
		{
			chan = (FSoundChan*)GSnd->StartSound (sfx->data, volume, pitch, startflags, NULL, startTime);
		}
	}
	if (chan == NULL && (chanflags & CHAN_LOOP))
	{
		chan = (FSoundChan*)S_GetChannel(NULL);
		GSnd->MarkStartTime(chan);
		chanflags |= CHAN_EVICTED;
	}
	if (attenuation > 0)
	{
		chanflags |= CHAN_IS3D | CHAN_JUSTSTARTED;
	}
	else
	{
		chanflags |= CHAN_LISTENERZ | CHAN_JUSTSTARTED;
	}
	if (chan != NULL)
	{
		chan->SoundID = sound_id;
		chan->OrgID = FSoundID(org_id);
		chan->EntChannel = channel;
		chan->Volume = volume;
		chan->ChanFlags |= chanflags;
		chan->NearLimit = near_limit;
		chan->LimitRange = limit_range;
		chan->Pitch = pitch;
		// [Doruk-Aksoy] A start still waiting for its voice (a tic's, or a loop with none free) takes startTime when it gets one.
		if (chan->SysChannel == NULL) chan->StartOffset = startTime;
		chan->Priority = basepriority;
		chan->DistanceScale = attenuation;
		// [rc4l] Kept for a later start, since a channel started without the device (a tic on the game thread's, or a loop with no voice) has no rolloff of the device's, and S_RestartSound played every positional sound with none, silent.
		chan->Rolloff = *rolloff;
		chan->SourceType = type;
		switch (type)
		{
		case SOURCE_Actor:		chan->Actor = actor; NoteChannelActor (actor);	break;
		case SOURCE_Sector:		chan->Sector = sec;		break;
		case SOURCE_Polyobj:	chan->Poly = poly;		break;
		case SOURCE_Unattached:	chan->Point[0] = pt->X; chan->Point[1] = pt->Y; chan->Point[2] = pt->Z;	break;
		default:										break;
		}
		IndexChannel (chan);
		++g_soundStarts;	// [Kaori-Chani] features/net-snapshot: S_SoundStarts
	}
	return chan;
}

// [Kaori-Chani] features/net-snapshot: a start deferred by CHAN_QUEUED has its channel and so
// counts here; one S_NeverHeard refuses returns before this and does not.
unsigned int S_SoundStarts ()
{
	return g_soundStarts;
}

//==========================================================================
//
// S_RestartSound
//
// Attempts to restart looping sounds that were evicted from their channels.
//
//==========================================================================

void S_RestartSound(FSoundChan *chan)
{
	ZX_SEAM_UNTIMED("sound/channels", GameData);   // [rc4l] features/handoff: the channels are game data, a tic's or the handoff's
	assert(chan->ChanFlags & CHAN_EVICTED);

	FSoundChan *ochan;
	sfxinfo_t *sfx = &S_sfx[chan->SoundID];

	// If this is a singular sound, don't play it if it's already playing.
	// [Doruk-Aksoy] Not counting chan itself, which a tic on the game thread queued and so is linked before it plays.
	if (ComputeIsSingular(sfx->bSingular, chan->ChanFlags) && S_CheckSingular(chan->SoundID, chan))
		return;

	sfx = S_LoadSound(sfx);

	// The empty sound never plays.
	if (sfx->lumpnum == sfx_empty)
	{
		return;
	}

	int oldflags = chan->ChanFlags;

	int startflags = 0;
	if (chan->ChanFlags & CHAN_LOOP) startflags |= SNDF_LOOP;
	if (chan->ChanFlags & CHAN_AREA) startflags |= SNDF_AREA;
	if (chan->ChanFlags & (CHAN_UI|CHAN_NOPAUSE)) startflags |= SNDF_NOPAUSE;
	if (chan->ChanFlags & CHAN_ABSTIME) startflags |= SNDF_ABSTIME;

	if (chan->ChanFlags & CHAN_IS3D)
	{
		FVector3 pos, vel;

		CalcPosVel(chan, &pos, &vel);

		SoundListener listener;
		S_SetListener(listener, players[consoleplayer].camera);
		if (S_NeverHeard(sfx, chan->ChanFlags, &chan->Rolloff, chan->DistanceScale, chan->Pitch, pos, vel, listener))
		{
			return;
		}

		// If this sound doesn't like playing near itself, don't play it if
		// that's what would happen.
		if (chan->NearLimit > 0 && S_CheckSoundLimit(&S_sfx[chan->SoundID], pos, chan->NearLimit, chan->LimitRange, NULL, 0))
		{
			return;
		}

		chan->ChanFlags &= ~(CHAN_EVICTED|CHAN_ABSTIME);
		ochan = (FSoundChan*)GSnd->StartSound3D(sfx->data, &listener, chan->Volume, &chan->Rolloff, chan->DistanceScale, chan->Pitch,
			chan->Priority, pos, vel, chan->EntChannel, startflags, chan, chan->StartOffset);
	}
	else
	{
		chan->ChanFlags &= ~(CHAN_EVICTED|CHAN_ABSTIME);
		ochan = (FSoundChan*)GSnd->StartSound(sfx->data, chan->Volume, chan->Pitch, startflags, chan, chan->StartOffset);
	}
	assert(ochan == NULL || ochan == chan);
	// [Doruk-Aksoy] Only the first start takes A_StartSound's startTime; a later restart of an evicted sound begins it again as any other's does.
	if (ochan != NULL)
		chan->StartOffset = 0.f;
	if (ochan == NULL)
	{
		chan->ChanFlags = oldflags;
	}
}

//==========================================================================
//
// S_Sound - Unpositioned version
//
//==========================================================================

void S_Sound (int channel, FSoundID sound_id, float volume, float attenuation, bool bSoundOnClient, int pitch, float startTime) // [EP] Added bSoundOnClient. [rc4l] explicit pitch.
{
	// [Doruk-Aksoy] uzdoom@b7e1a35e6f: a local sound's CHAN_NOSTOP weighs the sounds with no source, as UZDoom's S_PlaySoundPitch does.
	if (!ComputeNoStopBlocks(channel, (channel & CHAN_NOSTOP) && S_IsUnpositionedPlayingSomething(channel & 7, sound_id)))
		S_StartSound (NULL, NULL, NULL, NULL, channel, sound_id, volume, attenuation, NULL, pitch, startTime);

	// [EP] If we're the server, tell the clients to make a sound.
	// [Kaori-Chani] features/net-snapshot: not one no client can play.
	if ( bSoundOnClient && ( NETWORK_GetState( ) == NETSTATE_SERVER )
		&& ( zx::netsnapshot::SoundUnplayable( static_cast<int>( sound_id ), volume ) == false ) )
		SERVERCOMMANDS_Sound( channel, S_GetName( sound_id ), volume, attenuation, MAXPLAYERS, 0, pitch, startTime );
}

//==========================================================================
//
// S_Sound - An actor is source
//
//==========================================================================

void S_Sound (AActor *ent, int channel, FSoundID sound_id, float volume, float attenuation, bool bSoundOnClient, int pitch, float startTime) // [EP] Added bSoundOnClient. [rc4l] explicit pitch.
{
	if (ent == NULL || ent->Sector->Flags & SECF_SILENT)
		return;

	// [Kaori-Chani] features/net-snapshot: the server sends this entity's sounds, so playing it
	// here as well would double it.
	// [MGOOOOOO] features/net-replication: so it does the sounds of another player's own states.
	if ( zx::netsnapshot::GhostSoundHandled( ent ) || zx::netreplication::StateSoundScope::Mutes( ent ))
		return;

	// [Doruk-Aksoy] uzdoom@e82565373f: CHAN_NOSTOP, which clients decide for themselves online, since only they hold the sounds.
	const bool noStop = (channel & CHAN_NOSTOP) != 0;
	// [Kaori-Chani] features/net-snapshot: a client plays an AmbientSound's own sound from the
	// server with the min and max distances its args select, as the ambient's own Tick would.
	float minDist, maxDist;
	const bool bMinMax = zx::net::InClientMode( )
		&& S_AmbientMinMax( ent, sound_id, minDist, maxDist );
	if (!ComputeNoStopBlocks(channel, noStop && S_IsActorPlayingSomething(ent, channel & 7, ComputeNoStopSound(channel, sound_id))))
	{
		if ( bMinMax )
			S_SoundMinMaxDist( ent, channel, sound_id, volume, minDist, maxDist );
		else
			S_StartSound (ent, NULL, NULL, NULL, channel, sound_id, volume, attenuation, NULL,
				pitch, startTime);
	}

	// [Kaori-Chani] A server's one-shot drops its slot's loop from the record as it does on each
	// client, before the send, which asks whether it cut one.
	if ( zx::net::IsServer( )
		&& ComputeOneShotReported( channel, static_cast<int>( sound_id ), volume ))
		SERVER_UpdateLoopingChannels( ent, channel, sound_id, volume, attenuation, true, pitch );

	// [EP] If we're the server, tell the clients to make a sound.
	// [rc4l] Forward the explicit pitch so the client plays it at the same pitch.
	// [Kaori-Chani] features/net-snapshot: the choke point for every actor sound, flagged or not,
	// since a mirror runs no actions; true when it has taken the send.
	// [Doruk-Aksoy] A networked sound started partway in goes as its own command, in snapshot mode too, since neither SoundActor nor a sound event carries a start time.
	const bool bAtOffset = ( startTime > 0.f ) && ( ent->NetID != 0 );
	if (( NETWORK_GetState( ) == NETSTATE_SERVER )
		&& ( zx::netsnapshot::SoundUnplayable( static_cast<int>( sound_id ), volume ) == false ))
	{
		if ( bAtOffset )
		{
			if ( bSoundOnClient )
				zx::netreplication::SendSoundAt( ent, channel, sound_id, volume, attenuation, pitch, startTime, noStop );
		}
		else if ( zx::netsnapshot::BroadcastActorSound( ent, channel, static_cast<int>( sound_id ),
			volume, attenuation, bSoundOnClient, noStop, pitch ) == false )
		{
			if ( bSoundOnClient )
				SERVERCOMMANDS_SoundActor( ent, channel, S_GetName( sound_id ), volume, attenuation, MAXPLAYERS, 0, noStop, pitch );
			else
				zx::netreplication::StateSoundScope::Played( ent, channel, sound_id, volume, attenuation, pitch, noStop );
		}
	}
}

//==========================================================================
//
// S_SoundMinMaxDist - An actor is source
//
// Attenuation is specified as min and max distances, rather than a scalar.
//
//==========================================================================

void S_SoundMinMaxDist(AActor *ent, int channel, FSoundID sound_id, float volume, float mindist, float maxdist)
{
	if (ent == NULL || ent->Sector->Flags & SECF_SILENT)
		return;

	FRolloffInfo rolloff;

	rolloff.RolloffType = ROLLOFF_Linear;
	rolloff.MinDistance = mindist;
	rolloff.MaxDistance = maxdist;
	S_StartSound(ent, NULL, NULL, NULL, channel, sound_id, volume, 1, &rolloff);

	// [Kaori-Chani] features/net-snapshot: sent as S_Sound's are from level 2, where no client's
	// copy ticks, culled past the max distance; below it each client's own copy plays it.
	if ( zx::net::IsServer( )
		&& ( zx::netsnapshot::SoundUnplayable( static_cast<int>( sound_id ), volume ) == false ))
		zx::netsnapshot::BroadcastActorSound( ent, channel, static_cast<int>( sound_id ), volume,
			1.f, false, false, -1, maxdist );
}

//==========================================================================
//
// S_Sound - A polyobject is source
//
//==========================================================================

void S_Sound (const FPolyObj *poly, int channel, FSoundID sound_id, float volume, float attenuation)
{
	S_StartSound (NULL, NULL, poly, NULL, channel, sound_id, volume, attenuation);
}

//==========================================================================
//
// S_Sound - A point is source
//
//==========================================================================

void S_Sound (fixed_t x, fixed_t y, fixed_t z, int channel, FSoundID sound_id, float volume, float attenuation, bool bSoundOnClient, int pitch) // [RK] Added bSoundOnClient. [rc4l] explicit pitch.
{
	FVector3 pt(FIXED2FLOAT(x), FIXED2FLOAT(z), FIXED2FLOAT(y));
	S_StartSound (NULL, NULL, NULL, &pt, channel, sound_id, volume, attenuation, NULL, pitch);

	// [RK] Instruct the clients to play the sound.
	// [Kaori-Chani] features/net-snapshot: as the channel form's.
	if (bSoundOnClient && (NETWORK_GetState() == NETSTATE_SERVER)
		&& (zx::netsnapshot::SoundUnplayable(static_cast<int>(sound_id), volume) == false))
		SERVERCOMMANDS_SoundPoint((LONG)(x),(LONG)( y),(LONG)( z), channel, S_GetName(sound_id), volume, attenuation, MAXPLAYERS, 0, pitch);
}

//==========================================================================
//
// S_Sound - An entire sector is source
//
//==========================================================================

void S_Sound (const sector_t *sec, int channel, FSoundID sfxid, float volume, float attenuation, int pitch)
{
	S_StartSound (NULL, sec, NULL, NULL, channel, sfxid, volume, attenuation, NULL, pitch);
}

//==========================================================================
//
// S_LoadSound
//
// Returns a pointer to the sfxinfo with the actual sound data.
//
//==========================================================================

sfxinfo_t *S_LoadSound(sfxinfo_t *sfx)
{
	if (GSnd->IsNull()) return sfx;

	while (!sfx->data.isValid())
	{
		unsigned int i;

		// If the sound doesn't exist, replace it with the empty sound.
		if (sfx->lumpnum == -1)
		{
			sfx->lumpnum = sfx_empty;
		}
		
		// See if there is another sound already initialized with this lump. If so,
		// then set this one up as a link, and don't load the sound again.
		for (i = 0; i < S_sfx.Size(); i++)
		{
			if (S_sfx[i].data.isValid() && S_sfx[i].link == sfxinfo_t::NO_LINK && S_sfx[i].lumpnum == sfx->lumpnum)
			{
				DPrintf ("Linked %s to %s (%d)\n", sfx->name.GetChars(), S_sfx[i].name.GetChars(), i);
				sfx->link = i;
				// This is necessary to avoid using the rolloff settings of the linked sound if its
				// settings are different.
				if (sfx->Rolloff.MinDistance == 0) sfx->Rolloff = S_Rolloff;
				return &S_sfx[i];
			}
		}

		DPrintf("Loading sound \"%s\" (%td)\n", sfx->name.GetChars(), sfx - &S_sfx[0]);

		int size = Wads.LumpLength(sfx->lumpnum);
		if (size > 0)
		{
			// [rc4l] uzdoom@6e6454572: sfxstart and sfxdata were the same pointer until the DMX
			// branch below advances one of them past the 8-byte header, so only that branch needs a
			// second name. `len` is the DMX length field specifically -- calling it that stops it
			// being mistaken for the lump size, which is the bug the next two commits fix.
			BYTE *sfxstart;
			// [Doruk-Aksoy] The level precache's read of this lump when it has one.
			std::vector<BYTE> file;
			if (!S_TakePrecachedBytes(sfx->lumpnum, file))
			{
				file.resize(size);
				Wads.OpenLumpNum(sfx->lumpnum).Read(file.data(), size);
			}
			BYTE *sfxdata = file.data();
			sfxstart = sfxdata;
			// [Doruk-Aksoy] Told apart by the helper the level's precache also asks, so it decodes ahead only what reaches the decoder here.
			const zx::sound::SoundLumpKind kind = zx::sound::ComputeSoundLumpKind(sfxdata, size, sfx->bLoadRAW);

			// If the sound is voc, use the custom loader.
			// [rc4l] uzdoom@d55dfcdb1: size, not len. A Creative Voice File has no DMX length field,
			// so `len` here was four bytes of VOC header text read as an integer.
			if (kind == zx::sound::SoundLumpKind::Voc)
			{
				sfx->data = GSnd->LoadSoundVoc(sfxdata, size);
			}
			// If the sound is raw, just load it as such.
			// Otherwise, try the sound as DMX format.
			// If that fails, let FMOD try and figure it out.
			else if (kind == zx::sound::SoundLumpKind::Raw)
			{
				int frequency;
				SDWORD dmxlen;

				if (sfx->bLoadRAW)
				{
					dmxlen = size;
					frequency = sfx->RawRate;
				}
				else
				{
					dmxlen = LittleLong(((SDWORD *)sfxdata)[1]);
					frequency = LittleShort(((WORD *)sfxdata)[1]);
					if (frequency == 0)
					{
						frequency = 11025;
					}
					sfxstart = sfxdata + 8;
				}
				sfx->data = GSnd->LoadSoundRaw(sfxstart, dmxlen, frequency, 1, 8, sfx->LoopStart);
			}
			else
			{
				// [rc4l] uzdoom@a630c47e6: `size` already is Wads.LumpLength(sfx->lumpnum).
				// [Doruk-Aksoy] Made from the level precache's decode of this lump when it has one.
				sfx->data = S_LoadPredecoded(sfx->lumpnum, sfxdata, size);
			}
		}

		if (!sfx->data.isValid())
		{
			if (sfx->lumpnum != sfx_empty)
			{
				sfx->lumpnum = sfx_empty;
				continue;
			}
		}
		break;
	}
	return sfx;
}

//==========================================================================
//
// S_CheckSingular
//
// Returns true if a copy of this sound is already playing.
//
//==========================================================================

bool S_CheckSingular(int sound_id, const FSoundChan *starting)
{
	for (FSoundChan *chan = Channels; chan != NULL; chan = chan->NextChan)
	{
		if (ComputeSingularBlocks(chan->OrgID, sound_id, chan == starting, chan->ChanFlags))
		{
			return true;
		}
	}
	return false;
}

//==========================================================================
//
// S_CheckSoundLimit
//
// Limits the number of nearby copies of a sound that can play near
// each other. If there are NearLimit instances of this sound already
// playing within sqrt(limit_range) (typically 256 units) of the new sound, the
// new sound will not start.
//
// If an actor is specified, and it is already playing the same sound on
// the same channel, this sound will not be limited. In this case, we're
// restarting an already playing sound, so there's no need to limit it.
//
// Returns true if the sound should not play.
//
//==========================================================================

bool S_CheckSoundLimit(sfxinfo_t *sfx, const FVector3 &pos, int near_limit, float limit_range,
	AActor *actor, int channel, bool countQueued)
{
	int count = 0;

	// [Doruk-Aksoy] Only this sound's channels, in the channel list's order, so the walk ends where the whole list's would.
	for (ZxIndexLink *link = ComputeIndexFirst(SoundChannels, int(sfx - &S_sfx[0])); link != NULL && count < near_limit; link = link->next)
	{
		FSoundChan *chan = static_cast<FSoundChan *>(link->owner);
		if (ComputeCountsTowardLimit(chan->ChanFlags, countQueued))
		{
			FVector3 chanorigin;

			if (actor != NULL && chan->EntChannel == channel &&
				chan->SourceType == SOURCE_Actor && chan->Actor == actor)
			{ // We are restarting a playing sound. Always let it play.
				return false;
			}

			CalcPosVel(chan, &chanorigin, NULL);
			if ((chanorigin - pos).LengthSquared() <= limit_range)
			{
				count++;
			}
		}
	}
	return count >= near_limit;
}

//==========================================================================
//
// [BB] S_StopSoundID
//
//==========================================================================

void S_StopSoundID (int sound_id, int channel)
{
	ZX_SEAM_UNTIMED("sound/channels", GameData);   // [rc4l] features/handoff: the channels are game data, a tic's or the handoff's
	for (FSoundChan *chan = Channels; chan != NULL; chan = chan->NextChan)
	{
		if ( (chan->SoundID == sound_id) && (chan->EntChannel == channel) )
		{
			S_StopChannel(chan);
		}
	}
}

//==========================================================================
//
// S_StopSound
//
// Stops an unpositioned sound from playing on a specific channel.
//
//==========================================================================

void S_StopSound (int channel)
{
	ZX_SEAM_UNTIMED("sound/channels", GameData);   // [rc4l] features/handoff: the channels are game data, a tic's or the handoff's
	FSoundChan *chan = Channels;
	while (chan != NULL)
	{
		FSoundChan *next = chan->NextChan;
		if (chan->SourceType == SOURCE_None &&
			(chan->EntChannel == channel || (i_compatflags & COMPATF_MAGICSILENCE)))
		{
			S_StopChannel(chan);
		}
		chan = next;
	}
}

// [MGOOOOOO] The stop itself, of an actor's sounds on a channel or of only those the server told this client to start.
static void S_StopActorChannel (AActor *actor, int channel, bool toldOnly)
{
	ForActorChannels(actor, [channel, toldOnly](FSoundChan *chan)
	{
		if (ComputeStopEnds(channel, (i_compatflags & COMPATF_MAGICSILENCE) != 0, toldOnly, chan->EntChannel, chan->ChanFlags)) S_StopChannel(chan);
		return false;
	});
}

//==========================================================================
//
// S_StopSound
//
// Stops a sound from a single actor from playing on a specific channel.
//
//==========================================================================

void S_StopSound (AActor *actor, int channel)
{
	// [Kaori-Chani] features/net-snapshot: a player's stop goes out under the gate, and another
	// actor's once its sounds go as events, since a mirror runs no states and no Deactivate.
	zx::netsnapshot::SendActorStopSound( actor, channel );
	// [Kaori-Chani] And any stop leaves the looping record, so a joiner is not sent the loop.
	if ( zx::net::IsServer( ))
		SERVER_UpdateLoopingChannels( actor, channel, 0, 0, 0, true );

	ZX_SEAM_UNTIMED("sound/channels", GameData);   // [rc4l] features/handoff: the channels are game data, a tic's or the handoff's
	zx::netclient::NoteOwnStop(actor, channel);
	S_StopActorChannel(actor, channel, false);
}

//==========================================================================
//
// [MGOOOOOO] S_StopToldSound
//
// A stop as the server tells it: where this client's own copy of the player ran it already, what
// began here since plays on, as the shot that follows a weapon's A_StopSound.
//
//==========================================================================

void S_StopToldSound (AActor *actor, int channel)
{
	ZX_SEAM_UNTIMED("sound/channels", GameData);   // [rc4l] features/handoff: the channels are game data, a tic's or the handoff's
	S_StopActorChannel(actor, channel, zx::netclient::TakeOwnStop(actor, channel));
}

//==========================================================================
//
// S_StopSound
//
// Stops a sound from a single sector from playing on a specific channel.
//
//==========================================================================

void S_StopSound (const sector_t *sec, int channel)
{
	ZX_SEAM_UNTIMED("sound/channels", GameData);   // [rc4l] features/handoff: the channels are game data, a tic's or the handoff's
	FSoundChan *chan = Channels;
	while (chan != NULL)
	{
		FSoundChan *next = chan->NextChan;
		if (chan->SourceType == SOURCE_Sector &&
			chan->Sector == sec &&
			(chan->EntChannel == channel || (i_compatflags & COMPATF_MAGICSILENCE)))
		{
			S_StopChannel(chan);
		}
		chan = next;
	}
}

//==========================================================================
//
// S_StopSound
//
// Stops a sound from a single polyobject from playing on a specific channel.
//
//==========================================================================

void S_StopSound (const FPolyObj *poly, int channel)
{
	ZX_SEAM_UNTIMED("sound/channels", GameData);   // [rc4l] features/handoff: the channels are game data, a tic's or the handoff's
	FSoundChan *chan = Channels;
	while (chan != NULL)
	{
		FSoundChan *next = chan->NextChan;
		if (chan->SourceType == SOURCE_Polyobj &&
			chan->Poly == poly &&
			(chan->EntChannel == channel || (i_compatflags & COMPATF_MAGICSILENCE)))
		{
			S_StopChannel(chan);
		}
		chan = next;
	}
}

//==========================================================================
//
// S_StopAllChannels
//
//==========================================================================

void S_StopAllChannels ()
{
	ZX_SEAM_UNTIMED("sound/channels", GameData);   // [rc4l] features/handoff: the channels are game data, a tic's or the handoff's
	SN_StopAllSequences();

	FSoundChan *chan = Channels;
	while (chan != NULL)
	{
		FSoundChan *next = chan->NextChan;
		S_StopChannel(chan);
		chan = next;
	}
	if (!zx::handoff::Deferring()) GSnd->UpdateSounds();   // [rc4l] features/handoff: the device is the handoff's
}

//==========================================================================
//
// [BB] S_StopAllSoundsFromActor
//
//==========================================================================

void S_StopAllSoundsFromActor (AActor *ent)
{
	ZX_SEAM_UNTIMED("sound/channels", GameData);   // [rc4l] features/handoff: the channels are game data, a tic's or the handoff's
	// [AK] The server doesn't play sounds.
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		return;
	ForActorChannels(ent, [](FSoundChan *chan) { S_StopChannel(chan); return false; });
}

//==========================================================================
//
// [AK] S_StopAllUnattachedSounds
//
// Stops all positioned or unattached sounds that are still playing.
//==========================================================================

void S_StopAllUnattachedSounds ()
{
	ZX_SEAM_UNTIMED("sound/channels", GameData);   // [rc4l] features/handoff: the channels are game data, a tic's or the handoff's
	FSoundChan *chan = Channels;
	while (chan != NULL)
	{
		FSoundChan *next = chan->NextChan;
		if ((chan->SourceType == SOURCE_None) || (chan->SourceType == SOURCE_Unattached))
		{
			// [AK] We should ignore any UI sounds. This prevents the announcer's "fight!"
			// sound from not playing at the start of a round.
			if ((chan->ChanFlags & CHAN_UI) == false)
			{
				S_StopChannel(chan);
			}
		}

		chan = next;
	}
}

//==========================================================================
//
// S_RelinkSound
//
// Moves all the sounds from one thing to another. If the destination is
// NULL, then the sound becomes a positioned sound.
//==========================================================================

void S_RelinkSound (AActor *from, AActor *to)
{
	ZX_SEAM_UNTIMED("sound/channels", GameData);   // [rc4l] features/handoff: the channels are game data, a tic's or the handoff's
	if (from == NULL)
		return;

	ForActorChannels(from, [from, to](FSoundChan *chan)
	{
		if (to != NULL)
		{
			UnindexActor(chan);
			chan->Actor = to;
			IndexChannel(chan);
			NoteChannelActor (to);
		}
		// [rc4l] uzdoom@ef5707d73: compat_soundcutoff stops the sound instead of orphaning it.
		// [Doruk-Aksoy] The effective flags, so a map's MAPINFO compat_soundcutoff counts as UZDoom's does.
		else if (!(chan->ChanFlags & CHAN_LOOP) && !(i_compatflags2 & COMPATF2_SOUNDCUTOFF))
		{
			UnindexActor(chan);
			chan->Actor = NULL;
			chan->SourceType = SOURCE_Unattached;
			chan->Point[0] = FIXED2FLOAT(from->x);
			chan->Point[1] = FIXED2FLOAT(from->z);
			chan->Point[2] = FIXED2FLOAT(from->y);
		}
		else
		{
			S_StopChannel(chan);
		}
		return false;
	});
}


//==========================================================================
//
// S_IsChannelUsed
//
// [Kaori-Chani] Whether this actor has a sound on the channel already, over its own
// channels rather than every one, noting in `seen` each channel of its that we passed.
//==========================================================================

static bool S_IsChannelUsed (AActor *actor, int channel, int *seen)
{
	if (*seen & (1 << channel))
	{
		return true;
	}

	bool used = false;
	ForActorChannels(actor, [channel, seen, &used](FSoundChan *chan)
	{
		*seen |= 1 << chan->EntChannel;
		if (chan->EntChannel == channel)
		{
			used = true;
			return true;
		}
		return false;
	});
	return used;
}

//==========================================================================
//
// S_IsPointSoundChannel
//
// [Kaori-Chani] Whether this channel is the free-standing sound that was
// started at exactly this point, on this channel, from this sound.
//==========================================================================

static bool S_IsPointSoundChannel (const FSoundChan *chan, const FVector3 &pt, int channel,
	int sound_id)
{
	return chan->SourceType == SOURCE_Unattached && chan->OrgID == sound_id &&
		chan->EntChannel == channel && chan->Point[0] == pt.X && chan->Point[1] == pt.Y &&
		chan->Point[2] == pt.Z;
}

//==========================================================================
//
// S_AttachPointSound
//
// [Kaori-Chani] features/net-snapshot: moves a free-standing S_Sound onto an actor that
// arrived after it -- 1 moved, -1 that channel was busy, 0 no such point sound playing.
//==========================================================================

int S_AttachPointSound (fixed_t x, fixed_t y, fixed_t z, int channel, int sound_id, AActor *actor)
{
	// [rc4l] features/handoff: the channels are game data, a tic's or the handoff's.
	ZX_SEAM_UNTIMED("sound/channels", GameData);
	// [Kaori-Chani] y and z swapped, as every other reader of Point[] here has them.
	const FVector3 pt(FIXED2FLOAT(x), FIXED2FLOAT(z), FIXED2FLOAT(y));
	channel &= 7;
	for (FSoundChan *chan = Channels; chan != NULL; chan = chan->NextChan)
	{
		if (!S_IsPointSoundChannel(chan, pt, channel, sound_id))
		{
			continue;
		}
		if (actor == NULL)
		{
			return 1;
		}
		int seen = 0;
		if (S_IsChannelUsed(actor, channel, &seen))
		{
			return -1;
		}
		// [Kaori-Chani] Listed under the actor and the actor marked, which S_RelinkSound does for
		// the same move: an unlisted channel is one this tree's per-actor walks never visit.
		chan->Actor = actor;
		chan->SourceType = SOURCE_Actor;
		IndexChannel(chan);
		NoteChannelActor(actor);
		return 1;
	}
	return 0;
}


//==========================================================================
//
// S_ChangeSoundVolume
//
//==========================================================================

bool S_ChangeSoundVolume(AActor *actor, int channel, float volume)
{
	ZX_SEAM_UNTIMED("sound/channels", GameData);   // [rc4l] features/handoff: the channels are game data, a tic's or the handoff's
	bool changed = false;
	for (FSoundChan *chan = Channels; chan != NULL; chan = chan->NextChan)
	{
		// [Doruk-Aksoy] uzdoom@e82565373f: every sound on the channel, as overlapping ones share it.
		if (chan->SourceType == SOURCE_Actor &&
			chan->Actor == actor &&
			(chan->EntChannel == channel || channel == -1 || (i_compatflags & COMPATF_MAGICSILENCE)))
		{
			// [Doruk-Aksoy] The backend no longer caps a source at 1, so each sound's own limit applies here.
			const float chanVolume = ComputeSoundVolume(volume, 1.f, S_sfx[chan->OrgID].bAllowAmplify);
			// [rc4l] features/handoff: a tic on its own thread sets the voice's volume in the handoff.
			if (zx::handoff::Deferring ()) DeferredVolumes.push_back(std::make_pair(chan, chanVolume));
			else GSnd->ChannelVolume(chan, chanVolume);
			chan->Volume = chanVolume;
			changed = true;
		}
	}
	return changed;
}

//==========================================================================
//
// S_ChangeSoundPitch
//
// [Doruk-Aksoy] uzdoom@15eabfd055: every sound the actor plays on that one channel takes the pitch (128 normal).
//
//==========================================================================

bool S_ChangeSoundPitch(AActor *actor, int channel, int pitch)
{
	ZX_SEAM_UNTIMED("sound/channels", GameData);   // [Doruk-Aksoy] features/handoff: the channels are game data, a tic's or the handoff's
	bool changed = false;
	for (FSoundChan *chan = Channels; chan != NULL; chan = chan->NextChan)
	{
		if (chan->SourceType == SOURCE_Actor && chan->Actor == actor && chan->EntChannel == channel)
		{
			if (zx::handoff::Deferring ()) DeferredPitches.push_back(std::make_pair(chan, pitch));
			else GSnd->ChannelPitch(chan, pitch);
			chan->Pitch = pitch;
			changed = true;
		}
	}
	return changed;
}

//==========================================================================
//
// S_GetSoundPlayingInfo
//
// Is a sound being played by a specific emitter?
//==========================================================================

bool S_GetSoundPlayingInfo (const AActor *actor, int sound_id)
{
	ZX_SEAM_UNTIMED("sound/channels", GameData);   // [rc4l] features/handoff: the channels are game data, a tic's or the handoff's
	bool found = false;
	if (sound_id > 0) ForActorChannels(actor, [&](FSoundChan *chan) { return found = (chan->OrgID == sound_id); });
	return found;
}

bool S_GetSoundPlayingInfo (const sector_t *sec, int sound_id)
{
	ZX_SEAM_UNTIMED("sound/channels", GameData);   // [rc4l] features/handoff: the channels are game data, a tic's or the handoff's
	if (sound_id > 0)
	{
		for (FSoundChan *chan = Channels; chan != NULL; chan = chan->NextChan)
		{
			if (chan->OrgID == sound_id &&
				chan->SourceType == SOURCE_Sector &&
				chan->Sector == sec)
			{
				return true;
			}
		}
	}
	return false;
}

bool S_GetSoundPlayingInfo (const FPolyObj *poly, int sound_id)
{
	ZX_SEAM_UNTIMED("sound/channels", GameData);   // [rc4l] features/handoff: the channels are game data, a tic's or the handoff's
	if (sound_id > 0)
	{
		for (FSoundChan *chan = Channels; chan != NULL; chan = chan->NextChan)
		{
			if (chan->OrgID == sound_id &&
				chan->SourceType == SOURCE_Polyobj &&
				chan->Poly == poly)
			{
				return true;
			}
		}
	}
	return false;
}

//==========================================================================
//
// S_IsActorPlayingSomething
//
//==========================================================================

bool S_IsActorPlayingSomething (AActor *actor, int channel, int sound_id)
{
	ZX_SEAM_UNTIMED("sound/channels", GameData);   // [rc4l] features/handoff: the channels are game data, a tic's or the handoff's
	if (i_compatflags & COMPATF_MAGICSILENCE)
	{
		channel = 0;
	}

	// [MGOOOOOO] A server plays nothing itself, so the loops it told its clients of answer, or one asked about each tic would start over each time.
	if ( zx::net::IsServer( ))
		return SERVER_ActorLoops( actor, channel, sound_id );

	// [Doruk-Aksoy] Every sound is weighed, as overlapping ones share a channel and the first found need not be the one asked about.
	bool found = false;
	ForActorChannels(actor, [&](FSoundChan *chan)
	{
		return found = ComputeChannelPlays(channel, sound_id, chan->EntChannel, chan->OrgID);
	});
	return found;
}

//==========================================================================
//
// [Doruk-Aksoy] S_IsUnpositionedPlayingSomething: whether a sound with no source plays sound_id (0 any) on channel (0 any).
//
//==========================================================================

bool S_IsUnpositionedPlayingSomething (int channel, int sound_id)
{
	ZX_SEAM_UNTIMED("sound/channels", GameData);   // [Doruk-Aksoy] features/handoff: the channels are game data, a tic's or the handoff's
	for (FSoundChan *chan = Channels; chan != NULL; chan = chan->NextChan)
	{
		if (chan->SourceType == SOURCE_None && ComputeChannelPlays(channel, sound_id, chan->EntChannel, chan->OrgID))
			return true;
	}
	return false;
}

//==========================================================================
//
// S_IsAudibleAtDistance
//
// [Kaori-Chani] features/net-snapshot: whether this sound would be heard at
// all that far from the listener, asked before a sound event is sent.
//==========================================================================

// [Kaori-Chani] ROLLOFF_Log never reaches zero, so a "volume is zero" test would never cull it;
// where this floor sits is a judgement about what a player expects to hear, not arithmetic.
CVAR( Float, fua_snap_cullfloor, 0.02f, CVAR_ARCHIVE | CVAR_NOSETBYACS )

bool S_IsAudibleAtDistance( FSoundID sound_id, float attenuation, float dist )
{
	// [Kaori-Chani] Attenuation 0 is ATTN_NONE: full volume everywhere, never culled.
	if ( attenuation <= 0.f )
		return true;

	const int id = int(sound_id);
	if (( id <= 0 ) || ( static_cast<unsigned>( id ) >= S_sfx.Size( ) ))
		return true;

	// [Kaori-Chani] Follow links the way S_StartSound does, bounded in case of a cycle.
	sfxinfo_t* sfx = &S_sfx[id];
	for ( int hops = 0; ( sfx->link != sfxinfo_t::NO_LINK ) && ( hops < 8 ); ++hops )
	{
		if ( sfx->link >= S_sfx.Size( ))
			return true;
		sfx = &S_sfx[sfx->link];
	}

	attenuation *= sfx->Attenuation;
	if ( attenuation <= 0.f )
		return true;

	FRolloffInfo* rolloff = &sfx->Rolloff;
	if ( rolloff->MinDistance == 0 )
		rolloff = &S_Rolloff;

	if ( rolloff->MinDistance == 0 )
		return true;			// [Kaori-Chani] no usable curve, so assume audible

	// [Kaori-Chani] Higher attenuation means the sound falls off sooner, which is the same as
	// the listener being proportionally further away.
	const float effective = dist * attenuation;
	return ( S_GetRolloff(rolloff, effective, false) > fua_snap_cullfloor );
}

//==========================================================================
//
// S_PauseSound
//
// Stop music and sound effects, during game PAUSE.
//==========================================================================

void S_PauseSound (bool notmusic, bool notsfx)
{
	ZX_SEAM_UNTIMED("sound/channels", GameData);   // [rc4l] features/handoff: the channels are game data, a tic's or the handoff's
	// [rc4l] features/handoff: a tic on its own thread pauses the device in the handoff, as it changes the music.
	if (zx::handoff::QueuedForHandoff ({ [](intptr_t a, intptr_t b) { S_PauseSound (a != 0, b != 0); }, notmusic, notsfx })) return;
	// [BC] Server doesn't use music/sound.
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		return;

	if (!notmusic)
	{
		S_PauseMusic();
	}
	if (!notsfx)
	{
		SoundPaused = true;
		GSnd->SetSfxPaused (true, 0);
	}
}

//==========================================================================
//
// S_ResumeSound
//
// Resume music and sound effects, after game PAUSE.
//==========================================================================

void S_ResumeSound (bool notsfx)
{
	ZX_SEAM_UNTIMED("sound/channels", GameData);   // [rc4l] features/handoff: the channels are game data, a tic's or the handoff's
	// [rc4l] features/handoff: a tic on its own thread resumes the device in the handoff, as it changes the music.
	if (zx::handoff::QueuedForHandoff ({ [](intptr_t a, intptr_t) { S_ResumeSound (a != 0); }, notsfx, 0 })) return;
	// [BC] Server doesn't use music/sound.
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		return;

	S_ResumeMusic();
	if (!notsfx)
	{
		SoundPaused = false;
		GSnd->SetSfxPaused (false, 0);
	}
}

//==========================================================================
//
// S_GetSoundPaused  [rc4l] getter for the file-static flag (Q-Zandronum)
//
//==========================================================================

bool S_GetSoundPaused (void)
{
	return SoundPaused;
}

//==========================================================================
//
// S_SetSoundPaused
//
// Called with state non-zero when the app is active, zero when it isn't.
//
//==========================================================================

// [rc4l] Freezing the game and silencing it are separate questions, split in
// uzdoom@12ed24d066a819a128a54e2359fd0e2d48f641fe; the sound half is
// uzdoom@000037dbf69c2c1580f3c9bb8a9771bf18bc7ae8.
CVAR (Bool, i_soundinbackground, false, CVAR_ARCHIVE|CVAR_GLOBALCONFIG)
CVAR (Bool, i_pauseinbackground, true, CVAR_ARCHIVE|CVAR_GLOBALCONFIG)

// [rc4l] Keep the game running AND drawing while the window is in the background.
//
// Three separate things stop when a window is deactivated, and turning off any one of them on its
// own changes nothing measurable -- which is what made this confusing to chase. On Sunder MAP10,
// unfocused, the frame reads 28.6 ms with the renderer using 1.5 ms of it; focused, the same scene
// is 0.52 ms. The 27 ms in between is not work, it is the three of these:
//
//   1. The world is PAUSED. S_SetSoundPaused marks `paused` negative on deactivation, P_Ticker
//      returns early, r_NoInterpolate is left true, and TryRunTics then waits out a whole tic --
//      which is why an idle background window sits at exactly 35 fps and not some other number.
//   2. The process drops to IDLE_PRIORITY_CLASS.
//   3. The frame is never PRESENTED: Win32BackendFrameBuffer::CanUpdate refuses while inactive, so the
//      2D pass and the buffer swap are skipped and the window keeps a stale image.
//
// i_pauseinbackground already covers (1) and half of (2), and is the right switch for "keep playing
// while I alt-tab". This is the switch for "keep DRAWING", which is a different ask -- a second
// monitor, a capture card, a recording, a benchmark -- and it implies all three.
//
// It also takes effect IMMEDIATELY. i_pauseinbackground alone does not: set it while the window is
// already in the background and nothing happens, because the pause mark and the idle priority were
// latched on the way out and are only re-evaluated when the window is next activated. That cost an
// hour of measuring a cvar that was already set correctly.
CUSTOM_CVAR (Bool, fua_render_in_background, false, CVAR_ARCHIVE|CVAR_GLOBALCONFIG)
{
	if (self)
	{
		// Unlatch the background pause here rather than waiting to be activated. The mark is the
		// negative value; a positive `paused` is the player's own pause and is not ours to clear.
		if (paused < 0)
			paused = 0;
	}
	else
	{
		// Turned off: re-apply the ordinary rule for whichever state the window is actually in.
		S_SetSoundPaused (I_WindowIsActive () ? 1 : 0);
	}
	I_UpdateBackgroundPriority ();
}

// [rc4l] Upstream's `pauseext`, computed rather than stored: the commit defining it,
// uzdoom@16e0f79fd7c31ab5a3b942c2899adaa2827e7fe3, only gates the P2P transport we replaced, so the
// mark stays in `paused` as a negative value.
static bool sound_BackgroundPauseWanted( int state )
{
	// [BB] !netgame -> (NETWORK_GetState( ) == NETSTATE_SINGLE)
	// [rc4l] fua_render_in_background means the world keeps running back there, so there is nothing
	// to pause -- see the cvar's note.
	if ( fua_render_in_background )
		return false;
	return ( state == 0 ) && ( NETWORK_GetState( ) == NETSTATE_SINGLE ) && i_pauseinbackground
#ifdef _DEBUG
		&& !demoplayback
#endif
		;
}

void S_SetSoundPaused (int state)
{
	// [rc4l] A focus change while a tic runs on the game thread waits for the handoff, since it sets the game's paused.
	if (zx::handoff::QueuedBesideTic ({ [](intptr_t a, intptr_t) { S_SetSoundPaused (int (a)); }, state, 0 })) return;
	ZX_SEAM_UNTIMED("sound/channels", GameData);   // [rc4l] features/handoff: the channels are game data, a tic's or the handoff's
	const bool bBackgroundPause = sound_BackgroundPauseWanted( state );

	if ((state || i_soundinbackground) && !bBackgroundPause)
	{
		// [rc4l] `<= 0` because our mark is the negative value; a positive `paused` still fails it,
		// which is uzdoom@d789676b26da43d1a67acdaadb498c6e79e52241.
		if (paused <= 0)
		{
			S_ResumeSound(true);
			if (GSnd != NULL)
			{
				GSnd->SetInactive(SoundRenderer::INACTIVE_Active);
			}
			// [BB] !netgame -> (NETWORK_GetState( ) == NETSTATE_SINGLE)
			if ((NETWORK_GetState( ) == NETSTATE_SINGLE)
#ifdef _DEBUG
				&& !demoplayback
#endif
				)
			{
				paused = 0;
			}
		}
	}
	else
	{
		if (paused == 0)
		{
			S_PauseSound(false, true);
			if (GSnd !=  NULL)
			{
				// [rc4l] Stop the device outright only when the game is genuinely frozen, or a
				// running world bursts on return: uzdoom@16838bfa660f0ecc6a35c807166279171d730602.
				GSnd->SetInactive(bBackgroundPause && (gamestate == GS_LEVEL || gamestate == GS_TITLELEVEL) ?
					SoundRenderer::INACTIVE_Complete :
					SoundRenderer::INACTIVE_Mute);
			}
			// The mark goes last, or it would fail the guard above and skip the work it marks.
			if (bBackgroundPause)
			{
				paused = -1;
			}
		}
	}
}

//==========================================================================
//
// S_EvictAllChannels
//
// Forcibly evicts all channels so that there are none playing, but all
// information needed to restart them is retained.
//
//==========================================================================

void S_EvictAllChannels()
{
	ZX_SEAM_UNTIMED("sound/channels", GameData);   // [rc4l] features/handoff: the channels are game data, a tic's or the handoff's
	FSoundChan *chan, *next;

	for (chan = Channels; chan != NULL; chan = next)
	{
		next = chan->NextChan;

		if (!(chan->ChanFlags & CHAN_EVICTED))
		{
			chan->ChanFlags |= CHAN_EVICTED;
			if (chan->SysChannel != NULL)
			{
				if (!(chan->ChanFlags & CHAN_ABSTIME))
				{
					chan->StartTime.AsOne = GSnd ? GSnd->GetPosition(chan) : 0;
					chan->ChanFlags |= CHAN_ABSTIME;
				}
				S_StopChannel(chan);
			}
//			assert(chan->NextChan == next);
		}
	}
}

//==========================================================================
//
// S_RestoreEvictedChannel
//
// Recursive helper for S_RestoreEvictedChannels().
//
//==========================================================================

void S_RestoreEvictedChannel(FSoundChan *chan)
{
	if (chan == NULL)
	{
		return;
	}
	S_RestoreEvictedChannel(chan->NextChan);
	if (chan->ChanFlags & CHAN_EVICTED)
	{
		S_RestartSound(chan);
		if (!(chan->ChanFlags & CHAN_LOOP))
		{
			if (chan->ChanFlags & CHAN_EVICTED)
			{ // Still evicted and not looping? Forget about it.
				S_ReturnChannel(chan);
			}
			else if (!(chan->ChanFlags & CHAN_JUSTSTARTED))
			{ // Should this sound become evicted again, it's okay to forget about it.
				chan->ChanFlags |= CHAN_FORGETTABLE;
			}
		}
	}
	else if (chan->SysChannel == NULL && (chan->ChanFlags & (CHAN_FORGETTABLE | CHAN_LOOP)) == CHAN_FORGETTABLE)
	{
		S_ReturnChannel(chan);
	}
}

//==========================================================================
//
// S_RestoreEvictedChannels
//
// Restarts as many evicted channels as possible. Any channels that could
// not be started and are not looping are moved to the free pool.
//
//==========================================================================

void S_RestoreEvictedChannels()
{
	ZX_SEAM_UNTIMED("sound/channels", GameData);   // [rc4l] features/handoff: the channels are game data, a tic's or the handoff's
	// Restart channels in the same order they were originally played.
	S_RestoreEvictedChannel(Channels);
}

//==========================================================================
//
// S_UpdateSounds
//
// Updates music & sounds
//==========================================================================

void S_UpdateSounds (AActor *listenactor)
{
	ZX_SEAM_UNTIMED("sound/channels", GameData);   // [rc4l] features/handoff: the channels are game data, a tic's or the handoff's
	ZX_ZONE("audio/update");   // [rc4l] positional sounds moved for the listener
	FVector3 pos, vel;
	SoundListener listener;

	// [BC] Server doesn't use music/sound.
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		return;

	// [RH] Update music and/or playlist. IsPlaying() must be called
	// to attempt to reconnect to broken net streams and to advance the
	// playlist when the current song finishes.
	if (mus_playing.handle != NULL)
	{
		ZMusic_Update(mus_playing.handle);
		if (!ZMusic_IsPlaying(mus_playing.handle) && PlayList)
		{
			PlayList->Advance();
			S_ActivatePlayList(false);
		}
	}
	else if (S_DecodedSongEnded() && PlayList)
	{
		PlayList->Advance();
		S_ActivatePlayList(false);
	}

	// [AK] Variables that are only relevant when using the free chasecam.
	bool usingFreeChasecam = false;
	fixed_t oldAngle = 0;
	fixed_t oldPitch = 0;

	// [AK] If the free chasecam is being used by the listening actor, set
	// their angle and pitch to match that of the free chasecam.
	if ((listenactor != nullptr) && (listenactor == players[consoleplayer].camera))
	{
		usingFreeChasecam = FreeChasecam::IsBeingUsed();

		if (usingFreeChasecam)
		{
			oldAngle = fixed_t::FromUnsignedBits(listenactor->angle);
			listenactor->angle = FreeChasecam::cameraAngle;

			oldPitch = listenactor->pitch;
			listenactor->pitch = FreeChasecam::cameraPitch;
		}
	}

	// should never happen
	S_SetListener(listener, listenactor);

	// [AK] Restore the listening actor's angle and pitch if necessary.
	if (usingFreeChasecam)
	{
		listenactor->angle = (angle_t)(oldAngle);
		listenactor->pitch = oldPitch;
	}

	for (FSoundChan *chan = Channels; chan != NULL; chan = chan->NextChan)
	{
		if ((chan->ChanFlags & (CHAN_EVICTED | CHAN_IS3D)) == CHAN_IS3D)
		{
			CalcPosVel(chan, &pos, &vel);
			GSnd->UpdateSoundParams3D(&listener, chan, !!(chan->ChanFlags & CHAN_AREA), pos, vel);
		}
		chan->ChanFlags &= ~CHAN_JUSTSTARTED;
	}

	SN_UpdateActiveSequences();


	GSnd->UpdateListener(&listener);
	GSnd->UpdateSounds();

	if (level.time >= RestartEvictionsAt)
	{
		RestartEvictionsAt = 0;
		S_RestoreEvictedChannels();
	}
}

//==========================================================================
//
// Sets the internal listener structure
//
//==========================================================================

// [MGOOOOOO] Whether the last listener set heard upside down (features/reverse-gravity), which the MCP bridge reports.
static bool g_listenerUpsideDown = false;

bool S_ListenerUpsideDown()
{
	return g_listenerUpsideDown;
}

static void S_SetListener(SoundListener &listener, AActor *listenactor)
{
	if (listenactor != NULL)
	{
		listener.angle = (float)(listenactor->angle) * ((float)PI / 2147483648.f);
		listener.upsideDown = zx::reversegravity::ViewTurned(zx::reversegravity::Reversed(listenactor));
		/*
		listener.velocity.X = listenactor->velx * (TICRATE/65536.f);
		listener.velocity.Y = listenactor->velz * (TICRATE/65536.f);
		listener.velocity.Z = listenactor->vely * (TICRATE/65536.f);
		*/
		listener.velocity.Zero();
		listener.position.X = FIXED2FLOAT(listenactor->x);
		listener.position.Y = FIXED2FLOAT(listenactor->z);
		listener.position.Z = FIXED2FLOAT(listenactor->y);
		listener.underwater = listenactor->waterlevel == 3;
		assert(zones != NULL);
		listener.Environment = zones[listenactor->Sector->ZoneNumber].Environment;
		listener.valid = true;
	}
	else
	{
		listener.angle = 0;
		listener.upsideDown = false;
		listener.position.Zero();
		listener.velocity.Zero();
		listener.underwater = false;
		listener.Environment = NULL;
		listener.valid = false;
	}
	g_listenerUpsideDown = listener.upsideDown;
}



//==========================================================================
//
// S_GetRolloff
//
//==========================================================================

float S_GetRolloff(FRolloffInfo *rolloff, float distance, bool logarithmic)
{
	if (rolloff == NULL)
	{
		return 0;
	}

	if (distance <= rolloff->MinDistance)
	{
		return 1;
	}
	if (rolloff->RolloffType == ROLLOFF_Log)
	{ // Logarithmic rolloff has no max distance where it goes silent.
		return rolloff->MinDistance / (rolloff->MinDistance + rolloff->RolloffFactor * (distance - rolloff->MinDistance));
	}
	if (distance >= rolloff->MaxDistance)
	{
		return 0;
	}

	float volume = (rolloff->MaxDistance - distance) / (rolloff->MaxDistance - rolloff->MinDistance);
	if (rolloff->RolloffType == ROLLOFF_Custom && S_SoundCurve != NULL)
	{
		volume = S_SoundCurve[int(S_SoundCurveSize * (1 - volume))] / 127.f;
	}
	if (logarithmic)
	{
		if (rolloff->RolloffType == ROLLOFF_Linear)
		{
			return volume;
		}
		else
		{
			return float((powf(10.f, volume) - 1.) / 9.);
		}
	}
	else
	{
		if (rolloff->RolloffType == ROLLOFF_Linear)
		{
			return float(log10(9. * volume + 1.));
		}
		else
		{
			return volume;
		}
	}
}


//==========================================================================
//
// S_ChannelEnded (callback for sound interface code)
//
//==========================================================================

void S_ChannelEnded(FISoundChannel *ichan)
{
	ZX_SEAM_UNTIMED("sound/channels", GameData);   // [rc4l] features/handoff: the channels are game data, a tic's or the handoff's
	FSoundChan *schan = static_cast<FSoundChan*>(ichan);
	bool evicted;

	if (schan != NULL)
	{
		// If the sound was stopped with GSnd->StopSound(), then we know
		// it wasn't evicted. Otherwise, if it's looping, it must have
		// been evicted. If it's not looping, then it was evicted if it
		// didn't reach the end of its playback.
		if (schan->ChanFlags & CHAN_FORGETTABLE)
		{
			evicted = false;
		}
		else if (schan->ChanFlags & (CHAN_LOOP | CHAN_EVICTED))
		{
			evicted = true;
		}
		else
		{ 
			unsigned int pos = GSnd->GetPosition(schan);
			unsigned int len = GSnd->GetSampleLength(S_sfx[schan->SoundID].data);
			if (pos == 0)
			{
				evicted = !!(schan->ChanFlags & CHAN_JUSTSTARTED);
			}
			else
			{
				evicted = (pos < len);
			}
		}
		/*
		else
		{
			evicted = false;
		}
		*/
		if (!evicted)
		{
			S_ReturnChannel(schan);
		}
		else
		{
			schan->ChanFlags |= CHAN_EVICTED;
			schan->SysChannel = NULL;
		}
	}
}

//==========================================================================
//
// S_ChannelVirtualChanged (callback for sound interface code)
//
//==========================================================================

void S_ChannelVirtualChanged(FISoundChannel *ichan, bool is_virtual)
{
	FSoundChan *schan = static_cast<FSoundChan*>(ichan);
	if (is_virtual)
	{
		schan->ChanFlags |= CHAN_VIRTUAL;
	}
	else
	{
		schan->ChanFlags &= ~CHAN_VIRTUAL;
	}
}

//==========================================================================
//
// S_StopChannel
//
//==========================================================================

void S_StopChannel(FSoundChan *chan)
{
	ZX_SEAM_UNTIMED("sound/channels", GameData);   // [rc4l] features/handoff: the channels are game data, a tic's or the handoff's
	if (chan == NULL)
		return;

	if (chan->SysChannel != NULL)
	{
		// S_EvictAllChannels() will set the CHAN_EVICTED flag to indicate
		// that it wants to keep all the channel information around.
		if (!(chan->ChanFlags & CHAN_EVICTED))
		{
			chan->ChanFlags |= CHAN_FORGETTABLE;
			if (chan->SourceType == SOURCE_Actor)
			{
				UnindexActor(chan);
				chan->Actor = NULL;
			}
		}
		// [rc4l] features/handoff: a tic on its own thread stops the voice in the handoff, the channel already forgotten here.
		if (zx::handoff::Deferring ()) DeferredStops.push_back(chan);
		else GSnd->StopChannel(chan);
	}
	else
	{
		S_ReturnChannel(chan);
	}
}

// [rc4l] Whether a channel is still in the playing list, which one returned and reused since a deferral was asked is not, under the old meaning.
static bool S_IsLinked(FSoundChan *chan)
{
	for (FSoundChan *c = Channels; c != NULL; c = c->NextChan) if (c == chan) return true;
	return false;
}

void S_RunDeferredSounds()
{
	ZX_SEAM_UNTIMED("sound/deferred", Handoff);
	ZX_ZONE("sound/start_deferred");   // [Doruk-Aksoy] a tic's queued sounds given voices, which a crowd once made 20 ms
	ZX_COUNT("sound/deferred_starts", "sounds", DeferredStarts.size());
	for (FSoundChan *chan : DeferredStops)
		if (S_IsLinked(chan) && chan->SysChannel != NULL) GSnd->StopChannel(chan);
	for (const auto &v : DeferredVolumes)
		if (S_IsLinked(v.first) && v.first->SysChannel != NULL) GSnd->ChannelVolume(v.first, v.second);
	for (const auto &p : DeferredPitches)
		if (S_IsLinked(p.first) && p.first->SysChannel != NULL) GSnd->ChannelPitch(p.first, p.second);
	// [rc4l] In the order the tic started them, each loaded and started as an evicted sound restarts, and forgotten when it cannot start and does not loop.
	// [Doruk-Aksoy] A crowd's tic can start a thousand sounds, so a repeat is found in a set rather than by a walk back over the list, and a channel's link by its flag: one returned to the free pool is zeroed, so only a linked one can still be evicted.
	static std::unordered_set<FSoundChan *> started;
	static std::vector<FSoundChan *> waiting;
	started.clear();
	waiting.clear();
	for (size_t i = 0; i < DeferredStarts.size(); i++)
	{
		FSoundChan *chan = DeferredStarts[i];
		if (!started.insert(chan).second || !(chan->ChanFlags & CHAN_EVICTED)) continue;
		// [Doruk-Aksoy] Handed over now, so the restart's own limit counts it only once it has a voice.
		chan->ChanFlags &= ~CHAN_QUEUED;
		waiting.push_back(chan);
	}
	// [Doruk-Aksoy] The waiting channels leave the list while the others start, since each start's walks (the near limit, $singular, the device's lowest voice) skip a voiceless channel anyway; each is linked back at the head as it starts, which is where and in the order its tic made it.
	for (FSoundChan *chan : waiting)
	{
		S_UnlinkChannel(chan);
		UnindexSound(chan);
	}
	GSnd->KeepLowestVoice(true);
	for (FSoundChan *chan : waiting)
	{
		S_LinkChannel(chan, &Channels);
		IndexChannel(chan);
		S_RestartSound(chan);
		if ((chan->ChanFlags & CHAN_EVICTED) && !(chan->ChanFlags & CHAN_LOOP)) S_ReturnChannel(chan);
	}
	GSnd->KeepLowestVoice(false);
	DeferredStarts.clear();
	DeferredStops.clear();
	DeferredVolumes.clear();
	DeferredPitches.clear();
}

//==========================================================================
//
// (FArchive &) << (FSoundID &)
//
//==========================================================================

FArchive &operator<<(FArchive &arc, FSoundID &sid)
{
	if (arc.IsStoring())
	{
		arc.WriteName((const char *)sid);
	}
	else
	{
		sid = arc.ReadName();
	}
	return arc;
}

//==========================================================================
//
// (FArchive &) << (FSoundChan &)
//
//==========================================================================

static FArchive &operator<<(FArchive &arc, FSoundChan &chan)
{
	arc << chan.SourceType;
	switch (chan.SourceType)
	{
	case SOURCE_None:								break;
	case SOURCE_Actor:		arc << chan.Actor; if (arc.IsLoading()) NoteChannelActor (chan.Actor);	break;
	case SOURCE_Sector:		arc << chan.Sector;		break;
	case SOURCE_Polyobj:	arc << chan.Poly;		break;
	case SOURCE_Unattached:	arc << chan.Point[0] << chan.Point[1] << chan.Point[2];	break;
	default:				I_Error("Unknown sound source type %d\n", chan.SourceType);	break;
	}
	arc << chan.SoundID
		<< chan.OrgID
		<< chan.Volume
		<< chan.DistanceScale
		<< chan.Pitch
		<< chan.ChanFlags
		<< chan.EntChannel
		<< chan.Priority
		<< chan.NearLimit
		<< chan.StartTime
		<< chan.Rolloff.RolloffType
		<< chan.Rolloff.MinDistance
		<< chan.Rolloff.MaxDistance
		<< chan.LimitRange;

	return arc;
}

//==========================================================================
//
// S_SerializeSounds
//
//==========================================================================

void S_SerializeSounds(FArchive &arc)
{
	ZX_SEAM_UNTIMED("sound/channels", GameData);   // [rc4l] features/handoff: the channels are game data, a tic's or the handoff's
	FSoundChan *chan;

	GSnd->Sync(true);

	if (arc.IsStoring())
	{
		TArray<FSoundChan *> chans;

		// Count channels and accumulate them so we can store them in
		// reverse order. That way, they will be in the same order when
		// reloaded later as they are now.
		for (chan = Channels; chan != NULL; chan = chan->NextChan)
		{
			// If the sound is forgettable, this is as good a time as
			// any to forget about it. And if it's a UI sound, it shouldn't
			// be stored in the savegame.
			if (ComputeChannelSaved(chan->ChanFlags))
			{
				chans.Push(chan);
			}
		}

		arc.WriteCount(chans.Size());

		for (unsigned int i = chans.Size(); i-- != 0; )
		{
			// Replace start time with sample position.
			QWORD start = chans[i]->StartTime.AsOne;
			chans[i]->StartTime.AsOne = GSnd ? GSnd->GetPosition(chans[i]) : 0;
			arc << *chans[i];
			chans[i]->StartTime.AsOne = start;
		}
	}
	else
	{
		unsigned int count;

		S_StopAllChannels();
		count = arc.ReadCount();
		for (unsigned int i = 0; i < count; ++i)
		{
			chan = (FSoundChan*)S_GetChannel(NULL);
			arc << *chan;
			IndexChannel(chan);
			// Sounds always start out evicted when restored from a save.
			chan->ChanFlags |= CHAN_EVICTED | CHAN_ABSTIME;
		}
		// The two tic delay is to make sure any screenwipes have finished.
		// This needs to be two because the game is run for one tic before
		// the wipe so that it can produce a screen to wipe to. So if we
		// only waited one tic to restart the sounds, they would start
		// playing before the wipe, and depending on the synchronization
		// between the main thread and the mixer thread at the time, the
		// sounds might be heard briefly before pausing for the wipe.
		RestartEvictionsAt = level.time + 2;
	}
	DSeqNode::SerializeSequences(arc);
	GSnd->Sync(false);
	GSnd->UpdateSounds();
}

//==========================================================================
//
// S_ActivatePlayList
//
// Plays the next song in the playlist. If no songs in the playlist can be
// played, then it is deleted.
//==========================================================================

void S_ActivatePlayList (bool goBack)
{
	ZX_SEAM_UNTIMED("sound/music", GameData);   // [rc4l] features/handoff: the music is game data, a tic's or the handoff's
	int startpos, pos;

	// [BC] Server doesn't use music/sound.
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		return;

	startpos = pos = PlayList->GetPosition ();
	S_StopMusic (true);
	while (!S_ChangeMusic (PlayList->GetSong (pos), 0, false, true))
	{
		pos = goBack ? PlayList->Backup () : PlayList->Advance ();
		if (pos == startpos)
		{
			delete PlayList;
			PlayList = NULL;
			Printf ("Cannot play anything in the playlist.\n");
			return;
		}
	}
}

//==========================================================================
//
// S_ChangeCDMusic
//
// Starts a CD track as music.
//==========================================================================

bool S_ChangeCDMusic (int track, unsigned int id, bool looping)
{
	// [Doruk-Aksoy] ZMusic plays no CD audio, as in UZDoom, so a MAPINFO cdtrack always falls back to the map's song.
	return false;
}

//==========================================================================
//
// S_StartMusic
//
// Starts some music with the given name.
//==========================================================================

bool S_StartMusic (const char *m_id)
{
	ZX_SEAM_UNTIMED("sound/music", GameData);   // [rc4l] features/handoff: the music is game data, a tic's or the handoff's
	return S_ChangeMusic (m_id, 0, false);
}

// [rc4l] uzdoom@0017e1e6e: one reader serves a lump, a cached song and a file alike.
// [Doruk-Aksoy] Opened in one place since a song ZMusic refuses is opened a second time for the stream decoders; NULL for an empty or uninflatable lump.
static FileReader *OpenMusicReader (const char *musicname, int lumpnum)
{
	if (lumpnum < 0)
	{
		// [rc4l] uzdoom@98b2475fb: a loose file on disk is read too, which UZDoom's conversion had dropped.
		return new FileReader(musicname);
	}
	if (!Wads.IsUncompressedFile(lumpnum))
	{
		// [Doruk-Aksoy] features/music-cache: kept for the level or still playing, else inflated now, and held by the reader.
		std::shared_ptr<const zx::musiccache::Bytes> bytes = zx::musiccache::Load(lumpnum);
		return bytes == nullptr ? NULL : zx::musiccache::Reader(std::move(bytes));
	}
	return Wads.LumpLength (lumpnum) == 0 ? NULL : Wads.ReopenLumpNum(lumpnum);
}

//==========================================================================
//
// S_ChangeMusic
//
// Starts playing a music, possibly looping.
//
// [RH] If music is a MOD, starts it at position order. If name is of the
// format ",CD,<track>,[cd id]" song is a CD track, and if [cd id] is
// specified, it will only be played if the specified CD is in a drive.
//==========================================================================

bool S_ChangeMusic (const char *musicname, int order, bool looping, bool force)
{
	ZX_SEAM_UNTIMED("sound/music", GameData);   // [rc4l] features/handoff: the music is game data, a tic's or the handoff's
	// [rc4l] features/handoff: a tic on its own thread changes the music in the handoff, its name kept as a name, which lives as long as the program.
	if (zx::handoff::Deferring ())
	{
		const int name = musicname != NULL ? FName (musicname).GetIndex () : -1;
		const intptr_t flags = (intptr_t (order) << 2) | (looping ? 1 : 0) | (force ? 2 : 0);
		zx::handoff::QueueUI ({ [](intptr_t a, intptr_t b) { S_ChangeMusic (a >= 0 ? FName (ENamedName (a)).GetChars () : NULL, int (b >> 2), (b & 1) != 0, (b & 2) != 0); }, name, flags });
		return true;
	}
	// [BC] Server doesn't use music/sound.
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		return ( false );

	ZX_ZONE("audio/music_change");   // [Doruk-Aksoy] a music change, which the frame it lands in waits for

	// [AK] Don't change if we also want to lock the music.
	if (!force && ( PlayList || snd_lockmusic ))
	{ // Don't change if a playlist is active
		return false;
	}

	// allow specifying "*" as a placeholder to play the level's default music.
	if (musicname != NULL && !strcmp(musicname, "*"))
	{
		if (gamestate == GS_LEVEL || gamestate == GS_TITLELEVEL)
		{
			musicname = level.Music;
			order = level.musicorder;
		}
		else
		{
			musicname = NULL;
		}
	}

	if (musicname == NULL || musicname[0] == 0)
	{
		// Don't choke if the map doesn't have a song attached
		S_StopMusic (true);
		mus_playing.name = "";
		LastSong = "";
		return true;
	}

	FString DEH_Music;
	if (musicname[0] == '$')
	{
		// handle dehacked replacement.
		// Any music name defined this way needs to be prefixed with 'D_' because
		// Doom.exe does not contain the prefix so these strings don't either.
		const char * mus_string = GStrings[musicname+1];
		if (mus_string != NULL)
		{
			DEH_Music << "D_" << mus_string;
			musicname = DEH_Music;
		}
	}

	// [Doruk-Aksoy] A song the stream decoders play goes on as it is when asked for again.
	if (!mus_playing.name.IsEmpty() && S_IsDecodedSong() && stricmp (mus_playing.name, musicname) == 0 && mus_playing.loop == looping)
	{
		return true;
	}

	if (!mus_playing.name.IsEmpty() &&
		mus_playing.handle != NULL &&
		stricmp (mus_playing.name, musicname) == 0 &&
		ZMusic_IsLooping(mus_playing.handle) == zmusic_bool(looping))
	{
		if (order != mus_playing.baseorder)
		{
			if (ZMusic_SetSubsong(mus_playing.handle, order))
			{
				mus_playing.baseorder = order;
			}
		}
		else if (!ZMusic_IsPlaying(mus_playing.handle))
		{
			if (!ZMusic_Start(mus_playing.handle, order, looping))
			{
				Printf("Unable to start %s: %s\n", mus_playing.name.GetChars(), ZMusic_GetLastError());
			}
			S_CreateStream();
		}
		return true;
	}

	int lumpnum = -1;
	MidiDeviceSetting *devp = NULL;
	FName musicasname = musicname;

	FName *aliasp = MusicAliases.CheckKey(musicasname);
	if (aliasp != NULL) 
	{
		musicname = (musicasname = *aliasp).GetChars();
		if (musicasname == NAME_None) return true;
	}

	devp = MidiDevices.CheckKey(musicasname);

	// Strip off any leading file:// component.
	if (strncmp(musicname, "file://", 7) == 0)
	{
		musicname += 7;
	}

	if (!FileExists (musicname) && (lumpnum = Wads.CheckNumForFullName (musicname, true, ns_music)) == -1)
	{
		Printf ("Music \"%s\" not found\n", musicname);
		return false;
	}
	FileReader *reader = OpenMusicReader (musicname, lumpnum);
	if (reader == NULL)
	{
		// [Doruk-Aksoy] A compressed song that could not be inflated stops the old one; an empty lump leaves it playing, as before.
		if (lumpnum >= 0 && !Wads.IsUncompressedFile(lumpnum)) S_StopMusic (true);
		return false;
	}

	// shutdown old music
	S_StopMusic (true);

	// [Doruk-Aksoy] uzdoom: a song is only recorded at volume 0 or with music off, never opened.
	if (snd_musicvolume <= 0 || nomusic || !mus_enabled)
	{
		// [rc4l] Nothing plays the reader at volume 0, so it is closed here rather than left holding its WAD open, one a level.
		delete reader;
		mus_playing.loop = looping;
		mus_playing.name = musicname;
		mus_playing.baseorder = order;
		LastSong = musicname;
		return true;
	}

	{
		ZX_ZONE("audio/music_open");   // [Doruk-Aksoy] identifying the song and opening its decoder or player
		mus_playing.handle = S_OpenSong (reader, devp ? devp->device : MDEV_DEFAULT, devp ? devp->args.GetChars() : "");
		if (mus_playing.handle == NULL)
		{
			// [Doruk-Aksoy] A song ZMusic cannot open goes to the sound system's own decoders, which are all a browser build has for its digital songs.
			const FString error = ZMusic_GetLastError();
			if (S_PlayDecodedSong (OpenMusicReader (musicname, lumpnum), looping, S_GetMusicVolume (musicname)))
			{
				mus_playing.loop = looping;
				mus_playing.name = musicname;
				mus_playing.baseorder = 0;
				LastSong = "";
				return true;
			}
			Printf ("Unable to load %s: %s\n", musicname, error.GetChars());
		}
	}

	mus_playing.loop = looping;
	mus_playing.name = musicname;
	mus_playing.baseorder = 0;
	LastSong = "";

	if (mus_playing.handle != NULL)
	{ // play it
		ZX_ZONE("audio/music_start");   // [Doruk-Aksoy] starting the song, its first buffers decoded
		if (!S_StartMusicPlaying (mus_playing.handle, looping, S_GetMusicVolume (musicname), order))
		{
			Printf ("Unable to start %s: %s\n", mus_playing.name.GetChars(), ZMusic_GetLastError());
			return false;
		}
		S_CreateStream ();
		mus_playing.baseorder = order;
		return true;
	}
	return false;
}

//==========================================================================
//
// S_RestartMusic
//
// Must only be called from snd_reset in i_sound.cpp!
//==========================================================================

void S_RestartMusic ()
{
	ZX_SEAM_UNTIMED("sound/music", GameData);   // [rc4l] features/handoff: the music is game data, a tic's or the handoff's
	// [BC] Server doesn't use music/sound.
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		return;

	if (!LastSong.IsEmpty())
	{
		FString song = LastSong;
		LastSong = "";
		S_ChangeMusic (song, mus_playing.baseorder, mus_playing.loop, true);
	}
}

//==========================================================================
//
// S_MIDIDeviceChanged
//
//==========================================================================

void S_MIDIDeviceChanged()
{
	// [Doruk-Aksoy] uzdoom: a playing MIDI song is opened again, since its device is chosen as it opens.
	if (mus_playing.handle != NULL && ZMusic_IsMIDI(mus_playing.handle) && ZMusic_IsPlaying(mus_playing.handle))
	{
		const MusPlayingInfo mi = mus_playing;
		S_StopMusic (true);
		S_ChangeMusic (mi.name, mi.baseorder, mi.loop);
	}
}

//==========================================================================
//
// S_GetMusic
//
//==========================================================================

int S_GetMusic (char **name)
{
	int order;

	// [BC] Server doesn't use music/sound, [BB] but saves the values.
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
	{
		*name = copystring ( SERVER_GetMapMusic( ) );
		return ( SERVER_GetMapMusicOrder( ) );
	}

	if (mus_playing.name)
	{
		*name = copystring (mus_playing.name);
		order = mus_playing.baseorder;
	}
	else
	{
		*name = NULL;
		order = 0;
	}
	return order;
}

//==========================================================================
//
// S_StopMusic
//
//==========================================================================

void S_StopMusic (bool force)
{
	ZX_SEAM_UNTIMED("sound/music", GameData);   // [rc4l] features/handoff: the music is game data, a tic's or the handoff's
	if (zx::handoff::QueuedForHandoff ({ [](intptr_t a, intptr_t) { S_StopMusic (a != 0); }, force, 0 })) return;
	// [BC] Server doesn't use music/sound.
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		return;

	// [RH] Don't stop if a playlist is active.
	if ((force || PlayList == NULL) && !mus_playing.name.IsEmpty())
	{
		if (mus_playing.handle != NULL || S_IsDecodedSong())
		{
			ZX_ZONE("audio/music_stop");   // [Doruk-Aksoy] the old song stopped and freed
			S_CloseSong ();
		}
		LastSong = mus_playing.name;
		mus_playing.name = "";
	}
}

//==========================================================================
//
// CCMD playsound
//
//==========================================================================

CCMD (playsound)
{
	// [BC] Server doesn't use music/sound.
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		return;

	if (argv.argc() > 1)
	{
		FSoundID id = argv[1];
		if (id == 0)
		{
			Printf("'%s' is not a sound\n", argv[1]);
		}
		else
		{
			S_Sound (CHAN_AUTO | CHAN_UI, id, 1.f, ATTN_NONE);
		}
	}
}

//==========================================================================
//
// CCMD loopsound
//
//==========================================================================

CCMD (loopsound)
{
	// [BB] !netgame -> ( NETWORK_GetState( ) != NETSTATE_CLIENT )
	if (players[consoleplayer].mo != NULL && ( NETWORK_GetState( ) != NETSTATE_CLIENT ) && argv.argc() > 1)
	{
		FSoundID id = argv[1];
		if (id == 0)
		{
			Printf("'%s' is not a sound\n", argv[1]);
		}
		else
		{
			AActor *icon = Spawn("SpeakerIcon", players[consoleplayer].mo->x,
				players[consoleplayer].mo->y,
				players[consoleplayer].mo->z + 32*FRACUNIT,
				ALLOW_REPLACE);
			if (icon != NULL)
			{
				S_Sound(icon, CHAN_BODY | CHAN_LOOP, id, 1.f, ATTN_IDLE);
			}
		}
	}
}

//==========================================================================
//
// CCMD idmus
//
//==========================================================================

CCMD (idmus)
{
	level_info_t *info;
	FString map;
	int l;

	if (!nomusic)
	{
		if (argv.argc() > 1)
		{
			if (gameinfo.flags & GI_MAPxx)
			{
				l = atoi (argv[1]);
			if (l <= 99)
				{
					map = CalcMapName (0, l);
				}
				else
				{
					Printf ("%s\n", GStrings("STSTR_NOMUS"));
					return;
				}
			}
			else
			{
				map = CalcMapName (argv[1][0] - '0', argv[1][1] - '0');
			}

			if ( (info = FindLevelInfo (map)) )
			{
				if (info->Music.IsNotEmpty())
				{
					S_ChangeMusic (info->Music, info->musicorder);
					Printf ("%s\n", GStrings("STSTR_MUS"));
				}
			}
			else
			{
				Printf ("%s\n", GStrings("STSTR_NOMUS"));
			}
		}
	}
}

//==========================================================================
//
// CCMD changemus
//
//==========================================================================

CCMD (changemus)
{
	// [BB] The server is not playing music, but can instruct the clients to do so.
	if (!nomusic || ( NETWORK_GetState( ) == NETSTATE_SERVER ))
	{
		if (argv.argc() > 1)
		{
			if (PlayList)
			{
				delete PlayList;
				PlayList = NULL;
			}
		S_ChangeMusic (argv[1], argv.argc() > 2 ? atoi (argv[2]) : 0);

		// [BB] If we're the server, tell clients to change the music, and
		// save the current music setting for when new clients connect.
		if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		{
			int musicorder =  argv.argc() > 2 ? atoi (argv[2]) : 0;
			SERVERCOMMANDS_SetMapMusic( argv[1], musicorder );
			SERVER_SetMapMusic( argv[1], musicorder );
		}
		}
		else
		{
			const char *currentmus = mus_playing.name.GetChars();
			if(currentmus != NULL && *currentmus != 0)
			{
				Printf ("currently playing %s\n", currentmus);
			}
			else
			{
				Printf ("no music playing\n");
			}
		}
	}
}

//==========================================================================
//
// CCMD stopmus
//
//==========================================================================

CCMD (stopmus)
{
	if (PlayList)
	{
		delete PlayList;
		PlayList = NULL;
	}
	S_StopMusic (false);
	LastSong = "";	// forget the last played song so that it won't get restarted if some volume changes occur
}

//==========================================================================
//
// CCMD playlist
//
//==========================================================================

UNSAFE_CCMD (playlist)
{
	int argc = argv.argc();

	// [BC] Server doesn't use music/sound.
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		return;

	if (argc < 2 || argc > 3)
	{
		Printf ("playlist <playlist.m3u> [<position>|shuffle]\n");
	}
	else
	{
		if (PlayList != NULL)
		{
			PlayList->ChangeList (argv[1]);
		}
		else
		{
			PlayList = new FPlayList (argv[1]);
		}
		if (PlayList->GetNumSongs () == 0)
		{
			delete PlayList;
			PlayList = NULL;
		}
		else
		{
			if (argc == 3)
			{
				if (stricmp (argv[2], "shuffle") == 0)
				{
					PlayList->Shuffle ();
				}
				else
				{
					PlayList->SetPosition (atoi (argv[2]));
				}
			}
			S_ActivatePlayList (false);
		}
	}
}

//==========================================================================
//
// CCMD playlistpos
//
//==========================================================================

static bool CheckForPlaylist ()
{
	if (PlayList == NULL)
	{
		Printf ("No playlist is playing.\n");
		return false;
	}
	return true;
}

CCMD (playlistpos)
{
	if (CheckForPlaylist() && argv.argc() > 1)
	{
		PlayList->SetPosition (atoi (argv[1]) - 1);
		S_ActivatePlayList (false);
	}
}

//==========================================================================
//
// CCMD playlistnext
//
//==========================================================================

CCMD (playlistnext)
{
	if (CheckForPlaylist())
	{
		PlayList->Advance ();
		S_ActivatePlayList (false);
	}
}

//==========================================================================
//
// CCMD playlistprev
//
//==========================================================================

CCMD (playlistprev)
{
	if (CheckForPlaylist())
	{
		PlayList->Backup ();
		S_ActivatePlayList (true);
	}
}

//==========================================================================
//
// CCMD playliststatus
//
//==========================================================================

CCMD (playliststatus)
{
	if (CheckForPlaylist ())
	{
		Printf ("Song %d of %d:\n%s\n",
			PlayList->GetPosition () + 1,
			PlayList->GetNumSongs (),
			PlayList->GetSong (PlayList->GetPosition ()));
	}
}

// [rc4l] The music playing and its track as S_GetMusic reports them, recorded even at volume 0, so a test can read what an intermission or a map chose.
DIAG_ONLY_CCMD (fua_music)
{
	char *name = NULL;
	const int order = S_GetMusic (&name);
	Printf ("music \"%s\" order %d\n", name != NULL ? name : "", order);
	delete[] name;
}

//==========================================================================
//
// CCMD cachesound <sound name>
//
//==========================================================================

CCMD (cachesound)
{
	if (argv.argc() < 2)
	{
		Printf ("Usage: cachesound <sound> ...\n");
		return;
	}
	for (int i = 1; i < argv.argc(); ++i)
	{
		FSoundID sfxnum = argv[i];
		if (sfxnum != 0)
		{
			S_CacheSound (&S_sfx[sfxnum]);
		}
	}
}

//==========================================================================
//
// CCMD listsoundchannels
//
//==========================================================================

// [rc4l] uzdoom@c4f932022
CCMD(listsoundchannels)
{	
	FSoundChan *chan;
	int count = 0;
	for (chan = Channels; chan != NULL; chan = chan->NextChan)
	{
		if (!(chan->ChanFlags & CHAN_EVICTED))
		{
			FVector3 chanorigin;

			CalcPosVel(chan, &chanorigin, NULL);

			// [Doruk-Aksoy] With its channel (+ when it overlaps) and flags, the volume it was asked for and the gain the device plays it at, its pitch and device rate, and the sample it is at.
			Printf("%s at (%1.5f, %1.5f, %1.5f), channel %d%s, flags 0x%x, volume %.2f, gain %.4f, pitch %d, rate %.3f, sample %u\n", (const char*)chan->SoundID, chanorigin.X, chanorigin.Y, chanorigin.Z,
				chan->EntChannel, (chan->ChanFlags & CHAN_OVERLAP) ? "+" : "", chan->ChanFlags, chan->Volume, GSnd->GetAudibility(chan),
				chan->Pitch, GSnd->GetPlaybackRate(chan), GSnd->GetPosition(chan));
			count++;
		}
	}
	Printf("%d sounds playing\n", count);
}
