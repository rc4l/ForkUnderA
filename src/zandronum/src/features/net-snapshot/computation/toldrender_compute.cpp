// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: toldrender_compute.cpp
//
// Description: A mirror's told render fields. See toldrender_compute.h.
//
//-----------------------------------------------------------------------------

#include "toldrender_compute.h"
#include <math.h>

unsigned int zx::netsnapshot::ComputeToldRender(bool bFresh, DWORD lastWord, DWORD word,
	WORD lastExact, WORD exact)
{
	if (bFresh)
		return SNAP_TOLD_RENDER;
	const DWORD moved = lastWord ^ word;
	unsigned int told = 0;
	if ((moved & (SNAP_RS_TRANS_MASK | (SNAP_RS_TRANSTYPE_MASK << SNAP_RS_TRANSTYPE_SHIFT))) != 0)
		told |= SNAP_TOLD_TRANSLATION;
	if ((moved & (SNAP_RS_STYLE_MASK << SNAP_RS_STYLE_SHIFT)) != 0)
		told |= SNAP_TOLD_STYLE;
	if (((moved & (SNAP_RS_ALPHA_MASK << SNAP_RS_ALPHA_SHIFT)) != 0) || (lastExact != exact))
		told |= SNAP_TOLD_ALPHA;
	return told;
}

unsigned int zx::netsnapshot::ComputeOwnLooksLeft(unsigned int own, const SnapLooksTold& was,
	const SnapLooksTold& now)
{
	const unsigned int told = ComputeToldRender(false, was.word, now.word, was.exact, now.exact);
	unsigned int moved = 0;
	moved |= ((told & SNAP_TOLD_TRANSLATION) != 0) ? SNAP_OWN_TRANSLATION : 0;
	moved |= ((told & SNAP_TOLD_STYLE) != 0) ? SNAP_OWN_STYLE : 0;
	moved |= ((told & SNAP_TOLD_ALPHA) != 0) ? SNAP_OWN_ALPHA : 0;
	moved |= (was.scaleX != now.scaleX) ? SNAP_OWN_SCALEX : 0;
	moved |= (was.scaleY != now.scaleY) ? SNAP_OWN_SCALEY : 0;
	moved |= (was.stencil != now.stencil) ? SNAP_OWN_STENCIL : 0;
	return own & ~moved;
}

unsigned int zx::netsnapshot::ComputeOwnPoseLeft(unsigned int own, const SnapPoseTold& was, const SnapPoseTold& now)
{
	for (int k = 0; k < 3; ++k)
	{
		if (was.at[k] != now.at[k])
			own &= ~(SNAP_OWN_X << k);
	}
	if (was.angle != now.angle)
		own &= ~SNAP_OWN_ANGLE;
	return (was.pitch != now.pitch) ? (own & ~SNAP_OWN_PITCH) : own;
}

bool zx::netsnapshot::ComputeToldAlphaPaid(bool bOwed, bool bBlend, bool bTicHoldsTold)
{
	if (bOwed == false)
		return false;
	return (bBlend == false) || bTicHoldsTold;
}

void zx::netsnapshot::ComputeLooksTell(SnapToldLooks& r, const SnapToldLook& told)
{
	unsigned int k = r.count;
	while ((k > 0) && (r.e[k - 1].tic > told.tic))
		--k;
	if ((k > 0) && (r.e[k - 1].tic == told.tic))
	{
		SnapToldLook& at = r.e[k - 1];
		if ((told.mask & SNAP_LOOK_ANGLE) != 0)
			at.angle = told.angle;
		if ((told.mask & SNAP_LOOK_PITCH) != 0)
			at.pitch = told.pitch;
		if ((told.mask & SNAP_LOOK_ALPHA) != 0)
			at.alpha = told.alpha;
		if ((told.mask & SNAP_LOOK_ROLL) != 0)
			at.roll = told.roll;
		if ((told.mask & SNAP_LOOK_SCALE) != 0)
		{
			at.scaleX = told.scaleX;
			at.scaleY = told.scaleY;
		}
		at.mask |= told.mask;
		return;
	}
	if (r.count == SNAP_LOOKS_RING)
	{
		if (k == 0)
			return;
		for (unsigned int j = 1; j < k; ++j)
			r.e[j - 1] = r.e[j];
		r.e[k - 1] = told;
		return;
	}
	for (unsigned int j = r.count; j > k; --j)
		r.e[j] = r.e[j - 1];
	r.e[k] = told;
	++r.count;
}

int zx::netsnapshot::ComputeLooksPick(const SnapToldLooks& r, int tic, unsigned int field)
{
	for (unsigned int k = r.count; k > 0; --k)
	{
		if ((r.e[k - 1].tic <= tic) && ((r.e[k - 1].mask & field) != 0))
			return (int)(k - 1);
	}
	return -1;
}

int zx::netsnapshot::ComputeLooksTic(int shownTic, bool bShown, int ticsSince, bool bModel,
	double modelTic, double spreadTics, int newestTic)
{
	const int lo = newestTic - (int)(SNAP_LOOKS_RING - 1);
	// [Kaori-Chani] Behind the model's tic by one and its spread's lag, or with no trusted model
	// behind the newest record's by a lag mid-way in the band.
	const double target = bModel ? (modelTic - 1.0 - (SNAP_LOOKS_SPREADS * spreadTics))
		: ((double)newestTic - SNAP_LOOKS_UNTRUSTED_LAG);
	int at = (int)floor(target);
	// [Kaori-Chani] On by the client tics since while that stays in the band, so a frame of several
	// tics, the fit's wobble or a late record neither holds nor doubles one; past it, a hold or a
	// catch-up to the target.
	const int step = shownTic + ((ticsSince > 1) ? ticsSince : 1);
	if (bShown && ((double)step <= target + SNAP_LOOKS_AHEAD)
		&& ((double)step >= target - SNAP_LOOKS_BEHIND))
		at = step;
	at = (at > newestTic) ? newestTic : ((at < lo) ? lo : at);
	return (bShown && (at < shownTic)) ? shownTic : at;
}
