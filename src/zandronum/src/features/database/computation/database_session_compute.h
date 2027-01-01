#ifndef ZX_DATABASE_SESSION_COMPUTE_H
#define ZX_DATABASE_SESSION_COMPUTE_H

#include "features/database/computation/database_compute.h"

#include <chrono>
#include <cstdint>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace zx
{

// [Doruk-Aksoy] The server an account's row names: its outbox's id and slot.
struct DatabaseSessionOwner
{
	std::string server;
	int slot = -1;
};

enum class DatabaseSessionResult
{
	Taken,
	// [Doruk-Aksoy] A live server has the account, or a dead one's saves could not be put in the file yet.
	Elsewhere,
	Busy,
	Failed,
};

// [Doruk-Aksoy] Puts an account on server `self`: at once when no other server has it, and after applying a dead server's saves when one died with it.
DatabaseSessionResult ComputeDatabaseSessionTake(DatabaseStatements &shared, const DatabaseSessionOwner &self, const std::string &outboxStem, const std::string &account, std::string &error);

enum class DatabaseSessionState
{
	None,
	// [Doruk-Aksoy] Asked for; no answer from the file yet.
	Asked,
	Elsewhere,
	Held,
	// [Doruk-Aksoy] The file could not record the account, so it plays unprotected rather than not at all.
	Unrecorded,
	Releasing,
};

struct DatabaseSession
{
	DatabaseSessionState state = DatabaseSessionState::None;
	// [Doruk-Aksoy] While releasing, the last batch that must be in the shared file before the row goes.
	uint64_t after = 0;
	std::chrono::steady_clock::time_point next;
};

// [Doruk-Aksoy] The accounts this server has or wants, asked for by the game thread and settled in the file by the writer's.
struct DatabaseSessions
{
	std::mutex mutex;
	DatabaseSessionOwner self;
	std::string outboxStem;
	std::map<std::string, DatabaseSession> accounts;
	// [Doruk-Aksoy] Whether the rows an earlier run of this outbox left were looked up, and the last batch it left behind.
	bool listed = false;
	uint64_t listedAfter = 0;
	int retryMs = 200;
};

void ComputeDatabaseSessionsReset(DatabaseSessions &sessions, const DatabaseSessionOwner &self, const std::string &outboxStem, uint64_t leftoverThrough);

// [Doruk-Aksoy] Asks for an account; one this server already has, or already asked for, stays as it is.
void ComputeDatabaseSessionAsk(DatabaseSessions &sessions, const std::string &account);

// [Doruk-Aksoy] Gives an account up once batch `after` is in the shared file.
void ComputeDatabaseSessionRelease(DatabaseSessions &sessions, const std::string &account, uint64_t after);

DatabaseSessionState ComputeDatabaseSessionStateOf(DatabaseSessions &sessions, const std::string &account);

std::vector<std::string> ComputeDatabaseSessionsIn(DatabaseSessions &sessions, DatabaseSessionState state);

// [Doruk-Aksoy] Settles what is due on the writer's connection, `applied` being this server's last batch in the file; returns how many ms until more is due, or -1.
int ComputeDatabaseSessionsWork(DatabaseSessions &sessions, DatabaseStatements &shared, uint64_t applied, std::string &error);

}

#endif
