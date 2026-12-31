// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] A model's pose and frame blend read from the actor and its MODELDEF, shared by gl_RenderModel and the backend's derived models.

#ifndef ZX_MODELBUILD_H
#define ZX_MODELBUILD_H

#include <cstdint>
#include <vector>

namespace zx { namespace gamecopy { struct ActorRecord; } }
namespace zx { namespace levelmesh { struct MeshVertex; } }
namespace zx { namespace changemodel { struct ModelOverride; } }
struct PClass;
struct FState;
struct FSpriteModelFrame;

struct FModelSurface;
struct FModelGeometry;

namespace zx { namespace sprites {

struct ModelPose;

// [Doruk-Aksoy] The angles (BAM) and scale an actor's model shows this frame, blended under its interpolation flags (features/decorate-uzdoom/spritelook).
struct ShownTurn
{
	uint32_t yaw, pitch, roll;
	float scaleX, scaleY;
};

// [rc4l] What gl_RenderModel turns into the model's matrix, for an actor standing at (x, y, z) after interpolation and bob.
void ModelPoseFor(const zx::gamecopy::ActorRecord &actor, const FSpriteModelFrame *smf, float x, float y, float z, const ShownTurn &shown, ModelPose &pose);

// [rc4l] The frame a model blends toward and how far, as gl_RenderFrameModels finds them; NULL when it does not blend.
// [Doruk-Aksoy] models is what A_ChangeModel changed of the actor's (features/change-model), NULL for none.
const FSpriteModelFrame *NextModelFrame(const FSpriteModelFrame *smf, const FState *curState, int curTics, const PClass *ti, const zx::changemodel::ModelOverride *models, double &inter);

// [rc4l] Model slot `i` of frame `smf` as GL draws it: its surfaces toward `smfNext` where their frames differ, in place of what `surfs` held, and in `blend` how far between.
void ModelSlotSurfaces(const FSpriteModelFrame *smf, int i, const FSpriteModelFrame *smfNext, double inter, std::vector<FModelSurface> &surfs, float &blend);

// [rc4l] Every surface of a model's frame into the model capture already begun, blended toward the next frame: gl_RenderFrameModels without GL.
void CaptureModelFrames(const FSpriteModelFrame *smf, const FState *curState, int curTics, const PClass *ti, const zx::changemodel::ModelOverride *models, int translation);

// [Doruk-Aksoy] A surface ResolveModelFrames resolved: its material and translation, and its corners in the caller's list, none for one whose corners were refused.
// [Doruk-Aksoy] A surface the GPU draws (gpuGeometry set) has `count` corners and none in the list, only its span.
struct ResolvedModelSurface
{
	const void *material;
	int translation;
	unsigned first, count;
	const FModelGeometry *gpuGeometry;
	unsigned base1, base2, firstIndex;
	float inter;
};

// [Doruk-Aksoy] CaptureModelFrames without the capture, so a lane may run it: each surface's corners under modelToWorld appended to verts and listed in surfaces; false, with neither grown, when a slot's geometry or a skin's material is not made yet, which only the main thread may do.
// [Doruk-Aksoy] A surface the GPU may draw (levelmesh::GpuModelWanted, for a `flatSurface` look or not) is listed with its span instead of corners.
bool ResolveModelFrames(const FSpriteModelFrame *smf, const FState *curState, int curTics, const PClass *ti, const zx::changemodel::ModelOverride *models, int translation, const float *modelToWorld,
	std::vector<ResolvedModelSurface> &surfaces, std::vector<zx::levelmesh::MeshVertex> &verts, bool flatSurface = false);

}} // namespace zx::sprites

#endif // ZX_MODELBUILD_H
