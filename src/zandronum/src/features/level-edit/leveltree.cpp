// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/level-edit/leveltree.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <set>
#include <utility>

#include "doomdata.h"
#include "doomstat.h"
#include "m_bbox.h"
#include "p_local.h"
#include "po_man.h"
#include "r_defs.h"
#include "r_state.h"
#include "features/level-edit/levelunits.h"
#include "features/telemetry/telemetry.h"

extern glsegextra_t *glsegextras;
bool P_SubsectorDegenerate (const subsector_t *ss);

namespace zx { namespace leveledit {

namespace {

// [Doruk-Aksoy] Spare entries past what the level loaded with, a fixed number and a share of what it has; a part is rebuilt into those it gave back, so only new lines use them up.
const int kSpareNodes = 2048;
const int kSpareSegs = 4 * kSpareNodes;
const int kSpareShare = 8;

// [Doruk-Aksoy] Left of every map, for a partition with all of one on its right.
const double kFarOut = 32768;

struct Room
{
	bool made = false;
	bool taken = false;   // [Doruk-Aksoy] whether the tree holds the level's arrays as they are
	OwnVertices own = { 0, 0 };
	LocalTree tree;
};
Room g_room;

int Spare(int least, int count)
{
	return least + count / kSpareShare;
}

int NodeChild(const node_t &n, int c)
{
	const size_t child = size_t(n.children[c]);
	return (child & 1) ? ~int(reinterpret_cast<const subsector_t *>(child - 1) - subsectors) : int(reinterpret_cast<const node_t *>(child) - nodes);
}

void SetChild(node_t &n, int c, int child)
{
	n.children[c] = child < 0 ? static_cast<void *>(reinterpret_cast<BYTE *>(subsectors + ~child) + 1) : static_cast<void *>(nodes + child);
}

// [Doruk-Aksoy] One tree for the game and the renderer, which an edit changes for both.
void UseOneTree()
{
	if (gamenodes != nodes)
		delete[] gamenodes;
	if (gamesubsectors != subsectors)
		delete[] gamesubsectors;
	gamenodes = nodes;
	numgamenodes = numnodes;
	gamesubsectors = subsectors;
	numgamesubsectors = numsubsectors;
}

LocalTree ReadTree(const MapModel &model)
{
	LocalTree tree;
	for (int i = 0; i < numvertexes; i++)
		tree.vertices.push_back(TreeVertex{ PointOf(vertexes[i]), 0, i < g_room.own.room });
	for (int i = 0; i < numsegs; i++)
	{
		const seg_t &s = segs[i];
		const int line = s.linedef != NULL && !model.lines[s.linedef - lines].loose ? int(s.linedef - lines) : -1;
		const int partner = glsegextras != NULL && glsegextras[i].PartnerSeg != DWORD_MAX ? int(glsegextras[i].PartnerSeg) : -1;
		tree.segs.push_back(TreeSeg{ int(s.v1 - vertexes), int(s.v2 - vertexes), line, line >= 0 && s.sidedef == s.linedef->sidedef[1] ? 1 : 0, partner, -1 });
	}
	for (int i = 0; i < numsubsectors; i++)
	{
		const subsector_t &ss = subsectors[i];
		tree.leaves.push_back(TreeLeaf{ ss.numlines > 0 ? int(ss.firstline - segs) : 0, int(ss.numlines), 0, ss.sector != NULL ? int(ss.sector - sectors) : 0, -1 });
	}
	for (int i = 0; i < numnodes; i++)
	{
		const node_t &n = nodes[i];
		TreeNode node = { Units(n.x), Units(n.y), Units(n.dx), Units(n.dy), { NodeChild(n, 0), NodeChild(n, 1) }, -1, 0, {} };
		for (int c = 0; c < 2; c++)
		{
			// [Doruk-Aksoy] WriteNodes gives a child with nothing in it a point for a box.
			const bool empty = n.bbox[c][BOXLEFT] == n.bbox[c][BOXRIGHT] && n.bbox[c][BOXBOTTOM] == n.bbox[c][BOXTOP];
			node.box[c] = empty ? kNoBox : Box{ Units(n.bbox[c][BOXLEFT]), Units(n.bbox[c][BOXRIGHT]), Units(n.bbox[c][BOXBOTTOM]), Units(n.bbox[c][BOXTOP]) };
		}
		tree.nodes.push_back(node);
	}
	tree.root = numnodes - 1;
	tree.Adopt();
	tree.NamePartitions();
	return tree;
}

void WriteVertices(const std::vector<int> &changed)
{
	for (int i : changed)
	{
		vertex_t &v = vertexes[i];
		const Point &at = g_room.tree.vertices[i].at;
		v.x = Fixed(at.x);
		v.y = Fixed(at.y);
		v.fx = float(at.x);
		v.fy = float(at.y);
		v.dirty = v.rcDirty = true;
		v.angletime = 0;
	}
}

void WriteSegs(const std::vector<int> &changed)
{
	for (int i : changed)
	{
		const TreeSeg &from = g_room.tree.segs[i];
		seg_t &s = segs[i];
		s.v1 = vertexes + from.v1;
		s.v2 = vertexes + from.v2;
		s.linedef = from.line >= 0 ? lines + from.line : NULL;
		s.sidedef = from.line >= 0 ? s.linedef->sidedef[from.side] : NULL;
		side_t *const back = s.sidedef != NULL ? s.linedef->sidedef[1 - from.side] : NULL;
		// [Doruk-Aksoy] A seg on no wall has its leaf's sector on both sides, as in a loaded map's nodes, so a fill of missing textures goes on past it.
		sector_t *const within = s.sidedef == NULL && from.leaf >= 0 ? sectors + g_room.tree.leaves[from.leaf].sector : NULL;
		s.frontsector = s.sidedef != NULL ? s.sidedef->sector : within;
		s.backsector = back != NULL ? back->sector : within;
		s.PartnerSeg = from.partner >= 0 ? segs + from.partner : NULL;
		s.Subsector = subsectors + from.leaf;
		s.sidefrac = 0;
		glsegextras[i].PartnerSeg = from.partner >= 0 ? DWORD(from.partner) : DWORD_MAX;
		glsegextras[i].Subsector = s.Subsector;
	}
}

// [Doruk-Aksoy] The sector a subsector draws as, by P_SetRenderSector's rule: its first wall between two sectors names it, so a wall with one sector on both sides never does.
sector_t *WallSector(const subsector_t &ss)
{
	for (DWORD i = 0; i < ss.numlines; i++)
	{
		const seg_t &s = ss.firstline[i];
		if (s.sidedef != NULL && (s.PartnerSeg == NULL || s.PartnerSeg->sidedef == NULL || s.sidedef->sector != s.PartnerSeg->sidedef->sector))
			return s.sidedef->sector;
	}
	return NULL;
}

void NameRenderSectors(const std::vector<int> &changed)
{
	std::vector<subsector_t *> open;
	for (int i : changed)
	{
		subsectors[i].render_sector = WallSector(subsectors[i]);
		if (subsectors[i].render_sector == NULL)
			open.push_back(&subsectors[i]);
	}
	for (bool named = true; named;)
	{
		named = false;
		for (size_t i = open.size(); i-- > 0;)
		{
			for (DWORD k = 0; k < open[i]->numlines && open[i]->render_sector == NULL; k++)
			{
				const seg_t *const partner = open[i]->firstline[k].PartnerSeg;
				if (partner != NULL)
					open[i]->render_sector = partner->Subsector->render_sector;
			}
			if (open[i]->render_sector != NULL)
			{
				open.erase(open.begin() + i);
				named = true;
			}
		}
	}
	for (subsector_t *ss : open)
		ss->render_sector = ss->sector;
}

void WriteLeaves(LevelPatch &patch)
{
	std::vector<char> gone(numsubsectors);
	std::set<const sector_t *> drawn;
	for (const TreePart &part : patch.parts)
	{
		for (int i : part.leaves)
		{
			gone[i] = 1;
			if (subsectors[i].numlines > 0 && (subsectors[i].flags & SSECF_DRAWN))
				drawn.insert(subsectors[i].sector);
		}
	}
	for (int i : patch.subsectors)
	{
		const TreeLeaf &from = g_room.tree.leaves[i];
		subsector_t &ss = subsectors[i];
		if (ss.numlines > 0)
		{
			patch.sectors.push_back(int(ss.sector - sectors));
			patch.sectors.push_back(int(ss.render_sector - sectors));
			patch.sections.push_back(PatchSection{ int(ss.sector - sectors), ss.mapsection });
		}
		if (gone[i] || ss.numlines == 0 || ss.sector != sectors + from.sector)
		{
			delete ss.BSP;
			for (FPortalCoverage &covered : ss.portalcoverage)
				delete[] covered.subsectors;
			ss = subsector_t();
			ss.polys = NULL;
			ss.BSP = NULL;
			ss.validcount = 0;
			ss.mapsection = 0;
			ss.portalcoverage[0] = ss.portalcoverage[1] = FPortalCoverage{ NULL, 0 };
			ss.sector = sectors + from.sector;
			ss.flags = drawn.count(ss.sector) != 0 ? SSECF_DRAWN : 0;
		}
		ss.sector = sectors + from.sector;
		ss.firstline = segs + from.first;
		ss.numlines = from.count;
	}
	for (int i : patch.subsectors)
		subsectors[i].flags = (subsectors[i].flags & ~SSECF_DEGENERATE) | (P_SubsectorDegenerate(&subsectors[i]) ? SSECF_DEGENERATE : 0);
	NameRenderSectors(patch.subsectors);
	for (int i : patch.subsectors)
	{
		if (subsectors[i].numlines == 0)
			continue;
		patch.sectors.push_back(int(subsectors[i].sector - sectors));
		patch.sectors.push_back(int(subsectors[i].render_sector - sectors));
	}
}

void WriteNodes(const std::vector<int> &changed)
{
	for (int i : changed)
	{
		const TreeNode &from = g_room.tree.nodes[i];
		node_t &n = nodes[i];
		n.x = Fixed(from.x);
		n.y = Fixed(from.y);
		n.dx = Fixed(from.dx);
		n.dy = Fixed(from.dy);
		n.len = float(std::hypot(double(zx::raw(n.dx)), double(zx::raw(n.dy))));
		for (int c = 0; c < 2; c++)
		{
			// [Doruk-Aksoy] A child with nothing in it is a box no view meets.
			const bool empty = from.box[c].left > from.box[c].right;
			n.bbox[c][BOXLEFT] = empty ? n.x : Fixed(from.box[c].left);
			n.bbox[c][BOXRIGHT] = empty ? n.x : Fixed(from.box[c].right);
			n.bbox[c][BOXBOTTOM] = empty ? n.y : Fixed(from.box[c].low);
			n.bbox[c][BOXTOP] = empty ? n.y : Fixed(from.box[c].high);
			SetChild(n, c, from.child[c]);
		}
	}
}

} // namespace

bool HasRoom()
{
	return g_room.made;
}

OwnVertices VertexRoom()
{
	return g_room.own;
}

void ForgetRoom()
{
	g_room = Room();
}

void MakeRoom(const OwnVertices &own)
{
	if (numsubsectors <= 0 || glsegextras == NULL)
		return;
	const bool same = gamenodes == nodes;
	const int spareNodes = Spare(kSpareNodes, numnodes), spareLeaves = Spare(kSpareNodes, numsubsectors), spareSegs = Spare(kSpareSegs, numsegs);
	const int spareVertices = Spare(kSpareSegs, numvertexes);

	// [Doruk-Aksoy] A slot no vertex has yet stands on the first one, inside every box made of them.
	const bool grown = numvertexes <= own.loaded;
	const int oldVertices = numvertexes, newVertices = (grown ? own.room : numvertexes) + spareVertices;
	vertex_t *const placed = new vertex_t[newVertices];
	for (int i = 0; i < newVertices; i++)
	{
		const vertex_t &from = vertexes[i < oldVertices ? i : 0];
		placed[i].x = from.x;
		placed[i].y = from.y;
	}
	for (int i = 0; i < numlines; i++)
	{
		lines[i].v1 = placed + (lines[i].v1 - vertexes);
		lines[i].v2 = placed + (lines[i].v2 - vertexes);
	}
	for (int i = 0; i < po_NumPolyobjs; i++)
	{
		for (unsigned int v = 0; v < polyobjs[i].Vertices.Size(); v++)
			polyobjs[i].Vertices[v] = placed + (polyobjs[i].Vertices[v] - vertexes);
	}

	subsector_t *const leaves = new subsector_t[numsubsectors + spareLeaves];
	seg_t *const pieces = new seg_t[numsegs + spareSegs];
	glsegextra_t *const extras = new glsegextra_t[numsegs + spareSegs];
	for (int i = 0; i < numsegs + spareSegs; i++)
	{
		if (i < numsegs)
		{
			pieces[i] = segs[i];
			pieces[i].v1 = placed + (segs[i].v1 - vertexes);
			pieces[i].v2 = placed + (segs[i].v2 - vertexes);
			extras[i].PartnerSeg = glsegextras[i].PartnerSeg;
		}
		else
		{
			pieces[i] = seg_t();
			pieces[i].v1 = pieces[i].v2 = placed;
			extras[i].PartnerSeg = DWORD_MAX;
		}
		extras[i].Subsector = pieces[i].Subsector = leaves;
	}
	for (int i = 0; i < numsubsectors + spareLeaves; i++)
	{
		if (i < numsubsectors)
		{
			leaves[i] = subsectors[i];
			leaves[i].firstline = pieces + (subsectors[i].firstline - segs);
			for (DWORD k = 0; k < leaves[i].numlines; k++)
				extras[leaves[i].firstline - pieces + k].Subsector = leaves + i;
			continue;
		}
		leaves[i].polys = NULL;
		leaves[i].BSP = NULL;
		leaves[i].firstline = pieces;
		leaves[i].numlines = 0;
		leaves[i].flags = SSECF_DEGENERATE;
		leaves[i].validcount = 0;
		leaves[i].mapsection = 0;
		leaves[i].portalcoverage[0] = leaves[i].portalcoverage[1] = FPortalCoverage{ NULL, 0 };
		leaves[i].sector = leaves[i].render_sector = sectors;
	}

	// [Doruk-Aksoy] The root stays the last one, where every walk starts, so the spare ones go before the rest; a level with a single subsector gets a root far to its left.
	const bool single = numnodes == 0;
	const int count = spareNodes + (single ? 1 : numnodes);
	node_t *const made = new node_t[count];
	subsector_t *const oldLeaves = subsectors;
	node_t *const oldNodes = nodes;
	delete[] segs;
	delete[] glsegextras;
	delete[] vertexes;
	nodes = made;
	subsectors = leaves;
	segs = pieces;
	glsegextras = extras;
	vertexes = placed;
	for (int i = 0; i < count; i++)
	{
		node_t &n = made[i];
		if (i >= spareNodes && !single)
		{
			n = oldNodes[i - spareNodes];
			for (int c = 0; c < 2; c++)
			{
				const size_t child = size_t(n.children[c]);
				SetChild(n, c, (child & 1) ? ~int(reinterpret_cast<const subsector_t *>(child - 1) - oldLeaves) : spareNodes + int(reinterpret_cast<const node_t *>(child) - oldNodes));
			}
			continue;
		}
		n.x = Fixed(-kFarOut);
		n.y = n.dx = 0;
		n.dy = FRACUNIT;
		n.len = float(zx::raw(n.dy));
		for (int c = 0; c < 2; c++)
		{
			n.bbox[c][BOXLEFT] = n.bbox[c][BOXRIGHT] = n.x;
			n.bbox[c][BOXBOTTOM] = n.bbox[c][BOXTOP] = n.y;
			SetChild(n, c, ~(numsubsectors + c));
		}
	}
	if (single)
	{
		Box box = ComputeBoxOf(Segment{ PointOf(vertexes[0]), PointOf(vertexes[0]) });
		for (int i = 0; i < newVertices; i++)
			ComputeWiden(box, PointOf(vertexes[i]));
		node_t &n = made[count - 1];
		n.bbox[0][BOXLEFT] = Fixed(box.left);
		n.bbox[0][BOXRIGHT] = Fixed(box.right);
		n.bbox[0][BOXBOTTOM] = Fixed(box.low);
		n.bbox[0][BOXTOP] = Fixed(box.high);
		SetChild(n, 0, ~0);
	}
	numnodes = count;
	numsubsectors += spareLeaves;
	numsegs += spareSegs;
	numvertexes = newVertices;
	if (same)
	{
		gamenodes = nodes;
		numgamenodes = numnodes;
		gamesubsectors = subsectors;
		numgamesubsectors = numsubsectors;
	}
	delete[] oldNodes;
	delete[] oldLeaves;
	g_room.made = true;
	g_room.taken = false;
	g_room.own = own;
}

void TakeTree(const MapModel &model)
{
	ZX_ZONE("leveledit/take");
	g_room.tree = ReadTree(model);
	g_room.taken = true;
}

bool PatchTree(const MapModel &model, const std::vector<TreeMove> &moves, const std::vector<std::vector<int>> &groups, LevelPatch &patch)
{
	if (!g_room.made || !g_room.taken || glsegextras == NULL)
		return false;
	ZX_ZONE("leveledit/tree");
	TreeChange change;
	g_room.taken = g_room.tree.Rebuild(model, moves, change, groups) && change.Sound();
	ZX_COUNT("leveledit/tries", "tries", change.tries);
	if (!g_room.taken)
		return false;
	patch.nodes.swap(change.nodes);
	patch.subsectors.swap(change.leaves);
	patch.segs.swap(change.segs);
	patch.vertices.swap(change.vertices);
	patch.parts.swap(change.parts);
	patch.cores.swap(change.cores);
	std::vector<char> changed(g_room.tree.leaves.size());
	for (int i : patch.subsectors)
		changed[i] = 1;
	for (const TreeCore &core : patch.cores)
	{
		for (int i : core.leaves)
		{
			if (!changed[i])
				patch.carried.push_back(i);
		}
	}
	ZX_COUNT("leveledit/cores", "cores", int(patch.cores.size()));
	ZX_COUNT("leveledit/carried", "subsectors", int(patch.carried.size()));
	ZX_COUNT("leveledit/remade", "subsectors", int(patch.subsectors.size()));
	return true;
}

void WriteTree(LevelPatch &patch)
{
	ZX_ZONE("leveledit/write");
	UseOneTree();
	WriteVertices(patch.vertices);
	WriteSegs(patch.segs);
	WriteLeaves(patch);
	WriteNodes(patch.nodes);
}

TreeFaults CheckTree(const MapModel &model)
{
	return ComputeTreeFaults(ReadTree(model), model);
}

}} // namespace zx::leveledit
