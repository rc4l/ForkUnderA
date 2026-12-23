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
// monster's frames). The deepest class depth's offset runs on into its
// parents' states, for a mod whose shared states sit further up. Pure:
// capture.cpp resolves the classes and the number.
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

// [MGOOOOOO] The code for a state of `type` or a class it comes from, or -1 past the layout or for a state none owns; ops gives a class's Parent, its state count (States) and the state's place among them (Offset, -1 where it owns it not).
template <class Type, class Ops>
int ComputeStateCodeForChain(const StateCodeLayout &layout, const Type *type, const Ops &ops)
{
	const unsigned int deepest = ComputeStateCodeMaxDepth(layout);
	unsigned int depth = 0;
	for (long passed = 0; type != nullptr; type = ops.Parent(type))
	{
		const long offset = ops.Offset(type);
		if (offset >= 0)
			return ComputeStateCodeForClass(layout, depth, passed + offset);
		if (depth < deepest)
			++depth;
		else
			passed += ops.States(type);
	}
	return -1;
}

// [MGOOOOOO] The class a class code names, `type` or one it comes from, and the state's place among its states in `offset`; null for none.
template <class Type, class Ops>
const Type *ComputeStateCodeOwner(const StateCodeLayout &layout, const Type *type, unsigned int code, const Ops &ops, long *offset)
{
	const unsigned int deepest = ComputeStateCodeMaxDepth(layout);
	const unsigned int named = code >> layout.offsetBits;
	long left = (long)(code & ((1u << layout.offsetBits) - 1));
	for (unsigned int depth = 0; type != nullptr; type = ops.Parent(type))
	{
		if (depth < named)
		{
			++depth;
			continue;
		}
		if (left < ops.States(type))
		{
			*offset = left;
			return type;
		}
		if (named != deepest)
			return nullptr;
		left -= ops.States(type);
	}
	return nullptr;
}

// [Doruk-Aksoy] The code for DeHackEd frame `frame`, or -1 for none or one past the layout (all ones stays unused).
int ComputeStateCodeForDehFrame(const StateCodeLayout &layout, int frame);

// [Doruk-Aksoy] Whether `code` names a DeHackEd frame, its number in `frame`.
bool ComputeStateCodeDehFrame(const StateCodeLayout &layout, unsigned int code, int *frame);

}} // namespace zx::netsnapshot

#endif
