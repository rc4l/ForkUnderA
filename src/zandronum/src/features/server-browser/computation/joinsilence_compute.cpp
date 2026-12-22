// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/server-browser/computation/joinsilence_compute.h"

#include <algorithm>

namespace zx
{

JoinSilence ComputeJoinSilence(int silenceMs, bool joining, bool heard, int frameMs, int stepCapMs, int limitMs)
{
	JoinSilence out;
	out.ms = (joining && !heard) ? silenceMs + std::min(std::max(0, frameMs), std::max(0, stepCapMs)) : 0;
	out.giveUp = joining && (out.ms >= limitMs);
	return out;
}

const char *ComputeJoinSilenceReason(bool neverAnswered)
{
	return neverAnswered ? "The server did not answer." : "The connection to the server was lost.";
}

} // namespace zx
