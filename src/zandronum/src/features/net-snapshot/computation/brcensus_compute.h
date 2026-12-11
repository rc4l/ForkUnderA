// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: brcensus_compute.h
//
// Description: The branch census: what made a captured actor leave its
// state's default chain, by class, and how late on the game clock each
// branch reaches a client the entity is present for, from the branch's tic
// to the first record that carries its state, plus half the client's ping.
// Pure: capture.cpp and clienttrack.cpp keep the stamps and tallies, and
// report.cpp prints them.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_BRCENSUS_COMPUTE_H__
#define __SNAP_BRCENSUS_COMPUTE_H__

// [Kaori-Chani] What an actor did since its last capture that can leave the default chain.
enum
{
	SNAPBRB_AJUMP	= 0x01,		// A_Jump's draw jumped
	SNAPBRB_REFIRE	= 0x02,		// a refire's stop, of A_MonsterRefire and the three like it
	SNAPBRB_CHASE	= 0x04,		// A_Chase's missile or melee check
	SNAPBRB_JUMP	= 0x08,		// any other jump through DoJump
};

// [Kaori-Chani] A branch's cause, the first of these its bits hold: a refire's jump goes through
// DoJump too, so a plain jump comes after the actions that make one.
enum
{
	SNAPBRC_AJUMP	= 0,
	SNAPBRC_REFIRE	= 1,
	SNAPBRC_CHASE	= 2,
	SNAPBRC_JUMP	= 3,
	SNAPBRC_OTHER	= 4,
	SNAPBRC_CAUSES	= 5,
};

// [Kaori-Chani] A branch's lateness at a client in tics: 0, 1, 2, 3-4, 5-8 and more.
#define SNAPBR_LATE_BUCKETS		6

// [Kaori-Chani] One class's branches over a window, by cause.
struct SnapBranchTally
{
	unsigned int	byCause[SNAPBRC_CAUSES];
};

// [Kaori-Chani] Branches' arrival at clients over a window: the lateness histogram, each cause's
// summed lateness and branches sent, and those a newer branch replaced before they went.
struct SnapBranchArrival
{
	unsigned int	late[SNAPBR_LATE_BUCKETS];
	unsigned int	lateSum[SNAPBRC_CAUSES];
	unsigned int	sent[SNAPBRC_CAUSES];
	unsigned int	superseded;
};

namespace zx { namespace netsnapshot {

// [Kaori-Chani] A branch's cause from the bits its actor gathered since its last capture.
int ComputeBranchCause( unsigned char bits );

// [Kaori-Chani] A branch's lateness at a client: the tics from the branch to its first record,
// and half the client's round trip in tics, rounded to the nearest; none before the branch.
int ComputeBranchLateTics( int branchTic, int sentTic, unsigned int pingMS, int ticRate );

// [Kaori-Chani] A lateness's histogram bucket.
unsigned int ComputeBranchLateBucket( int lateTics );

// [Kaori-Chani] A branch of a cause reaching a client lateTics late, into the window's arrival.
void ComputeBranchArrive( SnapBranchArrival & a, int cause, int lateTics );

// [Kaori-Chani] A class's branches of every cause.
unsigned int ComputeBranchTotal( const SnapBranchTally & t );

// [Kaori-Chani] The cause a class's branches have most of, the first on a tie.
int ComputeBranchMainCause( const SnapBranchTally & t );

// [Kaori-Chani] The classes with a branch, most first, then the lower class id: at most outMax
// ids, outCount what it wrote.
void ComputeBranchTop( const SnapBranchTally * byClass, unsigned int count, unsigned int * out,
	unsigned int outMax, unsigned int & outCount );

}} // namespace zx::netsnapshot

#endif // __SNAP_BRCENSUS_COMPUTE_H__
