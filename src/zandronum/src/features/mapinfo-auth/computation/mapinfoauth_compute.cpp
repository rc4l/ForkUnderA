// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/mapinfo-auth/computation/mapinfoauth_compute.h"

namespace zx { namespace mapinfoauth {

bool ComputeIncludeCompared(int file)
{
	return file > 0;
}

bool ComputeUMapInfoCompared(int file, int iwadFile)
{
	return file != iwadFile;
}

}} // namespace zx::mapinfoauth
