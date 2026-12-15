// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida
//
// Description: The state entry a server's capture dates an APPEAR's age from: a new state, or the
// same state's tics rising, which a loop back into it or an A_SetTics does, and the age held to
// the stay it was given less its tics left. Pure: capture.cpp keeps one track an id.
//

#ifndef __SNAP_ENTRYAGE_COMPUTE_H__
#define __SNAP_ENTRYAGE_COMPUTE_H__

namespace zx { namespace netsnapshot {

// [Kaori-Chani] One id's state entry: the tic it was entered on, the tics it was given then, -1
// for an endless stay, and the tics its last capture held (c44d9).
struct SnapEntryTrack
{
	int entryTic;
	int stay;
	int lastTics;
};

// [Kaori-Chani] Steps a track by a capture: a new actor or state, or tics risen within the same
// state, which only an entry does as a stay counts down, is an entry on `now` (c44d9).
void ComputeEntryStep(SnapEntryTrack& t, bool bNewState, int tics, int now);

// [Kaori-Chani] The tics since a track's entry, held to its stay less the tics left, which a 1-tic
// loop's tics can't show and which a frozen actor's stay keeps (c44d9).
int ComputeEntryAge(const SnapEntryTrack& t, int tics, int now);

}} // namespace zx::netsnapshot

#endif // __SNAP_ENTRYAGE_COMPUTE_H__
