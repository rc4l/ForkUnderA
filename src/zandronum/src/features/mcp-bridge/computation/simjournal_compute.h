// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO
//
// [MGOOOOOO] The sim trace's journal (mcp_simtrace.cpp, armed with journal): each actor's look when it changes, each actor's end, and what each hit did.

#ifndef ZX_SIMJOURNAL_COMPUTE_H
#define ZX_SIMJOURNAL_COMPUTE_H

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace zx { namespace mcp {

// [MGOOOOOO] What an actor shows: its class, sprite and frame, translation, render style and alpha.
struct JournalLook
{
	std::string cls;
	std::string sprite;
	int frame;
	uint32_t translation;
	uint32_t style;
	int alpha;
};

// [MGOOOOOO] Whether two looks are the same in every field.
bool ComputeSameLook(const JournalLook &a, const JournalLook &b);

// [MGOOOOOO] One actor as a tic leaves it: its journal serial, its look and its position in whole map units.
struct JournalActor
{
	uint32_t serial;
	JournalLook look;
	int x, y, z;
};

// [MGOOOOOO] The look the journal last wrote for each serial still in the world.
typedef std::map<uint32_t, JournalLook> JournalLooks;

// [MGOOOOOO] A tic's journal lines: "J" for each actor that is new or shows differently, in the order given, then "X" for each serial gone, in serial order; last becomes now.
std::vector<std::string> ComputeJournalLines(int tic, const std::vector<JournalActor> &now, JournalLooks &last);

// [MGOOOOOO] One hit as P_DamageMobj ends it; an empty inflictor or source class is none, a serial of 0 one the journal has not numbered.
struct DamageOutcome
{
	std::string target, inflictor, source, mod;
	uint32_t targetSerial, inflictorSerial, sourceSerial;
	int x, y, z;
	int asked;
	int dealt;
	int health;
	uint32_t flags;
};

// [MGOOOOOO] The hit's "d" line: target, position, the damage asked, the damage dealt (-1 refused), the target's health after, damage type, flags, inflictor and source.
std::string ComputeDamageLine(int tic, const DamageOutcome &d);

}} // namespace zx::mcp

#endif
