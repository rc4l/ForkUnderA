// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The i_system.h the headless ZScript target sees first on its include path, standing in for the engine's platform one.
#pragma once
#include <cstdint>

// [rc4l] Both throw zs_headless::EngineError, so a test sees the message where the engine would end the game.
void I_Error(const char *error, ...);
void I_FatalError(const char *error, ...);
void atterm(void (*func)(void));
