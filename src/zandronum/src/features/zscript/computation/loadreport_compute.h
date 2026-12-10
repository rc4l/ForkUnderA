// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The words a ZSCRIPT load warns in: one line per warning for the log, one summary per mod for the console, and what a stub says when it runs.
#pragma once

#include <string>

namespace zs {

// [rc4l] What a warning is about, in the order a summary counts them.
enum class WarnKind
{
	Refused,		// a call to a native NetsafeZScript never binds
	StubGameplay,	// a call to a native FUA lacks that can change the game
	StubCosmetic,	// a call to a native FUA lacks that only changes what is drawn or heard
	Shadow,			// a native field FUA lacks, kept for the script and ignored by the engine
	StandIn,		// a class that extends an engine class FUA lacks, whose hooks never run
	Body,			// a function whose body failed to compile, kept as a stub
	Skipped,		// a lump that failed to parse or declare, left out
	NeverRuns,		// an event handler's override of an event FUA never sends
	ConsolePlayer,	// play code that reads consoleplayer, which a server answers with its lowest player
	NetField,		// a field ui code reads that FUA cannot send, or a FUANET line it cannot apply
	Count
};

// [rc4l] The kind as trial.json and the log spell it.
const char *ComputeWarnKindName(WarnKind kind);

// [rc4l] A warning without its mod: its kind, what it is about and where, as a trial's expected warnings give it.
std::string ComputeWarningText(WarnKind kind, const std::string &subject, const std::string &where);

// [rc4l] One warning as the log carries it: "zscript warning: <mod>: <kind> <subject> (<where>)", the place left out when unknown.
std::string ComputeWarningLine(const std::string &mod, WarnKind kind, const std::string &subject, const std::string &where);

// [rc4l] A mod's count of each kind in words, "1 refused call, 2 gameplay stubs", empty when it has none.
std::string ComputeLoadCounts(const int (&counts)[int(WarnKind::Count)]);

// [rc4l] A mod's one summary line from its count of each kind, empty when it has none.
std::string ComputeLoadSummary(const std::string &mod, const int (&counts)[int(WarnKind::Count)]);

// [rc4l] What a stub prints the first time it runs.
std::string ComputeStubMessage(WarnKind kind, const std::string &function);

// [rc4l] Where a warning points: the file inside the mod and the line, without the container name the compiler's paths start with.
std::string ComputeWarningPlace(const std::string &file, int line);

} // namespace zs
