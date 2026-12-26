// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida
//
// Description: The decisions about an actor's end, a record that says its server destroyed it:
// whether a mirror runs its Death now, and from when it is hidden. Pure: ghostactor.cpp asks it.
//

#ifndef __SNAP_ENDED_COMPUTE_H__
#define __SNAP_ENDED_COMPUTE_H__

namespace zx { namespace netsnapshot {

// [Kaori-Chani] Whether a mirror runs its actor's last chain on this visit: not while it is still
// drawn on its way from the muzzle, and once for an occupant, by its generation, however late.
bool ComputeEndRuns(bool bArrives, bool bRanOne, unsigned int ranGen, unsigned int gen);

// [Kaori-Chani] Whether a mirror at its actor's end is hidden: once it is off its way from the
// muzzle and the render time has reached the place its actor ended at.
bool ComputeEndHides(bool bArrives, unsigned int posAheadMS);

// [Kaori-Chani] Whether a server keeps a last record of an actor it destroys: where a flight no
// capture carried would go untold, or a Death begun this tic and over, that its mirrors would run.
bool ComputeEndKept(bool bCarried, bool bFlown, bool bDiedNow, bool bRuns);

// [Kaori-Chani] The captures a kept record goes on in once every client has it, for the flight to
// be drawn to its hit before the leave, and the most it is held for one that hasn't.
#define SNAP_END_LINGER	4
#define SNAP_END_HOLD	35

// [Kaori-Chani] Whether a kept record is done with, made of `captures` with `told` of them since
// every client it is for had it.
bool ComputeEndDrops(unsigned int captures, unsigned int told);

// [Kaori-Chani] The spawn age a kept record tells at `now`: as any record's, but held to `most`
// for one that tells a flight, which a client would otherwise not draw.
unsigned char ComputeEndSpawnAge(int now, int spawnTic, bool bFlown, int most);

}} // namespace zx::netsnapshot

#endif // __SNAP_ENDED_COMPUTE_H__
