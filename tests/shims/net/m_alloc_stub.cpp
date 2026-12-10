// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The allocator zstring.cpp's arrays call, as plain malloc for the net tests, which link no collector.

#include <cstdlib>
#include "m_alloc.h"

#if defined(_DEBUG)
void *M_Malloc_Dbg(size_t size, const char *, int)
{
	return malloc(size);
}

void *M_Realloc_Dbg(void *memblock, size_t size, const char *, int)
{
	return realloc(memblock, size);
}
#else
void *M_Malloc(size_t size)
{
	return malloc(size);
}

void *M_Realloc(void *memblock, size_t size)
{
	return realloc(memblock, size);
}
#endif

void M_Free(void *memblock)
{
	free(memblock);
}
