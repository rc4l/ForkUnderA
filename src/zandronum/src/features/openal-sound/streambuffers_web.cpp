// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] A browser gives a page in the background a frame a second, which the stream must play through.

#include "features/openal-sound/streambuffers.h"
#include "features/openal-sound/computation/oal_playback_compute.h"

int StreamBuffers()
{
	return ZX_STREAM_MOST_BUFFERS;
}
