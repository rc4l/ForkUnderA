// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: anim_compute.cpp
//
// Description: The client's animation decisions. See anim_compute.h.
//
//-----------------------------------------------------------------------------

#include <stdio.h>
#include "features/net-snapshot/computation/anim_compute.h"
#include "features/net-snapshot/computation/entryage_compute.h"	// [Kaori-Chani] a horizon

using namespace zx::netsnapshot;

int zx::netsnapshot::ComputeMsEarlyBudget(int ageTics, int owedTics)
{
	const int window = (SNAP_MS_BEHIND > SNAP_MS_SLACK) ? SNAP_MS_BEHIND : SNAP_MS_SLACK;
	return ageTics + window + owedTics;
}

bool zx::netsnapshot::ComputeMsAdvanceSpawns(bool recordPending, bool wireKnown, bool seeded,
	bool restsAhead, bool resyncs, bool reachable)
{
	return (recordPending == false) || (wireKnown == false) || seeded || restsAhead || resyncs
		|| reachable;
}

bool zx::netsnapshot::ComputeMsEarlySeeded(bool seed, bool fresh)
{
	return seed && (fresh == false);
}

bool zx::netsnapshot::ComputeMsRecordSeeded(bool seed, bool fresh, bool seededThisTic, int entryTic,
	int seedClock)
{
	return seed && (seededThisTic || ((fresh == false) && (entryTic <= seedClock)));
}

int zx::netsnapshot::ComputeMsCatchUpTics(int clockTic, int entryTic)
{
	const int gap = entryTic - 1 - clockTic;
	return ((gap > 0) && (gap <= SNAP_MS_CATCHUP)) ? gap : 0;
}

bool zx::netsnapshot::ComputeMsDrawsHeld(int clockTic, int entryTic, bool bLands)
{
	return (clockTic == entryTic - 1) && bLands;
}

bool zx::netsnapshot::ComputeMsStepHeld(bool bHold, int stepTic, int confirmed)
{
	return bHold && (stepTic > confirmed);
}

int zx::netsnapshot::ComputeMsWalkConfirmed(int entryTic, int headTic, bool bChain)
{
	return (bChain ? headTic : entryTic) - 1;
}

int zx::netsnapshot::ComputeMsDepartureTic(int entryTic, int chainTics)
{
	return entryTic - ((chainTics > 0) ? chainTics : 0);
}

int zx::netsnapshot::ComputeMsElsewhereTic(const bool* bElsewhere, const int* gameTics,
	unsigned int count)
{
	for (unsigned int k = 0; k < count; ++k)
	{
		if (bElsewhere[k])
			return gameTics[k];
	}
	return SNAP_MS_NORUN;
}

int zx::netsnapshot::ComputeMsDepartureCut(int departure, int floorTic, int headTics)
{
	if ((floorTic <= departure) || (headTics <= 1))
		return 0;
	const int cut = floorTic - departure;
	return (cut < headTics) ? cut : headTics - 1;
}

int zx::netsnapshot::ComputeMsToldFloor(int floorTic, bool bTold, int toldTic)
{
	return bTold ? toldTic : floorTic;
}

bool zx::netsnapshot::ComputeMsRingRestarts(bool made, bool animated, int gap, int frameTics,
	int behind)
{
	if (made || (animated == false))
		return true;
	return (gap > SNAP_MS_CATCHUP) && ((gap > frameTics) || (behind > SNAP_STALL_MOST));
}

bool zx::netsnapshot::ComputeMsRestartSeeds(bool made, bool rests, bool told)
{
	return made || (rests == false) || (told == false);
}

int zx::netsnapshot::ComputeMsSpawnReplay(bool fresh, int spawnAgeTics, int frameTics, int most)
{
	const int replay = spawnAgeTics - frameTics;
	return (fresh && (replay > 0) && (replay <= most)) ? replay : 0;
}

int zx::netsnapshot::ComputeMsFirstLate(bool fresh, int mirrorLeaves, int toldLeaves, int most)
{
	const int late = mirrorLeaves - toldLeaves;
	return (fresh && (mirrorLeaves >= 0) && (toldLeaves >= 0) && (late > 0) && (late <= most))
		? late : 0;
}

bool zx::netsnapshot::ComputeMsReplayPlaced(bool bMissile, bool bMoving)
{
	return bMissile && bMoving;
}

bool zx::netsnapshot::ComputeMsSeedRuns(bool fresh, bool seededThisTic, int ageTics,
	bool bFirstTic)
{
	return fresh && seededThisTic && (ageTics >= 0) && (ageTics <= SNAP_MS_SLACK)
		&& (bFirstTic == false);
}

zx::netsnapshot::SnapLeadIn zx::netsnapshot::ComputeLeadIn(const SnapLeadInFacts &facts, int window)
{
	const int last = facts.newestTic - 1;
	SnapLeadIn lead = { false, last, 0, SNAP_MS_NORUN };
	if (facts.bLands == false)
		return lead;
	const bool bRecent = (facts.spawnAge > 0) && (facts.spawnAge <= window);
	if (bRecent)
	{
		const int spawned = facts.newestTic - facts.spawnAge;
		lead.tic = (facts.bNamed && (facts.bLaps == false) && (facts.bSpawn == false) && (facts.entryTic == spawned + 1)) ? spawned + 1 : spawned;
		lead.owed = (unsigned int)(last - lead.tic);
	}
	if (bRecent || facts.bNamed)
		lead.lastEntry = lead.tic;
	lead.bRuns = (facts.bSeen == false) && (facts.bCopyTicked == false) && (bRecent || (facts.bMoves == false));
	return lead;
}

bool zx::netsnapshot::ComputeMsSeedDies(bool bNamesChain, bool bInChain, int ageTics,
	bool bFresh, bool bHere)
{
	return bNamesChain && (bInChain == false) && (ageTics >= 0)
		&& (ageTics <= ((bFresh && (bHere == false)) ? SNAP_MS_SLACK : SNAP_HEAD_HORIZON));
}

bool zx::netsnapshot::ComputeMsBeganHere(int tic, int firstTic, bool bAgain, bool bDetour,
	int detourTic)
{
	return (tic >= firstTic) && (bAgain == false)
		&& ((bDetour == false) || (detourTic < tic - SNAP_HEAD_HORIZON));
}

bool zx::netsnapshot::ComputeMsSameRun(int clock, int recClock, int longest, int lap)
{
	if (longest < 0)
		return true;
	const int apart = (clock > recClock) ? clock - recClock : recClock - clock;
	return (apart <= longest + SNAP_MS_SLACK) && ((lap <= 0) || (apart < lap));
}

int zx::netsnapshot::ComputeMsHeldBetween(int clock, int recClock, int apart)
{
	return (clock < recClock) ? recClock - clock - apart : -(clock - recClock - apart);
}

int zx::netsnapshot::ComputeMsLappedSlack(int slack, int ranClock, int clock, bool lapped)
{
	return (lapped && (ranClock < clock) && (ranClock >= clock - slack)) ? clock - ranClock - 1 : slack;
}

bool zx::netsnapshot::ComputeMsSetOnPath(bool missile, bool stopped)
{
	return (missile == false) || stopped;
}

bool zx::netsnapshot::ComputeMsLoopBegan(int headTic, int entryTic)
{
	return (headTic < entryTic) && (entryTic - headTic <= SNAP_MS_CATCHUP);
}

bool zx::netsnapshot::ComputeTerminalReentry(int restTic, int entryTic, bool lapped)
{
	return (entryTic >= restTic) || lapped;
}

int zx::netsnapshot::ComputeMsBehindTicsLeft(bool bJumps, int ticsLeft)
{
	return bJumps ? ticsLeft : 0;
}

int zx::netsnapshot::ComputeMsEntryPlace(bool recordRests, int entered)
{
	return recordRests ? SNAP_MS_NOPOS : entered;
}

bool zx::netsnapshot::ComputeMsPastEnd(int overTic, int tic)
{
	return (overTic > 0) && (tic > overTic);
}

bool zx::netsnapshot::ComputeMsStepRan(bool bHeld, int overTic, int tic)
{
	return (bHeld == false) && (ComputeMsPastEnd(overTic, tic) == false);
}

int zx::netsnapshot::ComputeMsRunSlack(int shortest)
{
	if (shortest < 0)
		return SNAP_MS_SLACK;
	const int under = (shortest > 0) ? shortest - 1 : 0;
	return (under < SNAP_MS_SLACK) ? under : SNAP_MS_SLACK;
}

SnapMsEntryStep zx::netsnapshot::ComputeMsEntryStep(bool named, bool timed, int step)
{
	if (named)
		return SNAP_MS_STEP_LANDS;
	return (timed || (step >= SNAP_MS_ENTRY_STEPS)) ? SNAP_MS_STEP_OFF
		: SNAP_MS_STEP_PASSES;
}

int zx::netsnapshot::ComputeMsDeathEntry(const bool* lands, int count)
{
	for (int k = 0; k < count; ++k)
	{
		if (lands[k])
			return k;
	}
	return -1;
}

int zx::netsnapshot::ComputeDeathEntry(bool isDeath, bool isExtreme, bool isCrash,
	bool isBurrowEnd)
{
	if (isDeath)
		return SNAPDEATH_DEATH;
	if (isExtreme)
		return SNAPDEATH_EXTREME;
	if (isCrash)
		return SNAPDEATH_CRASH;
	return isBurrowEnd ? SNAPDEATH_BURROWEND : SNAPDEATH_DEATH;
}

unsigned int zx::netsnapshot::ComputeShadowBucket(int gapTics)
{
	const int gapMS = (int)((double)gapTics * 28.57);
	return (gapMS < 100) ? 0 : (gapMS < 250) ? 1
		: (gapMS < 500) ? 2 : (gapMS < 1000) ? 3 : 4;
}

int zx::netsnapshot::ComputeWalkTics(int tics, bool bFastState, bool bSlowState, bool bFast,
	bool bSlow)
{
	if (bFast && bFastState)
		return tics - (tics >> 1);
	if (bSlow && bSlowState)
		return tics << 1;
	return tics;
}

int zx::netsnapshot::ComputeAnimCatchUp(int sinceTics)
{
	return ((sinceTics > 0) && (sinceTics <= SNAP_STALL_MOST)) ? sinceTics : 0;
}

int zx::netsnapshot::ComputePastTics(int sinceTics)
{
	return ((sinceTics > SNAP_STALL_MOST) && (sinceTics < 0x8000)) ? sinceTics : 0;
}

bool zx::netsnapshot::ComputeFarSkips(bool bOffPhase, int sinceTics, int framesSince)
{
	return bOffPhase && ((sinceTics < 2) || (framesSince < 2)) && (sinceTics <= SNAP_FAR_OWED_MOST);
}

bool zx::netsnapshot::ComputeFarSkipsEarly(const SnapFarEarly& f)
{
	// [Kaori-Chani] FAR demotes only below farIn, and the solidity pass leaves an unsolid mirror so
	// past collideOut or with collision off.
	const bool bStaysFar = f.bFar && (f.camDistSq >= f.farIn);
	const bool bStaysUnsolid = (f.bSolid == false)
		&& ((f.selfDistSq < 0) || (f.selfDistSq > f.collideOut));
	return f.bStanding && (f.bPlayer == false) && (f.bProbe == false)
		&& bStaysFar && bStaysUnsolid && ComputeFarSkips(f.bOffPhase, f.sinceTics, f.framesSince);
}

bool zx::netsnapshot::ComputeGhostNothingNew(bool bRan, int runTic, int tic,
	unsigned int runStamp, unsigned int stamp)
{
	return bRan && (tic == runTic) && (stamp == runStamp);
}

bool zx::netsnapshot::ComputeGhostPartial(bool bSameTic, bool bFullDue, bool bFullPass,
	bool bRecording, bool bCamera)
{
	return bSameTic && (bFullDue == false) && (bFullPass == false) && (bRecording == false)
		&& (bCamera == false);
}

bool zx::netsnapshot::ComputeAnimDue(bool bSameTic, bool bRecord, bool bHeld, bool bCreated,
	bool bEveryRun)
{
	return (bSameTic == false) || bRecord || bHeld || bCreated || bEveryRun;
}

void zx::netsnapshot::ComputePassCheckText(unsigned int parts, int why, int tier, bool bRecord,
	char * out, unsigned int size)
{
	static const char * const kParts[] = { "pose", "anchor", "state", "sprite", "frame", "alpha" };
	static const char * const kWhy[] = { "touched", "drifting", "remade", "held" };
	static const char * const kTiers[] = { "near", "mid", "far" };
	unsigned int n = 0;
	// [Kaori-Chani] Each piece after the last, until the text fills.
	auto put = [&](const char * pText)
	{
		if (n < size)
			n += (unsigned int)snprintf(out + n, size - n, "%s", pText);
	};
	if ((parts & SNAP_CHECK_ONEROUND) != 0)
		put("in one round only");
	else
	{
		for (unsigned int b = 0; b < 6; ++b)
		{
			if ((parts & (1u << b)) == 0)
				continue;
			put((n > 0) ? " " : "");
			put(kParts[b]);
		}
		put(" differing");
	}
	put((why < 0) ? "; not visited" : "; visited");
	for (unsigned int b = 0; (why >= 0) && (b < 4); ++b)
	{
		if (((unsigned int)why & (1u << b)) == 0)
			continue;
		put(" ");
		put(kWhy[b]);
	}
	put("; ");
	put(((tier >= 0) && (tier < 3)) ? kTiers[tier] : "no tier");
	put(bRecord ? ", a record set in the full round" : ", no record set");
}

bool zx::netsnapshot::ComputeTicIdle(bool bRecord, bool bDrifting, bool bStill, bool bCreated,
	bool bLocalAnim, int stateTics, int animTics)
{
	const bool bFrameDue = bLocalAnim && (stateTics >= 0) && (animTics >= stateTics);
	return (bRecord == false) && (bDrifting == false) && bStill && (bCreated == false)
		&& (bFrameDue == false);
}

bool zx::netsnapshot::ComputeCheckHeldPaid(unsigned int parts, unsigned int heldTics,
	unsigned int heldAfter, unsigned int paidTics, int clockPast, bool bRecord)
{
	if ((parts != SNAP_CHECK_STATE) || (heldTics == 0) || (paidTics + heldAfter != heldTics))
		return false;
	// [Kaori-Chani] A walk holds again at the first action state past the confirmed tic, at most
	// the clock's tics past it, which a record's departure tic would move.
	return (heldAfter == 0) || ((bRecord == false) && ((int)heldAfter <= clockPast));
}

int zx::netsnapshot::ComputeSetOwed(int owedBefore, int clock, int walkClock)
{
	const int past = clock - walkClock;
	if (past <= 0)
		return past;
	const int most = (owedBefore > 0) ? owedBefore : 0;
	return (past < most) ? past : most;
}

int zx::netsnapshot::ComputeWalkSince(int clock, unsigned int walkTic)
{
	const int since = (int)(short)(unsigned short)((unsigned int)clock - walkTic);
	// [Kaori-Chani] Further past than that is another stream's tic, which the catch-up soon mends.
	const bool bPast = (since < 0) && (since >= -SNAP_STALL_MOST);
	return bPast ? since : (int)(unsigned short)since;
}

int zx::netsnapshot::ComputeMirrorClock(int clock, int ticsSince, int newestTic)
{
	const int lo = newestTic - 1, hi = lo + SNAP_MS_SLACK;
	const int next = clock + ((ticsSince > 0) ? ticsSince : 0);
	if (next < lo)
		return lo;
	if (next > hi)
		return (hi > clock) ? hi : clock;
	return next;
}

int zx::netsnapshot::ComputeNewMirrorTics(int classTics, int wireTics, int ageTics)
{
	if ((wireTics == 255) || (classTics <= 0))
		return classTics;
	const int left = wireTics - ((ageTics > 0) ? ageTics : 0);
	return (left > 0) ? left : 1;
}

int zx::netsnapshot::ComputeRecordLeaves(int entryTic, int wireTics, int stateTics)
{
	if (wireTics != 255)
		return entryTic + wireTics;
	return (stateTics < 0) ? -1 : entryTic + stateTics;
}

bool zx::netsnapshot::ComputeAgreedRecordSets(int mirrorLeaves, int recordLeaves)
{
	if ((mirrorLeaves < 0) || (recordLeaves < 0))
		return false;
	const int off = mirrorLeaves - recordLeaves;
	return (off > 1) || (off < -1);
}

bool zx::netsnapshot::ComputeNewMirrorSets(bool bNew, bool bInSpawn, bool bOnState,
	int mirrorLeaves)
{
	return bNew && bInSpawn && (bOnState == false) && (mirrorLeaves < 0);
}

bool zx::netsnapshot::ComputeWireEnded(int recordLeaves, int clock, int entered)
{
	if (recordLeaves < 0)
		return false;
	return (recordLeaves <= clock) || ((recordLeaves - clock <= SNAP_MS_SLACK)
		&& (entered >= recordLeaves - SNAP_MS_SLACK) && (entered <= clock));
}

bool zx::netsnapshot::ComputeWalkFast(bool bAlwaysFast, bool bNeverFast, bool bSkillFast)
{
	if (bAlwaysFast)
		return true;
	return !bNeverFast && bSkillFast;
}

LookKeeps ComputeLookKeeps(bool keepsBoth, bool keepsSprite, bool keepsFrame)
{
	return { keepsBoth || keepsSprite, keepsBoth || keepsFrame };
}

StateLook ComputeShownLook(const StateLook &own, const LookKeeps &keeps, const StateLook &held)
{
	return { keeps.sprite ? held.sprite : own.sprite, keeps.frame ? held.frame : own.frame };
}

bool ComputeLookKept(const StateLook &own, const LookKeeps &keeps, const StateLook &shown)
{
	return (keeps.sprite || keeps.frame) && (keeps.sprite || (shown.sprite == own.sprite))
		&& (keeps.frame || (shown.frame == own.frame));
}

bool ComputeSkinKept(int stateSprite, int spawnSprite, int emptySprite, bool noSkin, bool playerBody)
{
	return (stateSprite == spawnSprite) && (stateSprite != emptySprite) && !noSkin && !playerBody;
}

unsigned char ComputeKeptRest(unsigned char rested, const StateLook &shown, const StateLook &fresh)
{
	if ((shown.sprite == fresh.sprite) && (shown.frame == fresh.frame))
		return 0;
	return (rested < SNAP_KEPT_REST) ? (unsigned char)(rested + 1) : (unsigned char)SNAP_KEPT_REST;
}
