// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/zscript/interface/scriptcall.h"

#include <map>
#include <string>
#include "features/telemetry/telemetry.h"
#include "features/zscript/compat/printf.h"
#include "features/zscript/core/types.h"
#include "features/zscript/vm/vm.h"

namespace zs {

namespace {

int Depth = 0;

#ifdef FUA_DIAGNOSTICS
// [rc4l] The counter for a class and kind, registered the first time it runs; the names live as long as the registry holds them.
zx::telemetry::Counter CounterFor(const PClass *cls, ScriptCallKind kind)
{
	static std::map<std::pair<const PClass *, ScriptCallKind>, zx::telemetry::Counter> counters;
	static std::map<std::string, std::string> names;
	auto found = counters.find({ cls, kind });
	if (found != counters.end()) return found->second;
	const std::string key = std::string(kind == ScriptCallKind::Handler ? "zscript/handler/" : "zscript/class/") + cls->TypeName.GetChars();
	const char *counterName = names.emplace(key, key).first->second.c_str();
	const zx::telemetry::Counter c = zx::telemetry::Register(zx::telemetry::CounterSpec{ counterName, "ms", zx::telemetry::CounterKind::Time, 0 });
	counters[{ cls, kind }] = c;
	return c;
}
#endif

// [rc4l] Times a call and keeps the depth, so only the outermost call adds to zscript/total, even when an abort leaves early.
class CallScope
{
public:
	CallScope(const PClass *cls, ScriptCallKind kind)
	{
		Depth++;
#ifdef FUA_DIAGNOSTICS
		if (!zx::telemetry::g_enabled) return;
		Counter = CounterFor(cls, kind);
		Start = zx::telemetry::NowNs();
		ZX_COUNT("zscript/calls", "calls", 1);
#else
		(void)cls;
		(void)kind;
#endif
	}

	~CallScope()
	{
#ifdef FUA_DIAGNOSTICS
		if (Start != 0)
		{
			static const zx::telemetry::Counter total = zx::telemetry::Register(zx::telemetry::CounterSpec{ "zscript/total", "ms", zx::telemetry::CounterKind::Time, 0 });
			const int64_t end = zx::telemetry::NowNs();
			zx::telemetry::Region(Counter, Start, end);
			if (Depth == 1) zx::telemetry::Region(total, Start, end);
		}
#endif
		Depth--;
	}

private:
#ifdef FUA_DIAGNOSTICS
	zx::telemetry::Counter Counter = -1;
	int64_t Start = 0;
#endif
};

} // namespace

void CallScript(VMFunction *func, VMValue *params, int numparams, VMReturn *ret, int numret, const PClass *cls, ScriptCallKind kind, const char *member)
{
	CallScope scope(cls, kind);
	try
	{
		VMCall(func, params, numparams, ret, numret);
	}
	catch (CVMAbortException &err)
	{
		err.MaybePrintMessage();
		Printf("%s", err.stacktrace.GetChars());
		I_Error("Script error in %s%s%s", cls->TypeName.GetChars(), member != nullptr ? "." : "", member != nullptr ? member : "");
	}
}

} // namespace zs
