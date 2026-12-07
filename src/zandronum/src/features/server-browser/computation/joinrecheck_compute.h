// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] A join asks its server again first, since the browser's answer may predate a restart onto other files.

#ifndef ZX_JOINRECHECK_COMPUTE_H
#define ZX_JOINRECHECK_COMPUTE_H

namespace zx
{

enum class JoinRecheckStep
{
	Wait,	// the question is still out
	Join,	// join on what the row says now, fresh or, when the server did not answer, as last heard
	Gone,	// the row left the list while we asked
};

// [Doruk-Aksoy] The next step of a join waiting on its server's fresh answer, which gives up waiting at `timeoutMs`.
JoinRecheckStep ComputeJoinRecheckStep(bool stillAsking, bool rowActive, int msWaited, int timeoutMs);

} // namespace zx

#endif // ZX_JOINRECHECK_COMPUTE_H
