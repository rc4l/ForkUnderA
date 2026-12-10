// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The console and error handler of the headless ZScript target: output is kept for the tests to read, errors throw.
#include "headless.h"
#include "i_system.h"
#include "doomtype.h"
#include "doomerrors.h"
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <chrono>
#include <vector>

namespace
{
	std::string &Output()
	{
		static std::string out;
		return out;
	}

	std::string Format(const char *fmt, va_list args)
	{
		va_list copy;
		va_copy(copy, args);
		const int n = vsnprintf(nullptr, 0, fmt, copy);
		va_end(copy);
		std::string s(n > 0 ? size_t(n) : 0, '\0');
		if (n > 0) vsnprintf(&s[0], size_t(n) + 1, fmt, args);
		return s;
	}
}

std::string zs_headless::TakeOutput()
{
	std::string out;
	out.swap(Output());
	return out;
}

int STACK_ARGS Printf(int, const char *fmt, ...)
{
	va_list args;
	va_start(args, fmt);
	const std::string s = Format(fmt, args);
	va_end(args);
	Output() += s;
	return int(s.size());
}

int STACK_ARGS Printf(const char *fmt, ...)
{
	va_list args;
	va_start(args, fmt);
	const std::string s = Format(fmt, args);
	va_end(args);
	Output() += s;
	return int(s.size());
}

int STACK_ARGS DPrintf(const char *fmt, ...)
{
	va_list args;
	va_start(args, fmt);
	const std::string s = Format(fmt, args);
	va_end(args);
	Output() += s;
	return int(s.size());
}

void I_Error(const char *fmt, ...)
{
	va_list args;
	va_start(args, fmt);
	const std::string s = Format(fmt, args);
	va_end(args);
	throw CRecoverableError(s.c_str());
}

void I_FatalError(const char *fmt, ...)
{
	va_list args;
	va_start(args, fmt);
	const std::string s = Format(fmt, args);
	va_end(args);
	throw CFatalError(s.c_str());
}

int PrintString(int, const char *string)
{
	Output() += string;
	return int(strlen(string));
}

int VPrintf(int, const char *format, va_list parms)
{
	const std::string s = Format(format, parms);
	Output() += s;
	return int(s.size());
}

unsigned int I_MSTime()
{
	static const auto start = std::chrono::steady_clock::now();
	return unsigned(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count());
}

void atterm(void (*func)(void))
{
	static std::vector<void (*)(void)> funcs;
	funcs.push_back(func);
}

// [rc4l] The name table's teardown clears the console's tab completions, which a headless run has none of.
void C_ClearTabCommands()
{
}
