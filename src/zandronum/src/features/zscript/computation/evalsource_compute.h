// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The script fua_zs_eval compiles: a line of statements as the body of a static function in a class of its own.
#pragma once

#include <string>

namespace zs {

// [rc4l] The language version an evaluated line is compiled at, the version FUA's port follows.
constexpr const char *EvalVersion = "4.15.1";

// [rc4l] The name of the class the n-th evaluated line is compiled into, unique so each line compiles afresh.
std::string ComputeEvalClassName(unsigned serial);

// [rc4l] A ZScript file holding the line as the body of className's static Run(), with a semicolon added when the line ends without one or a closing brace.
std::string ComputeEvalSource(const std::string &line, const std::string &className);

// [rc4l] The line a console command carries: its one quoted argument as the console unescaped it, else the raw text after the command's name.
std::string ComputeEvalCommandLine(const std::string &commandLine, int argc, const std::string &firstArg);

} // namespace zs
