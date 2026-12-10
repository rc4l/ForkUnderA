// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] UZDoom's printf.h for the ported ZScript code: FUA's Printf, and DPrintf with UZDoom's message levels.
#pragma once

#include "doomtype.h"
#include "v_text.h"
#include "i_system.h"
#include "c_console.h"

#ifndef PRINT_NONOTIFY
#define PRINT_NONOTIFY 0
#endif
#ifndef PRINT_NOLOG
#define PRINT_NOLOG 0
#endif

namespace zs {

typedef int PrintFlag;

enum
{
	DMSG_OFF,
	DMSG_ERROR,
	DMSG_WARNING,
	DMSG_NOTIFY,
	DMSG_SPAMMY,
};

// [rc4l] Prints through FUA's DPrintf a message at or below the warning level; notes and spam are dropped.
void DPrintf(int level, const char *format, ...) GCCPRINTF(2, 3);

} // namespace zs
