// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The client's reconciliation errors summed for a harness, which reads them over the bridge's net.predict.

#ifndef __SNAP_PREDTALLY_COMPUTE_H__
#define __SNAP_PREDTALLY_COMPUTE_H__

namespace zx { namespace netsnapshot {

// [rc4l] The corrections compared since the tally was last cleared, those a map unit or more off, and the worst in each plane, in fixed units.
struct PredTally
{
	unsigned int Compared = 0;
	unsigned int Missed = 0;
	long long WorstXY = 0;
	long long WorstZ = 0;
};

// [rc4l] One correction added to the tally, given the server's position less the predicted one in fixed units, XY measured as the census does (Manhattan).
void ComputePredTallyAdd(PredTally &tally, long long dx, long long dy, long long dz);

}} // namespace zx::netsnapshot

#endif // __SNAP_PREDTALLY_COMPUTE_H__
