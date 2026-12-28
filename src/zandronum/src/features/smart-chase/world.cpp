// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The level as a walker finds it: the doors monsters open, 3D floors by the layer that shows them, and running lifts.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "actor.h"
#include "doomdata.h"
#include "doomstat.h"
#include "g_level.h"
#include "m_bbox.h"
#include "p_3dmidtex.h"
#include "p_lnspec.h"
#include "p_local.h"
#include "p_spec.h"
#include "po_man.h"
#include "r_defs.h"
#include "r_state.h"
#include "features/monster-stairs/monsterstairs.h"
#include "features/smart-chase/maps.h"

namespace zx { namespace smartchase {

namespace {

// [Doruk-Aksoy] Cells all layers may have together, as many as the largest level on one.
const int64_t kMostLayeredCells = 1 << 22;

std::vector<fixed_t> g_doorTop;		// a door monsters open, by the height it opens to, else FIXED_MIN
std::vector<std::vector<F3DFloor *> > g_slabs;		// each sector's solid 3D floors, empty on a level with none
std::vector<std::vector<uint8_t> > g_layers;		// the story each layer shows, by sector
struct Lift { bool runs = false; fixed_t low = 0, high = 0; };
std::vector<Lift> g_lifts;			// by sector, the planes' own distances
std::vector<int> g_running;
std::vector<uint8_t> g_isPoly;		// by line, whether it is a polyobject's with two sides
std::vector<int> g_polyLines;		// and those lines

bool MonstersOpen(const line_t &line)
{
	if (line.special != Door_Raise || line.args[0] != 0 || line.backsector == NULL || line.locknumber != 0)
		return false;
	return ComputeMonsterUses((line.activation & (SPAC_Use | SPAC_UseThrough)) != 0, (line.activation & SPAC_MUse) != 0, (line.flags & ML_MONSTERSCANACTIVATE) != 0,
		(level.flags2 & LEVEL2_LAXMONSTERACTIVATION) && !(line.flags & ML_SECRET) && line.args[1] < 64);
}

// [Doruk-Aksoy] Lifts that go back to where they came from, which both their stops are linked for.
bool ComesBack(DPlat::EPlatType type)
{
	switch (type)
	{
	case DPlat::platRaiseAndStay:
	case DPlat::platRaiseAndStayLockout:
	case DPlat::platUpByValueStay:
	case DPlat::platToggle:
		return false;
	default:
		return true;
	}
}

Lift LiftNow(const sector_t &sector)
{
	Lift lift;
	DSectorEffect *mover = const_cast<sector_t &>(sector).floordata;
	if (mover == NULL || !mover->IsKindOf(RUNTIME_CLASS(DPlat)))
		return lift;
	DPlat *plat = static_cast<DPlat *>(mover);
	lift.runs = ComesBack(plat->GetType()) && plat->GetStatus() != DPlat::in_stasis;
	lift.low = plat->GetLow();
	lift.high = plat->GetHigh();
	return lift;
}

fixed_t StopAt(const sector_t &sector, fixed_t distance, fixed_t x, fixed_t y)
{
	secplane_t plane = sector.floorplane;
	plane.d = distance;
	return plane.ZatPoint(x, y);
}

const std::vector<Slab> &SlabsAt(size_t sector, fixed_t x, fixed_t y)
{
	static std::vector<Slab> slabs;
	slabs.clear();
	for (const F3DFloor *rover : g_slabs[sector])
		slabs.push_back(Slab{ rover->bottom.plane->ZatPoint(x, y).Raw(), rover->top.plane->ZatPoint(x, y).Raw(), (rover->flags & (FF_EXISTS | FF_SOLID)) == (FF_EXISTS | FF_SOLID) });
	return slabs;
}

// [Doruk-Aksoy] A sector's story where a line is, a running lift's floor taken at the stop nearest to what lies beside it.
Story StandOn(const sector_t *sector, int story, fixed_t x, fixed_t y, const sector_t *beside)
{
	const size_t s = (size_t)(sector - sectors);
	fixed_t floor = sector->floorplane.ZatPoint(x, y);
	if (g_lifts[s].runs && story == 0)
	{
		const Lift &other = g_lifts[(size_t)(beside - sectors)];
		const fixed_t next = other.runs ? StopAt(*beside, other.low, x, y) : beside->floorplane.ZatPoint(x, y);
		floor = fixed_t::FromRaw(ComputeStop(StopAt(*sector, g_lifts[s].low, x, y).Raw(), StopAt(*sector, g_lifts[s].high, x, y).Raw(), next.Raw()));
	}
	const Story bare = { floor.Raw(), CeilingAt(sector, x, y).Raw() };
	return g_slabs.empty() ? bare : ComputeStory(bare.floor, bare.ceiling, SlabsAt(s, x, y), story);
}

const secplane_t &GroundOf(const sector_t *sector, int story)
{
	return story == 0 ? sector->floorplane : *g_slabs[(size_t)(sector - sectors)][(size_t)(story - 1)]->top.plane;
}

// [Doruk-Aksoy] Whether a story slopes too much for PIT_CheckLine to let a walker on it, or for one of this size to get past its ends, which features/monster-stairs lets it.
bool TooSteep(const sector_t *sector, int story, int radius)
{
	const secplane_t &plane = GroundOf(sector, story);
	if ((plane.a | plane.b) == 0)
		return false;
	if (abs(plane.c) < STEEPSLOPE || zx::monsterstairs::Active())
		return abs(plane.c) < STEEPSLOPE;
	fixed_t low = FIXED_MAX, high = FIXED_MIN;
	for (int i = 0; i < sector->linecount; i++)
	{
		for (const vertex_t *v : { sector->lines[i]->v1, sector->lines[i]->v2 })
		{
			const fixed_t z = plane.ZatPoint(v->x, v->y);
			low = std::min(low, z);
			high = std::max(high, z);
		}
	}
	return ComputeRampStops(plane.a.Raw(), plane.b.Raw(), plane.c.Raw(), radius, high.Raw() - low.Raw(), (int64_t)24 << 16);
}

int StoryOn(int layer, const sector_t *sector) { return g_layers.empty() ? 0 : g_layers[(size_t)layer][(size_t)(sector - sectors)]; }

LineState StateBetween(const line_t &line, const SizeGroup &size, int front, int back, int layer = 0)
{
	LineFacts facts;
	facts.twoSided = line.backsector != NULL && line.frontsector != NULL;
	facts.blocks = (line.flags & (ML_BLOCKING | ML_BLOCKEVERYTHING | ML_BLOCKMONSTERS | (size.flies ? ML_BLOCK_FLOATERS : ML_BLOCKLANDMONSTERS))) != 0;
	facts.teleports = SendsMonsters(line);
	if (facts.twoSided)
	{
		// [Doruk-Aksoy] A line drawn across one floor is no end of it.
		facts.steep = !size.flies && !(GroundOf(line.frontsector, front) == GroundOf(line.backsector, back)) && (TooSteep(line.frontsector, front, size.radius) || TooSteep(line.backsector, back, size.radius));
		const fixed_t x = line.v1->x + line.dx / 2, y = line.v1->y + line.dy / 2;
		Story a = StandOn(line.frontsector, front, x, y, line.backsector), b = StandOn(line.backsector, back, x, y, line.frontsector);
		if (g_isPoly[(size_t)(&line - lines)])
		{
			const sector_t *here = P_PointInSector(x, y);
			ComputeOver(StandOn(here, StoryOn(layer, here), x, y, here), a, b);
		}
		facts.floorFront = a.floor;
		facts.floorBack = b.floor;
		facts.ceilingFront = a.ceiling;
		facts.ceilingBack = b.ceiling;
		fixed_t high, low;
		if ((line.flags & ML_3DMIDTEX) && P_GetMidTexturePosition(&line, 0, &high, &low))
		{
			facts.bar = true;
			facts.barLow = low.Raw();
			facts.barHigh = high.Raw();
		}
	}
	if (ComputeLineIsWall(facts, (int64_t)size.height << 16, size.flies ? kAnyStep : (int64_t)24 << 16))
		return LineState{ LineState::WALL, 0, 0 };
	// [Doruk-Aksoy] With features/monster-stairs on, a walker is judged line by line and no two steps stop it together.
	if (size.flies || facts.floorFront == facts.floorBack || zx::monsterstairs::Active())
		return LineState{ LineState::OPEN, 0, 0 };
	return LineState{ LineState::STEP, (int32_t)(std::min(facts.floorFront, facts.floorBack) >> 12), (int32_t)(std::max(facts.floorFront, facts.floorBack) >> 12) };
}

// [Doruk-Aksoy] Spreads the level's 3D floors over layers and gives the grid those.
void ReadLayers()
{
	std::vector<std::vector<F3DFloor *> > slabs((size_t)numsectors);
	std::vector<int> counts((size_t)numsectors, 0);
	bool any = false;
	for (int s = 0; s < numsectors; s++)
	{
		const TArray<F3DFloor *> &floors = sectors[s].e->XFloor.ffloors;
		// [Doruk-Aksoy] They are kept from the highest to the lowest.
		for (unsigned i = floors.Size(); i-- > 0;)
			if ((floors[i]->flags & FF_SOLID) && !(floors[i]->flags & FF_DYNAMIC))
				slabs[(size_t)s].push_back(floors[i]);
		counts[(size_t)s] = (int)slabs[(size_t)s].size();
		any |= counts[(size_t)s] > 0;
	}
	const int most = (int)std::min<int64_t>(kMaxLayers, kMostLayeredCells / g_grid.PerLayer());
	if (!any)
		return;
	g_slabs.swap(slabs);
	std::vector<StoryStep> steps;
	for (int i = 0; i < numlines; i++)
	{
		const line_t &line = lines[i];
		if (line.backsector == NULL || line.frontsector == NULL || line.backsector == line.frontsector)
			continue;
		const int a = (int)(line.frontsector - sectors), b = (int)(line.backsector - sectors);
		for (int front = 0; front <= counts[(size_t)a]; front++)
			for (int back = 0; back <= counts[(size_t)b]; back++)
				if ((front != 0 || back != 0) && StateBetween(line, kSizeGroups[0], front, back).kind != LineState::WALL)
					steps.push_back(StoryStep{ a, front, b, back });
	}
	ComputeLayers(counts, steps, most, g_layers);
	if (g_layers.size() == 1)
		return;
	std::vector<int> sectorOf((size_t)g_grid.PerLayer());
	for (int c = 0; c < g_grid.PerLayer(); c++)
		sectorOf[(size_t)c] = (int)(P_PointInSector(FromSixteenths(g_grid.x0 + (int64_t)(c % g_grid.w) * kCell + kCell / 2), FromSixteenths(g_grid.y0 + (int64_t)(c / g_grid.w) * kCell + kCell / 2)) - sectors);
	std::vector<std::vector<uint8_t> > differs(g_layers.size() - 1, std::vector<uint8_t>((size_t)g_grid.PerLayer(), 0));
	for (size_t l = 1; l < g_layers.size(); l++)
	{
		std::vector<uint8_t> &cells = differs[l - 1];
		for (int c = 0; c < g_grid.PerLayer(); c++)
			cells[(size_t)c] = g_layers[l][(size_t)sectorOf[(size_t)c]] != 0;
		// [Doruk-Aksoy] And by their lines, since a narrow sector may hold no cell's middle.
		for (int i = 0; i < numlines; i++)
		{
			const line_t &line = lines[i];
			if (StoryOn((int)l, line.frontsector) == 0 && (line.backsector == NULL || StoryOn((int)l, line.backsector) == 0))
				continue;
			const int64_t x = Sixteenths(line.v1->x), y = Sixteenths(line.v1->y), dx = Sixteenths(line.v2->x) - x, dy = Sixteenths(line.v2->y) - y;
			const int pieces = (int)(std::max(std::abs(dx), std::abs(dy)) / kCell) + 1;
			for (int k = 0; k <= pieces; k++)
				cells[(size_t)ComputeCellAt(g_grid, x + dx * k / pieces, y + dy * k / pieces)] = 1;
		}
	}
	ComputeLayeredGrid(sectorOf, g_layers, differs, g_grid);
}

} // namespace

bool SendsMonsters(const line_t &line)
{
	switch (line.special)
	{
	case Teleport:
	case Teleport_NoFog:
	case Teleport_NoStop:
	case Teleport_Line:
	case Teleport_ZombieChanger:
		return (line.activation & (SPAC_MCross | SPAC_AnyCross)) != 0 ||
			((line.activation & SPAC_Cross) && ((line.flags & ML_MONSTERSCANACTIVATE) || (level.flags2 & LEVEL2_LAXMONSTERACTIVATION)));
	default:
		return false;
	}
}

bool StandsAt(AActor *walker, int64_t x, int64_t y, fixed_t height, fixed_t &floor, bool first, FCheckPosition &tm)
{
	walker->z = floor;
	if (!P_CheckPosition(walker, FromSixteenths(x), FromSixteenths(y), tm))
		return false;
	// [Doruk-Aksoy] The check leaves an actor's top to who moves there.
	if (tm.stepthing != NULL)
		tm.floorz = std::max(tm.floorz, tm.stepthing->z + tm.stepthing->height);
	const fixed_t ceiling = tm.ceilingsector != NULL ? std::max(tm.ceilingz, CeilingAt(tm.ceilingsector, FromSixteenths(x), FromSixteenths(y))) : tm.ceilingz;
	if (ceiling - tm.floorz < height || (!Flies(walker) && (tm.floorz - tm.dropoffz > 24 * FRACUNIT || (!first && abs(tm.floorz - floor) > 24 * FRACUNIT))))
		return false;
	floor = tm.floorz;
	return true;
}

fixed_t CeilingAt(const sector_t *sector, fixed_t x, fixed_t y)
{
	const fixed_t top = g_doorTop[(size_t)(sector - sectors)];
	return top != FIXED_MIN ? std::max(top, sector->ceilingplane.ZatPoint(x, y)) : sector->ceilingplane.ZatPoint(x, y);
}

LineState StateOf(const line_t &line, const SizeGroup &size, int layer)
{
	return StateBetween(line, size, StoryOn(layer, line.frontsector), line.backsector != NULL ? StoryOn(layer, line.backsector) : 0, layer);
}

fixed_t FloorAt(int layer, fixed_t x, fixed_t y)
{
	const sector_t *sector = P_PointInSector(x, y);
	const int story = StoryOn(layer, sector);
	return story == 0 ? sector->floorplane.ZatPoint(x, y) : g_slabs[(size_t)(sector - sectors)][(size_t)(story - 1)]->top.plane->ZatPoint(x, y);
}

unsigned LayersOf(const AActor *actor)
{
	const size_t s = (size_t)(actor->Sector - sectors);
	const int story = g_slabs[s].empty() ? 0 : ComputeStoryAt(actor->z.Raw(), SlabsAt(s, actor->x, actor->y));
	unsigned layers = 0;
	for (size_t l = 0; l < g_layers.size(); l++)
		if (g_layers[l][s] == story)
			layers |= 1u << l;
	return layers;
}

bool LiftChanged(int s)
{
	const Lift now = LiftNow(sectors[s]);
	Lift &was = g_lifts[(size_t)s];
	const bool changed = now.runs != was.runs;
	was = now;
	if (!changed)
		return false;
	if (now.runs)
		g_running.push_back(s);
	else
		g_running.erase(std::remove(g_running.begin(), g_running.end(), s), g_running.end());
	if (g_running.empty())
	{
		g_grid.waits.clear();
		return true;
	}
	if (g_grid.waits.empty())
		g_grid.waits.assign((size_t)g_grid.Cells(), 0);
	FBoundingBox box;
	for (int i = 0; i < sectors[s].linecount; i++)
	{
		box.AddToBox(sectors[s].lines[i]->v1->x, sectors[s].lines[i]->v1->y);
		box.AddToBox(sectors[s].lines[i]->v2->x, sectors[s].lines[i]->v2->y);
	}
	Rect rect;
	if (!ComputeCellRect(g_grid, Sixteenths(box.Left()), Sixteenths(box.Bottom()), Sixteenths(box.Right()), Sixteenths(box.Top()), rect))
		return true;
	for (int j = rect.j0; j <= rect.j1; j++)
		for (int i = rect.i0; i <= rect.i1; i++)
			if (P_PointInSector(FromSixteenths(g_grid.x0 + (int64_t)i * kCell + kCell / 2), FromSixteenths(g_grid.y0 + (int64_t)j * kCell + kCell / 2)) == &sectors[s])
				for (int l = 0; l < g_grid.layers; l++)
					if (StoryOn(l, &sectors[s]) == 0)
						g_grid.waits[(size_t)(l * g_grid.PerLayer() + j * g_grid.w + i)] = now.runs;
	return true;
}

const std::vector<int> &PolyLines() { return g_polyLines; }

const std::vector<int> &RunningLifts() { return g_running; }

void ReadWorld()
{
	g_doorTop.assign((size_t)numsectors, FIXED_MIN);
	for (int i = 0; i < numlines; i++)
		if (MonstersOpen(lines[i]))
			g_doorTop[(size_t)(lines[i].backsector - sectors)] = lines[i].backsector->FindLowestCeilingSurrounding(NULL) - 4 * FRACUNIT;
	g_lifts.assign((size_t)numsectors, Lift());
	g_isPoly.assign((size_t)numlines, 0);
	for (int p = 0; p < po_NumPolyobjs; p++)
	{
		for (unsigned i = 0; i < polyobjs[p].Linedefs.Size(); i++)
		{
			const line_t *line = polyobjs[p].Linedefs[i];
			if (line->backsector == NULL)
				continue;
			g_isPoly[(size_t)(line - lines)] = 1;
			g_polyLines.push_back((int)(line - lines));
		}
	}
	ReadLayers();
	for (int s = 0; s < numsectors; s++)
		LiftChanged(s);
}

void ForgetWorld()
{
	g_doorTop.clear();
	g_slabs.clear();
	g_layers.clear();
	g_lifts.clear();
	g_running.clear();
	g_isPoly.clear();
	g_polyLines.clear();
}

}} // namespace zx::smartchase
