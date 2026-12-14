// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/acsvec/acsvec.h"

#include "p_acs.h"

namespace zx { namespace acsvec {

int CallVecFunction(FBehavior* module, const int32_t* args, int argCount)
{
	const VecCall call = ComputeVecCall(args, argCount);
	if (call.count > 1)
		WriteChannel(module, call.channel, call.value + 1, call.count - 1);
	return call.count > 0 ? call.value[0] : 0;
}

void WriteChannel(FBehavior* module, int channel, const int32_t* values, int count)
{
	if (module == nullptr || channel < 0 || channel >= NUM_MAPVARS || module->MapVars[channel] == nullptr)
		return;
	const int array = *module->MapVars[channel];
	for (int i = 0; i < count; ++i)
		module->SetArrayVal(array, i, values[i]);
}

}} // namespace zx::acsvec
