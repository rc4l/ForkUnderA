// [Doruk-Aksoy] features/event-scripts: the actors of a damage event on their way to its scripts, and GAMEINFO's fua_eventscript.
#include "features/event-scripts/eventscripts.h"

#include <string>
#include <vector>

#include "actor.h"
#include "gamemode_enums.h"
#include "name.h"
#include "sc_man.h"
#include "features/event-scripts/computation/eventscripts_compute.h"

namespace zx { namespace eventscripts {

static DamageEvent *s_innermost = nullptr;
static std::vector<EventScriptRule> s_rules;
static uint64_t s_handled = 0;

DamageEvent::DamageEvent(AActor *hit, AActor *attacker, AActor *weapon)
	: target(hit), source(attacker), inflictor(weapon), outer(s_innermost)
{
	s_innermost = this;
}

DamageEvent::~DamageEvent()
{
	s_innermost = outer;
}

size_t SubstitutePointers(DObject *old, DObject *notOld)
{
	size_t changed = 0;
	const auto substitute = [&changed, old, notOld](TObjPtr<AActor> &pointer)
	{
		if (pointer == static_cast<AActor *>(old))
		{
			pointer = static_cast<AActor *>(notOld);
			++changed;
		}
	};
	for (DamageEvent *event = s_innermost; event != nullptr; event = event->outer)
	{
		substitute(event->target);
		substitute(event->source);
		substitute(event->inflictor);
	}
	return changed;
}

void ParseGameInfoLine(FScanner &sc)
{
	// [Doruk-Aksoy] Quoted even for a number, since an engine without this key cannot skip a bare number with a comma after it.
	sc.MustGetToken(TK_StringConst);
	const std::string script = ComputeScriptKey(sc.String);
	if (script.empty())
		sc.ScriptError("fua_eventscript needs a script's name or number first");
	if (!sc.CheckToken(','))
		sc.ScriptError("fua_eventscript names no event after its script");

	uint64_t events = 0;
	do
	{
		sc.MustGetToken(TK_StringConst);
		const int event = GetValueGAMEEVENT_e(sc.String);
		if (event < 0)
			sc.ScriptMessage("fua_eventscript: unknown event \"%s\"", sc.String);
		else
			events |= ComputeEventBit(event);
	}
	while (sc.CheckToken(','));
	ComputeAddRule(s_rules, script, events);
}

void ResetGameInfo()
{
	s_rules.clear();
}

uint64_t NoteEventScript(int script)
{
	const std::string key = script < 0 ? ComputeScriptKey(FName(ENamedName(-script)).GetChars()) : std::to_string(script);
	const uint64_t events = ComputeScriptEvents(s_rules, key);
	s_handled |= events;
	return events;
}

void ForgetEventScripts()
{
	s_handled = 0;
}

bool AnyScriptHandles(int event)
{
	return ComputeHandlesEvent(s_handled, event);
}

} }
