// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Level mesh P0 glue: walk the loaded map, collect the static budget inputs, report. No
// geometry is built and nothing renders from this yet -- see features/levelmesh/README.md.

#include "features/levelmesh/levelmesh.h"
#include <climits>
#include "features/gamecopy/polyobjs.h"   // [Doruk-Aksoy] PolyCellOf, for fua_look
#include "features/gamecopy/xfloors.h"   // [rc4l] the copied light lists
#include "features/levelmesh/computation/flatmesh_compute.h"
#include "features/levelmesh/computation/linequery_compute.h"   // [rc4l] fua_find_lines' key=value and texture-prefix matching
#include "features/levelmesh/computation/lookhits_compute.h"   // [rc4l] fua_look's pieces behind the nearest
#include "r_sky.h"   // skyflatnum
#include "features/levelmesh/wallcache.h"
#include "features/levelmesh/flatmesh.h"

#include "c_dispatch.h"   // CCMD
#include "c_console.h"    // Printf
#include "doomtype.h"
#include "r_defs.h"
#include "r_state.h"      // sides, numsides, sectors, numsectors, subsectors, numsubsectors
#include "r_utility.h"    // viewx/viewy/viewz, for fua_look
#include "p_trace.h"      // Trace, so fua_look can say what the ENGINE thinks is there
#include "p_3dfloors.h"   // lightlist_t, for fua_sector_lights
#include "p_lnspec.h"    // Line_Mirror, for fua_make_mirror
#include "p_tags.h"      // [rc4l] tagManager, for fua_find_lines' line IDs
#include "features/dynlights/dynlight.h"   // [rc4l] ADynamicLight, FLightNode
#include "d_player.h"     // players, consoleplayer
#include "tables.h"       // finesine/finecosine
#include "textures/textures.h"
#include "features/materials/materials.h"
#include "r_data/colormaps.h"   // [rc4l] FDynamicColormap

// [rc4l] The console commands below sit outside the namespace and read mesh vertices.
using zx::levelmesh::MeshVertex;

namespace zx { namespace levelmesh {

// [rc4l] Which end of the linedef this sidedef starts from, as GetSideVertices in features/levelprep/levelprep.cpp, since side_t::V1/V2 are private to po_man.cpp.
static void SideVertices(const side_t *side, const vertex_t *&v1, const vertex_t *&v2)
{
	const line_t *ln = side->linedef;
	if (ln->sidedef[0] == side)
	{
		v1 = ln->v1;
		v2 = ln->v2;
	}
	else
	{
		v1 = ln->v2;
		v2 = ln->v1;
	}
}

// [rc4l] 3D-floor blocks this side can present: rovers in the front sector plus rovers in the back,
// matching what DoFFloorBlocks walks in gl/scene/gl_walls.cpp.
static int FFloorBlocksForSide(const side_t *side)
{
	int blocks = 0;
	const line_t *ln = side->linedef;
	if (ln->frontsector && ln->frontsector->e) blocks += (int)ln->frontsector->e->rcXFloor.ffloors.Size();
	if (ln->backsector && ln->backsector->e) blocks += (int)ln->backsector->e->rcXFloor.ffloors.Size();
	return blocks;
}

void CollectSideBudgets(Collected &out)
{
	out.sides.Clear();
	out.preprocessed = false;
	out.flatVertices = 0;
	out.sectorsWithFFloors = 0;
	out.sectorsWithBands = 0;
	out.maxLightlistSize = 0;
	out.sidesTouchingBands = 0;

	if (sides == NULL || numsides <= 0 || lines == NULL) return;

	out.sides.Resize(numsides);
	for (int i = 0; i < numsides; i++)
	{
		const side_t *side = &sides[i];
		SideBudgetInput in;
		in.numSegs = side->numsegs;
		in.leftVertexSectors = 0;
		in.rightVertexSectors = 0;
		in.ffloorBlocks = 0;
		in.twoSided = false;

		if (side->linedef != NULL)
		{
			const vertex_t *v1 = NULL, *v2 = NULL;
			SideVertices(side, v1, v2);
			if (v1) in.leftVertexSectors = v1->numsectors;
			if (v2) in.rightVertexSectors = v2->numsectors;
			// [Doruk-Aksoy] A line portal's wall can have an upper and a lower around its window, as a two-sided one's.
			in.twoSided = (side->linedef->backsector != NULL || side->linedef->portalindex != UINT_MAX);
			in.ffloorBlocks = FFloorBlocksForSide(side);
			// [Doruk-Aksoy] A nonzero numsegs, filled only by PrepareSegs, proves the level was prepared, which a dedicated server skips.
			if (side->numsegs > 0) out.preprocessed = true;

			// [rc4l] SplitWall keys off the FRONT sector's lightlist, so that is what decides
			// whether this side's vertex count can vary.
			const sector_t *fs = side->sector;
			if (fs != NULL && fs->e != NULL && (int)fs->e->rcXFloor.lightlist.Size() > 1)
				out.sidesTouchingBands++;
		}

		out.sides[i] = in;
	}

	for (int i = 0; i < numsectors; i++)
	{
		const sector_t *sec = &sectors[i];
		if (sec->e == NULL) continue;
		if (sec->e->rcXFloor.ffloors.Size() > 0) out.sectorsWithFFloors++;
		const int ll = (int)sec->e->rcXFloor.lightlist.Size();
		if (ll > out.maxLightlistSize) out.maxLightlistSize = ll;
		if (ll > 1) out.sectorsWithBands++;
	}

	// [rc4l] What FFlatVertexBuffer already reserves, so the report compares like with like: one
	// vertex per subsector edge, per plane, exactly as CreateSubsectorVertices emits them.
	if (subsectors != NULL && numsubsectors > 0)
	{
		long long perPlane = 0;
		for (int i = 0; i < numsubsectors; i++) perPlane += subsectors[i].numlines;
		out.flatVertices = perPlane * 2; // floor + ceiling
	}
}


fixed_t LightListBottom(const sector_t *sector, unsigned entry, fixed_t x, fixed_t y)
{
	const TArray<lightlist_t> &lightlist = sector->e->rcXFloor.lightlist;
	return entry + 1 < lightlist.Size() ? lightlist[entry + 1].plane.ZatPoint(x, y) : sector->rc.floorplane.ZatPoint(x, y);
}





}} // namespace zx::levelmesh


//==========================================================================
//
// fua_find_lines
//
// [rc4l] A general linedef query, so driving the engine for a test stops being guesswork.
//
//   fua_find_lines [key=value ...]
//     special=N    exact action special (see actionspecials.h)
//     door=1       any door special that does NOT need a key
//     use=1        only lines the player can activate by pressing use
//     cross=1      only lines triggered by walking over them
//     tag=N        exact tag
//     limit=N      how many to print (default 8)
//
// It prints a position to stand and a facing for each match, so the next two commands are
// player.setpos and a turn. Verifying that moving geometry reaches the backend needed a door, and
// finding one by walking the level with use held was hopeless: noclip skips doors entirely, and a
// mis-toggle walked the player out of the map.
//
// Two earlier versions of this got it wrong in instructive ways. Matching on geometry -- a two-sided
// line whose back sector has its ceiling on its floor -- is true of every closed door and also of
// every decorative alcove and computer bank, so it warped the player nose-first into a wall of
// panels. Matching on the door SPECIAL alone then found a door that is opened by walking over a
// trigger line, which no amount of pressing use will budge. Activation is the field that actually
// answers "can I open this by walking up to it and pressing use", so it is filterable here.
//
//==========================================================================

// [rc4l] The text after key= among the arguments, or NULL.
static const char *FindLinesText( FCommandLine &argv, const char *key )
{
	for ( int i = 1; i < argv.argc( ); i++ )
	{
		const char *v = zx::levelmesh::ComputeKeyArgValue( argv[i], key );
		if ( v != NULL ) return v;
	}
	return NULL;
}

// [rc4l] Whether any tier of either side of ln (only the middle ones when midOnly) has a texture pred accepts.
template <typename Pred>
static bool AnyLineTexture( const line_t *ln, bool midOnly, Pred pred )
{
	for ( int sd = 0; sd < 2; sd++ )
		for ( int part = 0; part < 3 && ln->sidedef[sd] != NULL; part++ )
			if ( ( !midOnly || part == side_t::mid ) && pred( ln->sidedef[sd]->rc.GetTexture( part ) ) ) return true;
	return false;
}

static int FindLinesArg( FCommandLine &argv, const char *key, int fallback )
{
	const char *v = FindLinesText( argv, key );
	return v != NULL ? atoi( v ) : fallback;
}

//==========================================================================
//
// fua_line / fua_lines_at
//
// [rc4l] Everything about a linedef, and which linedefs are near a point.
//
// Written after an argument about a wall that took bullets and refused plasma. The crosshair
// reported one linedef and the exploding missile reported another, and there was no way from a
// running game to ask what either of them WAS -- whether a line blocks projectiles but not
// hitscans, which of its tiers carry a texture, or what span of height each tier actually covers.
// All three decide whether a mark can exist, and all three were being guessed at.
//
// fua_lines_at is the one that settles "these are two different lines in the same place", which
// is invisible from a screenshot and obvious the moment both are printed side by side.
//
//==========================================================================

static void PrintOneLine( int idx )
{
	const line_t *ln = &lines[idx];
	const sector_t *fs = ln->frontsector, *bs = ln->backsector;

	Printf( "line %d: (%.0f, %.0f) -> (%.0f, %.0f)  special %d tag %d\n", idx,
		FIXED2FLOAT( ln->v1->x ), FIXED2FLOAT( ln->v1->y ),
		FIXED2FLOAT( ln->v2->x ), FIXED2FLOAT( ln->v2->y ), ln->special, ln->args[0] );

	// [rc4l] The flags that decide what gets through. BLOCKPROJECTILE is the one that makes a line
	// stop a rocket and pass a bullet, which looks exactly like a wall refusing one weapon.
	FString f;
	if ( ln->flags & ML_BLOCKING )        f += "BLOCKING ";
	if ( ln->flags & ML_BLOCKEVERYTHING ) f += "BLOCKEVERYTHING ";
	if ( ln->flags & ML_BLOCKPROJECTILE ) f += "BLOCKPROJECTILE ";
	if ( ln->flags & ML_BLOCK_PLAYERS )   f += "BLOCK_PLAYERS ";
	if ( ln->flags & ML_TWOSIDED )        f += "TWOSIDED ";
	if ( ln->flags & ML_RAILING )         f += "RAILING ";
	if ( ln->flags & ML_3DMIDTEX )        f += "3DMIDTEX ";
	Printf( "  flags 0x%08x  %s\n", (unsigned)ln->flags, f.Len( ) ? f.GetChars( ) : "(none)" );

	if ( fs != NULL )
		Printf( "  front sector %d: floor %.0f ceiling %.0f\n", (int)( fs - sectors ),
			FIXED2FLOAT( fs->rc.GetPlaneTexZ( sector_t::floor ) ),
			FIXED2FLOAT( fs->rc.GetPlaneTexZ( sector_t::ceiling ) ) );
	if ( bs != NULL )
		Printf( "  back  sector %d: floor %.0f ceiling %.0f\n", (int)( bs - sectors ),
			FIXED2FLOAT( bs->rc.GetPlaneTexZ( sector_t::floor ) ),
			FIXED2FLOAT( bs->rc.GetPlaneTexZ( sector_t::ceiling ) ) );
	else
		Printf( "  back  sector: NONE (one-sided)\n" );

	// [rc4l] What each tier covers IN WORLD HEIGHT, not just whether a texture is named.
	//
	// A decal is glued to a tier and stored relative to that tier's texture, so a height with no
	// tier over it is a height where no mark can exist. Printing the spans says immediately whether
	// a given impact height had anywhere to go.
	for ( int sd = 0; sd < 2; sd++ )
	{
		const side_t *side = ln->sidedef[sd];
		if ( side == NULL ) continue;
		const char *names[3] = { "top", "mid", "bottom" };
		const int tiers[3] = { side_t::top, side_t::mid, side_t::bottom };
		Printf( "  side %d (sector %d):\n", sd, (int)( side->sector - sectors ) );
		for ( int t = 0; t < 3; t++ )
		{
			FTextureID tid = side->rc.GetTexture( tiers[t] );
			FTexture *tx = tid.isValid( ) ? TexMan[tid] : NULL;
			Printf( "    %-6s %-10s", names[t], tx ? tx->Name.GetChars( ) : "-" );
			if ( fs != NULL && bs != NULL )
			{
				const float ff = FIXED2FLOAT( fs->rc.GetPlaneTexZ( sector_t::floor ) );
				const float fc = FIXED2FLOAT( fs->rc.GetPlaneTexZ( sector_t::ceiling ) );
				const float bf = FIXED2FLOAT( bs->rc.GetPlaneTexZ( sector_t::floor ) );
				const float bc = FIXED2FLOAT( bs->rc.GetPlaneTexZ( sector_t::ceiling ) );
				if ( t == 0 )      Printf( "  covers %.0f..%.0f", bc < fc ? bc : fc, bc < fc ? fc : bc );
				else if ( t == 2 ) Printf( "  covers %.0f..%.0f", ff < bf ? ff : bf, ff < bf ? bf : ff );
				else               Printf( "  open span %.0f..%.0f", ff > bf ? ff : bf, fc < bc ? fc : bc );
			}
			Printf( "\n" );
		}
	}
}

DIAG_ONLY_CCMD( fua_line )
{
	if ( lines == NULL || numlines <= 0 ) { Printf( "no level loaded.\n" ); return; }
	if ( argv.argc( ) < 2 ) { Printf( "usage: fua_line <index>\n" ); return; }
	const int idx = atoi( argv[1] );
	if ( idx < 0 || idx >= numlines ) { Printf( "line %d out of range (0..%d)\n", idx, numlines - 1 ); return; }
	PrintOneLine( idx );
}

// [rc4l] fua_sector_at x y [x y ...] -- the subsector, sector and render sector under each map point, with both planes' heights and textures, for walking a ray past what the engine's trace stops at.
DIAG_ONLY_CCMD( fua_sector_at )
{
	if ( subsectors == NULL || numsubsectors <= 0 || argv.argc( ) < 3 ) { Printf( "usage: fua_sector_at x y [x y ...]\n" ); return; }
	for ( int a = 1; a + 1 < argv.argc( ); a += 2 )
	{
		const fixed_t x = FLOAT2FIXED( atof( argv[a] ) ), y = FLOAT2FIXED( atof( argv[a + 1] ) );
		const subsector_t *ss = R_PointInSubsector( x, y );
		const sector_t *rs = ss->render_sector ? ss->render_sector : ss->sector;
		FTexture *ft = TexMan[rs->rc.GetTexture( sector_t::floor )], *ct = TexMan[rs->rc.GetTexture( sector_t::ceiling )];
		Printf( "(%s, %s): subsector %d (%u segs), sector %d, render %d: floor %s at %.0f, ceiling %s at %.0f%s%s\n",
				argv[a], argv[a + 1], (int)( ss - subsectors ), (unsigned)ss->numlines, ss->sector ? ss->sector->sectornum : -1,
				rs->sectornum, ft ? ft->Name.GetChars( ) : "-", FIXED2FLOAT( rs->rc.floorplane.ZatPoint( x, y ) ),
				ct ? ct->Name.GetChars( ) : "-", FIXED2FLOAT( rs->rc.ceilingplane.ZatPoint( x, y ) ),
				rs->rc.GetTexture( sector_t::ceiling ) == skyflatnum ? " (sky)" : "",
				( rs->e != NULL && rs->e->rcXFloor.ffloors.Size( ) ) ? " [3D floors]" : "" );
	}
}

DIAG_ONLY_CCMD( fua_lines_at )
{
	if ( lines == NULL || numlines <= 0 ) { Printf( "no level loaded.\n" ); return; }
	if ( argv.argc( ) < 3 ) { Printf( "usage: fua_lines_at <x> <y> [radius]\n" ); return; }
	const float px = (float)atof( argv[1] ), py = (float)atof( argv[2] );
	const float rad = ( argv.argc( ) > 3 ) ? (float)atof( argv[3] ) : 32.f;

	int shown = 0;
	for ( int i = 0; i < numlines; i++ )
	{
		const line_t *ln = &lines[i];
		// distance from the point to the SEGMENT, so a long line counts only where it passes near
		const float x1 = FIXED2FLOAT( ln->v1->x ), y1 = FIXED2FLOAT( ln->v1->y );
		const float x2 = FIXED2FLOAT( ln->v2->x ), y2 = FIXED2FLOAT( ln->v2->y );
		const float dx = x2 - x1, dy = y2 - y1;
		const float len2 = dx * dx + dy * dy;
		float t = ( len2 > 0.0001f ) ? ( ( px - x1 ) * dx + ( py - y1 ) * dy ) / len2 : 0.f;
		if ( t < 0.f ) t = 0.f; else if ( t > 1.f ) t = 1.f;
		const float qx = x1 + t * dx - px, qy = y1 + t * dy - py;
		if ( qx * qx + qy * qy > rad * rad ) continue;
		PrintOneLine( i );
		shown++;
	}
	Printf( "fua_lines_at: %d line(s) within %.0f of (%.0f, %.0f)\n", shown, rad, px, py );
}

DIAG_ONLY_CCMD( fua_find_lines )
{
	if ( lines == NULL || numlines <= 0 )
	{
		Printf( "no level loaded.\n" );
		return;
	}

	const int wantSpecial = FindLinesArg( argv, "special", -1 );
	const int wantDoor    = FindLinesArg( argv, "door",    0 );
	const int wantUse     = FindLinesArg( argv, "use",     0 );
	const int wantCross   = FindLinesArg( argv, "cross",   0 );
	const int wantTag     = FindLinesArg( argv, "tag",     -1 );
	const int limit       = FindLinesArg( argv, "limit",   8 );
	// [rc4l] transparent=1 finds lines whose middle texture has partial alpha -- panes of glass,
	// grates, force fields. Those are exactly the surfaces the mesh handles differently from the
	// solid ones, and finding one meant asking someone to walk the level and take a screenshot.
	const int wantTrans   = FindLinesArg( argv, "transparent", 0 );
	// [rc4l] texture=NAME finds lines with a texture starting NAME on any side and tier, so WFALL finds every frame of a waterfall.
	const char *wantTex   = FindLinesText( argv, "texture" );

	int found = 0, scanned = 0;
	for ( int i = 0; i < numlines && found < limit; i++ )
	{
		const line_t *ln = &lines[i];
		// [rc4l] A transparent or textured wall usually carries no special at all, so those filters replace the has-a-special requirement rather than adding to it.
		if ( wantTex != NULL )
		{
			if ( !AnyLineTexture( ln, false, [wantTex]( FTextureID id ) {
					FTexture *tex = TexMan[id];
					return tex != NULL && zx::levelmesh::ComputeHasNamePrefix( tex->Name.GetChars( ), wantTex ); } ) ) continue;
		}
		else if ( wantTrans )
		{
			if ( !AnyLineTexture( ln, true, []( FTextureID id ) {
					return id.isValid( ) && zx::materials::MaterialTransparent( zx::materials::MaterialForTextureId( id ) ); } ) ) continue;
		}
		else if ( ln->special == 0 ) continue;
		scanned++;

		if ( wantSpecial >= 0 && ln->special != wantSpecial ) continue;
		if ( wantTag >= 0 && !tagManager.LineHasID( ln, wantTag )) continue;
		// Door_Close, Door_Open, Door_Raise, Door_Animated. Door_LockedRaise (13) is excluded on
		// purpose: it needs a key, so it will never open for an unattended test.
		if ( wantDoor && ln->special != 10 && ln->special != 11 && ln->special != 12 &&
			 ln->special != 14 ) continue;
		if ( wantUse && !( ln->activation & ( SPAC_Use | SPAC_UseThrough | SPAC_UseBack ))) continue;
		if ( wantCross && !( ln->activation & ( SPAC_Cross | SPAC_AnyCross ))) continue;

		const fixed_t mx = ( ln->v1->x + ln->v2->x ) / 2;
		const fixed_t my = ( ln->v1->y + ln->v2->y ) / 2;

		// A spot 48 units off the FRONT side -- close enough to press use, far enough to stand.
		const double dx = FIXED2FLOAT( ln->v2->x - ln->v1->x );
		const double dy = FIXED2FLOAT( ln->v2->y - ln->v1->y );
		const double len = sqrt( dx * dx + dy * dy );
		if ( len < 1.0 ) continue;
		const double sx = FIXED2FLOAT( mx ) + ( dy / len ) * 48.0;
		const double sy = FIXED2FLOAT( my ) - ( dx / len ) * 48.0;
		// Facing from that spot back at the line.
		int face = (int)( atan2( FIXED2FLOAT( my ) - sy, FIXED2FLOAT( mx ) - sx ) * 180.0 / 3.14159265 );
		if ( face < 0 ) face += 360;

		Printf( "line %d: special %d tag %d act 0x%x  mid (%d, %d)  stand (%d, %d) face %d%s\n",
				i, ln->special, tagManager.GetFirstLineID( ln ), (unsigned)ln->activation,
				(int)FIXED2FLOAT( mx ), (int)FIXED2FLOAT( my ), (int)sx, (int)sy, face,
				ln->locknumber ? "  [LOCKED]" : "" );
		found++;
	}

	Printf( "fua_find_lines: %d shown, %d specialled lines scanned of %d\n", found, scanned, numlines );
}

DIAG_ONLY_CCMD( fua_levelmesh_bakeall )
{
	Printf( "levelmesh: %d wall parts and %d planes baked from the map.\n", zx::levelmesh::BakeLevelFromMap( ), zx::levelmesh::BakeFlatsFromMap( ) );
}

//==========================================================================
//
// fua_levelmesh_stats
//
//==========================================================================

DIAG_ONLY_CCMD( fua_levelmesh_stats )
{
	using namespace zx::levelmesh;

	Collected c;
	CollectSideBudgets( c );

	if ( c.sides.Size( ) == 0 )
	{
		Printf( "levelmesh: no level loaded.\n" );
		return;
	}

	const LevelBudget b = ComputeLevelBudget( &c.sides[0], (int)c.sides.Size( ) );
	const long long wallBytes = ComputeBufferBytes( b.totalVertices, kVertexStrideBytes );
	const long long flatBytes = ComputeBufferBytes( c.flatVertices, kVertexStrideBytes );

	Printf( "levelmesh budget (worst-case fixed ranges)\n" );
	Printf( "  sides %d, sectors %d, subsectors %d\n", numsides, numsectors, numsubsectors );
	if ( !c.preprocessed )
	{
		Printf( "  WARNING: GL level data absent (server build or pre-load) -- seg and vertex\n"
				"           sector counts read zero, so these numbers are a floor, not a budget.\n" );
	}
	Printf( "  wall vertices %lld  (%.2f MB)\n", b.totalVertices, wallBytes / ( 1024.0 * 1024.0 ) );
	Printf( "  flat vertices %lld  (%.2f MB, what FFlatVertexBuffer reserves today)\n",
			c.flatVertices, flatBytes / ( 1024.0 * 1024.0 ) );
	Printf( "  total %.2f MB at %d bytes/vertex\n",
			( wallBytes + flatBytes ) / ( 1024.0 * 1024.0 ), kVertexStrideBytes );
	Printf( "  mean %.1f vertices/side, worst %d (side %d)\n",
			b.sides ? (double)b.totalVertices / b.sides : 0.0, b.maxPerSide, b.worstSideIndex );
	Printf( "  3D floors: %d/%d sectors; light-banded (lightlist>1): %d sectors, %d/%d sides (%.2f%%), deepest stack %d\n",
			c.sectorsWithFFloors, numsectors, c.sectorsWithBands,
			c.sidesTouchingBands, numsides,
			numsides ? 100.0 * c.sidesTouchingBands / numsides : 0.0,
			c.maxLightlistSize );

	// [rc4l] What the mesh actually holds right now, next to what the level could give it. The gap
	// between the two is the honest ceiling on a draw-the-whole-level renderer.
	// [rc4l] How much 3D-floor geometry the level has, and how much of it the mesh could ever hold.
	//
	// A seg touching a 3D floor is marked uncacheable, and 3D floor PLANES are drawn by a per-frame,
	// per-subsector, view-dependent walk in GLFlat::ProcessSector -- so none of it is baked. Counting
	// it is the difference between "3D floors are missing" and knowing how much is missing.
	{
		int ffSectors = 0, ffPlanes = 0, ffSegs = 0;
		for ( int i = 0; i < numsectors; i++ )
		{
			if ( sectors[i].e == NULL ) continue;
			const unsigned n = sectors[i].e->rcXFloor.ffloors.Size( );
			if ( n == 0 ) continue;
			ffSectors++;
			ffPlanes += (int)n * 2;   // each 3D floor contributes a top and a bottom plane
		}
		for ( int i = 0; i < numsegs; i++ )
		{
			const sector_t *fs = segs[i].frontsector, *bs = segs[i].backsector;
			if (( fs != NULL && fs->e != NULL && fs->e->rcXFloor.ffloors.Size( ) > 0 ) ||
				( bs != NULL && bs->e != NULL && bs->e->rcXFloor.ffloors.Size( ) > 0 ))
				ffSegs++;
		}
		int flatOwn = 0, flat3D = 0;
		GetFlatStats( flatOwn, flat3D );
		Printf( "  3d floors: %d sectors, %d planes, %d segs touching them; "
				"flat registrations %d own / %d from 3d floors\n",
				ffSectors, ffPlanes, ffSegs, flatOwn, flat3D );
	}

	CoverageStats cov;
	GetCoverage( cov );
	Printf( "  coverage: %d/%d drawable segs baked (%.1f%%; %d segs total incl. minisegs), "
			"%d wall pieces; %d flat pieces of %d planes, %d sprites\n",
			cov.baked, cov.drawableSegs,
			cov.drawableSegs ? 100.0 * cov.baked / cov.drawableSegs : 0.0, cov.segs,
			cov.pieces, FlatPieceCount( ), numsubsectors * 2, SpritePieceCount( ) );
}

//==========================================================================
//
// fua_look
//
// [rc4l] What is the surface I am looking at, and what does the mesh hold for it?
//
// Written after the fourth round of "here is a screenshot of a wall that looks wrong" -> guess at a
// cause -> rebuild -> ask the user to walk back there. The question every one of those rounds was
// really asking is "what does the mesh say about THIS surface", and nothing could answer it: the
// mesh only holds what has been walked past, so a fresh instance at the spawn cannot be interrogated
// about a pane of glass somewhere across the level, and the aggregate counters cannot single one
// surface out of four thousand.
//
// So: cast the crosshair ray, find the nearest mesh triangle it hits, and print everything the mesh
// knows about that piece -- material, base texture by NAME, blend mode, alpha, light, fog, winding
// side. Also runs the ENGINE's own trace alongside, because "the engine says there is a linedef here
// and the mesh has nothing" and "both agree and the blend mode is wrong" are different bugs that
// look identical from the outside.
//
//==========================================================================

//==========================================================================
//
// fua_make_mirror
//
// [rc4l] Turn the wall under the crosshair into a mirror.
//
// The traced reflection path had no way to be exercised: a mirror is linedef special 182 and no
// stock Doom map contains one, so testing it meant authoring a wad. A renderer feature that cannot
// be reached from a running game does not get tested, and this one was not -- its texture lookup
// had been left sampling white with nobody able to look at it.
//
// Single-sided walls only, which is what GLWall::Process requires: RENDERWALL_M1S is the only type
// it promotes to RENDERWALL_MIRROR. Pointing at a window and getting nothing would otherwise read
// as the mirror code failing rather than as the wall being the wrong kind.
//
//==========================================================================

EXTERN_CVAR( Bool, r_mirrors )

DIAG_ONLY_CCMD( fua_make_mirror )
{
	if ( players[consoleplayer].mo == NULL ) { Printf( "no player\n" ); return; }
	AActor *mo = players[consoleplayer].mo;

	const angle_t ang = mo->angle;
	const angle_t pit = (angle_t)mo->pitch;
	const float ca = FIXED2FLOAT( finecosine[pit >> ANGLETOFINESHIFT] );
	const float dx = ca * FIXED2FLOAT( finecosine[ang >> ANGLETOFINESHIFT] );
	const float dy = ca * FIXED2FLOAT( finesine[ang >> ANGLETOFINESHIFT] );
	const float dz = -FIXED2FLOAT( finesine[pit >> ANGLETOFINESHIFT] );

	FTraceResults res;
	if ( !Trace( viewx, viewy, viewz, mo->Sector,
				FLOAT2FIXED( dx ), FLOAT2FIXED( dy ), FLOAT2FIXED( dz ),
				8192 * FRACUNIT, 0, ML_BLOCKEVERYTHING, mo, res )
		|| res.HitType != TRACE_HitWall || res.Line == NULL )
	{
		Printf( "fua_make_mirror: not looking at a wall\n" );
		return;
	}

	line_t *ln = res.Line;
	const int idx = (int)( ln - lines );
	if ( ln->sidedef[1] != NULL )
	{
		Printf( "fua_make_mirror: linedef %d is two-sided -- only single-sided walls mirror\n", idx );
		return;
	}

	ln->special = Line_Mirror;
	ln->NoteChanged();	// [Doruk-Aksoy] features/gamecopy
	// [rc4l] The wall cache has to be told, because a linedef special is not part of its stamp.
	//
	// A cached seg is replayed without running GLWall::Process again, so the wall keeps the type it
	// was captured with and never becomes RENDERWALL_MIRROR -- and its baked geometry keeps sitting
	// in front of the mirror surface, which is why the reflection appeared in GL and not in the
	// backend. No map needs this: a real mirror carries its special at load, before anything is
	// captured. Only changing one at runtime does, which is this command.
	zx::levelmesh::InvalidateAll( );
	if ( !r_mirrors ) r_mirrors = true;
	Printf( "fua_make_mirror: linedef %d is now a mirror (r_mirrors %d)\n"
			"  GL reflects in it immediately, the Vulkan backend once the level is loaded again\n",
			idx, r_mirrors ? 1 : 0 );
}

// [rc4l] The lights a light list names, which are the only ones GL lets light the flat or wall it belongs to.
static void PrintLinkedLights( FLightNode *head )
{
	int linked = 0;
	for ( FLightNode *n = head; n != NULL; n = n->nextLight )
	{
		ADynamicLight *l = n->lightsource;
		if ( l == NULL ) continue;
		// [rc4l] With what decides how it lights: radius, colour, subtractive, dormant, and whether the backend's IsActive filter keeps it.
		Printf( "          lit by %s at (%.0f, %.0f, %.0f), radius %d, rgb %d,%d,%d%s%s%s\n",
				l->target != NULL ? l->target->GetClass( )->TypeName.GetChars( ) : "a light",
				FIXED2FLOAT( l->x ), FIXED2FLOAT( l->y ), FIXED2FLOAT( l->z ), (int)l->GetRadius( ),
				l->GetRed( ), l->GetGreen( ), l->GetBlue( ), l->IsSubtractive( ) ? ", subtractive" : "",
				( l->flags2 & MF2_DORMANT ) ? ", dormant" : "", l->IsActive( ) ? "" : ", inactive" );
		linked++;
	}
	if ( linked == 0 ) Printf( "          no light is linked to it\n" );
}

DIAG_ONLY_CCMD( fua_look )
{
	if ( players[consoleplayer].mo == NULL ) { Printf( "no player\n" ); return; }
	AActor *mo = players[consoleplayer].mo;

	// The direction a shot would take: the engine's own convention, so this cannot disagree with
	// where the player is actually aiming.
	const angle_t ang = mo->angle;
	const angle_t pit = (angle_t)mo->pitch;
	const float ca = FIXED2FLOAT( finecosine[pit >> ANGLETOFINESHIFT] );
	const float dx = ca * FIXED2FLOAT( finecosine[ang >> ANGLETOFINESHIFT] );
	const float dy = ca * FIXED2FLOAT( finesine[ang >> ANGLETOFINESHIFT] );
	const float dz = -FIXED2FLOAT( finesine[pit >> ANGLETOFINESHIFT] );

	// [rc4l] `fua_look stack` casts from the first stacked view's eye instead, the player's moved by its portal, to name what that view draws.
	const bool throughStack = argv.argc( ) > 1 && !stricmp( argv[1], "stack" ) && zx::levelmesh::StackViewCount( ) > 0;
	const zx::levelmesh::StackViewInfo sv = throughStack ? zx::levelmesh::StackView( 0 ) : zx::levelmesh::StackViewInfo( );
	const float ox = FIXED2FLOAT( viewx ) + ( throughStack ? sv.dx : 0.f ), oy = FIXED2FLOAT( viewy ) + ( throughStack ? sv.dy : 0.f );
	const float oz = FIXED2FLOAT( viewz );
	Printf( "fua_look: from (%.0f, %.0f, %.0f) dir (%.2f, %.2f, %.2f)%s\n", ox, oy, oz, dx, dy, dz, throughStack ? " through stacked view 0" : "" );
	// The camera itself is NOT printed here. It belongs to the bridge, not to a mesh diagnostic:
	// see the player.camera RPC and `fuactl here`, which answer it in the units setpos takes and to
	// enough decimals to replay onto the same texel.

	// --- what the engine says is there ---------------------------------------------------------
	if ( !throughStack )
	{
		FTraceResults res;
		if ( Trace( viewx, viewy, viewz, mo->Sector,
					FLOAT2FIXED( dx ), FLOAT2FIXED( dy ), FLOAT2FIXED( dz ),
					8192 * FRACUNIT, 0, ML_BLOCKEVERYTHING, mo, res ) )
		{
			const char *what = ( res.HitType == TRACE_HitWall ) ? "wall" :
							   ( res.HitType == TRACE_HitFloor ) ? "floor" :
							   ( res.HitType == TRACE_HitCeiling ) ? "ceiling" :
							   ( res.HitType == TRACE_HitActor ) ? "actor" : "nothing";
			Printf( "  engine: %s at (%.0f, %.0f, %.0f), %.0f away", what,
					FIXED2FLOAT( res.X ), FIXED2FLOAT( res.Y ), FIXED2FLOAT( res.Z ),
					FIXED2FLOAT( res.Distance ) );
			if ( res.Line != NULL )
				Printf( ", linedef %d side %d tier %d", (int)( res.Line - lines ), (int)res.Side,
						(int)res.Tier );
			if ( res.ffloor != NULL ) Printf( ", 3D FLOOR" );
			Printf( "\n" );
			// [rc4l] Under a floor or ceiling hit, the subsector the flat bake works from, since a plane missing from the mesh is one of these skipped or drawn as another sector.
			if ( res.HitType == TRACE_HitFloor || res.HitType == TRACE_HitCeiling )
			{
				const subsector_t *ss = R_PointInSubsector( res.X, res.Y );
				Printf( "          subsector %d: %u segs, sector %d, render sector %d, hacked %d%s\n",
						(int)( ss - subsectors ), (unsigned)ss->numlines, ss->sector ? ss->sector->sectornum : -1,
						ss->render_sector ? ss->render_sector->sectornum : -1, (int)ss->hacked,
						zx::gamecopy::PolyCellOf( (int)( ss - subsectors ) ) >= 0 ? ", holds a polyobject" : "" );
				if ( const sector_t *rs = ss->render_sector ? ss->render_sector : ss->sector )
				{
					FTexture *ft = TexMan[rs->rc.GetTexture( sector_t::floor )], *ct = TexMan[rs->rc.GetTexture( sector_t::ceiling )];
					Printf( "          floor %s at %.0f, ceiling %s at %.0f%s\n", ft ? ft->Name.GetChars( ) : "-",
							FIXED2FLOAT( rs->rc.floorplane.ZatPoint( res.X, res.Y ) ), ct ? ct->Name.GetChars( ) : "-",
							FIXED2FLOAT( rs->rc.ceilingplane.ZatPoint( res.X, res.Y ) ),
							rs->rc.GetTexture( sector_t::ceiling ) == skyflatnum ? " (sky)" : "" );
				}
				// [rc4l] The light-list band GL lights this plane with under a 3D floor, as the flat bake takes it now.
				sector_t *ls = ss->render_sector ? ss->render_sector : ss->sector;
				if ( ls != NULL && ls->e != NULL && ls->e->rcXFloor.ffloors.Size( ) > 0 )
				{
					const bool ceil = res.HitType == TRACE_HitCeiling;
					lightlist_t *band = zx::gamecopy::GetPlaneLight(ls, ceil ? ls->rc.ceilingplane : ls->rc.floorplane, ceil );
					const PalEntry bc = band->extra_colormap != NULL ? band->extra_colormap->Color : PalEntry( 0 );
					Printf( "          3D floor band: light %d, colour %02x%02x%02x\n",
							band->p_lightlevel != NULL ? *band->p_lightlevel : -1, bc.r, bc.g, bc.b );
				}
				// [rc4l] The lights GL links to it, which are the only ones GL lets light this flat.
				PrintLinkedLights( ss->lighthead );
			}
			// [rc4l] ...and a wall's, from its sidedef, as GLWall::SetupLights takes them.
			else if ( res.HitType == TRACE_HitWall && res.Line != NULL && res.Line->sidedef[res.Side] != NULL )
				PrintLinkedLights( res.Line->sidedef[res.Side]->lighthead );
		}
		else Printf( "  engine: trace hit nothing\n" );
	}

	// --- what the mesh holds there --------------------------------------------------------------
	int nv = 0, np = 0;
	const MeshVertex *verts = zx::levelmesh::MeshVertexData( nv );
	const zx::levelmesh::MeshPiece *pieces = zx::levelmesh::MeshPieces( np );
	if ( verts == NULL || pieces == NULL ) { Printf( "  mesh: EMPTY\n" ); return; }

	// [rc4l] The nearest few pieces along the ray, since a translucent one hides the surface behind it that may be the fault.
	enum { kLookHits = 4 };
	float hitT[kLookHits];
	int hitPiece[kLookHits];
	int hits = 0;
	for ( int i = 0; i < np; i++ )
	{
		const zx::levelmesh::MeshPiece &p = pieces[i];
		if ( p.range.count < 3 ) continue;
		// [rc4l] Through a stacked view, only what faces the eye, as the backend's cull draws it.
		if ( throughStack && p.range.offset < (unsigned)nv &&
			 p.normX * ( ox - verts[p.range.offset].x ) + p.normY * ( oz - verts[p.range.offset].z ) + p.normZ * ( oy - verts[p.range.offset].y ) < -0.01f ) continue;
		for ( unsigned v = 0; v + 2 < p.range.count; v += 3 )
		{
			if ( p.range.offset + v + 2 >= (unsigned)nv ) break;
			const MeshVertex &a = verts[p.range.offset + v];
			const MeshVertex &b = verts[p.range.offset + v + 1];
			const MeshVertex &c = verts[p.range.offset + v + 2];
			// Moller-Trumbore. Two-sided on purpose: a surface facing away is still a surface, and
			// "the piece is there but wound the wrong way" is exactly one of the bugs this is for.
			const float e1x = b.x - a.x, e1y = b.y - a.y, e1z = b.z - a.z;
			const float e2x = c.x - a.x, e2y = c.y - a.y, e2z = c.z - a.z;
			const float px = dy * e2z - dz * e2y;
			const float py = dz * e2x - dx * e2z;
			const float pz = dx * e2y - dy * e2x;
			const float det = e1x * px + e1y * py + e1z * pz;
			if ( det > -1e-6f && det < 1e-6f ) continue;
			const float inv = 1.f / det;
			const float tx = ox - a.x, ty = oy - a.y, tz = oz - a.z;
			const float u = ( tx * px + ty * py + tz * pz ) * inv;
			if ( u < 0.f || u > 1.f ) continue;
			const float qx = ty * e1z - tz * e1y;
			const float qy = tz * e1x - tx * e1z;
			const float qz = tx * e1y - ty * e1x;
			const float vv = ( dx * qx + dy * qy + dz * qz ) * inv;
			if ( vv < 0.f || u + vv > 1.f ) continue;
			const float t = ( e2x * qx + e2y * qy + e2z * qz ) * inv;
			if ( t > 0.5f ) hits = zx::levelmesh::ComputeKeepNearestHit( hitT, hitPiece, hits, kLookHits, t, i );
		}
	}

	if ( hits == 0 )
	{
		Printf( "  mesh: NOTHING along that ray -- the surface is not baked.\n" );
		return;
	}

	const int bestPiece = hitPiece[0];
	const float bestT = hitT[0];
	const zx::levelmesh::MeshPiece &p = pieces[bestPiece];
	if ( throughStack )
	{
		// [rc4l] What the backend keeps or drops this piece by in the stacked view, and whether that view's walk drew it.
		const int id = zx::levelmesh::PieceStackId( p );
		int words = 0;
		const unsigned int *bits = zx::levelmesh::StackVisibility( words );
		const bool drawn = zx::levelmesh::ComputeStackVisible( bits, words, id, zx::levelmesh::ComputeStackWalkSlot( 0 ), zx::levelmesh::WalkSlots() );
		Printf( "  stacked view: %s %d, %s\n", id >= numsubsectors ? "sidedef" : "subsector",
				id >= numsubsectors ? id - numsubsectors : id, drawn ? "drawn by the view's walk" : "NOT drawn by it" );
	}
	static const char *kBlend[4] = { "opaque/alpha-tested", "translucent", "additive", "fuzz" };
	FTexture *bt = (FTexture *)p.baseTex;
	Printf( "  mesh: piece %d at %.0f away, range %u+%u\n"
			"        blend %s, alpha %.3f, seen-from-%s\n"
			"        light %d, rgb %.2f,%.2f,%.2f, fog %.2f mode %d\n"
			// [rc4l] The normal is what the dynamic-light SIDE TEST reads, and it is invisible in a
			// screenshot: a surface facing the wrong way is simply never lit, which looks exactly like
			// a light that is out of range. Mesh space is (x, z-up, y), so the middle component is the
			// vertical one -- +1 for a surface seen from above, -1 from below.
			"        normal (%.2f, %.2f, %.2f)%s\n"
			"        baseTex %s%s\n",
			bestPiece, bestT, p.range.offset, p.range.count,
			kBlend[( p.blendMode >= 0 && p.blendMode < 4 ) ? p.blendMode : 0], p.alpha,
			p.facesDown ? "below" : "above",
			p.lightLevel, p.colorR, p.colorG, p.colorB, p.fogDensity, p.fogMode,
			p.normX, p.normY, p.normZ,
			// A surface whose normal disagrees with the side it is SEEN from can never take a dynamic
			// light, because every light in the room is behind it.
			( ( p.facesDown && p.normY > 0.01f ) || ( !p.facesDown && p.normY < -0.01f ) )
				? "   <-- points AWAY from the side it is seen from" : "",
			bt ? ( bt->Name.Len( ) ? bt->Name.GetChars( ) : "(THE NULL TEXTURE)" ) : "(none)",
			bt && ( bt->isFullbright( ) || bt->isGlowing( ) ) ? "  [fullbright/glowing]" : "" );
	{
		// [rc4l] The MATERIAL the backend actually binds, which is not baseTex. baseTex is what the
		// surface was built from and is used for sorting and reporting; material is the pointer the
		// draw resolves to a texture. When they disagree the picture is a correct surface wearing
		// someone else s texture, and every other field in this report looks perfect.
		FTexture *mt = zx::materials::MaterialTexture(p.material);
		const char *mn = mt ? (mt->Name.Len() ? mt->Name.GetChars() : "(unnamed)") : "(none)";
		Printf("        material %s%s\n", mn,
			(mt != NULL && bt != NULL && mt != bt) ? "   <-- DIFFERENT from baseTex" : "");
	}
	// [rc4l] The TEXTURE COORDINATES the piece carries, which is the one thing a picture cannot
	// tell you. A surface at the right place, with the right texture and the right light, can
	// still sample the wrong PART of that texture -- and what reaches the screen is then a smear
	// of one row, or a repeat count so high the sampler hands back the top mip and the detail is
	// averaged away. Both look like "the texture is wrong" and neither is.
	{
		int nverts = 0;
		const MeshVertex *vp = zx::levelmesh::MeshVertexData(nverts);
		if (vp != NULL && p.range.count > 0 && (int)(p.range.offset + p.range.count) <= nverts)
		{
			float u0 = vp[p.range.offset].u, u1 = u0, v0 = vp[p.range.offset].v, v1 = v0;
			for (unsigned k = 1; k < p.range.count; k++)
			{
				const MeshVertex &q = vp[p.range.offset + k];
				if (q.u < u0) u0 = q.u; if (q.u > u1) u1 = q.u;
				if (q.v < v0) v0 = q.v; if (q.v > v1) v1 = q.v;
			}
			Printf("        u %.3f..%.3f (%.2f copies), v %.3f..%.3f (%.2f copies)%s\n",
				u0, u1, u1 - u0, v0, v1, v1 - v0,
				(v1 - v0 > 8.f || u1 - u0 > 32.f) ? "   <-- repeated far more than a wall should be" : "");
		}
	}
	// [rc4l] Whether this surface has a brightmap, and whether the backend is therefore adding one.
	// "The feature is ported" and "this particular texture uses it" are different claims, and only
	// the second one can be checked by looking at a screenshot of this wall.
	if ( p.material != NULL )
	{
		FTexture *mt = zx::materials::MaterialTexture(p.material);
		Printf( "        brightmap: %s\n",
				( mt != NULL && mt->gl_info.Brightmap != NULL )
					? mt->gl_info.Brightmap->Name.GetChars( ) : "none (adds black)" );
	}
	// [rc4l] The id a light's links and a stacked view name this piece by, so a light the backend withholds can be checked against what GL linked it to.
	const int linkId = zx::levelmesh::PieceStackId( p );
	if ( linkId < 0 ) Printf( "        link id: none\n" );
	else if ( linkId < numsubsectors ) Printf( "        link id %d: subsector %d\n", linkId, linkId );
	else
	{
		const int side = linkId - numsubsectors;
		const int line = ( side < numsides && sides[side].linedef != NULL ) ? int( sides[side].linedef - lines ) : -1;
		Printf( "        link id %d: sidedef %d (linedef %d side %d)\n", linkId, side, line,
				( line >= 0 && lines[line].sidedef[1] == &sides[side] ) ? 1 : 0 );
	}
	// [rc4l] The pieces behind it along the ray, in one line each.
	for ( int h = 1; h < hits; h++ )
	{
		const zx::levelmesh::MeshPiece &q = pieces[hitPiece[h]];
		FTexture *qt = (FTexture *)q.baseTex;
		Printf( "  behind: piece %d at %.0f away, %s alpha %.3f, light %d, rgb %.2f,%.2f,%.2f, %s\n", hitPiece[h], hitT[h],
				kBlend[( q.blendMode >= 0 && q.blendMode < 4 ) ? q.blendMode : 0], q.alpha, q.lightLevel,
				q.colorR, q.colorG, q.colorB, qt ? qt->Name.GetChars( ) : "(none)" );
	}
}

//==========================================================================
//
// fua_lightnodes
//
// [rc4l] What is LINKED to the surfaces, which is not the same as what is alive.
//
// GL lights a wall by walking side_t::lighthead, a list of nodes each pointing at a light. The
// light itself is a thinker and dies on its own schedule; the node is unlinked separately, by
// ADynamicLight::UnlinkLight and by LinkLight's mark-and-sweep. Nothing guarantees the two agree,
// and if they ever stop agreeing no instrument that starts from the thinker list can say so --
// there would be nothing in it to report. So this walks the lists themselves.
//
// It was written to catch a blue pool that stayed on a wall after a plasma bolt died, on the
// theory that a node had outlived its light. It had not: every state of that fault reads 0
// orphaned. That answer is why the CCMD is still here -- ruling the lists out is what left the
// cached WALL as the only thing that could still be holding the light, and it was. An instrument that reliably says "not here" is worth keeping.
//
// Dormant is reported separately and is not a fault: Deactivate keeps its nodes deliberately and
// both draw paths test MF2_DORMANT. Counting those as broken read 64 leaks on a healthy level.
//
//==========================================================================

DIAG_ONLY_CCMD( fua_lightnodes )
{
	if ( sides == NULL || numsides <= 0 ) { Printf( "no level loaded.\n" ); return; }

	int sideNodes = 0, sideDead = 0, sideDormant = 0, subNodes = 0, subDead = 0, shown = 0;
	for ( int i = 0; i < numsides; i++ )
	{
		for ( FLightNode *n = sides[i].lighthead; n != NULL; n = n->nextLight )
		{
			sideNodes++;
			// [rc4l] ORPHANED is the fault; dormant and zero-radius are not.
			//
			// A dormant light keeps its nodes on purpose -- Deactivate does not unlink, and both
			// draw paths skip it explicitly (gl_flats.cpp and gl_walls_draw.cpp both test
			// MF2_DORMANT). Counting those as broken reports 64 leaked nodes on a perfectly healthy
			// level and sends the next reader after the wrong thing, which it duly did.
			//
			// A node with no light behind it is different: nothing skips it, both paths dereference
			// lightsource without checking, so it is a crash waiting rather than a tint.
			const bool dead = ( n->lightsource == NULL );
			if ( n->lightsource != NULL && !n->lightsource->IsActive( ) ) sideDormant++;
			if ( !dead ) continue;
			sideDead++;
			if ( shown < 8 )
			{
				Printf( "  side %d: node with NO light behind it\n", i );
				shown++;
			}
		}
	}
	for ( int i = 0; i < numsubsectors; i++ )
	{
		for ( FLightNode *n = subsectors[i].lighthead; n != NULL; n = n->nextLight )
		{
			subNodes++;
			if ( n->lightsource == NULL ) subDead++;
		}
	}
	Printf( "fua_lightnodes: sides %d linked (%d orphaned, %d dormant), subsectors %d linked (%d orphaned)\n",
		sideNodes, sideDead, sideDormant, subNodes, subDead );
}

//==========================================================================
//
// fua_light / fua_light_clear
//
// [rc4l] A dynamic light that HOLDS STILL, so two renderers can be compared on one.
//
// Every light a map hands you is attached to something that moves or expires: a plasma ball flies,
// a rocket explodes, a muzzle flash lasts two tics. Comparing GL against Vulkan on one of those
// means comparing two instances that fired at slightly different moments, from slightly different
// places, with the light somewhere else in each -- and every difference in the picture is then
// arguably just that. Chasing a reported hard edge in the Vulkan dynamic lighting stalled on
// exactly this: the pair never showed the same light twice.
//
// So: spawn a plain ADynamicLight at a stated point and leave it there. Same position, same radius,
// same colour, in both instances, for as many frames as the test needs.
//
// usage: fua_light <radius> [r g b] [dz]      -- at the player, dz above the floor (default 16)
//        fua_light <radius> <r> <g> <b> <x> <y> <z>
//        fua_light_clear
//
//==========================================================================
//
// fua_light_field
//
// [rc4l] A field of standing lights in one command, because measuring needed a thousand of them.
//
// The clustered-lighting measurement wants light COUNT as a variable, and the only way to get one
// was fua_light per light over the console bridge. At a thousand lights that is a thousand round
// trips, and the measurement took longer than the thing being measured -- which is how a benchmark
// quietly stops being run.
//
// Placed on a golden-angle spiral rather than a grid or a random scatter: no rows to line up with
// the cluster tiles and no clumps, so a cell count is not an artefact of the pattern. `spread` is
// the radius the spiral fills, and it is the whole experiment -- lights packed around the camera
// all reach everything, and lights over a map mostly do not.
//
// usage: fua_light_field <count> [radius] [spread] [dz]
//
//==========================================================================

DIAG_ONLY_CCMD( fua_light_field )
{
	if ( sectors == NULL || numsectors <= 0 ) { Printf( "no level loaded.\n" ); return; }
	AActor *pmo = players[consoleplayer].mo;
	if ( pmo == NULL ) { Printf( "no player to place the field around.\n" ); return; }
	if ( argv.argc( ) < 2 ) { Printf( "usage: fua_light_field <count> [radius] [spread] [dz]\n" ); return; }

	const int count = atoi( argv[1] );
	const int radius = ( argv.argc( ) > 2 ) ? atoi( argv[2] ) : 96;
	const float spread = ( argv.argc( ) > 3 ) ? (float)atof( argv[3] ) : 3000.f;
	const float dz = ( argv.argc( ) > 4 ) ? (float)atof( argv[4] ) : 24.f;
	if ( count <= 0 || radius <= 0 ) { Printf( "count and radius must be positive.\n" ); return; }

	int made = 0;
	for ( int i = 0; i < count; i++ )
	{
		const float a = (float)i * 2.39996f;                       // golden angle
		const float r = spread * sqrtf( (float)i / (float)count ); // even area density
		const fixed_t x = pmo->x + FLOAT2FIXED( r * cosf( a ) );
		const fixed_t y = pmo->y + FLOAT2FIXED( r * sinf( a ) );
		// [rc4l] Height from the SECTOR under each light, not from the player.
		//
		// A field placed at one z sinks into the floor across a map with any relief, and a light
		// under the floor lights nothing -- so the count would be honest and the picture would not.
		sector_t *sec = R_PointInSubsector( x, y )->sector;
		if ( sec == NULL ) continue;
		const fixed_t z = sec->rc.floorplane.ZatPoint( x, y ) + FLOAT2FIXED( dz );

		ADynamicLight *lt = Spawn<ADynamicLight>( x, y, z, NO_REPLACE );
		if ( lt == NULL ) continue;
		// The same conventions fua_light uses: the intensity is halved going in because GetRadius
		// doubles it, and m_intensity is written as well as args because BeginPlay has already run.
		lt->args[LIGHT_RED]   = ( i * 37 ) % 256;
		lt->args[LIGHT_GREEN] = ( i * 91 ) % 256;
		lt->args[LIGHT_BLUE]  = ( i * 53 ) % 256;
		lt->args[LIGHT_INTENSITY] = radius / 2;
		lt->args[LIGHT_SECONDARY_INTENSITY] = radius / 2;
		lt->m_intensity[0] = radius / 2;
		lt->m_intensity[1] = radius / 2;
		lt->lighttype = PointLight;
		lt->Activate( NULL );
		lt->UpdateLocation( );
		made++;
	}
	Printf( "fua_light_field: %d lights, radius %d, spread %.0f\n", made, radius, spread );
}
//==========================================================================

// [rc4l] A sector's 3D-floor light list as the wall split reads it: each entry's plane height at the sector's sound origin, its light and colour.
DIAG_ONLY_CCMD( fua_sector_lights )
{
	if ( argv.argc( ) < 2 ) { Printf( "usage: fua_sector_lights <sector>\n" ); return; }
	const int s = atoi( argv[1] );
	if ( s < 0 || s >= numsectors ) { Printf( "no sector %d: the map has %d\n", s, numsectors ); return; }
	const sector_t &sec = sectors[s];
	if ( sec.e == NULL ) { Printf( "sector %d has no extended data\n", s ); return; }
	const TArray<lightlist_t> &ll = sec.e->rcXFloor.lightlist;
	Printf( "sector %d: %u lights, %u 3D floors, own light %d\n", s, ll.Size( ), sec.e->rcXFloor.ffloors.Size( ), sec.rc.lightlevel );
	// [rc4l] Each plane's own light, which GL keeps over a 3D floor's band when it is absolute or the band is the sector's own, and the sector's colour.
	const PalEntry own = sec.rc.ColorMap != NULL ? sec.rc.ColorMap->Color : PalEntry( 0 );
	// [rc4l] With the colour's alpha (GL's blend factor), its desaturation and its fade, what gl_CalcLightColor and gl_SetFog read beside it.
	const PalEntry fade = sec.rc.ColorMap != NULL ? sec.rc.ColorMap->Fade : PalEntry( 0 );
	Printf( "  floor light %d%s, ceiling light %d%s, sector colour %02x%02x%02x blend %d desaturate %d fade %02x%02x%02x, heightsec %d\n",
		sec.rc.GetFloorLight( ), ( sec.rc.GetFlags( sector_t::floor ) & PLANEF_ABSLIGHTING ) ? " (absolute)" : "",
		sec.rc.GetCeilingLight( ), ( sec.rc.GetFlags( sector_t::ceiling ) & PLANEF_ABSLIGHTING ) ? " (absolute)" : "", own.r, own.g, own.b,
		own.a, sec.rc.ColorMap != NULL ? sec.rc.ColorMap->Desaturate : 0, fade.r, fade.g, fade.b,
		sec.heightsec != NULL ? sec.heightsec->sectornum : -1 );
	for ( unsigned i = 0; i < ll.Size( ); i++ )
	{
		const PalEntry c = ( ll[i].extra_colormap != NULL ) ? ll[i].extra_colormap->Color : PalEntry( 0 );
		// [rc4l] The control sector a 3D floor's band takes its light from, which is what a script recolours.
		const int model = ( ll[i].caster != NULL && ll[i].caster->model != NULL ) ? ll[i].caster->model->sectornum : -1;
		Printf( "  %u: plane z %.1f, light %d%s, colour %02x%02x%02x, flags %x, caster %s %d\n", i,
			FIXED2FLOAT( ll[i].plane.ZatPoint( sec.soundorg[0], sec.soundorg[1] ) ),
			ll[i].p_lightlevel != NULL ? *ll[i].p_lightlevel : -1,
			ll[i].p_lightlevel == &sec.rc.lightlevel ? " (own)" : "", c.r, c.g, c.b, ll[i].flags,
			ll[i].caster != NULL ? "a 3D floor, control sector" : "none", model );
	}
}

// [rc4l] Recolour a sector as a script's Sector_SetColor does, to watch which renderer follows it.
DIAG_ONLY_CCMD( fua_sector_color )
{
	if ( argv.argc( ) < 5 ) { Printf( "usage: fua_sector_color <sector> <r> <g> <b>\n" ); return; }
	const int s = atoi( argv[1] );
	if ( s < 0 || s >= numsectors ) { Printf( "no sector %d: the map has %d\n", s, numsectors ); return; }
	sectors[s].SetColor( atoi( argv[2] ), atoi( argv[3] ), atoi( argv[4] ), sectors[s].rc.ColorMap != NULL ? sectors[s].rc.ColorMap->Desaturate : 0 );
}

DIAG_ONLY_CCMD( fua_light )
{
	if ( sectors == NULL || numsectors <= 0 ) { Printf( "no level loaded.\n" ); return; }
	if ( argv.argc( ) < 2 )
	{
		Printf( "usage: fua_light <radius> [r g b] [dz]  |  fua_light <radius> <r> <g> <b> <x> <y> <z>\n" );
		return;
	}

	const int radius = atoi( argv[1] );
	const int r = ( argv.argc( ) > 4 ) ? atoi( argv[2] ) : 255;
	const int g = ( argv.argc( ) > 4 ) ? atoi( argv[3] ) : 255;
	const int b = ( argv.argc( ) > 4 ) ? atoi( argv[4] ) : 255;

	fixed_t x, y, z;
	if ( argv.argc( ) >= 8 )
	{
		x = FLOAT2FIXED( (float)atof( argv[5] ) );
		y = FLOAT2FIXED( (float)atof( argv[6] ) );
		z = FLOAT2FIXED( (float)atof( argv[7] ) );
	}
	else
	{
		AActor *pmo = players[consoleplayer].mo;
		if ( pmo == NULL ) { Printf( "no player to place the light at.\n" ); return; }
		const float dz = ( argv.argc( ) == 6 ) ? (float)atof( argv[5] ) : 16.f;
		x = pmo->x;
		y = pmo->y;
		z = pmo->Sector->rc.floorplane.ZatPoint( x, y ) + FLOAT2FIXED( dz );
	}

	ADynamicLight *lt = Spawn<ADynamicLight>( x, y, z, NO_REPLACE );
	if ( lt == NULL ) { Printf( "could not spawn the light.\n" ); return; }
	// [rc4l] BeginPlay has already run by the time Spawn returns and it reads args, so the intensity
	// is written to m_intensity as well as to args. Tick copies m_intensity[0] into the current
	// intensity and GetRadius doubles it, which is why the radius asked for is halved going in.
	lt->args[LIGHT_RED]   = clamp<int>( r, 0, 255 );
	lt->args[LIGHT_GREEN] = clamp<int>( g, 0, 255 );
	lt->args[LIGHT_BLUE]  = clamp<int>( b, 0, 255 );
	lt->args[LIGHT_INTENSITY] = radius / 2;
	lt->args[LIGHT_SECONDARY_INTENSITY] = radius / 2;
	lt->m_intensity[0] = radius / 2;
	lt->m_intensity[1] = radius / 2;
	lt->lighttype = PointLight;   // steady, with no cycler to make it breathe
	lt->Activate( NULL );
	lt->UpdateLocation( );
	Printf( "fua_light: radius %d rgb %d,%d,%d at (%.0f, %.0f, %.0f)\n", radius,
		lt->args[LIGHT_RED], lt->args[LIGHT_GREEN], lt->args[LIGHT_BLUE],
		FIXED2FLOAT( x ), FIXED2FLOAT( y ), FIXED2FLOAT( z ) );
}

DIAG_ONLY_CCMD( fua_light_clear )
{
	TThinkerIterator<ADynamicLight> it( STAT_DLIGHT );
	ADynamicLight *lt;
	TArray<ADynamicLight *> doomed;
	while ( ( lt = it.Next( ) ) != NULL )
	{
		// Only the ones standing on their own: a light OWNED by an actor belongs to that actor, and
		// taking it out from under its owner is not this command's business.
		if ( !lt->IsOwned( ) ) doomed.Push( lt );
	}
	for ( unsigned k = 0; k < doomed.Size( ); k++ ) doomed[k]->Destroy( );
	Printf( "fua_light_clear: removed %d free-standing light(s)\n", doomed.Size( ) );
}
