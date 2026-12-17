// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] An over-texture fua_Material's pair built behind the frames: what an actor draws until its pair is ready, which actors' looks are kept, and how many workers build pairs.

#ifndef ZX_HWRENDER_PAIRHOLD_COMPUTE_H
#define ZX_HWRENDER_PAIRHOLD_COMPUTE_H

#include <cstdint>
#include <set>
#include <utility>
#include <vector>

namespace zx { namespace hwrender {

// [Doruk-Aksoy] An actor with no look kept for a texture shader yet.
const int kNoHeldShader = -2;

// [Doruk-Aksoy] The shader an actor of fua_Material `material` draws: `wanted` once ready, else the look it last drew over this texture (`held`, of `heldMaterial`) if that is the same material or reads no actor row (whose values are the new one's now), else the texture's `own` shader, as it drew before it took the material.
int ComputeHeldActorShader(int wanted, bool wantedReady, int held, int heldMaterial, bool heldReadsRow, int material, int own);

// [Doruk-Aksoy] The key an actor's kept look is filed under: its render id with the texture shader it draws over (-1 for none).
uint64_t ComputeHeldKey(unsigned int actorId, int textureShader);

// [Doruk-Aksoy] Whether a look kept at frame `stamp` is let go of at frame `now`: unseen for `span` frames, as its actor is gone or draws another texture.
bool ComputeHeldStale(unsigned int stamp, unsigned int now, unsigned int span);

// [Doruk-Aksoy] Workers building pairs behind the frames on `hardware` threads: a quarter of them, from 1 to 4, so play keeps the rest.
int ComputePairWorkers(int hardware);

// [Doruk-Aksoy] The ms a frame spends at most starting pair builds and taking their programs in (0.05 ms a take on Vulkan, 1.3 on GL, 2.4 a start on Direct3D), so a hundred pairs seen at once spread over frames.
const double kPairStepBudgetMs = 2.0;

// [Doruk-Aksoy] Whether one more start or take fits after `spentMs` of the frame's budget: the first always does, so the builds go on however slow each is.
bool ComputeWithinPairBudget(double spentMs);

// [Doruk-Aksoy] The pairs to build ahead of their first draw, as (texture shader, material shader): each of `bases` with each of `materials`, none past a -1.
std::vector<std::pair<int, int>> ComputePairAsks(const std::set<int> &bases, const std::vector<int> &materials);

}} // namespace zx::hwrender

#endif // ZX_HWRENDER_PAIRHOLD_COMPUTE_H
