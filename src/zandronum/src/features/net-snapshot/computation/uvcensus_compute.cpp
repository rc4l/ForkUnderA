// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: uvcensus_compute.cpp
//
// Description: uvcensus_compute.h's shapes and tallies for the user-variable
// census.
//
//-----------------------------------------------------------------------------

#include "features/net-snapshot/computation/uvcensus_compute.h"

int zx::netsnapshot::ComputeUserVarShape( bool isFloat, double before, double after )
{
	if ( before == after )
		return SNAPUV_SAME;
	const double moved = ( after > before ) ? ( after - before ) : ( before - after );
	const double step = isFloat ? SNAPUV_STEP_FLOAT : SNAPUV_STEP_INT;
	return ( moved <= step ) ? SNAPUV_STEP : SNAPUV_JUMP;
}

unsigned char zx::netsnapshot::ComputeUserVarNote( unsigned char ticMarks, int source, int shape,
	SnapUserVarTally & t )
{
	++t.writes[source][shape];
	if ( ( ticMarks & SNAPUV_TIC_WROTE ) == 0 )
	{
		++t.wroteTics;
		ticMarks |= SNAPUV_TIC_WROTE;
	}
	if ( ( shape != SNAPUV_SAME ) && ( ( ticMarks & SNAPUV_TIC_CHANGED ) == 0 ) )
	{
		++t.changedTics;
		ticMarks |= SNAPUV_TIC_CHANGED;
	}
	return ticMarks;
}

unsigned int zx::netsnapshot::ComputeUserVarCount( const SnapUserVarTally & t, int source,
	int shape )
{
	unsigned int n = 0;
	for ( int s = 0; s < SNAPUV_SOURCES; ++s )
		for ( int k = 0; k < SNAPUV_SHAPES; ++k )
			if ( ( ( source < 0 ) || ( source == s ) ) && ( ( shape < 0 ) || ( shape == k ) ) )
				n += t.writes[s][k];
	return n;
}

// [Kaori-Chani] A class's writes that changed a value.
static unsigned int UserVarChanged( const SnapUserVarTally & t )
{
	return zx::netsnapshot::ComputeUserVarCount( t, -1, SNAPUV_STEP )
		+ zx::netsnapshot::ComputeUserVarCount( t, -1, SNAPUV_JUMP );
}

// [Kaori-Chani] Whether class a sorts before class b: most actor-tics changed, most changes, then
// lower id.
static bool UserVarTallyBefore( const SnapUserVarTally & a, unsigned int aId,
	const SnapUserVarTally & b, unsigned int bId )
{
	if ( a.changedTics != b.changedTics )
		return a.changedTics > b.changedTics;
	if ( UserVarChanged( a ) != UserVarChanged( b ) )
		return UserVarChanged( a ) > UserVarChanged( b );
	return aId < bId;
}

void zx::netsnapshot::ComputeUserVarTop( const SnapUserVarTally * byClass, unsigned int count,
	unsigned int * out, unsigned int outMax, unsigned int & outCount )
{
	outCount = 0;
	if ( ( byClass == nullptr ) || ( out == nullptr ) || ( outMax == 0 ) )
		return;

	// [Kaori-Chani] By insertion into a list held at outMax, as ComputeIdCensusTop's.
	for ( unsigned int c = 0; c < count; ++c )
	{
		const SnapUserVarTally & t = byClass[c];
		if ( t.wroteTics == 0 )
			continue;
		unsigned int at = outCount;
		while ( ( at > 0 ) && UserVarTallyBefore( t, c, byClass[out[at - 1]], out[at - 1] ) )
			--at;
		if ( at == outMax )
			continue;
		const unsigned int last = ( outCount < outMax ) ? outCount++ : outMax - 1;
		for ( unsigned int k = last; k > at; --k )
			out[k] = out[k - 1];
		out[at] = c;
	}
}
