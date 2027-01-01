// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/level-edit/leveltake.h"
#include "features/level-edit/levelfollow.h"

#include <algorithm>
#include <cstddef>
#include <vector>

#include "a_sharedglobal.h"
#include "doomdata.h"
#include "dsectoreffect.h"
#include "dthinker.h"
#include "p_lnspec.h"
#include "r_defs.h"
#include "p_3dfloors.h"
#include "p_spec.h"
#include "p_tags.h"
#include "r_state.h"
#include "s_sndseq.h"
#include "s_sound.h"
#include "r_data/r_interpolate.h"
#include "features/level-edit/levelunits.h"
#include "features/portals/portals.h"

namespace zx { namespace leveledit {

namespace {

int g_loadedLines = 0, g_loadedSides = 0;

// [Doruk-Aksoy] An added line's sides have slots of their own, so a side's index says which line it is of and stays so in a save.
side_t *SideSlot(int line, int side)
{
	return &sides[g_loadedSides + 2 * (line - g_loadedLines) + side];
}

line_t *LineSlot(int line)
{
	numlines = std::max(numlines, line + 1);
	numsides = std::max(numsides, g_loadedSides + 2 * (numlines - g_loadedLines));
	return &lines[line];
}

FTextureID FirstTexture(const side_t *side)
{
	const int parts[] = { side_t::mid, side_t::bottom, side_t::top };
	for (int part : parts)
	{
		if (side != NULL && side->GetTexture(part).isValid())
			return side->GetTexture(part);
	}
	return FNullTextureID();
}

// [Doruk-Aksoy] A side with nothing on it but, above and below, the look of another.
void MakeSide(side_t *s, line_t *line, sector_t *sector, const side_t *look)
{
	*s = side_t();
	s->sector = sector;
	s->linedef = line;
	s->Index = -1;
	for (int part = side_t::top; part <= side_t::bottom; part++)
	{
		s->textures[part].xscale = s->textures[part].yscale = FRACUNIT;
		// [Doruk-Aksoy] A one-sided wall shows its middle, which is also what a 3D floor made of its sector has for sides.
		s->textures[part].texture = part == side_t::mid && line->backsector != NULL ? FNullTextureID() : FirstTexture(look);
	}
	s->LeftSide = s->RightSide = NO_SIDE;
}

// [Doruk-Aksoy] A line that is all another is, but for what hangs on that one's sides.
line_t *CopyLine(int slot, int from)
{
	line_t *const l = LineSlot(slot), *const was = &lines[from];
	*l = *was;
	for (int i = 0; i < 2; i++)
	{
		side_t *const s = SideSlot(slot, i);
		if (was->sidedef[i] == NULL)
		{
			MakeSide(s, l, l->frontsector, NULL);
			continue;
		}
		*s = *was->sidedef[i];
		s->linedef = l;
		s->AttachedDecals = NULL;
		s->lighthead = NULL;
		s->segs = NULL;
		s->numsegs = 0;
		for (side_t::part &part : s->textures)
			part.interpolation = NULL;
		l->sidedef[i] = s;
	}
	tagManager.CopyLineIDs(from, slot);
	return l;
}

line_t *MakeWall(int slot, sector_t *front, sector_t *back, const side_t *look, int id)
{
	line_t *const l = LineSlot(slot);
	*l = line_t();
	P_ClearLinePortal(l);
	l->flags = l->SavedFlags = back != NULL ? ML_TWOSIDED : ML_BLOCKING;
	l->Alpha = l->SavedAlpha = FRACUNIT;
	l->frontsector = front;
	l->backsector = back;
	for (int i = 0; i < 2; i++)
	{
		side_t *const s = SideSlot(slot, i);
		MakeSide(s, l, i == 0 ? front : back, look);
		l->sidedef[i] = i == 0 || back != NULL ? s : NULL;
	}
	if (id != 0)
		tagManager.AddLineID(slot, id);
	return l;
}

// [Doruk-Aksoy] A sector all its parent is but for what stands, acts or is counted there; one in the void has no special or other sector's heights either.
sector_t *MakeSector(int slot, const sector_t &parent, int tag, bool outside)
{
	numsectors = std::max(numsectors, slot + 1);
	sector_t *const s = &sectors[slot];
	extsector_t *const e = &sectors[0].e[slot];
	*s = parent;
	s->e = e;
	e->FakeFloor.Sectors.Clear();
	for (extsector_t::midtex::plane *plane : { &e->Midtex.Floor, &e->Midtex.Ceiling })
	{
		plane->AttachedSectors.Clear();
		plane->AttachedLines.Clear();
		plane->MoveDistance = 0;
	}
	e->Linked.Floor.Sectors.Clear();
	e->Linked.Ceiling.Sectors.Clear();
	s->sectornum = slot;
	s->SoundTarget = NULL;
	s->SecActTarget = NULL;
	s->floordata = s->ceilingdata = s->lightingdata = NULL;
	for (int i = 0; i < 4; i++)
		s->interpolations[i] = NULL;
	s->thinglist = NULL;
	s->touching_thinglist = NULL;
	s->lighthead = NULL;
	s->subsectors = NULL;
	s->subsectorcount = 0;
	s->linecount = 0;
	s->lines = NULL;
	s->special &= ~SECRET_MASK;
	s->secretsector = false;
	s->stairlock = 0;
	s->prevsec = s->nextsec = -1;
	s->healthfloor = s->healthceiling = s->health3d = 0;
	s->healthfloorgroup = s->healthceilinggroup = s->health3dgroup = 0;
	if (outside)
	{
		s->special = 0;
		s->heightsec = NULL;
	}
	if (s->heightsec != NULL)
		s->heightsec->e->FakeFloor.Sectors.Push(s);
	tagManager.AddSectorTag(slot, tag);
	return s;
}

// [Doruk-Aksoy] Each side of a wall's chain names the next to its right and left, so a split's two parts go into it and a joined one leaves it.
void ChainAfter(side_t *was, side_t *made, bool front)
{
	DWORD side_t::*const on = front ? &side_t::RightSide : &side_t::LeftSide, side_t::*const back = front ? &side_t::LeftSide : &side_t::RightSide;
	if (was->*on != NO_SIDE)
		sides[was->*on].*back = DWORD(made - sides);
	made->*on = was->*on;
	made->*back = DWORD(was - sides);
	was->*on = DWORD(made - sides);
}

void Unchain(side_t *gone, bool front)
{
	DWORD side_t::*const on = front ? &side_t::RightSide : &side_t::LeftSide, side_t::*const back = front ? &side_t::LeftSide : &side_t::RightSide;
	if (gone->*on != NO_SIDE)
		sides[gone->*on].*back = gone->*back;
	if (gone->*back != NO_SIDE)
		sides[gone->*back].*on = gone->*on;
	gone->LeftSide = gone->RightSide = NO_SIDE;
}

// [Doruk-Aksoy] What scrolls a wall scrolls the rest of it too, or no longer does once that is gone.
void ScrollWith(const side_t *from, const side_t *to)
{
	std::vector<DScroller *> found;
	TThinkerIterator<DScroller> it;
	while (DScroller *scroller = it.Next())
	{
		if (scroller->AffectsWall(int(from - sides)))
			found.push_back(scroller);
	}
	for (DScroller *scroller : found)
	{
		if (to != NULL)
			scroller->CopyTo(int(to - sides));
		else
			scroller->Destroy();
	}
}

// [Doruk-Aksoy] The rest of a split line, whose textures go on where the first part's stop.
void TakeSplit(const Change &c)
{
	line_t *const l = &lines[c.line], *const rest = CopyLine(c.lines[0], c.line);
	for (int i = 0; i < 2; i++)
	{
		side_t *const was = l->sidedef[i], *const made = rest->sidedef[i];
		if (was == NULL)
			continue;
		// [Doruk-Aksoy] The front runs from the line's start, the back from its end, so the back's first part is the new line's.
		side_t *const later = i == 0 ? made : was;
		for (side_t::part &part : later->textures)
			part.xoffset += FixedMul(Fixed(i == 0 ? c.before : c.after), part.xscale);
		ChainAfter(was, made, i == 0);
		ScrollWith(was, made);
	}
}

// [Doruk-Aksoy] What a line shows to a sector, or on its other side when it shows that one nothing.
const side_t *PictureSide(const line_t &l, const sector_t *to)
{
	const int first = l.frontsector == to || l.sidedef[1] == NULL ? 0 : 1;
	return FirstTexture(l.sidedef[first]).isValid() ? l.sidedef[first] : l.sidedef[1 - first];
}

// [Doruk-Aksoy] The side new walls look like: the wall found, or the nearest round the same ground with a picture when that one has none.
const side_t *LookOf(const MapModel &model, int line, const sector_t *ground, const Point &at)
{
	const auto shows = [ground](int i) {
		return i < numlines && (lines[i].frontsector == ground || lines[i].backsector == ground) && FirstTexture(PictureSide(lines[i], ground)).isValid();
	};
	const int near = shows(line) ? line : model.NearestLine(at, shows);
	return PictureSide(lines[near < 0 ? line : near], ground);
}

void TakeSector(const MapModel &model, const Change &c)
{
	const line_t &near = lines[c.line];
	const bool outside = c.parent < 0;
	sector_t *const parent = outside ? near.frontsector : &sectors[c.parent], *const s = MakeSector(c.sector, *parent, c.tag, outside);
	const side_t *const look = LookOf(model, c.line, parent, model.SegmentOf(c.lines[0]).a);
	for (int line : c.lines)
		MakeWall(line, outside ? s : parent, outside ? NULL : s, look, c.tag);
}

// [Doruk-Aksoy] A removed line stays in its slot with no length, no picture and no effect, bounding one sector on both sides.
void DropLine(int line)
{
	line_t &l = lines[line];
	for (int i = 0; i < 2; i++)
	{
		side_t *const s = l.sidedef[i];
		if (s == NULL)
			continue;
		while (s->AttachedDecals != NULL)
			s->AttachedDecals->Destroy();
		ScrollWith(s, NULL);
		for (int part = side_t::top; part <= side_t::bottom; part++)
			s->StopInterpolation(part);
		s->segs = NULL;
		s->numsegs = 0;
		s->sector = l.frontsector;
	}
	if (l.backsector != NULL)
		l.backsector = l.frontsector;
	l.v2 = l.v1;
	l.special = l.SavedSpecial = 0;
	l.flags = l.SavedFlags = (l.flags & ML_TWOSIDED) | ML_DONTDRAW;
	P_ClearLinePortal(&l);
	l.NoteChanged();
	tagManager.RemoveLineIDs(line);
}

// [Doruk-Aksoy] The number a wall scripts made goes by: that of the added sector on it.
int WallTag(const MapModel &model, int front, int back)
{
	const int of = std::max(back >= model.LoadedSectors() ? back : front, model.LoadedSectors());
	return of < model.sectorCount ? model.added[of - model.LoadedSectors()].tag : 0;
}

// [Doruk-Aksoy] A line there already with other sectors on its sides, showing `look` below where a pit's side has nothing of its own.
void SetSides(const MapModel &model, int line, int front, int back, FTextureID look)
{
	line_t &l = lines[line];
	const int of[2] = { front, back };
	l.frontsector = &sectors[front];
	l.backsector = back >= 0 ? &sectors[back] : NULL;
	for (int i = 0; i < 2; i++)
	{
		side_t *const s = l.sidedef[i];
		if (s == NULL || of[i] < 0)
			continue;
		s->sector = &sectors[of[i]];
		if (back >= 0 && model.pits.count(of[i]) != 0 && !s->GetTexture(side_t::bottom).isValid())
			s->SetTexture(side_t::bottom, look);
		s->NoteChanged();
	}
	l.NoteChanged();
	if (line >= model.LoadedLines() && model.lines[line].like < 0)
	{
		tagManager.RemoveLineIDs(line);
		const int tag = WallTag(model, front, back);
		if (tag != 0)
			tagManager.AddLineID(line, tag);
	}
}

// [Doruk-Aksoy] A pit's floor is its ground's, lowered; nothing moves it on from there.
void SetDepth(int sector, const sector_t &ground, double depth)
{
	sector_t *const s = &sectors[sector];
	if (s->floordata != NULL)
		s->floordata->Destroy();
	SN_StopSequence(s, CHAN_FLOOR);
	s->StopInterpolation(sector_t::FloorMove);
	s->floorplane = ground.floorplane;
	s->floorplane.ChangeHeight(-Fixed(depth));
	s->SetPlaneTexZ(sector_t::floor, ground.GetPlaneTexZ(sector_t::floor) - Fixed(depth), true);
	s->bFloorHeightChange = true;
}

// [Doruk-Aksoy] The two parts of a line whole again: the back's pictures start where the rest's did.
void TakeJoin(const Change &c)
{
	line_t *const l = &lines[c.line], *const rest = &lines[c.lines[0]];
	if (l->sidedef[1] != NULL)
	{
		for (int part = side_t::top; part <= side_t::bottom; part++)
			l->sidedef[1]->textures[part].xoffset = rest->sidedef[1]->textures[part].xoffset;
		l->sidedef[1]->NoteChanged();
	}
	for (int i = 0; i < 2; i++)
	{
		if (rest->sidedef[i] != NULL)
			Unchain(rest->sidedef[i], i == 0);
	}
	DropLine(c.lines[0]);
}

void DropSector(int sector);

void TakeDig(const MapModel &model, const Change &c)
{
	for (const Change::Made &m : c.made)
		MakeSector(m.sector, sectors[m.look], m.tag, false);
	const side_t *const look = LookOf(model, c.line, &sectors[c.parent], model.SegmentOf(c.lines.empty() ? c.line : c.lines.back()).a);
	const FTextureID picture = FirstTexture(look);
	for (const Change::Sides &s : c.sides)
	{
		if (s.made)
			MakeWall(s.line, &sectors[s.front], s.back >= 0 ? &sectors[s.back] : NULL, look, WallTag(model, s.front, s.back));
		else
			SetSides(model, s.line, s.front, s.back, picture);
	}
	for (const Change::Sides &s : c.sides)
	{
		if (s.gone)
			DropLine(s.line);
	}
	for (int sector : c.dropped)
		DropSector(sector);
	for (const Change::Depth &d : c.depths)
		SetDepth(d.sector, sectors[c.parent], d.depth);
}

template <class Entry, class IsGone>
void Forget(TArray<Entry> &list, IsGone isGone)
{
	for (unsigned int i = list.Size(); i-- > 0;)
	{
		if (isGone(list[i]))
			list.Delete(i);
	}
}

// [Doruk-Aksoy] Everything that moves, lights or scrolls a sector, and every sector that moves it along.
void DropSector(int sector)
{
	sector_t *const s = &sectors[sector];
	std::vector<DThinker *> ends;
	TThinkerIterator<DSectorEffect> effects;
	while (DSectorEffect *effect = effects.Next())
	{
		if (effect->GetSector() == s)
			ends.push_back(effect);
	}
	TThinkerIterator<DScroller> scrollers;
	while (DScroller *scroller = scrollers.Next())
	{
		if (!scroller->IsType(DScroller::sc_side) && scroller->Affectee() == sector)
			ends.push_back(scroller);
	}
	TThinkerIterator<DPusher> pushers;
	while (DPusher *pusher = pushers.Next())
	{
		if (pusher->Affectee() == sector)
			ends.push_back(pusher);
	}
	for (DThinker *end : ends)
		end->Destroy();
	for (int i = 0; i < 4; i++)
		s->StopInterpolation(i);
	for (int channel = CHAN_FLOOR; channel <= CHAN_INTERIOR; channel++)
	{
		SN_StopSequence(s, channel);
		S_StopSound(s, channel);
	}
	const auto same = [s](const sector_t *other) { return other == s; };
	const auto linked = [s](const FLinkedSector &other) { return other.Sector == s; };
	if (s->heightsec != NULL)
		Forget(s->heightsec->e->FakeFloor.Sectors, same);
	for (int i = 0; i < numsectors; i++)
	{
		extsector_t &e = *sectors[i].e;
		Forget(e.Linked.Floor.Sectors, linked);
		Forget(e.Linked.Ceiling.Sectors, linked);
		Forget(e.Midtex.Floor.AttachedSectors, same);
		Forget(e.Midtex.Ceiling.AttachedSectors, same);
	}
	tagManager.RemoveSectorTags(sector);
}

void TakeFloor(const MapModel &model, const ModelFloor &f)
{
	P_Attach3DFloor(&sectors[f.sector], &sectors[f.control], &lines[f.master], f.flags, f.alpha);
	// [Doruk-Aksoy] One that carries on from the sector beside goes on with its picture too.
	const int beside = model.FloorBeside(f.sector, f.control);
	if (beside >= 0)
		SetCarry(f.sector, f.control, CarryIn(beside, f.control));
}

} // namespace

void BeginTaking()
{
	g_loadedLines = numlines;
	g_loadedSides = numsides;
}

void TakeChanges(const MapModel &model)
{
	for (const Change &c : model.changes)
	{
		if (c.kind == Change::kSplit)
			TakeSplit(c);
		else if (c.kind == Change::kSector)
			TakeSector(model, c);
		else if (c.kind == Change::kJoin)
			TakeJoin(c);
		else if (c.kind == Change::kDig)
			TakeDig(model, c);
		else if (c.kind == Change::kFloor)
			TakeFloor(model, c.floor);
		else if (c.kind == Change::kDropFloor)
			P_Detach3DFloor(&sectors[c.floor.sector], &sectors[c.floor.control]);
		else
		{
			for (int line : c.lines)
				DropLine(line);
			DropSector(c.sector);
		}
	}
	tagManager.HashTags();
}

void TakeSaved(const MapModel &model)
{
	for (size_t i = 0; i < model.added.size(); i++)
	{
		const int slot = model.LoadedSectors() + int(i);
		MakeSector(slot, sectors[model.added[i].like], model.added[i].tag, model.added[i].outside);
		if (model.added[i].gone)
			DropSector(slot);
	}
	for (int i = model.LoadedLines(); i < int(model.lines.size()); i++)
	{
		const ModelLine &l = model.lines[i];
		if (l.like >= 0)
			CopyLine(i, l.like);
		else
			MakeWall(i, &sectors[l.front], l.back < 0 ? NULL : &sectors[l.back], NULL, WallTag(model, l.front, l.back));
		if (l.gone)
			DropLine(i);
	}
	// [Doruk-Aksoy] The map's own walls that a pit is beside.
	for (int i = 0; i < int(model.lines.size()); i++)
	{
		const ModelLine &l = model.lines[i];
		const sector_t *const back = l.back < 0 ? NULL : &sectors[l.back];
		if (model.Live(i) && l.front >= 0 && (lines[i].frontsector != &sectors[l.front] || lines[i].backsector != back))
			SetSides(model, i, l.front, l.back, FNullTextureID());
	}
	for (const ModelFloor &f : model.floors)
	{
		if (f.gone)
			P_Detach3DFloor(&sectors[f.sector], &sectors[f.control]);
		else if (!f.loaded)
			TakeFloor(model, f);
	}
	tagManager.HashTags();
}

}} // namespace zx::leveledit
