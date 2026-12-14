// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] fuactl's hidden launch: runs a program on a desktop never shown, so a test suite's engine windows never reach the user's screen.
//
//   hiddenrun <program> [args...]
//   hiddenrun --keep            (the keeper: holds the pool's desktops open, see Keep)
//   hiddenrun --start-keeper    (starts the keeper when none runs, then exits)

#include <windows.h>
#include <cstdio>
#include <cwchar>

static const wchar_t *const kDesktopPrefix = L"fuactl-hidden";

// [Doruk-Aksoy] Every destroyed desktop leaves dwm.exe holding Composition handles it never frees (about 4-5 each), so launches reuse a pool of desktops the keeper holds open rather than making one each.
static const wchar_t *const kSlotPrefix = L"fuactl-hidden-slot-";
static const int kSlotCount = 64;

// [Doruk-Aksoy] uzdoom-launch.ps1's shared desktop, which the keeper holds open as well.
static const wchar_t *const kSharedDesktop = L"fuactl-hidden";

// [Doruk-Aksoy] The keeper's name, for its mutex and its copy in the temp folder; FUACTL_KEEPER_NAME gives a test a keeper of its own.
static const wchar_t *KeeperName()
{
	static wchar_t name[64];
	if (!*name && !GetEnvironmentVariableW(L"FUACTL_KEEPER_NAME", name, 64)) wcscpy_s(name, L"fuactl-hidden-keeper");
	return name;
}

// [Doruk-Aksoy] Held by the one running keeper.
static const wchar_t *KeeperMutex()
{
	static wchar_t mutex[80];
	if (!*mutex) swprintf(mutex, 80, L"Local\\%ls", KeeperName());
	return mutex;
}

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

// [Doruk-Aksoy] Whether the keeper holds a desktop: a pool slot or the shared one, never a per-launch desktop, which would pile up.
static bool KeptDesktop(const wchar_t *name)
{
	return wcscmp(name, kSharedDesktop) == 0 || wcsncmp(name, kSlotPrefix, wcslen(kSlotPrefix)) == 0;
}

struct HeldDesktop
{
	wchar_t name[64];
	HDESK desk;
};
static HeldDesktop g_held[kSlotCount + 1];
static int g_heldCount = 0;

// [Doruk-Aksoy] Opens a kept desktop the keeper does not hold yet, and keeps the handle for good.
static BOOL CALLBACK HoldDesktop(LPWSTR name, LPARAM)
{
	if (!KeptDesktop(name) || wcslen(name) >= 64 || g_heldCount >= kSlotCount + 1) return TRUE;
	for (int i = 0; i < g_heldCount; i++)
	{
		if (wcscmp(g_held[i].name, name) == 0) return TRUE;
	}
	HDESK desk = OpenDesktopW(name, 0, FALSE, DESKTOP_READOBJECTS);
	if (desk)
	{
		wcscpy_s(g_held[g_heldCount].name, name);
		g_held[g_heldCount++].desk = desk;
	}
	return TRUE;
}

// [Doruk-Aksoy] The keeper: one per session, it holds every kept desktop it finds, so none is ever destroyed while it runs.
static int Keep()
{
	HANDLE running = CreateMutexW(nullptr, TRUE, KeeperMutex());
	if (!running || GetLastError() == ERROR_ALREADY_EXISTS) return 0;
	for (;;)
	{
		EnumDesktopsW(GetProcessWindowStation(), HoldDesktop, 0);
		Sleep(1000);
	}
}

// [Doruk-Aksoy] Starts the keeper from a copy in the temp folder, so it never locks this build's exe, detached and inheriting no handle, so whoever reads this process's output never waits on it.
static void StartKeeper()
{
	HANDLE running = OpenMutexW(SYNCHRONIZE, FALSE, KeeperMutex());
	if (running)
	{
		CloseHandle(running);
		return;
	}
	wchar_t self[MAX_PATH], temp[MAX_PATH], copy[MAX_PATH];
	if (!GetModuleFileNameW(nullptr, self, MAX_PATH) || !GetTempPathW(MAX_PATH, temp)) return;
	swprintf(copy, MAX_PATH, L"%ls%ls.exe", temp, KeeperName());
	// [Doruk-Aksoy] A copy already in use belongs to a keeper starting at the same moment, which the mutex settles.
	CopyFileW(self, copy, FALSE);
	wchar_t line[MAX_PATH + 16];
	swprintf(line, MAX_PATH + 16, L"\"%ls\" --keep", copy);
	STARTUPINFOW si = {};
	si.cb = sizeof(si);
	PROCESS_INFORMATION pi = {};
	const DWORD flags = DETACHED_PROCESS | CREATE_NEW_PROCESS_GROUP;
	// [Doruk-Aksoy] It runs in the temp folder too, as the launching build's folder for a working folder would keep that worktree from being removed.
	if (!CreateProcessW(nullptr, line, nullptr, nullptr, FALSE, flags | CREATE_BREAKAWAY_FROM_JOB, nullptr, temp, &si, &pi) &&
		!CreateProcessW(nullptr, line, nullptr, nullptr, FALSE, flags, nullptr, temp, &si, &pi))
	{
		return;
	}
	CloseHandle(pi.hThread);
	CloseHandle(pi.hProcess);
}

static BOOL CALLBACK NoteVisibleWindow(HWND window, LPARAM found)
{
	if (!IsWindowVisible(window)) return TRUE;
	*reinterpret_cast<bool *>(found) = true;
	return FALSE;
}

// [Doruk-Aksoy] Takes the first pool desktop no other launch holds and no window is left on (a crash dialog would cover the program), naming it in desktop, or returns null when every slot is taken.
static HDESK TakeSlot(wchar_t *desktop, size_t size, HANDLE *slot)
{
	for (int n = 0; n < kSlotCount; n++)
	{
		wchar_t mutexName[64];
		swprintf(mutexName, 64, L"Local\\%ls%d", kSlotPrefix, n);
		HANDLE mutex = CreateMutexW(nullptr, FALSE, mutexName);
		if (!mutex) continue;
		DWORD taken = WaitForSingleObject(mutex, 0);
		if (taken != WAIT_OBJECT_0 && taken != WAIT_ABANDONED)
		{
			CloseHandle(mutex);
			continue;
		}
		swprintf(desktop, size, L"%ls%d", kSlotPrefix, n);
		HDESK desk = CreateDesktopW(desktop, nullptr, nullptr, 0, GENERIC_ALL, nullptr);
		bool covered = false;
		if (desk) EnumDesktopWindows(desk, NoteVisibleWindow, reinterpret_cast<LPARAM>(&covered));
		if (desk && !covered)
		{
			*slot = mutex;
			return desk;
		}
		if (desk) CloseDesktop(desk);
		ReleaseMutex(mutex);
		CloseHandle(mutex);
	}
	return nullptr;
}

int wmain()
{
	wchar_t *command = AfterProgramName(GetCommandLineW());
	if (wcscmp(command, L"--keep") == 0) return Keep();
	if (wcscmp(command, L"--start-keeper") == 0)
	{
		StartKeeper();
		return 0;
	}
	if (!*command)
	{
		fwprintf(stderr, L"usage: hiddenrun <program> [args...]\n");
		return 1;
	}
	StartKeeper();
	// [rc4l] Each launch gets a desktop of its own, so no other window ever covers it and GL reads back only its own pixels.
	// [Doruk-Aksoy] Of its own while it runs: a pool slot, or a desktop made for it alone when all 64 are taken.
	wchar_t desktop[64];
	HANDLE slot = nullptr;
	HDESK desk = TakeSlot(desktop, 64, &slot);
	if (!desk)
	{
		swprintf(desktop, 64, L"%ls-%lu", kDesktopPrefix, GetCurrentProcessId());
		desk = CreateDesktopW(desktop, nullptr, nullptr, 0, GENERIC_ALL, nullptr);
	}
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
	wchar_t deskName[80];
	swprintf(deskName, 80, L"WinSta0\\%ls", desktop);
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
	if (slot)
	{
		ReleaseMutex(slot);
		CloseHandle(slot);
	}
	return (int)code;
}
