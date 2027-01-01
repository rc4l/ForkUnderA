// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] Implementation of the channel-overlap rules; no engine dependencies.
#include "features/sound-overlap/computation/sound_overlap_compute.h"
#include <algorithm>

namespace
{
// [Doruk-Aksoy] Removes every entry pred accepts.
template <typename Pred>
void EraseIf(std::vector<ZxLoopingSound> &list, Pred pred)
{
	list.erase(std::remove_if(list.begin(), list.end(), pred), list.end());
}
}

int ComputeSoundChanFlags(int channel, int chanflags)
{
	// [Doruk-Aksoy] uzdoom@4881ec257a: CHAN_AUTO used to hijack a free channel, and with all eight in use the sound was dropped.
	return channel == ZX_CHAN_AUTO ? (chanflags | ZX_CHAN_OVERLAP) : chanflags;
}

bool ComputeStartStopsChannel(int chanflags, bool hasSource)
{
	return hasSource && !(chanflags & ZX_CHAN_OVERLAP);
}

bool ComputeRefusedStartCutsLoop(int channel, int chanflags, bool hasSource, bool bClient)
{
	const bool refusedOneShot = (chanflags & (ZX_CHAN_EVICTED | ZX_CHAN_LOOP)) == ZX_CHAN_EVICTED;
	return bClient && refusedOneShot
		&& ComputeStartStopsChannel(ComputeSoundChanFlags(channel, chanflags), hasSource);
}

bool ComputeNoStopBlocks(int chanflags, bool alreadyPlaying)
{
	return (chanflags & ZX_CHAN_NOSTOP) && alreadyPlaying;
}

int ComputeNoStopSound(int chanflags, int soundId)
{
	return (chanflags & ZX_CHAN_ANYSOUND) ? 0 : soundId;
}

bool ComputeIsSingular(bool sfxSingular, int chanflags)
{
	return sfxSingular || (chanflags & ZX_CHAN_SINGULAR) != 0;
}

bool ComputeChannelPlays(int slot, int soundId, int entChannel, int orgId)
{
	return (slot == 0 || entChannel == slot) && (soundId <= 0 || orgId == soundId);
}

bool ComputeStopEnds(int slot, bool everySlot, bool toldOnly, int entChannel, int chanflags)
{
	if (toldOnly && !(chanflags & ZX_CHAN_TOLD))
		return false;
	return everySlot || slot < 0 || entChannel == slot;
}

int ComputeStartSoundChannel(int slot, int flags)
{
	const int passed = ZX_CHAN_LISTENERZ | ZX_CHAN_MAYBE_LOCAL | ZX_CHAN_UI | ZX_CHAN_NOPAUSE | ZX_CHAN_NOSTOP | ZX_CHAN_OVERLAP
		| ZX_CHAN_TRANSIENT | ZX_CHAN_FORCE | ZX_CHAN_SINGULAR;
	return (slot & 7) | (flags & passed);
}

bool ComputePauseBlocksStart(int chanflags, bool soundPaused)
{
	return soundPaused && !(chanflags & (ZX_CHAN_LOOP | ZX_CHAN_UI | ZX_CHAN_NOPAUSE | ZX_CHAN_FORCE));
}

bool ComputeChannelSaved(int chanflags)
{
	return !(chanflags & (ZX_CHAN_FORGETTABLE | ZX_CHAN_UI | ZX_CHAN_TRANSIENT));
}

bool ComputeLoopingSoundStarted(std::vector<ZxLoopingSound> &list, void *actor, int channel,
	int soundId, float volume, float attenuation, bool looping, int pitch)
{
	const int slot = channel & 7;
	const int flags = channel & ~7;
	const bool overlaps = (ComputeSoundChanFlags(slot, flags) & ZX_CHAN_OVERLAP) != 0;

	// [Doruk-Aksoy] A sound CHAN_NOSTOP keeps from starting, as clients do while the same loop plays, changes nothing.
	if (ComputeNoStopBlocks(flags, ComputeIsLooping(list, actor, slot, soundId)))
		return false;

	// [Doruk-Aksoy] Clients stop the slot for a sound that does not overlap, and the same loop started again replaces itself.
	const size_t held = list.size();
	EraseIf(list, [&](const ZxLoopingSound &s)
	{
		return s.actor == actor && s.channel == slot && (!overlaps || (looping && s.soundId == soundId));
	});
	const bool cut = !looping && (list.size() < held);
	if (looping)
		list.push_back(ZxLoopingSound{ actor, slot, flags, soundId, volume, attenuation, pitch });
	return cut;
}

bool ComputeOneShotReported(int channel, int soundId, float volume)
{
	return !(channel & ZX_CHAN_LOOP) && (soundId > 0) && (volume > 0.f);
}

bool ComputeLoopCutNow(const ZxLoopCut &cut, const void *actor, int channel, int tic)
{
	return (actor != nullptr) && (cut.actor == actor) && (cut.slot == (channel & 7))
		&& (cut.tic == tic);
}

void ComputeLoopingSoundStopped(std::vector<ZxLoopingSound> &list, const void *actor, int slot)
{
	EraseIf(list, [&](const ZxLoopingSound &s) { return s.actor == actor && (slot < 0 || s.channel == slot); });
}

int ComputeStopSlot(int channel)
{
	return channel < 0 ? -1 : channel & 7;
}

void ComputeLoopingSoundVolume(std::vector<ZxLoopingSound> &list, const void *actor, int slot, float volume)
{
	for (ZxLoopingSound &s : list)
	{
		if (s.actor == actor && (slot < 0 || s.channel == slot))
			s.volume = volume;
	}
}

void ComputeLoopingSoundPitch(std::vector<ZxLoopingSound> &list, const void *actor, int slot, int pitch)
{
	for (ZxLoopingSound &s : list)
	{
		if (s.actor == actor && s.channel == slot)
			s.pitch = pitch;
	}
}

bool ComputeIsLooping(const std::vector<ZxLoopingSound> &list, const void *actor, int slot, int soundId)
{
	return std::any_of(list.begin(), list.end(), [&](const ZxLoopingSound &s)
	{
		return s.actor == actor && s.channel == slot && s.soundId == soundId;
	});
}

bool ComputeActorLoops(const std::vector<ZxLoopingSound> &list, const void *actor, int slot, int soundId)
{
	return std::any_of(list.begin(), list.end(), [&](const ZxLoopingSound &s)
	{
		return s.actor == actor && ComputeChannelPlays(slot, soundId, s.channel, s.soundId);
	});
}

void ComputeForgetLooping(std::vector<ZxLoopingSound> &list, const void *actor)
{
	if (actor == nullptr)
		list.clear();
	else
		EraseIf(list, [&](const ZxLoopingSound &s) { return s.actor == actor; });
}

bool ComputeCountsTowardLimit(int chanflags, bool countQueued)
{
	return !(chanflags & ZX_CHAN_EVICTED) || (countQueued && (chanflags & ZX_CHAN_QUEUED));
}

bool ComputeSingularBlocks(int orgId, int soundId, bool isStarting, int chanflags)
{
	return orgId == soundId && !isStarting && ComputeCountsTowardLimit(chanflags, true);
}
