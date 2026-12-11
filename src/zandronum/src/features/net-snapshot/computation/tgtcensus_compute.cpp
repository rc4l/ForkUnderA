// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: tgtcensus_compute.cpp
//
// Description: tgtcensus_compute.h's changes and tallies for the monster
// target census.
//
//-----------------------------------------------------------------------------

#include "features/net-snapshot/computation/tgtcensus_compute.h"

int zx::netsnapshot::ComputeTargetChange( bool known, bool hadTarget, bool hasTarget,
	bool sameTarget )
{
	if ( known == false )
		return SNAPTGT_FIRST;
	if ( hadTarget && hasTarget )
		return sameTarget ? SNAPTGT_SAME : SNAPTGT_SWITCHED;
	if ( hadTarget )
		return SNAPTGT_LOST;
	return hasTarget ? SNAPTGT_ACQUIRED : SNAPTGT_SAME;
}

void zx::netsnapshot::ComputeTargetNote( SnapTargetTally & t, int change, bool hasTarget )
{
	++t.tics;
	if ( hasTarget )
		++t.hunting;
	if ( change == SNAPTGT_ACQUIRED )
		++t.acquired;
	else if ( change == SNAPTGT_LOST )
		++t.lost;
	else if ( change == SNAPTGT_SWITCHED )
		++t.switched;
}

void zx::netsnapshot::ComputeScriptTargetNote( SnapScriptTargetTally & t, int kind,
	bool onMirror, bool found )
{
	++t.reads[kind];
	if ( onMirror )
		++t.onMirror;
	if ( found == false )
	{
		++t.none;
		if ( onMirror )
			++t.noneOnMirror;
	}
}

unsigned int zx::netsnapshot::ComputeScriptTargetReads( const SnapScriptTargetTally & t )
{
	unsigned int n = 0;
	for ( int k = 0; k < SNAPTGR_KINDS; ++k )
		n += t.reads[k];
	return n;
}

// [Kaori-Chani] Whether class a sorts before class b: most switches, most acquired and lost, then
// lower id.
static bool TargetBefore( const SnapTargetTally & a, unsigned int aId, const SnapTargetTally & b,
	unsigned int bId )
{
	if ( a.switched != b.switched )
		return a.switched > b.switched;
	if ( ( a.acquired + a.lost ) != ( b.acquired + b.lost ) )
		return ( a.acquired + a.lost ) > ( b.acquired + b.lost );
	return aId < bId;
}

// [Kaori-Chani] Whether class a sorts before class b: most reads, then lower id.
static bool ScriptTargetBefore( const SnapScriptTargetTally & a, unsigned int aId,
	const SnapScriptTargetTally & b, unsigned int bId )
{
	const unsigned int na = zx::netsnapshot::ComputeScriptTargetReads( a );
	const unsigned int nb = zx::netsnapshot::ComputeScriptTargetReads( b );
	if ( na != nb )
		return na > nb;
	return aId < bId;
}

// [Kaori-Chani] Class c into a list held at outMax by insertion, as ComputeIdCensusTop's, which
// drops whatever sorts last.
template <class T>
static void TopInsert( const T * byClass, unsigned int c,
	bool ( *before )( const T &, unsigned int, const T &, unsigned int ), unsigned int * out,
	unsigned int outMax, unsigned int & outCount )
{
	unsigned int at = outCount;
	while ( ( at > 0 ) && before( byClass[c], c, byClass[out[at - 1]], out[at - 1] ) )
		--at;
	if ( at == outMax )
		return;
	const unsigned int last = ( outCount < outMax ) ? outCount++ : outMax - 1;
	for ( unsigned int k = last; k > at; --k )
		out[k] = out[k - 1];
	out[at] = c;
}

void zx::netsnapshot::ComputeTargetTop( const SnapTargetTally * byClass, unsigned int count,
	unsigned int * out, unsigned int outMax, unsigned int & outCount )
{
	outCount = 0;
	if ( ( byClass == nullptr ) || ( out == nullptr ) || ( outMax == 0 ) )
		return;
	for ( unsigned int c = 0; c < count; ++c )
		if ( byClass[c].tics > 0 )
			TopInsert( byClass, c, TargetBefore, out, outMax, outCount );
}

void zx::netsnapshot::ComputeScriptTargetTop( const SnapScriptTargetTally * byClass,
	unsigned int count, unsigned int * out, unsigned int outMax, unsigned int & outCount )
{
	outCount = 0;
	if ( ( byClass == nullptr ) || ( out == nullptr ) || ( outMax == 0 ) )
		return;
	for ( unsigned int c = 0; c < count; ++c )
		if ( ComputeScriptTargetReads( byClass[c] ) > 0 )
			TopInsert( byClass, c, ScriptTargetBefore, out, outMax, outCount );
}
