// [Doruk-Aksoy] features/tic-pain: PainThreshold judged once a tic, against all the damage an actor took in it.
#ifndef ZX_TICPAIN_H
#define ZX_TICPAIN_H

#include "name.h"

class AActor;

namespace zx { namespace ticpain {

// [Doruk-Aksoy] What P_DamageMobj knows of a hit the tic's end needs.
struct HitPain
{
	int damage;
	FName mod;			// what its pain chance is looked up by
	FName stateType;	// what its pain state is looked up by, its PainType when it has one
	bool painful;		// it may hurt at all
	bool flinched;		// it hurt already (+FORCEPAIN)
	bool fightsBack;	// its victim may strike back at once (MF_JUSTHIT)
};

// [Doruk-Aksoy] Whether a victim's hits wait for the tic's end.
bool Waits(const AActor *victim);

// [Doruk-Aksoy] Keeps a hit a waiting victim lived through, on the machine that plays the game only.
void NoteHit(AActor *victim, const HitPain &hit);

// [Doruk-Aksoy] Judges every waiting victim's tic once, after the thinkers.
void EndOfTic();

// [Doruk-Aksoy] Drops a destroyed actor's hits.
void Forget(const AActor *victim);

} }

#endif
