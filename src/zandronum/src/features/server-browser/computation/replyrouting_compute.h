// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

// [rc4l] Who does an incoming packet belong to, and what does the footer say about what is missing.
//
// Both questions used to be answered inline in engine code, where neither was testable: a launcher
// reply from the server you were playing on was handed to the game parser, and the server vanished
// from your own list.

#ifndef ZX_REPLYROUTING_COMPUTE_H
#define ZX_REPLYROUTING_COMPUTE_H

namespace zx
{

// The launcher replies a server can send. Values match networkshared.h; passed in rather than
// included so this unit stays free of the engine.
struct LauncherCommands
{
	long whole;
	long segmented;
	long ignoring;	// [rc4l] "you asked within ten seconds", which the server you play on sends a second client from your address
};

// Should this packet go to the browser rather than to the game parser?
//
// `bAwaitingReply` is the gate and it is not optional. The command is read out of a packet nobody
// has authenticated yet, and a game packet may begin with any bytes at all -- so the reading only
// means something when we actually asked this sender a question and have not been answered.
bool ShouldRouteToBrowser( bool bAwaitingReply, long peekedCommand, const LauncherCommands &commands );

// What the footer says when the visible list is empty, ordered by how actionable it is.
enum class EmptyReason
{
	NothingHosted,		// we asked, everyone answered, there is simply nobody hosting
	HiddenBySearch,		// servers exist and the search text is hiding them
	OnOtherTab,			// [MGOOOOOO] servers are listed, all of them under the other tab
	NoResponse,			// servers were listed and none of them answered
};

// `bHasSearch` means the search box is non-empty. Counts are of servers, not of rows.
// [MGOOOOOO] `listedCount` is of both tabs, a server on another version among them.
EmptyReason ExplainEmptyList( bool bHasSearch, int listedCount, int noResponseCount );

} // namespace zx

#endif // ZX_REPLYROUTING_COMPUTE_H
