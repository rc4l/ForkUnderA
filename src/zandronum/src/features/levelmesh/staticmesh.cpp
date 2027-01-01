// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/levelmesh/staticmesh.h"
#include <algorithm>
#include "features/levelmesh/computation/meshroom_compute.h"   // [Doruk-Aksoy] ComputeRoomyCount
#include "features/surfaces/computation/surfacechange_compute.h"
#include "features/telemetry/telemetry.h"
#include "features/hwrender/computation/dynlayout_compute.h"   // [Doruk-Aksoy] ComputeDynVertexCeiling, the stream's ceiling from the device

#include "tarray.h"
#include "c_dispatch.h"
#include "c_console.h"
#include "i_system.h"

#include <string.h>
#include <algorithm>
#include <iterator>
#include <unordered_set>
#include <vector>

namespace zx { namespace levelmesh {

// [rc4l] Hard cap. An earlier attempt at this feature grew without bound and reached 47 GB before
// the process died, so this one refuses to grow instead of trusting the invalidation logic. Two
// million vertices is 40 MB and comfortably past what any measured map needs (Sunder MAP20's whole
// worst-case wall budget is 4.5 M vertices, and only the visible subset is ever baked).
static const unsigned int kMaxVertices = 2000000;

static TArray<MeshVertex> g_verts;        // [rc4l] the arena; a backend copies it from here
static unsigned int        g_used = 0;
// [rc4l] A second, independent dirty cursor for a foreign backend -- see MeshTakeDirty.
static unsigned int        g_bkDirtyLo = 0xffffffffu;
static unsigned int        g_bkDirtyHi = 0;
// [rc4l] ...and the individual spans, because one span is not a useful answer on a big level.
//
// A single lo..hi covers everything between the two things that changed, and on Sunder MAP16 the
// things that change in a frame are scattered the length of the mesh -- so the span was 470,000
// vertices wide and a backend patching "the dirty range" patched the entire world. The list says
// which ranges actually moved. It is capped, and overflowing it falls back to the span, which is
// correct and merely slow; silently patching less than moved would be neither.
static TArray<MeshRange>   g_bkDirtyList;
static bool                g_bkDirtyOverflow = false;
static std::vector<MeshRange> g_bkMoved;   // [Doruk-Aksoy] those whose vertices and facing alone changed
enum { kMaxDirtyRanges = 32768 };   // a heavy frame on Sunder MAP16 re-bakes thousands of pieces

static void NoteBackendDirty(unsigned int offset, unsigned int count)
{
	if (count == 0) return;
	if (g_bkDirtyList.Size() >= (unsigned)kMaxDirtyRanges) { g_bkDirtyOverflow = true; return; }
	MeshRange r; r.offset = offset; r.count = count;
	g_bkDirtyList.Push(r);
}
// [rc4l] RECLAIM retired space. Without this the arena only ever grows.
//
// MeshStore reuses a range in place when the vertex count matches, and bump-allocates a fresh one
// when it does not -- and RetireRange only forgot the offset. So every piece whose COUNT changed
// leaked its old space for the life of the level. A door or a lift changes which wall parts exist,
// and how many band splits each carries, every tic.
//
// MEASURED HONESTLY: on wdiex01, the map this was built for, `g_reallocs` is ZERO -- the size-change
// path never runs there, and the leak that map actually has is in the backend's slot table, fixed
// separately by ReviveSlot. This free list was written on a wrong diagnosis and kept because the
// hole is real: any map that does change a piece's vertex count leaks the old space for the life of
// the level, and nothing else reclaims it. It is a guard, not a measured win. Watch `parked` and
// `reused` in fua_bake_dirty before crediting it with anything.
//
// Exact-size buckets, no splitting and no coalescing. Piece sizes here are quantised -- six vertices
// for a wall quad, (n-2)*3 for a flat fan -- so a same-size request almost always finds its own kind,
// and a free list that never splits cannot fragment. Sizes past the bucket count are simply not
// reclaimed; they are rare and large, and the alternative is a general allocator this does not need.
enum { kFreeBuckets = 4096 };
static TArray<unsigned int> g_freeBySize[kFreeBuckets];
// offset -> count for everything parked. This is the DEDUPE SET, and it is the point: pushing one
// offset twice would hand the same vertices to two pieces, which is the exact corruption this file's
// history is made of. It also lets MeshStore refuse to write through a range its owner already gave
// back.
static TMap<unsigned int, unsigned int> g_freeAt;
static unsigned int        g_freeVerts = 0;
static int                 g_freeReuses = 0, g_freeStale = 0;

static void FreeListPush(unsigned int offset, unsigned int count)
{
	if (count == 0 || count >= (unsigned int)kFreeBuckets) return;
	if (g_freeAt.CheckKey(offset) != NULL) return;   // already parked -- never park it twice
	g_freeAt.Insert(offset, count);
	g_freeBySize[count].Push(offset);
	g_freeVerts += count;
}

static bool FreeListPop(unsigned int count, unsigned int &offset)
{
	if (count == 0 || count >= (unsigned int)kFreeBuckets) return false;
	TArray<unsigned int> &bucket = g_freeBySize[count];
	while (bucket.Size() > 0)
	{
		const unsigned int off = bucket[bucket.Size() - 1];
		bucket.Pop();
		const unsigned int *have = g_freeAt.CheckKey(off);
		if (have == NULL || *have != count) { g_freeStale++; continue; }   // bucket entry outlived it
		g_freeAt.Remove(off);
		g_freeVerts -= count;
		offset = off;
		return true;
	}
	return false;
}

static void FreeListClear()
{
	for (int i = 0; i < kFreeBuckets; i++) g_freeBySize[i].Clear();
	g_freeAt.Clear();
	g_freeVerts = 0;
	g_freeReuses = g_freeStale = 0;
}

static bool                g_full = false;
static int                 g_pieces = 0, g_reallocs = 0;
static TArray<MeshPiece>   g_pieceList; // declared here; the piece registry below fills it
// [rc4l] range offset -> index into g_pieceList, so re-registering a piece is a lookup not a scan.
static TMap<unsigned int, unsigned int> g_pieceByOffset;
// [Doruk-Aksoy] Places in g_pieceList whose range was given back, for the next new pieces, or a level that changes shape every tic grew the list for good.
static std::vector<unsigned int> g_spareListed;
// [Doruk-Aksoy] Ranges made with room to spare (MeshRoomScope), which take fewer vertices where they lie, by offset.
static std::unordered_set<unsigned int> g_roomy;
static bool g_storeRoomy = false;
MeshRoomScope::MeshRoomScope() { g_storeRoomy = true; }
MeshRoomScope::~MeshRoomScope() { g_storeRoomy = false; }

static void ForgetPieces()
{
	g_pieceList.Clear();
	g_pieceByOffset.Clear();
	g_spareListed.clear();
}

// [rc4l] See staticmesh.h; a second, hand-kept copy of GL's lighting once drifted and lost rellight, extralight and desaturation, which is why this one is ComputeShading, tested against GL's arithmetic.
void ShadePiece(const ShadingInput &in, const ShadingEnv &env, MeshPiece &out)
{
	ApplyShading(ComputeShading(in, env), out);
}

void ApplyShading(const Shading &s, MeshPiece &out)
{
	out.colorR = s.r; out.colorG = s.g; out.colorB = s.b;
	out.softLight    = s.softLight;
	out.fogDensity   = s.fogDensity;
	out.fogColor     = s.fogColor;
	out.desaturation = s.desaturation;
	out.fogMode      = s.fogMode;

	// Opaque unless the caller says otherwise -- walls and flats always are.
	out.blendMode = 0;
	out.alpha = 1.f;
	out.sortX = out.sortY = out.sortZ = 0.f;
	out.baseTex = NULL;
	out.dynLightIndex = -1;
	// CaptureShading captures SHADING; a CPU light belongs to whoever computed one.
	out.dynR = out.dynG = out.dynB = 0.f;
	out.cpuLight = false;
	// [rc4l] Lit as baked until CaptureLevelShadingFrom finds the table reproduces it.
	out.sectorLight = SectorLightRef();
	out.sectorLitNoFog = false;
	// [rc4l] The NORMAL is deliberately not touched here.
	//
	// This function captures SHADING, and a normal is geometry. It used to default to straight up,
	// which quietly undid whatever the caller had already worked out: flatmesh.cpp computes a flat's
	// normal from its plane and then calls this, so every flat in the level shipped with a normal of
	// (0, +1, 0) regardless of which way it faced. Floors were right by accident. Ceilings were
	// upside down, so the backend's dynamic-light side test found every light in the room behind them
	// and lit none of them -- a corridor ceiling on dbab02 took no plasma light at all while GL lit
	// it, and nothing about that looks like a normal being wrong.
	//
	// Callers that HAVE a side set one. Callers that do not -- a sprite is a billboard -- leave it at
	// MeshPiece's zero, which the shader reads as "no side" and skips the test for.
}

// ---------------------------------------------------------------------------
// Dynamic stream -- see staticmesh.h
// ---------------------------------------------------------------------------

// [Doruk-Aksoy] One dynamic stream: its vertices, its pieces (only growing, the first `count` this stream's, so pieces are assigned over last time's rather than constructed again) and its model matrices.
struct DynStream
{
	TArray<MeshVertex> verts;
	std::vector<MeshPiece> pieces;
	unsigned int count = 0;
	TArray<float> matrices;
	void Clear() { verts.Clear(); count = 0; matrices.Clear(); }
};
// [Doruk-Aksoy] The frame's stream, and the tic's sprites the shader moves, which DynTicScope appends to.
static DynStream g_frameDyn, g_ticDyn;
static DynStream *g_into = &g_frameDyn;
static std::vector<unsigned char> g_ticHidden;

static unsigned int g_dynGen = 1, g_ticGen = 1;

void DynClear()
{
	// Clear, not free: the arrays settle at the frame's high-water mark after a few frames and stop
	// allocating entirely.
	g_frameDyn.Clear();
	g_dynGen++;
}

void DynClearTic()
{
	g_ticDyn.Clear();
	g_ticHidden.clear();
	g_ticGen++;
	g_dynGen++;
}

DynTicScope::DynTicScope() { g_into = &g_ticDyn; }
DynTicScope::~DynTicScope() { g_into = &g_frameDyn; g_ticHidden.assign(g_ticDyn.count, 0); g_dynGen++; }

int DynAddMatrix(const float *matrix)
{
	TArray<float> &m = g_into->matrices;
	const unsigned at = m.Size();
	m.Resize(at + 16);
	memcpy(&m[at], matrix, 16 * sizeof(float));
	return (int)(at / 16);
}

const float *DynMatrices(int &count)
{
	count = (int)(g_frameDyn.matrices.Size() / 16);
	return count ? &g_frameDyn.matrices[0] : NULL;
}

unsigned int DynGeneration() { return g_dynGen; }
unsigned int DynTicGeneration() { return g_ticGen; }

// [Doruk-Aksoy] The most vertices a frame's stream holds: what every Vulkan device binds until the device says how much it does.
static unsigned g_dynCeiling = zx::hwrender::ComputeDynVertexCeiling(zx::hwrender::kMinStorageBufferBytes);

void SetDynVertexCeiling(unsigned vertices) { g_dynCeiling = vertices; }
unsigned DynVertexCeiling() { return g_dynCeiling; }

void DynAppend(const MeshVertex *verts, int count, const MeshPiece &proto)
{
	if (verts == NULL || count <= 0) return;
	DynStream &d = *g_into;
	// [Doruk-Aksoy] Past the most the device's buffers bind, counted rather than dropped unseen, where a fixed 300k ceiling dropped every model of over 100k triangles that GL drew.
	DynQuadRun fits;
	if (!ComputeDynRun(g_frameDyn.verts.Size() + g_ticDyn.verts.Size(), d.count, (unsigned)count, g_dynCeiling, fits))
	{
		ZX_COUNT("levelmesh/dyn_dropped", "vertices", count);
		return;
	}

	// [rc4l] One grow check and one copy, not one of each per vertex.
	//
	// A sprite is six vertices and Sunder MAP16 draws three thousand of them, so pushing them
	// individually was eighteen thousand bounds tests a frame to append a fixed-size block that is
	// always six long. The proto came by VALUE as well, which copied a MeshPiece into the argument
	// and then copied it again into the array -- twice per sprite for a struct of seventeen fields.
	const unsigned base = d.verts.Size();
	d.verts.Resize(base + (unsigned)count);
	memcpy(&d.verts[base], verts, (size_t)count * sizeof(MeshVertex));

	if (d.count == d.pieces.size()) d.pieces.push_back(proto);
	else d.pieces[d.count] = proto;
	MeshPiece &p = d.pieces[d.count++];
	p.range.offset = base;
	p.range.count = (unsigned)count;
}

bool DynReserve(unsigned verts, unsigned pieces, DynQuadRun &run)
{
	DynStream &d = *g_into;
	if (!ComputeDynRun(g_frameDyn.verts.Size() + g_ticDyn.verts.Size(), d.count, verts, g_dynCeiling, run))
	{
		ZX_COUNT("levelmesh/dyn_dropped", "vertices", verts);
		return false;
	}
	// [Doruk-Aksoy] The run counted both streams for the ceiling; its first vertex is this stream's.
	run.firstVert = d.verts.Size();
	d.verts.Resize(run.firstVert + verts);
	if (d.pieces.size() < run.firstPiece + pieces) d.pieces.resize(run.firstPiece + pieces);
	d.count = run.firstPiece + pieces;
	return true;
}

void DynAppendGpuModel(unsigned count, const MeshPiece &proto)
{
	if (count == 0 || proto.gpuGeometry == NULL) return;
	DynStream &d = *g_into;
	if (d.count == d.pieces.size()) d.pieces.push_back(proto);
	else d.pieces[d.count] = proto;
	MeshPiece &p = d.pieces[d.count++];
	p.range.offset = d.verts.Size();
	p.range.count = count;
}

void DynPlaceGpuModel(const DynQuadRun &run, unsigned piece, unsigned count, const MeshPiece &proto)
{
	MeshPiece &p = g_into->pieces[run.firstPiece + piece];
	p = proto;
	p.range.offset = run.firstVert;
	p.range.count = count;
}

void DynPlace(const DynQuadRun &run, unsigned piece, unsigned vert, const MeshVertex *verts, unsigned count, const MeshPiece &proto)
{
	DynStream &d = *g_into;
	const unsigned at = run.firstVert + vert;
	memcpy(&d.verts[at], verts, count * sizeof(MeshVertex));
	MeshPiece &p = d.pieces[run.firstPiece + piece];
	p = proto;
	p.range.offset = at;
	p.range.count = count;
}

const MeshVertex *DynVertices(int &count)
{
	count = (int)g_frameDyn.verts.Size();
	return count ? &g_frameDyn.verts[0] : NULL;
}

const MeshPiece *DynPieces(int &count)
{
	count = (int)g_frameDyn.count;
	return count ? &g_frameDyn.pieces[0] : NULL;
}

const MeshVertex *DynTicVertices(int &count)
{
	count = (int)g_ticDyn.verts.Size();
	return count ? &g_ticDyn.verts[0] : NULL;
}

const MeshPiece *DynTicPieces(int &count)
{
	count = (int)g_ticDyn.count;
	return count ? &g_ticDyn.pieces[0] : NULL;
}

unsigned char *DynTicHidden(int &count)
{
	count = (int)g_ticHidden.size();
	return count ? &g_ticHidden[0] : NULL;
}

void MeshInitForLevel()
{
	MeshFreeLevel();
	FreeListClear();   // offsets from the previous level mean nothing in this one
	g_verts.Clear();
	g_used = 0;
	g_full = false;
	g_pieces = g_reallocs = 0;
	ForgetPieces();
	MeshClearRebatches();
}

void MeshFreeLevel()
{
	g_verts.Clear();
	g_used = 0;
	g_full = false;
	g_pieces = g_reallocs = 0;
	g_roomy.clear();
	FreeListClear();
}

// [rc4l] Retire a range the arena is about to abandon.
//
// This is the bug that kept a shut door painted across an open doorway in the Vulkan view while GL
// showed the room behind it. A door does not merely nudge its wall's vertices: the wall's split
// topology changes, so the re-bake asks for a different vertex count, and MeshStore hands it a fresh
// range at the top of the arena. The vertices at the OLD offset keep the closed door, and -- the part
// that actually bit -- the MeshPiece registered against that old offset is still in the piece list,
// so a backend that draws the piece list draws the closed door forever. GL was unaffected because it
// draws from the seg's own (updated) range, which is why the two renderers disagreed.
//
// Both halves have to go: the vertices are squashed so anything still holding the range rasterises
// nothing, and the piece entry is dropped so the list stops mentioning it at all.
static void RetireRange(const MeshRange &old);
static void RetireRange(const MeshRange &old)
{
	if (old.count == 0 || old.offset + old.count > g_used) return;

	memset(&g_verts[old.offset], 0, old.count * sizeof(MeshVertex));
	NoteBackendDirty(old.offset, old.count);
	if (old.offset < g_bkDirtyLo || g_bkDirtyHi == 0) g_bkDirtyLo = old.offset;
	if (old.offset + old.count > g_bkDirtyHi) g_bkDirtyHi = old.offset + old.count;

	unsigned *found = g_pieceByOffset.CheckKey(old.offset);
	if (found != NULL && *found < g_pieceList.Size())
	{
		g_pieceList[*found].range.count = 0;   // emitters skip empty pieces
		g_spareListed.push_back(*found);
		g_pieceByOffset.Remove(old.offset);
	}
	g_roomy.erase(old.offset);
	// ...and hand the vertices back, which is the whole of the fix.
	FreeListPush(old.offset, old.count);
}

// [rc4l] Make a range draw nothing while KEEPING it allocated.
//
// The difference from RetireRange matters more than it looks. Retiring forgets the offset, so the
// next store bump-allocates a fresh range -- which is right when a piece changed size and the old
// space is genuinely dead, and catastrophic when it happens every frame. Squashing a moving sector's
// segs with the freeing version grew the arena from 5.3k vertices to 82k and the piece list from 676
// to 13492 in twenty tics; left running it is the 47 GB leak that killed an earlier build.
//
// So: zero the vertices, empty the registered piece, and keep both the range and its slot in the
// offset map, so a re-bake writes straight back over them.
void MeshSquash(const MeshRange &range)
{
	if (range.count == 0 || range.offset + range.count > g_used) return;

	memset(&g_verts[range.offset], 0, range.count * sizeof(MeshVertex));
	NoteBackendDirty(range.offset, range.count);
	if (range.offset < g_bkDirtyLo || g_bkDirtyHi == 0) g_bkDirtyLo = range.offset;
	if (range.offset + range.count > g_bkDirtyHi) g_bkDirtyHi = range.offset + range.count;

	unsigned *found = g_pieceByOffset.CheckKey(range.offset);
	if (found != NULL && *found < g_pieceList.Size())
		g_pieceList[*found].range.count = 0;   // emitters skip it; the slot is reused on re-bake
}

MeshVertex *MeshRangeVertices(const MeshRange &range) { return &g_verts[range.offset]; }

void MeshMoveRange(const MeshRange &range)
{
	g_bkMoved.push_back(range);
	g_bkDirtyLo = std::min(g_bkDirtyLo, range.offset);
	g_bkDirtyHi = std::max(g_bkDirtyHi, range.offset + range.count);
}

void MeshTurnRange(const MeshRange &range, float normX, float normZ)
{
	if (const unsigned *found = g_pieceByOffset.CheckKey(range.offset))
	{
		g_pieceList[*found].normX = normX;
		g_pieceList[*found].normZ = normZ;
	}
	MeshMoveRange(range);
}

static bool StoreExactly(MeshRange &range, const MeshVertex *verts, int count);

bool MeshStore(MeshRange &range, const MeshVertex *verts, int count)
{
	if (verts == NULL || count <= 0) return false;
	if (range.count == (unsigned int)count) return StoreExactly(range, verts, count);
	const bool roomy = range.count != 0 && g_roomy.count(range.offset) != 0;
	if (!roomy && !g_storeRoomy) return StoreExactly(range, verts, count);
	// [Doruk-Aksoy] The rest of the range is triangles of no size.
	const int room = ComputeRoomyCount(count, roomy ? (int)range.count : 0);
	static std::vector<MeshVertex> padded;
	padded.assign(verts, verts + count);
	padded.resize(room, verts[count - 1]);
	if (!StoreExactly(range, padded.data(), room)) return false;
	g_roomy.insert(range.offset);
	return true;
}

static bool StoreExactly(MeshRange &range, const MeshVertex *verts, int count)
{
	if (g_full) return false;

	// Reuse in place when the size is unchanged -- the normal case, since a wall's vertex count only
	// moves when its split topology does.
	//
	// ...unless the range is PARKED, i.e. its owner retired it and then stored through it anyway.
	// Writing there would scribble on space the free list has already promised to somebody else, so
	// take the allocation path instead and let the caller keep whatever it thought it had.
	if (range.count == (unsigned int)count && g_freeAt.CheckKey(range.offset) == NULL)
	{
		// [rc4l] Compare before writing, so the backend's dirty range means "geometry moved" and not
		// merely "something was re-baked". Segs that are uncacheable re-capture every single frame
		// and rewrite byte-identical vertices; without this the backend would re-upload the entire
		// level every frame forever.
		const size_t bytes = count * sizeof(MeshVertex);
		if (memcmp(&g_verts[range.offset], verts, bytes) != 0)
		{
			memcpy(&g_verts[range.offset], verts, bytes);
			NoteBackendDirty(range.offset, count);
			if (range.offset < g_bkDirtyLo) g_bkDirtyLo = range.offset;
			if (range.offset + count > g_bkDirtyHi) g_bkDirtyHi = range.offset + count;
		}
		return true;
	}

	if (range.count != 0) { g_reallocs++; RetireRange(range); }   // size changed: retire the old one

	// [rc4l] Somebody else's retired space of exactly this size, before growing the arena.
	//
	// The range just retired above is a different size by construction -- the equal-size case
	// returned already -- so this never hands back the vertices of the piece being rewritten.
	{
		unsigned int reuse = 0;
		if (FreeListPop((unsigned int)count, reuse))
		{
			range.offset = reuse;
			range.count = (unsigned int)count;
			memcpy(&g_verts[range.offset], verts, count * sizeof(MeshVertex));
			NoteBackendDirty(range.offset, range.count);
			if (range.offset < g_bkDirtyLo) g_bkDirtyLo = range.offset;
			if (range.offset + range.count > g_bkDirtyHi) g_bkDirtyHi = range.offset + range.count;
			g_pieces++;
			g_freeReuses++;
			return true;
		}
	}

	if (g_used + (unsigned int)count > kMaxVertices)
	{
		g_full = true;
		return false;
	}

	range.offset = g_used;
	range.count = (unsigned int)count;
	g_used += count;
	g_verts.Resize(g_used);
	memcpy(&g_verts[range.offset], verts, count * sizeof(MeshVertex));

	NoteBackendDirty(range.offset, range.count);
	if (range.offset < g_bkDirtyLo) g_bkDirtyLo = range.offset;
	if (g_used > g_bkDirtyHi) g_bkDirtyHi = g_used;
	g_pieces++;
	return true;
}

void MeshArenaStats(unsigned int &used, unsigned int &parked, int &reuses, int &reallocs)
{
	used = g_used; parked = g_freeVerts; reuses = g_freeReuses; reallocs = g_reallocs;
}

// How many piece RECORDS the level holds, and how many offsets are still indexed. A piece list that
// grows while the vertex arena stands still means pieces are being re-registered as new rather than
// found -- which is a different leak from the arena's, and the one that actually bit.
void MeshPieceListStats(unsigned int &pieces, unsigned int &indexed)
{
	pieces = g_pieceList.Size();
	indexed = g_pieceByOffset.CountUsed();
}

void MeshTakeDirty(unsigned int &lo, unsigned int &hi)
{
	lo = g_bkDirtyLo;
	hi = g_bkDirtyHi;
	g_bkDirtyLo = 0xffffffffu;
	g_bkDirtyHi = 0;
}

// The same claim, itemised. Returns NULL and a count of -1 when the list overflowed, which means "assume everything
// in lo..hi moved" rather than "nothing did".
const MeshRange *MeshTakeDirtyRanges(int &count)
{
	if (g_bkDirtyOverflow) { count = -1; return NULL; }
	count = (int)g_bkDirtyList.Size();
	return count ? &g_bkDirtyList[0] : NULL;
}

const std::vector<MeshRange> &MeshMovedRanges() { return g_bkMoved; }

void MeshClearDirtyRanges()
{
	g_bkDirtyList.Clear();
	g_bkMoved.clear();
	g_bkDirtyOverflow = false;
}

// [rc4l] Retire a range from OUTSIDE this file: blank the vertices and drop the piece that owns it.
//
// Anything that keeps its own table of ranges has to be able to give one back, or the piece list
// keeps drawing geometry its owner has forgotten. See ClearFlats, which forgot exactly that and left
// a second copy of every flat behind it.
void MeshRetireRange(const MeshRange &range)
{
	RetireRange(range);
}

// [rc4l] A counter that changes when the LAYOUT does, so a backend can ask in constant time.
//
// The alternative was hashing every piece every frame to notice a change, which on Sunder MAP16 is
// 115,000 pieces of work to discover that nothing happened. Bumped when a piece appears, when its
// range moves or resizes, and when its base texture or blend mode changes -- the things that decide
// which batch it lands in and where its vertices sit. NOT bumped for shading or a resolved
// material: a patch re-emits those, and an animated flat swaps material several times a second.
static unsigned int g_layoutGen = 1;
// [rc4l] Why it last changed, because "the layout changed" is not a diagnosis. A backend that
// never gets to patch needs to know which of the three reasons keeps firing.
static int g_layoutNew = 0, g_layoutResized = 0, g_layoutRebatched = 0;
// [rc4l] The two revisions a backend watches, and the list behind the second. See
// MeshRegisterPiece and features/surfaces/computation/surfacechange_compute.h.
static unsigned int g_rebatchRevision = 0, g_repaintRevision = 0;
static TArray<unsigned int> g_repaints;
static std::vector<unsigned int> g_urgentRepaints;
// [rc4l] The pieces that moved between batches since the backend last looked, and whether more did than the list holds.
static TArray<unsigned int> g_rebatches;
static bool g_rebatchesOverflowed = false;
void MeshLayoutReasons(int &added, int &resized, int &rebatched)
{ added = g_layoutNew; resized = g_layoutResized; rebatched = g_layoutRebatched; }
unsigned int MeshLayoutGeneration() { return g_layoutGen; }

// The piece that owns a range, for a patch that has a dirty span and needs the shading that goes
// with it. Uses the same offset index the registry already keeps.
const MeshPiece *MeshPieceByOffset(unsigned int offset)
{
	unsigned *found = g_pieceByOffset.CheckKey(offset);
	if (found == NULL || *found >= g_pieceList.Size()) return NULL;
	return &g_pieceList[*found];
}

// [rc4l] What a surface looks like to a renderer, for the one comparison that decides everything.
//
// See features/surfaces/computation/surfacechange_compute.h for why this is one function rather than
// the four hand-written channels it replaces.
static zx::surfaces::SurfaceKey KeyOf(const MeshPiece &p)
{
	zx::surfaces::SurfaceKey k;
	k.material = p.material;
	k.baseTex = p.baseTex;
	k.rangeOffset = p.range.offset;
	k.rangeCount = p.range.count;
	k.blendMode = p.blendMode;
	k.translation = p.translation;
	k.alpha = p.alpha;
	k.colorR = p.colorR; k.colorG = p.colorG; k.colorB = p.colorB;
	k.softLight = p.softLight;
	k.fogDensity = p.fogDensity;
	k.fogColor = p.fogColor;
	k.fogMode = p.fogMode;
	k.normX = p.normX; k.normY = p.normY; k.normZ = p.normZ;
	k.scrollU = p.scrollU; k.scrollV = p.scrollV;
	k.litSector = p.sectorLight.sector;
	k.litKind = p.sectorLight.kind;
	k.litSideLight = p.sectorLight.sideLight;
	k.litContrast = p.sectorLight.contrast;
	k.litFlags = (p.sectorLight.sideAbsolute ? 1u : 0u) | (p.sectorLight.sideLightFog ? 2u : 0u) | (p.sectorLitNoFog ? 4u : 0u);
	k.liftSlot = p.liftSlot;
	k.linkId = p.linkId;
	const float terms[] = { p.tint.r, p.tint.g, p.tint.b, p.tint.strength, p.tint.top, p.tint.bottom, p.tint.glow ? 1.f : 0.f, p.floodZ, p.flood ? 1.f : 0.f, (float)p.desaturation };
	static_assert(4 * 4 + sizeof(p.floodUV) / sizeof(float) + sizeof(terms) / sizeof(float) == zx::surfaces::SurfaceKey::kPaintFloats, "the key holds every one of these");
	float *to = k.paint;
	for (const float *glow : { p.glowTop, p.glowBottom, p.glowTopPlane, p.glowBottomPlane }) to = std::copy(glow, glow + 4, to);
	to = std::copy(std::begin(p.floodUV), std::end(p.floodUV), to);
	std::copy(std::begin(terms), std::end(terms), to);
	return k;
}

// [rc4l] What each repaint was for, in telemetry's levelmesh/repaint_ counters.
static void CountRepaintCauses(unsigned causes)
{
	if (causes & zx::surfaces::kRepaintMaterial) ZX_COUNT("levelmesh/repaint_material", "pieces", 1);
	if (causes & zx::surfaces::kRepaintAlpha) ZX_COUNT("levelmesh/repaint_alpha", "pieces", 1);
	if (causes & zx::surfaces::kRepaintShading) ZX_COUNT("levelmesh/repaint_shading", "pieces", 1);
	if (causes & zx::surfaces::kRepaintNormal) ZX_COUNT("levelmesh/repaint_normal", "pieces", 1);
	if (causes & zx::surfaces::kRepaintScroll) ZX_COUNT("levelmesh/repaint_scroll", "pieces", 1);
	if (causes & zx::surfaces::kRepaintLift) ZX_COUNT("levelmesh/repaint_lift", "pieces", 1);
	if (causes & zx::surfaces::kRepaintLink) ZX_COUNT("levelmesh/repaint_link", "pieces", 1);
}

void MeshRegisterPiece(const MeshPiece &piece)
{
	if (piece.range.count == 0) return;
	// [rc4l] A re-baked piece keeps its range, so replace the existing entry rather than appending --
	// otherwise a flickering-light sector would grow this list without bound, which is the exact
	// failure mode that killed an earlier version of the wall cache.
	//
	// Indexed by range offset rather than scanned. The scan was fine while the mesh only held what
	// the player had walked past, but a full-level bake registers tens of thousands of pieces in a
	// single frame and each one scanned every piece already registered -- quadratic, and the bake
	// frame is exactly when it hurts.
	unsigned *found = g_pieceByOffset.CheckKey(piece.range.offset);
	if (found != NULL && *found < g_pieceList.Size())
	{
		// [rc4l] ONE comparison decides what happened, and it is the same one for a wall and a floor.
		//
		// This used to be a pair of hand-written field tests that knew about baseTex and blendMode.
		// A switch changes the MATERIAL, which was not among them, so the change went uncounted and
		// the switch stayed looking unpressed -- and nothing here noticed a shading change at all,
		// which is why moving geometry needed a separate dirty-vertex channel to be repainted.
		const zx::surfaces::SurfaceKey was = KeyOf(g_pieceList[*found]), now = KeyOf(piece);
		const zx::surfaces::SurfaceChange what = zx::surfaces::ComputeSurfaceChange(was, now);
		const unsigned causes = what == zx::surfaces::kSurfaceRepaint ? zx::surfaces::ComputeRepaintCauses(was, now) : 0;
		CountRepaintCauses(causes);
		g_pieceList[*found] = piece;
		if (what == zx::surfaces::kSurfaceRebatch)
		{
			g_layoutGen++;
			g_layoutRebatched++;
			g_rebatchRevision++;
			if (g_rebatches.Size() < 8192) g_rebatches.Push(*found);
			else g_rebatchesOverflowed = true;
		}
		else if (what == zx::surfaces::kSurfaceRepaint)
		{
			// [rc4l] Named, not hoped for. A repaint used to reach a backend only if the surface
			// happened to fall inside the dirty VERTEX range -- true for a moving door, false for a
			// door whose light level changed while it stood still.
			//
			// Since the per-piece shading moved out of the vertices and into a record of its own, a
			// repaint is a sixty-four byte upload, so there is no reason to be shy about listing one.
			if (!zx::surfaces::ComputeRepaintWaits(causes)) g_urgentRepaints.push_back(*found);
			else if (g_repaints.Size() < 8192) g_repaints.Push(*found);
			g_repaintRevision++;
		}
		return;
	}
	unsigned idx;
	if (g_spareListed.empty()) idx = g_pieceList.Push(piece);
	else
	{
		idx = g_spareListed.back();
		g_spareListed.pop_back();
		g_pieceList[idx] = piece;
	}
	g_pieceByOffset.Insert(piece.range.offset, idx);
	g_layoutGen++; g_layoutNew++;   // a piece that was not there before
}

// [rc4l] The surfaces whose appearance changed since the backend last looked.
//
// Handed over rather than published: a backend that reads this is expected to act on it, and leaving
// the list in place would have the next frame act on it again.
void MeshTakeRepaints(const unsigned int *&list, int &count)
{
	count = (int)g_repaints.Size();
	list = count ? &g_repaints[0] : 0;
}

void MeshClearRepaints() { g_repaints.Clear(); g_urgentRepaints.clear(); }

void MeshTakeUrgentRepaints(std::vector<unsigned int> &out)
{
	out.clear();
	out.swap(g_urgentRepaints);
}

void MeshTakeRebatches(const unsigned int *&list, int &count, bool &overflowed)
{
	count = (int)g_rebatches.Size();
	list = count ? &g_rebatches[0] : 0;
	overflowed = g_rebatchesOverflowed;
}

void MeshClearRebatches()
{
	g_rebatches.Clear();
	g_rebatchesOverflowed = false;
}

// [rc4l] The registered piece at a vertex offset, or NULL.
//
// Re-shading a surface needs everything the last bake worked out about it -- material, base texture,
// normal -- so that only the light has to be recomputed. That is all sitting in the registered piece
// already; without a way to read it back the only route to a repaint was to derive the whole surface
// from the map again, which is the cost the reshade path exists to avoid.
const MeshPiece *MeshFindPiece(unsigned int offset)
{
	unsigned *found = g_pieceByOffset.CheckKey(offset);
	if (found == NULL || *found >= g_pieceList.Size()) return NULL;
	return &g_pieceList[*found];
}

// One number that says "a surface moved between batches since you last built". Cumulative for the
// life of the level, so a backend stores what it built at and compares.
unsigned int MeshRebatchRevision() { return g_rebatchRevision; }
unsigned int MeshRepaintRevision() { return g_repaintRevision; }

// [rc4l] fua_mesh_blank -- empty every piece of the level mesh, so whatever still draws the world is not reading it.
DIAG_ONLY_CCMD( fua_mesh_blank )
{
	unsigned int blanked = 0;
	for (unsigned i = 0; i < g_pieceList.Size(); i++)
	{
		const MeshRange range = g_pieceList[i].range;
		if (range.count == 0) continue;
		MeshSquash(range);
		blanked++;
	}
	Printf("%u mesh pieces blanked" "\n", blanked);
}

const MeshPiece *MeshPieces(int &count)
{
	count = (int)g_pieceList.Size();
	return count ? &g_pieceList[0] : NULL;
}

void MeshClearPieces()
{
	g_layoutGen++;
	ForgetPieces();
	MeshClearRebatches();
}

const MeshVertex *MeshVertexData(int &count)
{
	count = (int)g_used;
	return (g_used > 0) ? &g_verts[0] : NULL;
}

void MeshGetStats(int &bakedPieces, int &vertices, int &bytes, int &reallocs)
{
	bakedPieces = g_pieces;
	vertices = (int)g_used;
	bytes = (int)(g_used * sizeof(MeshVertex));
	reallocs = g_reallocs;
}

}} // namespace zx::levelmesh

