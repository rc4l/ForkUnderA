// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/zscript/computation/evalsource_compute.h"

namespace zs {

std::string ComputeEvalClassName(unsigned serial)
{
	return "FuaZsEval" + std::to_string(serial);
}

std::string ComputeEvalSource(const std::string &line, const std::string &className)
{
	const size_t last = line.find_last_not_of(" \t\r\n");
	std::string body = last == std::string::npos ? std::string() : line.substr(0, last + 1);
	if (!body.empty() && body.back() != ';' && body.back() != '}') body += ';';
	return std::string("version \"") + EvalVersion + "\"\n"
		"class " + className + "\n{\n\tstatic void Run()\n\t{\n\t\t" + body + "\n\t}\n}\n";
}

std::string ComputeEvalCommandLine(const std::string &commandLine, int argc, const std::string &firstArg)
{
	const size_t nameEnd = commandLine.find_first_of(" \t");
	const size_t start = nameEnd == std::string::npos ? std::string::npos : commandLine.find_first_not_of(" \t", nameEnd);
	if (start == std::string::npos) return std::string();
	if (argc == 2 && commandLine[start] == '"') return firstArg;
	return commandLine.substr(start);
}

} // namespace zs
