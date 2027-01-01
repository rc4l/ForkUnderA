// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO
//
// [MGOOOOOO] net-replication: which of the sounds a player's own state action plays are still owed to the other clients.

#ifndef ZX_STATESOUNDS_COMPUTE_H
#define ZX_STATESOUNDS_COMPUTE_H

#include <cstddef>
#include <vector>

namespace zx { namespace netreplication {

// [MGOOOOOO] One sound of an open action: what it played, or a send of its own, or both.
struct StateSound
{
	int channel, soundId;
	float volume, attenuation;
	int pitch;
	bool noStop;
	bool played, told;
};

// [MGOOOOOO] The slot of a channel, which a send names with other flags than the sound was started with.
constexpr int kStateSoundSlot = 7;

// [MGOOOOOO] Notes a sound the action opened at `first` played, whether or not its own send came before.
void ComputeNoteStateSound(std::vector<StateSound> &sounds, size_t first, StateSound sound);

// [MGOOOOOO] Notes a send of its own for a slot's sound.
void ComputeNoteStateSoundTold(std::vector<StateSound> &sounds, size_t first, int channel, int soundId);

// [MGOOOOOO] Whether the others have yet to be told of it.
bool ComputeStateSoundOwed(const StateSound &sound);

}} // namespace zx::netreplication

#endif // ZX_STATESOUNDS_COMPUTE_H
