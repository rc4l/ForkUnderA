// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/sprites/modelbuild.h"
#include "features/gamecopy/level.h"   // [rc4l] the level as the render copy holds it

#include "features/sprites/computation/modelpose_compute.h"
#include "features/frame/computation/frameclock_compute.h"   // [Doruk-Aksoy] ComputeFrameClock
#include "features/levelmesh/modelmesh.h"      // [rc4l] CaptureModelSurface
#include "features/levelmesh/computation/modelsurface_compute.h"   // [Doruk-Aksoy] ComputeModelSurfaceCorners
#include "features/models/modelgeometry.h"   // [Doruk-Aksoy] FModelGeometry
#include "features/materials/materials.h"

#include "c_console.h"
#include "c_cvars.h"
#include "doomstat.h"
#include "g_level.h"
#include "i_system.h"
#include "r_utility.h"
#include "features/gamecopy/actors.h"   // [rc4l] ActorRecord
#include "info.h"
#include <cstddef>   // [Doruk-Aksoy] size_t
#include <vector>

// [rc4l] GL's model data and settings the derivation still reads, until model data leaves gl/ (P5).
#include "features/models/models.h"   // [rc4l] gl_FindModelFrame and the models
#include "features/change-model/changemodel.h"   // [Doruk-Aksoy] FindFrame, a frame under A_ChangeModel
#include "features/rendersettings/rendersettings.h"   // [rc4l] the render settings it reads

EXTERN_CVAR(Bool, r_interpolate_model_frames)
EXTERN_CVAR(Int, fua_debug_frameclock)
EXTERN_CVAR(Int, fua_debug_ticfrac)

namespace zx { namespace sprites {

void ModelPoseFor(const zx::gamecopy::ActorRecord &a, const FSpriteModelFrame *smf, float x, float y, float z, const ShownTurn &shown, ModelPose &p)
{
	const zx::gamecopy::ActorRecord *actor = &a;
	const float angle = ANGLE2FLOAT(shown.yaw);
	float pitch = 0, roll = 0;
	if (smf->flags & MDL_PITCHFROMMOMENTUM)
		pitch = ComputeMomentumPitch(static_cast<double>(actor->velx), static_cast<double>(actor->vely), static_cast<double>(actor->velz), angle);
	// [rc4l] With both flags the actor's pitch adds to the momentum's.
	if (smf->flags & MDL_INHERITACTORPITCH) pitch += ComputeInheritedDegrees((int32_t)shown.pitch);
	if (smf->flags & MDL_USEACTORPITCH) pitch -= ComputeInheritedDegrees((int32_t)shown.pitch);
	if (smf->flags & MDL_INHERITACTORROLL) roll += ComputeInheritedDegrees((long long)shown.roll);

	// [rc4l] Model space is GL's (x, up, y).
	p.position[0] = x; p.position[1] = z; p.position[2] = y;
	// [Doruk-Aksoy] uzdoom@dfed6ac1fb: [Nash] its SpriteRotation turns its model too.
	p.yaw = ((smf->flags & MDL_ALIGNANGLE) ? -ANGLE2FLOAT(R_PointToAngle(actor->x, actor->y)) : -angle) - ANGLE2FLOAT(actor->spriteRotation);
	if (smf->flags & MDL_ALIGNPITCH)
		p.pitch = ComputeAlignPitch(FIXED2FLOAT(actor->z - viewz), FIXED2FLOAT(R_PointToDist2(actor->x - viewx, actor->y - viewy)));
	else p.pitch = pitch;
	p.roll = (smf->flags & MDL_ROLLAGAINSTANGLE)
		? ComputeRollAgainstAngle(ANGLE2FLOAT(R_PointToAngle(actor->x, actor->y)), angle, actor->z > viewz) : -roll;

	p.rotating = (smf->flags & MDL_ROTATING) != 0;
	// [Doruk-Aksoy] On the frame clock, so a capture that pins it (fua_debug_frameclock) holds a ROTATING model still as it holds warps and fuzz.
	p.spin = p.rotating ? ComputeModelSpin(smf->rotationSpeed, (float)zx::frame::ComputeFrameClock(fua_debug_frameclock, I_MSTime()) * (float)TICRATE / 1000.0f) : 0.f;
	p.spinCenter[0] = smf->rotationCenterX; p.spinCenter[1] = smf->rotationCenterY; p.spinCenter[2] = smf->rotationCenterZ;
	p.spinAxis[0] = smf->xrotate; p.spinAxis[1] = smf->yrotate; p.spinAxis[2] = smf->zrotate;

	// [rc4l] A sprite's y scale is its height, so the model's up takes the actor's scaleY and both flat axes its scaleX.
	p.scale[0] = shown.scaleX * smf->xscale;
	p.scale[1] = shown.scaleY * smf->zscale;
	p.scale[2] = shown.scaleX * smf->yscale;
	p.offset[0] = smf->xoffset / smf->xscale;
	p.offset[1] = smf->zoffset / smf->zscale;
	p.offset[2] = smf->yoffset / smf->yscale;
	p.yawOffset = -ANGLE2FLOAT(smf->angleoffset);
	p.pitchOffset = smf->pitchoffset;
	p.rollOffset = -smf->rolloffset;
	// [rc4l] Voxels carry the pixel stretch in their aspect factor; every other model has it taken out.
	p.stretch = (smf->models[0] != NULL ? smf->models[0]->getAspectFactor() : 1.f) / glset.pixelstretch;
	// [MGOOOOOO] features/reverse-gravity: a reversed actor's model hangs from its top.
	p.halfTurn = actor->halfTurned;
	p.halfTurnPivot = FIXED2FLOAT(actor->height) / 2.f;
}

const FSpriteModelFrame *NextModelFrame(const FSpriteModelFrame *smf, const FState *curState, int curTics, const PClass *ti, const zx::changemodel::ModelOverride *models, double &inter)
{
	inter = 0.;
	if (!r_interpolate_model_frames || (smf->flags & MDL_NOINTERPOLATION)) return NULL;
	FState *nextState = curState->GetNextState();
	if (curState == nextState || !nextState) return NULL;
	// [rc4l] [BB]/[JM] Tic fractions blend past 35 fps, but not while the tic counter is frozen.
	// [Doruk-Aksoy] The frame's own fraction, as UZDoom takes it, not the clock's, which a paused frame read anew each draw.
	const bool still = paused || ConsoleState != c_up || menuactive == MENU_On || (zx::gamecopy::Level().flags2 & LEVEL2_FROZEN);
	const float ticFraction = ComputeModelTicFraction(FIXED2FLOAT(r_TicFrac), still, fua_debug_ticfrac >= 0);
	// [rc4l] [BB] Most Doom monsters show a frame twice in a row in their see state.
	bool before = false, after = false;
	if (smf->flags & MDL_INTERPOLATEDOUBLEDFRAMES)
	{
		const FState *prevState = curState - 1;
		before = ti->ActorInfo->OwnsState(prevState) && curState->sprite == prevState->sprite && curState->Frame == prevState->Frame;
		after = curState->sprite == nextState->sprite && curState->Frame == nextState->Frame;
	}
	inter = ComputeModelInter(curState->Tics, curTics, ticFraction, before, after);
	if (inter == 0.0) return NULL;
	if (after) nextState = nextState->GetNextState();
	return zx::changemodel::FindFrame(models, ti, nextState->sprite, nextState->GetFrame(), false);
}

// [Doruk-Aksoy] Each lane's own list, kept between models so a frame allocates nothing once it has grown.
static thread_local std::vector<FModelSurface> t_slotSurfaces;

void ModelSlotSurfaces(const FSpriteModelFrame *smf, int i, const FSpriteModelFrame *smfNext, double inter, std::vector<FModelSurface> &surfs, float &blend)
{
	surfs.clear();
	FModel *mdl = smf->models[i];
	const bool differ = smfNext != NULL && smf->modelframes[i] != smfNext->modelframes[i];
	blend = ComputeModelSlotBlend(differ, mdl->Interpolates(), inter);
	mdl->FrameSurfaces(smf, i, smf->skins[i], smf->modelframes[i], differ ? smfNext->modelframes[i] : smf->modelframes[i], surfs);
}

void CaptureModelFrames(const FSpriteModelFrame *smf, const FState *curState, int curTics, const PClass *ti, const zx::changemodel::ModelOverride *models, int translation)
{
	double inter = 0.;
	const FSpriteModelFrame *smfNext = NextModelFrame(smf, curState, curTics, ti, models, inter);
	for (int i = 0; i < MAX_MODELS_PER_FRAME; i++)
	{
		FModel *mdl = smf->models[i];
		if (mdl == NULL) continue;
		mdl->BuildGeometry();
		float blend;
		ModelSlotSurfaces(smf, i, smfNext, inter, t_slotSurfaces, blend);
		for (const FModelSurface &surf : t_slotSurfaces)
			zx::levelmesh::CaptureModelSurface(&mdl->mGeometry, surf.base1, surf.base2, blend,
				surf.firstIndex, surf.count, zx::materials::MaterialForTexture(surf.skin), translation);
	}
}

// [Doruk-Aksoy] One slot's surfaces into surfaces and verts, false when the slot's geometry or a skin's material is not made yet.
static bool ResolveModelSlot(const FSpriteModelFrame *smf, int i, const FSpriteModelFrame *smfNext, double inter, int translation, const float *modelToWorld,
	std::vector<ResolvedModelSurface> &surfaces, std::vector<zx::levelmesh::MeshVertex> &verts, bool flatSurface)
{
	const FModelGeometry &g = smf->models[i]->mGeometry;
	if (!g.built) return false;
	const bool gpu = zx::levelmesh::GpuModelWanted(&g, flatSurface);
	float blend;
	ModelSlotSurfaces(smf, i, smfNext, inter, t_slotSurfaces, blend);
	const unsigned *idx = g.indexed && g.indices.Size() ? &g.indices[0] : NULL;
	for (const FModelSurface &surf : t_slotSurfaces)
	{
		zx::materials::MaterialRef material = NULL;
		if (!zx::materials::MaterialIfMade(surf.skin, false, material)) return false;
		if (material == NULL) continue;
		ResolvedModelSurface r = { material, translation, (unsigned)verts.size(), surf.count, NULL, 0, 0, 0, 0.f };
		if (gpu)
		{
			r.gpuGeometry = &g;
			r.base1 = surf.base1; r.base2 = surf.base2; r.firstIndex = surf.firstIndex; r.inter = blend;
			surfaces.push_back(r);
			continue;
		}
		verts.resize(verts.size() + r.count);
		const zx::levelmesh::ModelSurfaceSpan span = { surf.base1, surf.base2, blend, surf.firstIndex, surf.count };
		if (!zx::levelmesh::ComputeModelSurfaceCorners(g.verts.Size() ? &g.verts[0].x : NULL, g.verts.Size(), idx, g.indices.Size(), span, modelToWorld,
			r.count ? &verts[r.first].x : NULL))
		{
			verts.resize(r.first);
			r.count = 0;
		}
		surfaces.push_back(r);
	}
	return true;
}

bool ResolveModelFrames(const FSpriteModelFrame *smf, const FState *curState, int curTics, const PClass *ti, const zx::changemodel::ModelOverride *models, int translation, const float *modelToWorld,
	std::vector<ResolvedModelSurface> &surfaces, std::vector<zx::levelmesh::MeshVertex> &verts, bool flatSurface)
{
	const size_t surfacesBefore = surfaces.size(), vertsBefore = verts.size();
	double inter = 0.;
	const FSpriteModelFrame *smfNext = NextModelFrame(smf, curState, curTics, ti, models, inter);
	for (int i = 0; i < MAX_MODELS_PER_FRAME; i++)
	{
		if (smf->models[i] == NULL || ResolveModelSlot(smf, i, smfNext, inter, translation, modelToWorld, surfaces, verts, flatSurface)) continue;
		surfaces.resize(surfacesBefore);
		verts.resize(vertsBefore);
		return false;
	}
	return true;
}

}} // namespace zx::sprites
