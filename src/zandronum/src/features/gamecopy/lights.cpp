// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/gamecopy/lights.h"
#include "features/gamecopy/actors.h"   // [Doruk-Aksoy] a light target's record (RecordOf, IndexOf)
#include "features/gamecopy/computation/serial_compute.h"
#include "features/gamecopy/computation/lightlists_compute.h"
#include "features/gamecopy/computation/lightrecord_compute.h"   // [Doruk-Aksoy] a pre-taken record held to a fresh take   // [Doruk-Aksoy] the subsector runs made from the lit subsectors
#include "features/hwrender/computation/lighttouch_compute.h"   // [rc4l] ComputeLightLinksStale
#include "features/dynlights/computation/linkids_compute.h"   // [Doruk-Aksoy] a light's links as ids
#include "features/dynlights/dynlight.h"
#include "features/dynlights/computation/spotlight_compute.h"   // [Doruk-Aksoy] a spot's direction for the renderer
#include "features/dynlights/computation/lightintensity_compute.h"   // [Doruk-Aksoy] a carrier's +LIGHTMULTALPHA
#include "features/jobs/jobs.h"   // [Doruk-Aksoy] the light records taken across the pool
#include "features/gamecopy/scanpool.h"   // [Doruk-Aksoy] the subsector light lists made across the scanning thread's pool
#include "features/jobs/computation/joinparts_compute.h"
#include "features/telemetry/telemetry.h"

#include "r_defs.h"
#include "r_state.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace zx { namespace gamecopy {

namespace {

std::vector<LightRecord> g_lights;
std::vector<LightRecord> g_preLights;   // [Doruk-Aksoy] the records the tic's end took, which a fill whose actor records were pre-taken swaps in
std::vector<int> g_subFirst, g_subCount;   // [rc4l] each subsector's run in g_subLights
std::vector<int> g_subLights;
std::vector<int> g_scanFirst, g_scanCount, g_scanLights;   // [rc4l] each subsector's lights as the tic ended

// [Doruk-Aksoy] Lights each pool lane takes at a time.
const int kLightChunk = 64;
// [Doruk-Aksoy] Subsectors each pool lane lists the lights of at a time.
const int kSubsectorChunk = 1024;

// [rc4l] Each subsector's lights in its light list's order, the order GL sums a sprite's light in, each by its light's place in thinker order.
void ListSubsectorLights(std::vector<int> &first, std::vector<int> &count, std::vector<int> &out)
{
	// [Doruk-Aksoy] Each light's place stamped on it and the subsectors it touches marked, so only lit subsectors are walked and no light is looked up by hash.
	static unsigned int stamp = 0;
	if (++stamp == 0) stamp = 1;
	static std::vector<ADynamicLight *> live;
	live.clear();
	TThinkerIterator<ADynamicLight> it(STAT_DLIGHT);
	for (ADynamicLight *light; (light = it.Next()) != NULL; ) live.push_back(light);
	// [Doruk-Aksoy] Both walks chase links cold, so they are split across the scanning thread's pool, each lane or chunk gathering apart and joined in order after.
	zx::jobs::JobPool &pool = ScanPool();
	static std::vector<zx::jobs::Part<int>> touched, parts;
	zx::jobs::ComputeEmptyParts(touched, pool.Lanes());
	auto mark = [](int lo, int hi, int lane)
	{
		for (int i = lo; i < hi; i++)
		{
			ADynamicLight *const light = live[i];
			light->rcPlace = i;
			light->rcPlaceStamp = stamp;
			for (FLightNode *node = light->touching_subsectors; node != NULL; node = node->nextTarget)
				if (node->targSubsector != NULL) touched[lane].items.push_back(int(node->targSubsector - subsectors));
		}
	};
	pool.ParallelChunks((int)live.size(), kLightChunk, mark);
	static std::vector<uint64_t> lit;
	ComputeLitSubsectors(touched, numsubsectors, lit);
	first.resize(numsubsectors > 0 ? numsubsectors : 0);
	count.resize(first.size());
	const int chunk = zx::jobs::ComputeChunkFor(numsubsectors, kSubsectorChunk, pool.Workers());
	zx::jobs::ComputeEmptyParts(parts, zx::jobs::ComputeChunkCount(numsubsectors, chunk));
	auto runs = [&first, &count, chunk](int lo, int hi, int)
	{
		ComputeSubsectorRuns(lit, lo, hi, first, count, parts[lo / chunk].items, [](int s, std::vector<int> &into)
		{
			for (FLightNode *node = subsectors[s].lighthead; node != NULL; node = node->nextLight)
				if (node->lightsource != NULL && node->lightsource->rcPlaceStamp == stamp) into.push_back(node->lightsource->rcPlace);
		});
	};
	pool.ParallelChunks(numsubsectors, chunk, runs);
	static std::vector<int> starts;
	zx::jobs::ComputeJoinParts(parts, out, starts);
	if (parts.size() > 1) ComputeShiftRuns(starts, chunk, first);
}

// [Doruk-Aksoy] A light's record, its links collected again only when a relink changed them or another light took its place, its target's record found only when findTarget.
void TakeLight(ADynamicLight *light, LightRecord &r, bool findTarget)
{
	// [rc4l] A light's id is its actor's, given by the actor fill before this one.
	const zx::hwrender::LightLinkKey kept = { r.id, r.linkGeneration };
	const zx::hwrender::LightLinkKey now = { light->rcSerial, light->rcLinkGeneration };
	// [Doruk-Aksoy] The ids as PieceStackId names surfaces, read from what the last relink linked.
	if (kept.light == kNoId || zx::hwrender::ComputeLightLinksStale(kept, now))
		zx::dynlights::ComputeLinkedIds(light->rcLinked, subsectors, unsigned(numsubsectors), sides, unsigned(numsides), r.links);
	r.id = light->rcSerial;
	r.linkGeneration = light->rcLinkGeneration;
	r.target = light->target;
	// [Doruk-Aksoy] Looked up here, where the actor fill before this one holds every record and the target is alive.
	r.targetRecord = findTarget ? IndexOf(RecordOf(static_cast<const AActor *>(light->target))) : -1;
	r.x = light->x; r.y = light->y; r.z = light->z;
	r.radius = light->GetRadius();
	r.red = light->GetRed(); r.green = light->GetGreen(); r.blue = light->GetBlue();
	// [Doruk-Aksoy] What carries the light: an attached light's actor, or a map light itself, as UZDoom's target is.
	const AActor *carrier = light->IsOwned() && light->target != NULL ? static_cast<const AActor *>(light->target) : light;
	r.intensity = zx::dynlights::ComputeLightIntensity(light->lightDefIntensity, (carrier->renderflags2 & RF2_LIGHTMULTALPHA) != 0, FIXED2FLOAT(carrier->alpha));
	r.active = light->IsActive();
	r.subtractive = light->IsSubtractive();
	r.additive = light->IsAdditive();
	r.dontLightSelf = (light->flags4 & MF4_DONTLIGHTSELF) != 0;
	r.dontLightActors = light->DontLightActors();
	r.dontLightOthers = light->DontLightOthers();
	r.dontLightMap = light->DontLightMap();
	r.attenuated = light->IsAttenuated();
	r.spot = light->IsSpot();
	if (r.spot)
	{
		// [Doruk-Aksoy] A spot aims where its carrier faces, as UZDoom's UpdateLocation turns it, at its own pitch where A_AttachLight set one.
		const double pitch = light->spotPitchSet ? double(light->spotPitch) : ANGLE2DBL(int(carrier->pitch));
		zx::dynlights::ComputeSpotDirection(ANGLE2DBL(carrier->angle), pitch, r.spotDirection);
		r.spotCosInner = float(std::cos(light->spotInner * (3.14159265358979323846 / 180.0)));
		r.spotCosOuter = float(std::cos(light->spotOuter * (3.14159265358979323846 / 180.0)));
	}
}

// [Doruk-Aksoy] Every light's record in thinker order, taken across a pool, each lane writing only its own records, as the actor fill does.
void TakeLights(std::vector<ADynamicLight *> &live, std::vector<LightRecord> &out, zx::jobs::JobPool &pool, bool findTargets)
{
	live.clear();
	TThinkerIterator<ADynamicLight> it(STAT_DLIGHT);
	for (ADynamicLight *light; (light = it.Next()) != NULL; ) live.push_back(light);
	// [Doruk-Aksoy] Each record keeps the place it had last fill, which its links are checked against.
	out.resize(live.size());
	auto take = [&live, &out, findTargets](int lo, int hi, int) { for (int i = lo; i < hi; i++) TakeLight(live[i], out[i], findTargets); };
	pool.ParallelChunks((int)live.size(), kLightChunk, take);
}

} // namespace

const LightRecord *Lights(int &count)
{
	count = (int)g_lights.size();
	return g_lights.empty() ? NULL : &g_lights[0];
}

const int *SubsectorLights(int subsector, int &count)
{
	count = subsector >= 0 && subsector < (int)g_subCount.size() ? g_subCount[subsector] : 0;
	return count > 0 ? &g_subLights[g_subFirst[subsector]] : NULL;
}

void InitLights()
{
	g_lights.clear();
	g_preLights.clear();
	g_subFirst.clear();
	g_subCount.clear();
	g_subLights.clear();
}

void ScanLights()
{
	ListSubsectorLights(g_scanFirst, g_scanCount, g_scanLights);
}

bool LightListsMissed()
{
	static std::vector<int> first, count, out;
	ListSubsectorLights(first, count, out);
	return first != g_scanFirst || count != g_scanCount || out != g_scanLights;
}

void PreTakeLights()
{
	ZX_ZONE("copy/light_pretake");
	static std::vector<ADynamicLight *> live;
	TakeLights(live, g_preLights, ScanPool(), false);
}

int PreTakenLightsMissed(const char *&why)
{
	static std::vector<ADynamicLight *> live;
	static std::vector<LightRecord> fresh;
	// [Doruk-Aksoy] Emptied first, so every fresh record collects its links itself.
	fresh.clear();
	TakeLights(live, fresh, zx::jobs::Pool(), true);
	why = "count";
	if (fresh.size() != g_lights.size()) return 1;
	why = NULL;
	int missed = 0;
	for (size_t i = 0; i < fresh.size(); i++)
	{
		const char *const part = ComputeLightRecordDiffers(g_lights[i], fresh[i]);
		if (part != NULL && missed++ == 0) why = part;
	}
	return missed;
}

void FillLights(bool listed, bool preTaken)
{
	ZX_ZONE("copy/light_fill");   // [rc4l] the light records and subsector light lists taken
	if (preTaken)
	{
		ZX_ZONE("copy/light_pretake_swap");
		g_lights.swap(g_preLights);
		// [Doruk-Aksoy] Each target's record found now, which the actor fill before this one just told its actor.
		auto find = [](int lo, int hi, int) { for (int i = lo; i < hi; i++) g_lights[i].targetRecord = IndexOf(RecordOf(static_cast<const AActor *>(g_lights[i].target))); };
		zx::jobs::Pool().ParallelChunks((int)g_lights.size(), kLightChunk, find);
	}
	else
	{
		ZX_ZONE("copy/light_records");
		static std::vector<ADynamicLight *> live;
		TakeLights(live, g_lights, zx::jobs::Pool(), true);
	}
	// [rc4l] The lists the tic's end made when no light came or went since, which on Sunder MAP16 spared walking every subsector in the handoff.
	if (listed && (int)g_scanFirst.size() == numsubsectors)
	{
		g_subFirst.swap(g_scanFirst);
		g_subCount.swap(g_scanCount);
		g_subLights.swap(g_scanLights);
	}
	else
	{
		ZX_ZONE("copy/light_lists");
		ListSubsectorLights(g_subFirst, g_subCount, g_subLights);
	}
	ZX_COUNT("copy/lights", "lights", g_lights.size());
}

}} // namespace zx::gamecopy
