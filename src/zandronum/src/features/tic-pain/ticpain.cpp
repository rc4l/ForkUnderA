// [Doruk-Aksoy] features/tic-pain: PainThreshold judged once a tic, against all the damage an actor took in it.
#include "features/tic-pain/ticpain.h"

#include <cstddef>
#include <vector>

#include "actor.h"
#include "p_local.h"
#include "features/net-session/netrole.h"
#include "features/tic-pain/computation/ticpain_compute.h"

namespace zx { namespace ticpain {

namespace {

struct Noted
{
	AActor *victim;
	HitPain hit;
};

// [Doruk-Aksoy] This tic's hits, and those being judged, since a pain state may deal damage that belongs to the next tic.
std::vector<Noted> g_noted, g_judged;

void ForgetIn(std::vector<Noted> &list, const AActor *victim)
{
	for (Noted &n : list)
	{
		if (n.victim == victim)
			n.victim = NULL;
	}
}

}

bool Waits(const AActor *victim)
{
	return ComputeWaitsForTic(victim->PainThreshold);
}

void NoteHit(AActor *victim, const HitPain &hit)
{
	g_noted.push_back({ victim, hit });
}

void EndOfTic()
{
	if (g_noted.empty())
		return;
	g_judged.swap(g_noted);
	std::vector<TicHit> hits;
	hits.reserve(g_judged.size());
	for (const Noted &n : g_judged)
		hits.push_back({ n.victim, n.victim != NULL ? n.victim->PainThreshold : 0, n.hit.damage, n.hit.painful, n.hit.flinched });
	for (size_t i : ComputeTicPains(hits))
	{
		// [Doruk-Aksoy] Read again, as an earlier victim's pain state may have destroyed this one.
		AActor *victim = g_judged[i].victim;
		if (victim == NULL || (victim->flags & MF_SKULLFLY))
			continue;
		const HitPain &hit = g_judged[i].hit;
		bool felt = false;
		P_TriggerPainChance(victim, hit.mod, false, zx::net::IsServer(), hit.stateType, &felt);
		if (felt && hit.fightsBack && g_judged[i].victim != NULL)
			victim->flags |= MF_JUSTHIT;
	}
	g_judged.clear();
}

void Forget(const AActor *victim)
{
	if (g_noted.empty() && g_judged.empty())
		return;
	ForgetIn(g_noted, victim);
	ForgetIn(g_judged, victim);
}

} }
