#include "features/database/computation/database_session_compute.h"

#include "features/database/computation/database_outbox_compute.h"
#include "features/database/computation/database_test_support.h"

#include <gtest/gtest.h>

#include <atomic>
#include <cstdint>
#include <functional>
#include <sqlite3.h>
#include <string>
#include <thread>
#include <vector>

using namespace zxdbtest;

using Result = zx::DatabaseSessionResult;
using State = zx::DatabaseSessionState;

namespace
{

const zx::DatabaseSessionOwner kA = { "aaaa", 0 };
const zx::DatabaseSessionOwner kB = { "bbbb", 1 };

// [Doruk-Aksoy] A database file, a server's writing connection to it, and what an account's row says.
struct SharedFile
{
	FileDb file;
	zx::DatabaseStatements statements;
	std::string error;
	explicit SharedFile(const char *name) : file(name) { zx::ComputeDatabaseBind(statements, file.db); }
	~SharedFile() { zx::ComputeDatabaseBind(statements, nullptr); }
	std::string stem() const { return file.path.string(); }
	Result take(const zx::DatabaseSessionOwner &self, const char *account = "doom")
	{
		return zx::ComputeDatabaseSessionTake(statements, self, stem(), account, error);
	}
	std::string text(const std::string &sql)
	{
		sqlite3_stmt *statement = nullptr;
		sqlite3_prepare_v2(file.db, sql.c_str(), -1, &statement, nullptr);
		const std::string value = sqlite3_step(statement) == SQLITE_ROW ? zx::ComputeDatabaseColumnText(statement, 0) : "<none>";
		sqlite3_finalize(statement);
		return value;
	}
	std::string owner(const std::string &account = "doom") { return text("SELECT Server || ':' || Slot FROM fua_Sessions WHERE Account='" + account + "'"); }
};

// [Doruk-Aksoy] Puts `sql` where a query's prepared statement would be, with a function hook(call number) in it that answers its text, or fails when it answers null.
struct Hook
{
	std::function<const char *(int)> answer;
	int calls = 0;
	Hook(zx::DatabaseStatements &statements, zx::DatabaseQuery query, const char *sql, std::function<const char *(int)> given) : answer(given)
	{
		sqlite3_create_function(statements.db, "hook", 0, SQLITE_UTF8, this, [](sqlite3_context *context, int, sqlite3_value **) {
			Hook *hook = static_cast<Hook *>(sqlite3_user_data(context));
			const char *text = hook->answer(++hook->calls);
			if (text != nullptr)
				sqlite3_result_text(context, text, -1, SQLITE_TRANSIENT);
			else
				sqlite3_result_error(context, "hooked", -1);
		}, nullptr, nullptr);
		sqlite3_stmt *&slot = statements.prepared[static_cast<int>(query)];
		sqlite3_finalize(slot);
		sqlite3_prepare_v2(statements.db, sql, -1, &slot, nullptr);
	}
};

zx::DatabaseBatch setBatch(uint64_t seq, const char *key, const char *value)
{
	zx::DatabaseBatch batch;
	batch.seq = seq;
	batch.stamp = 1000.0 + static_cast<double>(seq);
	batch.ops.push_back(zx::ComputeDatabaseSetOp("ns", key, value));
	return batch;
}

// [Doruk-Aksoy] Another server's outbox at slot 0, held open as a live process holds it, with a row for `account` in the file.
struct Rival
{
	zx::DatabaseOutbox outbox;
	explicit Rival(SharedFile &shared, const char *account = "doom")
	{
		std::vector<zx::DatabaseBatch> leftover;
		uint64_t nextSeq = 0;
		EXPECT_EQ(zx::ComputeDatabaseOutboxOpen(outbox, zx::ComputeDatabaseOutboxPath(shared.stem(), 0), true, leftover, nextSeq), zx::DatabaseOutboxOpen::Opened);
		EXPECT_EQ(shared.take({ outbox.server, 0 }, account), Result::Taken);
	}
	void die() { zx::ComputeDatabaseOutboxClose(outbox); }
};

}

TEST(DatabaseSessionTake, AFreeAccountOrOurOwnIsTakenAtOnce)
{
	ZX_REQUIRE_FILE_DATABASES();
	SharedFile shared("session_free");
	EXPECT_EQ(shared.take(kA), Result::Taken);
	EXPECT_EQ(shared.owner(), "aaaa:0");
	EXPECT_EQ(shared.take(kA), Result::Taken);
	EXPECT_EQ(shared.owner(), "aaaa:0");
}

// [Doruk-Aksoy] Holding slot 0 proves the server that wrote the row is gone, though it had another id.
TEST(DatabaseSessionTake, ARowNamingOurOwnSlotIsStale)
{
	ZX_REQUIRE_FILE_DATABASES();
	SharedFile shared("session_slot");
	ASSERT_EQ(shared.take({ "older", 0 }), Result::Taken);
	EXPECT_EQ(shared.take(kA), Result::Taken);
	EXPECT_EQ(shared.owner(), "aaaa:0");
}

TEST(DatabaseSessionTake, ALiveServerKeepsItsAccountAndADeadOneGivesItUpWithItsSaves)
{
	ZX_REQUIRE_FILE_DATABASES();
	SharedFile shared("session_rival");
	Rival rival(shared);
	ASSERT_TRUE(zx::ComputeDatabaseOutboxAppend(rival.outbox, { setBatch(1, "hero", "level 9"), setBatch(2, "hero", "level 10") }, 3, 0));
	const std::string held = shared.owner();
	EXPECT_EQ(shared.take(kB), Result::Elsewhere);
	EXPECT_EQ(shared.owner(), held);
	rival.die();
	EXPECT_EQ(shared.take(kB), Result::Taken);
	EXPECT_EQ(shared.owner(), "bbbb:1");
	EXPECT_EQ(shared.text("SELECT Value FROM Zandronum WHERE KeyName='hero'"), "level 10");
}

TEST(DatabaseSessionTake, ADeadServerWithNoOutboxLeftBlocksNobody)
{
	ZX_REQUIRE_FILE_DATABASES();
	SharedFile shared("session_deleted");
	ASSERT_EQ(shared.take({ "gone", 3 }), Result::Taken);
	EXPECT_EQ(shared.take(kB), Result::Taken);
	EXPECT_EQ(shared.owner(), "bbbb:1");
}

// [Doruk-Aksoy] Letting the player in before the dead server's saves are in the file would load an older character.
TEST(DatabaseSessionTake, ADeadServersSavesThatCannotBeAppliedKeepTheAccountBack)
{
	ZX_REQUIRE_FILE_DATABASES();
	SharedFile shared("session_stuck");
	Rival rival(shared);
	ASSERT_TRUE(zx::ComputeDatabaseOutboxAppend(rival.outbox, { setBatch(1, "hero", "level 9") }, 2, 0));
	rival.die();
	exec(shared.file.db, "CREATE TRIGGER refuse BEFORE INSERT ON Zandronum BEGIN SELECT RAISE(ABORT, 'no room'); END");
	EXPECT_EQ(shared.take(kB), Result::Elsewhere);
	exec(shared.file.db, "DROP TRIGGER refuse");
	EXPECT_EQ(shared.take(kB), Result::Taken);
	EXPECT_EQ(shared.text("SELECT Value FROM Zandronum WHERE KeyName='hero'"), "level 9");
}

TEST(DatabaseSessionTake, ALockedFileIsBusyAndABrokenOneFails)
{
	ZX_REQUIRE_FILE_DATABASES();
	SharedFile shared("session_errors");
	sqlite3 *other = nullptr;
	sqlite3_open(shared.stem().c_str(), &other);
	exec(other, "BEGIN IMMEDIATE");
	EXPECT_EQ(shared.take(kA), Result::Busy);
	exec(other, "COMMIT");
	sqlite3_close(other);
	poison(shared.statements, zx::DatabaseQuery::SessionPut);
	EXPECT_EQ(shared.take(kA), Result::Failed);
	EXPECT_NE(shared.error, "");
	EXPECT_NE(sqlite3_get_autocommit(shared.file.db), 0);
	zx::ComputeDatabaseBind(shared.statements, shared.file.db);
	sqlite3_commit_hook(shared.file.db, [](void *) { return 1; }, nullptr);
	EXPECT_EQ(shared.take(kA), Result::Failed);
	sqlite3_commit_hook(shared.file.db, nullptr, nullptr);
	EXPECT_EQ(shared.owner(), "<none>");
	zx::ComputeDatabaseBind(shared.statements, shared.file.db);
	exec(shared.file.db, "DROP TABLE fua_Sessions");
	EXPECT_EQ(shared.take(kA), Result::Failed);
	EXPECT_NE(shared.error.find("fua_Sessions"), std::string::npos);
}

TEST(DatabaseSessionTake, AServerThatGetsInBetweenTheLookAndTheLockKeepsTheAccount)
{
	ZX_REQUIRE_FILE_DATABASES();
	SharedFile shared("session_between");
	Hook hook(shared.statements, zx::DatabaseQuery::SessionOwner, "SELECT hook(), 5", [](int call) { return call == 1 ? "" : "cccc"; });
	EXPECT_EQ(shared.take(kA), Result::Elsewhere);
	EXPECT_NE(sqlite3_get_autocommit(shared.file.db), 0);
	EXPECT_EQ(shared.owner(), "<none>");
	hook.calls = 0;
	hook.answer = [](int call) { return call == 1 ? "" : nullptr; };
	EXPECT_EQ(shared.take(kA), Result::Failed);
	EXPECT_NE(sqlite3_get_autocommit(shared.file.db), 0);
}

// [Doruk-Aksoy] Two live servers asking at the same moment, over and over: one gets the account each time, never both and never neither.
TEST(DatabaseSessionTake, OfTwoServersAskingAtOnceExactlyOneGetsTheAccount)
{
	ZX_REQUIRE_FILE_DATABASES();
	SharedFile shared("session_race");
	zx::DatabaseOutbox outboxes[2];
	std::vector<zx::DatabaseBatch> leftover;
	uint64_t nextSeq = 0;
	for (int i = 0; i < 2; ++i)
		ASSERT_EQ(zx::ComputeDatabaseOutboxOpen(outboxes[i], zx::ComputeDatabaseOutboxPath(shared.stem(), i), true, leftover, nextSeq), zx::DatabaseOutboxOpen::Opened);
	const int rounds = 40;
	std::vector<int> taken[2] = { std::vector<int>(rounds), std::vector<int>(rounds) };
	std::atomic<int> ready{0};
	std::vector<std::thread> servers;
	for (int i = 0; i < 2; ++i)
		servers.emplace_back([&, i]() {
			sqlite3 *db = nullptr;
			sqlite3_open(shared.stem().c_str(), &db);
			sqlite3_busy_timeout(db, 5000);
			{
				zx::DatabaseStatements statements;
				zx::ComputeDatabaseBind(statements, db);
				std::string error;
				for (int round = 0; round < rounds; ++round)
				{
					++ready;
					while (ready.load() < 2 * (round + 1))
						std::this_thread::yield();
					taken[i][round] = zx::ComputeDatabaseSessionTake(statements, { outboxes[i].server, i }, shared.stem(), "round" + std::to_string(round), error) == Result::Taken ? 1 : 0;
				}
			}
			sqlite3_close(db);
		});
	for (std::thread &server : servers)
		server.join();
	for (int round = 0; round < rounds; ++round)
	{
		EXPECT_EQ(taken[0][round] + taken[1][round], 1) << round;
		const int winner = taken[0][round] != 0 ? 0 : 1;
		EXPECT_EQ(shared.owner("round" + std::to_string(round)), outboxes[winner].server + ":" + std::to_string(winner));
	}
}

namespace
{

struct Book
{
	SharedFile shared;
	zx::DatabaseSessions sessions;
	std::string error;
	explicit Book(const char *name, const zx::DatabaseSessionOwner &self = kB, uint64_t leftoverThrough = 0) : shared(name)
	{
		zx::ComputeDatabaseSessionsReset(sessions, self, shared.stem(), leftoverThrough);
		sessions.retryMs = 0;
	}
	int work(uint64_t applied = 0) { return zx::ComputeDatabaseSessionsWork(sessions, shared.statements, applied, error); }
	State state(const char *account = "doom") { return zx::ComputeDatabaseSessionStateOf(sessions, account); }
};

}

TEST(DatabaseSessions, AnAccountIsAskedForHeldAndGivenUpBehindItsSaves)
{
	ZX_REQUIRE_FILE_DATABASES();
	Book book("book_cycle");
	EXPECT_EQ(book.state(), State::None);
	zx::ComputeDatabaseSessionAsk(book.sessions, "doom");
	EXPECT_EQ(book.state(), State::Asked);
	EXPECT_EQ(book.work(), -1);
	EXPECT_EQ(book.state(), State::Held);
	EXPECT_EQ(book.shared.owner(), "bbbb:1");
	EXPECT_EQ(zx::ComputeDatabaseSessionsIn(book.sessions, State::Held), (std::vector<std::string>{ "doom" }));
	EXPECT_TRUE(zx::ComputeDatabaseSessionsIn(book.sessions, State::Elsewhere).empty());
	zx::ComputeDatabaseSessionAsk(book.sessions, "doom");
	EXPECT_EQ(book.state(), State::Held);
	zx::ComputeDatabaseSessionRelease(book.sessions, "doom", 7);
	EXPECT_EQ(book.work(6), -1);
	EXPECT_EQ(book.state(), State::Releasing);
	EXPECT_EQ(book.shared.owner(), "bbbb:1");
	EXPECT_EQ(book.work(7), -1);
	EXPECT_EQ(book.state(), State::None);
	EXPECT_EQ(book.shared.owner(), "<none>");
	EXPECT_EQ(book.error, "");
}

TEST(DatabaseSessions, AnAccountElsewhereIsTriedAgainUntilItsServerIsGone)
{
	ZX_REQUIRE_FILE_DATABASES();
	Book book("book_elsewhere");
	Rival rival(book.shared);
	const std::string held = book.shared.owner();
	zx::ComputeDatabaseSessionAsk(book.sessions, "doom");
	book.sessions.retryMs = 60000;
	const int wait = book.work();
	EXPECT_GT(wait, 50000);
	EXPECT_LE(wait, 60001);
	EXPECT_EQ(book.state(), State::Elsewhere);
	// [Doruk-Aksoy] Not due yet, so the next pass leaves it alone.
	rival.die();
	EXPECT_GT(book.work(), 0);
	EXPECT_EQ(book.shared.owner(), held);
	// [Doruk-Aksoy] Giving up what another server had leaves that server's row.
	zx::ComputeDatabaseSessionRelease(book.sessions, "doom", 0);
	EXPECT_EQ(book.work(), -1);
	EXPECT_EQ(book.shared.owner(), held);
	zx::ComputeDatabaseSessionAsk(book.sessions, "doom");
	EXPECT_EQ(book.work(), -1);
	EXPECT_EQ(book.state(), State::Held);
}

TEST(DatabaseSessions, RowsFromBeforeACrashGoOnceTheLeftoversAreInTheFile)
{
	ZX_REQUIRE_FILE_DATABASES();
	Book book("book_restart", kB, 4);
	ASSERT_EQ(book.shared.take(kB, "gone"), Result::Taken);
	ASSERT_EQ(book.shared.take(kB, "back"), Result::Taken);
	ASSERT_EQ(book.shared.take({ "older", 1 }, "stale"), Result::Taken);
	ASSERT_EQ(book.shared.take({ "cccc", 2 }, "theirs"), Result::Taken);
	zx::ComputeDatabaseSessionAsk(book.sessions, "back");
	book.work(3);
	EXPECT_EQ(book.state("back"), State::Held);
	EXPECT_EQ(book.shared.owner("gone"), "bbbb:1");
	book.work(4);
	EXPECT_EQ(book.shared.owner("gone"), "<none>");
	EXPECT_EQ(book.shared.owner("stale"), "<none>");
	EXPECT_EQ(book.shared.owner("back"), "bbbb:1");
	EXPECT_EQ(book.shared.owner("theirs"), "cccc:2");
}

TEST(DatabaseSessions, ALockedFileKeepsEverythingWaiting)
{
	ZX_REQUIRE_FILE_DATABASES();
	Book book("book_locked");
	// [Doruk-Aksoy] On the rollback journal an exclusive lock stops readers too.
	exec(book.shared.file.db, "PRAGMA journal_mode=DELETE");
	ASSERT_EQ(book.shared.take(kB, "left"), Result::Taken);
	sqlite3 *other = nullptr;
	sqlite3_open(book.shared.stem().c_str(), &other);
	exec(other, "BEGIN EXCLUSIVE");
	zx::ComputeDatabaseSessionAsk(book.sessions, "doom");
	book.sessions.retryMs = 5;
	EXPECT_GE(book.work(), 0);
	EXPECT_FALSE(book.sessions.listed);
	EXPECT_EQ(book.state(), State::Asked);
	exec(other, "COMMIT");
	sqlite3_close(other);
	EXPECT_TRUE(waitFor([&]() { return book.work() == -1; }));
	EXPECT_EQ(book.state(), State::Held);
	EXPECT_EQ(book.shared.owner("left"), "<none>");
	EXPECT_EQ(book.error, "");
}

TEST(DatabaseSessions, AFileThatCannotRecordAccountsLetsThemPlayAndSaysSo)
{
	ZX_REQUIRE_FILE_DATABASES();
	Book book("book_broken");
	exec(book.shared.file.db, "DROP TABLE fua_Sessions");
	EXPECT_EQ(book.work(), -1);
	EXPECT_NE(book.error.find("fua_Sessions"), std::string::npos);
	EXPECT_TRUE(book.sessions.listed);
	book.error.clear();
	zx::ComputeDatabaseSessionAsk(book.sessions, "doom");
	EXPECT_EQ(book.work(), -1);
	EXPECT_EQ(book.state(), State::Unrecorded);
	EXPECT_NE(book.error, "");
}

TEST(DatabaseSessions, ARowThatCannotBeDroppedIsTriedAgain)
{
	ZX_REQUIRE_FILE_DATABASES();
	Book book("book_drop");
	zx::ComputeDatabaseSessionAsk(book.sessions, "doom");
	book.work();
	zx::ComputeDatabaseSessionRelease(book.sessions, "doom", 0);
	poison(book.shared.statements, zx::DatabaseQuery::SessionDrop);
	EXPECT_GE(book.work(), 0);
	EXPECT_EQ(book.state(), State::Releasing);
	zx::ComputeDatabaseBind(book.shared.statements, book.shared.file.db);
	EXPECT_TRUE(waitFor([&]() { return book.work() == -1; }));
	EXPECT_EQ(book.shared.owner(), "<none>");
}

// [Doruk-Aksoy] The game thread can change its mind while the writer is in the middle of the file.
TEST(DatabaseSessions, ACallMadeWhileTheFileIsWrittenWins)
{
	ZX_REQUIRE_FILE_DATABASES();
	Book book("book_changed");
	book.work();
	{
		Hook hook(book.shared.statements, zx::DatabaseQuery::SessionPut, "INSERT INTO fua_Sessions VALUES(?1,?2 || hook(),?3)", [&](int) {
			zx::ComputeDatabaseSessionRelease(book.sessions, "doom", 0);
			return "";
		});
		zx::ComputeDatabaseSessionAsk(book.sessions, "doom");
		EXPECT_EQ(book.work(), 0);
		EXPECT_EQ(book.state(), State::Releasing);
		EXPECT_EQ(book.shared.owner(), "bbbb:1");
		EXPECT_EQ(book.work(), -1);
		EXPECT_EQ(book.shared.owner(), "<none>");
	}
	zx::ComputeDatabaseBind(book.shared.statements, book.shared.file.db);
	zx::ComputeDatabaseSessionAsk(book.sessions, "doom");
	book.work();
	{
		Hook hook(book.shared.statements, zx::DatabaseQuery::SessionDrop, "DELETE FROM fua_Sessions WHERE Account=?1 AND hook()=''", [&](int) {
			zx::ComputeDatabaseSessionAsk(book.sessions, "doom");
			return "";
		});
		zx::ComputeDatabaseSessionRelease(book.sessions, "doom", 0);
		EXPECT_EQ(book.work(), 0);
		EXPECT_EQ(book.state(), State::Asked);
	}
	zx::ComputeDatabaseBind(book.shared.statements, book.shared.file.db);
	EXPECT_EQ(book.work(), -1);
	EXPECT_EQ(book.state(), State::Held);
	EXPECT_EQ(book.shared.owner(), "bbbb:1");
}
