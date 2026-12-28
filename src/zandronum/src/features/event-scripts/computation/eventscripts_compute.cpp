// [Doruk-Aksoy] features/event-scripts: a module's scripts listed by type, and which events each EVENT script handles.
#include "features/event-scripts/computation/eventscripts_compute.h"

namespace zx { namespace eventscripts {

TypedScripts ComputeTypedScripts(const std::vector<int> &types, int typeCount)
{
	const auto listed = [typeCount](int type) { return type > 0 && type < typeCount; };

	// [Doruk-Aksoy] Counting each type first leaves every script's place known, so one pass keeps their order.
	TypedScripts typed;
	typed.firsts.assign((size_t)typeCount + 1, 0);
	for (int type : types)
	{
		if (listed(type))
			++typed.firsts[(size_t)type + 1];
	}
	for (size_t type = 1; type < typed.firsts.size(); ++type)
		typed.firsts[type] += typed.firsts[type - 1];

	typed.scripts.resize(typed.firsts.back());
	std::vector<size_t> next = typed.firsts;
	for (size_t script = 0; script < types.size(); ++script)
	{
		if (listed(types[script]))
			typed.scripts[next[(size_t)types[script]]++] = (int)script;
	}
	return typed;
}

ScriptRange ComputeScriptsOfType(const TypedScripts &typed, int type)
{
	if (type < 0 || (size_t)type + 1 >= typed.firsts.size())
		return { nullptr, nullptr };
	const int *scripts = typed.scripts.data();
	return { scripts + typed.firsts[(size_t)type], scripts + typed.firsts[(size_t)type + 1] };
}

std::string ComputeScriptKey(const std::string &name)
{
	std::string key = name;
	for (char &c : key)
	{
		if (c >= 'A' && c <= 'Z')
			c = (char)(c - 'A' + 'a');
	}
	return key;
}

void ComputeAddRule(std::vector<EventScriptRule> &rules, const std::string &script, uint64_t events)
{
	for (EventScriptRule &rule : rules)
	{
		if (rule.script == script)
		{
			rule.events = events;
			return;
		}
	}
	rules.push_back({ script, events });
}

uint64_t ComputeScriptEvents(const std::vector<EventScriptRule> &rules, const std::string &script)
{
	for (const EventScriptRule &rule : rules)
	{
		if (rule.script == script)
			return rule.events;
	}
	return kAllEvents;
}

} }
