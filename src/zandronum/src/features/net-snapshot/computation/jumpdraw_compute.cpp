// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: jumpdraw_compute.cpp
//
// Description: The synced A_Jump draw's pure helpers (see jumpdraw_compute.h).
//
//-----------------------------------------------------------------------------

#include "features/net-snapshot/computation/jumpdraw_compute.h"

unsigned int zx::netsnapshot::ComputeJumpDraw( unsigned int id, int tic, unsigned int call,
	unsigned int draw )
{
	// [Kaori-Chani] The smoke's mix under other salts, so a smoker's draws and puffs differ.
	unsigned int h = ( id * 0x9E3779B1u ) ^ ( (unsigned int)tic * 0x85EBCA77u )
		^ ( ( call * 2u + draw + 1u ) * 0x27D4EB2Fu ) ^ 0x165667B1u;
	h ^= h >> 15;
	h *= 0x2C1B3C6Du;
	h ^= h >> 12;
	h *= 0x297A2D39u;
	h ^= h >> 15;
	return h & 255u;
}

int zx::netsnapshot::ComputeJumpPick( int count, int maxchance, unsigned int chanceDraw,
	unsigned int pickDraw )
{
	if ( ( count < 2 ) || ( ( maxchance < 256 ) && ( (int)chanceDraw >= maxchance ) ) )
		return 0;
	return 2 + ( ( count == 2 ) ? 0 : (int)( pickDraw % (unsigned int)( count - 1 ) ) );
}

unsigned int zx::netsnapshot::ComputeJumpRoll( unsigned int id, int tic, unsigned int call,
	unsigned int roll, unsigned int mod )
{
	if ( mod == 0 )
		return 0;
	unsigned int h = ( id * 0x9E3779B1u ) ^ ( (unsigned int)tic * 0x85EBCA77u )
		^ ( call * 0x27D4EB2Fu ) ^ ( ( roll + 1u ) * 0x7FEB352Du ) ^ 0x3C6EF372u;
	h ^= h >> 16;
	h *= 0x846CA68Bu;
	h ^= h >> 13;
	h *= 0x2C1B3C6Du;
	h ^= h >> 16;
	return h % mod;
}

unsigned int zx::netsnapshot::ComputeJumpCall( int & slotTic, unsigned char & slotCalls, int tic )
{
	if ( slotTic != tic )
	{
		slotTic = tic;
		slotCalls = 0;
	}
	const unsigned int call = slotCalls;
	if ( slotCalls < 255 )
		++slotCalls;
	return call;
}

int zx::netsnapshot::ComputeFrameJumpCalls( bool bJump, bool bBlockNumbered, int blockJumps )
{
	return bJump ? 1 : ( ( bBlockNumbered ? 1 : 0 ) + blockJumps );
}

void zx::netsnapshot::ComputeSkipJumpCalls( int & slotTic, unsigned char & slotCalls, int tic,
	int calls )
{
	for ( int k = 0; k < calls; ++k )
		ComputeJumpCall( slotTic, slotCalls, tic );
}
