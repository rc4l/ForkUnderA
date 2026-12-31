// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] A desktop build queues what a stream starts with, as it always has.

#include "features/openal-sound/streambuffers.h"
#include "features/openal-sound/computation/oal_playback_compute.h"

int StreamBuffers()
{
	return ZX_STREAM_START_BUFFERS;
}
