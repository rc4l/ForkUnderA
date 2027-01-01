#include "features/account-sessions/computation/accountsessions_compute.h"

#include <map>
#include <string>
#include <vector>

namespace zx { namespace accounts {

JoinStep ComputeJoinStep(const JoinFacts &facts)
{
	if (facts.overLimit)
		return JoinStep::RefuseTooMany;
	if (facts.otherSilentTics >= kGoneTics)
		return JoinStep::ReplaceOther;
	if (facts.otherSilentTics >= 0)
		return facts.otherSilentTics >= kMaybeGoneTics ? JoinStep::Wait : facts.early ? JoinStep::RefuseTooMany : JoinStep::RefuseInUse;
	if (facts.leaving)
		return JoinStep::Wait;
	if (!facts.recorded || facts.session == DatabaseSessionState::Held || facts.session == DatabaseSessionState::Unrecorded)
		return JoinStep::Admit;
	if (facts.session == DatabaseSessionState::None || facts.session == DatabaseSessionState::Releasing)
		return JoinStep::Ask;
	return facts.askedTics >= kElsewhereTics ? JoinStep::RefuseElsewhere : JoinStep::Wait;
}

bool ComputeEmptyRunTic(EmptyRun &run, bool hasClients, int emptyTics)
{
	if (hasClients || run.hadClients)
		run.left = hasClients ? 0 : emptyTics;
	run.hadClients = hasClients;
	if (hasClients)
		return true;
	if (run.left <= 0)
		return false;
	--run.left;
	return true;
}

int ComputeLeaveTics(int emptyTics)
{
	return emptyTics > 0 ? emptyTics : kSecond;
}

std::vector<std::string> ComputeLeavesTic(std::map<std::string, int> &leaves)
{
	std::vector<std::string> done;
	for (auto leave = leaves.begin(); leave != leaves.end();)
	{
		if (--leave->second > 0)
		{
			++leave;
			continue;
		}
		done.push_back(leave->first);
		leave = leaves.erase(leave);
	}
	return done;
}

}} // namespace zx::accounts
