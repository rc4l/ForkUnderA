// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: brcensus_compute.cpp
//
// Description: brcensus_compute.h's causes, lateness and tallies for the
// branch census.
//
//-----------------------------------------------------------------------------

#include "features/net-snapshot/computation/brcensus_compute.h"

int zx::netsnapshot::ComputeBranchCause( unsigned char bits )
{
	if ( bits & SNAPBRB_AJUMP )
		return SNAPBRC_AJUMP;
	if ( bits & SNAPBRB_REFIRE )
		return SNAPBRC_REFIRE;
	if ( bits & SNAPBRB_CHASE )
		return SNAPBRC_CHASE;
	if ( bits & SNAPBRB_JUMP )
		return SNAPBRC_JUMP;
	return SNAPBRC_OTHER;
}

int zx::netsnapshot::ComputeBranchLateTics( int branchTic, int sentTic, unsigned int pingMS,
	int ticRate )
{
	const int sent = ( sentTic > branchTic ) ? ( sentTic - branchTic ) : 0;
	return sent + (int)( ( (long long)pingMS * ticRate + 1000 ) / 2000 );
}

unsigned int zx::netsnapshot::ComputeBranchLateBucket( int lateTics )
{
	if ( lateTics <= 2 )
		return ( lateTics < 0 ) ? 0 : (unsigned int)lateTics;
	if ( lateTics <= 4 )
		return 3;
	return ( lateTics <= 8 ) ? 4 : 5;
}

void zx::netsnapshot::ComputeBranchArrive( SnapBranchArrival & a, int cause, int lateTics )
{
	if ( ( cause < 0 ) || ( cause >= SNAPBRC_CAUSES ) )
		cause = SNAPBRC_OTHER;
	++a.late[ComputeBranchLateBucket( lateTics )];
	a.lateSum[cause] += ( lateTics > 0 ) ? (unsigned int)lateTics : 0;
	++a.sent[cause];
}

unsigned int zx::netsnapshot::ComputeBranchTotal( const SnapBranchTally & t )
{
	unsigned int n = 0;
	for ( int c = 0; c < SNAPBRC_CAUSES; ++c )
		n += t.byCause[c];
	return n;
}

int zx::netsnapshot::ComputeBranchMainCause( const SnapBranchTally & t )
{
	int best = 0;
	for ( int c = 1; c < SNAPBRC_CAUSES; ++c )
		if ( t.byCause[c] > t.byCause[best] )
			best = c;
	return best;
}

void zx::netsnapshot::ComputeBranchTop( const SnapBranchTally * byClass, unsigned int count,
	unsigned int * out, unsigned int outMax, unsigned int & outCount )
{
	outCount = 0;
	if ( ( byClass == nullptr ) || ( out == nullptr ) || ( outMax == 0 ) )
		return;

	// [Kaori-Chani] By insertion into a list held at outMax, as ComputeIdCensusTop's, most
	// branches first and the lower id on a tie.
	for ( unsigned int c = 0; c < count; ++c )
	{
		const unsigned int n = ComputeBranchTotal( byClass[c] );
		if ( n == 0 )
			continue;
		unsigned int at = outCount;
		while ( ( at > 0 ) && ( n > ComputeBranchTotal( byClass[out[at - 1]] ) ) )
			--at;
		if ( at == outMax )
			continue;
		const unsigned int last = ( outCount < outMax ) ? outCount++ : outMax - 1;
		for ( unsigned int k = last; k > at; --k )
			out[k] = out[k - 1];
		out[at] = c;
	}
}
