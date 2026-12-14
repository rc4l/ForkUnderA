// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: uvcensus_compute.h
//
// Description: The user-variable census: each write to an actor's user
// variable by class, whether it left the value, stepped it or jumped it, and
// what wrote it, an action, ACS or a { } block. Pure: capture.cpp keeps the
// tallies, and report.cpp prints them.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_UVCENSUS_COMPUTE_H__
#define __SNAP_UVCENSUS_COMPUTE_H__

// [Kaori-Chani] What wrote a user variable.
enum
{
	SNAPUV_ACTION	= 0,	// A_SetUserVar and the three like it
	SNAPUV_ACS		= 1,	// SetUserVariable, SetUserArray and fua_SetField
	SNAPUV_BLOCK	= 2,	// an assignment in a { } block
	SNAPUV_SOURCES	= 3,
};

// [Kaori-Chani] What a write did to the value: left it, moved it by at most a step, or more.
enum
{
	SNAPUV_SAME		= 0,
	SNAPUV_STEP		= 1,
	SNAPUV_JUMP		= 2,
	SNAPUV_SHAPES	= 3,
};

// [Kaori-Chani] The most an int and a float user variable move in a write that is a step.
#define SNAPUV_STEP_INT		8
#define SNAPUV_STEP_FLOAT	1.0

// [Kaori-Chani] An actor's marks for the tic, so its writes in one tic count one actor-tic.
enum
{
	SNAPUV_TIC_WROTE	= 0x01,
	SNAPUV_TIC_CHANGED	= 0x02,
};

// [Kaori-Chani] Where a class's state parameters read a user variable: in a state a mirror runs
// (a spawner's, a client mark's or a synced A_Jump's), only in other states, or nowhere.
enum
{
	SNAPUV_READS_NONE		= 0,
	SNAPUV_READS_ELSEWHERE	= 1,
	SNAPUV_READS_SPAWNER	= 2,
};

// [Kaori-Chani] One class's user-variable writes over a window, by source and shape, and the
// actor-tics with a write and with a write that changed a value.
struct SnapUserVarTally
{
	unsigned int	writes[SNAPUV_SOURCES][SNAPUV_SHAPES];
	unsigned int	wroteTics;
	unsigned int	changedTics;
};

namespace zx { namespace netsnapshot {

// [Kaori-Chani] A write's shape from the value before and after it.
int ComputeUserVarShape( bool isFloat, double before, double after );

// [Kaori-Chani] One write tallied by its source and shape, and the actor's tic counted once for
// the first write and once for the first that changed a value: the actor's new marks.
unsigned char ComputeUserVarNote( unsigned char ticMarks, int source, int shape,
	SnapUserVarTally & t );

// [Kaori-Chani] A class's writes of one source and shape, either -1 for all of them.
unsigned int ComputeUserVarCount( const SnapUserVarTally & t, int source, int shape );

// [Kaori-Chani] The classes with a write, most actor-tics changed first, then most changes, then
// the lower class id: at most outMax ids, outCount what it wrote.
void ComputeUserVarTop( const SnapUserVarTally * byClass, unsigned int count, unsigned int * out,
	unsigned int outMax, unsigned int & outCount );

}} // namespace zx::netsnapshot

#endif // __SNAP_UVCENSUS_COMPUTE_H__
