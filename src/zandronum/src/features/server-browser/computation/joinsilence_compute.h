// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] A join gives up once its server has been silent too long, instead of waiting forever on a server that is gone.
#ifndef ZX_JOINSILENCE_COMPUTE_H
#define ZX_JOINSILENCE_COMPUTE_H

namespace zx
{

struct JoinSilence
{
	int ms;			// [rc4l] How long the server has been silent.
	bool giveUp;	// [rc4l] That has reached the limit, so the join should end.
};

// [rc4l] The silence after one frame: none outside a join or when the server was heard, else grown by the frame's time, of which at most `stepCapMs` counts so a long load on the way in is not taken for silence.
JoinSilence ComputeJoinSilence(int silenceMs, bool joining, bool heard, int frameMs, int stepCapMs, int limitMs);

// [rc4l] Why the join ended, for a server that never answered or for one that stopped.
const char *ComputeJoinSilenceReason(bool neverAnswered);

} // namespace zx

#endif // ZX_JOINSILENCE_COMPUTE_H
