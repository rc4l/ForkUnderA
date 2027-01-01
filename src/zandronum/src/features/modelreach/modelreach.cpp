// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/modelreach/modelreach.h"
#include "features/modelreach/computation/modelreach_compute.h"
#include "features/gamecopy/actors.h"           // [Doruk-Aksoy] the records whose reach the fill took
#include "features/gamecopy/computation/groupindex_compute.h"   // [Doruk-Aksoy] the footprints by the sector they stand on
#include "features/telemetry/telemetry.h"       // [Doruk-Aksoy] modelreach/prepare

#include "p_local.h"     // [Doruk-Aksoy] the blockmap
#include "r_defs.h"
#include "r_state.h"     // [Doruk-Aksoy] lines and sectors
#include "r_utility.h"   // [Doruk-Aksoy] R_PointInSubsector

#include <algorithm>
#include <cstddef>
#include <vector>

namespace zx { namespace modelreach {

namespace {

// [Doruk-Aksoy] One wide actor's footprint: the box its sectors were found under, wider than it by its slack, and where its sectors start in g_sectors.
struct Footprint
{
	unsigned id;
	Box box;
	int first, count;
};

std::vector<int> g_wide;                // [Doruk-Aksoy] the wide records, ascending, each one's footprint at the same index in g_foot
std::vector<Footprint> g_foot, g_lastFoot;
std::vector<int> g_sectors, g_lastSectors;
std::vector<unsigned> g_ids;            // [Doruk-Aksoy] each footprint's actor id, at its place in g_foot
std::vector<FootprintId> g_lastById;    // [Doruk-Aksoy] last fill's footprints sorted by actor id, which a still actor's reuses
unsigned g_preparedFill = 0;
bool g_prepared = false;

std::vector<int> g_lines, g_found;
std::vector<FootLine> g_footLines;

std::vector<unsigned> g_stamps;         // [Doruk-Aksoy] per sector, the mark it last carried
unsigned g_stamp = 0;

// [Doruk-Aksoy] The footprints on each sector, so a view finds those it reached from its own sectors rather than asking every wide actor of the level.
std::vector<int> g_onSector, g_onSectorStart;
std::vector<int> g_reachedList;         // [Doruk-Aksoy] the sectors last marked
std::vector<int> g_feet;                // [Doruk-Aksoy] the footprints standing on any of them, ascending
std::vector<unsigned> g_footMark;       // [Doruk-Aksoy] per footprint, the mark that last found it
unsigned g_footSerial = 0;

// [Doruk-Aksoy] The sectors under a box around a record standing in centreSector, from the blockmap's lines as the copy holds them.
void FindSectors(const Box &box, int centreSector)
{
	g_lines.clear();
	if (blockmap != NULL && blockmaplump != NULL)
		ComputeBlockmapLines(blockmap, blockmaplump, bmapwidth, bmapheight, FIXED2DBL(bmaporgx), FIXED2DBL(bmaporgy), MAPBLOCKUNITS, box, g_lines);
	g_footLines.resize(g_lines.size());
	for (size_t i = 0; i < g_lines.size(); i++)
	{
		const line_t &l = lines[g_lines[i]];
		FootLine &f = g_footLines[i];
		f.x1 = FIXED2DBL(l.v1->rc.x); f.y1 = FIXED2DBL(l.v1->rc.y);
		f.x2 = FIXED2DBL(l.v2->rc.x); f.y2 = FIXED2DBL(l.v2->rc.y);
		f.front = l.frontsector != NULL ? int(l.frontsector - sectors) : -1;
		f.back = l.backsector != NULL ? int(l.backsector - sectors) : -1;
	}
	ComputeFootprintSectors(g_footLines.empty() ? NULL : &g_footLines[0], (int)g_footLines.size(), box, centreSector, g_found);
}

void MarkFeet()
{
	g_feet.clear();
	if (g_reachedList.empty()) { g_footSerial++; return; }
	zx::gamecopy::ComputeGroupMembers(&g_reachedList[0], (int)g_reachedList.size(), g_onSectorStart, g_onSector, g_footMark, ++g_footSerial, g_feet);
	std::sort(g_feet.begin(), g_feet.end());
}

// [Doruk-Aksoy] The footprints filed by sector again, what is marked with them.
void FileFootprints()
{
	static std::vector<int> owner;
	owner.clear();
	for (size_t i = 0; i < g_foot.size(); i++) owner.insert(owner.end(), g_foot[i].count, (int)i);
	zx::gamecopy::ComputeGroupIndex(g_sectors.data(), owner.data(), (int)owner.size(), numsectors, g_onSectorStart, g_onSector);
	g_footMark.assign(g_foot.size(), 0);
	MarkFeet();
}

} // namespace

void PrepareWide()
{
	const unsigned fill = zx::gamecopy::FillCount();
	if (g_prepared && fill == g_preparedFill) return;
	g_prepared = true;
	g_preparedFill = fill;
	ZX_ZONE("modelreach/prepare");   // [Doruk-Aksoy] the wide actors found and their sectors

	g_lastFoot.swap(g_foot);
	g_lastSectors.swap(g_sectors);
	// [Doruk-Aksoy] Sorted ids, where a hash map's rebuild took a third of the step on Complex Doom's tic frames.
	ComputeSortFootprintIds(g_ids.empty() ? NULL : &g_ids[0], (int)g_ids.size(), g_lastById);
	g_ids.clear();
	int cursor = 0;
	bool moved = false;   // [Doruk-Aksoy] whether any footprint is not at its place of the last fill, over the same sectors
	g_foot.clear();
	g_sectors.clear();
	g_wide.clear();

	int count, wideCount;
	const zx::gamecopy::ActorRecord *records = zx::gamecopy::Actors(count);
	const int *wide = zx::gamecopy::WideActors(wideCount);
	for (int w = 0; w < wideCount; w++)
	{
		const int i = wide[w];
		if (i < 0 || i >= count) continue;
		const zx::gamecopy::ActorRecord &r = records[i];
		Footprint f;
		f.id = r.id;
		const Box box = ComputeFootprintBox(FIXED2DBL(r.PrevX), FIXED2DBL(r.PrevY), FIXED2DBL(r.x), FIXED2DBL(r.y), r.modelFootprint);
		const double slack = ComputeReachSlack(r.modelFootprint);
		f.first = (int)g_sectors.size();
		const int lastCount = (int)g_lastFoot.size();
		const int last = ComputeLastFootprintOf(g_lastById.empty() ? NULL : &g_lastById[0], lastCount, cursor, cursor < lastCount ? g_lastFoot[cursor].id : 0u, r.id);
		if (last >= 0) cursor = last + 1;
		moved |= last != (int)g_foot.size();
		if (last >= 0 && ComputeFootprintServes(g_lastFoot[last].box, box, slack))
		{
			// [Doruk-Aksoy] An actor that has moved less than its slack stands over the sectors it stood over.
			const Footprint &was = g_lastFoot[last];
			f.box = was.box;
			g_sectors.insert(g_sectors.end(), g_lastSectors.begin() + was.first, g_lastSectors.begin() + was.first + was.count);
		}
		else
		{
			moved = true;
			f.box = ComputeWidenedBox(box, slack);
			ZX_COUNT("modelreach/searched", "actors", 1);
			FindSectors(f.box, int(r.Sector - sectors));
			g_sectors.insert(g_sectors.end(), g_found.begin(), g_found.end());
		}
		f.count = (int)g_sectors.size() - f.first;
		g_foot.push_back(f);
		g_ids.push_back(f.id);
		g_wide.push_back(i);
	}
	if (moved || g_foot.size() != g_lastFoot.size() || g_onSectorStart.size() != (size_t)numsectors + 1) FileFootprints();
	ZX_COUNT("modelreach/wide", "actors", g_wide.size());
}

const int *WideRecords(int &count)
{
	count = (int)g_wide.size();
	return g_wide.empty() ? NULL : &g_wide[0];
}

// [Doruk-Aksoy] Where a record's footprint is in g_foot, -1 for one that is not wide.
static int FootprintAt(int record)
{
	const std::vector<int>::const_iterator at = std::lower_bound(g_wide.begin(), g_wide.end(), record);
	return at == g_wide.end() || *at != record ? -1 : int(at - g_wide.begin());
}

const int *FootprintSectors(int record, int &count)
{
	const int at = FootprintAt(record);
	count = at >= 0 ? g_foot[at].count : 0;
	return count > 0 ? &g_sectors[g_foot[at].first] : NULL;
}

// [Doruk-Aksoy] A new mark over sectors at(0) to at(count - 1), those off the map left out.
template <class At> static void MarkSectors(int count, At at)
{
	if (g_stamps.size() != (size_t)numsectors) g_stamps.assign(numsectors, 0);
	g_stamp++;
	g_reachedList.clear();
	for (int i = 0; i < count; i++)
	{
		const int s = at(i);
		if (s < 0 || s >= numsectors) continue;
		g_stamps[s] = g_stamp;
		g_reachedList.push_back(s);
	}
	MarkFeet();
}

void MarkReached(const int *list, int count)
{
	MarkSectors(count, [list](int i) { return list[i]; });
}

void MarkReached(sector_t *const *list, int count)
{
	MarkSectors(count, [list](int i) { return int(list[i] - sectors); });
}

bool FootprintReached(int record)
{
	const int at = FootprintAt(record);
	return at >= 0 && g_footMark[at] == g_footSerial;
}

bool Reached(const sector_t *sector)
{
	const ptrdiff_t i = sector != NULL ? sector - sectors : -1;
	return i >= 0 && i < (ptrdiff_t)g_stamps.size() && g_stamps[i] == g_stamp;
}

// [Doruk-Aksoy] Each sector's box, made once a level by the first view that asks, which a tic may be running beside.
static const std::vector<Box> &SectorBoxes()
{
	static std::vector<Box> boxes;
	static int madeFor = 0;
	if (madeFor == zx::gamecopy::CopyLevel() && boxes.size() == (size_t)numsectors) return boxes;
	madeFor = zx::gamecopy::CopyLevel();
	ComputeSectorBoxes(sectors, numsectors, boxes);
	return boxes;
}

static Box g_bounds = ComputeEmptyBox();   // [Doruk-Aksoy] what the last bounded view reached lies in

void BoundReached(sector_t *const *list, int count)
{
	const std::vector<Box> &boxes = SectorBoxes();
	g_bounds = ComputeEmptyBox();
	for (int i = 0; i < count; i++) ComputeGrowBox(g_bounds, boxes[list[i] - sectors]);
}

bool ActorReached(const zx::gamecopy::ActorRecord &r)
{
	if (Reached(r.Sector) || FootprintReached(zx::gamecopy::IndexOf(&r))) return true;
	return ComputeBoxNear(g_bounds, FIXED2DBL(r.x), FIXED2DBL(r.y), FIXED2DBL(r.radius)) &&
		ComputeCornerReached(r.x, r.y, r.radius, [](fixed_t x, fixed_t y) { return Reached(R_PointInSubsector(x, y)->sector); });
}

void EachWideMissed(void (*actor)(int record))
{
	int count;
	const zx::gamecopy::ActorRecord *records = zx::gamecopy::Actors(count);
	for (int f : g_feet)
		if (g_wide[f] < count && !Reached(records[g_wide[f]].Sector)) actor(g_wide[f]);
}

}} // namespace zx::modelreach
