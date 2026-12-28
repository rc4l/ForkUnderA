// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/level-exit/computation/levelexit_compute.h"

#include <cstddef>
#include <cstdint>
#include <string>

#include "features/sector-damage/computation/sectordamage_compute.h"

namespace zx { namespace levelexit {

bool ComputeIsExitSpecial(int special)
{
	return special == kSpecialExitNormal || special == kSpecialExitSecret || special == kSpecialNewMap || special == kSpecialEndGame;
}

Kind ComputeChangeLevelKind(const char *map)
{
	return map == nullptr || *map == 0 ? KIND_ENDGAME : KIND_MAP;
}

namespace {

bool CountdownStops(const Moment &now, Kind kind)
{
	return now.countdown && (kind == KIND_NORMAL || kind == KIND_SECRET);
}

} // namespace

Route ComputeRoute(const Moment &now, Kind kind)
{
	if (!now.enabled)
		return ROUTE_COMMIT;
	if (now.client)
		return ROUTE_SERVER;
	if (!now.inLevel || now.ending || now.unloading || now.deciding || now.committing)
		return ROUTE_COMMIT;
	return CountdownStops(now, kind) ? ROUTE_NOTHING : ROUTE_EVENT;
}

bool ComputeCanResume(const Moment &now, bool held, Kind kind)
{
	return held && !now.client && now.inLevel && !now.ending && !now.unloading && !now.deciding && !now.committing && !CountdownStops(now, kind);
}

Answer ComputeAnswer(long result)
{
	return result == 0 ? ANSWER_HOLD : result == -1 ? ANSWER_DENY : ANSWER_ALLOW;
}

bool ComputeLineRepeats(bool repeats, Answer answer)
{
	return repeats || answer == ANSWER_HOLD;
}

bool ComputeAnnounces(const Exit &exit, bool singlePlayer, bool ending, bool playerInGame)
{
	return exit.announce && !singlePlayer && !ending && playerInGame;
}

int ComputeInfo(int prop, const Exit *deciding, const Exit *held)
{
	if (prop == PROP_HELD)
		return held != nullptr;
	const Exit *exit = deciding != nullptr ? deciding : held;
	switch (prop)
	{
	case PROP_KIND: return exit != nullptr ? exit->kind : -1;
	case PROP_SOURCE: return exit != nullptr ? exit->source : -1;
	case PROP_POSITION: return exit != nullptr ? exit->position : 0;
	case PROP_FLAGS: return exit != nullptr ? exit->flags : 0;
	case PROP_SKILL: return exit != nullptr ? exit->skill : -1;
	case PROP_LINE: return exit != nullptr ? exit->line : -1;
	case PROP_PLAYER: return exit != nullptr ? exit->player : -1;
	default: return 0;
	}
}

FloorExit ComputeFloorExit(unsigned damageFlags, int amount, bool plain)
{
	using namespace zx::sectordamage;
	if (damageFlags & (kExitNormal | kExitSecret))
		return { true, (damageFlags & kExitSecret) ? KIND_SECRET : KIND_NORMAL, !plain, false };
	if (plain && amount > 0 && (damageFlags & kEndLevel))
		return { true, KIND_NORMAL, false, false };
	return { false, KIND_NORMAL, false, true };
}

namespace {

const char kRecordVersion = 1;
const size_t kFields = 7;
const size_t kHead = 1 + 1 + 4 * kFields + 4;	// the version, the two bools, the numbers and the map name's length

void PutInt(std::string &out, int32_t value)
{
	for (int shift = 0; shift < 32; shift += 8)
		out += char((uint32_t(value) >> shift) & 0xff);
}

int32_t GetInt(const std::string &in, size_t at)
{
	uint32_t value = 0;
	for (int i = 0; i < 4; i++)
		value |= uint32_t(uint8_t(in[at + i])) << (8 * i);
	return int32_t(value);
}

} // namespace

std::string ComputeSaveRecord(const Exit &exit)
{
	std::string out;
	out += kRecordVersion;
	out += char((exit.announce ? 1 : 0) | (exit.killPlayers ? 2 : 0));
	const int32_t fields[kFields] = { exit.kind, exit.source, exit.position, exit.flags, exit.skill, exit.line, exit.player };
	for (const int32_t field : fields)
		PutInt(out, field);
	PutInt(out, int32_t(exit.map.size()));
	return out + exit.map;
}

bool ComputeReadRecord(const std::string &record, int maxPlayers, Exit &exit)
{
	if (record.size() < kHead || record[0] != kRecordVersion)
		return false;
	int32_t fields[kFields];
	for (size_t i = 0; i < kFields; i++)
		fields[i] = GetInt(record, 2 + 4 * i);
	const int32_t kind = fields[0], source = fields[1], player = fields[6];
	const size_t mapLength = record.size() - kHead;
	if (kind < 0 || kind >= NUM_KINDS || source < 0 || source >= NUM_SOURCES || player < -1 || player >= maxPlayers
		|| GetInt(record, kHead - 4) != int32_t(mapLength) || (kind == KIND_MAP) != (mapLength > 0))
		return false;
	exit.kind = Kind(kind);
	exit.source = Source(source);
	exit.position = fields[2];
	exit.flags = fields[3];
	exit.skill = fields[4];
	exit.line = fields[5];
	exit.player = player;
	exit.announce = (record[1] & 1) != 0;
	exit.killPlayers = (record[1] & 2) != 0;
	exit.map = record.substr(kHead);
	return true;
}

}} // namespace zx::levelexit
