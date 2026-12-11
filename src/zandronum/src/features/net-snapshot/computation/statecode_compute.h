// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Doruk-Aksoy
//
// Filename: statecode_compute.h
//
// Description: The state codes a snapshot record and a cosmetic event name a
// frame by: a class-chain depth over an offset into that class's states, the
// top depth naming a DeHackEd frame number instead, for a frame no class in
// the actor's chain owns (DSDHacked's pool, a patch borrowing another
// monster's frames). Pure: capture.cpp and ghostactor.cpp resolve the class
// and the number.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_STATECODE_COMPUTE_H__
#define __SNAP_STATECODE_COMPUTE_H__

namespace zx { namespace netsnapshot {

// [Doruk-Aksoy] A code's layout: depth bits over offset bits, 16 in all.
struct StateCodeLayout
{
	unsigned int depthBits;
	unsigned int offsetBits;
};

// [Doruk-Aksoy] The record's qstate (0xFFFF its unknown marker) and the cosmetic event's state code.
static constexpr StateCodeLayout kQStateLayout = { 3, 13 };
static constexpr StateCodeLayout kCosStateLayout = { 4, 12 };

// [Doruk-Aksoy] The deepest owner a code names by class, the top depth being the DeHackEd one.
unsigned int ComputeStateCodeMaxDepth(const StateCodeLayout &layout);

// [Doruk-Aksoy] The code for an owner `depth` up the chain at `offset`, or -1 past the layout.
int ComputeStateCodeForClass(const StateCodeLayout &layout, unsigned int depth, long offset);

// [Doruk-Aksoy] The code for DeHackEd frame `frame`, or -1 for none or one past the layout (all ones stays unused).
int ComputeStateCodeForDehFrame(const StateCodeLayout &layout, int frame);

// [Doruk-Aksoy] Whether `code` names a DeHackEd frame, its number in `frame`.
bool ComputeStateCodeDehFrame(const StateCodeLayout &layout, unsigned int code, int *frame);

}} // namespace zx::netsnapshot

#endif
