// [Doruk-Aksoy] features/event-scripts: the actors of a damage event on their way to its scripts, and GAMEINFO's fua_eventscript.
#ifndef ZX_EVENTSCRIPTS_H
#define ZX_EVENTSCRIPTS_H

#include <cstddef>
#include <cstdint>

#include "dobject.h"

class AActor;
class FScanner;

namespace zx { namespace eventscripts {

// [Doruk-Aksoy] One damage event's actors, on the stack while its scripts start, reading null once destroyed as any object pointer does.
class DamageEvent
{
public:
	DamageEvent(AActor *hit, AActor *attacker, AActor *weapon);
	~DamageEvent();
	DamageEvent(const DamageEvent &) = delete;
	DamageEvent &operator=(const DamageEvent &) = delete;

	TObjPtr<AActor> target;
	TObjPtr<AActor> source;
	TObjPtr<AActor> inflictor;

private:
	friend size_t SubstitutePointers(DObject *old, DObject *notOld);
	DamageEvent *outer;		// [Doruk-Aksoy] The event whose handler dealt this damage.
};

// [Doruk-Aksoy] Points the open damage events at an actor's replacement, as when a handler morphs the player it was called for.
size_t SubstitutePointers(DObject *old, DObject *notOld);

// [Doruk-Aksoy] Reads the value of a GAMEINFO fua_eventscript line.
void ParseGameInfoLine(FScanner &sc);

// [Doruk-Aksoy] Forgets every fua_eventscript line, before MAPINFO is read again.
void ResetGameInfo();

// [Doruk-Aksoy] The events a loaded EVENT script handles, counted from now on among those some script does.
uint64_t NoteEventScript(int script);

// [Doruk-Aksoy] The loaded modules are going, and their EVENT scripts with them.
void ForgetEventScripts();

// [Doruk-Aksoy] Whether any loaded script handles an event.
bool AnyScriptHandles(int event);

} }

#endif
