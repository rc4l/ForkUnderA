// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Doruk-Aksoy
//
// Filename: clientscript_compute.h
//
// Description: Client scripts on mirrors: what the cosmetic classifier makes
// of a frame that starts a script, and whether a new mirror runs the client
// scripts of the chain its first record's state ends. Pure: capture.cpp
// classifies, and ghostactor.cpp runs the scripts.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_CLIENTSCRIPT_COMPUTE_H__
#define __SNAP_CLIENTSCRIPT_COMPUTE_H__

// [Doruk-Aksoy] What the cosmetic classifier makes of a frame that starts a script, by the first test it fails.
enum
{
	SNAPSCRIPT_OK = 0,			// a CLIENTSIDE script on this map, named by a constant
	SNAPSCRIPT_OTHERMAP,		// a map number that is not a constant 0
	SNAPSCRIPT_COMPUTED,		// a script name worked out as the frame runs
	SNAPSCRIPT_SERVER,			// a script that is not CLIENTSIDE, or none by that name
};

namespace zx { namespace netsnapshot {

// [Doruk-Aksoy] ACS_NamedExecute(Always) has a map to test and A_ClientsideACSExecute has none; both need a constant CLIENTSIDE script name.
int ComputeCosScriptCall(bool bHasMap, bool bMapIsZero, bool bNameConstant, bool bClientSide);

// [Doruk-Aksoy] The most tics after the server entered a chain that a new mirror still runs its client scripts, as the mirror's owed tics are clamped.
static const int SNAP_ENTRY_WINDOW = 8;

// [Doruk-Aksoy] What a new mirror knows of the chain its first record's state ends: the spawn's, or a death entry's.
struct SnapEntryFacts
{
	bool	bLands;			// the state is the entry or follows it through zero-tic states alone
	int		stateTics;		// its duration, -1 for one that never ends
	int		ticsLeft;		// its tics left on the wire, 255 when the wire does not say
	int		ageTics;		// the record's age
	int		nowTic;
	bool	bSeen;			// a mirror of this id already ran this class's entry of this kind
	int		lastEntryTic;	// the server tic that run's chain was entered, -1 when unknown
};

// [Doruk-Aksoy] Whether the new mirror runs the chain's client scripts, and the server tic the chain was entered (-1 when the state never ends or its tics are untold).
struct SnapEntryRun
{
	bool	bRuns;
	int		entryTic;
};

// [Doruk-Aksoy] It runs a chain entered within the window, or one whose state keeps no clock, unless a mirror of the id already ran that same entry.
SnapEntryRun ComputeMirrorEntryRun(const SnapEntryFacts &facts, int window);

}} // namespace zx::netsnapshot

#endif // __SNAP_CLIENTSCRIPT_COMPUTE_H__
