// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "mapthings_compute.h"

#include <cstddef>

namespace zx { namespace mapthings {

namespace {

bool Is(const Token &t, const char *word)
{
	if (t.number) return false;
	const std::string &s = t.text;
	size_t i = 0;
	for (; word[i] != '\0'; i++)
	{
		if (i >= s.size()) return false;
		char c = s[i];
		if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
		if (c != word[i]) return false;
	}
	return i == s.size();
}

} // namespace

Tail ComputeDoomEdTail(const std::vector<Token> &tokens)
{
	Tail tail;
	size_t at = 0;
	if (at < tokens.size() && Is(tokens[at], "noskillflags"))
	{
		tail.noSkillFlags = true;
		at++;
	}
	if (at == tokens.size()) return tail;
	tail.argsDefined = 5;
	if (!tokens[at].number)
	{
		tail.specialName = tokens[at].text;
		at++;
	}
	while (at < tokens.size())
	{
		if (!tokens[at].number)
		{
			tail.error = "Number expected, got " + tokens[at].text;
			return tail;
		}
		if (tail.argCount == 5)
		{
			tail.error = "More than 5 args";
			return tail;
		}
		tail.args[tail.argCount++] = tokens[at++].value;
		// [Doruk-Aksoy] `+` after an arg keeps the map thing's later args, as an ambient sound needs its volume and distances.
		if (at < tokens.size() && Is(tokens[at], "+"))
		{
			tail.argsDefined = tail.argCount;
			if (++at < tokens.size()) tail.error = "Nothing may follow +";
			return tail;
		}
	}
	return tail;
}

bool ComputeSpawnsOnSkill(int thingSkillBits, int skillFilter, bool noSkillFlags)
{
	return (thingSkillBits & skillFilter) != 0 || noSkillFlags;
}

int ComputeGameTypeMask(const GameType &game)
{
	if (game.deathmatch) return kMtfDeathmatch;
	if (game.netgame) return game.coopSpActorSpawn ? kMtfSingle : kMtfCooperative;
	if (game.spawnMultiCoopOnly) return kMtfCooperative;
	if (game.spawnMulti) return kMtfCooperative | kMtfSingle;
	return kMtfSingle;
}

}} // namespace zx::mapthings
