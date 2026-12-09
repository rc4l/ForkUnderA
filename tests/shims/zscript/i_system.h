// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The i_system.h the headless ZScript target sees first on its include path, standing in for the engine's platform one.
#pragma once
#include <cstdint>
#ifndef _WIN32
// [rc4l] cmdlib.cpp's directory scan gets dirent.h from the engine's POSIX i_system.h, which this stands in for.
#include <dirent.h>
#endif

// [rc4l] They throw FUA's CRecoverableError and CFatalError as the engine's do, so the compiler's own catch blocks see them.
void I_Error(const char *error, ...);
void I_FatalError(const char *error, ...);
void atterm(void (*func)(void));
unsigned int I_MSTime();
