// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Doruk-Aksoy
//
// Filename: follow_compute.h
//
// Description: How a client's hidden legacy copy of a mirrored actor follows
// its mirror's life below legacy suppression level 3, and the render words a
// mirror takes from that copy. Pure: ghostactor.cpp gathers the inputs.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_FOLLOW_COMPUTE_H__
#define __SNAP_FOLLOW_COMPUTE_H__

#include <cstdint>

namespace zx { namespace netsnapshot {

// [Doruk-Aksoy] What a legacy copy's life does this tic: nothing, die as its mirror did, or rise again as an Arch-vile's raise does.
enum SnapLegacyLife { kSnapLifeSame = 0, kSnapLifeDied, kSnapLifeRaised };

// [Doruk-Aksoy] The change from the copy's own corpse flag to the corpse bit the wire carries.
int ComputeLegacyLife(bool legacyCorpse, bool wireCorpse);

// [Doruk-Aksoy] The health a copy reads once dead: what it held if that was already none, else 0, since the death's own health came in the suppressed KillThing.
int ComputeLegacyDeathHealth(int health);

// [Doruk-Aksoy] A copy's flag word once dead: `corpse` set and `cleared` (what Die and A_NoBlocking clear) taken off.
uint32_t ComputeLegacyDeathFlags(uint32_t flags, uint32_t corpse, uint32_t cleared);

// [Doruk-Aksoy] Whether a copy whose ghost left, its actor removed on the server, is destroyed: anything but inventory, which a pickup also takes off the wire while the legacy pickup commands still handle it.
bool ComputeLeaveDestroysLegacy(bool isInventory);

// [Doruk-Aksoy] Whether a mirror may turn solid and enter the blockmap: only where no hidden legacy copy holds its id (level 3), since that copy follows it, blocks the player already, and the blockmap searches would find the actor twice.
bool ComputeMirrorMayCollide(bool legacyHidden);

// [Kaori-Chani] Whether a player is read through its mirror, not its legacy pawn: at `level` 3
// (`existence`) and up, where the pawn stands still, and only if it has one.
bool ComputeReadsPlayerMirror(int level, int existence, bool hasMirror);

// [Kaori-Chani] Whether a mirror is in the blockmap: as its class is when it stands in for its
// actor, else only while it is solid in the collide band.
bool ComputeMirrorLinked(bool standsIn, bool classLinks, bool solid);

// [Kaori-Chani] A mirror's flag word with the `life` bits its class has, or none of them once
// `cleared`, as a server's death clears a corpse's.
uint32_t ComputeMirrorLifeFlags(uint32_t flags, uint32_t classFlags, uint32_t life, bool cleared);

// [Kaori-Chani] A mirror's flag word with `flag` as the wire says it where the server carries it,
// else as it was, so below level 3 a class's own default stands.
uint32_t ComputeMirrorCarriedFlag(uint32_t flags, uint32_t flag, bool carried, bool set);

// [Kaori-Chani] Whether a mirror's floor needs the box scan: a walker standing more than `unit`
// above its centre's floor, as on a step its box covers, a bridge or a 3D floor.
bool ComputeMirrorFloorScan(bool walker, int64_t z, int64_t centreFloor, int64_t unit);

// [Kaori-Chani] The AAPTR_ values ComputeAimNeed tells apart, restated from actorptrselect.h and
// asserted against it where the action is read (capture.cpp).
enum
{
	SNAP_AAPTR_NULL = 0x1, SNAP_AAPTR_TARGET = 0x2, SNAP_AAPTR_MASTER = 0x4,
	SNAP_AAPTR_TRACER = 0x8,
	SNAP_AAPTR_PLAYERS = 0x3FC0, SNAP_AAPTR_FRIENDPLAYER = 0x4000,
};

// [Kaori-Chani] ComputeAimNeed's answers: nothing, the mirror's target, a pointer the snapshot
// never carries, or unknown.
enum { SNAP_AIM_NONE, SNAP_AIM_TARGET, SNAP_AIM_NEVER, SNAP_AIM_UNKNOWN };

// [Kaori-Chani] What a mirror's A_CustomMissile or A_SpawnProjectile must hold to spawn, from its
// aim mode and pointer, a computed or combined pointer being unknown.
int ComputeAimNeed(bool flagsKnown, int aimMode, bool ptrKnown, int ptr);

// [Doruk-Aksoy] What a frame making several missile calls (a { } block's) needs: unknown over never over the target over nothing.
int ComputeCombinedAimNeed(int a, int b);

// [Kaori-Chani] ComputeTrailFallback's answer: whether to aim, and the point's offset.
struct SnapTrailAim { bool use; int64_t dx, dy, dz; };

// [Kaori-Chani] Where a mirror's trail action aims once its target is gone: `reach` units back on
// the missile's velocity, from the point it stands at; nowhere for a still one or any other case.
SnapTrailAim ComputeTrailFallback(bool mirrorAction, bool missile, int need, bool hasTarget,
	int64_t velx, int64_t vely, int64_t velz, int64_t reach);

// [Kaori-Chani] Whether a missile passes `thing` as it passes its shooter: a mirror's missile and
// the shooter's own hidden legacy copy, unless the missile hits its owner (+HITOWNER).
bool ComputeMissilePassesCopy(bool targetIsMirror, bool thingHidden, bool thingIsTargetsCopy,
	bool hitsOwner);

// [Doruk-Aksoy] Whether a mirror is made again: when the class its entity should have is known and is not the mirror's, as when a morphed player's new body takes the player's id.
bool ComputeRemakesMirror(bool wantKnown, unsigned int mirrorClass, unsigned int wantClass);

// [Doruk-Aksoy] A copy's flag word once raised: `corpse` taken off and the `restored` bits put back as its class has them.
uint32_t ComputeLegacyRaisedFlags(uint32_t flags, uint32_t classFlags, uint32_t corpse, uint32_t restored);

// [Doruk-Aksoy] A mirror's render word once it takes its legacy copy's, which the flag commands still reach below level 3: every bit from the copy but those in kept, which the mirror holds as the snapshot drives them.
uint32_t ComputeMirrorRenderWord(uint32_t mirrorWord, uint32_t legacyWord, uint32_t kept);

// [Kaori-Chani] What happened to an id's ghost, for ComputeMirrorHidden; based on int, so a
// value outside the three is still defined and keeps the mark.
enum SnapHideEvent : int { SNAPHIDE_REMOVED_BY_SCRIPT, SNAPHIDE_LEFT, SNAPHIDE_ENTERED };

// [Kaori-Chani] Whether an id's mirror stays hidden after `event`: a client script's removal
// hides a present ghost's, and its leave or an enter for an absent id (a new occupant) clears it.
bool ComputeMirrorHidden(bool hidden, SnapHideEvent event, bool present);

// [Doruk-Aksoy] What a mirror draws with: its translation, legacy style index and alpha.
struct SnapMirrorLooks { uint32_t translation; uint8_t style; int64_t alpha; };

// [Doruk-Aksoy] The parts of SnapMirrorLooks that ComputeMirrorLooksToTake names.
enum : unsigned { kSnapTakeTranslation = 1u, kSnapTakeStyle = 2u, kSnapTakeAlpha = 4u };

// [Doruk-Aksoy] The parts a mirror takes from the server's looks: all until it took any, then only those changed since, so a client script's own look holds until the server's next change.
unsigned ComputeMirrorLooksToTake(bool taken, const SnapMirrorLooks& was, const SnapMirrorLooks& now);

}} // namespace zx::netsnapshot

#endif // __SNAP_FOLLOW_COMPUTE_H__
