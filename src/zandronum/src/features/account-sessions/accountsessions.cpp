// [Doruk-Aksoy] One account in one place, and time for a leaving player's scripts to save (README.md).

#include "features/account-sessions/accountsessions.h"

#include "features/account-sessions/computation/accountsessions_compute.h"
#include "features/join-admission/joinadmission.h"

#include "c_cvars.h"
#include "doomstat.h"
#include "doomtype.h"
#include "network.h"
#include "network_enums.h"
#include "sv_main.h"
#include "za_database.h"

#include <map>
#include <string>

// [Doruk-Aksoy] How many tics the game goes on after the last client leaves, so that DISCONNECT scripts save; 0 stops at once, as Zandronum does.
CUSTOM_CVAR(Int, sv_fua_emptytics, 35, CVAR_ARCHIVE | CVAR_NOSETBYACS)
{
	if (self < 0)
		self = 0;
	else if (self > zx::accounts::kMaxEmptyTics)
		self = zx::accounts::kMaxEmptyTics;
}

namespace zx { namespace accounts {

namespace
{

struct Slot
{
	std::string account;
	bool waiting = false;
	bool levelMatches = false;
	int askedAt = -1;
};

Slot g_slots[MAXPLAYERS];
std::map<std::string, int> g_leaves;
EmptyRun g_emptyRun;
int g_databaseOpenings = 0;

// [Doruk-Aksoy] The other slot with this account, playing or waiting, or -1.
int OtherSlot(int client, bool waiting)
{
	for (int i = 0; i < MAXPLAYERS; ++i)
		if (i != client && g_slots[i].waiting == waiting && g_slots[i].account == g_slots[client].account)
			return i;
	return -1;
}

bool IsUsedHere(const std::string &account)
{
	for (const Slot &slot : g_slots)
		if (slot.account == account)
			return true;
	return g_leaves.count(account) != 0;
}

JoinFacts FactsOf(int client, int other)
{
	const Slot &slot = g_slots[client];
	JoinFacts facts;
	if (other >= 0)
		facts.otherSilentTics = gametic - static_cast<int>(SERVER_GetClient(other)->ulLastCommandTic);
	facts.overLimit = joinadmission::OverLimit(client, other);
	facts.early = joinadmission::IsEarlyExtra(client);
	facts.leaving = g_leaves.count(slot.account) != 0;
	facts.recorded = DATABASE_RecordsAccounts();
	facts.session = DATABASE_AccountState(slot.account);
	facts.askedTics = slot.askedAt >= 0 ? gametic - slot.askedAt : 0;
	return facts;
}

void Admit(int client)
{
	Slot &slot = g_slots[client];
	slot.waiting = false;
	joinadmission::LetIn(client);
	SERVER_GetClient(client)->username = slot.account.c_str();
	SERVER_GetClient(client)->loggedIn = true;
	SERVER_FinishLevelAuthentication(client, slot.levelMatches);
}

void Step(int client)
{
	Slot &slot = g_slots[client];
	const int other = OtherSlot(client, false);
	switch (ComputeJoinStep(FactsOf(client, other)))
	{
	case JoinStep::Admit:
		Admit(client);
		break;
	case JoinStep::Wait:
		break;
	case JoinStep::ReplaceOther:
		Printf("%s stopped answering and is joining again; the old connection is dropped.\n", players[other].userinfo.GetName());
		SERVER_DisconnectClient(other, true, true, LEAVEREASON_TIMEOUT);
		break;
	case JoinStep::RefuseInUse:
		SERVER_ClientError(client, NETWORK_ERRORCODE_IDENTITYINUSE);
		break;
	case JoinStep::Ask:
		DATABASE_AskAccount(slot.account);
		if (slot.askedAt < 0)
			slot.askedAt = gametic;
		break;
	case JoinStep::RefuseElsewhere:
		SERVER_ClientError(client, NETWORK_ERRORCODE_ACCOUNTELSEWHERE);
		break;
	case JoinStep::RefuseTooMany:
		// [Doruk-Aksoy] An early one's address is not ignored, since the crashed player may be behind it.
		SERVER_ClientError(client, NETWORK_ERRORCODE_TOOMANYCONNECTIONSFROMIP, !joinadmission::IsEarlyExtra(client));
		break;
	}
}

// [Doruk-Aksoy] A database opened anew holds none of the accounts here, so each is asked for again.
void AskAgainAfterReopen()
{
	const int openings = DATABASE_Openings();
	if (openings == g_databaseOpenings)
		return;
	g_databaseOpenings = openings;
	for (const Slot &slot : g_slots)
		if (!slot.account.empty() && !slot.waiting)
			DATABASE_AskAccount(slot.account);
	for (const auto &leave : g_leaves)
		DATABASE_AskAccount(leave.first);
}

}

void Proven(int client, const std::string &account)
{
	Slot &slot = g_slots[client];
	slot = Slot();
	slot.account = account;
	slot.waiting = true;
	joinadmission::Proven(client);
	// [Doruk-Aksoy] The newest of two that wait goes on, since the older may be the same player's crashed game.
	const int older = OtherSlot(client, true);
	if (older >= 0)
		SERVER_ClientError(older, NETWORK_ERRORCODE_IDENTITYINUSE);
}

bool IsWaiting(int client)
{
	return g_slots[client].waiting;
}

void Answer(int client, bool levelMatches)
{
	g_slots[client].levelMatches = levelMatches;
	Step(client);
}

void Left(int client, bool spawned)
{
	const std::string account = g_slots[client].account;
	if (account.empty())
		return;
	g_slots[client] = Slot();
	if (spawned)
		g_leaves[account] = ComputeLeaveTics(sv_fua_emptytics);
	else if (!IsUsedHere(account))
		DATABASE_ReleaseAccount(account);
}

void LevelChanged()
{
	g_emptyRun = EmptyRun();
	for (auto &leave : g_leaves)
		leave.second = 0;
}

bool PlaysimRuns(bool hasClients)
{
	return ComputeEmptyRunTic(g_emptyRun, hasClients, sv_fua_emptytics);
}

void Tick()
{
	for (const std::string &account : ComputeLeavesTic(g_leaves))
		if (!IsUsedHere(account))
			DATABASE_ReleaseAccount(account);
	AskAgainAfterReopen();
	for (int i = 0; i < MAXPLAYERS; ++i)
		if (g_slots[i].waiting)
			Step(i);
}

}} // namespace zx::accounts
