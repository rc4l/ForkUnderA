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

// [Kaori-Chani] The tics since an entry noted on `notedTic`, as a capture on `now` dates it: the
// note's tic ran before the capture, so a note on the tic just run is on time (c44d10).
int ComputeNotedAge(int notedTic, int now);

// [Kaori-Chani] A capture's age for a state, its noted entry's where SetState noted it, else the
// track's, which a capture once per SERVER_Tick sees only every few tics (c44d10).
int ComputeStampedAge(bool bNoted, int notedTic, const SnapEntryTrack& t, int tics, int now);

// [Kaori-Chani] Whether a note on `notedTic` came after a capture on `lastTic`, which ran before
// that tic did, so the state held at both was entered again between them (c44d10).
bool ComputeNotedSince(bool bNoted, int notedTic, int lastTic);

// [Kaori-Chani] An actor's spawn tic as a capture's track holds it, the tic its noted spawn ran
// on, where it first ticked as a fresh thinker, else the capture's own (c44d14).
int ComputeNotedSpawnTic(bool bNoted, int notedTic, int now);

// [Kaori-Chani] The tic a reader dates an enter's spawn to: `spawnAge` tics back, or for the 0 that
// tells none, its own tic for an actor no older than its state, else `horizon` and one more, as a
// state entered before that tic is an old actor's.
int ComputeEnterSpawnTic(int enterTic, int spawnAge, int appearAge, int horizon);

// [Kaori-Chani] The tics past its spawn's or branch's tic a capture still sends a chain head's
// age, a second, as the spawn age's horizon (c44d15).
static const int SNAP_HEAD_HORIZON = 35;

// [MGOOOOOO] Whether a capture tells an actor's chain head: a dying one's, or that of a state it was given on the tic it spawned, which no record shows it before.
bool ComputeTellsHead(bool bDying, int headTic, int spawnTic);

// [Kaori-Chani] The age a capture sends for a told chain head left for a later state, its
// tics since `headTic` plus one, else 0, none: past the horizon or still held (c44d15, v47).
int ComputeHeadAge(bool bTells, bool bNoted, bool bOnHead, int headTic, int now);

// [Kaori-Chani] Whether a record tells a state again as entered anew, later than the last told, one
// at rest, held, or whose age stands at its cap being dated later each time without that.
bool ComputeStateToldAgain(bool bSame, int wasEntry, int entry, bool bRests, bool bHeld,
	bool bAgeCapped);

}} // namespace zx::netsnapshot

#endif // __SNAP_ENTRYAGE_COMPUTE_H__
