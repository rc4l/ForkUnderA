// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Dynamic lights: the light list mirrored from the engine, GL's light links, and the cluster grid that tells a fragment which lights can reach it.


#include <cstddef>
#include <algorithm>
#include <vector>

#include "MapHelper.hpp"
#include "RefCntAutoPtr.hpp"

#include "features/hwrender/diligent/dgshared.h"
#include "features/hwrender/computation/lightcluster_compute.h"
#include "features/hwrender/computation/lighttouch_compute.h"
#include "features/hwrender/computation/lightbin_compute.h"   // [Doruk-Aksoy] the binning a band of cells at a time
#include "features/jobs/jobs.h"   // [Doruk-Aksoy] the lanes the bands bin on
#include "features/hwrender/computation/uploadguard_compute.h"   // [Doruk-Aksoy] ComputeKeptDiffers, the view the grid was binned for
#include "features/telemetry/telemetry.h"   // [Doruk-Aksoy] draw/clusters
#include "features/levelmesh/levelmesh.h"
#include "features/levelmesh/wallcache.h"
#include "features/dynlights/dynlight.h"
#include "features/gamecopy/lights.h"   // [rc4l] the light records
#include "features/gamecopy/actors.h"   // [rc4l] CopyTic
#include "features/levelmesh/computation/modellight_compute.h"   // [Doruk-Aksoy] ComputeLightActorFlags
#include "features/modelreach/computation/modelreach_compute.h"   // [Doruk-Aksoy] ComputeReachIsSome, which a light list asks of a model
#include "features/rendersettings/rendersettings.h"   // [rc4l] the render settings it reads
#include "p_local.h"
#include "r_state.h"   // [Doruk-Aksoy] the BSP a wide model's light list walks
#include "doomstat.h"
#include "c_cvars.h"
#include "c_dispatch.h"
#include "tarray.h"

EXTERN_CVAR(Float, r_lights_size)
EXTERN_CVAR(Float, r_lights_intensity)
EXTERN_CVAR(Bool, r_lights_additive)
EXTERN_CVAR(Bool, fua_dg_dynlights)
EXTERN_CVAR(Bool, fua_dg_lightlinks)
EXTERN_CVAR(Bool, fua_dg_clusters)

namespace zx { namespace hwrender {

// [rc4l] The dynamic light buffer, mirrored from the engine every frame.
//
// A structured (storage) buffer rather than a uniform block, matching the engine's own preferred
// path: the light list is variable-length and indexed per surface, which is exactly what a UBO is
// bad at. Grow-only, and uploaded once per engine frame -- the same generation guard the sprite
// stream uses, for the same reason (Vulkan's dynamic heap is per frame, not per draw).
// [rc4l] The cluster grid: which lights can reach each cell of the view.
//
// g_clusterBuf holds one (offset, count) pair per cell and g_lightIndexBuf the runs those point
// into, so a fragment reads its own cell and tests a handful of lights instead of all of them. The
// binning is on the CPU for now -- correct and measurable first, a compute shader after, in that
// order, because a wrong answer computed on the GPU is far harder to look at.
static Diligent::RefCntAutoPtr<Diligent::IBuffer> g_clusterBuf;
static Diligent::RefCntAutoPtr<Diligent::IBuffer> g_lightIndexBuf;
static unsigned int g_clusterCapacity = 0;     // cells
static unsigned int g_lightIndexCapacity = 0;  // entries
static int g_clusterCells = 0;                 // cells actually in use this frame
static int g_clusterRefs = 0;                  // light-in-cell entries this frame, for the stats
static int g_clusterTruncated = 0;             // cells that did not fit, this frame
static bool g_clusterBindFailed = false;

// The lights of this frame as the shader will see them: kLightFloats floats each, position (x, z, y),
// radius, colour, mode, then a spot's direction and cone (zero for any other light). The binning pass reads THESE rather than walking the thinkers again, so a
// light the collector rejected cannot reappear in a cell.
static TArray<float> g_lightData;
// [Doruk-Aksoy] Four vec4s a light, as UZDoom's AddLightToList packs it, the last two a spot's direction, inner and outer cosine.
static const unsigned kLightVec4s = 4, kLightFloats = kLightVec4s * 4;

static Diligent::RefCntAutoPtr<Diligent::IBuffer> g_lightBuf;
static unsigned int g_lightBufCapacity = 0;   // in vec4s
// [rc4l] Each light's run in the sorted list of subsector and sidedef ids GL linked it to, made once at fixed sizes since the pipelines bind them statically.
static Diligent::RefCntAutoPtr<Diligent::IBuffer> g_lightTouchRangeBuf, g_lightTouchIdBuf;
static const unsigned int kLightTouchIdCapacity = 262144;
static int g_lightCount = 0;
static bool g_lightBindFailed = false;

bool EnsureLightBuffers(FString &err)
{
	// [rc4l] The dynamic light buffer, created ONCE at a fixed capacity.
	//
	// It is bound to the pipelines as a STATIC variable, which Diligent copies into every SRB at
	// creation -- so recreating the buffer to grow it would silently leave existing SRBs pointing at
	// the freed one. 65536 vec4s is 1 MB and holds ~16000 lights at four vec4s each; a Doom frame produces a handful.
	if (!g_lightBuf)
	{
		g_lightBufCapacity = 65536;
		if (!CreateStructuredBuffer("fua light buffer", 16, g_lightBufCapacity, NULL, g_lightBuf))
		{ err = "light buffer creation failed"; return false; }
		// [rc4l] The light links, one range per light the buffer holds and a fixed id list, created once like everything else the world pipelines bind.
		if (!CreateStructuredBuffer("fua light link ranges", 2 * sizeof(unsigned), g_lightBufCapacity / 2, NULL, g_lightTouchRangeBuf) ||
			!CreateStructuredBuffer("fua light link ids", sizeof(unsigned), kLightTouchIdCapacity, NULL, g_lightTouchIdBuf))
		{ err = "light link buffer creation failed"; return false; }
	}
	// [rc4l] The cluster table and its index list, created once (a buffer recreated mid-frame leaves every SRB pointing at the freed one) for the grid every frame has.
	if (!g_clusterBuf)
	{
		g_clusterCapacity = zx::hwrender::kClusterCells;
		if (!CreateStructuredBuffer("fua cluster table", 8, g_clusterCapacity, NULL, g_clusterBuf))
		{ err = "cluster table creation failed"; return false; }
	}
	if (!g_lightIndexBuf)
	{
		// [rc4l] A million entries, 4 MB, because a quarter of that was not enough and the shortfall
		// was invisible. 4096 lights spread over a map bin to ~385k entries; 262144 truncated that
		// and the picture went 85% wrong with nothing but a number in a stats line to say so.
		g_lightIndexCapacity = 1048576;
		if (!CreateStructuredBuffer("fua cluster light indices", 4, g_lightIndexCapacity, NULL, g_lightIndexBuf))
		{ err = "cluster index buffer creation failed"; return false; }
	}
	return true;
}

void BindLightBuffers(Diligent::IPipelineState *pso)
{
	// [rc4l] Reported rather than skipped when a variable is missing, since one that binds nothing reads as "dynamic lights do nothing" with no error anywhere.
	auto *lv = pso->GetStaticVariableByName(Diligent::SHADER_TYPE_PIXEL, "LightBuffer");
	if (lv) lv->Set(g_lightBuf->GetDefaultView(Diligent::BUFFER_VIEW_SHADER_RESOURCE));
	else g_lightBindFailed = true;
	if (auto *tv = pso->GetStaticVariableByName(Diligent::SHADER_TYPE_PIXEL, "LightTouchRanges"))
		tv->Set(g_lightTouchRangeBuf->GetDefaultView(Diligent::BUFFER_VIEW_SHADER_RESOURCE));
	if (auto *tv = pso->GetStaticVariableByName(Diligent::SHADER_TYPE_PIXEL, "LightTouchIds"))
		tv->Set(g_lightTouchIdBuf->GetDefaultView(Diligent::BUFFER_VIEW_SHADER_RESOURCE));
	auto *cv = pso->GetStaticVariableByName(Diligent::SHADER_TYPE_PIXEL, "ClusterTable");
	if (cv) cv->Set(g_clusterBuf->GetDefaultView(Diligent::BUFFER_VIEW_SHADER_RESOURCE));
	else g_clusterBindFailed = true;
	auto *iv = pso->GetStaticVariableByName(Diligent::SHADER_TYPE_PIXEL, "ClusterLightIndices");
	if (iv) iv->Set(g_lightIndexBuf->GetDefaultView(Diligent::BUFFER_VIEW_SHADER_RESOURCE));
	else g_clusterBindFailed = true;
}

int LightCount() { return g_lightCount; }
int ClusterCells() { return g_clusterCells; }

void AppendLightStats(FString &report)
{
	FString clusters;
	clusters.Format(" | clusters: %d cells, %d light refs (%.1f per occupied cell)",
		g_clusterCells, g_clusterRefs,
		g_clusterCells > 0 ? (float)g_clusterRefs / (float)g_clusterCells : 0.f);
	report += clusters;
	if (g_clusterTruncated > 0)
	{
		FString trunc;
		trunc.Format(" | WARNING: cluster index buffer full, %d cells truncated", g_clusterTruncated);
		report += trunc;
	}
	if (g_clusterBindFailed) report += " | WARNING: ClusterTable not bound";
	if (g_lightBindFailed) report += " | WARNING: LightBuffer not bound";
}

//==========================================================================
//
// fua_dg_lights
//
// [rc4l] Every dynamic light the backend can see, with the numbers the shader actually tests.
//
// The shader decides whether a light reaches a surface by comparing the light against the
// surface plane, so a light sitting exactly ON a plane is the one case where that comparison has
// no right answer -- and a floor lit by such a light is at the mercy of the last bit of an
// interpolated coordinate. Height is printed against the player floor for that reason: it is the
// difference, not the absolute position, that says whether a light is in that state.
//
//==========================================================================

DIAG_ONLY_CCMD( fua_dg_lights )
{
	const float floorz = ( players[consoleplayer].mo != NULL )
		? FIXED2FLOAT( players[consoleplayer].mo->floorz ) : 0.f;
	int n = 0;
	TThinkerIterator<ADynamicLight> it( STAT_DLIGHT );
	ADynamicLight *light;
	while ( ( light = it.Next( ) ) != NULL )
	{
		if ( !light->IsActive( ) ) continue;
		const float radius = light->GetRadius( ) * r_lights_size;
		if ( radius <= 0.f ) continue;
		const float lz = FIXED2FLOAT( light->z );
		// [rc4l] DONTLIGHTSELF decides whether GL or the backend is the one in the wrong when an
		// item carrying its own glow comes out unlit. gl_SetDynSpriteLight skips a light whose
		// target is the very actor being lit when the flag is set, so an armor bonus standing in a
		// green pool of its OWN making is supposed to stay dark -- and a renderer that lights it is
		// the one that needs fixing, not the one that does not.
		Printf( "light %d: pos %.1f, %.1f, %.1f  radius %.0f  rgb %d,%d,%d%s  dz-from-floor %+.2f  "
				"owner %s%s%s",
			n, FIXED2FLOAT( light->x ), FIXED2FLOAT( light->y ), lz, radius,
			light->GetRed( ), light->GetGreen( ), light->GetBlue( ),
			light->IsSubtractive( ) ? " SUBTRACTIVE" : "",
			lz - floorz,
			( light->target != NULL ) ? light->target->GetClass( )->TypeName.GetChars( ) : "none",
			( light->flags4 & MF4_DONTLIGHTSELF ) ? " DONTLIGHTSELF" : "",
			( fabsf( lz - floorz ) < 1.f ) ? "   <-- ON THE FLOOR PLANE\n" : "\n" );

		// [rc4l] What GL DECIDES about this light, on the floor the player is standing on.
		//
		// gl_flats.cpp drops a light when the plane, evaluated at the LIGHT's x and y, is above it:
		// that one comparison decides whether a whole surface is lit or not lit, and there is no
		// middle. So when GL lights a floor and the port does not, the question is never "how much"
		// but "which side of this number did each of them land on" -- and reading the number off a
		// screenshot means bisecting a light's height by hand, ten captures at a time. It is right
		// here, in the engine, exactly as gl_flats.cpp computes it.
		if ( players[consoleplayer].mo != NULL && players[consoleplayer].mo->Sector != NULL )
		{
			const sector_t *sec = players[consoleplayer].mo->Sector;
			const float ph = FIXED2FLOAT( sec->rc.floorplane.ZatPoint( light->x, light->y ) );
			Printf( "          floor plane under the light %.3f vs light z %.3f -> GL %s\n",
				ph, lz, ( ph > lz ) ? "DROPS it" : "keeps it" );
		}
		n++;
	}
	Printf( "fua_dg_lights: %d active, player floor %.1f\n", n, floorz );
}
// [rc4l] The lights as last collected: the links each one touches and what they were collected under.
struct LightCollection
{
	std::vector<const std::vector<unsigned> *> touched;
	zx::hwrender::LightsStamp stamp;
};
static LightCollection g_collected = { {}, { -1, -1, -1 } };

// [Doruk-Aksoy] The level's BSP as ComputeWalkCircle reads it, made once a level.
static std::vector<zx::levelmesh::WalkNode> g_walkNodes;
static unsigned g_walkNodesFor = ~0u;

static void TakeWalkNodes()
{
	if (g_walkNodesFor == zx::levelmesh::LevelGeneration()) return;
	g_walkNodesFor = zx::levelmesh::LevelGeneration();
	g_walkNodes.resize(numnodes > 0 ? (size_t)numnodes : 0);
	for (int n = 0; n < numnodes; n++)
		for (int side = 0; side < 2; side++)
		{
			zx::levelmesh::WalkNode &w = g_walkNodes[n];
			for (int k = 0; k < 4; k++) w.bbox[side][k] = FIXED2FLOAT(nodes[n].bbox[side][k]);
			void *child = nodes[n].children[side];
			w.child[side] = ((size_t)child & 1) != 0 ? -1 - int((subsector_t *)((char *)child - 1) - subsectors) : int((node_t *)child - nodes);
		}
}

// [Doruk-Aksoy] Each light by slot as a wide model's list reads it (its buffer place -1 when it is not drawn), a mark per slot for the gather, and each record's list in the light buffer, its first word -1 for none.
static std::vector<zx::levelmesh::ListLight> g_listLights;
static std::vector<unsigned> g_listStamp;
static unsigned g_listMark = 0;
static std::vector<int> g_modelListFirst, g_modelListCount;
// [Doruk-Aksoy] Where in g_listLights each slot's light begins as the portal groups past linked portals see it, -1 for none, and whether any light reaches one.
static std::vector<int> g_farFirst;
static bool g_anyFar = false;

// [Doruk-Aksoy] A subsector's lights for a wide model's list, each as the subsector's portal group sees it.
static const int *ListLightsIn(int subsector, int &n)
{
	const int *const linked = zx::gamecopy::SubsectorLights(subsector, n);
	if (!g_anyFar || n == 0) return linked;
	static std::vector<int> seen;
	seen.assign(linked, linked + n);
	for (int &slot : seen)
	{
		if (slot < 0 || slot >= (int)g_farFirst.size() || g_farFirst[slot] < 0) continue;
		const int place = zx::dynlights::ComputeFarPlaceOf(zx::gamecopy::LightAt(slot)->farPlaces, subsectors[subsector].sector->PortalGroup);
		if (place >= 0) slot = g_farFirst[slot] + place;
	}
	return seen.data();
}

bool ModelLightList(int record, int &first, int &count)
{
	if (record < 0 || record >= (int)g_modelListFirst.size() || g_modelListFirst[record] < 0) return false;
	first = g_modelListFirst[record];
	count = g_modelListCount[record];
	return true;
}

// [Doruk-Aksoy] Every wide model's light list (ComputeWideModelLights) appended after the lights in the light buffer, each a buffer place a word, as far as the buffer holds.
static void BuildModelLightLists(int lightCount)
{
	int actorCount;
	const zx::gamecopy::ActorRecord *const actors = zx::gamecopy::Actors(actorCount);
	if (g_lightCount <= 0 || actorCount <= 0) return;
	g_modelListFirst.assign((size_t)actorCount, -1);
	g_modelListCount.assign((size_t)actorCount, 0);
	TakeWalkNodes();
	if (g_listStamp.size() < (size_t)lightCount) g_listStamp.assign((size_t)lightCount, 0u);
	const size_t capacityFloats = (size_t)g_lightBufCapacity * 4;
	static std::vector<int> list;
	// [Doruk-Aksoy] Only a record whose model reaches at all can want a list, and the fill listed those, where walking every record took 0.5 ms of Complex Doom's tic frames.
	int reachingCount;
	const int *const reaching = zx::gamecopy::ReachingActors(reachingCount);
	for (int k = 0; k < reachingCount && reaching[k] < actorCount; k++)
	{
		const int a = reaching[k];
		const zx::gamecopy::ActorRecord &r = actors[a];
		const float radius = zx::levelmesh::ComputeActorRenderRadius(FIXED2FLOAT(r.radius), r.renderradius);
		if (r.subsector == NULL || !zx::levelmesh::ComputeWantsModelLightList(r.visible, zx::modelreach::ComputeReachIsSome(r.modelReach), radius, (r.renderflags2 & RF2_NODYNAMICLIGHTING) != 0)) continue;
		// [Doruk-Aksoy] A fresh mark looks at every light again; at wrap the marks start over.
		if (++g_listMark == 0) { std::fill(g_listStamp.begin(), g_listStamp.end(), 0u); g_listMark = 1; }
		list.clear();
		const zx::levelmesh::ListActor actor = { FIXED2FLOAT(r.x), FIXED2FLOAT(r.y), FIXED2FLOAT(r.z + (r.height >> 1)), radius, a };
		zx::levelmesh::ComputeWideModelLights(g_walkNodes.data(), (int)g_walkNodes.size(), actor, g_listLights.data(), lightCount,
			ListLightsIn, g_listStamp.data(), g_listMark, list);
		if (g_lightData.Size() + list.size() > capacityFloats) break;
		g_modelListFirst[a] = (int)g_lightData.Size();
		g_modelListCount[a] = (int)list.size();
		for (int slot : list) g_lightData.Push((float)slot);
	}
	// [Doruk-Aksoy] The buffer is read as vec4s, so the lists end on a whole one.
	while (g_lightData.Size() % 4 != 0) g_lightData.Push(0.f);
}

// [rc4l] Every active dynamic light the render copy holds, collected into the shared storage buffer once per tic (see fuaDynLight in the shader for why there is no per-surface light list).
void CollectDynamicLights(Diligent::IDeviceContext *ctx)
{
	std::vector<const std::vector<unsigned> *> &touched = g_collected.touched;
	// [rc4l] Once per fill: lights change only in the ticker, and every pass of a frame (mirrors, stacked views, sky, camera textures) reads the same ones.
	const int flags = (fua_dg_dynlights ? 1 : 0) | (fua_dg_lightlinks ? 2 : 0);
	bool newLevel = false;
	if (!zx::hwrender::ComputeLightsDue(g_collected.stamp, zx::gamecopy::CopyTic(), zx::levelmesh::LevelGeneration(), flags, newLevel)) return;
	g_lightCount = 0;
	touched.clear();
	// [Doruk-Aksoy] No list outlives the collection it was made in.
	g_modelListFirst.clear();
	g_modelListCount.clear();
	if (fua_dg_dynlights && g_lightBuf)
	{
		// [rc4l] The copy's light records, with the filters gl_GetLight applies: dormant lights are skipped, and a zero radius means off.
		g_lightData.Clear();
		int count;
		const zx::gamecopy::LightRecord *const lights = zx::gamecopy::Lights(count);
		const zx::levelmesh::ListLight undrawn = { 0.f, 0.f, 0.f, 0.f, 0, 0, -1 };
		g_listLights.assign((size_t)zx::gamecopy::LightSlots(), undrawn);
		g_farFirst.assign(g_listLights.size(), -1);
		g_anyFar = false;
		for (int i = 0; i < count; i++)
		{
			const zx::gamecopy::LightRecord &light = lights[i];
			const float radius = light.radius * r_lights_size;
			// [Doruk-Aksoy] As a wide model's list reads it, its buffer place given only once it is drawn.
			zx::levelmesh::ListLight &listed = g_listLights[light.slot];
			listed = { FIXED2FLOAT(light.x), FIXED2FLOAT(light.y), FIXED2FLOAT(light.z), radius,
				zx::levelmesh::ComputeLightActorFlags(light.dontLightSelf, light.dontLightOthers, light.dontLightActors), light.targetRecord + 1, -1 };
			if (!light.active) continue;
			if (radius <= 0.f) continue;
			if ((unsigned)g_lightCount >= g_lightBufCapacity / kLightVec4s) break;
			listed.slot = g_lightCount;

			float rgb[3];
			const bool additive = r_lights_additive || light.additive;
			zx::hwrender::ComputeDynLightColor(light.red, light.green, light.blue, additive, r_lights_intensity * light.intensity, rgb);
			if (light.subtractive) zx::hwrender::ComputeSubtractiveLightColor(rgb);

			const unsigned entry = g_lightData.Size();
			// Same axis swap the mesh uses: (x, z, y).
			g_lightData.Push(FIXED2FLOAT(light.x));
			g_lightData.Push(FIXED2FLOAT(light.z));
			g_lightData.Push(FIXED2FLOAT(light.y));
			g_lightData.Push(radius);
			g_lightData.Push(rgb[0]);
			g_lightData.Push(rgb[1]);
			g_lightData.Push(rgb[2]);
			g_lightData.Push(zx::hwrender::ComputeDynLightKind(light.subtractive, light.attenuated, light.spot, additive, light.dontLightMap));
			// [Doruk-Aksoy] The spot's direction in the same (x, z, y) order, its inner cosine, then its outer.
			g_lightData.Push(light.spot ? light.spotDirection[0] : 0.f);
			g_lightData.Push(light.spot ? light.spotDirection[2] : 0.f);
			g_lightData.Push(light.spot ? light.spotDirection[1] : 0.f);
			g_lightData.Push(light.spot ? light.spotCosInner : 0.f);
			g_lightData.Push(light.spot ? light.spotCosOuter : 0.f);
			// [Doruk-Aksoy] Its carrier's record index plus one (0 for none) and its actor flags, which a per-pixel model's loop tests as ShouldLightActor does (ComputeModelTakesLight).
			g_lightData.Push((float)(light.targetRecord + 1));
			g_lightData.Push((float)zx::levelmesh::ComputeLightActorFlags(light.dontLightSelf, light.dontLightOthers, light.dontLightActors));
			g_lightData.Push(0.f);
			touched.push_back(&light.links);
			g_lightCount++;
			// [Doruk-Aksoy] The same light once more where each portal group it reaches sees it, lighting that group's surfaces alone, as UZDoom's PosRelative places it for each.
			if (!light.farPlaces.empty())
			{
				g_anyFar = true;
				g_farFirst[light.slot] = (int)g_listLights.size();
			}
			for (const zx::dynlights::FarPlace &place : light.farPlaces)
			{
				zx::levelmesh::ListLight there = g_listLights[light.slot];
				there.x = FIXED2FLOAT(light.x + fixed_t::FromRaw(place.dx));
				there.y = FIXED2FLOAT(light.y + fixed_t::FromRaw(place.dy));
				const bool room = (unsigned)g_lightCount < g_lightBufCapacity / kLightVec4s;
				there.slot = room ? g_lightCount : -1;
				g_listLights.push_back(there);
				if (!room) continue;
				for (unsigned w = 0; w < kLightFloats; w++)
				{
					const float word = w == 0 ? there.x : w == 2 ? there.y : g_lightData[entry + w];
					g_lightData.Push(word);
				}
				touched.push_back(&place.links);
				g_lightCount++;
			}
		}
		BuildModelLightLists((int)g_listLights.size());
		if (g_lightCount > 0)
		{
			static zx::hwrender::UploadShadow lightShadow, rangeShadow, idShadow;
			UpdateBufferIfChanged(ctx, g_lightBuf, lightShadow, (size_t)g_lightData.Size() * 4, &g_lightData[0]);
			static std::vector<zx::hwrender::LightTouchRange> ranges;
			static std::vector<unsigned> ids;
			zx::hwrender::ComputeLightTouchLists(touched, kLightTouchIdCapacity, ranges, ids);
			if (!fua_dg_lightlinks)
				for (zx::hwrender::LightTouchRange &r : ranges) r.count = zx::hwrender::kLightTouchesAll;
			if (g_lightTouchRangeBuf && g_lightTouchIdBuf)
			{
				UpdateBufferIfChanged(ctx, g_lightTouchRangeBuf, rangeShadow, ranges.size() * sizeof(ranges[0]), &ranges[0]);
				if (!ids.empty()) UpdateBufferIfChanged(ctx, g_lightTouchIdBuf, idShadow, ids.size() * sizeof(unsigned), &ids[0]);
			}
		}
	}
}

// [Doruk-Aksoy] The groups each depth slice's rows split into for the lanes, since lights crowd a few slices near the camera.
static const int kClusterRowGroups = 3;
// [Doruk-Aksoy] Lights a lane projects onto the grid at a time.
static const int kLightRangeChunk = 64;
// [Doruk-Aksoy] As many lights as one lane projects before the others would wake to help.
static const int kFewLights = 256;
// [Doruk-Aksoy] The cells lights may reach in all, each counted once a light, for one lane to bin them (SparseLightBins).
static const unsigned kSparseLightRefs = 16384;

// [rc4l] Bin this frame's lights into the cluster grid.
//
// One pass to count what lands in each cell, a prefix sum, and a second pass to fill the runs --
// the standard way, and worth stating why it is not simply a list per cell: a cell-of-vectors
// allocates thousands of times a frame and hands the GPU a pointer chase. Two flat buffers is what
// the shader can read and what a compute shader will produce later without changing the format.
//
// The grid math is in lightcluster_compute.h, tested off-engine. What is here is only the
// bookkeeping, deliberately: the boundaries are where the faults live, and they should not be in a
// file that needs a level loaded to run.
void BuildLightClusters(Diligent::IDeviceContext *ctx)
{
	g_clusterCells = 0;
	g_clusterRefs = 0;
	g_clusterTruncated = 0;
	if (!fua_dg_clusters || !g_clusterBuf || !g_lightIndexBuf || g_lightCount <= 0) return;

	if (GetSwapChain() == NULL) return;

	// [rc4l] The slice range is the CLUSTER far plane, not the projection's.
	//
	// BuildMVP's far plane is 65536 so that nothing in a Doom map is ever clipped, and slicing that
	// range would spend every slice on distance no light reaches. Anything beyond this falls in the
	// last slice, which is correct rather than approximate: a light 8000 units away is not lighting
	// you either way.
	const zx::hwrender::ClusterGrid grid =
		zx::hwrender::ComputeGridForScreen(PassWidth(), PassHeight(),
			zx::hwrender::kClusterZNear, zx::hwrender::kClusterZFar);
	const int cells = zx::hwrender::ComputeClusterCount(grid);
	if (cells <= 0 || (unsigned)cells > g_clusterCapacity) return;

	ZX_ZONE("draw/clusters");   // [Doruk-Aksoy] the frame's lights binned into the grid and sent
	static TArray<unsigned int> counts, offsets, table, indices;
	counts.Resize((unsigned)cells);

	// [rc4l] Pass one: how many lights land in each cell -- and keep the ranges.
	//
	// Pass two needs exactly the same answer, and recomputing it means projecting every light's box
	// through the matrix twice a frame for nothing. Eight corners times four thousand lights is not
	// free, and it was measurable: the whole binning pass is now the cost that grows with light
	// count, so the half of it that is pure repetition goes first.
	// [Doruk-Aksoy] Projected on the job lanes too, each light's range its own.
	static TArray<zx::hwrender::ClusterRange> ranges;
	ranges.Resize((unsigned)g_lightCount);
	const float *const mvp = SceneMVP();
	auto project = [&](int lo, int hi, int)
	{
		for (int l = lo; l < hi; l++)
		{
			const float *lp = &g_lightData[l * kLightFloats];
			ranges[l] = zx::hwrender::ComputeLightClustersFromMVP(grid, mvp, lp, lp[3]);
		}
	};
	if (g_lightCount > kFewLights) zx::jobs::Pool().ParallelChunks(g_lightCount, kLightRangeChunk, project);
	else project(0, g_lightCount, 0);

	// [rc4l] A ceiling per CELL, not a ceiling on the buffer.
	//
	// Bounding the total is what a buffer needs; bounding each cell is what a picture needs. Left to
	// run out of buffer, the cells that happen to come last lose everything -- black rectangles in
	// whatever part of the world sorted late -- and 4096 lights packed round the camera made 85% of
	// the frame disagree that way. Capping each cell instead drops only the excess in the cells that
	// are genuinely overloaded, and 3840 cells at 256 apiece cannot overrun a million entries, so the
	// buffer limit stops being reachable at all.
	//
	// 256 lights reaching one cell is already far past anything a map does; the packed stress field
	// is the only thing that has ever hit it.
	enum { kMaxLightsPerCell = 256 };

	// [rc4l] A still view with still lights bins them the same, frame after frame.
	// [Doruk-Aksoy] A view that moved bins them anew, so its grid is sent without the compare or the shadow's copy.
	static zx::hwrender::UploadShadow tableShadow, indexShadow;
	static float binnedMVP[16];
	const bool moved = zx::hwrender::ComputeKeptDiffers(binnedMVP, mvp, 16);
	auto send = [&](const unsigned *cellTable, const unsigned *lights, unsigned lightRefs)
	{
		UpdateBufferIfChanged(ctx, g_clusterBuf, tableShadow, (size_t)cells * 8, cellTable, moved);
		if (lightRefs > 0) UpdateBufferIfChanged(ctx, g_lightIndexBuf, indexShadow, (size_t)lightRefs * 4, lights, moved);
		g_clusterCells = cells;
		g_clusterRefs = (int)lightRefs;
	};

	// [Doruk-Aksoy] Ar Luminae's 190 lights reach 1,200 of a grid's 18,432 cells, and the bands below took 0.17 ms a view to lay out the rest.
	static zx::hwrender::SparseLightBins sparse;
	if (sparse.Build(grid, &ranges[0], g_lightCount, kMaxLightsPerCell, kSparseLightRefs))
	{
		g_clusterTruncated = sparse.Truncated();
		send(&sparse.Table()[0], sparse.Indices().data(), sparse.Total());
		return;
	}

	// [Doruk-Aksoy] Bands of a slice's rows binned on the job lanes, each zeroing, counting and capping only its own cells, so every cell gets its lights in light order as one pass gave them.
	const int bands = zx::hwrender::ComputeClusterBandCount(grid, kClusterRowGroups);
	auto bandOf = [&](int k) { return zx::hwrender::ComputeClusterBand(grid, k, kClusterRowGroups); };
	static std::vector<unsigned> bandTotals, bandStarts;
	static std::vector<int> bandTruncated;
	bandTotals.resize((size_t)bands);
	bandStarts.resize((size_t)bands);
	bandTruncated.assign((size_t)bands, 0);
	auto count = [&](int k, int)
	{
		bandTotals[k] = zx::hwrender::ComputeLightBinBandCounts(grid, &ranges[0], g_lightCount, bandOf(k), kMaxLightsPerCell, &counts[0], bandTruncated[k]);
	};
	zx::jobs::Pool().ParallelFor(bands, count);
	for (int t : bandTruncated) g_clusterTruncated += t;

	// The prefix sum, and the ceiling that keeps a pathological frame from running off the buffer.
	//
	// [rc4l] Overflow TRUNCATES this cell and says so. It does not empty it.
	//
	// Emptying a cell removes every light from a patch of the world at once, which is a black
	// rectangle rather than a dim one -- and when this first ran it dropped enough cells to make
	// 85% of the frame disagree with the brute-force path, reported by nothing louder than a
	// number in a stats line. Keeping what fits degrades the picture gently; the flag is what
	// makes the degradation visible, because a renderer that silently draws something else is
	// worse than one that stops.
	// [Doruk-Aksoy] Each band lays out its own runs from its start when every band fits the buffer, and only a buffer running out is cut here in one pass.
	offsets.Resize((unsigned)cells);
	unsigned int total = 0;
	const bool laidByBands = zx::hwrender::ComputeLightBinBandStarts(&bandTotals[0], bands, g_lightIndexCapacity, &bandStarts[0], total);
	if (!laidByBands) total = zx::hwrender::ComputeLightBinOffsets(&counts[0], cells, kMaxLightsPerCell, g_lightIndexCapacity, &offsets[0], g_clusterTruncated);

	// Pass two: write the runs. `filled` walks each cell's slot as entries arrive.
	// [Doruk-Aksoy] Each band zeroes its cells' `filled` and writes their table pairs itself.
	static TArray<unsigned int> filled;
	filled.Resize((unsigned)cells);
	indices.Resize(total > 0 ? total : 1);
	table.Resize((unsigned)cells * 2);
	auto fill = [&](int k, int)
	{
		zx::hwrender::ComputeLightBinBandFill(grid, &ranges[0], g_lightCount, bandOf(k), laidByBands, bandStarts[k], &counts[0], &offsets[0], &filled[0], &indices[0], &table[0]);
	};
	zx::jobs::Pool().ParallelFor(bands, fill);

	send(&table[0], &indices[0], total);
}

}} // namespace zx::hwrender
