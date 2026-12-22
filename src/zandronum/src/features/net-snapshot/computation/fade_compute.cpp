// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

#include "fade_compute.h"

namespace zx { namespace netsnapshot {

SnapFadeKind ComputeFadeKind(bool bPulse, bool bStealth)
{
	if (bPulse)
		return kSnapFadePulse;
	return bStealth ? kSnapFadeStealth : kSnapFadeNone;
}

int ComputeFadeDir(int kind, int visdir)
{
	if (kind == kSnapFadePulse)
		return (visdir > 0) ? 1 : -1;
	return (visdir > 0) ? 1 : ((visdir < 0) ? -1 : 0);
}

// [Kaori-Chani] One tic of the pulse, as Tick runs it, true where it bounced.
static bool fade_PulseStep(int & a, int & d)
{
	if (d > 0)
	{
		a += kSnapFadePulseStep;
		if (a < kSnapFadeOpaque)
			return false;
		a = kSnapFadeOpaque;
		d = -1;
		return true;
	}
	a -= kSnapFadePulseStep;
	if (a > kSnapFadePulseFloor)
		return false;
	a = kSnapFadePulseFloor;
	d = 1;
	return true;
}

void ComputeFadeAt(const SnapFade & f, int elapsed, int floor, int & alpha, int & dir)
{
	// [Kaori-Chani] Inside 0 to opaque, which the server's track holds and a bad wire may not.
	int a = (f.alpha < 0) ? 0 : ((f.alpha > kSnapFadeOpaque) ? kSnapFadeOpaque : f.alpha);
	int d = ComputeFadeDir(f.kind, f.dir);
	int n = (elapsed > 0) ? elapsed : 0;
	if (f.kind == kSnapFadePulse)
	{
		// [Kaori-Chani] To its first bounce, at most 33 tics from inside the range, then by period.
		bool bounced = false;
		while ((n > 0) && (bounced == false))
		{
			bounced = fade_PulseStep(a, d);
			--n;
		}
		for (n %= kSnapFadePulsePeriod; n > 0; --n)
			fade_PulseStep(a, d);
	}
	else if ((f.kind == kSnapFadeStealth) && (d > 0))
	{
		// [Kaori-Chani] Tick clamps once the alpha passes opaque, so its last rise may land on it.
		const int last = (kSnapFadeOpaque - a) / kSnapFadeStealthIn;
		if (n > last)
		{
			a = kSnapFadeOpaque;
			d = 0;
		}
		else
			a += n * kSnapFadeStealthIn;
	}
	else if ((f.kind == kSnapFadeStealth) && (d < 0))
	{
		const int last = (a > floor) ? ((a - floor) / kSnapFadeStealthOut) : 0;
		if (n > last)
		{
			a = floor;
			d = 0;
		}
		else
			a -= n * kSnapFadeStealthOut;
	}
	alpha = a;
	dir = d;
}

void ComputeFadeTrack(SnapFadeTrack & t, int kind, int visdir, int alpha, int tic, int floor)
{
	// [Kaori-Chani] Since the capture before, however many tics a catch-up put between them.
	const bool bMoved = (t.lastTic < tic) && (tic - t.lastTic <= kSnapFadeMoveGap)
		&& (alpha != t.lastAlpha);
	t.lastAlpha = alpha;
	t.lastTic = tic;
	const SnapFade none = { kSnapFadeNone, 0, 0, 0 };
	if ((kind == kSnapFadeNone) || (alpha < 0) || (alpha > kSnapFadeOpaque))
	{
		t.held = none;
		return;
	}
	const int dir = ComputeFadeDir(kind, visdir);
	if (t.held.kind == kind)
	{
		int a = 0, d = 0;
		ComputeFadeAt(t.held, tic - t.held.tic, floor, a, d);
		if ((a == alpha) && (d == dir))
			return;
	}
	if (bMoved)
	{
		const SnapFade fresh = { kind, dir, tic, alpha };
		t.held = fresh;
	}
	else
		t.held = none;
}

int ComputeFadeWordAlpha(const SnapFadeTrack & t, int alpha)
{
	return (t.held.kind != kSnapFadeNone) ? t.held.alpha : alpha;
}

int ComputeFadeElapsed(int clock, unsigned int lowTic, int anchorTic)
{
	const int behind = (int)(unsigned short)((unsigned short)clock - (unsigned short)lowTic);
	return clock - behind - anchorTic;
}

}} // namespace zx::netsnapshot
