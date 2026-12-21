// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_ACTIONFLAGS_COMPUTE_H
#define ZX_ACTIONFLAGS_COMPUTE_H

#include <cstdint>

namespace zx { namespace decorateuzdoom {

// [Doruk-Aksoy] A_Saw's SF_NORANDOMPUFFZ and P_LineAttack's LAF_NORANDOMPUFFZ, as UZDoom numbers them.
enum SawFlags
{
	kSfNoRandomPuffZ = 256,
	kLafNoRandomPuffZ = 2,
};

// [Doruk-Aksoy] A_Teleport's TF_ flags these decisions read, as UZDoom numbers them.
enum TeleportFlags
{
	kTfUseSpotZ = 32,
	kTfNoJump = 512,
	kTfOverride = 1024,
	kTfSensitiveZ = 2048,
};

// [Doruk-Aksoy] A_Blast's BF_ONLYVISIBLETHINGS, as UZDoom numbers it.
enum BlastFlags
{
	kBfOnlyVisibleThings = 16,
};

// [Doruk-Aksoy] uzdoom@ffb4c52c96: A_Saw's line attack flags, LAF_NORANDOMPUFFZ under SF_NORANDOMPUFFZ.
int ComputeSawLineAttackFlags(int sawFlags);

// [Doruk-Aksoy] uzdoom@dc00d61f4d: whether NOTELEPORT stops A_Teleport, which TF_OVERRIDE ignores.
bool ComputeTeleportRefused(bool noTeleport, int tfFlags);

// [Doruk-Aksoy] uzdoom@452c82cbe2: whether TF_SENSITIVEZ fails a teleport whose landing height (the spot's own under TF_USESPOTZ, else its floor) leaves the actor below the floor or through the ceiling.
bool ComputeTeleportMisfits(int tfFlags, int64_t spotZ, int64_t spotFloorZ, int64_t spotCeilingZ, int64_t height);

// [Doruk-Aksoy] uzdoom@86b0065c0b: whether A_Teleport jumps after the move, never under TF_NOJUMP and only to a state it was given or the caller's Teleport state.
bool ComputeTeleportJumps(int tfFlags, bool hasState);

// [Doruk-Aksoy] Whether the server sends where the teleported actor went, which the caller's own jump otherwise carries.
bool ComputeTeleportSendsMove(bool movedCaller, bool jumps);

// [Doruk-Aksoy] uzdoom@65d9d83ddd: whether A_Blast pushes only what the blaster can see, so a sight check is due before each push.
bool ComputeBlastNeedsSight(int blastFlags);

}} // namespace zx::decorateuzdoom

#endif // ZX_ACTIONFLAGS_COMPUTE_H
