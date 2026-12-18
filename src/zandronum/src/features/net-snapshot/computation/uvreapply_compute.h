// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida
//
// Description: A mirror's own user-variable writes against the sets the server tells it: the log
// of its setter runs by server tic, the runs a set true at a tic needs again, whether the set
// waits for the mirror's clock, and whether a setter run is one the set already holds. Pure:
// ghostactor.cpp keeps each run's call by the slot this log gives it. And where a class's state
// parameters read one, which decides whose words travel (capture.cpp's UserVarWords).
//

#ifndef __SNAP_UVREAPPLY_COMPUTE_H__
#define __SNAP_UVREAPPLY_COMPUTE_H__

namespace zx { namespace netsnapshot {

// [Kaori-Chani] Where a class's state parameters read a user variable: in a state a mirror runs
// (a spawner's, a client mark's or a synced A_Jump's), only in other states, or nowhere.
enum
{
	SNAPUV_READS_NONE		= 0,
	SNAPUV_READS_ELSEWHERE	= 1,
	SNAPUV_READS_SPAWNER	= 2,
};

// [Kaori-Chani] The setter runs a mirror's log keeps, past which the oldest is dropped.
static const unsigned int SNAP_UV_LOG_MAX = 32;

// [Kaori-Chani] A mirror's setter runs, a ring of their server tics oldest first, and the newest
// tic a full log dropped, which a set from before it can't replay whole.
struct SnapUvLog
{
	int tic[SNAP_UV_LOG_MAX];
	unsigned int first;
	unsigned int count;
	bool bLost;
	int lostTic;
};

// [Kaori-Chani] The slots a set's replay runs again, oldest first, and whether a run it needed was
// dropped.
struct SnapUvReplay
{
	unsigned int slot[SNAP_UV_LOG_MAX];
	unsigned int count;
	bool bShort;
};

// [Kaori-Chani] Empties a log, as a new or remade mirror's.
void ComputeUvLogClear(SnapUvLog& log);

// [Kaori-Chani] Logs a setter run on server tic `tic` and gives its slot; a full log drops its
// oldest run for it, noting that run's tic.
unsigned int ComputeUvLogAdd(SnapUvLog& log, int tic);

// [Kaori-Chani] Applies a set true at `toldTic` to the log: the runs at or before it leave the
// front, and those later than it are the replay, oldest first, short if a dropped run was one.
void ComputeUvReplay(SnapUvLog& log, int toldTic, SnapUvReplay& out);

// [Kaori-Chani] Whether a set true at `toldTic` waits, the mirror's actions having run only
// through `mirrorTic`, short of it, so a read there sees no value from ahead of it.
bool ComputeUvHolds(int toldTic, int mirrorTic);

// [Kaori-Chani] Whether a mirror's setter runs on `runTic`: no set taken yet, or a tic later than
// the last set's, whose value holds the server's run of it.
bool ComputeUvRuns(bool bTold, int toldTic, int runTic);

}} // namespace zx::netsnapshot

#endif // __SNAP_UVREAPPLY_COMPUTE_H__
