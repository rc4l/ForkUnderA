// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: tgtcensus_compute.h
//
// Description: The monster target census: on the server, how often a live
// monster's target changes between captures, by class; on a client, how often
// a CLIENTSIDE script reads an actor's target, by the actor's class, and
// whether that actor was a mirror and the target there. Pure: capture.cpp and
// ghostactor.cpp keep the tallies, and the reports print them.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_TGTCENSUS_COMPUTE_H__
#define __SNAP_TGTCENSUS_COMPUTE_H__

// [Kaori-Chani] A monster's target against the one it held at the last capture.
enum
{
	SNAPTGT_FIRST		= 0,	// no last capture of this actor
	SNAPTGT_SAME		= 1,
	SNAPTGT_ACQUIRED	= 2,	// none then, one now
	SNAPTGT_LOST		= 3,	// one then, none now
	SNAPTGT_SWITCHED	= 4,	// one then, another now
};

// [Kaori-Chani] One class's live monsters over a window: actor-tics, those with a target, and the
// target's changes.
struct SnapTargetTally
{
	unsigned int	tics;
	unsigned int	hunting;
	unsigned int	acquired;
	unsigned int	lost;
	unsigned int	switched;
};

// [Kaori-Chani] How a CLIENTSIDE script read an actor's target.
enum
{
	SNAPTGR_SETACTIVATOR	= 0,	// SetActivatorToTarget
	SNAPTGR_POINTER			= 1,	// SetActivator or SetPointer selecting AAPTR_TARGET
	SNAPTGR_TARGETTID		= 2,	// GetActorProperty or CheckActorProperty's APROP_TargetTID
	SNAPTGR_POINTEREQUAL	= 3,	// IsPointerEqual selecting AAPTR_TARGET
	SNAPTGR_KINDS			= 4,
};

// [Kaori-Chani] One class's target reads by CLIENTSIDE scripts over a window, by kind, those on a
// mirror, and those that found no target, on a mirror apart.
struct SnapScriptTargetTally
{
	unsigned int	reads[SNAPTGR_KINDS];
	unsigned int	onMirror;
	unsigned int	none;
	unsigned int	noneOnMirror;
};

namespace zx { namespace netsnapshot {

// [Kaori-Chani] A monster's target change, from whether it was captured before, whether it held a
// target then and now, and whether the two are the same actor.
int ComputeTargetChange( bool known, bool hadTarget, bool hasTarget, bool sameTarget );

// [Kaori-Chani] One live monster's capture tallied: its actor-tic, its target, and the change.
void ComputeTargetNote( SnapTargetTally & t, int change, bool hasTarget );

// [Kaori-Chani] The classes with a live monster, most switches first, then most acquired and lost,
// then the lower class id: at most outMax ids, outCount what it wrote.
void ComputeTargetTop( const SnapTargetTally * byClass, unsigned int count, unsigned int * out,
	unsigned int outMax, unsigned int & outCount );

// [Kaori-Chani] One read of an actor's target by a CLIENTSIDE script tallied.
void ComputeScriptTargetNote( SnapScriptTargetTally & t, int kind, bool onMirror, bool found );

// [Kaori-Chani] A class's reads of every kind.
unsigned int ComputeScriptTargetReads( const SnapScriptTargetTally & t );

// [Kaori-Chani] The classes with a read, most reads first, then the lower class id: at most outMax
// ids, outCount what it wrote.
void ComputeScriptTargetTop( const SnapScriptTargetTally * byClass, unsigned int count,
	unsigned int * out, unsigned int outMax, unsigned int & outCount );

}} // namespace zx::netsnapshot

#endif // __SNAP_TGTCENSUS_COMPUTE_H__
