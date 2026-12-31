#ifndef ZX_ACCOUNTSESSIONS_COMPUTE_H
#define ZX_ACCOUNTSESSIONS_COMPUTE_H

#include "features/database/computation/database_session_compute.h"

#include <map>
#include <string>
#include <vector>

namespace zx { namespace accounts {

constexpr int kSecond = 35;

// [Doruk-Aksoy] A live client answers a ping every second, so one silent for two may have crashed, and one silent for five has.
constexpr int kMaybeGoneTics = 2 * kSecond;
constexpr int kGoneTics = 5 * kSecond;

// [Doruk-Aksoy] How long a joiner waits for the server it just left to put its saves in the shared file.
constexpr int kElsewhereTics = 5 * kSecond;

// [Doruk-Aksoy] The most sv_fua_emptytics may be, since a player who comes back waits for it.
constexpr int kMaxEmptyTics = 10 * kSecond;

// [Doruk-Aksoy] What decides whether a client that proved its account comes in.
struct JoinFacts
{
	// [Doruk-Aksoy] How long the account's other connection here has sent nothing, -1 without one.
	int otherSilentTics = -1;
	// [Doruk-Aksoy] Whether the account's leave scripts here may still be saving.
	bool leaving = false;
	// [Doruk-Aksoy] Whether it was let past its address's limit (features/join-admission) and nothing of its account's makes room for it.
	bool overLimit = false;
	// [Doruk-Aksoy] Whether that was for a connection which only may be gone, so that one heard again refuses it as the limit does.
	bool early = false;
	// [Doruk-Aksoy] Whether the shared file records which server an account is on, and how asking for this one went.
	bool recorded = false;
	DatabaseSessionState session = DatabaseSessionState::None;
	int askedTics = 0;
};

enum class JoinStep
{
	Admit,
	Wait,
	ReplaceOther,
	RefuseInUse,
	Ask,
	RefuseElsewhere,
	RefuseTooMany,
};

JoinStep ComputeJoinStep(const JoinFacts &facts);

// [Doruk-Aksoy] A server's playsim once its last client left: a while longer, for the leave scripts, and then idle.
struct EmptyRun
{
	bool hadClients = false;
	int left = 0;
};

bool ComputeEmptyRunTic(EmptyRun &run, bool hasClients, int emptyTics);

// [Doruk-Aksoy] How long an account's leave scripts get before the account is given up, a second where an empty server runs none.
int ComputeLeaveTics(int emptyTics);

// [Doruk-Aksoy] Counts a tic off each account's leave time, taking out and returning those whose time is up.
std::vector<std::string> ComputeLeavesTic(std::map<std::string, int> &leaves);

}} // namespace zx::accounts

#endif
