// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/view-fog/viewfog_frame.h"
#include "features/gamecopy/actors.h"
#include "features/gamecopy/level.h"
#include "features/gamecopy/players.h"
#include "features/viewsetup/viewsetup.h"

#include "doomstat.h"
#include "m_fixed.h"
#include "r_utility.h"

namespace zx { namespace viewfog {

namespace {

void PointOf(fixed_t x, fixed_t y, fixed_t z, double out[3])
{
	out[0] = FIXED2DBL(x); out[1] = FIXED2DBL(y); out[2] = FIXED2DBL(z);
}

} // namespace

FrameFog DrawnFrameFog()
{
	FrameFog f;
	const double frac = FIXED2DBL(r_TicFrac);
	const double time = ComputeFogTime(zx::gamecopy::Level().maptime, frac);
	const FogSlot *slot = ComputeDrawnSlot(zx::gamecopy::LevelViewFog(), consoleplayer, time);
	if (slot == NULL) return f;
	f.on = true;
	f.slot = *slot;
	f.look = ComputeFogLookAt(*slot, time);
	f.seconds = time / TICRATE;

	CentreInputs in;
	in.centre = slot->shape.centre;
	in.frac = frac;
	const zx::gamecopy::PlayerRecord *me = zx::gamecopy::Player(consoleplayer);
	const zx::gamecopy::ActorRecord *body = me != NULL ? zx::gamecopy::Record(me->mo) : NULL;
	// [Doruk-Aksoy] The frame's view setup has no eye actor when the view sees its own body (chase cam, death cam).
	in.ownEyes = body != NULL && zx::gamecopy::ViewCamera() == body && zx::viewsetup::CurrentView().viewActor != NULL;
	if (body != NULL)
	{
		in.hasBody = true;
		PointOf(body->PrevX, body->PrevY, body->PrevZ, in.bodyPrev);
		PointOf(body->x, body->y, body->z, in.bodyCur);
		in.eyeHeight = FIXED2DBL(me->viewz - body->z);
	}
	if (const zx::gamecopy::ActorRecord *actor = zx::gamecopy::Record(zx::gamecopy::ViewFogCentreRecord()))
	{
		in.hasActor = true;
		PointOf(actor->PrevX, actor->PrevY, actor->PrevZ, in.actorPrev);
		PointOf(actor->x, actor->y, actor->z, in.actorCur);
		in.actorHeight = FIXED2DBL(actor->height);
	}
	f.fromEye = ComputeFogCentre(in, f.centre);
	return f;
}

}} // namespace zx::viewfog
