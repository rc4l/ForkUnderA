// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: freeze_compute.h
//
// Description: Which tics a time freezer held the level on: the history each
// side keeps by server tic, the record's bits, when a client needs one, and
// what a mirror's walk, a state's end and a flight's age leave out. Pure:
// capture.cpp and clienttrack.cpp hold the server's history, entities.cpp the
// told one, and ghostactor.cpp those its mirrors and its level go by.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_FREEZE_COMPUTE_H__
#define __SNAP_FREEZE_COMPUTE_H__

namespace zx { namespace netsnapshot {

// [Kaori-Chani] The tics a history holds, a power of two past a powerup's 12 seconds, and the tics
// a record tells, its own first.
static const int SNAP_FREEZE_TICS = 1024;
static const int SNAP_FREEZE_BITS = 32;
// [Kaori-Chani] The tics a walk's skip too many may stay unpaid before it is forgotten.
static const int SNAP_FREEZE_OWED = 64;

// [Kaori-Chani] Each tic's count of the frozen ones up to it, so a span's is one subtraction; the
// tics past `last` are as it was, and those before `first` read as not frozen.
struct SnapFreezeHist
{
	bool	bHave;
	int		first;
	int		last;
	int		count[SNAP_FREEZE_TICS];
};

void ComputeFreezeReset(SnapFreezeHist& h);

// [Kaori-Chani] Whether `tic` was frozen, and how many of the tics past `from` to `to` were.
bool ComputeFreezeFrozen(const SnapFreezeHist& h, int tic);
int ComputeFreezeCount(const SnapFreezeHist& h, int from, int to);

// [Kaori-Chani] Notes a tic as it runs, any skipped since the last as that was; one already noted
// stands, and one a whole history away starts over.
void ComputeFreezeNote(SnapFreezeHist& h, int tic, bool bFrozen);

// [Kaori-Chani] A record's bits, bit 0 its own tic and each next one a tic before, and a client's
// history taking them over what it held or guessed, whichever order records come in.
unsigned int ComputeFreezeMask(const SnapFreezeHist& h, int tic);
void ComputeFreezeTake(SnapFreezeHist& h, int tic, unsigned int mask);

// [Kaori-Chani] Whether a client told up to `toldTic`, and guessing each later tic as that one was,
// is wrong about any up to `now`.
bool ComputeFreezeSends(const SnapFreezeHist& h, int toldTic, bool bToldFrozen, int now);

// [Kaori-Chani] What a walk owed up to `from`: frozen tics it still has to skip, or below 0 those
// it skipped too many.
struct SnapFreezeDebt
{
	int		from;
	int		owed;
};

// [Kaori-Chani] Whether the level skips `tic` as its clock first passes it: as told or guessed,
// but for earlier guesses the server has since told otherwise, each paid back by a tic.
// A tic run that the server froze is owed till the thaw, as no tic of the freeze can pay for it;
// what was skipped too many is forgotten once SNAP_FREEZE_OWED tics went by with it unpaid.
bool ComputeFreezeWalk(const SnapFreezeHist& told, const SnapFreezeHist& walked, int tic,
	SnapFreezeDebt& debt);
// [Kaori-Chani] The tic before the first of its last SNAP_FREEZE_OWED that `walked` took otherwise
// than the server has told since, its last where there is none.
int ComputeFreezeDiffers(const SnapFreezeHist& told, const SnapFreezeHist& walked);
// [Kaori-Chani] The frozen tics past `from` to `to` that a walk ran, less those it skipped and the
// server ran, and a frame's tics put right by them, one that ran out still to end.
int ComputeFreezeOwed(const SnapFreezeHist& told, const SnapFreezeHist& walked, int from, int to);
int ComputeFreezeMended(int tics, int owed);
// [Kaori-Chani] Takes the tics past `from` as told.
void ComputeFreezeRetake(SnapFreezeHist& walked, const SnapFreezeHist& told, int from);
// [Kaori-Chani] Whether a mirror skips its step on `tic`: as the mirrors walked it, or as told.
bool ComputeFreezeStep(const SnapFreezeHist& walked, const SnapFreezeHist& told, int tic);

// [Kaori-Chani] A state's end put back by the tics past `floorTic` it was frozen on, up to `clock`;
// -1, a state with no end, stays.
int ComputeFreezeLeaves(const SnapFreezeHist& h, int floorTic, int leaves, int clock);

// [Kaori-Chani] The part of an age, in ms from the start of `firstTic`, that was frozen, the tic it
// ends inside by its share.
unsigned int ComputeFreezeAgeMS(const SnapFreezeHist& h, int firstTic, unsigned int ageMS,
	int ticRate);

// [Kaori-Chani] The tics of the `elapsed` ending on `newestTic` that ran; a span no history holds,
// such as none sent, stays as it is.
unsigned int ComputeFreezeThawed(const SnapFreezeHist& h, unsigned int elapsed, int newestTic);

// [Kaori-Chani] Whether an actor moves through a freeze, as AActor::Tick decides it.
bool ComputeFreezeExempt(bool bNoTimeFreeze, bool bPlayer, bool bHoldsFreezer, bool bSpectating);

}} // namespace zx::netsnapshot

#endif
