// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Doruk-Aksoy
//
// Filename: inflight_compute.h
//
// Description: Whether an id's enter is still in a client's unacked frames,
// so a ref to an old actor may go to a client that has not acked it yet.
// Pure: clienttrack.cpp decides by it.
//
//-----------------------------------------------------------------------------

#ifndef ZX_INFLIGHT_COMPUTE_H
#define ZX_INFLIGHT_COMPUTE_H

namespace zx { namespace netsnapshot {

// [Doruk-Aksoy] Whether a client's newest record for `id` in its unacked frames (oldest first, each with `lost`, `records` and their `id`, `left`, `entered`) is an enter, a frame proven lost skipped.
template <typename Frame>
bool ComputeEnterInFlight(const Frame *frames, unsigned int count, unsigned int id)
{
	for (unsigned int f = count; f-- > 0; )
	{
		const Frame &frame = frames[f];
		if (frame.lost)
			continue;
		for (unsigned int r = frame.records.Size(); r-- > 0; )
		{
			if (frame.records[r].id != id)
				continue;
			if (frame.records[r].left)
				return false;
			if (frame.records[r].entered)
				return true;
		}
	}
	return false;
}

}} // namespace zx::netsnapshot

#endif
