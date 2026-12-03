// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] fuactl's hidden launch: runs a program on a desktop never shown, so a test suite's engine windows never reach the user's screen.
//
//   hiddenrun <program> [args...]

#include <windows.h>
#include <cstdio>
#include <cwchar>

// [rc4l] Each launch gets a desktop of its own, so no other window ever covers it and GL reads back only its own pixels.
static const wchar_t *const kDesktopPrefix = L"fuactl-hidden";

// [rc4l] This process's command line after its own program name, quoted or not.
static wchar_t *AfterProgramName(wchar_t *line)
{
	if (*line == L'"')
	{
		++line;
		while (*line && *line != L'"') ++line;
		if (*line) ++line;
	}
	else
	{
		while (*line && *line != L' ' && *line != L'\t') ++line;
	}
	while (*line == L' ' || *line == L'\t') ++line;
	return line;
}

// [Doruk-Aksoy] FUACTL_LOW_PRIORITY=1, which a scenario suite sets, holds the program below normal priority so the user's own work keeps the CPU.
static bool LowPriority()
{
	wchar_t value[4] = {};
	return GetEnvironmentVariableW(L"FUACTL_LOW_PRIORITY", value, 4) == 1 && value[0] == L'1';
}

int wmain()
{
	wchar_t *command = AfterProgramName(GetCommandLineW());
	if (!*command)
	{
		fwprintf(stderr, L"usage: hiddenrun <program> [args...]\n");
		return 1;
	}
	wchar_t desktop[64];
	swprintf(desktop, 64, L"%ls-%lu", kDesktopPrefix, GetCurrentProcessId());
	HDESK desk = CreateDesktopW(desktop, nullptr, nullptr, 0, GENERIC_ALL, nullptr);
	if (!desk)
	{
		fwprintf(stderr, L"hiddenrun: CreateDesktop failed (%lu)\n", GetLastError());
		return 1;
	}
	// [rc4l] The program dies with this process, as the job kills it when its last handle closes.
	HANDLE job = CreateJobObjectW(nullptr, nullptr);
	JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits = {};
	limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
	// [Doruk-Aksoy] A job limit, since the engine sets its own class at startup (clock calibration, a server's ABOVE_NORMAL) and on activation.
	if (LowPriority())
	{
		limits.BasicLimitInformation.LimitFlags |= JOB_OBJECT_LIMIT_PRIORITY_CLASS;
		limits.BasicLimitInformation.PriorityClass = BELOW_NORMAL_PRIORITY_CLASS;
	}
	if (!job || !SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof(limits)))
	{
		fwprintf(stderr, L"hiddenrun: job object failed (%lu)\n", GetLastError());
		return 1;
	}

	// [rc4l] The program gets this process's standard handles, environment and folder.
	wchar_t deskName[64];
	swprintf(deskName, 64, L"WinSta0\\%ls", desktop);
	STARTUPINFOW si = {};
	si.cb = sizeof(si);
	si.lpDesktop = deskName;
	si.dwFlags = STARTF_USESTDHANDLES;
	si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
	si.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
	si.hStdError = GetStdHandle(STD_ERROR_HANDLE);
	PROCESS_INFORMATION pi = {};
	if (!CreateProcessW(nullptr, command, nullptr, nullptr, TRUE, CREATE_SUSPENDED, nullptr, nullptr, &si, &pi))
	{
		fwprintf(stderr, L"hiddenrun: could not start %ls (%lu)\n", command, GetLastError());
		return 1;
	}
	AssignProcessToJobObject(job, pi.hProcess);
	ResumeThread(pi.hThread);
	CloseHandle(pi.hThread);
	fwprintf(stderr, L"hiddenrun: pid %lu on desktop %ls\n", pi.dwProcessId, desktop);
	fflush(stderr);

	// [rc4l] The exit code is the program's, as fuactl reads an engine's exit from it.
	WaitForSingleObject(pi.hProcess, INFINITE);
	DWORD code = 1;
	GetExitCodeProcess(pi.hProcess, &code);
	CloseHandle(pi.hProcess);
	CloseHandle(job);
	CloseDesktop(desk);
	return (int)code;
}
