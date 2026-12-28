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

// [Doruk-Aksoy] One state of a chain the server ran entering an actor's first record's state, as the entry walk sees it.
struct SnapEntryNode
{
	bool	bWire;			// the state the record holds
	int		next;			// the node it passes to, a zero-tic state's only, -1 for none
	int		firstJump;		// where its action's jump targets start in the jump list
	int		jumpCount;		// how many, 0 for a state whose action did not run or names none
};

// [Doruk-Aksoy] The nodes from node 0 to the first wire node reached, passing on or taking a jump the action names, the pass tried first; fills out (up to maxOut) and returns the count, 0 when none lands.
int ComputeEntryPath(const SnapEntryNode *nodes, int count, const int *jumps, int jumpTotal, int *out, int maxOut);

// [Doruk-Aksoy] Whether the entry walk follows the jumps actions name: for a cosmetic copy, whose legacy commands never go, or a mirror where the server sends no legacy frame for a jump (existence level up), since a legacy copy runs the frame it is told.
bool ComputeEntryFollowsJumps(bool bCosmeticCopy, int legacyLevel, int existenceLevel);

// [Doruk-Aksoy] Whether an action's DECORATE argument letters end in '+', which puts the count of arguments given in its first parameter slot.
bool ComputeArgsVariadic(const char *letters);

// [Doruk-Aksoy] The parameter slots holding state labels ('l' or 'L'): one a letter, or for a variadic list the given count after the count slot, its last letter repeating; fills out (up to maxOut) and returns how many.
int ComputeStateArgSlots(const char *letters, int given, int *out, int maxOut);

// [Doruk-Aksoy] How many parameter slots an action's frame fills: one a letter, or for a variadic list its count slot and the given arguments.
int ComputeArgSlotCount(const char *letters, int given);

}} // namespace zx::netsnapshot

#endif // __SNAP_CLIENTSCRIPT_COMPUTE_H__
