// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/umapinfo/computation/umapinfo_compute.h"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace zx { namespace umapinfo {

namespace {

enum class Tok { End, Identifier, String, Int, Float, True, False, Map, Char };

struct Token
{
	Tok type = Tok::End;
	std::string text;
	long long number = 0;
	char ch = 0;
	int line = 1;
};

struct ScriptError
{
	int line;
	std::string message;
};

bool IsLetter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }
bool IsDigit(char c) { return c >= '0' && c <= '9'; }
int HexValue(char c)
{
	if (IsDigit(c)) return c - '0';
	if (c >= 'a' && c <= 'f') return c - 'a' + 10;
	if (c >= 'A' && c <= 'F') return c - 'A' + 10;
	return -1;
}
char LowerAscii(char c) { return (c >= 'A' && c <= 'Z') ? char(c - 'A' + 'a') : c; }
char UpperAscii(char c) { return (c >= 'a' && c <= 'z') ? char(c - 'a' + 'A') : c; }

bool EqualNoCase(const std::string &a, const char *b)
{
	size_t i = 0;
	for (; i < a.size() && b[i] != 0; i++)
		if (LowerAscii(a[i]) != LowerAscii(b[i])) return false;
	return i == a.size() && b[i] == 0;
}

// [rc4l] FScanner's C-mode tokens, with only 'map', 'true' and 'false' taken as keywords since UMAPINFO uses no others.
class Lexer
{
public:
	Lexer(const char *text, size_t size) : p(text), end(text + size) {}

	Token Next()
	{
		SkipSpace();
		Token t;
		t.line = line;
		if (p >= end) return t;
		const char c = *p;
		if (IsLetter(c)) return Word(t);
		if (IsDigit(c) || (c == '.' && p + 1 < end && IsDigit(p[1]))) return Number(t);
		if (c == '"') return Quoted(t);
		p++;
		t.type = Tok::Char;
		t.ch = c;
		t.text.assign(1, c);
		return t;
	}

private:
	const char *p;
	const char *end;
	int line = 1;

	// [rc4l] An unclosed block comment runs to the end of the lump, as the engine's scanner reads it.
	void SkipSpace()
	{
		while (p < end)
		{
			if (*p == '\n') { line++; p++; }
			else if ((unsigned char)*p <= ' ') p++;
			else if (*p == '/' && p + 1 < end && p[1] == '/') { while (p < end && *p != '\n') p++; }
			else if (*p == '/' && p + 1 < end && p[1] == '*')
			{
				p += 2;
				while (p < end && !(*p == '*' && p + 1 < end && p[1] == '/'))
				{
					if (*p == '\n') line++;
					p++;
				}
				p = p < end ? p + 2 : end;
			}
			else break;
		}
	}

	Token Word(Token t)
	{
		const char *start = p;
		while (p < end && (IsLetter(*p) || IsDigit(*p))) p++;
		t.text.assign(start, p);
		if (EqualNoCase(t.text, "map")) t.type = Tok::Map;
		else if (EqualNoCase(t.text, "true")) t.type = Tok::True;
		else if (EqualNoCase(t.text, "false")) t.type = Tok::False;
		else t.type = Tok::Identifier;
		return t;
	}

	void SkipIntSuffix()
	{
		for (int i = 0; i < 2 && p < end && (*p == 'u' || *p == 'U' || *p == 'l' || *p == 'L'); i++) p++;
	}

	Token Number(Token t)
	{
		const char *start = p;
		if (*p == '0' && p + 2 < end && (p[1] == 'x' || p[1] == 'X') && HexValue(p[2]) >= 0)
		{
			p += 2;
			while (p < end && HexValue(*p) >= 0) p++;
			t.text.assign(start, p);
			t.type = Tok::Int;
			t.number = (long long)strtoull(t.text.c_str(), nullptr, 0);
			SkipIntSuffix();
			return t;
		}
		bool isFloat = false;
		while (p < end && IsDigit(*p)) p++;
		if (p < end && *p == '.')
		{
			isFloat = true;
			p++;
			while (p < end && IsDigit(*p)) p++;
		}
		if (p < end && (*p == 'e' || *p == 'E'))
		{
			const char *q = p + 1;
			if (q < end && (*q == '+' || *q == '-')) q++;
			if (q < end && IsDigit(*q))
			{
				isFloat = true;
				p = q;
				while (p < end && IsDigit(*p)) p++;
			}
		}
		t.text.assign(start, p);
		if (isFloat)
		{
			if (p < end && (*p == 'f' || *p == 'F')) p++;
			t.type = Tok::Float;
			return t;
		}
		t.type = Tok::Int;
		t.number = strtoll(t.text.c_str(), nullptr, 0);
		SkipIntSuffix();
		return t;
	}

	// [rc4l] An unclosed string reads as the end of the lump, as the engine's scanner reads it.
	Token Quoted(Token t)
	{
		const char *start = ++p;
		while (p < end && *p != '"')
		{
			if (*p == '\\' && p + 1 < end && p[1] == '"') p += 2;
			else
			{
				if (*p == '\n') line++;
				p++;
			}
		}
		if (p >= end) return t;
		t.text = ComputeUMapUnescape(std::string(start, p));
		p++;
		t.type = Tok::String;
		return t;
	}
};

std::string Describe(const Token &t)
{
	switch (t.type)
	{
	case Tok::End: return "end of file";
	case Tok::String: return "\"" + t.text + "\"";
	default: return "'" + t.text + "'";
	}
}

class Parser
{
public:
	Parser(const char *text, size_t size) : lex(text, size) { cur = lex.Next(); }

	void Run(std::vector<MapEntry> &entries)
	{
		while (cur.type != Tok::End)
		{
			if (cur.type != Tok::Map) Fail("Expected 'map' but got " + Describe(cur) + " instead.");
			Advance();
			MapEntry entry;
			ParseEntry(entry);
			// [Doruk-Aksoy] A finale may go on to the next map, which an end picture clears below.
			if (!entry.endFinale.empty()) entry.finaleNextMap = entry.nextMap;
			// [rc4l] An end picture overrides the level exits, and 'endgame = true' only clears them.
			if (!entry.endPic.empty())
			{
				entry.nextMap.clear();
				entry.nextSecret.clear();
				if (entry.endPic[0] == '!') entry.endPic.clear();
			}
			entries.push_back(std::move(entry));
		}
	}

private:
	Lexer lex;
	Token cur;

	void Advance() { cur = lex.Next(); }
	[[noreturn]] void Fail(const std::string &message) { throw ScriptError{ cur.line, message }; }

	Token Must(Tok type, const char *what)
	{
		if (cur.type != type) Fail(std::string("Expected ") + what + " but got " + Describe(cur) + " instead.");
		Token t = cur;
		Advance();
		return t;
	}

	bool CheckChar(char c)
	{
		if (cur.type != Tok::Char || cur.ch != c) return false;
		Advance();
		return true;
	}

	void MustChar(char c)
	{
		if (!CheckChar(c)) Fail(std::string("Expected '") + c + "' but got " + Describe(cur) + " instead.");
	}

	std::string MustString() { return Must(Tok::String, "a string constant").text; }

	bool MustBool()
	{
		if (cur.type != Tok::True && cur.type != Tok::False) Fail("Expected true or false");
		const bool value = cur.type == Tok::True;
		Advance();
		return value;
	}

	// [rc4l] A value as FScanner::ScanValue reads it: an optional sign, then a number; false leaves the tokens unread.
	bool CheckValue(bool allowFloat, long long *number)
	{
		const Lexer savedLex = lex;
		const Token savedCur = cur;
		bool negative = false;
		if (cur.type == Tok::Char && (cur.ch == '-' || cur.ch == '+'))
		{
			negative = cur.ch == '-';
			Advance();
		}
		if (cur.type == Tok::Int || (allowFloat && cur.type == Tok::Float))
		{
			if (number != nullptr) *number = negative ? -cur.number : cur.number;
			Advance();
			return true;
		}
		lex = savedLex;
		cur = savedCur;
		return false;
	}

	int MustInt()
	{
		long long number = 0;
		if (!CheckValue(false, &number)) Fail("Integer constant expected");
		return int(number);
	}

	void LumpName(std::string &dest)
	{
		const std::string name = MustString();
		if (name.size() > 8) Fail("String too long. Maximum size is 8 characters.");
		dest.clear();
		for (char c : name) dest += UpperAscii(c);
	}

	// [rc4l] Strings joined by newlines, or "-" for 'clear'.
	std::string MultiString()
	{
		if (cur.type == Tok::Identifier)
		{
			if (!EqualNoCase(cur.text, "clear")) Fail("Either 'clear' or string constant expected");
			Advance();
			return "-";
		}
		std::string joined;
		bool first = true;
		do
		{
			const std::string part = MustString();
			if (!first) joined += "\n";
			first = false;
			joined += part;
		} while (CheckChar(','));
		return joined;
	}

	PlayerAction ParseAction()
	{
		const std::string value = Must(Tok::Identifier, "an identifier").text;
		if (EqualNoCase(value, "disallow")) return PlayerAction::Disallow;
		if (EqualNoCase(value, "allow")) return PlayerAction::Allow;
		if (EqualNoCase(value, "require")) return PlayerAction::Require;
		Fail("One of 'disallow', 'allow', or 'require' expected.");
	}

	void ParseEpisode(MapEntry &entry)
	{
		const std::string episode = MultiString();
		if (episode.empty()) return;
		EpisodeLine line;
		if (episode == "-")
		{
			line.clear = true;
			entry.episodes.push_back(line);
			return;
		}
		std::vector<std::string> parts(1);
		for (char c : episode)
		{
			if (c == '\n') parts.emplace_back();
			else parts.back() += c;
		}
		line.pic = parts[0];
		// [rc4l] The name is unescaped a second time, as UZDoom passes it through strbin1.
		if (parts.size() > 1) line.name = ComputeUMapUnescape(parts[1]);
		if (parts.size() > 2 && !parts[2].empty()) line.key = LowerAscii(parts[2][0]);
		entry.episodes.push_back(line);
	}

	void ParseBossAction(MapEntry &entry)
	{
		const std::string type = Must(Tok::Identifier, "an identifier").text;
		if (EqualNoCase(type, "clear"))
		{
			entry.bossActions.clear();
			entry.bossCleared = true;
			return;
		}
		MustChar(',');
		const int special = MustInt();
		MustChar(',');
		const int tag = MustInt();
		if (ComputeUMapBossActionKept(special, tag)) entry.bossActions.push_back(BossAction{ type, special, tag });
	}

	// [rc4l] An unknown key's values are skipped: numbers, identifiers, strings and booleans, comma-separated.
	void SkipValues()
	{
		do
		{
			if (!CheckValue(true, nullptr))
			{
				if (cur.type != Tok::Identifier && cur.type != Tok::String && cur.type != Tok::True && cur.type != Tok::False)
					Fail("Identifier or value expected");
				Advance();
			}
		} while (CheckChar(','));
	}

	void ParseProperty(MapEntry &entry)
	{
		const std::string key = Must(Tok::Identifier, "a property name").text;
		MustChar('=');

		struct LumpKey { const char *name; std::string MapEntry::*field; };
		static const LumpKey lumpKeys[] = {
			{ "next", &MapEntry::nextMap }, { "nextsecret", &MapEntry::nextSecret }, { "levelpic", &MapEntry::levelPic },
			{ "skytexture", &MapEntry::skyTexture }, { "music", &MapEntry::music }, { "endpic", &MapEntry::endPic },
			{ "exitpic", &MapEntry::exitPic }, { "enterpic", &MapEntry::enterPic }, { "exitanim", &MapEntry::exitAnim },
			{ "enteranim", &MapEntry::enterAnim }, { "interbackdrop", &MapEntry::interBackdrop }, { "intermusic", &MapEntry::interMusic },
			{ "endfinale", &MapEntry::endFinale },
		};
		for (const LumpKey &lumpKey : lumpKeys)
		{
			if (EqualNoCase(key, lumpKey.name))
			{
				LumpName(entry.*lumpKey.field);
				return;
			}
		}

		if (EqualNoCase(key, "levelname")) entry.levelName = MustString();
		else if (EqualNoCase(key, "author")) entry.author = MustString();
		else if (EqualNoCase(key, "label"))
		{
			if (cur.type == Tok::Identifier)
			{
				if (!EqualNoCase(cur.text, "clear")) Fail("Either 'clear' or string constant expected");
				Advance();
				entry.label = "*";
			}
			else entry.label = MustString();
		}
		else if (EqualNoCase(key, "endcast")) entry.endPic = MustBool() ? "$CAST" : "-";
		else if (EqualNoCase(key, "endbunny")) entry.endPic = MustBool() ? "$BUNNY" : "-";
		else if (EqualNoCase(key, "endgame")) entry.endPic = MustBool() ? "!" : "-";
		else if (EqualNoCase(key, "nointermission")) entry.noIntermission = MustBool();
		else if (EqualNoCase(key, "partime")) entry.parTime = MustInt();
		else if (EqualNoCase(key, "intertext"))
		{
			const std::string text = MultiString();
			if (!text.empty()) entry.interText = text;
		}
		else if (EqualNoCase(key, "intertextsecret"))
		{
			const std::string text = MultiString();
			if (!text.empty()) entry.interTextSecret = text;
		}
		else if (EqualNoCase(key, "episode")) ParseEpisode(entry);
		else if (EqualNoCase(key, "bossaction")) ParseBossAction(entry);
		else if (EqualNoCase(key, "jumping")) entry.jumping = ParseAction();
		else if (EqualNoCase(key, "crouching")) entry.crouching = ParseAction();
		else if (EqualNoCase(key, "freeaim")) entry.freeAim = ParseAction();
		else SkipValues();
	}

	void ParseEntry(MapEntry &entry)
	{
		entry.mapName = Must(Tok::Identifier, "a map name").text;
		MustChar('{');
		while (!CheckChar('}')) ParseProperty(entry);
	}
};

} // namespace

bool ComputeParseUMapInfo(const char *text, size_t size, std::vector<MapEntry> &entries, ParseError &error)
{
	try
	{
		Parser parser(text, size);
		parser.Run(entries);
		return true;
	}
	catch (const ScriptError &e)
	{
		error.line = e.line;
		error.message = e.message;
		return false;
	}
}

std::string ComputeUMapUnescape(const std::string &text)
{
	std::string out;
	const char *p = text.c_str();
	char c;
	while ((c = *p++) != 0)
	{
		if (c != '\\')
		{
			out += c;
			continue;
		}
		int value = 0;
		switch (*p)
		{
		case 0: return out;
		case 'a': value = '\a'; break;
		case 'b': value = '\b'; break;
		case 'c': value = '\034'; break;
		case 'f': value = '\f'; break;
		case 'n': value = '\n'; break;
		case 't': value = '\t'; break;
		case 'r': value = '\r'; break;
		case 'v': value = '\v'; break;
		case '\n': p++; continue;
		case 'x':
		case 'X':
			for (int i = 0; i < 2; i++)
			{
				p++;
				const int digit = HexValue(*p);
				if (digit < 0)
				{
					p--;
					break;
				}
				value = (value << 4) + digit;
			}
			break;
		case '0': case '1': case '2': case '3': case '4': case '5': case '6': case '7':
			// [rc4l] strbin shifts before it checks the digit and then skips one more character, kept for the same text.
			for (int i = 0; i < 3; i++)
			{
				value <<= 3;
				if (*p < '0' || *p > '7') break;
				value += *p - '0';
				p++;
			}
			break;
		default: value = (unsigned char)*p; break;
		}
		if (char(value) == 0) return out;
		out += char(value);
		if (*p == 0) return out;
		p++;
	}
	return out;
}

void ComputeMergeUMapEntries(std::vector<MapEntry> &pending, const std::vector<MapEntry> &parsed)
{
	for (const MapEntry &entry : parsed)
	{
		bool replaced = false;
		for (MapEntry &existing : pending)
		{
			if (existing.mapName == entry.mapName)
			{
				existing = entry;
				replaced = true;
				break;
			}
		}
		if (!replaced) pending.push_back(entry);
	}
}

bool ComputeUMapLumpUsed(bool wadHasMapinfo, bool wadHasZMapinfo)
{
	return !wadHasMapinfo && !wadHasZMapinfo;
}

bool ComputeUMapBossActionKept(int special, int tag)
{
	return tag != 0 || special == 11 || special == 51 || special == 52 || special == 124;
}

InterText ComputeUMapInterText(const std::string &text)
{
	if (text.empty()) return InterText::Unset;
	return text == "-" ? InterText::Clear : InterText::Text;
}

EndKind ComputeUMapEndKind(const std::string &endPic)
{
	if (EqualNoCase(endPic, "$CAST")) return EndKind::Cast;
	if (EqualNoCase(endPic, "$BUNNY")) return EndKind::Bunny;
	return EndKind::Pic;
}

UMapExit ComputeUMapExit(bool hasNextMap, bool hasEndPic, FinaleLoad finale)
{
	if (finale == FinaleLoad::Ending) return UMapExit::FinaleEnding;
	if (finale == FinaleLoad::NextMap) return UMapExit::FinaleThenNextMap;
	// [Doruk-Aksoy] Without its finale an end picture still wins over the next map, as it does with no finale named.
	if (hasEndPic) return UMapExit::EndPic;
	return hasNextMap ? UMapExit::NextMap : UMapExit::Default;
}

uint32_t ComputeUMapPlayerActionFlags(uint32_t flags, PlayerAction jumping, PlayerAction crouching, PlayerAction freeAim, const PlayerActionBits &bits)
{
	if (jumping == PlayerAction::Allow || jumping == PlayerAction::Require) flags &= ~bits.jumpNo;
	else if (jumping == PlayerAction::Disallow) flags |= bits.jumpNo;

	if (crouching == PlayerAction::Allow || crouching == PlayerAction::Require) flags &= ~bits.crouchNo;
	else if (crouching == PlayerAction::Disallow) flags |= bits.crouchNo;

	if (freeAim == PlayerAction::Allow) flags &= ~(bits.freelookNo | bits.freelookYes);
	else if (freeAim == PlayerAction::Require) flags = (flags | bits.freelookYes) & ~bits.freelookNo;
	else if (freeAim == PlayerAction::Disallow) flags = (flags | bits.freelookNo) & ~bits.freelookYes;
	return flags;
}

}} // namespace zx::umapinfo
