#include "features/database/computation/database_session_compute.h"

#include "features/database/computation/database_outbox_compute.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <sqlite3.h>
#include <string>
#include <utility>
#include <vector>

namespace zx
{

namespace
{

using Clock = std::chrono::steady_clock;

void bindText(sqlite3_stmt *statement, int index, const std::string &text)
{
	sqlite3_bind_text(statement, index, text.c_str(), -1, SQLITE_STATIC);
}

bool readOwner(DatabaseStatements &shared, const std::string &account, DatabaseSessionOwner &owner, int &code)
{
	return ComputeDatabaseRun(shared, DatabaseQuery::SessionOwner, code, [&](sqlite3_stmt *statement) { bindText(statement, 1, account); },
		[&](sqlite3_stmt *statement) {
			owner.server = ComputeDatabaseColumnText(statement, 0);
			owner.slot = sqlite3_column_int(statement, 1);
		});
}

// [Doruk-Aksoy] Holding a slot's lock proves no other server has it, so a row naming our slot is ours or a dead server's, whatever id it gives.
bool isAnothers(const DatabaseSessionOwner &owner, const DatabaseSessionOwner &self)
{
	return !owner.server.empty() && owner.server != self.server && owner.slot != self.slot;
}

DatabaseSessionResult failed(DatabaseStatements &shared, int code, std::string &error)
{
	error = ComputeDatabaseFailureText(shared.db, code);
	if (sqlite3_get_autocommit(shared.db) == 0)
		sqlite3_exec(shared.db, "ROLLBACK", nullptr, nullptr, nullptr);
	return ComputeDatabaseIsBusy(code) ? DatabaseSessionResult::Busy : DatabaseSessionResult::Failed;
}

bool waitsForBatch(const DatabaseSession &session, uint64_t applied)
{
	return session.state == DatabaseSessionState::Releasing && applied < session.after;
}

bool isSettled(const DatabaseSession &session)
{
	return session.state == DatabaseSessionState::Held || session.state == DatabaseSessionState::Unrecorded;
}

// [Doruk-Aksoy] Lines up for release every row an earlier run of this outbox left, unless its player is already back.
bool listLeftRows(DatabaseSessions &sessions, DatabaseStatements &shared, std::string &error)
{
	std::vector<std::string> left;
	int code = SQLITE_OK;
	const bool read = ComputeDatabaseRun(shared, DatabaseQuery::SessionsOf, code, [&](sqlite3_stmt *statement) {
			bindText(statement, 1, sessions.self.server);
			sqlite3_bind_int(statement, 2, sessions.self.slot);
		}, [&](sqlite3_stmt *statement) { left.push_back(ComputeDatabaseColumnText(statement, 0)); });
	if (!read && ComputeDatabaseIsBusy(code))
		return false;
	if (!read)
		error = ComputeDatabaseFailureText(shared.db, code);
	std::lock_guard<std::mutex> lock(sessions.mutex);
	DatabaseSession release;
	release.state = DatabaseSessionState::Releasing;
	release.after = sessions.listedAfter;
	for (const std::string &account : left)
		sessions.accounts.emplace(account, release);
	return true;
}

void settleRelease(DatabaseSessions &sessions, DatabaseStatements &shared, const std::string &account)
{
	int code = SQLITE_OK;
	const bool dropped = ComputeDatabaseRun(shared, DatabaseQuery::SessionDrop, code, [&](sqlite3_stmt *statement) {
		bindText(statement, 1, account);
		bindText(statement, 2, sessions.self.server);
		sqlite3_bind_int(statement, 3, sessions.self.slot);
	});
	std::lock_guard<std::mutex> lock(sessions.mutex);
	const auto found = sessions.accounts.find(account);
	// [Doruk-Aksoy] Asked for again meanwhile, so it stays and the next pass writes its row anew.
	if (found == sessions.accounts.end() || found->second.state != DatabaseSessionState::Releasing)
		return;
	if (dropped)
		sessions.accounts.erase(found);
	else
		found->second.next = Clock::now() + std::chrono::milliseconds(sessions.retryMs);
}

void settleAsk(DatabaseSessions &sessions, DatabaseStatements &shared, const std::string &account, std::string &error)
{
	std::string failure;
	const DatabaseSessionResult result = ComputeDatabaseSessionTake(shared, sessions.self, sessions.outboxStem, account, failure);
	std::lock_guard<std::mutex> lock(sessions.mutex);
	const auto found = sessions.accounts.find(account);
	// [Doruk-Aksoy] Given up meanwhile, so the next pass drops the row this one may have written.
	if (found == sessions.accounts.end() || found->second.state == DatabaseSessionState::Releasing)
		return;
	DatabaseSession &session = found->second;
	session.next = Clock::now() + std::chrono::milliseconds(sessions.retryMs);
	if (result == DatabaseSessionResult::Taken)
		session.state = DatabaseSessionState::Held;
	else if (result == DatabaseSessionResult::Elsewhere)
		session.state = DatabaseSessionState::Elsewhere;
	else if (result == DatabaseSessionResult::Failed)
	{
		session.state = DatabaseSessionState::Unrecorded;
		error = failure;
	}
}

}

DatabaseSessionResult ComputeDatabaseSessionTake(DatabaseStatements &shared, const DatabaseSessionOwner &self, const std::string &outboxStem, const std::string &account, std::string &error)
{
	int code = SQLITE_OK;
	DatabaseSessionOwner seen;
	if (!readOwner(shared, account, seen, code))
		return failed(shared, code, error);
	// [Doruk-Aksoy] A dead server's outbox stays locked here until the row is ours, so that server cannot start again in between.
	DatabaseOutbox dead;
	if (isAnothers(seen, self))
	{
		std::vector<DatabaseBatch> leftover;
		uint64_t nextSeq = 0;
		const DatabaseOutboxOpen opened = ComputeDatabaseOutboxOpen(dead, ComputeDatabaseOutboxPath(outboxStem, seen.slot), false, leftover, nextSeq);
		if (opened == DatabaseOutboxOpen::Busy)
			return DatabaseSessionResult::Elsewhere;
		if (opened == DatabaseOutboxOpen::Opened && !ComputeDatabaseOutboxApplyLeftover(shared, dead, leftover, nextSeq, error).all)
			return DatabaseSessionResult::Elsewhere;
	}
	const int begin = sqlite3_exec(shared.db, "BEGIN IMMEDIATE", nullptr, nullptr, nullptr);
	if (begin != SQLITE_OK)
		return failed(shared, begin, error);
	DatabaseSessionOwner now;
	if (!readOwner(shared, account, now, code))
		return failed(shared, code, error);
	// [Doruk-Aksoy] Another server took it between the look and the lock.
	if (isAnothers(now, self) && (now.server != seen.server || now.slot != seen.slot))
	{
		sqlite3_exec(shared.db, "ROLLBACK", nullptr, nullptr, nullptr);
		return DatabaseSessionResult::Elsewhere;
	}
	const bool put = ComputeDatabaseRun(shared, DatabaseQuery::SessionPut, code, [&](sqlite3_stmt *statement) {
		bindText(statement, 1, account);
		bindText(statement, 2, self.server);
		sqlite3_bind_int(statement, 3, self.slot);
	});
	if (!put)
		return failed(shared, code, error);
	const int commit = sqlite3_exec(shared.db, "COMMIT", nullptr, nullptr, nullptr);
	return commit == SQLITE_OK ? DatabaseSessionResult::Taken : failed(shared, commit, error);
}

void ComputeDatabaseSessionsReset(DatabaseSessions &sessions, const DatabaseSessionOwner &self, const std::string &outboxStem, uint64_t leftoverThrough)
{
	std::lock_guard<std::mutex> lock(sessions.mutex);
	sessions.self = self;
	sessions.outboxStem = outboxStem;
	sessions.accounts.clear();
	sessions.listed = false;
	sessions.listedAfter = leftoverThrough;
}

void ComputeDatabaseSessionAsk(DatabaseSessions &sessions, const std::string &account)
{
	std::lock_guard<std::mutex> lock(sessions.mutex);
	DatabaseSession &session = sessions.accounts[account];
	if (session.state == DatabaseSessionState::None || session.state == DatabaseSessionState::Releasing)
	{
		session = DatabaseSession();
		session.state = DatabaseSessionState::Asked;
	}
}

void ComputeDatabaseSessionRelease(DatabaseSessions &sessions, const std::string &account, uint64_t after)
{
	std::lock_guard<std::mutex> lock(sessions.mutex);
	DatabaseSession release;
	release.state = DatabaseSessionState::Releasing;
	release.after = after;
	sessions.accounts[account] = release;
}

DatabaseSessionState ComputeDatabaseSessionStateOf(DatabaseSessions &sessions, const std::string &account)
{
	std::lock_guard<std::mutex> lock(sessions.mutex);
	const auto found = sessions.accounts.find(account);
	return found != sessions.accounts.end() ? found->second.state : DatabaseSessionState::None;
}

std::vector<std::string> ComputeDatabaseSessionsIn(DatabaseSessions &sessions, DatabaseSessionState state)
{
	std::lock_guard<std::mutex> lock(sessions.mutex);
	std::vector<std::string> accounts;
	for (const auto &entry : sessions.accounts)
		if (entry.second.state == state)
			accounts.push_back(entry.first);
	return accounts;
}

int ComputeDatabaseSessionsWork(DatabaseSessions &sessions, DatabaseStatements &shared, uint64_t applied, std::string &error)
{
	if (!sessions.listed)
		sessions.listed = listLeftRows(sessions, shared, error);
	std::vector<std::pair<std::string, DatabaseSessionState>> due;
	{
		std::lock_guard<std::mutex> lock(sessions.mutex);
		for (const auto &entry : sessions.accounts)
			if (!isSettled(entry.second) && !waitsForBatch(entry.second, applied) && entry.second.next <= Clock::now())
				due.emplace_back(entry.first, entry.second.state);
	}
	for (const std::pair<std::string, DatabaseSessionState> &entry : due)
	{
		if (entry.second == DatabaseSessionState::Releasing)
			settleRelease(sessions, shared, entry.first);
		else
			settleAsk(sessions, shared, entry.first, error);
	}
	std::lock_guard<std::mutex> lock(sessions.mutex);
	int wait = sessions.listed ? -1 : sessions.retryMs;
	for (const auto &entry : sessions.accounts)
	{
		if (isSettled(entry.second) || waitsForBatch(entry.second, applied))
			continue;
		const int64_t left = std::chrono::duration_cast<std::chrono::milliseconds>(entry.second.next - Clock::now()).count() + 1;
		const int ms = static_cast<int>(std::max<int64_t>(left, 0));
		wait = wait < 0 ? ms : std::min(wait, ms);
	}
	return wait;
}

}
