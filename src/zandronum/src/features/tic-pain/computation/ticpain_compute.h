// [Doruk-Aksoy] features/tic-pain: PainThreshold judged once a tic, against all the damage an actor took in it.
#ifndef ZX_TICPAIN_COMPUTE_H
#define ZX_TICPAIN_COMPUTE_H

#include <cstddef>
#include <vector>

namespace zx { namespace ticpain {

// [Doruk-Aksoy] One hit an actor with a PainThreshold lived through this tic.
struct TicHit
{
	const void *victim;	// null once the actor is gone
	int threshold;		// the victim's PainThreshold as the tic ends
	int damage;
	bool painful;		// false for a hit that may not hurt (+PAINLESS, DMG_NO_PAIN), whose damage still counts
	bool flinched;		// it hurt at once (+FORCEPAIN), so the tic is owed no pain
};

// [Doruk-Aksoy] Whether an actor's hits wait for the tic's end instead of each running the pain chance as it lands.
bool ComputeWaitsForTic(int threshold);

// [Doruk-Aksoy] The hit each victim owed a pain chance feels, its hardest painful one, the first victim hit first.
std::vector<size_t> ComputeTicPains(const std::vector<TicHit> &hits);

} }

#endif
