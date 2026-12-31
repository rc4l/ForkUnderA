#ifndef ZX_ADMISSION_COMPUTE_H
#define ZX_ADMISSION_COMPUTE_H

#include <vector>

namespace zx { namespace joinadmission {

// [Doruk-Aksoy] How long a connection may go without proving its account before it gives way, in tics from its first accepted request.
constexpr int kProveTics = 10 * 35;

// [Doruk-Aksoy] One client slot as a new connection request sees it.
struct SlotFacts
{
	bool taken = false;
	bool sameHost = false;
	// [Doruk-Aksoy] Whether the request came in on this very slot.
	bool own = false;
	bool proven = false;
	// [Doruk-Aksoy] Whether it was let past the address limit, only as far as proving its account.
	bool extra = false;
	int silentTics = 0;
	int waitedTics = 0;
};

enum class Admission
{
	Normal,
	Extra,
	// [Doruk-Aksoy] An extra whose address has a connection that may be gone and is not yet; refused, it is told what it was before extras.
	EarlyExtra,
	Refuse,
};

// [Doruk-Aksoy] What the address limit (0 for none) makes of a request; a connection may be gone once silent for maybeGoneTics and is once silent for goneTics.
Admission ComputeAdmission(const std::vector<SlotFacts> &slots, int maxPerAddress, int maybeGoneTics, int goneTics);

// [Doruk-Aksoy] The slot dropped for a joiner who finds no free one, or -1: an extra at once for a normal joiner, else the oldest that did not prove its account in time.
int ComputeWhoYields(const std::vector<SlotFacts> &slots, bool joinerIsExtra);

// [Doruk-Aksoy] Whether an extra ran out of time to prove its account.
bool ComputeExtraExpired(const SlotFacts &slot);

// [Doruk-Aksoy] Whether an extra's address is over its limit without the extra itself and without the connection it would replace (-1 for none).
bool ComputeOverLimit(const std::vector<SlotFacts> &slots, int extra, int replaced, int maxPerAddress);

}} // namespace zx::joinadmission

#endif
