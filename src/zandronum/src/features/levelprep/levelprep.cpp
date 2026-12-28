/*
** levelprep.cpp
** Initializes the data structures required by the GL renderer to handle
** a level
**
**---------------------------------------------------------------------------
** Copyright 2005 Christoph Oelckers
** All rights reserved.
**
** Redistribution and use in source and binary forms, with or without
** modification, are permitted provided that the following conditions
** are met:
**
** 1. Redistributions of source code must retain the above copyright
**    notice, this list of conditions and the following disclaimer.
** 2. Redistributions in binary form must reproduce the above copyright
**    notice, this list of conditions and the following disclaimer in the
**    documentation and/or other materials provided with the distribution.
** 3. The name of the author may not be used to endorse or promote products
**    derived from this software without specific prior written permission.
** 4. When not used as part of GZDoom or a GZDoom derivative, this code will be
**    covered by the terms of the GNU Lesser General Public License as published
**    by the Free Software Foundation; either version 2.1 of the License, or (at
**    your option) any later version.
** 5. Full disclosure of the entire project's source code, except for third
**    party libraries is mandatory. (NOTE: This clause is non-negotiable!)
**
** THIS SOFTWARE IS PROVIDED BY THE AUTHOR ``AS IS'' AND ANY EXPRESS OR
** IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
** OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
** IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR ANY DIRECT, INDIRECT,
** INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT
** NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
** DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
** THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
** (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
** THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
**---------------------------------------------------------------------------
**
*/

// [rc4l] A loaded level readied for either renderer, moved from gl/data/gl_setup.cpp: map sections, each sector's subsectors and vertices, transparent doors, the vertices' sectors and side segs; GL's own part stays in gl/data/gl_data.cpp.

#include "doomtype.h"
#include "colormatcher.h"
#include "i_system.h"
#include "p_local.h"
#include "p_lnspec.h"
#include "c_dispatch.h"
#include "r_sky.h"
#include "sc_man.h"
#include "w_wad.h"
#include "gi.h"
#include "p_setup.h"
#include "g_level.h"

#include "m_misc.h"
#include "c_cvars.h"
#include "features/levelprep/levelprep.h"
#include "features/rendersettings/rendersettings.h"   // [rc4l] fogdensity, outsidefogdensity, skyfog
#include "features/rendersettings/computation/mapoptions_compute.h"   // [rc4l] ComputeGlobalFogParameter
#include "features/stackportals/stackportals.h"   // [rc4l] gl_InitPortals, portals
#include "features/levelmesh/flatmesh.h"   // [rc4l] SetStackViewCapacity
#include "features/dynlights/dynlight.h"   // [rc4l] ADynamicLight
#include "features/materials/material.h"   // [rc4l] FMaterial::FlushAll
#include "features/nodeholes/nodeholes.h"   // [Doruk-Aksoy] FindHoles, ForgetHoles
#include "features/bigmaps/computation/floodfill_compute.h"   // [Doruk-Aksoy] ComputeFloodFill for DoSetMapSection

#include "features/level-patch/removedline.h"   // [Doruk-Aksoy] IsRemoved
#include "features/level-patch/levelpatch.h"

#include <algorithm>
#include <cstddef>
#include <unordered_map>
#include <utility>
#include <vector>

void InitGLRMapinfoData();

//-----------------------------------------------------------------------------
//
// Adjust sprite offsets for GL rendering (IWAD resources only)
//
//-----------------------------------------------------------------------------

static void AdjustSpriteOffsets()
{
	static bool done=false;
	char name[30];

	if (done) return;
	done=true;

	mysnprintf(name, countof(name), "sprofs/%s.sprofs", GameNames[gameinfo.gametype]);
	int lump = Wads.CheckNumForFullName(name);
	if (lump>=0)
	{
		FScanner sc;
		sc.OpenLumpNum(lump);
		FMaterial::FlushAll();   // [rc4l] not through GLRenderer, which a launch without GL does not have
		int ofslumpno = Wads.GetLumpFile(lump);
		while (sc.GetString())
		{
			int x,y;
			FTextureID texno = TexMan.CheckForTexture(sc.String, FTexture::TEX_Sprite);
			sc.GetNumber();
			x=sc.Number;
			sc.GetNumber();
			y=sc.Number;

			if (texno.isValid())
			{
				FTexture * tex = TexMan[texno];

				int lumpnum = tex->GetSourceLump();
				// We only want to change texture offsets for sprites in the IWAD or the file this lump originated from.
				if (lumpnum >= 0 && lumpnum < Wads.GetNumLumps())
				{
					int wadno = Wads.GetLumpFile(lumpnum);
					if (wadno==FWadCollection::IWAD_FILENUM || wadno == ofslumpno)
					{
						tex->LeftOffset=x;
						tex->TopOffset=y;
						tex->KillNative();
					}
				}
			}
		}
	}
}

static int LS_SetGlobalFogParameter (line_t *ln, AActor *it, bool backSide,
	int arg0, int arg1, int arg2, int arg3, int arg4)
{
// SetGlobalFogParameter (type, value)
	return zx::rendersettings::ComputeGlobalFogParameter(arg0, arg1, fogdensity, outsidefogdensity, skyfog);
}



// [rc4l] Once per game start: the light special MAPINFO's fog needs, and the IWAD's sprite offsets.

static void InitData()
{
	LineSpecials[157] = LS_SetGlobalFogParameter;
	// [BB] This is set in p_lnspec.cpp
	//LineSpecials[159] = LS_Sector_SetPlaneReflection;
	AdjustSpriteOffsets();
}

//==========================================================================
//
// 
//
//==========================================================================

static void DoSetMapSection(subsector_t *sub, int num)
{
	// [Doruk-Aksoy] Walked with a stack of its own, as recursion overflowed on a region of tens of thousands of subsectors.
	zx::bigmaps::ComputeFloodFill(sub,
		[num](subsector_t *s) { if (s->mapsection == num) return false; assert(s->mapsection == 0); s->mapsection = num; return true; },
		[](subsector_t *s, std::vector<subsector_t *> &out)
		{
			for (DWORD i = 0; i < s->numlines; i++)
			{
				const seg_t *seg = s->firstline + i;
				if (seg->PartnerSeg) out.push_back(seg->PartnerSeg->Subsector);
			}
		});
}

//==========================================================================
//
// Merge sections. This is needed in case the map contains errors
// like overlapping lines resulting in abnormal subsectors.
//
// This function ensures that any vertex position can only be in one section.
//
//==========================================================================

struct cvertex_t
{
	fixed_t x, y;

	operator int () const { return (int)(((x>>16)&0xffff) | y); }
	bool operator!= (const cvertex_t &other) const { return x != other.x || y != other.y; }
	cvertex_t& operator =(const vertex_t *v) { x = v->x; y = v->y; return *this; }
};

typedef TMap<cvertex_t, int> FSectionVertexMap;

static int MergeMapSections(int num)
{
	FSectionVertexMap vmap;
	FSectionVertexMap::Pair *pair;
	TArray<int> sectmap;
	TArray<bool> sectvalid;
	sectmap.Resize(num);
	sectvalid.Resize(num);
	for(int i=0;i<num;i++) 
	{
		sectmap[i] = -1;
		sectvalid[i] = true;
	}
	int mergecount = 1;


	cvertex_t vt;

	// [Doruk-Aksoy] Each subsector's own segs, so the spare ones features/level-edit keeps join nothing.
	TArray<seg_t *> used;
	for(int i=0;i<numsubsectors;i++)
		for(DWORD j=0;j<subsectors[i].numlines;j++) used.Push(subsectors[i].firstline + j);

	// first step: Set mapsection for all vertex positions.
	for(unsigned i=0;i<used.Size();i++)
	{
		seg_t * seg = used[i];
		int section = seg->Subsector->mapsection;
		for(int j=0;j<2;j++)
		{
			vt = j==0? seg->v1:seg->v2;
			vmap[vt] = section;
		}
	}

	// second step: Check if any seg references more than one mapsection, either by subsector or by vertex
	for(unsigned i=0;i<used.Size();i++)
	{
		seg_t * seg = used[i];
		int section = seg->Subsector->mapsection;
		for(int j=0;j<2;j++)
		{
			vt = j==0? seg->v1:seg->v2;
			int vsection = vmap[vt];

			if (vsection != section)
			{
				// These 2 sections should be merged
				for(int k=0;k<numsubsectors;k++)
				{
					if (subsectors[k].mapsection == vsection) subsectors[k].mapsection = section;
				}
				FSectionVertexMap::Iterator it(vmap);
				while (it.NextPair(pair))
				{
					if (pair->Value == vsection) pair->Value = section;
				}
				sectvalid[vsection-1] = false;
			}
		}
	}
	for(int i=0;i<num;i++)
	{
		if (sectvalid[i]) sectmap[i] = mergecount++;
	}
	for(int i=0;i<numsubsectors;i++)
	{
		if (subsectors[i].mapsection == 0) continue;	// [Doruk-Aksoy] a spare one
		subsectors[i].mapsection = sectmap[subsectors[i].mapsection-1];
		assert(subsectors[i].mapsection!=-1);
	}
	return mergecount-1;
}

//==========================================================================
//
// 
//
//==========================================================================

static void SetMapSections()
{
	int num = 0;
	// [Doruk-Aksoy] One pass, since a subsector passed stays in its section; the spare ones features/level-edit keeps are in none.
	for(int i=0; i<numsubsectors; i++)
		if (subsectors[i].mapsection == 0 && subsectors[i].numlines > 0) DoSetMapSection(&subsectors[i], ++num);
	num = MergeMapSections(num);
	currentmapsection.Resize(1 + num/8);
#ifdef DEBUG
	Printf("%d map sections found\n", num);
#endif
}

//==========================================================================
//
// prepare subsectors for GL rendering
// - analyze rendering hacks using open sectors
// - assign a render sector (for self referencing sectors)
// - calculate a bounding box
//
//==========================================================================

static void SpreadHackedFlag(subsector_t * sub)
{
	// The subsector pointer hasn't been set yet!
	for(DWORD i=0;i<sub->numlines;i++)
	{
		seg_t * seg = sub->firstline + i;

		if (seg->PartnerSeg)
		{
			subsector_t * sub2 = seg->PartnerSeg->Subsector;

			if (!(sub2->hacked&1) && sub2->render_sector == sub->render_sector)
			{
				sub2->hacked|=1;
				sub->hacked &= ~4;
				SpreadHackedFlag (sub2);
			}
		}
	}
}


//==========================================================================
//
// 
//
//==========================================================================

// [Doruk-Aksoy] The blocks PrepareLevel cut every sector's subsectors and every side's segs from, and the lists a patch made anew since.
static subsector_t **s_subsectorBlock = NULL;
static seg_t **s_segBlock = NULL;
static std::unordered_map<int, std::vector<subsector_t *> > s_sectorSubs;
static std::unordered_map<int, std::vector<seg_t *> > s_sideSegs;

// marks a malformed subsector so rendering tricks using it can be handled more easily
static void MarkHacked(subsector_t &sub)
{
	if (sub.sector != sub.render_sector) return;
	seg_t * seg = sub.firstline;
	for(DWORD j=0;j<sub.numlines;j++)
	{
		if (!(sub.hacked&1) && seg[j].linedef==0 && 
				seg[j].PartnerSeg!=NULL && 
				sub.render_sector != seg[j].PartnerSeg->Subsector->render_sector)
		{
			DPrintf("Found hack: (%d,%d) (%d,%d)\n", seg[j].v1->x>>16, seg[j].v1->y>>16, seg[j].v2->x>>16, seg[j].v2->y>>16);
			sub.hacked|=5;
			SpreadHackedFlag(&sub);
		}
		if (seg[j].PartnerSeg==NULL) sub.hacked|=2;	// used for quick termination checks
	}
}

static void PrepareSectorData()
{
	int 				i;
	subsector_t *		ss;

	// now group the subsectors by sector
	subsector_t ** subsectorbuffer = s_subsectorBlock = new subsector_t * [numsubsectors];

	// [Doruk-Aksoy] Without the spare ones features/level-edit keeps, which hold no lines.
	for(i=0, ss=subsectors; i<numsubsectors; i++, ss++)
	{
		if (ss->numlines > 0) ss->render_sector->subsectorcount++;
	}

	for (i=0; i<numsectors; i++) 
	{
		sectors[i].subsectors = subsectorbuffer;
		subsectorbuffer += sectors[i].subsectorcount;
		sectors[i].subsectorcount = 0;
	}
	
	for(i=0, ss = subsectors; i<numsubsectors; i++, ss++)
	{
		if (ss->numlines > 0) ss->render_sector->subsectors[ss->render_sector->subsectorcount++]=ss;
	}

	for (i = 0; i < numsubsectors; i++) MarkHacked(subsectors[i]);
	SetMapSections();
}

//==========================================================================
//
// Some processing for transparent door hacks using a floor raised by 1 map unit
// - This will be used to lower the floor of such sectors by one map unit
//
//==========================================================================

static void PrepareTransparentDoors(sector_t * sector)
{
	bool solidwall=false;
	int notextures=0;
	int nobtextures=0;
	int selfref=0;
	int i;
	sector_t * nextsec=NULL;

#ifdef _DEBUG
	if (sector-sectors==2)
	{
		int a = 0;
	}
#endif

	P_Recalculate3DFloors(sector);
	if (sector->subsectorcount==0) return;

	sector->transdoorheight=sector->GetPlaneTexZ(sector_t::floor);
	sector->transdoor= !(sector->e->XFloor.ffloors.Size() || sector->heightsec || sector->floorplane.a || sector->floorplane.b);

	if (sector->transdoor)
	{
		for (i=0; i<sector->linecount; i++)
		{
			if (sector->lines[i]->frontsector==sector->lines[i]->backsector) 
			{
				selfref++;
				continue;
			}

			sector_t * sec=getNextSector(sector->lines[i], sector);
			if (sec==NULL) 
			{
				solidwall=true;
				continue;
			}
			else
			{
				nextsec=sec;

				int side = sector->lines[i]->sidedef[0]->sector == sec;

				if (sector->GetPlaneTexZ(sector_t::floor)!=sec->GetPlaneTexZ(sector_t::floor)+FRACUNIT) 
				{
					sector->transdoor=false;
					return;
				}
				if (!sector->lines[i]->sidedef[1-side]->GetTexture(side_t::top).isValid()) notextures++;
				if (!sector->lines[i]->sidedef[1-side]->GetTexture(side_t::bottom).isValid()) nobtextures++;
			}
		}
		if (sector->GetTexture(sector_t::ceiling)==skyflatnum)
		{
			sector->transdoor=false;
			return;
		}

		if (selfref+nobtextures!=sector->linecount)
		{
			sector->transdoor=false;
		}

		if (selfref+notextures!=sector->linecount)
		{
			// This is a crude attempt to fix an incorrect transparent door effect I found in some
			// WolfenDoom maps but considering the amount of code required to handle it I left it in.
			// Do this only if the sector only contains one-sided walls or ones with no lower texture.
			if (solidwall)
			{
				if (solidwall+nobtextures+selfref==sector->linecount && nextsec)
				{
					sector->heightsec=nextsec;
					sector->heightsec->MoreFlags=0;
				}
				sector->transdoor=false;
			}
		}
	}
}

//==========================================================================
//
// 
//
//==========================================================================

static void AddToVertex(const sector_t * sec, TArray<int> & list)
{
	int secno = int(sec-sectors);

	for(unsigned i=0;i<list.Size();i++)
	{
		if (list[i]==secno) return;
	}
	list.Push(secno);
}

//==========================================================================
//
// Attach sectors to vertices - used to generate vertex height lists
//
//==========================================================================

// [Doruk-Aksoy] The sectors a line adds to its vertices' lists.
static void AddLineSectors(const line_t &line, TArray<int> &list)
{
	for(int k=0;k<2;k++)
	{
		sector_t * sec = k==0? line.frontsector : line.backsector;

		if (sec)
		{
			extsector_t::xfloor &x = sec->e->XFloor;

			AddToVertex(sec, list);
			if (sec->heightsec) AddToVertex(sec->heightsec, list);

			for(unsigned l=0;l<x.ffloors.Size();l++)
			{
				F3DFloor * rover = x.ffloors[l];
				if(!(rover->flags & FF_EXISTS)) continue;
				if (rover->flags&FF_NOSHADE) continue; // FF_NOSHADE doesn't create any wall splits 

				AddToVertex(rover->model, list);
			}
		}
	}
}

static void ForgetVertexSectors(vertex_t &v)
{
	if (v.numsectors > 0)
	{
		delete [] v.sectors;
		delete [] v.heightlist;
	}
	v.sectors = NULL;
	v.heightlist = NULL;
	v.numsectors = 0;
}

static void SetVertexSectors(vertex_t &v, const TArray<int> &list)
{
	const int cnt = list.Size();

	v.dirty = true;
	v.numheights=0;
	v.numsectors = 0;
	if (cnt>1)
	{
		v.numsectors= cnt;
		v.sectors=new sector_t*[cnt];
		v.heightlist = new float[cnt*2];
		for(int j=0;j<cnt;j++)
		{
			v.sectors[j] = &sectors[list[j]];
		}
	}
}

static void InitVertexData()
{
	TArray<int> * vt_sectorlists = new TArray<int>[numvertexes];

	for(int i=0;i<numlines;i++)
	{
		if (zx::leveledit::IsRemoved(lines[i])) continue;
		AddLineSectors(lines[i], vt_sectorlists[lines[i].v1-vertexes]);
		AddLineSectors(lines[i], vt_sectorlists[lines[i].v2-vertexes]);
	}

	for(int i=0;i<numvertexes;i++) SetVertexSectors(vertexes[i], vt_sectorlists[i]);

	delete [] vt_sectorlists;
}

//==========================================================================
//
//
//
//==========================================================================

static void GetSideVertices(int sdnum, FVector2 *v1, FVector2 *v2)
{
	line_t *ln = sides[sdnum].linedef;
	if (ln->sidedef[0] == &sides[sdnum]) 
	{
		v1->X = ln->v1->fx;
		v1->Y = ln->v1->fy;
		v2->X = ln->v2->fx;
		v2->Y = ln->v2->fy;
	}
	else
	{
		v2->X = ln->v1->fx;
		v2->Y = ln->v1->fy;
		v1->X = ln->v2->fx;
		v1->Y = ln->v2->fy;
	}
}

static int STACK_ARGS segcmp(const void *a, const void *b)
{
	seg_t *A = *(seg_t**)a;
	seg_t *B = *(seg_t**)b;
	return xs_RoundToInt((real64)(double(FRACUNIT)*double((A->sidefrac - B->sidefrac))));
}

// [Doruk-Aksoy] How far along its side a seg ends, which orders the side's segs.
static void SetSideFrac(seg_t *seg)
{
	FVector2 sidestart, sideend, segend(seg->v2->fx, seg->v2->fy);
	GetSideVertices(int(seg->sidedef - sides), &sidestart, &sideend);

	sideend -=sidestart;
	segend -= sidestart;

	seg->sidefrac = float(segend.Length() / sideend.Length());
}

//==========================================================================
//
// Group segs to sidedefs
//
//==========================================================================

static void PrepareSegs()
{
	int *segcount = new int[numsides];
	int realsegs = 0;

	// Get floatng point coordinates of vertices
	for(int i = 0; i < numvertexes; i++)
	{
		vertexes[i].fx = FIXED2FLOAT(vertexes[i].x);
		vertexes[i].fy = FIXED2FLOAT(vertexes[i].y);
		vertexes[i].dirty = true;
	}

	// count the segs
	memset(segcount, 0, numsides * sizeof(int));
	
	// set up the extra data in case the map was loaded with regular nodes that might pass as GL nodes.
	if (glsegextras == NULL)
	{
		for(int i=0;i<numsegs;i++)
		{
			segs[i].PartnerSeg = NULL;
		}
		for (int i=0; i<numsubsectors; i++)
		{
			int seg = int(subsectors[i].firstline-segs);
			for(DWORD j=0;j<subsectors[i].numlines;j++)
			{
				segs[j+seg].Subsector = &subsectors[i];
			}
		}
	}
	else
	{
		for(int i=0;i<numsegs;i++)
		{
			seg_t *seg = &segs[i];

			// Account for ZDoom space optimizations that cannot be done for GL
			unsigned int partner= glsegextras[i].PartnerSeg;
			if (partner < unsigned(numsegs))  seg->PartnerSeg = &segs[partner];
			else seg->PartnerSeg = NULL;
			seg->Subsector = glsegextras[i].Subsector;
		}
	}

	for(int i=0;i<numsegs;i++)
	{
		seg_t *seg = &segs[i];

		if (seg->sidedef == NULL) continue;	// miniseg
		int sidenum = int(seg->sidedef - sides);

		realsegs++;
		segcount[sidenum]++;
		SetSideFrac(seg);
	}

	// allocate memory
	sides[0].segs = s_segBlock = new seg_t*[realsegs];
	sides[0].numsegs = 0;

	for(int i = 1; i < numsides; i++)
	{
		sides[i].segs = sides[i-1].segs + segcount[i-1];
		sides[i].numsegs = 0;
	}
	delete [] segcount;

	// assign the segs
	for(int i=0;i<numsegs;i++)
	{
		seg_t *seg = &segs[i];
		if (seg->sidedef != NULL) seg->sidedef->segs[seg->sidedef->numsegs++] = seg;
	}

	// sort the segs
	for(int i = 0; i < numsides; i++)
	{
		if (sides[i].numsegs > 1) qsort(sides[i].segs, sides[i].numsegs, sizeof(seg_t*), segcmp);
	}
}

// [rc4l] Initialize the level data for either renderer.
extern int restart;

namespace zx { namespace levelprep {

static std::vector<int> s_checkmap;   // [Doruk-Aksoy] ListSectorVertices', kept for a patch's few sectors

// [Doruk-Aksoy] A sector's vertices, each once in the order its lines name them; `checkmap` holds the last sector each was in.
static void ListSectorVertices(int sector, std::vector<int> &checkmap)
{
	sector_t &s = sectors[sector];
	// This ignores vertices only used for seg splitting because those aren't needed here
	for(int j = 0; j < s.linecount; j++)
	{
		line_t *l = s.lines[j];
		if (l->sidedef[0]->Flags & WALLF_POLYOBJ) continue;	// don't bother with polyobjects

		for (vertex_t *v : { l->v1, l->v2 })
		{
			if (checkmap[v - vertexes] == sector) continue;
			checkmap[v - vertexes] = sector;
			s.e->vertices.Push(v);
			v->dirty = true;
		}
	}
}

void PrepareLevel()
{
	int i;

	static int datadone=-1;


	if (datadone != restart)
	{
		datadone = restart;
		InitData();
	}

	PrepareSegs();
	zx::nodeholes::FindHoles();
	PrepareSectorData();
	InitVertexData();
	s_checkmap.assign(numvertexes, -1);
	for(i=0;i<numsectors;i++) 
	{
		sectors[i].sectornum = i;
		PrepareTransparentDoors(&sectors[i]);
		ListSectorVertices(i, s_checkmap);
	}

	gl_InitPortals();
	// [rc4l] As many stacked views as the level has portals, so a view never waits for a slot.
	zx::levelmesh::SetStackViewCapacity(StackPortalsInUse());

	InitGLRMapinfoData();
}



// [Doruk-Aksoy] A side's segs again: those it kept and those the change gave it.
static void ListSideSegs(int side, const std::vector<seg_t *> &changed)
{
	side_t &sd = sides[side];
	std::vector<seg_t *> now;
	for (int i = 0; i < sd.numsegs; i++)
		if (sd.segs[i]->sidedef == &sd) now.push_back(sd.segs[i]);
	now.insert(now.end(), changed.begin(), changed.end());
	std::sort(now.begin(), now.end());
	now.erase(std::unique(now.begin(), now.end()), now.end());
	for (seg_t *seg : now) SetSideFrac(seg);
	std::stable_sort(now.begin(), now.end(), [](const seg_t *a, const seg_t *b) { return a->sidefrac < b->sidefrac; });
	std::vector<seg_t *> &list = s_sideSegs[side];
	list.swap(now);
	sd.segs = list.data();
	sd.numsegs = int(list.size());
}

// [Doruk-Aksoy] A sector's subsectors again, those of the change among them.
static void ListSectorSubs(int sector, const std::vector<int> &changed)
{
	sector_t &s = sectors[sector];
	std::vector<subsector_t *> now;
	for (int i = 0; i < s.subsectorcount; i++)
		if (s.subsectors[i]->render_sector == &s && s.subsectors[i]->numlines > 0) now.push_back(s.subsectors[i]);
	for (int i : changed)
		if (subsectors[i].render_sector == &s && subsectors[i].numlines > 0) now.push_back(&subsectors[i]);
	std::sort(now.begin(), now.end());
	now.erase(std::unique(now.begin(), now.end()), now.end());
	std::vector<subsector_t *> &list = s_sectorSubs[sector];
	list.swap(now);
	s.subsectors = list.data();
	s.subsectorcount = int(list.size());
}

// [Doruk-Aksoy] New subsectors join the map section of those across their segs, or the one their sector was in when a whole section is new; false when neither tells.
static void JoinMapSections(const leveledit::LevelPatch &patch)
{
	std::vector<int> open;
	for (int i : patch.subsectors)
		if (subsectors[i].numlines > 0 && subsectors[i].mapsection == 0) open.push_back(i);
	std::unordered_map<int, int> sectionOf;
	for (const leveledit::PatchSection &p : patch.sections)
	{
		const auto known = sectionOf.emplace(p.sector, p.section);
		if (!known.second && known.first->second != p.section) known.first->second = 0;
	}
	const auto fromSector = [&sectionOf](int i)
	{
		const auto was = sectionOf.find(int(subsectors[i].sector - sectors));
		subsectors[i].mapsection = short(was != sectionOf.end() ? was->second : 0);
		return subsectors[i].mapsection != 0;
	};
	for (bool joined = true; joined && !open.empty();)
	{
		joined = false;
		for (size_t k = open.size(); k-- > 0;)
		{
			subsector_t &sub = subsectors[open[k]];
			for (DWORD j = 0; j < sub.numlines && sub.mapsection == 0; j++)
				if (sub.firstline[j].PartnerSeg != NULL) sub.mapsection = sub.firstline[j].PartnerSeg->Subsector->mapsection;
			if (sub.mapsection == 0) continue;
			open.erase(open.begin() + k);
			joined = true;
		}
		// [Doruk-Aksoy] One at a time, as its neighbours may join it.
		joined = joined || std::any_of(open.begin(), open.end(), fromSector);
	}
	if (open.empty()) return;
	// [Doruk-Aksoy] What is left lies in the void apart from everything, so each such part is a section of its own.
	int last = 0;
	for (int i = 0; i < numsubsectors; i++) last = std::max(last, int(subsectors[i].mapsection));
	for (int i : open)
		if (subsectors[i].mapsection == 0) DoSetMapSection(&subsectors[i], ++last);
	if (currentmapsection.Size() < unsigned(1 + last/8)) currentmapsection.Resize(1 + last/8);
	ClearMapSections();
}

// [Doruk-Aksoy] The hacked marks of every sector one of the changed subsectors is in or next to, each subsector whose mark changed joining the patch.
static void MarkHackedAgain(leveledit::LevelPatch &patch)
{
	std::vector<int> near = patch.sectors;
	for (int i : patch.subsectors)
		for (DWORD j = 0; j < subsectors[i].numlines; j++)
		{
			const seg_t *const partner = subsectors[i].firstline[j].PartnerSeg;
			if (partner != NULL) near.push_back(int(partner->Subsector->render_sector - sectors));
		}
	std::sort(near.begin(), near.end());
	near.erase(std::unique(near.begin(), near.end()), near.end());
	std::vector<std::pair<subsector_t *, int> > was;
	for (int s : near)
		for (int k = 0; k < sectors[s].subsectorcount; k++)
		{
			subsector_t *const sub = sectors[s].subsectors[k];
			was.push_back(std::make_pair(sub, int(sub->hacked)));
			sub->hacked = 0;
		}
	for (const std::pair<subsector_t *, int> &w : was) MarkHacked(*w.first);
	const size_t given = patch.subsectors.size();
	for (const std::pair<subsector_t *, int> &w : was)
		if (w.first->hacked != w.second) patch.subsectors.push_back(int(w.first - subsectors));
	if (patch.subsectors.size() == given) return;
	std::sort(patch.subsectors.begin(), patch.subsectors.end());
	patch.subsectors.erase(std::unique(patch.subsectors.begin(), patch.subsectors.end()), patch.subsectors.end());
}

bool PatchLevel(leveledit::LevelPatch &patch)
{
	// [Doruk-Aksoy] A stacked portal keeps the shape of every subsector it covers, a mirror's or horizon's sides are found as a level starts, and a polyobject is cut into the subsectors it lies in.
	if (s_segBlock == NULL || portals.Size() > 0 || po_NumPolyobjs > 0) return false;
	for (int i : patch.lines)
		if (lines[i].special == Line_Mirror || lines[i].special == Line_Horizon) return false;
	for (int i : patch.subsectors) zx::nodeholes::ForgetHole(i);
	for (int i : patch.carried) zx::nodeholes::ForgetHole(i);

	// [Doruk-Aksoy] A side that only went along has the segs it had, as far along it as they were.
	std::vector<char> along(numsides);
	for (int i : patch.carried)
		for (DWORD k = 0; k < subsectors[i].numlines; k++)
			if (subsectors[i].firstline[k].sidedef != NULL) along[subsectors[i].firstline[k].sidedef - sides] = 1;
	std::unordered_map<int, std::vector<seg_t *> > bySide;
	for (int i : patch.segs)
		if (segs[i].sidedef != NULL) bySide[int(segs[i].sidedef - sides)].push_back(&segs[i]);
	for (int i : patch.lines)
		for (const side_t *side : lines[i].sidedef)
		{
			if (side == NULL) continue;
			patch.sides.push_back(int(side - sides));
			if (!along[side - sides] || std::any_of(side->segs, side->segs + side->numsegs, [side](const seg_t *seg) { return seg->sidedef != side; })) bySide[int(side - sides)];
		}
	for (const std::pair<const int, std::vector<seg_t *> > &s : bySide)
	{
		ListSideSegs(s.first, s.second);
		patch.sides.push_back(s.first);
	}
	std::sort(patch.sides.begin(), patch.sides.end());
	patch.sides.erase(std::unique(patch.sides.begin(), patch.sides.end()), patch.sides.end());

	for (int s : patch.sectors) ListSectorSubs(s, patch.subsectors);
	JoinMapSections(patch);
	MarkHackedAgain(patch);

	for (const leveledit::PatchCorner &c : patch.corners)
	{
		TArray<int> list;
		for (int line : c.lines) AddLineSectors(lines[line], list);
		ForgetVertexSectors(vertexes[c.vertex]);
		SetVertexSectors(vertexes[c.vertex], list);
	}
	for (int s : patch.sectors)
	{
		sectors[s].e->vertices.Clear();
		ListSectorVertices(s, s_checkmap);
	}
	// [Doruk-Aksoy] A sector's number is in the map only until the next patch, which may ask of it again.
	for (int s : patch.sectors)
		for (unsigned i = 0; i < sectors[s].e->vertices.Size(); i++) s_checkmap[sectors[s].e->vertices[i] - vertexes] = -1;
	for (int s : patch.madeSectors) PrepareTransparentDoors(&sectors[s]);
	for (int s : patch.floorSectors) PrepareTransparentDoors(&sectors[s]);
	return true;
}

// [rc4l] Clean up all the level data for the last level.

void CleanLevel()
{
	zx::nodeholes::ForgetHoles();
	// Dynamic lights must be destroyed before the sector information here is deleted.
	TThinkerIterator<ADynamicLight> it(STAT_DLIGHT);
	AActor * mo=it.Next();
	while (mo)
	{
		AActor * next = it.Next();
		mo->Destroy();
		mo=next;
	}
	ForgetGeometry();
}

void ForgetGeometry()
{
	if (vertexes != NULL)
	{
		for(int i = 0; i < numvertexes; i++) ForgetVertexSectors(vertexes[i]);
	}

	delete [] s_segBlock;
	delete [] s_subsectorBlock;
	s_segBlock = NULL;
	s_subsectorBlock = NULL;
	s_sideSegs.clear();
	s_sectorSubs.clear();
	if (sides) sides[0].segs = NULL;
	if (sectors) sectors[0].subsectors = NULL;
	for (int i=0;i<numsectors;i++)
	{
		sectors[i].subsectorcount = 0;
		sectors[i].e->vertices.Clear();
	}
	for (int i=0;i<numsubsectors;i++)
	{
		// [Doruk-Aksoy] Found again for the next level's, or the same one's after a change.
		subsectors[i].mapsection = 0;
		subsectors[i].hacked = 0;
		for(int j=0;j<2;j++)
		{
			if (subsectors[i].portalcoverage[j].subsectors != NULL)
			{
				delete [] subsectors[i].portalcoverage[j].subsectors;
				subsectors[i].portalcoverage[j].subsectors = NULL;
			}
		}
	}
	for(unsigned i=0;i<portals.Size(); i++)
	{
		delete portals[i];
	}
	portals.Clear();
}

}} // namespace zx::levelprep


//==========================================================================
//
//
//
//==========================================================================

DIAG_ONLY_CCMD(listmapsections)
{
	for(int i=0;i<100;i++)
	{
		for (int j=0;j<numsubsectors;j++)
		{
			if (subsectors[j].mapsection == i)
			{
				Printf("Mapsection %d, sector %d, line %d\n", i, subsectors[j].render_sector->sectornum, int(subsectors[j].firstline->linedef-lines));
				break;
			}
		}
	}
}

//==========================================================================
//
// dumpgeometry
//
//==========================================================================

DIAG_ONLY_CCMD(dumpgeometry)
{
	for(int i=0;i<numsectors;i++)
	{
		sector_t * sector = &sectors[i];

		Printf(PRINT_LOG, "Sector %d\n",i);
		for(int j=0;j<sector->subsectorcount;j++)
		{
			subsector_t * sub = sector->subsectors[j];

			Printf(PRINT_LOG, "    Subsector %d - real sector = %d - %s\n", int(sub-subsectors), sub->sector->sectornum, sub->hacked&1? "hacked":"");
			for(DWORD k=0;k<sub->numlines;k++)
			{
				seg_t * seg = sub->firstline + k;
				if (seg->linedef)
				{
				Printf(PRINT_LOG, "      (%4.4f, %4.4f), (%4.4f, %4.4f) - seg %d, linedef %d, side %d", 
					FIXED2FLOAT(seg->v1->x), FIXED2FLOAT(seg->v1->y), FIXED2FLOAT(seg->v2->x), FIXED2FLOAT(seg->v2->y),
					int(seg-segs), int(seg->linedef-lines), seg->sidedef != seg->linedef->sidedef[0]);
				}
				else
				{
					Printf(PRINT_LOG, "      (%4.4f, %4.4f), (%4.4f, %4.4f) - seg %d, miniseg", 
						FIXED2FLOAT(seg->v1->x), FIXED2FLOAT(seg->v1->y), FIXED2FLOAT(seg->v2->x), FIXED2FLOAT(seg->v2->y),
						int(seg-segs));
				}
				if (seg->PartnerSeg) 
				{
					subsector_t * sub2 = seg->PartnerSeg->Subsector;
					Printf(PRINT_LOG, ", back sector = %d, real back sector = %d", sub2->render_sector->sectornum, seg->PartnerSeg->frontsector->sectornum);
				}
				else if (seg->backsector)
				{
					Printf(PRINT_LOG, ", back sector = %d (no partnerseg)", seg->backsector->sectornum);
				}

				Printf(PRINT_LOG, "\n");
			}
		}
	}
}
