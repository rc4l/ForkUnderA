#include "features/database/computation/database_writer_compute.h"

#include <algorithm>
#include <chrono>
#include <functional>
#include <mutex>
#include <sqlite3.h>
#include <string>
#include <thread>
#include <vector>

namespace zx
{

namespace
{

// [Doruk-Aksoy] Runs a write keyed by the op's namespace and key, with the value, increment or stamp its query takes.
bool keyed(DatabaseStatements &statements, DatabaseQuery query, const DatabaseOp &op, double stamp, int &code)
{
	return ComputeDatabaseRun(statements, query, code, [&](sqlite3_stmt *statement) {
		sqlite3_bind_text(statement, 1, op.ns.c_str(), -1, SQLITE_STATIC);
		sqlite3_bind_text(statement, 2, op.key.c_str(), -1, SQLITE_STATIC);
		const int stampAt = query == DatabaseQuery::SetIfNewer || query == DatabaseQuery::IncrementStamped ? 4 : 3;
		if (query == DatabaseQuery::SetIfNewer)
			sqlite3_bind_text(statement, 3, op.value.c_str(), -1, SQLITE_STATIC);
		if (query == DatabaseQuery::IncrementStamped)
			sqlite3_bind_int64(statement, 3, op.delta);
		sqlite3_bind_double(statement, stampAt, stamp);
	});
}

bool applyOp(DatabaseStatements &statements, const DatabaseOp &op, double stamp, int &code)
{
	if (op.kind == DatabaseOpKind::Delete)
		return keyed(statements, DatabaseQuery::DeleteIfOlder, op, stamp, code) && keyed(statements, DatabaseQuery::MarkDeleted, op, stamp, code);
	// [Doruk-Aksoy] A delete newer than this write already stands on the key, so the write must not bring it back.
	double marker = -1;
	if (!ComputeDatabaseRun(statements, DatabaseQuery::MarkerStamp, code, [&](sqlite3_stmt *statement) {
			sqlite3_bind_text(statement, 1, op.ns.c_str(), -1, SQLITE_STATIC);
			sqlite3_bind_text(statement, 2, op.key.c_str(), -1, SQLITE_STATIC);
		}, [&](sqlite3_stmt *statement) { marker = sqlite3_column_double(statement, 0); }))
		return false;
	if (marker > stamp)
		return true;
	const DatabaseQuery write = op.kind == DatabaseOpKind::Set ? DatabaseQuery::SetIfNewer : DatabaseQuery::IncrementStamped;
	return keyed(statements, write, op, stamp, code) && keyed(statements, DatabaseQuery::ClearMarker, op, stamp, code);
}

DatabaseApplyResult rollback(DatabaseStatements &statements, int code, std::string &error, int *failureCode)
{
	error = ComputeDatabaseFailureText(statements.db, code);
	if (failureCode != nullptr)
		*failureCode = code & 0xff;
	sqlite3_exec(statements.db, "ROLLBACK", nullptr, nullptr, nullptr);
	return ComputeDatabaseIsBusy(code) ? DatabaseApplyResult::Busy : DatabaseApplyResult::Failed;
}

// [Doruk-Aksoy] Waits out a retry, waking early to stop or for an errand; false once the writer should give up.
bool waitRetry(DatabaseWriter &writer, std::unique_lock<std::mutex> &lock, std::chrono::steady_clock::time_point until)
{
	writer.wake.wait_until(lock, until, [&writer]() { return writer.stopping || writer.nudged; });
	return !writer.stopping || std::chrono::steady_clock::now() < writer.drainUntil;
}

// [Doruk-Aksoy] Runs the errands with the writer's lock let go, and returns when they are next due, an hour off for never.
std::chrono::steady_clock::time_point runErrands(DatabaseWriter &writer, DatabaseStatements &statements, std::unique_lock<std::mutex> &lock)
{
	writer.nudged = false;
	int ms = -1;
	if (writer.errands)
	{
		lock.unlock();
		ms = writer.errands(statements, writer.applied.load());
		lock.lock();
	}
	return std::chrono::steady_clock::now() + (ms < 0 ? std::chrono::milliseconds(3600000) : std::chrono::milliseconds(ms));
}

void writerLoop(DatabaseWriter &writer)
{
	DatabaseStatements statements;
	ComputeDatabaseBind(statements, writer.db);
	auto nextMaintenance = std::chrono::steady_clock::now();
	std::unique_lock<std::mutex> lock(writer.mutex);
	for (;;)
	{
		const auto nextErrand = runErrands(writer, statements, lock);
		if (writer.maintenance && std::chrono::steady_clock::now() >= nextMaintenance)
		{
			lock.unlock();
			writer.maintenance(statements);
			++writer.maintenanceRuns;
			lock.lock();
			nextMaintenance = std::chrono::steady_clock::now() + std::chrono::milliseconds(writer.maintenanceMs);
		}
		if (writer.queue.empty())
		{
			if (writer.stopping)
				break;
			writer.wake.wait_until(lock, writer.maintenance ? std::min(nextMaintenance, nextErrand) : nextErrand,
				[&writer]() { return writer.stopping || writer.nudged || !writer.queue.empty(); });
			continue;
		}
		if (writer.stopping && std::chrono::steady_clock::now() >= writer.drainUntil)
			break;
		const DatabaseBatch batch = writer.queue.front();
		lock.unlock();
		std::string error;
		int code = SQLITE_OK;
		const DatabaseApplyResult result = ComputeDatabaseApplyBatch(statements, writer.server, batch, error, &code);
		// [Doruk-Aksoy] A full file is told apart from other failures, with its page use, for the store's repeated warning.
		if (code == SQLITE_FULL)
		{
			int64_t pages = 0, maxPages = 0, pageSize = 0;
			ComputeDatabasePageUse(statements, pages, maxPages, pageSize);
			writer.filePages = pages;
			writer.fileMaxPages = maxPages;
			writer.filePageSize = pageSize;
		}
		lock.lock();
		if (result == DatabaseApplyResult::Applied || result == DatabaseApplyResult::AlreadyApplied)
		{
			writer.queue.pop_front();
			writer.applied = batch.seq;
			writer.lastFailureCode = 0;
			continue;
		}
		writer.lastFailureCode = code;
		const bool busy = result == DatabaseApplyResult::Busy;
		++(busy ? writer.busyRetries : writer.failures);
		if (!busy)
			writer.lastError = error;
		const auto retryAt = std::chrono::steady_clock::now() + std::chrono::milliseconds(busy ? writer.retryMs : writer.failedRetryMs);
		if (!waitRetry(writer, lock, std::min(retryAt, nextErrand)))
			break;
	}
	lock.unlock();
	ComputeDatabaseBind(statements, nullptr);
}

}

DatabaseApplyResult ComputeDatabaseApplyBatch(DatabaseStatements &statements, const std::string &server, const DatabaseBatch &batch, std::string &error, int *failureCode)
{
	error.clear();
	if (failureCode != nullptr)
		*failureCode = SQLITE_OK;
	const int begin = sqlite3_exec(statements.db, "BEGIN IMMEDIATE", nullptr, nullptr, nullptr);
	if (begin != SQLITE_OK)
	{
		error = ComputeDatabaseFailureText(statements.db, begin);
		if (failureCode != nullptr)
			*failureCode = begin & 0xff;
		return ComputeDatabaseIsBusy(begin) ? DatabaseApplyResult::Busy : DatabaseApplyResult::Failed;
	}
	int code = SQLITE_OK;
	// [Doruk-Aksoy] Marks the transaction as the queue's, so the stock-delete trigger leaves this batch's own stamped markers alone.
	if (!ComputeDatabaseRun(statements, DatabaseQuery::WritingBegin, code, [](sqlite3_stmt *) {}))
		return rollback(statements, code, error, failureCode);
	int64_t done = 0;
	const auto bindServer = [&server](sqlite3_stmt *statement) { sqlite3_bind_text(statement, 1, server.c_str(), -1, SQLITE_STATIC); };
	if (!ComputeDatabaseRun(statements, DatabaseQuery::AppliedSeq, code, bindServer, [&done](sqlite3_stmt *statement) { done = sqlite3_column_int64(statement, 0); }))
		return rollback(statements, code, error, failureCode);
	const bool already = done >= static_cast<int64_t>(batch.seq);
	if (!already)
	{
		for (const DatabaseOp &op : batch.ops)
			if (!applyOp(statements, op, batch.stamp, code))
				return rollback(statements, code, error, failureCode);
		const auto bindApplied = [&](sqlite3_stmt *statement) {
			bindServer(statement);
			sqlite3_bind_int64(statement, 2, static_cast<int64_t>(batch.seq));
		};
		if (!ComputeDatabaseRun(statements, DatabaseQuery::SetApplied, code, bindApplied))
			return rollback(statements, code, error, failureCode);
	}
	if (!ComputeDatabaseRun(statements, DatabaseQuery::WritingEnd, code, [](sqlite3_stmt *) {}))
		return rollback(statements, code, error, failureCode);
	const int commit = sqlite3_exec(statements.db, "COMMIT", nullptr, nullptr, nullptr);
	if (commit != SQLITE_OK)
		return rollback(statements, commit, error, failureCode);
	return already ? DatabaseApplyResult::AlreadyApplied : DatabaseApplyResult::Applied;
}

bool ComputeDatabasePruneMarkers(DatabaseStatements &statements, double before)
{
	DatabaseStatementUse use(ComputeDatabaseStatement(statements, DatabaseQuery::PruneMarkers));
	if (use.statement == nullptr)
		return false;
	sqlite3_bind_double(use.statement, 1, before);
	return sqlite3_step(use.statement) == SQLITE_DONE;
}

DatabaseWriter::~DatabaseWriter()
{
	ComputeDatabaseWriterStop(*this, 0);
}

bool ComputeDatabaseWriterStart(DatabaseWriter &writer, const char *path, const std::string &server, const std::vector<std::string> &pragmas, int busyTimeoutMs)
{
	ComputeDatabaseWriterStop(writer, 0);
	if (sqlite3_open_v2(path, &writer.db, SQLITE_OPEN_READWRITE, nullptr) != SQLITE_OK)
	{
		sqlite3_close(writer.db);
		writer.db = nullptr;
		return false;
	}
	sqlite3_busy_timeout(writer.db, busyTimeoutMs);
	for (const std::string &pragma : pragmas)
		sqlite3_exec(writer.db, pragma.c_str(), nullptr, nullptr, nullptr);
	writer.server = server;
	writer.stopping = false;
	writer.nudged = false;
	writer.lastError.clear();
	writer.applied = 0;
	writer.lastFailureCode = 0;
	writer.busyRetries = 0;
	writer.failures = 0;
	writer.maintenanceRuns = 0;
	writer.thread = std::thread(writerLoop, std::ref(writer));
	return true;
}

void ComputeDatabaseWriterPush(DatabaseWriter &writer, const std::vector<DatabaseBatch> &batches)
{
	if (batches.empty())
		return;
	{
		std::lock_guard<std::mutex> lock(writer.mutex);
		writer.queue.insert(writer.queue.end(), batches.begin(), batches.end());
	}
	writer.wake.notify_all();
}

void ComputeDatabaseWriterNudge(DatabaseWriter &writer)
{
	{
		std::lock_guard<std::mutex> lock(writer.mutex);
		writer.nudged = true;
	}
	writer.wake.notify_all();
}

size_t ComputeDatabaseWriterQueued(DatabaseWriter &writer)
{
	std::lock_guard<std::mutex> lock(writer.mutex);
	return writer.queue.size();
}

std::string ComputeDatabaseWriterLastError(DatabaseWriter &writer)
{
	std::lock_guard<std::mutex> lock(writer.mutex);
	return writer.lastError;
}

bool ComputeDatabaseWriterStop(DatabaseWriter &writer, int drainMs)
{
	if (writer.thread.joinable())
	{
		{
			std::lock_guard<std::mutex> lock(writer.mutex);
			writer.stopping = true;
			writer.drainUntil = std::chrono::steady_clock::now() + std::chrono::milliseconds(drainMs > 0 ? drainMs : 0);
		}
		writer.wake.notify_all();
		writer.thread.join();
	}
	sqlite3_close(writer.db);
	writer.db = nullptr;
	std::lock_guard<std::mutex> lock(writer.mutex);
	const bool drained = writer.queue.empty();
	writer.queue.clear();
	return drained;
}

}
