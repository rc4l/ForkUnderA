// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

#include "features/net-replication/computation/statesounds_compute.h"


namespace zx { namespace netreplication {

namespace {

// [MGOOOOOO] The row of a slot's sound since `first` that lacks what is being noted, or null.
StateSound *FindOpen(std::vector<StateSound> &sounds, size_t first, int channel, int soundId, bool StateSound::*noted)
{
	for (size_t i = first; i < sounds.size(); ++i)
	{
		StateSound &row = sounds[i];
		if ((row.channel & kStateSoundSlot) == (channel & kStateSoundSlot) && row.soundId == soundId && !(row.*noted))
			return &row;
	}
	return nullptr;
}

} // namespace

void ComputeNoteStateSound(std::vector<StateSound> &sounds, size_t first, StateSound sound)
{
	const StateSound *const open = FindOpen(sounds, first, sound.channel, sound.soundId, &StateSound::played);
	sound.played = true;
	sound.told = open != nullptr;
	if (open != nullptr)
		sounds[open - sounds.data()] = sound;
	else
		sounds.push_back(sound);
}

void ComputeNoteStateSoundTold(std::vector<StateSound> &sounds, size_t first, int channel, int soundId)
{
	if (StateSound *const open = FindOpen(sounds, first, channel, soundId, &StateSound::told))
		open->told = true;
	else
		sounds.push_back({ channel, soundId, 0.f, 0.f, 0, false, false, true });
}

bool ComputeStateSoundOwed(const StateSound &sound)
{
	return sound.played && !sound.told;
}

}} // namespace zx::netreplication
