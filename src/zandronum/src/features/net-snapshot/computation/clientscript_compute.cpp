// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/net-snapshot/computation/clientscript_compute.h"

#include <cstddef>
#include <cstring>
#include <vector>

namespace zx { namespace netsnapshot {

int ComputeCosScriptCall(bool bHasMap, bool bMapIsZero, bool bNameConstant, bool bClientSide)
{
	if (bHasMap && (bMapIsZero == false))
		return SNAPSCRIPT_OTHERMAP;
	if (bNameConstant == false)
		return SNAPSCRIPT_COMPUTED;
	return bClientSide ? SNAPSCRIPT_OK : SNAPSCRIPT_SERVER;
}

SnapEntryRun ComputeMirrorEntryRun(const SnapEntryFacts &facts, int window)
{
	SnapEntryRun run = { false, -1 };
	if (facts.bLands == false)
		return run;
	if ((facts.stateTics < 0) || (facts.ticsLeft == 255))
	{
		run.bRuns = (facts.bSeen == false);
		return run;
	}
	const int elapsed = (facts.stateTics > facts.ticsLeft) ? (facts.stateTics - facts.ticsLeft) : 0;
	if (elapsed + facts.ageTics > window)
		return run;
	run.entryTic = facts.nowTic - facts.ageTics - elapsed;
	const int apart = run.entryTic - facts.lastEntryTic;
	run.bRuns = (facts.bSeen == false) || (facts.lastEntryTic < 0) || (apart > 1) || (apart < -1);
	return run;
}

// [Doruk-Aksoy] A depth-first walk that reaches each node once, so a loop in the chain ends and a path is at most maxOut nodes.
static int snap_EntryWalk(const SnapEntryNode *nodes, int count, const int *jumps, int jumpTotal, int at, int depth, char *seen, int *out, int maxOut)
{
	if ((at < 0) || (at >= count) || seen[at] || (depth >= maxOut))
		return 0;
	seen[at] = true;
	out[depth] = at;
	const SnapEntryNode &n = nodes[at];
	if (n.bWire)
		return depth + 1;
	const int found = snap_EntryWalk(nodes, count, jumps, jumpTotal, n.next, depth + 1, seen, out, maxOut);
	if (found > 0)
		return found;
	for (int k = 0; k < n.jumpCount; ++k)
	{
		const int j = n.firstJump + k;
		const int via = ((j >= 0) && (j < jumpTotal))
			? snap_EntryWalk(nodes, count, jumps, jumpTotal, jumps[j], depth + 1, seen, out, maxOut) : 0;
		if (via > 0)
			return via;
	}
	return 0;
}

int ComputeEntryPath(const SnapEntryNode *nodes, int count, const int *jumps, int jumpTotal, int *out, int maxOut)
{
	if ((nodes == NULL) || (count <= 0) || (out == NULL) || (maxOut <= 0))
		return 0;
	std::vector<char> seen((size_t)count, 0);
	return snap_EntryWalk(nodes, count, jumps, jumpTotal, 0, 0, seen.data(), out, maxOut);
}

bool ComputeEntryFollowsJumps(bool bCosmeticCopy, int legacyLevel, int existenceLevel)
{
	return bCosmeticCopy || (legacyLevel >= existenceLevel);
}

bool ComputeArgsVariadic(const char *letters)
{
	if ((letters == NULL) || (letters[0] == '\0'))
		return false;
	return letters[strlen(letters) - 1] == '+';
}

int ComputeStateArgSlots(const char *letters, int given, int *out, int maxOut)
{
	if ((letters == NULL) || (out == NULL))
		return 0;
	const bool bVariadic = ComputeArgsVariadic(letters);
	const int fixed = (int)strlen(letters) - (bVariadic ? 1 : 0);
	const int total = bVariadic ? given : fixed;
	if ((fixed <= 0) || (total <= 0))
		return 0;
	const int first = bVariadic ? 1 : 0;
	int n = 0;
	for (int k = 0; (k < total) && (n < maxOut); ++k)
	{
		const char letter = letters[(k < fixed) ? k : (fixed - 1)];
		if ((letter == 'l') || (letter == 'L'))
			out[n++] = first + k;
	}
	return n;
}

int ComputeArgSlotCount(const char *letters, int given)
{
	if (letters == NULL)
		return 0;
	if (ComputeArgsVariadic(letters) == false)
		return (int)strlen(letters);
	return 1 + ((given > 0) ? given : 0);
}

}} // namespace zx::netsnapshot
