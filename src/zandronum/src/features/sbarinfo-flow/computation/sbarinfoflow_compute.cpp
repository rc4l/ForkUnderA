// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/sbarinfo-flow/computation/sbarinfoflow_compute.h"

namespace zx { namespace sbarinfoflow {

bool ComputeCVarIntTruth(int cvarValue, int value, bool equal)
{
	return equal ? cvarValue == value : cvarValue >= value;
}

bool ComputeWaterLevelTruth(int waterlevel, int value)
{
	return waterlevel >= value;
}

bool ComputeInvulnerableTruth(bool invulnerableFlag, bool godMode, bool godMode2)
{
	return invulnerableFlag || godMode || godMode2;
}

bool ComputeNegatedTruth(bool truth, bool negate)
{
	return truth != negate;
}

}} // namespace zx::sbarinfoflow
