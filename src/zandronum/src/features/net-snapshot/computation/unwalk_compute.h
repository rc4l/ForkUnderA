// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: unwalk_compute.h
//
// Description: The unwalkable census: why appearance suppression could not
// withhold a record, by class, which of AppearDerivable's exits or the walk's
// flags stopped it, or a walk that landed elsewhere. Pure: capture.cpp keeps
// the tallies, and report.cpp prints them.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_UNWALK_COMPUTE_H__
#define __SNAP_UNWALK_COMPUTE_H__

// [Kaori-Chani] Why a decision was not derivable, SNAPUW_NONE for one that was.
enum
{
	SNAPUW_NONE		= -1,
	SNAPUW_STATE	= 0,	// a state or class the walk cannot resolve
	SNAPUW_PHASE	= 1,	// the client's phase is 255, unknown or infinite
	SNAPUW_NOBASE	= 2,	// no earlier appearance to walk from, or none since
	SNAPUW_LATE		= 3,	// past SNAP_APPEAR_MAX_TICS since the last appearance
	SNAPUW_END		= 4,	// the chain ends before the elapsed tics
	SNAPUW_RNG		= 5,	// crossed a random duration and nothing else
	SNAPUW_RNGSCALED = 6,	// crossed a random duration and a Fast/Slow state
	SNAPUW_SCALED	= 7,	// crossed a Fast/Slow state
	SNAPUW_HELD		= 8,	// stopped on a state it can never leave
	SNAPUW_CAPPED	= 9,	// hit the walk's step bound
	SNAPUW_DIVERGED	= 10,	// walked cleanly and landed elsewhere
	SNAPUW_REASONS	= 11,
};

// [Kaori-Chani] One class's appearance decisions over a window, and the underivable by reason.
struct SnapUnwalkTally
{
	unsigned int	decisions;
	unsigned int	byReason[SNAPUW_REASONS];
};

namespace zx { namespace netsnapshot {

// [Kaori-Chani] A walk's reason from where it ended and what it crossed: held, capped and a chain
// end first, as a synced draw fixes none of them, then a random duration, then Fast/Slow.
int ComputeUnwalkWalkReason( bool bLanded, bool bRng, bool bScaled, bool bHeld, bool bCapped );

// [Kaori-Chani] A reason's name for the report and fua_snap_unwalkable, or "?" for none.
const char * ComputeUnwalkReasonName( int reason );

// [Kaori-Chani] One decision of a class, with its reason or SNAPUW_NONE.
void ComputeUnwalkNote( SnapUnwalkTally & t, int reason );

// [Kaori-Chani] A class's underivable decisions, of every reason.
unsigned int ComputeUnwalkCount( const SnapUnwalkTally & t );

// [Kaori-Chani] The reason a class's underivable decisions have most, the first on a tie, or
// SNAPUW_NONE for none.
int ComputeUnwalkMainReason( const SnapUnwalkTally & t );

// [Kaori-Chani] The classes with an underivable decision, most first, then the lower class id: at
// most outMax ids, outCount what it wrote.
void ComputeUnwalkTop( const SnapUnwalkTally * byClass, unsigned int count, unsigned int * out,
	unsigned int outMax, unsigned int & outCount );

}} // namespace zx::netsnapshot

#endif // __SNAP_UNWALK_COMPUTE_H__
