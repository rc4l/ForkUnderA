// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] A model lit per pixel as uzdoom@62afe5f0 lights one: who is, which lights reach it, and the words its piece and each light carry for the shader to tell.
#ifndef ZX_MODELLIGHT_COMPUTE_H
#define ZX_MODELLIGHT_COMPUTE_H

#include <vector>

namespace zx { namespace levelmesh {

// [Doruk-Aksoy] uzdoom@62afe5f0 hw_sprites.cpp PutSprite: a model is lit per pixel unless it is a voxel, its MODELDEF says NoPerPixelLighting, it is drawn as a shadow, sprites take no dynamic light (r_light_sprites), it is fullbright or it is NODYNAMICLIGHTING; `enabled` is fua_mesh_modellights.
bool ComputeModelPerPixelLight(bool enabled, bool voxel, bool noPerPixelLighting, bool shadow, bool spritesTakeDynamicLight, bool fullbright, bool noDynamicLighting);

// [Doruk-Aksoy] UZDoom's gl_model_light_optimization_radius default: a model this wide or narrower takes only its own section's lights.
const float kModelLightOptimizationRadius = 16.f;

// [Doruk-Aksoy] AActor::RenderRadius, the larger of an actor's radius and its RenderRadius.
float ComputeActorRenderRadius(float radius, float renderRadius);

// [Doruk-Aksoy] hw_GetDynModelLight's choice as the light link a per-pixel model is lit through, plus one: its subsector's (lights linked there alone, as UZDoom's section dlist) when its render radius is within kModelLightOptimizationRadius, else 0 for a wide model, which takes a light list (ComputeWideModelLights).
int ComputeModelLightLink(float renderRadius, int subsector);

// [Doruk-Aksoy] Whether an actor takes a wide model's light list: a visible model wider than kModelLightOptimizationRadius that takes dynamic light.
bool ComputeWantsModelLightList(bool visible, bool hasModel, float renderRadius, bool noDynamicLighting);

// [Doruk-Aksoy] What a piece's actor light words (ScenePieceData's actorR, G, B and cpuLight) hold: a per-pixel model surface drawn from resident geometry its actor's index plus one, then its light list's first word and count and 3 where a wide model has one (listFirst 0 or more), else its light link plus one, 0 and 2; anything else the CPU's light and 1, or 0 for the shader's per-surface loop.
void ComputeActorLightWords(bool perPixel, bool gpuSurface, int actorIndex, int lightLink, int listFirst, int listCount, const float cpuLight[3], bool usesCpuLight, float out[4]);

// [Doruk-Aksoy] A light's GLDEFS actor flags as the light buffer carries them: 1 dontlightself, 2 dontlightothers, 4 dontlightactors.
int ComputeLightActorFlags(bool dontLightSelf, bool dontLightOthers, bool dontLightActors);

// [Doruk-Aksoy] The scene shader's fuaModelTakes without its link test: whether a light of these flags, carried by actor index plus one `carrier` (0 for none), lights the per-pixel model of actor index plus one `actor`, as ShouldLightActor decides.
bool ComputeModelTakesLight(int flags, int carrier, int actor);

// [Doruk-Aksoy] A BSP node as ComputeWalkCircle reads it: each child's bounding box (Doom's top, bottom, left, right) and the child, a node's index or -1 less a subsector's.
struct WalkNode
{
	float bbox[2][4];
	int child[2];
};

// [Doruk-Aksoy] uzdoom@62afe5f0 models.h CheckBBoxCircle: whether a circle at (x, y) may touch a box, its centre's squared distance against the circle's squared radius plus the box's half-diagonal squared, a sum rather than the square of one, as UZDoom has it.
bool ComputeBBoxCircle(const float bbox[4], float x, float y, float radiusSquared);

// [Doruk-Aksoy] uzdoom@62afe5f0 BSPNodeWalkCircle from node `n`: the front child walked when its box may touch the circle, then on into the back one, each subsector reached visited.
template <class Visit> void ComputeWalkCircleFrom(const WalkNode *nodes, int n, float x, float y, float radiusSquared, Visit &visit)
{
	for (;;)
	{
		const WalkNode &node = nodes[n];
		if (ComputeBBoxCircle(node.bbox[0], x, y, radiusSquared))
		{
			if (node.child[0] >= 0) ComputeWalkCircleFrom(nodes, node.child[0], x, y, radiusSquared, visit);
			else visit(-1 - node.child[0]);
		}
		if (!ComputeBBoxCircle(node.bbox[1], x, y, radiusSquared)) return;
		if (node.child[1] < 0)
		{
			visit(-1 - node.child[1]);
			return;
		}
		n = node.child[1];
	}
}

// [Doruk-Aksoy] uzdoom@62afe5f0 BSPWalkCircle: every subsector a circle may touch, from the root (the last node), or subsector 0 alone for a map with no nodes.
template <class Visit> void ComputeWalkCircle(const WalkNode *nodes, int count, float x, float y, float radiusSquared, Visit visit)
{
	if (count <= 0) visit(0);
	else ComputeWalkCircleFrom(nodes, count - 1, x, y, radiusSquared, visit);
}

// [Doruk-Aksoy] A light as a wide model's list reads it: map position, radius as drawn, actor flags (ComputeLightActorFlags), carrier's record index plus one (0 for none), and its place in the light buffer (-1 when it is not drawn).
struct ListLight
{
	float x, y, z, radius;
	int flags, carrier, slot;
};

// [Doruk-Aksoy] A wide model's actor: its middle in map space, its render radius and its record index.
struct ListActor
{
	float x, y, z, radius;
	int record;
};

// [Doruk-Aksoy] uzdoom@62afe5f0 hw_GetDynModelLight's wide-model gather: each light linked in a subsector the actor's circle walks (lightsIn(subsector, count) gives them), looked at once (stamp marked `mark`), kept when it is drawn, lights the actor (ComputeModelTakesLight) and its sphere touches the actor's, its buffer place appended to out.
template <class LightsIn>
void ComputeWideModelLights(const WalkNode *nodes, int nodeCount, const ListActor &a, const ListLight *lights, int lightCount, LightsIn lightsIn,
	unsigned *stamp, unsigned mark, std::vector<int> &out)
{
	ComputeWalkCircle(nodes, nodeCount, a.x, a.y, a.radius * a.radius, [&](int subsector) {
		int n = 0;
		const int *linked = lightsIn(subsector, n);
		for (int k = 0; k < n; k++)
		{
			const int li = linked[k];
			if (li < 0 || li >= lightCount || stamp[li] == mark) continue;
			stamp[li] = mark;
			const ListLight &l = lights[li];
			if (l.slot < 0 || !ComputeModelTakesLight(l.flags, l.carrier, a.record + 1)) continue;
			const float dx = l.x - a.x, dy = l.y - a.y, dz = l.z - a.z, r = l.radius + a.radius;
			if (dx * dx + dy * dy + dz * dz < r * r) out.push_back(l.slot);
		}
	});
}

}} // namespace zx::levelmesh

#endif
