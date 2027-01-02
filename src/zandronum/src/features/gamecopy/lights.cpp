// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/gamecopy/lights.h"
#include "features/gamecopy/actors.h"   // [Doruk-Aksoy] a light target's record (RecordOf, IndexOf)
#include "features/gamecopy/computation/serial_compute.h"
#include "features/gamecopy/computation/lightlists_compute.h"
#include "features/gamecopy/computation/lightrecord_compute.h"   // [Doruk-Aksoy] a pre-taken record held to a fresh take
#include "features/gamecopy/computation/changelog_compute.h"   // [Doruk-Aksoy] the subsectors whose light list changed
#include "features/hwrender/computation/lighttouch_compute.h"   // [rc4l] ComputeLightLinksStale
#include "features/dynlights/computation/linkids_compute.h"   // [Doruk-Aksoy] a light's links as ids
#include "features/dynlights/dynlight.h"
#include "features/dynlights/computation/spotlight_compute.h"   // [Doruk-Aksoy] a spot's direction for the renderer
#include "features/dynlights/computation/lightintensity_compute.h"   // [Doruk-Aksoy] a carrier's +LIGHTMULTALPHA
#include "features/jobs/jobs.h"   // [Doruk-Aksoy] the light records taken across the pool
#include "features/gamecopy/scanpool.h"   // [Doruk-Aksoy] the light records taken across the scanning thread's pool as a tic ends
#include "features/portals/linkedgroups.h"   // [Doruk-Aksoy] P_GroupOffset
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
std::vector<std::vector<int>> g_subLights;   // [Doruk-Aksoy] each subsector's lights by slot, in its light list's order, the order GL sums a sprite's light in
std::vector<int> g_lightPlaces;   // [Doruk-Aksoy] each light slot's place in g_lights
ChangeLog g_litNoted;             // [Doruk-Aksoy] the subsectors a light joined or left since the last fill
StagedLists g_litStaged;          // [Doruk-Aksoy] and their lists as the last tic ended, which frames may not read yet

// [Doruk-Aksoy] Lights each pool lane takes at a time.
const int kLightChunk = 64;
// [Doruk-Aksoy] Subsectors each pool lane reads the lights of at a time, when every one is read.
const int kSubsectorChunk = 1024;

// [Doruk-Aksoy] The lights linked to a subsector now, by slot, appended to out.
void ReadSubsectorLights(int s, std::vector<int> &out)
{
	for (FLightNode *node = subsectors[s].lighthead; node != NULL; node = node->nextLight)
		if (node->lightsource != NULL) out.push_back(node->lightsource->rcSlot.at);
}

// [Doruk-Aksoy] A light joined or left the light list of target, which is kept among the changed when it is a subsector of the map.
void NoteLightLinked(const void *target)
{
	const int s = ComputeIndexIn((uintptr_t)target, (uintptr_t)subsectors, sizeof(subsector_t), numsubsectors);
	if (s >= 0) ComputeLogNote(g_litNoted, s);
}
// [Doruk-Aksoy] Installed as the program starts, before any light links.
const bool g_listening = (zx::dynlights::SetLightLinkListener(NoteLightLinked), true);

// [Doruk-Aksoy] Whether the lists that changed are unknown, as after a level's start.
bool LitUnknown() { return g_litNoted.whole || g_litNoted.noted.size() != (size_t)numsubsectors || g_subLights.size() != (size_t)numsubsectors; }

// [Doruk-Aksoy] The kept lists brought up to the live ones: every one read when what changed is unknown, else those a light joined or left, as the tic's end read them where that still holds (listed).
void TakeSubsectorLights(bool listed)
{
	if (LitUnknown())
	{
		g_subLights.resize(numsubsectors);
		auto read = [](int lo, int hi, int) { for (int s = lo; s < hi; s++) { g_subLights[s].clear(); ReadSubsectorLights(s, g_subLights[s]); } };
		zx::jobs::Pool().ParallelChunks(numsubsectors, kSubsectorChunk, read);
		g_litStaged = StagedLists();
		ComputeLogReset(g_litNoted, numsubsectors, false);
		return;
	}
	ZX_COUNT("copy/light_lists_changed", "subsectors", g_litNoted.list.size());
	ComputeStageLists(g_litNoted.list, listed ? g_litStaged.end.size() : 0, g_litStaged, ReadSubsectorLights);
	ComputeTakeStaged(g_litNoted.list, g_litStaged, g_subLights);
	ComputeLogClear(g_litNoted);
}

// [Doruk-Aksoy] The portal group a light's link lies in.
int GroupOfLink(unsigned id)
{
	return (id < unsigned(numsubsectors) ? subsectors[id].sector : sides[id - unsigned(numsubsectors)].sector)->PortalGroup;
}

// [Doruk-Aksoy] A light's record, its links collected again only when a relink changed them or another light took its place, its target's record found only when findTarget.
void TakeLight(ADynamicLight *light, LightRecord &r, bool findTarget)
{
	// [rc4l] A light's id is its actor's, given by the actor fill before this one.
	const zx::hwrender::LightLinkKey kept = { r.id, r.linkGeneration };
	const zx::hwrender::LightLinkKey now = { light->rcSerial, light->rcLinkGeneration };
	// [Doruk-Aksoy] The ids as PieceStackId names surfaces, read from what the last relink linked.
	// [Doruk-Aksoy] One that reaches past a linked portal every time, since where a group sees it can change while its links stay.
	if (kept.light == kNoId || zx::hwrender::ComputeLightLinksStale(kept, now) || !light->rcFar.empty() || !r.farPlaces.empty())
	{
		zx::dynlights::ComputeLinkedIds(light->rcLinked, subsectors, unsigned(numsubsectors), sides, unsigned(numsides), r.links);
		r.farPlaces.clear();
		for (const int group : light->rcFar)
		{
			const fixedvec2 o = P_GroupOffset(light->rcGroup, group);
			r.farPlaces.push_back(zx::dynlights::FarPlace{ group, o.x.Raw(), o.y.Raw(), {} });
		}
		if (!r.farPlaces.empty()) zx::dynlights::ComputeSplitLinks(r.links, r.farPlaces, GroupOfLink);
	}
	r.id = light->rcSerial;
	r.slot = light->rcSlot.at;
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
	count = subsector >= 0 && subsector < (int)g_subLights.size() ? (int)g_subLights[subsector].size() : 0;
	return count > 0 ? &g_subLights[subsector][0] : NULL;
}

int LightSlots() { return (int)g_lightPlaces.size(); }

const LightRecord *LightAt(int slot)
{
	const int place = slot >= 0 && slot < (int)g_lightPlaces.size() ? g_lightPlaces[slot] : -1;
	return place >= 0 ? &g_lights[place] : NULL;
}

void InitLights()
{
	g_lights.clear();
	g_preLights.clear();
	g_lightPlaces.clear();
	g_subLights.clear();
	g_litStaged = StagedLists();
	ComputeLogReset(g_litNoted, 0, true);
}

void ScanLights()
{
	if (!LitUnknown()) ComputeStageLists(g_litNoted.list, 0, g_litStaged, ReadSubsectorLights);
}

int LightListsMissed()
{
	int missed = 0;
	std::vector<int> now;
	for (int s = 0; s < numsubsectors; s++)
	{
		now.clear();
		ReadSubsectorLights(s, now);
		if (now != g_subLights[s]) missed++;
	}
	return missed;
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
	ComputePlacesOfSlots((int)g_lights.size(), [](int i) { return g_lights[i].slot; }, g_lightPlaces);
	{ ZX_ZONE("copy/light_lists"); TakeSubsectorLights(listed); }
	ZX_COUNT("copy/lights", "lights", g_lights.size());
}

}} // namespace zx::gamecopy
