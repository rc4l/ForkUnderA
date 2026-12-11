// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: sound_compute.h
//
// Description: SVC2_SNAPSOUND's body, written and read in one place: the
// flags its fields imply, a point's three positions in the map's frame, and
// the defaults a body leaves out. Pure, so its test pins the bytes both ends
// use and the two cannot drift apart.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_SOUND_COMPUTE_H__
#define __SNAP_SOUND_COMPUTE_H__

#include "features/net-snapshot/format.h"	// SNAP_SOUND_*, SnapFrame, SnapCosCursor

// The volume and attenuation a body leaves out. The byte is the sound-amplify
// unit's encoding, and 1 is network.h's ATTN_INT_NORM, which a sender asserts.
#define SNAP_SOUND_VOLUME_NORM	127
#define SNAP_SOUND_ATTEN_NORM	1

// [Kaori-Chani] The map stamp, the flags, three positions at their widest, the NetID, the
// channel, the sound id, and the volume, attenuation and pitch a body may add.
#define SNAP_SOUND_MAX_BYTES	( 1 + 1 + 3 * SNAP_FRAME_WIDEST + 2 + 1 + 2 + 1 + 1 + 2 )

// One SVC2_SNAPSOUND body. A point carries the NetID too: the client moves the
// sound onto the mirror once one exists, as stock's travels with the entity.
struct SnapSoundWire
{
	BYTE			stamp;		// the map it was sent for, ahead of everything else
	bool			bPoint;		// x, y and z travel, ahead of the NetID
	bool			bLoop;		// CHAN_LOOP at the call site, never sent on a point
	fixed_t			x, y, z;	// floored into the frame; 0 unless bPoint
	unsigned short	netID;		// 0 where the entity has none
	int				channel;	// the low byte alone, CHAN_LOOP riding bLoop
	int				soundId;	// an index into the table the client matched
	int				volume;		// SNAP_SOUND_VOLUME_NORM is left out
	int				atten;		// SNAP_SOUND_ATTEN_NORM is left out
	int				pitch;		// [Kaori-Chani] -1, the client's own default, is left out
};

namespace zx { namespace netsnapshot {

// The flags byte these fields imply. A point drops the loop, as SoundPoint's
// byte channel does: a loop with no actor could never be stopped.
int SnapSoundFlags(const SnapSoundWire& s);

// Writes the body at p, which holds SNAP_SOUND_MAX_BYTES, and gives its length.
unsigned int WriteSnapSound(BYTE* p, const SnapFrame& f, const SnapSoundWire& s);

// Reads one back. `wire` is the bytes each axis travels in, the frame's own
// widths unless the server announced ones this build cannot read.
void ReadSnapSound(SnapCosCursor& c, const SnapFrame& f, const BYTE wire[3], SnapSoundWire& s);

// [Kaori-Chani] Whether an event-carried sound goes to a client by net id rather than as a point:
// a loop or a one-shot that cut one always, else once believed for the grace.
bool ComputeSoundGoesById(bool bLoop, bool bCutsLoop, bool bBelieves, unsigned int believedFor,
	unsigned int grace);

// [Kaori-Chani] Whether a client out of earshot is spared a sound: a one-shot only, since a loop
// starts evicted there and plays once the client comes near, as a legacy copy's does.
bool ComputeSoundCulled(bool bLoop, bool bAudible);

// [Kaori-Chani] Whether a client the one-shot is culled for is sent a stop for its slot instead,
// which it is when the one-shot cut a loop, so that client's copy of the loop ends too.
bool ComputeCulledSoundStopsLoop(bool bCulled, bool bCutsLoop);

// [Kaori-Chani] Whether a sound command for an actor not here yet goes without stock's warning:
// a known sound that is a loop, kept for the mirror, or a one-shot that cut a kept loop.
bool ComputeKeptMissQuiet(bool bKnown, bool bLoop, bool bCutsKept);

// [Kaori-Chani] The min and max distances an AmbientSound's args 2 and 3 select, both scaled by a
// positive arg 4; false for the standard rolloff, when both are 0 or the min is past the max.
bool ComputeAmbientDistances(int minArg, int maxArg, int scaleArg, float& minDist, float& maxDist);

}} // namespace zx::netsnapshot

#endif	// __SNAP_SOUND_COMPUTE_H__
