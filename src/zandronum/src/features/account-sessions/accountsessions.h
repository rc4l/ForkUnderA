#ifndef ZX_ACCOUNTSESSIONS_H
#define ZX_ACCOUNTSESSIONS_H

#include <string>

namespace zx { namespace accounts {

// [Doruk-Aksoy] A client proved it owns `account`; it plays once Answer or a later Tick lets it in.
void Proven(int client, const std::string &account);

// [Doruk-Aksoy] Whether a client proved an account that it is not let in on yet.
bool IsWaiting(int client);

// [Doruk-Aksoy] Lets a waiting client in, refuses it or keeps it waiting; `levelMatches` is what its level checksum came to.
void Answer(int client, bool levelMatches);

// [Doruk-Aksoy] A connection ended or starts over; `spawned` when its leave scripts now run.
void Left(int client, bool spawned);

// [Doruk-Aksoy] The old level's scripts are gone, so nothing is left to run or wait for.
void LevelChanged();

// [Doruk-Aksoy] Whether the server's playsim runs this tic; asked once a tic.
bool PlaysimRuns(bool hasClients);

void Tick();

}} // namespace zx::accounts

#endif
