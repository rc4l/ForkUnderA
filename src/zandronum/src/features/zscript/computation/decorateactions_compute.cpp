// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/zscript/computation/decorateactions_compute.h"

#include <cctype>

namespace zs {

namespace {

struct Token
{
	std::string Text;
	bool Word;
	bool LineStart;
};

bool IsWordChar(char c)
{
	return std::isalnum(static_cast<unsigned char>(c)) || c == '_';
}

// [rc4l] The lump's words, quoted strings and single characters, comments skipped, each marked when it starts its line.
std::vector<Token> Tokens(const std::string &text)
{
	std::vector<Token> out;
	bool lineStart = true;
	size_t i = 0;
	while (i < text.size())
	{
		const char c = text[i];
		if (c == '\n')
		{
			lineStart = true;
			i++;
		}
		else if (std::isspace(static_cast<unsigned char>(c)))
		{
			i++;
		}
		else if (text.compare(i, 2, "//") == 0)
		{
			while (i < text.size() && text[i] != '\n') i++;
		}
		else if (text.compare(i, 2, "/*") == 0)
		{
			const size_t end = text.find("*/", i + 2);
			for (const size_t stop = end == std::string::npos ? text.size() : end + 2; i < stop; i++)
			{
				if (text[i] == '\n') lineStart = true;
			}
		}
		else if (c == '"')
		{
			size_t j = i + 1;
			while (j < text.size() && text[j] != '"')
			{
				j += text[j] == '\\' ? 2 : 1;
			}
			out.push_back({ text.substr(i, j + 1 - i), false, lineStart });
			lineStart = false;
			i = j + 1;
		}
		else if (IsWordChar(c))
		{
			size_t j = i;
			while (j < text.size() && IsWordChar(text[j])) j++;
			out.push_back({ text.substr(i, j - i), true, lineStart });
			lineStart = false;
			i = j;
		}
		else
		{
			out.push_back({ std::string(1, c), false, lineStart });
			lineStart = false;
			i++;
		}
	}
	return out;
}

bool Is(const Token &t, const char *word)
{
	if (!t.Word || t.Text.size() != std::char_traits<char>::length(word)) return false;
	for (size_t i = 0; i < t.Text.size(); i++)
	{
		if (std::tolower(static_cast<unsigned char>(t.Text[i])) != std::tolower(static_cast<unsigned char>(word[i]))) return false;
	}
	return true;
}

// [rc4l] One parameter's code, as thingdef_parse.cpp's ParseActionDef gives it, from its tokens.
char Code(const std::vector<Token> &param)
{
	size_t i = 0;
	while (i < param.size() && (Is(param[i], "coerce") || Is(param[i], "native"))) i++;
	if (i == param.size()) return 0;
	if (param[i].Text == ".") return '+';
	char code = 'x';
	if (Is(param[i], "float") || Is(param[i], "double")) code = 'y';
	else if (Is(param[i], "sound")) code = 's';
	else if (Is(param[i], "string") || Is(param[i], "name")) code = 't';
	else if (Is(param[i], "state")) code = 'l';
	else if (Is(param[i], "color")) code = 'c';
	else if (Is(param[i], "class")) code = 'm';
	for (const Token &t : param)
	{
		if (t.Text == "=") return code;
	}
	return char(std::toupper(static_cast<unsigned char>(code)));
}

} // namespace

std::vector<DecorateActionDecl> ComputeDecorateActions(const std::string &text)
{
	std::vector<DecorateActionDecl> out;
	const std::vector<Token> tokens = Tokens(text);
	std::string cls;
	for (size_t i = 0; i < tokens.size(); i++)
	{
		if (tokens[i].LineStart && Is(tokens[i], "actor") && i + 1 < tokens.size())
		{
			const std::string &name = tokens[i + 1].Text;
			cls = !name.empty() && name[0] == '"' ? name.substr(1, name.size() - 2) : name;
			continue;
		}
		if (!(Is(tokens[i], "action") && i + 3 < tokens.size() && Is(tokens[i + 1], "native") && tokens[i + 2].Word && tokens[i + 3].Text == "(")) continue;
		DecorateActionDecl decl = { cls, tokens[i + 2].Text, std::string() };
		std::vector<Token> param;
		size_t j = i + 4;
		for (int depth = 1; j < tokens.size(); j++)
		{
			const std::string &t = tokens[j].Text;
			if (t == "(") depth++;
			if (t == ")" && --depth == 0) break;
			if (depth == 1 && t == ",")
			{
				if (const char c = Code(param)) decl.Codes += c;
				param.clear();
			}
			else
			{
				param.push_back(tokens[j]);
			}
		}
		if (const char c = Code(param)) decl.Codes += c;
		out.push_back(decl);
		i = j;
	}
	return out;
}

bool ComputeDecorateArgFits(ScriptArg kind, char code)
{
	switch (std::tolower(static_cast<unsigned char>(code)))
	{
	case 'x':
	case 'y':
		return kind == ScriptArg::Int || kind == ScriptArg::Bool || kind == ScriptArg::Float;
	case 's':
		return kind == ScriptArg::Sound || kind == ScriptArg::Name || kind == ScriptArg::String;
	case 't':
		return kind == ScriptArg::Name || kind == ScriptArg::String;
	case 'l':
		return kind == ScriptArg::StateLabel || kind == ScriptArg::State;
	case 'c':
		return kind == ScriptArg::Color || kind == ScriptArg::Int;
	case 'm':
		return kind == ScriptArg::Class || kind == ScriptArg::Name || kind == ScriptArg::String;
	default:
		return false;
	}
}

bool ComputeActionHandsBackActors(const std::string &action)
{
	std::string lower = action;
	for (char &c : lower) c = char(std::tolower(static_cast<unsigned char>(c)));
	return lower == "a_fireprojectile" || lower == "a_firecustommissile";
}

DecorateCallPlan ComputeDecorateCallPlan(const std::vector<ScriptArg> &script, bool scriptVarArgs, ScriptResult result, const std::string &codes, bool handsBackActors)
{
	DecorateCallPlan plan = { false, std::string(), std::string(), std::vector<int>(), false };
	const size_t plus = codes.find('+');
	plan.VarArgs = plus != std::string::npos;
	const std::string fixed = codes.substr(0, plus);
	if (result == ScriptResult::Other)
	{
		plan.Why = "its result is neither a value, a state nor objects";
		return plan;
	}
	if (result == ScriptResult::Objects && !handsBackActors)
	{
		plan.Why = "its result is objects, which FUA's action does not hand back";
		return plan;
	}
	if (plan.VarArgs != scriptVarArgs || (plan.VarArgs && (fixed.empty() || script.size() != fixed.size())))
	{
		plan.Why = "one of them takes more arguments after its last";
		return plan;
	}
	if (script.size() > fixed.size())
	{
		plan.Why = "FUA's takes fewer arguments";
		return plan;
	}
	for (size_t i = 0; i < fixed.size(); i++)
	{
		const char code = fixed[i];
		if (i >= script.size() && std::isupper(static_cast<unsigned char>(code)))
		{
			plan.Why = "FUA's needs an argument the script's lacks";
			return plan;
		}
		if (i < script.size() && !ComputeDecorateArgFits(script[i], code))
		{
			plan.Why = "argument " + std::to_string(i + 1) + " is of another kind";
			return plan;
		}
		plan.Codes += char(std::tolower(static_cast<unsigned char>(code)));
		plan.Source.push_back(i < script.size() ? int(i) : -1);
	}
	plan.Ok = true;
	return plan;
}

ArgSource ComputeDecorateArgSource(int source, bool passed, bool optional, bool decorateDefaults, bool atScriptDefault)
{
	if (source < 0 || (optional && decorateDefaults && (!passed || atScriptDefault))) return ArgSource::DecorateDefault;
	return passed ? ArgSource::Script : ArgSource::ScriptDefault;
}

} // namespace zs
