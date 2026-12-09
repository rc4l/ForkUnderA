// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] What the headless ZScript target puts where the engine's console and error handler are.
#pragma once
#include <stdexcept>
#include <string>

namespace zs_headless
{
	// [rc4l] Thrown by I_Error and I_FatalError with their formatted message.
	struct EngineError : std::runtime_error
	{
		using std::runtime_error::runtime_error;
	};

	// [rc4l] Everything Printf and DPrintf wrote since the last call, which the call then clears.
	std::string TakeOutput();
}
