// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The local player's eye shown from their own move, before the rest of its tic has run on the game thread: what may use it, and how what they carry is drawn with it.

#ifndef ZX_OWNEYE_COMPUTE_H
#define ZX_OWNEYE_COMPUTE_H

#include <cstdint>

namespace zx { namespace owneye {

// [Doruk-Aksoy] Where a body stands, raw 48.16 map units, its facing in BAM; viewz is its eye's height and pitch its eye's, unused for anything but the local player.
struct Place
{
	int64_t x = 0, y = 0, z = 0;
	uint32_t angle = 0;
	int64_t viewz = 0;
	int32_t pitch = 0;
};

// [Doruk-Aksoy] The two ends a frame's view is drawn between.
struct Track
{
	Place from, to;
};

// [Doruk-Aksoy] The next tic's end taken: the last one shown becomes the start, or nothing is drawn between them after a jump.
Track ComputeTrackStep(const Track &shown, const Place &next, bool jumped);
// [Doruk-Aksoy] The view kept still at the end it was last shown at, its facing the copy's own, while the next is not there.
Track ComputeTrackHeld(const Track &shown, uint32_t angle, int32_t pitch);

// [Doruk-Aksoy] How an actor goes with the local player's body.
enum Carried : unsigned
{
	kNotCarried = 0,
	kCarried = 1,         // [Doruk-Aksoy] keeps its offset in the world's directions
	kCarriedTurning = 2,  // [Doruk-Aksoy] keeps its offset in the body's own, so it goes round as the body turns
};

// [Doruk-Aksoy] How a warp with these WARPF flags leaves its caller to its reference, itself carried as `reference` says when it is not the body.
Carried ComputeWarpCarried(int flags, bool ontoBody, Carried reference);

// [Doruk-Aksoy] An actor's carried note: what it was in map tic `maptime`, in one word it can hold, never 0 but for none.
uint32_t ComputeCarriedNote(int maptime, Carried kind);
// [Doruk-Aksoy] How long after its last warp an actor still goes with the body, since one in a state of several tics warps only as each starts.
const int kCarriedTics = 4;
// [Doruk-Aksoy] What the note says of map tic `maptime`, none for one made in another tic; `slack` takes one made that many tics before too, since what it follows may think after it.
Carried ComputeCarriedAt(uint32_t note, int maptime, int slack);

// [Doruk-Aksoy] One end of a carried actor's blend: where it stood by the body, put by the eye, turned with it when `turn` is not 0.
Place ComputeCarriedEnd(const Place &item, const Place &body, const Place &eye, uint32_t turn);
// [Doruk-Aksoy] The body's facing a carried actor's start goes with: `now` when that start was made from its end (a stick, WARPF_COPYINTERPOLATION), riding the body's own slide, else `last`, the facing of the tic before, where it really was.
uint32_t ComputeStartFacing(const Place &from, const Place &to, const Place &bodyFrom, const Place &bodyTo, uint32_t last, uint32_t now);
// [Doruk-Aksoy] How far a carried end is turned about the body: by what the view has turned past the facing it was put by for one that turns with it, else only by the portals gone through.
uint32_t ComputeCarriedTurn(Carried kind, uint32_t facing, uint32_t view, uint32_t portalTurn);

// [Doruk-Aksoy] Tics over which something let go eases back to where the copy has it.
const int kReleaseTics = 4;
// [Doruk-Aksoy] The share of its last shift something let go `tics` tics ago still has, from 1 as it is let go to 0.
double ComputeReleaseShare(int tics);

// [Doruk-Aksoy] Whether scripts keep placing the local player after their move, which the early eye would show before the placement.
struct Placements
{
	int last = -1000;     // [Doruk-Aksoy] the last map tic one did
	int until = -1000;    // [Doruk-Aksoy] the map tic the eye waits for the whole tic until
};
const int kPlacedAgainTics = 3, kPlacedHoldTics = 35;
// [Doruk-Aksoy] One placement in map tic `maptime`: a second within kPlacedAgainTics holds the early eye off for kPlacedHoldTics, where one on its own is a jump like any other.
void ComputePlaced(Placements &p, int maptime);
bool ComputeHeldOff(const Placements &p, int maptime);

// [Doruk-Aksoy] The most a frame waits for the eye, which the player's move takes a small part of.
const double kMostEyeWaitMs = 2.0;
// [Doruk-Aksoy] The milliseconds a frame waits for a tic's eye: none when the last armed tic gave none, as a player who cannot move gives none.
double ComputeEyeWaitMs(bool lastCame);

}} // namespace zx::owneye

#endif // ZX_OWNEYE_COMPUTE_H
