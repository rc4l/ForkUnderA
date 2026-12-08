// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-uzdoom/computation/clientside_compute.h"

namespace zx { namespace decorateuzdoom {

bool ComputeSpawnIsTransient(bool classTransient, bool classClientSide)
{
	return classTransient || classClientSide;
}

bool ComputeClassClientSideOnly(bool clientSide, bool parentClientSide, bool clientSideOnly)
{
	if (clientSide)
		return true;
	return parentClientSide ? false : clientSideOnly;
}

bool ComputeReplacementAllowed(bool replaceeClientSide, bool replacementClientSide)
{
	return replaceeClientSide == replacementClientSide;
}

bool ComputeOnCallersSide(bool actorClientSide, bool callerClientSide)
{
	return actorClientSide == callerClientSide;
}

bool ComputeSplashSpawns(bool thingClientSide, bool splashClientSide)
{
	return !thingClientSide || splashClientSide;
}

}} // namespace zx::decorateuzdoom
