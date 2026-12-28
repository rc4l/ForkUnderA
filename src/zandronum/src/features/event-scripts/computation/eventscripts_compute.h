// [Doruk-Aksoy] features/event-scripts: a module's scripts listed by type, and which events each EVENT script handles.
#ifndef ZX_EVENTSCRIPTS_COMPUTE_H
#define ZX_EVENTSCRIPTS_COMPUTE_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace zx { namespace eventscripts {

// [Doruk-Aksoy] A module's typed scripts, type by type, each type's in the order the module holds them.
struct TypedScripts
{
	std::vector<int> scripts;		// indices into the module's scripts
	std::vector<size_t> firsts;		// where each type starts in `scripts`, one past the last type included
};

// [Doruk-Aksoy] The scripts of one type, for a range loop.
struct ScriptRange
{
	const int *first;
	const int *last;

	const int *begin() const { return first; }
	const int *end() const { return last; }
	int size() const { return (int)(last - first); }
};

// [Doruk-Aksoy] Lists the scripts of types 1 to typeCount - 1 from each script's type; type 0 (closed) and any past the last stay out.
TypedScripts ComputeTypedScripts(const std::vector<int> &types, int typeCount);

// [Doruk-Aksoy] The listed scripts of a type, none for a type that is not listed.
ScriptRange ComputeScriptsOfType(const TypedScripts &typed, int type);

// [Doruk-Aksoy] Zandronum's events count up from 0 and FUA's own from 1000, so each group has its share of a mask's 64 bits.
constexpr int kZandronumEventBits = 48;
constexpr int kFuaEventBase = 1000;
constexpr int kFuaEventBits = 64 - kZandronumEventBits;

constexpr uint64_t kAllEvents = ~uint64_t(0);

// [Doruk-Aksoy] An event's bit in a mask, 0 for a number neither group has room for.
constexpr uint64_t ComputeEventBit(int event)
{
	if (event >= 0 && event < kZandronumEventBits)
		return uint64_t(1) << event;
	if (event >= kFuaEventBase && event < kFuaEventBase + kFuaEventBits)
		return uint64_t(1) << (kZandronumEventBits + (event - kFuaEventBase));
	return 0;
}

// [Doruk-Aksoy] Whether a mask has an event; one without a bit always counts, so it is never lost.
constexpr bool ComputeHandlesEvent(uint64_t events, int event)
{
	return ComputeEventBit(event) == 0 || (events & ComputeEventBit(event)) != 0;
}

// [Doruk-Aksoy] Whether every event of an enum's string table has a bit of its own, for a static_assert.
template <typename Entry, size_t N>
constexpr bool ComputeEventsHaveOwnBits(const Entry (&events)[N])
{
	uint64_t seen = 0;
	for (size_t i = 0; i < N; ++i)
	{
		const uint64_t bit = ComputeEventBit(events[i].type);
		if (bit == 0 || (seen & bit) != 0)
			return false;
		seen |= bit;
	}
	return true;
}

// [Doruk-Aksoy] One GAMEINFO fua_eventscript line: a script's key, and the events it handles.
struct EventScriptRule
{
	std::string script;
	uint64_t events;
};

// [Doruk-Aksoy] What a script goes by in a rule, its name without case or its number's digits; no FName, as making one early would reorder a module's named scripts.
std::string ComputeScriptKey(const std::string &name);

// [Doruk-Aksoy] Adds a script's line, in place of the one it already has.
void ComputeAddRule(std::vector<EventScriptRule> &rules, const std::string &script, uint64_t events);

// [Doruk-Aksoy] The events a script handles: its line's, or all of them without one.
uint64_t ComputeScriptEvents(const std::vector<EventScriptRule> &rules, const std::string &script);

} }

#endif
