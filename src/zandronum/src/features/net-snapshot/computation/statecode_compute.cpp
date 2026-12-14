// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Doruk-Aksoy
//
// Filename: statecode_compute.cpp
//
// Description: See statecode_compute.h.
//
//-----------------------------------------------------------------------------

#include "statecode_compute.h"

namespace zx { namespace netsnapshot {

static unsigned int statecode_TopDepth(const StateCodeLayout &layout)
{
	return (1u << layout.depthBits) - 1;
}

static unsigned int statecode_OffsetMask(const StateCodeLayout &layout)
{
	return (1u << layout.offsetBits) - 1;
}

unsigned int ComputeStateCodeMaxDepth(const StateCodeLayout &layout)
{
	return statecode_TopDepth(layout) - 1;
}

int ComputeStateCodeForClass(const StateCodeLayout &layout, unsigned int depth, long offset)
{
	if ((depth > ComputeStateCodeMaxDepth(layout)) || (offset < 0)
		|| (offset > (long)statecode_OffsetMask(layout)))
		return -1;
	return (int)((depth << layout.offsetBits) | (unsigned int)offset);
}

int ComputeStateCodeForDehFrame(const StateCodeLayout &layout, int frame)
{
	if ((frame < 0) || (frame >= (int)statecode_OffsetMask(layout)))
		return -1;
	return (int)((statecode_TopDepth(layout) << layout.offsetBits) | (unsigned int)frame);
}

bool ComputeStateCodeDehFrame(const StateCodeLayout &layout, unsigned int code, int *frame)
{
	const unsigned int offset = code & statecode_OffsetMask(layout);
	if (((code >> layout.offsetBits) != statecode_TopDepth(layout)) || (offset == statecode_OffsetMask(layout)))
		return false;
	*frame = (int)offset;
	return true;
}

}} // namespace zx::netsnapshot
