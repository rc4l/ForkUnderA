// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/actor-sync/computation/actorsync_compute.h"

#include <cctype>

namespace zx { namespace actorsync {

int ComputeSyncPlace(const SyncKeys *keys, int name)
{
	if (keys == nullptr || name == 0)
		return -1;
	for (int i = 0; i < keys->count; ++i)
		if (keys->names[i] == name)
			return i;
	return -1;
}

size_t ComputeLocalKeyRoom(const SyncKeys *keys, size_t total)
{
	const size_t reserved = keys != nullptr ? size_t(keys->count) : 0;
	return reserved < total ? total - reserved : 0;
}

namespace {

// [Doruk-Aksoy] A word, a brace or the lump's end.
struct Token
{
	enum Kind { kWord, kOpen, kClose, kEnd, kBad } kind;
	std::string text;
	int line;
};

// [Doruk-Aksoy] Splits a lump into tokens, counting lines.
struct Lexer
{
	const char *text;
	size_t length;
	size_t at;
	int line;

	bool Starts(char a, char b) const { return at + 1 < length && text[at] == a && text[at + 1] == b; }

	void SkipBlank()
	{
		while (at < length)
		{
			if (text[at] == '\n')
				++line;
			if (std::isspace((unsigned char)text[at]))
				++at;
			else if (Starts('/', '/'))
				while (at < length && text[at] != '\n')
					++at;
			else if (Starts('/', '*'))
			{
				at += 2;
				while (at < length && !Starts('*', '/'))
					line += text[at++] == '\n' ? 1 : 0;
				at = at < length ? at + 2 : at;
			}
			else
				return;
		}
	}

	Token Next()
	{
		SkipBlank();
		Token token{ Token::kEnd, "", line };
		if (at >= length)
			return token;
		const char c = text[at];
		if (c == '{' || c == '}')
		{
			++at;
			token.kind = c == '{' ? Token::kOpen : Token::kClose;
			token.text = c;
			return token;
		}
		if (c == '"')
		{
			const size_t start = ++at;
			while (at < length && text[at] != '"' && text[at] != '\n')
				++at;
			token.text.assign(text + start, at - start);
			const bool closed = at < length && text[at] == '"';
			at += closed ? 1 : 0;
			token.kind = closed && !token.text.empty() ? Token::kWord : Token::kBad;
			return token;
		}
		const size_t start = at;
		while (at < length && (std::isalnum((unsigned char)text[at]) || text[at] == '_'))
			++at;
		token.kind = at > start ? Token::kWord : Token::kBad;
		at = at > start ? at : at + 1;
		token.text.assign(text + start, at - start);
		return token;
	}
};

bool SameWord(const std::string &a, const char *b)
{
	size_t i = 0;
	for (; i < a.size() && b[i] != 0; ++i)
		if (std::tolower((unsigned char)a[i]) != std::tolower((unsigned char)b[i]))
			return false;
	return i == a.size() && b[i] == 0;
}

} // namespace

SyncLump ComputeParseSyncLump(const char *text, size_t length)
{
	SyncLump out;
	Lexer in{ text, length, 0, 1 };
	const auto fail = [&](const Token &at, const std::string &wanted) {
		out.errors.push_back("line " + std::to_string(at.line) + ": " + wanted + ", not "
			+ (at.kind == Token::kEnd ? std::string("the end of the lump") : "'" + at.text + "'"));
	};
	// [Doruk-Aksoy] Past a block it cannot read, so one mistake is one warning.
	const auto skipBlock = [&](Token token) {
		while (token.kind != Token::kEnd && token.kind != Token::kClose)
			token = in.Next();
	};
	for (Token token = in.Next(); token.kind != Token::kEnd; token = in.Next())
	{
		SyncBlock block;
		block.line = token.line;
		if (token.kind != Token::kWord || !SameWord(token.text, "Class"))
		{
			fail(token, "expected 'Class'");
			skipBlock(token);
			continue;
		}
		token = in.Next();
		if (token.kind != Token::kWord)
		{
			fail(token, "expected a class name");
			skipBlock(token);
			continue;
		}
		block.className = token.text;
		token = in.Next();
		if (token.kind != Token::kOpen)
		{
			fail(token, "expected '{' after " + block.className);
			skipBlock(token);
			continue;
		}
		for (token = in.Next(); token.kind == Token::kWord && !SameWord(token.text, "None"); token = in.Next())
			block.keys.push_back(token.text);
		if (token.kind != Token::kClose)
		{
			fail(token, "expected a key or '}' in " + block.className + "'s block");
			skipBlock(token);
			continue;
		}
		if (block.keys.empty())
			out.errors.push_back("line " + std::to_string(block.line) + ": " + block.className + " names no key");
		else
			out.blocks.push_back(block);
	}
	return out;
}

std::vector<int> ComputeAddSyncKeys(SyncKeys &keys, const std::vector<int> &own)
{
	std::vector<int> left;
	for (int name : own)
	{
		if (ComputeSyncPlace(&keys, name) >= 0)
			continue;
		if (keys.count < kMaxSyncKeys)
			keys.names[keys.count++] = name;
		else
			left.push_back(name);
	}
	return left;
}

SyncClassKind ComputeSyncClassKind(bool player, bool serverSideOnly, bool clientSideOnly, bool noNetID)
{
	if (player)
		return kSyncsNoPlayer;
	if (serverSideOnly)
		return kSyncsNoCopy;
	return clientSideOnly || noNetID ? kSyncsOnceNetworked : kSyncs;
}

uint16_t ComputeSyncGeneration(uint16_t &counter, bool changed, bool anySet)
{
	if (changed || counter == 0)
		counter = counter == 0xFFFF ? uint16_t(1) : uint16_t(counter + 1);
	return anySet ? counter : uint16_t(0);
}

}} // namespace zx::actorsync
