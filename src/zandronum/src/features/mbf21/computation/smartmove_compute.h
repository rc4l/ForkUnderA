// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] MBF's smart monster move (killough 9/98) as UZDoom has it: stay on a lift the target shares, and step away from crushers and hurting floors.

#ifndef ZX_SMARTMOVE_COMPUTE_H
#define ZX_SMARTMOVE_COMPUTE_H

namespace zx { namespace mbf21 {

// [Doruk-Aksoy] The line specials whose repeatable lines mark their tagged sectors as lifts, as p_lnspec.h numbers them (the glue static_asserts each).
enum LiftSpecial
{
	kPlatDownWaitUpStay = 62, kPlatUpWaitDownStay = 64, kPlatUpNearestWaitDownStay = 172, kGenericLift = 203, kPlatDownWaitUpStayLip = 206,
};

// [Doruk-Aksoy] One sector an actor touches, as the hazard check reads it.
struct HazardSector
{
	bool crushingCeiling;	// a ceiling mover with a crush amount
	int ceilingDirection;	// that mover's direction: 1 up, 0 waiting, -1 down
	bool damaging;			// the sector hurts and the actor does not ignore sector damage
	bool reachesActor;		// it hurts in the air, or the actor stands on its lowest floor or is in water
	bool hurtsActor;		// the actor is a player, or the sector hurts monsters
};

// [Doruk-Aksoy] Whether an actor avoids hazards or stays on lifts: its own flag or the level's compat bit.
bool ComputeSmartMoveEnabled(bool actorFlag, bool compatBit);

// [Doruk-Aksoy] Nonzero when the touched sectors endanger the actor: -1 serious, 1 moderate, the first reachable hurting floor deciding alone.
int ComputeUnderDamage(const HazardSector *sectors, int count);

// [Doruk-Aksoy] Whether a repeatable line's special marks its tagged sectors as lifts (Generic_Lift only for its type 1).
bool ComputeMarksLift(int special, int typeArg, bool repeatable);

// [Doruk-Aksoy] Whether two sectors share a lift's activation tag: the same first tag, or the same sector when either has none.
bool ComputeSameLiftTag(bool firstHasTags, bool secondHasTags, bool sameSector, int firstTag, int secondTag);

// [Doruk-Aksoy] Whether the actor should stay on its lift: enabled, its target alive, both on sectors sharing a tag.
bool ComputeStaysOnLift(bool enabled, bool targetAlive, bool onLift, bool sameTag);

// [Doruk-Aksoy] Why a walker gave up its direction after a move.
enum SmartTurn { kTurnNone, kTurnLift, kTurnHazard };

// [Doruk-Aksoy] After a successful move, whether and why the walker gives up its direction; each roll and check is called only where MBF's short circuit reaches it.
template <class LiftRoll, class StillOnLift, class UnderNow, class CrushRoll>
SmartTurn ComputeSmartMoveTurns(bool staysOnLift, bool avoidsHazards, int underBefore, LiftRoll liftRoll, StillOnLift stillOnLift, UnderNow underNow, CrushRoll crushRoll)
{
	if (staysOnLift && liftRoll() < 230 && !stillOnLift())
		return kTurnLift;
	if (!avoidsHazards || underBefore != 0)
		return kTurnNone;
	const int now = underNow();
	return now != 0 && (now < 0 || crushRoll() < 200) ? kTurnHazard : kTurnNone;
}

}} // namespace zx::mbf21

#endif
