// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/gamecopy/xfloors.h"
#include "features/gamecopy/computation/memberindex_compute.h"
#include "features/gamecopy/computation/groupindex_compute.h"
#include "features/gamecopy/computation/mixcolormap_compute.h"
#include "features/jobs/jobs.h"
#include "features/telemetry/telemetry.h"

#include "p_3dfloors.h"
#include "r_data/colormaps.h"   // [Doruk-Aksoy] FDynamicColormap's fog
#include "r_state.h"
#include "v_palette.h"

#include <atomic>
#include <cstddef>
#include <cstring>
#include <memory>
#include <vector>

namespace zx { namespace gamecopy {

namespace {

// [rc4l] A sector plane a copy follows: the sector and floor or ceiling, sector -1 for a plane that follows none.
struct PlaneSource { int sector = -1; int pos = 0; };

// [rc4l] A copied 3D floor with the planes its planerefs point at and what its colormap calls gave.
struct F3DFloorCopy : F3DFloor
{
	secplane_t topPlane, bottomPlane;
	PlaneSource topSource, bottomSource;
	FDynamicColormap *colormap;
	PalEntry blend;
};

// [rc4l] A sector's copy: the 3D floors it owns and the plane each light band follows.
struct SectorXFloors
{
	int sector;
	std::vector<std::unique_ptr<F3DFloorCopy>> owned;
	std::vector<PlaneSource> bands;
	std::vector<int> keys;   // [Doruk-Aksoy] the sectors the copy reads, as KeysOf gave them at its last fill
};

std::vector<SectorXFloors> g_sectors;
// [Doruk-Aksoy] g_sectors' entries by each sector their copies read (ComputeGroupIndex), whether that must be built again, and whether the next blend must visit every entry, as a level's first does.
std::vector<int> g_followStart, g_followEntries;
bool g_indexStale = true;
bool g_blendAll = true;
// [Doruk-Aksoy] The blend and the fill each entry was last visited in, as its planes and bands can read one sector several times over.
std::vector<unsigned> g_blendVisit, g_fillVisit;
unsigned g_blendSerial = 0, g_fillSerial = 0;

// [rc4l] The sector a pointer to the member `first` has in sector 0 points into, -1 for none.
int SectorOf(const void *member, const void *first)
{
	return numsectors > 0 ? ComputeMemberIndex(sectors, sizeof(sector_t), numsectors, size_t((const char *)first - (const char *)&sectors[0]), member) : -1;
}

// [rc4l] The sector plane a live plane pointer points at.
PlaneSource SourceOf(const secplane_t *plane)
{
	PlaneSource p;
	if (numsectors <= 0) return p;
	if ((p.sector = SectorOf(plane, &sectors[0].floorplane)) >= 0) p.pos = sector_t::floor;
	else if ((p.sector = SectorOf(plane, &sectors[0].ceilingplane)) >= 0) p.pos = sector_t::ceiling;
	return p;
}

// [rc4l] A pointer the game keeps into a live sector's member, pointed at the same member of its copy.
const FTextureID *CopyTexture(const FTextureID *live)
{
	for (int pos = 0; pos < 2 && numsectors > 0; pos++)
	{
		const int s = SectorOf(live, &sectors[0].planes[pos].Texture);
		if (s >= 0) return &sectors[s].rc.planes[pos].Texture;
	}
	return live;
}
const fixed_t *CopyTexZ(const fixed_t *live)
{
	for (int pos = 0; pos < 2 && numsectors > 0; pos++)
	{
		const int s = SectorOf(live, &sectors[0].planes[pos].TexZ);
		if (s >= 0) return &sectors[s].rc.planes[pos].TexZ;
	}
	return live;
}
short *CopyLight(short *live)
{
	const int s = live != NULL && numsectors > 0 ? SectorOf(live, &sectors[0].lightlevel) : -1;
	return s >= 0 ? &sectors[s].rc.lightlevel : live;
}

// [rc4l] Moves a copied plane to its source's copy; whether it moved.
bool Follow(secplane_t &plane, const PlaneSource &source)
{
	if (source.sector < 0) return false;
	const secplane_core_t &to = sectors[source.sector].rc.GetSecPlane(source.pos);
	if (plane == to && plane.ic == to.ic) return false;
	static_cast<secplane_core_t &>(plane) = to;
	return true;
}

// [rc4l] A planeref pointed at the copy: its plane the copy's own, its texture and height the model's copy.
void CopyPlaneRef(F3DFloor::planeref &out, const F3DFloor::planeref &live, secplane_t &plane, PlaneSource &source)
{
	out = live;
	source = SourceOf(live.plane);
	memset(&plane, 0, sizeof(plane));
	static_cast<secplane_core_t &>(plane) = *live.plane;
	Follow(plane, source);
	out.plane = &plane;
	out.texture = CopyTexture(live.texture);
	out.texheight = CopyTexZ(live.texheight);
}

// [rc4l] The copy of a live 3D floor in a sector's live list, by its place there, NULL for one not in it.
F3DFloor *CopyOf(const extsector_t::xfloor &live, const SectorXFloors &x, const F3DFloor *rover)
{
	if (rover == NULL) return NULL;
	for (unsigned k = 0; k < live.ffloors.Size() && k < x.owned.size(); k++) if (live.ffloors[k] == rover) return x.owned[k].get();
	return NULL;
}

// [rc4l] The plane a light band was copied from: its caster's top or bottom, else the sector's ceiling, compared by value at the fill.
PlaneSource BandSource(const lightlist_t &band, const sector_t &sector)
{
	if (band.caster != NULL)
	{
		if (band.plane == *band.caster->top.plane) return SourceOf(band.caster->top.plane);
		if (band.plane == *band.caster->bottom.plane) return SourceOf(band.caster->bottom.plane);
	}
	if (band.plane == sector.ceilingplane) return SourceOf(&sector.ceilingplane);
	return PlaneSource();
}

bool SameRover(const F3DFloorCopy &a, const F3DFloorCopy &b)
{
	return a.flags == b.flags && a.alpha == b.alpha && a.model == b.model && a.target == b.target && a.master == b.master &&
		a.colormap == b.colormap && a.blend.d == b.blend.d && a.top.texture == b.top.texture && a.bottom.texture == b.bottom.texture &&
		a.topSource.sector == b.topSource.sector && a.topSource.pos == b.topSource.pos && a.bottomSource.sector == b.bottomSource.sector &&
		a.bottomSource.pos == b.bottomSource.pos && static_cast<const secplane_core_t &>(a.topPlane) == b.topPlane && static_cast<const secplane_core_t &>(a.bottomPlane) == b.bottomPlane;
}

bool SameBand(const lightlist_t &a, const lightlist_t &b)
{
	return a.plane == b.plane && a.p_lightlevel == b.p_lightlevel && a.extra_colormap == b.extra_colormap && a.blend.d == b.blend.d &&
		a.flags == b.flags && a.lightsource == b.lightsource && a.caster == b.caster && a.fromsector == b.fromsector;
}

// [Doruk-Aksoy] Whether copying a sector's 3D floors looks a mixed colormap up (GetColormap), which adds to a shared list and so keeps to the filling thread.
bool MixesColormaps(const SectorXFloors &x)
{
	const extsector_t::xfloor &live = sectors[x.sector].e->XFloor;
	for (unsigned k = 0; k < live.ffloors.Size(); k++)
		if (ComputeMixesColormaps(live.ffloors[k]->target->ColorMap->Fade, live.ffloors[k]->model->ColorMap->Fade, (live.ffloors[k]->flags & (FF_FADEWALLS | FF_FOG)) != 0)) return true;
	return false;
}

// [rc4l] Copies one sector's 3D floors and light list, reusing last fill's copies; whether any of it changed.
bool FillSector(SectorXFloors &x)
{
	sector_t &s = sectors[x.sector];
	const extsector_t::xfloor &live = s.e->XFloor;
	extsector_t::xfloorcopy &copy = s.e->rcXFloor;
	bool changed = copy.ffloors.Size() != live.ffloors.Size() || copy.lightlist.Size() != live.lightlist.Size();
	while (x.owned.size() < live.ffloors.Size()) x.owned.emplace_back(new F3DFloorCopy());
	copy.ffloors.Resize(live.ffloors.Size());
	for (unsigned k = 0; k < live.ffloors.Size(); k++)
	{
		F3DFloorCopy &c = *x.owned[k];
		const F3DFloorCopy before = c;
		F3DFloor &rover = *live.ffloors[k];
		static_cast<F3DFloor &>(c) = rover;
		CopyPlaneRef(c.top, rover.top, c.topPlane, c.topSource);
		CopyPlaneRef(c.bottom, rover.bottom, c.bottomPlane, c.bottomSource);
		c.toplightlevel = CopyLight(rover.toplightlevel);
		c.colormap = rover.GetColormap();
		c.blend = rover.GetBlend();
		changed |= !SameRover(before, c);
		copy.ffloors[k] = &c;
	}
	copy.lightlist.Resize(live.lightlist.Size());
	x.bands.resize(live.lightlist.Size());
	for (unsigned i = 0; i < live.lightlist.Size(); i++)
	{
		const lightlist_t &band = live.lightlist[i];
		const lightlist_t before = copy.lightlist[i];
		lightlist_t &c = copy.lightlist[i];
		c = band;
		c.p_lightlevel = CopyLight(band.p_lightlevel);
		c.lightsource = CopyOf(live, x, band.lightsource);
		c.caster = CopyOf(live, x, band.caster);
		x.bands[i] = BandSource(band, s);
		changed |= !SameBand(before, c);
	}
	return changed;
}

// [Doruk-Aksoy] The sectors an entry's copy reads: its own, its 3D floors' models and every plane they follow.
void KeysOf(const SectorXFloors &x, std::vector<int> &keys)
{
	keys.clear();
	keys.push_back(x.sector);
	const extsector_t::xfloorcopy &copy = sectors[x.sector].e->rcXFloor;
	for (unsigned k = 0; k < copy.ffloors.Size(); k++)
	{
		const F3DFloorCopy &c = *x.owned[k];
		keys.push_back(c.model != NULL ? int(c.model - sectors) : -1);
		keys.push_back(c.topSource.sector);
		keys.push_back(c.bottomSource.sector);
	}
	for (unsigned b = 0; b < copy.lightlist.Size(); b++) keys.push_back(x.bands[b].sector);
}

// [Doruk-Aksoy] Fills g_sectors' entry i, whether its copy changed, setting rekeyed when the sectors it reads did; from any lane, unless it mixes colormaps.
bool FillEntry(int i, bool &rekeyed)
{
	static thread_local std::vector<int> keys;
	SectorXFloors &x = g_sectors[i];
	const bool changed = FillSector(x);
	if (changed) sectors[x.sector].rcShape++;
	KeysOf(x, keys);
	if (keys != x.keys) { x.keys.swap(keys); rekeyed = true; }
	return changed;
}

// [Doruk-Aksoy] Sectors' 3D floors a lane copies at a time.
const int kFillChunk = 8;

// [Doruk-Aksoy] The entries listed, each once, filled across the lanes, as each writes its own sector's copy and reads planes the fill has taken; one by one Ar Luminae's moving ones took 0.63 ms of a tic.
void FillEntries(const std::vector<int> &list)
{
	static std::vector<char> left;
	left.assign(list.size(), 0);
	std::atomic<bool> rekeyed(false);
	auto fill = [&](int lo, int hi, int)
	{
		bool mine = false;
		for (int i = lo; i < hi; i++)
			if (MixesColormaps(g_sectors[list[i]])) left[i] = 1;
			else FillEntry(list[i], mine);
		if (mine) rekeyed.store(true, std::memory_order_relaxed);
	};
	zx::jobs::Pool().ParallelChunks((int)list.size(), kFillChunk, fill);
	bool mixed = false;
	for (size_t i = 0; i < list.size(); i++) if (left[i]) FillEntry(list[i], mixed);
	g_indexStale |= mixed || rekeyed.load(std::memory_order_relaxed);
}

} // namespace

// [rc4l] The last level's sectors are gone by now, so their copies are only dropped, never touched.
void InitXFloors()
{
	g_sectors.clear();
	g_blendAll = true;
	for (int i = 0; i < numsectors; i++)
	{
		if (sectors[i].e == NULL) continue;
		sectors[i].e->rcXFloor.ffloors.Clear();
		sectors[i].e->rcXFloor.lightlist.Clear();
		if (sectors[i].e->XFloor.ffloors.Size() == 0 && sectors[i].e->XFloor.lightlist.Size() == 0) continue;
		g_sectors.emplace_back();
		g_sectors.back().sector = i;
	}
	FillXFloors(NULL, 0, NULL);
}

void ForgetXFloors()
{
	g_sectors.clear();
	g_followStart.clear();
	g_followEntries.clear();
	g_blendVisit.clear();
	g_fillVisit.clear();
	g_indexStale = true;
	g_blendAll = true;
}

void FillXFloors(const int *changedSectors, int count, std::vector<int> *missed)
{
	// [Doruk-Aksoy] Only the entries reading a sector the fill took or the frames blended, since copying all 1,858 of ZDCMP2's took 5 ms of a tic where one moved.
	if (changedSectors == NULL)
		for (size_t i = 0; i < g_sectors.size(); i++) FillEntry((int)i, g_indexStale);
	else
	{
		static std::vector<int> refill;
		if (g_fillVisit.size() != g_sectors.size()) g_fillVisit.assign(g_sectors.size(), 0);
		refill.clear();
		ComputeGroupMembers(changedSectors, count, g_followStart, g_followEntries, g_fillVisit, ++g_fillSerial, refill);
		FillEntries(refill);
		ZX_COUNT("copy/xfloors_filled", "sectors", refill.size());
		ZX_COUNT("copy/xfloor_fills", "fills", 1);   // [Doruk-Aksoy] beside the count, as a frame can hold more than one tic's fill
		if (missed != NULL)
			for (size_t i = 0; i < g_sectors.size(); i++)
				if (g_fillVisit[i] != g_fillSerial && FillEntry((int)i, g_indexStale)) missed->push_back(g_sectors[i].sector);
	}
	if (!g_indexStale) return;
	g_indexStale = false;
	static std::vector<int> keys, entries;
	keys.clear();
	entries.clear();
	for (size_t i = 0; i < g_sectors.size(); i++)
		for (int k : g_sectors[i].keys) { keys.push_back(k); entries.push_back((int)i); }
	ComputeGroupIndex(keys.data(), entries.data(), (int)keys.size(), numsectors, g_followStart, g_followEntries);
}

// [Doruk-Aksoy] One sector's copied 3D floor planes and light bands moved to their models' blended planes.
static void BlendSector(SectorXFloors &x)
{
	extsector_t::xfloorcopy &copy = sectors[x.sector].e->rcXFloor;
	bool moved = false;
	for (unsigned k = 0; k < copy.ffloors.Size(); k++)
	{
		F3DFloorCopy &c = *x.owned[k];
		moved |= Follow(c.topPlane, c.topSource);
		moved |= Follow(c.bottomPlane, c.bottomSource);
	}
	for (unsigned i = 0; i < copy.lightlist.Size(); i++) moved |= Follow(copy.lightlist[i].plane, x.bands[i]);
	if (moved) sectors[x.sector].rcShape++;
}

// [Doruk-Aksoy] Sectors' 3D floors a lane blends at a time.
static const int kBlendChunk = 64;

void BlendXFloors(const int *movedSectors, int count)
{
	// [Doruk-Aksoy] Only what follows a plane the blend moved, since a pass over every 3D floor each frame was 7% of a ZDCMP2 frame where none moved.
	int blended = 0;
	if (g_blendAll)
	{
		g_blendAll = false;
		for (SectorXFloors &x : g_sectors) BlendSector(x);
		blended = (int)g_sectors.size();
	}
	else
	{
		static std::vector<int> visits;
		if (g_blendVisit.size() != g_sectors.size()) g_blendVisit.assign(g_sectors.size(), 0);
		visits.clear();
		ComputeGroupMembers(movedSectors, count, g_followStart, g_followEntries, g_blendVisit, ++g_blendSerial, visits);
		// [Doruk-Aksoy] Across the lanes, since each only reads the planes blended before this and writes its own sector's copy.
		auto blend = [](int lo, int hi, int) { for (int i = lo; i < hi; i++) BlendSector(g_sectors[visits[i]]); };
		zx::jobs::Pool().ParallelChunks((int)visits.size(), kBlendChunk, blend);
		blended = (int)visits.size();
	}
	ZX_COUNT("copy/xfloors_blended", "sectors", blended);
}

int XFloorPlanesOff(int &checked, int &first)
{
	// [Doruk-Aksoy] A 3D floor's planes point into live sectors, which the interpolation moves; a light band's plane is a value the tic set, so it is not held here.
	int off = 0;
	for (const SectorXFloors &x : g_sectors)
	{
		const extsector_t::xfloor &live = sectors[x.sector].e->XFloor;
		for (unsigned k = 0; k < live.ffloors.Size() && k < x.owned.size(); k++)
		{
			const F3DFloorCopy &c = *x.owned[k];
			checked += 2;
			if (static_cast<const secplane_core_t &>(c.topPlane) == *live.ffloors[k]->top.plane &&
			    static_cast<const secplane_core_t &>(c.bottomPlane) == *live.ffloors[k]->bottom.plane) continue;
			if (off++ == 0) first = x.sector;
		}
	}
	return off;
}

FDynamicColormap *XFloorColormap(const F3DFloor *copy)
{
	return static_cast<const F3DFloorCopy *>(copy)->colormap;
}

PalEntry XFloorBlend(const F3DFloor *copy)
{
	return static_cast<const F3DFloorCopy *>(copy)->blend;
}

sector_t *HeightSecOf(const sector_t *sector)
{
	if (sector->heightsec == NULL || (sector->heightsec->rc.MoreFlags & SECF_IGNOREHEIGHTSEC)) return NULL;
	if (sector->e != NULL)
		for (unsigned i = sector->e->rcXFloor.ffloors.Size(); i-- > 0; )
			if ((sector->e->rcXFloor.ffloors[i]->flags & (FF_EXISTS | FF_RENDERPLANES)) == (FF_EXISTS | FF_RENDERPLANES)) return NULL;
	return sector->heightsec;
}

lightlist_t *GetPlaneLight(sector_t *sector, const secplane_core_t &plane, bool underside)
{
	TArray<lightlist_t> &lightlist = sector->e->rcXFloor.lightlist;
	fixed_t planeheight = plane.ZatPoint(CenterSpot(sector));
	if (underside) planeheight--;
	for (unsigned i = 1; i < lightlist.Size(); i++)
		if (lightlist[i].plane.ZatPoint(CenterSpot(sector)) <= planeheight) return &lightlist[i - 1];
	return &lightlist[lightlist.Size() - 1];
}

}} // namespace zx::gamecopy
