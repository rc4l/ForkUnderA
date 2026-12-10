// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The pure parts of running a script native through FUA's DECORATE action of the same name: the actions a DECORATE lump declares, and how a script call's arguments fill one's parameters.
#ifndef ZS_DECORATEACTIONS_COMPUTE_H
#define ZS_DECORATEACTIONS_COMPUTE_H

#include <string>
#include <vector>

namespace zs {

// [rc4l] One `action native` a DECORATE lump declares: its class, its name and DECORATE's argument codes (thingdef_parse.cpp's, upper case where required).
struct DecorateActionDecl
{
	std::string Class;
	std::string Name;
	std::string Codes;
};

// [rc4l] Every `action native` in a DECORATE lump's text, each under the ACTOR it sits in.
std::vector<DecorateActionDecl> ComputeDecorateActions(const std::string &text);

// [rc4l] A script parameter's kind, as a DECORATE argument reads it.
enum class ScriptArg { Int, Bool, Float, Sound, Name, String, StateLabel, State, Color, Class, Other };

// [rc4l] What a script native gives back: nothing, an action's success or count, the state it jumps to, or anything else.
enum class ScriptResult { None, Value, State, Other };

// [rc4l] Whether a script argument of a kind can fill a DECORATE parameter of a code.
bool ComputeDecorateArgFits(ScriptArg kind, char code);

// [rc4l] How a script native's call fills a DECORATE action's parameters; Source holds, per fixed parameter, the script argument's index or -1 for DECORATE's default.
struct DecorateCallPlan
{
	bool Ok;
	std::string Why;
	std::string Codes;
	std::vector<int> Source;
	bool VarArgs;
};

// [rc4l] The plan to run a DECORATE action for a script native: each argument where the kinds fit, DECORATE's default for an optional parameter the script lacks, and none when a kind or the count differs or the result is no value or state.
DecorateCallPlan ComputeDecorateCallPlan(const std::vector<ScriptArg> &script, bool scriptVarArgs, ScriptResult result, const std::string &codes);

} // namespace zs

#endif // ZS_DECORATEACTIONS_COMPUTE_H
