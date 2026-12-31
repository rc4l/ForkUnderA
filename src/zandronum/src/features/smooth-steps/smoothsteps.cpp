// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/smooth-steps/smoothsteps.h"

#include <cstdint>

#include "actor.h"
#include "c_cvars.h"
#include "g_level.h"
#include "info.h"
#include "features/chase-trim/chasetrim.h"
#include "features/net-session/netrole.h"
#include "features/smart-chase/computation/follow_compute.h"
#include "features/smooth-steps/computation/stepglide_compute.h"

// [Doruk-Aksoy] Draws each monster's step over the tics to its next one, where it slides over one tic and stands for the rest.
// [Doruk-Aksoy] 0 draws no monster so, 1 those with +FUA_SMOOTHSTEPS, 2 all but +FUA_NOSMOOTHSTEPS.
CVAR(Int, cl_fua_smoothsteps, 1, CVAR_GLOBALCONFIG | CVAR_ARCHIVE)
EXTERN_CVAR(Bool, nomonsterinterpolation)

namespace zx { namespace smoothsteps {

namespace {

// [Doruk-Aksoy] The tic the last glide was made in: once it is over the copy reads no actor's FuaStep, a cold field.
int g_lastGlide = -1000;

// [Doruk-Aksoy] Who is drawn so goes by the rule sv_fua_smartchase has for who follows maps, and a walker of A_fua_Chase needs no flag.
bool Glides(const AActor *actor)
{
	return zx::smartchase::ComputeFollows(cl_fua_smoothsteps, (actor->fua_flags & FUAF_SMOOTHSTEPS) != 0 || actor->FuaCourse.awake, (actor->fua_flags & FUAF_NOSMOOTHSTEPS) != 0);
}

} // namespace

int TicsAhead(const AActor *actor)
{
	int tics = actor->tics;
	const FState *state = actor->state;
	for (int k = 0; tics == 0 && state != NULL && k < 8; k++)
	{
		state = state->GetNextState();
		tics = state != NULL ? state->GetTics() : 0;
	}
	return tics;
}

TurnWatch::TurnWatch(AActor *actor) : actor(actor), from(actor->angle)
{
}

TurnWatch::~TurnWatch()
{
	if (actor->angle == from || !(actor->flags3 & MF3_ISMONSTER) || nomonsterinterpolation || zx::net::IsServer() || !Glides(actor))
		return;
	actor->FuaTurn = ComputeTurnGlide(actor->FuaTurn, actor->PrevAngle, from, actor->angle, level.maptime, TicsAhead(actor));
	g_lastGlide = level.maptime;
}

void Stepped(AActor *actor, fixed_t fromX, fixed_t fromY, fixed_t fromZ)
{
	if (nomonsterinterpolation || zx::net::IsServer() || !Glides(actor))
		return;
	const int64_t ticStart[3] = { actor->PrevX.Raw(), actor->PrevY.Raw(), actor->PrevZ.Raw() };
	const int64_t from[3] = { fromX.Raw(), fromY.Raw(), fromZ.Raw() };
	const int64_t to[3] = { actor->x.Raw(), actor->y.Raw(), actor->z.Raw() };
	actor->FuaStep = ComputeStepGlide(actor->FuaStep, ticStart, from, to, level.maptime, ComputeGlideTics(TicsAhead(actor), zx::chasetrim::StepScale()));
	g_lastGlide = level.maptime;
}

void Follow(AActor *actor, const AActor *reference)
{
	actor->FuaStep = reference->FuaStep;
}

void Forget(AActor *actor)
{
	actor->FuaStep.tics = 0;
	actor->FuaTurn.tics = 0;
}

void Place(const AActor &live, fixed_t &x, fixed_t &y, fixed_t &z, fixed_t &prevX, fixed_t &prevY, fixed_t &prevZ)
{
	GlideOffset begin, end;
	// [Doruk-Aksoy] The copy is taken once the ticker has moved the map's time on.
	const int tic = level.maptime - 1;
	if (uint32_t(tic - g_lastGlide) >= uint32_t(kMostGlideTics))
		return;
	if (cl_fua_smoothsteps <= 0 || live.FuaStep.tics == 0 || !ComputeGlideOffsets(live.FuaStep, tic, begin, end))
		return;
	const bool first = tic == live.FuaStep.start;
	prevX = (first ? live.x : live.PrevX) + fixed_t::FromRaw(begin.x);
	prevY = (first ? live.y : live.PrevY) + fixed_t::FromRaw(begin.y);
	prevZ = (first ? live.z : live.PrevZ) + fixed_t::FromRaw(begin.z);
	x += fixed_t::FromRaw(end.x);
	y += fixed_t::FromRaw(end.y);
	z += fixed_t::FromRaw(end.z);
}

bool PlaceTurn(const AActor &live, uint32_t &angle, uint32_t &prevAngle)
{
	const int tic = level.maptime - 1;
	int32_t begin, end;
	if (uint32_t(tic - g_lastGlide) >= uint32_t(kMostGlideTics) || cl_fua_smoothsteps <= 0 || live.FuaTurn.tics == 0 || !ComputeTurnOffsets(live.FuaTurn, tic, begin, end))
		return false;
	prevAngle = (tic == live.FuaTurn.start ? live.angle : live.PrevAngle) + (uint32_t)begin;
	angle += (uint32_t)end;
	return true;
}

}} // namespace zx::smoothsteps
