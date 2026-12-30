// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/actor-hold/computation/hold_compute.h"

namespace zx { namespace actorhold {

bool ComputeHoldTakes(const HoldTarget &target, int tics)
{
	return tics >= kHeldUntilReleased && target.exists && !target.playerPawn && target.alive && target.ownedHere;
}

HoldStep ComputeHoldStep(int left)
{
	if (left == 0)
		return { 0, true };
	return { left > 0 ? left - 1 : kHeldUntilReleased, false };
}

int ComputeHoldLeft(bool held, int left)
{
	if (!held)
		return 0;
	return left >= 0 ? left : kHeldUntilReleased;
}

bool ComputeStateLasts(int tics, int range)
{
	return tics != 0 || range != 0;
}

bool ComputePoseRefused(const char *label, bool noPain)
{
	if (!noPain)
		return false;
	const char *pain = "pain";
	int n = 0;
	for (; pain[n] != 0; ++n)
	{
		if ((label[n] | 0x20) != pain[n])
			return false;
	}
	return label[n] == 0 || label[n] == '.';
}

char ComputeFrameLetter(int frame)
{
	return frame >= 0 && frame < 29 ? char('A' + frame) : '#';
}

Look ComputeReleasedLook(const Look &now, const Look &pose, const Look &own, bool sameState, bool keepsSprite, bool keepsFrame)
{
	if (sameState)
		return ComputeSameLook(now, pose) ? own : now;
	Look out = now;
	if (keepsSprite && now.sprite == pose.sprite)
		out.sprite = own.sprite;
	if (keepsFrame && now.frame == pose.frame)
		out.frame = own.frame;
	return out;
}

}} // namespace zx::actorhold
