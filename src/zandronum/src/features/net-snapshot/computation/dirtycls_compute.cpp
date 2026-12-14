// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: dirtycls_compute.cpp
//
// Description: The dirty census by class's pure helpers (see
// dirtycls_compute.h).
//
//-----------------------------------------------------------------------------

#include "features/net-snapshot/computation/dirtycls_compute.h"

void zx::netsnapshot::ComputeDirtyClassNote( SnapDirtyClassTally & t, unsigned int grpMask,
	const unsigned int * grpBytes )
{
	++t.records;
	for ( unsigned int g = 0; g < SNAPDC_GROUPS; ++g )
	{
		if ( ( grpMask & ( 1u << g ) ) == 0 )
			continue;
		const unsigned int n = ( grpBytes != nullptr ) ? grpBytes[g] : 0;
		++t.grpRecs[g];
		t.grpBytes[g] += n;
		t.bytes += n;
	}
}

const char * zx::netsnapshot::ComputeDirtyGroupName( int g )
{
	static const char * const s_names[SNAPDC_GROUPS] = { "pos", "posz", "ang", "velmisc",
		"appear", "render", "health", "tid", "flags", "size", "floorclip", "target", "fade" };
	return ( ( g < 0 ) || ( g >= SNAPDC_GROUPS ) ) ? "?" : s_names[g];
}

int zx::netsnapshot::ComputeDirtyClassTopGroup( const SnapDirtyClassTally & t )
{
	int best = -1;
	for ( unsigned int g = 0; g < SNAPDC_GROUPS; ++g )
	{
		if ( t.grpRecs[g] == 0 )
			continue;
		if ( ( best < 0 ) || ( t.grpBytes[g] > t.grpBytes[best] ) )
			best = (int)g;
	}
	return best;
}

void zx::netsnapshot::ComputeDirtyClassTop( const SnapDirtyClassTally * byClass,
	unsigned int count, unsigned int * out, unsigned int outMax, unsigned int & outCount )
{
	outCount = 0;
	if ( ( byClass == nullptr ) || ( out == nullptr ) || ( outMax == 0 ) )
		return;

	// [Kaori-Chani] By insertion into a list held at outMax, as ComputeBranchTop's, most bytes
	// first and the lower id on a tie.
	for ( unsigned int c = 0; c < count; ++c )
	{
		if ( byClass[c].records == 0 )
			continue;
		const unsigned int n = byClass[c].bytes;
		unsigned int at = outCount;
		while ( ( at > 0 ) && ( n > byClass[out[at - 1]].bytes ) )
			--at;
		if ( at == outMax )
			continue;
		const unsigned int last = ( outCount < outMax ) ? outCount++ : outMax - 1;
		for ( unsigned int k = last; k > at; --k )
			out[k] = out[k - 1];
		out[at] = c;
	}
}
