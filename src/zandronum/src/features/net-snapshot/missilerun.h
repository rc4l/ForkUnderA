// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: missilerun.h
//
// Description: A level-3 player's missile run through the tics its shooter was behind,
// with the other players where the shooter's screen had them (sv_unlaggedmissiles).
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_MISSILERUN_H__
#define __SNAP_MISSILERUN_H__

class AActor;
class DThinker;

namespace zx { namespace netsnapshot {

// [Kaori-Chani] What an action function's flags ask of the missiles it fires, until it returns:
// no extra tics (_NOUNLAGGED), or to run them on past its death (_UNLAGDEATH).
class ShotOptions
{
public:
	ShotOptions(bool bNoUnlagged, bool bUnlagDeath);
	~ShotOptions();
	ShotOptions(const ShotOptions &) = delete;
	ShotOptions &operator=(const ShotOptions &) = delete;

private:
	const bool	bWasNone, bWasDeath;
};

// [Kaori-Chani] Whether a missile fired now may be run at all, by the setting and those flags, and
// whether on past its death.
bool ShotRuns();
bool ShotRunsOn();

// [Kaori-Chani] A missile at its muzzle with its shooter set: plans its extra tics, and until this
// goes out of scope has the world as the shooter drew it, for the check that it fits there.
class MissileLaunch
{
public:
	explicit MissileLaunch(AActor* pMissile);
	~MissileLaunch();
	MissileLaunch(const MissileLaunch &) = delete;
	MissileLaunch &operator=(const MissileLaunch &) = delete;

private:
	bool	bRewound;
};

// [Kaori-Chani] Plans them alone, for a missile spawned where nothing checks that it fits.
void PlanMissileRun(AActor* pMissile);

// [Kaori-Chani] A new thinker's first tick: runs a planned missile's extra tics before it.
void RunMissileTics(DThinker* pThinker);

// [Kaori-Chani] The tic `pActor` is on: gametic, or for a missile in an extra tic that one.
int ActorTic(const AActor* pActor);

}} // namespace zx::netsnapshot

#endif // __SNAP_MISSILERUN_H__
