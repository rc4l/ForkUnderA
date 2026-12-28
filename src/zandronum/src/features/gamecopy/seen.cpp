// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/gamecopy/seen.h"
#include "features/gamecopy/computation/seenmerge_compute.h"   // [Doruk-Aksoy] the sector and line bits a fill keeps
#include "features/handoff/seam.h"
#include "features/level-patch/levelpatch.h"

#include "doomdata.h"
#include "r_defs.h"
#include "r_state.h"

#include <cstddef>
#include <utility>
#include <vector>

namespace zx { namespace gamecopy {

namespace {

std::vector<unsigned char> g_bits[kSeenKinds];
std::vector<int> g_marked[kSeenKinds];   // [rc4l] what the walks marked since the last merge
bool g_subsectorsLoaded = false;   // [Doruk-Aksoy] whether a load may have set subsectors' live bits, which nothing else but ApplySeen writes
std::vector<std::pair<int, unsigned char>> g_scannedChanged[kSeenKinds];   // [Doruk-Aksoy] the live bits as the tic ended of the sectors and lines its end found changed

bool LiveSeen(SeenKind kind, int i)
{
	switch (kind)
	{
	case kSeenSubsector: return (subsectors[i].flags & SSECF_DRAWN) != 0;
	case kSeenSector: return (sectors[i].MoreFlags & SECF_DRAWN) != 0;
	default: return (lines[i].flags & ML_MAPPED) != 0;
	}
}

void SetLive(SeenKind kind, int i)
{
	switch (kind)
	{
	case kSeenSubsector: subsectors[i].flags |= SSECF_DRAWN; break;
	case kSeenSector: sectors[i].MoreFlags = WORD(sectors[i].MoreFlags | SECF_DRAWN); sectors[i].NoteChanged(); break;
	default: lines[i].flags |= ML_MAPPED; lines[i].NoteChanged(); break;
	}
}

int CountOf(SeenKind kind)
{
	return kind == kSeenSubsector ? numsubsectors : kind == kSeenSector ? numsectors : numlines;
}

void TakeLiveOf(SeenKind kind)
{
	const int n = CountOf(kind);
	g_bits[kind].resize(n);
	for (int i = 0; i < n; i++) g_bits[kind][i] = LiveSeen(kind, i);
	g_marked[kind].clear();
}

void TakeLive()
{
	for (int k = 0; k < kSeenKinds; k++) TakeLiveOf(SeenKind(k));
}

// [Doruk-Aksoy] Each of the items changed with its live bit.
void LiveOf(SeenKind kind, const std::vector<int> &changed, std::vector<std::pair<int, unsigned char>> &out)
{
	out.clear();
	for (int i : changed) out.push_back(std::make_pair(i, (unsigned char)LiveSeen(kind, i)));
}

} // namespace

bool Seen(SeenKind kind, int index)
{
	return index >= 0 && index < (int)g_bits[kind].size() && g_bits[kind][index] != 0;
}

void MarkSeen(SeenKind kind, int index)
{
	if (index < 0 || index >= (int)g_bits[kind].size() || g_bits[kind][index]) return;
	g_bits[kind][index] = 1;
	g_marked[kind].push_back(index);
}

void ApplySeen()
{
	ZX_SEAM("copy/seen", Handoff);
	for (int k = 0; k < kSeenKinds; k++)
	{
		for (int i : g_marked[k]) if (i < CountOf(SeenKind(k))) SetLive(SeenKind(k), i);
		g_marked[k].clear();
	}
}

void ScanSeen(const std::vector<int> &sectorsChanged, const std::vector<int> &linesChanged)
{
	const std::vector<int> *changed[kSeenKinds] = { NULL, &sectorsChanged, &linesChanged };
	for (int k = kSeenSector; k < kSeenKinds; k++) LiveOf(SeenKind(k), *changed[k], g_scannedChanged[k]);
}

int SeenMissed()
{
	int missed = 0;
	for (int k = 0; k < kSeenKinds; k++)
	{
		const SeenKind kind = SeenKind(k);
		const int n = CountOf(kind);
		for (int i = 0; i < n; i++) if (Seen(kind, i) != LiveSeen(kind, i)) missed++;
	}
	return missed;
}

bool MergeSeen(bool scanned, std::vector<int> &sectorsSet, std::vector<int> &linesSet)
{
	sectorsSet = g_marked[kSeenSector];
	linesSet = g_marked[kSeenLine];
	bool sized = true;
	for (int k = 0; k < kSeenKinds; k++) sized &= g_bits[k].size() == (size_t)CountOf(SeenKind(k));
	const SeenSource source = ComputeSeenSource(scanned, sized);
	// [Doruk-Aksoy] A sector or line its end found unchanged is as the last fill took it, bit and all, so only the changed take their live bit.
	if (source == kSeenFromScan)
		for (int k = kSeenSector; k < kSeenKinds; k++) ComputeSeenMerge(g_bits[k], g_scannedChanged[k], g_marked[k]);
	// [Doruk-Aksoy] The marks set on the live map before a fill compares it, so a sector or line whose bit changed is among those it finds changed.
	ApplySeen();
	if (source == kSeenReadWhole) TakeLive();
	else if (g_subsectorsLoaded) TakeLiveOf(kSeenSubsector);
	g_subsectorsLoaded = false;
	return source == kSeenFromFill;
}

void TakeChangedSeen(const std::vector<int> &sectorsChanged, const std::vector<int> &linesChanged)
{
	static std::vector<std::pair<int, unsigned char>> live;
	static const std::vector<int> kNoneMarked;
	const std::vector<int> *changed[kSeenKinds] = { NULL, &sectorsChanged, &linesChanged };
	for (int k = kSeenSector; k < kSeenKinds; k++)
	{
		LiveOf(SeenKind(k), *changed[k], live);
		ComputeSeenMerge(g_bits[k], live, kNoneMarked);
	}
}

void NoteSubsectorsLoaded() { g_subsectorsLoaded = true; }

void InitSeen()
{
	TakeLive();
}

void PatchSeen(const leveledit::LevelPatch &patch)
{
	const std::vector<int> *const changed[kSeenKinds] = { &patch.subsectors, &patch.madeSectors, &patch.lines };
	for (int k = 0; k < kSeenKinds; k++)
	{
		if (g_bits[k].empty()) continue;
		g_bits[k].resize(CountOf(SeenKind(k)), 0);
		for (int i : *changed[k]) g_bits[k][i] = LiveSeen(SeenKind(k), i);
	}
}

}} // namespace zx::gamecopy
