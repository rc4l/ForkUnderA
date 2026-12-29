// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] ID24's finale lump (UMAPINFO endfinale): read, and its cast call stepped, after Woof! where the 0.99 spec leaves gaps.
#ifndef ZX_FINALE_COMPUTE_H
#define ZX_FINALE_COMPUTE_H

#include <cstddef>
#include <string>
#include <vector>

namespace zx { namespace id24finale {

enum FinaleType { kFinaleArt = 0, kFinaleBunny = 1, kFinaleCast = 2 };

// [Doruk-Aksoy] One picture of a cast member: a sprite lump, how many tics it shows, a DeHackEd sound number (0 none) and whether it is mirrored.
struct FinaleFrame
{
	std::string lump;
	int tics = 1;
	int sound = 0;
	bool flipped = false;
};

// [Doruk-Aksoy] A cast member: its name's language mnemonic, the sound it greets with and its alive and death pictures.
struct CastMember
{
	std::string name;
	int alertSound = 0;
	std::vector<FinaleFrame> alive;
	std::vector<FinaleFrame> death;
};

// [Doruk-Aksoy] The bunny scroller's second picture and the overlay pictures it ends on, overlay holding a printf mask such as END%d.
struct BunnyDef
{
	std::string stitchImage;
	std::string overlay;
	int overlayCount = 0;
	int overlaySound = 0;
	int overlayX = 0;
	int overlayY = 0;
};

struct FinaleDef
{
	int type = kFinaleArt;
	std::string music;
	std::string background;
	bool musicLoops = true;
	bool doNextMap = false;
	BunnyDef bunny;
	std::vector<CastMember> cast;
};

// [Doruk-Aksoy] A frame's duration in seconds as tics, truncated and at least one, as Woof! counts it.
int ComputeFinaleFrameTics(double seconds, int ticRate);

// [Doruk-Aksoy] Reads a finale lump into out; false with error saying what makes it no finale the spec allows.
bool ComputeFinaleRead(const std::string &text, int ticRate, FinaleDef &out, std::string &error);

// [Doruk-Aksoy] The overlay picture number index of a bunny's mask, the mask itself when it holds no %d.
std::string ComputeBunnyOverlayName(const std::string &mask, int index);

// [Doruk-Aksoy] Where one cast member is: alive or dying, its frame and that frame's tics left, and whether its death has played out.
struct CastState
{
	bool alive = true;
	size_t frame = 0;
	int ticsLeft = 0;
	bool done = false;
};

// [Doruk-Aksoy] The sounds a cast step starts, at most the greeting and a frame's.
struct CastSounds
{
	int count = 0;
	int sound[2] = { 0, 0 };
};

// [Doruk-Aksoy] A member walking on: its greeting and its first alive frame's sound.
CastSounds ComputeCastStart(const CastMember &member, CastState &state);

// [Doruk-Aksoy] One tic: alive frames loop, death frames play once, and done comes when the last death frame runs out.
CastSounds ComputeCastTick(const CastMember &member, CastState &state);

// [Doruk-Aksoy] The player's press: an alive member starts dying, a dying one is left alone.
CastSounds ComputeCastKill(const CastMember &member, CastState &state);

// [Doruk-Aksoy] Whether a level's donextmap finale plays: on its normal exit in a single-player game, Woof! skipping it on the secret exit, unless CHANGELEVEL_NOFINALE suppresses it.
bool ComputeNextMapFinalePlays(bool hasFinale, bool ending, bool singlePlayer, bool secretExit, bool suppressed);

}} // namespace zx::id24finale

#endif // ZX_FINALE_COMPUTE_H
