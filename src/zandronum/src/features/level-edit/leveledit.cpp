// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/level-edit/leveledit.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <map>
#include <unordered_map>
#include <vector>

#include "actor.h"
#include "c_cvars.h"
#include "c_dispatch.h"
#include "c_console.h"
#include "doomdata.h"
#include "doomstat.h"
#include "farchive.h"
#include "m_bbox.h"
#include "g_level.h"
#include "i_system.h"
#include "nodebuild.h"
#include "p_effect.h"
#include "p_lnspec.h"
#include "p_local.h"
#include "p_tags.h"
#include "po_man.h"
#include "r_defs.h"
#include "p_3dfloors.h"
#include "p_acs.h"
#include "r_renderer.h"
#include "r_state.h"
#include "features/blockmap-filter/cellarrays.h"
#include "features/bspgrid/bspgrid.h"
#include "features/destructible/destructible.h"
#include "features/dynlights/dynlight.h"
#include "features/effects/effects.h"
#include "features/level-edit/computation/blockcells_compute.h"
#include "features/level-edit/computation/digplan_compute.h"
#include "features/level-edit/computation/floorkind_compute.h"
#include "features/level-edit/computation/leveledit_compute.h"
#include "features/level-edit/levelfollow.h"
#include "features/level-edit/levelpush.h"
#include "features/level-edit/leveltake.h"
#include "features/level-edit/leveltree.h"
#include "features/level-edit/levelunits.h"
#include "features/level-geometry/levelgeometry.h"
#include "features/level-patch/spareslots.h"
#include "features/net-session/netrole.h"
#include "features/portals/portals.h"
#include "features/smart-chase/smartchase.h"
#include "features/telemetry/telemetry.h"

void P_RemakeBlockMap ();
void P_RegroupLines ();
void P_SetRenderSector ();
void P_AdjustLine (line_t *line);
void P_PlaceSoundOrg (sector_t *sector);
void PO_DropLinks ();
void PO_MakeLinks ();
extern bool hasglnodes;

// [Doruk-Aksoy] Off, every change makes the whole level again, for telling what a patch gets wrong and what it saves.
CVAR( Bool, fua_leveledit_patch, true, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY )
// [Doruk-Aksoy] Off makes the renderer's level again for every change, the old cost and the pictures' reference.
CVAR(Bool, fua_leveledit_patchmesh, true, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)

namespace zx { namespace leveledit {

namespace {

const int kEditSaveVersion = 4587;
const int kDigSaveVersion = 4588;
const int kMostSaved = 1 << 20;   // [Doruk-Aksoy] more of anything than a save lists, so a damaged count is not made room for

FRandom pr_digrough("FuaDigRough");
const double kFullTurn = 2 * 3.14159265358979323846;

struct Edits
{
	bool started = false;       // [Doruk-Aksoy] whether the model was read from the map, at a level's first edit
	bool pending = false;
	bool told = false;          // [Doruk-Aksoy] whether the netgame refusal was printed
	MapModel model;
	std::vector<Point> home;    // [Doruk-Aksoy] each vertex where the map or its change put it
	std::vector<std::pair<int, int>> sides; // [Doruk-Aksoy] the sectors each of the map's own lines came with
	std::vector<bool> loose;    // [Doruk-Aksoy] each vertex of a polyobject, which the polyobject moves
	std::vector<Point> taken;   // [Doruk-Aksoy] each vertex as the map last took it over
	std::vector<TakenLine> takenLines;
	std::vector<int> touched;   // [Doruk-Aksoy] vertices moved or made since
	std::vector<MovedGroup> moved;
	FlatCarries carried;
};
Edits g_edits;
FILE *g_moveLog = NULL;        // [Doruk-Aksoy] where fua_leveledit_moves writes every group's motion
BlockLump g_blocks = {};       // [Doruk-Aksoy] the engine's blockmap with what each cell's list has to itself, once one was patched

int IndexOf(const sector_t *s)
{
	return s != NULL ? int(s - sectors) : -1;
}

// [Doruk-Aksoy] Where the scripts put a vertex before the map takes it over too.
bool WantedVertex(int vertex, levelgeometry::Point &at)
{
	if (!g_edits.pending || vertex < 0 || vertex >= int(g_edits.model.vertices.size()) || (vertex < int(g_edits.loose.size()) && g_edits.loose[vertex]))
		return false;
	at = g_edits.model.vertices[vertex];
	return true;
}

// [Doruk-Aksoy] The model's vertices alone, since the nodes' own come and go with each change.
int VertexCount()
{
	return g_edits.started ? int(g_edits.model.vertices.size()) : -1;
}

// [Doruk-Aksoy] Every 3D floor of the map as it was made, without the parts overlapping ones are cut into.
std::vector<ModelFloor> Floors()
{
	std::vector<ModelFloor> floors;
	for (int i = 0; i < numsectors; i++)
	{
		const TArray<F3DFloor *> &here = sectors[i].e->XFloor.ffloors;
		for (unsigned int k = 0; k < here.Size(); k++)
		{
			const F3DFloor &f = *here[k];
			if ((f.flags & (FF_DYNAMIC | FF_THISINSIDE)) == 0)
				floors.push_back(ModelFloor{ i, IndexOf(f.model), (f.flags & ~FF_CLIPPED) | FF_EXISTS, f.alpha, int(f.master - lines), true, false });
		}
	}
	return floors;
}

void Start()
{
	if (g_edits.started)
		return;
	levelgeometry::TakeVerticesFrom(levelgeometry::VertexPlaces{ WantedVertex, VertexCount });
	g_edits = Edits();
	g_edits.started = true;
	MapModel &m = g_edits.model;
	const int own = HasRoom() ? VertexRoom().loaded : numvertexes;
	for (int i = 0; i < own; i++)
		m.vertices.push_back(PointOf(vertexes[i]));
	g_edits.loose.resize(own);
	for (int i = 0; i < numlines; i++)
	{
		const line_t &l = lines[i];
		const bool loose = l.sidedef[0] != NULL && (l.sidedef[0]->Flags & WALLF_POLYOBJ) != 0;
		const ModelLine line = { int(l.v1 - vertexes), int(l.v2 - vertexes), IndexOf(l.frontsector), IndexOf(l.backsector), loose };
		m.lines.push_back(line);
		if (loose)
			g_edits.loose[line.v1] = g_edits.loose[line.v2] = true;
	}
	m.sectorCount = numsectors;
	m.floors = Floors();
	m.Loaded();
	BeginTaking();
	g_edits.home = g_edits.taken = m.vertices;
	for (const ModelLine &l : m.lines)
		g_edits.sides.push_back(std::make_pair(l.front, l.back));
	g_edits.takenLines = ComputeTakenLines(m);
}

// [Doruk-Aksoy] Whether this game's scripts may change maps at all, the same all through a level.
bool GameAllows()
{
	return net::IsSinglePlayer() || net::IsLocalMultiplayer();
}

// [Doruk-Aksoy] Whether scripts may change this map now; nothing sends the changes to clients yet.
bool Allowed()
{
	if (gamestate != GS_LEVEL)
		return false;
	if (!GameAllows())
	{
		if (!g_edits.told)
			Printf(TEXTCOLOR_ORANGE "A script tried to change the map's geometry, which netgames don't have yet.\n");
		g_edits.told = true;
		return false;
	}
	Start();
	return true;
}

// [Doruk-Aksoy] The changes made from one on, their new vertices at home and taken over where they were put, so one moved in the same tic pushes what is in its way.
void NoteChanges(size_t from)
{
	const MapModel &m = g_edits.model;
	g_edits.home.resize(m.vertices.size());
	g_edits.taken.resize(m.vertices.size());
	for (int v : ComputeMadeVertices(m.changes, from))
		g_edits.home[v] = g_edits.taken[v] = m.vertices[v];
	g_edits.pending = true;
}

bool Move(const std::vector<Placed> &moves)
{
	if (moves.empty() || !g_edits.model.Move(moves))
		return false;
	for (const Placed &p : moves)
		g_edits.touched.push_back(p.vertex);
	g_edits.pending = true;
	return true;
}

// [Doruk-Aksoy] A new sector starts as the one it lies in, so it still has to go where that went this tic.
void GoWith(int sector, int in)
{
	for (MovedGroup &g : g_edits.moved)
	{
		if (!g.home && std::find(g.sectors.begin(), g.sectors.end(), in) != g.sectors.end())
			g.sectors.push_back(sector);
	}
}

void StopGoing(int sector)
{
	g_edits.carried.erase(sector);
	for (MovedGroup &g : g_edits.moved)
		g.sectors.erase(std::remove(g.sectors.begin(), g.sectors.end(), sector), g.sectors.end());
}

bool MoveSectorBy(int sector, const Motion &motion)
{
	std::vector<int> group = g_edits.model.SectorsWithin(sector);
	std::sort(group.begin(), group.end());
	const std::vector<int> corners = g_edits.model.MoveWhole(group, motion);
	if (corners.empty())
		return false;
	g_edits.touched.insert(g_edits.touched.end(), corners.begin(), corners.end());
	g_edits.pending = true;
	g_edits.moved.push_back(MovedGroup{ group, motion, false });
	if (g_moveLog != NULL)
		fprintf(g_moveLog, "%d %d %.17g %.17g %.17g %.17g %.17g\n", level.maptime, sector, motion.dx, motion.dy, motion.angle, motion.centre.x, motion.centre.y);
	for (int s : group)
		g_edits.carried[s];
	return true;
}

// [Doruk-Aksoy] Every sector that was carried and has all its corners at home again gets back what went along with it.
void NoteHome()
{
	MovedGroup home = {};
	home.home = true;
	const auto atHome = [](int v) { return g_edits.model.vertices[v].x == g_edits.home[v].x && g_edits.model.vertices[v].y == g_edits.home[v].y; };
	for (const auto &c : g_edits.carried)
	{
		const std::vector<int> corners = g_edits.model.SectorVertices(c.first);
		if (std::all_of(corners.begin(), corners.end(), atHome))
			home.sectors.push_back(c.first);
	}
	if (!home.sectors.empty())
		g_edits.moved.push_back(home);
}

// [Doruk-Aksoy] New nodes for the lines as they stand, for the game and the renderer alike; the map's vertices keep their indexes, the builder's own come after them.
void MakeNodes()
{
	const MapModel &model = g_edits.model;
	const int own = int(model.vertices.size()), old = int(g_edits.loose.size());
	std::vector<vertex_t> placed(own);
	for (int i = 0; i < own; i++)
	{
		const bool loose = i < old && g_edits.loose[i];
		placed[i].x = loose ? vertexes[i].x : Fixed(model.vertices[i].x);
		placed[i].y = loose ? vertexes[i].y : Fixed(model.vertices[i].y);
	}
	std::vector<line_t> bounding;
	std::vector<int> lineOf;
	for (int i = 0; i < numlines; i++)
	{
		const ModelLine &l = model.lines[i];
		const vertex_t &a = placed[l.v1], &b = placed[l.v2];
		if (l.loose || l.gone || (a.x == b.x && a.y == b.y))
			continue;
		bounding.push_back(lines[i]);
		bounding.back().v1 = &placed[l.v1];
		bounding.back().v2 = &placed[l.v2];
		lineOf.push_back(i);
	}

	if (gamenodes != nodes)
		delete[] gamenodes;
	if (gamesubsectors != subsectors)
		delete[] gamesubsectors;
	for (int i = 0; i < numsubsectors; i++)
		delete subsectors[i].BSP;
	delete[] nodes;
	delete[] subsectors;
	delete[] segs;
	delete[] glsegextras;

	FNodeBuilder::FLevel level = { &placed[0], own, sides, numsides, &bounding[0], int(bounding.size()), 0, 0, 0, 0 };
	level.FindMapBounds();
	TArray<FNodeBuilder::FPolyStart> none;
	FNodeBuilder builder(level, none, none, true);
	vertex_t *made;
	int madeCount;
	builder.Extract(nodes, numnodes, segs, glsegextras, numsegs, subsectors, numsubsectors, made, madeCount);
	const int *const table = builder.GetOldVertexTable();
	std::vector<int> index = ComputeOwnVertices(table, own, madeCount);
	delete[] table;

	// [Doruk-Aksoy] After the slots every vertex a script may add has, so none of the builder's is ever in one.
	const OwnVertices room = { old, old + kSpareLines };
	int total = room.room;
	for (int &i : index)
	{
		if (i < 0)
			i = total++;
	}
	vertex_t *const fresh = new vertex_t[total];
	for (int i = 0; i < own; i++)
	{
		fresh[i].x = placed[i].x;
		fresh[i].y = placed[i].y;
	}
	for (int i = own; i < room.room; i++)
	{
		fresh[i].x = placed[0].x;
		fresh[i].y = placed[0].y;
	}
	for (int i = 0; i < madeCount; i++)
	{
		fresh[index[i]].x = made[i].x;
		fresh[index[i]].y = made[i].y;
	}
	for (int i = 0; i < numsegs; i++)
	{
		segs[i].v1 = fresh + index[segs[i].v1 - made];
		segs[i].v2 = fresh + index[segs[i].v2 - made];
		if (segs[i].linedef != NULL)
			segs[i].linedef = &lines[lineOf[segs[i].linedef - &bounding[0]]];
	}
	for (int i = 0; i < numlines; i++)
	{
		lines[i].v1 = fresh + model.lines[i].v1;
		lines[i].v2 = fresh + (model.lines[i].gone ? model.lines[i].v1 : model.lines[i].v2);
	}
	for (int i = 0; i < po_NumPolyobjs; i++)
	{
		for (unsigned int v = 0; v < polyobjs[i].Vertices.Size(); v++)
			polyobjs[i].Vertices[v] = fresh + (polyobjs[i].Vertices[v] - vertexes);
	}
	delete[] made;
	delete[] vertexes;
	vertexes = fresh;
	numvertexes = total;

	for (int i = 0; i < numnodes; i++)
		nodes[i].len = float(std::hypot(double(zx::raw(nodes[i].dx)), double(zx::raw(nodes[i].dy))));
	gamenodes = nodes;
	numgamenodes = numnodes;
	gamesubsectors = subsectors;
	numgamesubsectors = numsubsectors;
	hasglnodes = true;
	MakeRoom(room);
}

void MeasureLine(line_t &line)
{
	P_AdjustLine(&line);
	for (side_t *side : line.sidedef)
	{
		if (side != NULL)
			side->TexelLength = WORD(std::hypot(Units(line.dx), Units(line.dy)) + 0.5);
	}
}

void Unlink(AActor *a)
{
	if (a->IsKindOf(RUNTIME_CLASS(ADynamicLight)))
		static_cast<ADynamicLight *>(a)->DropLinks();
	a->UnlinkFromWorld();
	P_DelSeclist(sector_list);
	sector_list = NULL;
}

// [Doruk-Aksoy] Last first, so each sector's list, which links at its head, keeps the thinkers' order.
void Relink(const std::vector<AActor *> &actors)
{
	for (size_t i = actors.size(); i-- > 0;)
	{
		actors[i]->LinkToWorld();
		if (actors[i]->IsKindOf(RUNTIME_CLASS(ADynamicLight)))
			static_cast<ADynamicLight *>(actors[i])->MakeLinks();
	}
}

// [Doruk-Aksoy] The renderer reads some looks off a sector as its map loads, which its doors must keep now they stand elsewhere.
struct DoorLook
{
	bool transdoor;
	fixed_t height;
	sector_t *heightsec;
};

std::vector<DoorLook> TakeLooks()
{
	std::vector<DoorLook> looks;
	for (int i = 0; i < numsectors; i++)
		looks.push_back(DoorLook{ sectors[i].transdoor, sectors[i].transdoorheight, sectors[i].heightsec });
	return looks;
}

// [Doruk-Aksoy] The sectors the changes made that none of them removed again, some in slots another sector had before.
std::vector<int> MadeSectors(const MapModel &model)
{
	std::vector<int> made;
	for (const Change &c : model.changes)
	{
		made.erase(std::remove(made.begin(), made.end(), c.sector), made.end());
		for (int gone : c.dropped)
			made.erase(std::remove(made.begin(), made.end(), gone), made.end());
		if (c.kind == Change::kSector)
			made.push_back(c.sector);
		for (const Change::Made &m : c.made)
			made.push_back(m.sector);
	}
	return made;
}

// [Doruk-Aksoy] The pits a blast put elsewhere, those that are gone again left out.
std::vector<int> DugSectors(const MapModel &model)
{
	std::vector<int> dug;
	for (const Change &c : model.changes)
	{
		for (const Change::Depth &d : c.depths)
		{
			if (model.pits.count(d.sector) != 0)
				dug.push_back(d.sector);
		}
	}
	std::sort(dug.begin(), dug.end());
	dug.erase(std::unique(dug.begin(), dug.end()), dug.end());
	return dug;
}

// [Doruk-Aksoy] The sectors 3D floors came to or went from, those that were removed since left out.
std::vector<int> FloorSectors(const MapModel &model)
{
	std::vector<int> changed;
	for (const Change &c : model.changes)
	{
		const bool floor = c.kind == Change::kFloor || c.kind == Change::kDropFloor;
		if (floor && !model.LinesOfSector(c.floor.sector).empty())
			changed.push_back(c.floor.sector);
	}
	std::sort(changed.begin(), changed.end());
	changed.erase(std::unique(changed.begin(), changed.end()), changed.end());
	return changed;
}

// [Doruk-Aksoy] What touches a sector whose 3D floors changed stands on what is there now.
void SettleActors(const std::vector<int> &changed)
{
	std::vector<AActor *> actors;
	for (int i : changed)
	{
		for (const msecnode_t *n = sectors[i].touching_thinglist; n != NULL; n = n->m_snext)
		{
			// [Doruk-Aksoy] As P_ChangeSector picks them, or a dynamic light took the lowest ceiling and highest floor in its whole reach and jumped between them.
			if (!(n->m_thing->flags & MF_NOBLOCKMAP) || (n->m_thing->flags5 & MF5_MOVEWITHSECTOR))
				actors.push_back(n->m_thing);
		}
	}
	for (AActor *a : actors)
		P_FindFloorCeiling(a);
}

// [Doruk-Aksoy] What stands in a pit that was filled in, wholly or in part, is lifted by it.
void LiftActors(const std::vector<int> &dug, const std::vector<AActor *> &near)
{
	std::vector<AActor *> actors = near;
	for (int i : dug)
	{
		for (AActor *a = sectors[i].thinglist; a != NULL; a = a->snext)
			actors.push_back(a);
	}
	for (AActor *a : actors)
	{
		if ((a->flags & MF_NOBLOCKMAP) && !(a->flags5 & MF5_MOVEWITHSECTOR))
			continue;
		P_FindFloorCeiling(a);
		if (a->z < a->floorz)
			a->z = a->floorz;
	}
}

void GiveLooks(const std::vector<DoorLook> &looks, const std::vector<int> &made)
{
	for (size_t i = 0; i < looks.size(); i++)
	{
		if (std::find(made.begin(), made.end(), int(i)) != made.end())
			continue;
		sectors[i].transdoor = looks[i].transdoor;
		sectors[i].transdoorheight = looks[i].height;
		sectors[i].heightsec = looks[i].heightsec;
	}
}

// [Doruk-Aksoy] The map's own table of sectors that can't see each other holds for its own walls alone.
void DropReject()
{
	delete[] rejectmatrix;
	rejectmatrix = NULL;
}

// [Doruk-Aksoy] The whole level taken over as a load does it, for the first change to a map no room was made for and whenever that room runs out.
void CommitWhole(bool structural, std::vector<AActor *> &actors)
{
	const MapModel &model = g_edits.model;
	{
		ZX_ZONE("leveledit/whole_unlink");
		TThinkerIterator<AActor> it;
		while (AActor *a = it.Next())
		{
			actors.push_back(a);
			Unlink(a);
		}
		P_DiscardSecnodeReplay();
		PO_DropLinks();
	}
	const bool drawn = !net::IsServer();
	const std::vector<DoorLook> looks = TakeLooks();
	if (drawn)
		Renderer->ForgetGeometry();
	bspgrid::ForgetLevel();
	if (structural)
		TakeChanges(model);
	{
		ZX_ZONE("leveledit/nodes");
		MakeNodes();
	}
	{
		ZX_ZONE("leveledit/whole_maps");
		for (int i = 0; i < numlines; i++)
		{
			if (model.Live(i))
				MeasureLine(lines[i]);
		}
		P_RemakeBlockMap();
		g_blocks = BlockLump();
		P_RegroupLines();
		// [Doruk-Aksoy] Segs on no wall, as WriteSegs gives them.
		for (int i = 0; i < numsubsectors; i++)
		{
			for (DWORD k = 0; k < subsectors[i].numlines; k++)
			{
				seg_t &s = subsectors[i].firstline[k];
				if (s.linedef == NULL)
					s.frontsector = s.backsector = subsectors[i].sector;
			}
		}
		for (int i = 0; i < numsectors; i++)
			P_Recalculate3DFloors(&sectors[i]);
		P_SetRenderSector();
		TakeTree(model);
		bspgrid::BuildForLevel();
		DropReject();
		PO_MakeLinks();
		cells::BuildStaticLines();
		destructible::GeometryChanged();
		levelgeometry::GeometryChanged();
	}
	Follow(g_edits.moved, model, g_edits.carried);
	if (drawn)
	{
		ZX_ZONE("leveledit/whole_renderer");
		Renderer->PrepareGeometry();
	}
	GiveLooks(looks, MadeSectors(model));
	ZX_ZONE("leveledit/whole_link");
	Relink(actors);
	if (drawn)
		P_FindParticleSubsectors();
	effects::GeometryChanged();
}

// [Doruk-Aksoy] The lines that moved out of the blockmap cells they were in and into those they are in; false when one left the blockmap.
bool PatchBlocks(const std::vector<TreeMove> &moves)
{
	ZX_ZONE("leveledit/blockmap");
	const BlockShape shape = { blockmaplump[0], blockmaplump[1], bmapwidth, bmapheight };
	const auto cellsOf = [&shape](const Segment &s) {
		const auto whole = [](double v) { return int(Fixed(v) >> FRACBITS); };
		return ComputeBlockCells(whole(s.a.x), whole(s.a.y), whole(s.b.x), whole(s.b.y), shape);
	};
	const auto holds = [&shape](const Point &at) { return shape.Holds(int(std::floor(at.x)), int(std::floor(at.y))); };
	std::vector<BlockMove> placed;
	std::vector<int> cells;
	for (const TreeMove &m : moves)
	{
		const std::vector<int> was = cellsOf(m.was);
		cells.insert(cells.end(), was.begin(), was.end());
		if (m.gone)
		{
			placed.push_back(BlockMove{ m.line, {} });
			continue;
		}
		const Segment now = g_edits.model.SegmentOf(m.line);
		if (!holds(now.a) || !holds(now.b))
			return false;
		placed.push_back(BlockMove{ m.line, cellsOf(now) });
		cells.insert(cells.end(), placed.back().cells.begin(), placed.back().cells.end());
	}
	std::sort(cells.begin(), cells.end());
	cells.erase(std::unique(cells.begin(), cells.end()), cells.end());
	if (g_blocks.data != blockmaplump)
		g_blocks = BlockLump{ blockmaplump, ComputeBlockLumpSize(blockmaplump), ComputeBlockLumpSize(blockmaplump), {} };
	ComputePatchedBlocks(g_blocks, placed, cells);
	blockmaplump = g_blocks.data;
	blockmap = blockmaplump + 4;
	cells::PatchStaticLines(cells);
	return true;
}

// [Doruk-Aksoy] A new blockmap round lines that left the old one, with everything still linked in that taken out and put back.
void RemakeBlocks()
{
	std::vector<AActor *> linked;
	TThinkerIterator<AActor> it;
	while (AActor *a = it.Next())
	{
		if (a->BlockNode != NULL)
			linked.push_back(a);
	}
	for (AActor *a : linked)
		a->UnlinkFromWorld();
	P_DelSeclist(sector_list);
	sector_list = NULL;
	P_DiscardSecnodeReplay();
	PO_DropLinks();
	P_RemakeBlockMap();
	PO_MakeLinks();
	g_blocks = BlockLump();
	cells::BuildStaticLines();
	for (size_t i = linked.size(); i-- > 0;)
		linked[i]->LinkToWorld();
}

// [Doruk-Aksoy] Every vertex the changed lines ended or end at, with the lines there now.
void FindCorners(LevelPatch &patch)
{
	std::unordered_map<int, size_t> placeOf;
	const auto add = [&](int vertex) {
		if (placeOf.emplace(vertex, patch.corners.size()).second)
			patch.corners.push_back(PatchCorner{ vertex, {} });
	};
	for (int i : patch.lines)
	{
		if (size_t(i) < g_edits.takenLines.size())
		{
			add(g_edits.takenLines[i].v1);
			add(g_edits.takenLines[i].v2);
		}
		add(int(lines[i].v1 - vertexes));
		add(int(lines[i].v2 - vertexes));
	}
	// [Doruk-Aksoy] A wall's ends are split at its sectors' 3D floors too.
	for (int s : patch.floorSectors)
	{
		for (int v : g_edits.model.SectorVertices(s))
			add(v);
	}
	for (int i = 0; i < numlines; i++)
	{
		if (IsRemoved(lines[i]))
			continue;
		for (const vertex_t *v : { lines[i].v1, lines[i].v2 })
		{
			const auto found = placeOf.find(int(v - vertexes));
			if (found != placeOf.end())
				patch.corners[found->second].lines.push_back(i);
		}
	}
}

// [Doruk-Aksoy] Only what the lines that moved touch: the tree's parts, their blockmap cells and sectors, and the actors and lights there.
void CommitPatch(const std::vector<TreeMove> &moves, bool structural, const std::vector<SweptWall> &walls, LevelPatch &patch, std::vector<AActor *> &actors)
{
	const MapModel &model = g_edits.model;
	const bool drawn = !net::IsServer();
	std::vector<char> gone(numsubsectors), lit(numsubsectors);
	{
		ZX_ZONE("leveledit/unlink");
		Box region = { 1, -1, 1, -1 };
		for (int i : patch.subsectors)
			lit[i] = 1;
		for (const TreePart &part : patch.parts)
		{
			for (int i : part.leaves)
				gone[i] = lit[i] = 1;
			// [Doruk-Aksoy] One that only moved is no longer where what stood in it is.
			for (int i : part.keptLeaves)
				gone[i] = lit[i] = 1;
		}
		for (const SweptWall &w : walls)
		{
			if (region.left > region.right)
				region = w.box;
			ComputeWiden(region, Point{ w.box.left, w.box.low });
			ComputeWiden(region, Point{ w.box.right, w.box.high });
		}
		for (int i : patch.subsectors)
		{
			for (DWORD k = 0; k < subsectors[i].numlines; k++)
				ComputeWiden(region, PointOf(*subsectors[i].firstline[k].v1));
		}
		TThinkerIterator<AActor> it;
		while (AActor *a = it.Next())
		{
			const double x = Units(a->x), y = Units(a->y), r = Units(a->radius);
			const bool there = x + r >= region.left && x - r <= region.right && y + r >= region.low && y - r <= region.high;
			const bool homeless = a->subsector != NULL && a->subsector >= subsectors && a->subsector < subsectors + numsubsectors && gone[a->subsector - subsectors] != 0;
			const bool light = a->IsKindOf(RUNTIME_CLASS(ADynamicLight));
			if (homeless || (there && (light || MeetsAny(a, walls))) || (light && static_cast<ADynamicLight *>(a)->TouchesAny(lit)))
				actors.push_back(a);
		}
		for (AActor *a : actors)
			Unlink(a);
		P_DiscardSecnodeReplay();
		if (po_NumPolyobjs > 0)
			PO_DropLinks();
		ZX_COUNT("leveledit/actors", "actors", int(actors.size()));
	}
	if (structural)
	{
		TakeChanges(model);
		// [Doruk-Aksoy] A line may have another sector beside it now, which its segs name, so what went along is written again too.
		for (int i : patch.carried)
		{
			patch.subsectors.push_back(i);
			for (DWORD k = 0; k < subsectors[i].numlines; k++)
				patch.segs.push_back(int(subsectors[i].firstline - segs) + int(k));
		}
		patch.carried.clear();
	}
	WriteTree(patch);
	for (const TreeMove &m : moves)
	{
		line_t &l = lines[m.line];
		l.v1 = vertexes + model.lines[m.line].v1;
		l.v2 = m.gone ? l.v1 : vertexes + model.lines[m.line].v2;
		if (!m.gone)
			MeasureLine(l);
		patch.lines.push_back(m.line);
		for (const sector_t *s : { l.frontsector, l.backsector })
		{
			if (s != NULL)
				patch.sectors.push_back(int(s - sectors));
		}
	}
	for (int i : patch.subsectors)
		patch.sectors.push_back(int(subsectors[i].sector - sectors));
	for (const Change &c : model.changes)
	{
		if (c.kind == Change::kSector || c.kind == Change::kRemove)
			patch.sectors.push_back(c.sector);
		patch.sectors.insert(patch.sectors.end(), c.dropped.begin(), c.dropped.end());
		for (const Change::Depth &d : c.depths)
			patch.sectors.push_back(d.sector);
	}
	patch.madeSectors = MadeSectors(model);
	patch.floorSectors = FloorSectors(model);
	for (int i : patch.floorSectors)
	{
		patch.sectors.push_back(i);
		for (int k = 0; k < numsubsectors; k++)
		{
			if (subsectors[k].numlines > 0 && subsectors[k].sector == &sectors[i])
				patch.subsectors.push_back(k);
		}
	}
	std::sort(patch.subsectors.begin(), patch.subsectors.end());
	patch.subsectors.erase(std::unique(patch.subsectors.begin(), patch.subsectors.end()), patch.subsectors.end());
	if (structural)
		FindCorners(patch);
	std::sort(patch.sectors.begin(), patch.sectors.end());
	patch.sectors.erase(std::unique(patch.sectors.begin(), patch.sectors.end()), patch.sectors.end());
	{
		ZX_ZONE("leveledit/maps");
		if (structural)
		{
			P_RegroupLines();
			for (int i : patch.floorSectors)
				P_Recalculate3DFloors(&sectors[i]);
		}
		else
		{
			for (int i : patch.sectors)
				P_PlaceSoundOrg(&sectors[i]);
		}
		bspgrid::Patch(patch);
		DropReject();
		if (!PatchBlocks(moves))
			RemakeBlocks();
		else if (po_NumPolyobjs > 0)
			PO_MakeLinks();
		destructible::GeometryChanged();
		if (structural)
			levelgeometry::GeometryChanged();
		else
			levelgeometry::SectorsChanged(patch.sectors);
	}
	Follow(g_edits.moved, model, g_edits.carried);
	if (drawn)
	{
		ZX_ZONE("leveledit/renderer");
		if (!fua_leveledit_patchmesh || !Renderer->PatchGeometry(patch))
		{
			ZX_COUNT("leveledit/renderer_whole", "changes", 1);
			const std::vector<DoorLook> looks = TakeLooks();
			Renderer->ForgetGeometry();
			Renderer->PrepareGeometry();
			GiveLooks(looks, patch.madeSectors);
		}
	}
	ZX_ZONE("leveledit/link");
	Relink(actors);
	if (drawn)
		P_FindParticleSubsectors();
	effects::GeometryChanged();
}

} // namespace

bool MoveVertex(int vertex, int32_t x, int32_t y)
{
	if (!Allowed() || vertex < 0 || vertex >= int(g_edits.model.vertices.size()) || !g_edits.model.Movable(vertex))
		return false;
	return Move({ Placed{ vertex, Point{ Units(x), Units(y) } } });
}

bool MoveLine(int line, int32_t dx, int32_t dy)
{
	if (!Allowed() || !g_edits.model.Live(line))
		return false;
	const Motion motion = { Units(dx), Units(dy), 0, Point{ 0, 0 } };
	const ModelLine &l = g_edits.model.lines[line];
	return Move({ Placed{ l.v1, ComputeMoved(g_edits.model.vertices[l.v1], motion) }, Placed{ l.v2, ComputeMoved(g_edits.model.vertices[l.v2], motion) } });
}

bool MoveSector(int sector, int32_t dx, int32_t dy)
{
	return Allowed() && MoveSectorBy(sector, Motion{ Units(dx), Units(dy), 0, Point{ 0, 0 } });
}

bool RotateSector(int sector, int32_t angle, bool hasCentre, int32_t x, int32_t y, int32_t dx, int32_t dy)
{
	if (!Allowed())
		return false;
	Point centre = { Units(x), Units(y) };
	if (!hasCentre)
	{
		double left = 1e9, right = -1e9, low = 1e9, high = -1e9;
		for (int v : g_edits.model.SectorVertices(sector))
		{
			const Point &at = g_edits.model.vertices[v];
			left = std::min(left, at.x);
			right = std::max(right, at.x);
			low = std::min(low, at.y);
			high = std::max(high, at.y);
		}
		centre = Point{ (left + right) / 2, (low + high) / 2 };
	}
	return MoveSectorBy(sector, Motion{ Units(dx), Units(dy), Units(angle) * kFullTurn, centre });
}

bool ResetVertex(int vertex)
{
	if (!Allowed() || vertex >= int(g_edits.model.vertices.size()))
		return false;
	std::vector<Placed> moves;
	for (int v = vertex < 0 ? 0 : vertex; v < (vertex < 0 ? int(g_edits.home.size()) : vertex + 1); v++)
	{
		if (g_edits.model.Movable(v))
			moves.push_back(Placed{ v, g_edits.home[v] });
	}
	if (!Move(moves))
		return false;
	NoteHome();
	return true;
}

int SplitLine(int line, int32_t fraction)
{
	// [Doruk-Aksoy] A line portal shows its far side from its line's ends, so a part of one would show it shifted.
	if (!Allowed() || !g_edits.model.Live(line) || P_IsLinePortalEnd(&lines[line]))
		return -1;
	const size_t from = g_edits.model.changes.size();
	const int vertex = g_edits.model.Split(line, Units(fraction));
	if (vertex < 0)
		return -1;
	NoteChanges(from);
	return vertex;
}

int AddSector(int32_t x, int32_t y, int32_t radius, int corners, int tag, int32_t angle)
{
	if (!Allowed() || corners < 3 || corners > 64)
		return -1;
	const Point centre = { Units(x), Units(y) };
	const size_t from = g_edits.model.changes.size();
	const int sector = g_edits.model.AddSector(ComputePolygon(centre, Units(radius), corners, Units(angle) * kFullTurn), tag);
	if (sector < 0)
		return -1;
	NoteChanges(from);
	GoWith(sector, g_edits.model.changes[from].parent);
	return sector;
}

namespace {

// [Doruk-Aksoy] Digs a blast that was looked over, and what its sectors go with follows those they were made of.
int DigBlast(const Blast &blast, int32_t depth, int32_t most)
{
	if (!Allowed() || blast.corners < 3 || blast.corners > 64 || blast.radius <= 0 || depth <= 0 || most < 0 || !ComputeDigFlagsKnown(blast.flags) || !ComputeRoughnessKnown(blast.rough))
		return -1;
	const size_t from = g_edits.model.changes.size();
	const int sector = g_edits.model.DigRough(blast, Units(depth), Units(most));
	if (sector < 0)
		return -1;
	NoteChanges(from);
	for (size_t i = from; i < g_edits.model.changes.size(); i++)
	{
		const Change &c = g_edits.model.changes[i];
		for (const Change::Made &m : c.made)
			GoWith(m.sector, c.parent);
		for (int gone : c.dropped)
			StopGoing(gone);
	}
	return sector;
}

} // namespace

int DigSector(int32_t x, int32_t y, int32_t radius, int corners, int tag, int32_t depth, int flags, int32_t most, int32_t angle)
{
	return DigBlast(Blast{ Point{ Units(x), Units(y) }, Units(radius), corners, Units(angle) * kFullTurn, tag, flags }, depth, most);
}

int DigRough(int32_t x, int32_t y, int32_t radius, int corners, int tag, int32_t depth, int32_t jagged, int32_t uneven, int lumps, int seed, int flags, int32_t most, int32_t angle)
{
	Roughness rough;
	rough.jagged = Units(jagged);
	rough.uneven = Units(uneven);
	rough.lumps = lumps;
	rough.seed = seed != 0 ? seed : pr_digrough(0x7fffffff);
	rough.flags = flags & kRoughFlags;
	return DigBlast(Blast{ Point{ Units(x), Units(y) }, Units(radius), corners, Units(angle) * kFullTurn, tag, flags & ~kRoughFlags, rough }, depth, most);
}

bool RemoveVertex(int vertex)
{
	if (!Allowed() || vertex < 0 || vertex >= int(g_edits.model.vertices.size()) || !g_edits.model.RemoveVertex(vertex))
		return false;
	g_edits.pending = true;
	return true;
}

bool RemoveSector(int sector)
{
	if (!Allowed() || sector < 0 || sector >= g_edits.model.sectorCount || !g_edits.model.RemoveSector(sector))
		return false;
	StopGoing(sector);
	g_edits.pending = true;
	return true;
}

bool Add3DFloor(int sector, int control, int kind, int flags, int alpha)
{
	if (!Allowed() || !ComputeFloorKindKnown(kind))
		return false;
	const FloorKind made = ComputeFloorKind(kind, flags, alpha);
	if (!g_edits.model.AddFloor(sector, control, made.flags, made.alpha))
		return false;
	g_edits.pending = true;
	return true;
}

bool Remove3DFloor(int sector, int control)
{
	if (!Allowed() || !g_edits.model.RemoveFloor(sector, control))
		return false;
	g_edits.pending = true;
	return true;
}

int VertexLine(int vertex, int i)
{
	if (i < 0 || gamestate != GS_LEVEL)
		return -1;
	if (g_edits.started)
		return g_edits.model.VertexLine(vertex, i);
	for (int l = 0; l < numlines; l++)
	{
		const bool loose = lines[l].sidedef[0] != NULL && (lines[l].sidedef[0]->Flags & WALLF_POLYOBJ) != 0;
		if (!loose && (lines[l].v1 - vertexes == vertex || lines[l].v2 - vertexes == vertex) && i-- == 0)
			return l;
	}
	return -1;
}

namespace {

// [Doruk-Aksoy] What moved as one this tic, each group's own layout unchanged.
std::vector<std::vector<int>> WholeGroups()
{
	std::vector<std::vector<int>> groups;
	for (const MovedGroup &g : g_edits.moved)
	{
		if (!g.home)
			groups.push_back(g.sectors);
	}
	return groups;
}

// [Doruk-Aksoy] What leads monsters round walls learns where they went, or that there are others now.
void TellChase(const std::vector<TreeMove> &moves, bool structural)
{
	if (structural)
	{
		smartchase::LevelRemade();
		return;
	}
	for (const TreeMove &m : moves)
	{
		FBoundingBox box;
		for (const Segment &at : { m.was, g_edits.model.SegmentOf(m.line) })
		{
			box.AddToBox(Fixed(at.a.x), Fixed(at.a.y));
			box.AddToBox(Fixed(at.b.x), Fixed(at.b.y));
		}
		smartchase::WallsMoved({ m.line }, box);
	}
}

void CommitNow(bool whole)
{
	ZX_ZONE("leveledit/commit");
	g_edits.pending = false;
	MapModel &model = g_edits.model;
	std::vector<Rider> riders = FindRiders(g_edits.moved);
	const std::vector<TreeMove> moves = ComputeTreeMoves(model, g_edits.taken, g_edits.takenLines, g_edits.touched);
	const bool structural = !model.changes.empty();
	const std::vector<SweptWall> walls = FindSweptWalls(model, g_edits.taken, moves);
	TellChase(moves, structural);

	LevelPatch patch;
	std::vector<AActor *> actors;
	if (!whole && fua_leveledit_patch && PatchTree(model, moves, WholeGroups(), patch))
		CommitPatch(moves, structural, walls, patch, actors);
	else
	{
		patch.floorSectors = FloorSectors(model);
		CommitWhole(structural, actors);
	}
	const std::vector<int> dug = DugSectors(model);
	const bool blasted = std::any_of(model.changes.begin(), model.changes.end(), [](const Change &c) { return c.kind == Change::kDig; });

	for (int v : g_edits.touched)
		g_edits.taken[v] = model.vertices[v];
	g_edits.touched.clear();
	if (structural)
	{
		model.Settle();
		g_edits.takenLines = ComputeTakenLines(model);
	}
	ZX_ZONE("leveledit/settle");
	SettleActors(patch.floorSectors);
	SettleActors(dug);
	if (blasted)
		LiftActors(dug, actors);
	Carry(riders, g_edits.moved);
	PushClear(actors, walls, riders, g_edits.moved);
	g_edits.moved.clear();
}

void SerializePoint(FArchive &arc, Point &at)
{
	arc << at.x << at.y;
}

void SerializeMotion(FArchive &arc, Motion &m)
{
	arc << m.dx << m.dy << m.angle;
	SerializePoint(arc, m.centre);
}

// [Doruk-Aksoy] A 3D floor that its sector carried along.
struct FloorCarry
{
	int sector, control;
	Motion carry;
};
std::vector<FloorCarry> FloorCarries()
{
	std::vector<FloorCarry> found;
	for (const ModelFloor &f : g_edits.model.floors)
	{
		const Motion carry = f.gone ? Motion{ 0, 0, 0, Point{ 0, 0 } } : CarryIn(f.sector, f.control);
		if (carry.dx != 0 || carry.dy != 0 || carry.angle != 0)
			found.push_back(FloorCarry{ f.sector, f.control, carry });
	}
	return found;
}

// [Doruk-Aksoy] Stops a load whose save names something the map doesn't have, before anything is made from it.
void Require(const FArchive &arc, bool sound)
{
	if (sound || arc.IsStoring())
		return;
	g_edits = Edits();
	I_Error("The saved game is damaged: the changes to the map's geometry don't fit the map.");
}

// [Doruk-Aksoy] How many entries a list has past the map's own, making as many on a load, up to `most`.
template <class List>
void SerializeCount(FArchive &arc, List &list, int loaded, int most)
{
	DWORD count = DWORD(int(list.size()) - loaded);
	arc << count;
	Require(arc, count <= DWORD(most));
	list.resize(size_t(loaded) + count);
}

// [Doruk-Aksoy] Each number of a list the save picks, all below `end`, with what goes with it.
template <class Each>
void SerializeSome(FArchive &arc, std::vector<int> picked, int end, Each each)
{
	DWORD count = DWORD(picked.size());
	arc << count;
	Require(arc, count <= DWORD(std::min(end, kMostSaved)));
	picked.resize(count);
	for (int &i : picked)
	{
		arc << i;
		Require(arc, ComputeIndexes(i, end));
		each(i);
	}
}

void SerializePits(FArchive &arc)
{
	MapModel &m = g_edits.model;
	std::vector<int> pits, sided;
	for (const std::pair<const int, Pit> &p : m.pits)
		pits.push_back(p.first);
	for (int i = 0; arc.IsStoring() && i < m.LoadedLines(); i++)
	{
		if (g_edits.sides[i] != std::make_pair(m.lines[i].front, m.lines[i].back))
			sided.push_back(i);
	}
	arc << m.digs;
	SerializeSome(arc, pits, m.sectorCount, [&](int sector) {
		Pit &p = m.pits[sector];
		DigRecord &d = p.digs;
		std::vector<int> orders;
		for (const std::pair<const int, double> &dig : d.depths)
			orders.push_back(dig.first);
		arc << p.ground << p.order << d.volume << d.area;
		SerializeSome(arc, orders, INT_MAX, [&](int order) { arc << d.depths[order]; });
	});
	SerializeSome(arc, sided, m.LoadedLines(), [&](int line) { arc << m.lines[line].front << m.lines[line].back; });
}

} // namespace

void Commit()
{
	if (g_edits.pending)
		CommitNow(false);
}

// [Doruk-Aksoy] The map as it stands against the one that loads, not how it came to: what was added, and what of the map's own is elsewhere.
void Serialize(FArchive &arc)
{
	if (arc.IsLoading() && SaveVersion < kEditSaveVersion)
		return;
	if (arc.IsLoading())
		g_edits = Edits();
	bool started = g_edits.started;
	arc << started;
	if (!started)
		return;
	if (arc.IsLoading())
		Start();
	MapModel &m = g_edits.model;
	SerializeCount(arc, m.added, 0, kSpareSectors);
	m.sectorCount = m.LoadedSectors() + int(m.added.size());
	for (ModelSector &s : m.added)
		arc << s.like << s.tag << s.gone << s.outside;
	SerializeCount(arc, m.vertices, m.LoadedVertices(), kSpareLines);
	g_edits.home.resize(m.vertices.size());
	for (size_t v = m.LoadedVertices(); v < m.vertices.size(); v++)
	{
		SerializePoint(arc, m.vertices[v]);
		SerializePoint(arc, g_edits.home[v]);
	}
	SerializeCount(arc, m.lines, m.LoadedLines(), kSpareLines);
	for (size_t i = m.LoadedLines(); i < m.lines.size(); i++)
	{
		ModelLine &l = m.lines[i];
		arc << l.v1 << l.v2 << l.front << l.back << l.like << l.rest << l.gone;
	}
	std::vector<int> split, moved;
	for (int i = 0; arc.IsStoring() && i < m.LoadedLines(); i++)
	{
		if (m.lines[i].v2 >= m.LoadedVertices())
			split.push_back(i);
	}
	for (int v = 0; arc.IsStoring() && v < m.LoadedVertices(); v++)
	{
		if (m.Movable(v) && (m.vertices[v].x != g_edits.home[v].x || m.vertices[v].y != g_edits.home[v].y))
			moved.push_back(v);
	}
	std::vector<ModelFloor> floors;
	for (size_t i = 0; arc.IsStoring() && i < m.floors.size(); i++)
	{
		if (m.floors[i].gone || !m.floors[i].loaded)
			floors.push_back(m.floors[i]);
	}
	SerializeCount(arc, floors, 0, kMostSaved);
	for (ModelFloor &f : floors)
	{
		arc << f.sector << f.control << f.flags << f.alpha << f.master << f.gone;
		if (arc.IsLoading() && f.gone)
			m.RemoveFloor(f.sector, f.control);
		else if (arc.IsLoading())
			m.floors.push_back(f);
	}
	std::vector<int> carried;
	for (const auto &c : g_edits.carried)
		carried.push_back(c.first);
	SerializeSome(arc, carried, m.sectorCount, [&](int sector) { for (Motion &m : g_edits.carried[sector]) SerializeMotion(arc, m); });
	std::vector<FloorCarry> floorCarries = arc.IsStoring() ? FloorCarries() : std::vector<FloorCarry>();
	SerializeCount(arc, floorCarries, 0, kMostSaved);
	for (FloorCarry &c : floorCarries)
	{
		arc << c.sector << c.control;
		Require(arc, ComputeIndexes(c.sector, m.sectorCount) && ComputeIndexes(c.control, m.sectorCount));
		SerializeMotion(arc, c.carry);
	}
	SerializeSome(arc, split, m.LoadedLines(), [&](int line) { arc << m.lines[line].v2; });
	SerializeSome(arc, moved, m.LoadedVertices(), [&](int vertex) { SerializePoint(arc, m.vertices[vertex]); });
	if (arc.IsStoring() || SaveVersion >= kDigSaveVersion)
		SerializePits(arc);
	if (arc.IsStoring())
		return;
	Require(arc, ComputeSavedSound(m));
	m.Refile();
	m.Settle();
	TakeSaved(m);
	for (const FloorCarry &c : floorCarries)
		SetCarry(c.sector, c.control, c.carry);
	CommitNow(true);
	g_edits.taken = m.vertices;
	g_edits.takenLines = ComputeTakenLines(m);
}

void ForgetLevel()
{
	g_edits = Edits();
	g_blocks = BlockLump();
	ForgetRoom();
	ForgetRides();
}

void PrepareLevel()
{
	if (GameAllows() && FBehavior::StaticCallsAny(kMoveVertex, kDigRough))
		MakeRoom(OwnVertices{ numvertexes, numvertexes + kSpareLines });
}

void LevelLoaded()
{
	if (!HasRoom())
		return;
	Start();
	TakeTree(g_edits.model);
}

// [Doruk-Aksoy] Writes each group's motions to a file, tic, sector, move, turn and centre, until it is called without one.
DIAG_ONLY_CCMD( fua_leveledit_moves )
{
	if (g_moveLog != NULL)
		fclose(g_moveLog);
	g_moveLog = argv.argc() > 1 ? fopen(argv[1], "w") : NULL;
	Printf("LEVELEDIT MOVES %s\n", g_moveLog != NULL ? "written" : "off");
}

DIAG_ONLY_CCMD( fua_leveledit_check )
{
	Printf("LEVELEDIT ROOM %d\n", HasRoom());
	if (!g_edits.started)
	{
		Printf("LEVELEDIT CHECK nothing changed\n");
		return;
	}
	const TreeFaults f = CheckTree(g_edits.model);
	Printf("LEVELEDIT CHECK open %d bent %d partners %d alone %d links %d areas %d worst %.3f leaves %d segs %d\n",
		f.open, f.bent, f.partners, f.alone, f.links, f.areas, f.worst, f.leaves, f.segs);
	for (const auto &c : g_edits.carried)
	{
		for (int which = sector_t::floor; which <= sector_t::ceiling; which++)
			Printf("LEVELEDIT CARRIED %s of %d by %.2f %.2f turn %.4f\n", which == sector_t::floor ? "ground" : "ceiling", c.first, c.second[which].dx, c.second[which].dy, c.second[which].angle);
	}
	for (const FloorCarry &c : FloorCarries())
		Printf("LEVELEDIT CARRIED floor %d of %d by %.2f %.2f turn %.4f\n", c.sector, c.control, c.carry.dx, c.carry.dy, c.carry.angle);
}

}} // namespace zx::leveledit
