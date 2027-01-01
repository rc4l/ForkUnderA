// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "replyrouting_compute.h"

namespace zx
{

bool ShouldRouteToBrowser( bool bAwaitingReply, long peekedCommand, const LauncherCommands &commands )
{
	if ( bAwaitingReply == false )
		return false;

	return (( peekedCommand == commands.whole ) || ( peekedCommand == commands.segmented ) || ( peekedCommand == commands.ignoring ));
}

EmptyReason ExplainEmptyList( bool bHasSearch, int listedCount, int noResponseCount )
{
	// The search is checked first because it is the only cause the player created deliberately and
	// can undo instantly. Telling someone nobody is hosting while their own search box is hiding six
	// servers is a wrong answer to the question they asked.
	if ( bHasSearch && ( listedCount > 0 ))
		return EmptyReason::HiddenBySearch;

	// [MGOOOOOO] Then the servers one click away, which the timeouts would send the player to their network for.
	if ( listedCount > 0 )
		return EmptyReason::OnOtherTab;

	if ( noResponseCount > 0 )
		return EmptyReason::NoResponse;

	return EmptyReason::NothingHosted;
}

} // namespace zx
