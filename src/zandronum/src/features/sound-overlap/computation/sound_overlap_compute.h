// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] Pure rules for several sounds sharing one channel (uzdoom@e82565373f, uzdoom@4881ec257a), and the server's record of the looping sounds a late joiner is sent.
#ifndef ZX_SOUND_OVERLAP_COMPUTE_H
#define ZX_SOUND_OVERLAP_COMPUTE_H

#include <vector>

// [Doruk-Aksoy] Mirrors s_sound.h's channel and flag values, static_asserted where the engine includes this.
enum
{
	ZX_CHAN_AUTO       = 0,
	ZX_CHAN_FORGETTABLE = 4,      // [Doruk-Aksoy] internal: forgotten once it stops
	ZX_CHAN_EVICTED    = 2,       // [Doruk-Aksoy] internal: no voice
	ZX_CHAN_LISTENERZ  = 8,
	ZX_CHAN_MAYBE_LOCAL = 16,
	ZX_CHAN_UI         = 32,
	ZX_CHAN_NOPAUSE    = 64,
	ZX_CHAN_LOOP       = 256,
	ZX_CHAN_NOSTOP     = 4096,
	ZX_CHAN_OVERLAP    = 8192,
	ZX_CHAN_LOCAL      = 16384,
	ZX_CHAN_TRANSIENT  = 0x8000,
	ZX_CHAN_FORCE      = 0x10000,
	ZX_CHAN_SINGULAR   = 0x20000,
	ZX_CHAN_RUMBLE     = 0x40000,
	ZX_CHAN_NORUMBLE   = 0x80000,
	ZX_CHAN_QUEUED     = 0x100000,   // [Doruk-Aksoy] internal: started by a tic on the game thread, waiting for its voice
	ZX_CHAN_TOLD       = 0x200000,   // [MGOOOOOO] internal: a client started it on the server's word
	ZX_CHAN_ANYSOUND   = 0x400000,   // [MGOOOOOO] internal: CHAN_NOSTOP weighs whatever the channel plays
};

// [Doruk-Aksoy] A sound's channel flags once its channel is known: a CHAN_AUTO sound overlaps, playing on channel 0 beside its source's others instead of taking a free channel.
int ComputeSoundChanFlags(int channel, int chanflags);

// [Doruk-Aksoy] Whether starting a sound stops everything its source already plays on that channel: not for an overlapping sound or one with no source.
bool ComputeStartStopsChannel(int chanflags, bool hasSource);

// [Kaori-Chani] Whether a one-shot the near limit or $singular refused still stops its actor's
// loops on the channel, as its start would have: online only, where the server's record cut them.
bool ComputeRefusedStartCutsLoop(int channel, int chanflags, bool hasSource, bool bClient);

// [Doruk-Aksoy] uzdoom@e82565373f: whether CHAN_NOSTOP keeps a sound from starting, which it does while the actor already plays that sound on the slot.
bool ComputeNoStopBlocks(int chanflags, bool alreadyPlaying);

// [MGOOOOOO] The sound CHAN_NOSTOP asks a channel about: the one starting, or any (0) with CHAN_ANYSOUND.
int ComputeNoStopSound(int chanflags, int soundId);

// [Doruk-Aksoy] Whether a channel counts toward a sound's near limit: one with a voice, or, when the asking tic counts them, one a tic queued that waits for its voice, as it counts as playing for the rest of the tic.
bool ComputeCountsTowardLimit(int chanflags, bool countQueued);

// [Doruk-Aksoy] uzdoom@acfe82b9a8: whether a sound starts only while no copy plays, by SNDINFO's $singular or CHANF_SINGULAR.
bool ComputeIsSingular(bool sfxSingular, int chanflags);

// [Doruk-Aksoy] Whether paused sound refuses a start: a one-shot does unless it is a UI, CHAN_NOPAUSE or CHAN_FORCE sound.
bool ComputePauseBlocksStart(int chanflags, bool soundPaused);

// [Doruk-Aksoy] Whether a savegame records a playing channel: not a forgettable, UI or CHAN_TRANSIENT one.
bool ComputeChannelSaved(int chanflags);

// [Doruk-Aksoy] Whether a channel on entChannel playing orgId answers a question about slot (0 any) and soundId (0 or less any).
bool ComputeChannelPlays(int slot, int soundId, int entChannel, int orgId);

// [MGOOOOOO] Whether a stop of slot (below 0 any, as every stop is under compat_silence's everySlot) ends a channel, one the client began itself left alone when toldOnly.
bool ComputeStopEnds(int slot, bool everySlot, bool toldOnly, int entChannel, int chanflags);

// [Doruk-Aksoy] Whether a channel started with orgId keeps a $singular soundId from starting: one playing it or a tic queued does, not the channel being started nor an evicted copy.
bool ComputeSingularBlocks(int orgId, int soundId, bool isStarting, int chanflags);

// [Doruk-Aksoy] A_StartSound's slot and flags as this engine's channel, slot 0-7 with the flags UZDoom passes on to the sound (CHANF_LOOP is left to the looping path).
int ComputeStartSoundChannel(int slot, int flags);

// [Doruk-Aksoy] One looping sound a server resends to a late joiner: its actor, slot (0-7), the flags it was started with, sound and levels.
struct ZxLoopingSound
{
	void *actor;
	int channel;
	int flags;
	int soundId;
	float volume;
	float attenuation;
	int pitch;   // [Doruk-Aksoy] on the 128-normal scale, -1 for the sound's own
};

// [Doruk-Aksoy] The record after a sound starts on actor's channel (slot and flags packed as callers pass them): a non-overlapping start clears what the slot held, and a loop is kept, beside the slot's other loops when it overlaps.
// [Kaori-Chani] True when the start is a one-shot that cut a loop from the record.
bool ComputeLoopingSoundStarted(std::vector<ZxLoopingSound> &list, void *actor, int channel,
	int soundId, float volume, float attenuation, bool looping, int pitch = -1);

// [Kaori-Chani] Whether a server's actor sound is reported to the record as a one-shot: not a
// loop, and one a client starts, with a sound and a volume, so it cuts what a client's cuts.
bool ComputeOneShotReported(int channel, int soundId, float volume);

// [Kaori-Chani] The last loop a one-shot cut from the record: its actor, slot and tic.
struct ZxLoopCut
{
	const void *actor;
	int slot;
	int tic;
};

// [Kaori-Chani] Whether cut is actor's slot (channel's low three bits) in tic, so the send of
// the one-shot that cut it knows the loop must end on every client.
bool ComputeLoopCutNow(const ZxLoopCut &cut, const void *actor, int channel, int tic);

// [Doruk-Aksoy] The record after actor's slot is stopped, which stops every sound on it; a negative slot stops every slot, as UZDoom's StopSound.
void ComputeLoopingSoundStopped(std::vector<ZxLoopingSound> &list, const void *actor, int slot);

// [Doruk-Aksoy] The slot a stop names: a channel's low three bits, or -1 (every slot) for a negative channel.
int ComputeStopSlot(int channel);

// [Doruk-Aksoy] The record after ACS SoundVolume sets actor's loops on slot (-1 every slot) to volume, so a joiner hears them at it.
void ComputeLoopingSoundVolume(std::vector<ZxLoopingSound> &list, const void *actor, int slot, float volume);

// [Doruk-Aksoy] The record after A_SoundPitch sets actor's loops on slot to pitch, as UZDoom's names one slot only.
void ComputeLoopingSoundPitch(std::vector<ZxLoopingSound> &list, const void *actor, int slot, int pitch);

// [Doruk-Aksoy] Whether actor already loops soundId on slot.
bool ComputeIsLooping(const std::vector<ZxLoopingSound> &list, const void *actor, int slot, int soundId);

// [MGOOOOOO] Whether actor loops what S_IsActorPlayingSomething asks about: soundId, or any at 0 and below, on slot, or on any at 0.
bool ComputeActorLoops(const std::vector<ZxLoopingSound> &list, const void *actor, int slot, int soundId);

// [Doruk-Aksoy] The record without actor's loops, or empty when actor is null.
void ComputeForgetLooping(std::vector<ZxLoopingSound> &list, const void *actor);

#endif // ZX_SOUND_OVERLAP_COMPUTE_H
