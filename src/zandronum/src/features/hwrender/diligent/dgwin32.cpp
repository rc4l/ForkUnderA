// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Win32 window creation for the Diligent backend, isolated in its own translation unit.
//
// It is separate for a concrete build reason. `windows_build.ps1` reshapes the Windows SDK into
// `dxsdk/Include` (the engine needs DirectX 9 headers that ship nowhere else), and that directory is
// on the global include path -- so a plain `#include <windows.h>` in a file that also pulls Diligent
// headers resolves to the reshaped copies and collides with the real SDK: `DWORD` redefined,
// `_BitScanForward` "cannot overload a function with extern C linkage", and a hundred more.
//
// Keeping Win32 here (with the same WIN32_LEAN_AND_MEAN prologue every other win32/ file uses, which
// is what makes it resolve correctly) and handing the caller an opaque `void*` means the Diligent TU
// never includes windows.h at all. It also compiles at the engine's C++14 rather than the C++17 the
// Diligent headers force.

#ifdef FUA_DILIGENT

#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0500
#define _WIN32_IE 0x0500
#include <windows.h>
#include <GL/gl.h>   // [Doruk-Aksoy] glGetString for Fua_ProbeOpenGL
#include "win32/resource.h"   // [rc4l] IDI_ICONST, the application icon

// [rc4l] The engine's own window, declared at GLOBAL scope. Inside the namespace this names
// zx::hwrender::Window, which nothing defines, and only the linker notices.
extern HWND Window;

#include "features/hwrender/diligent/dgplatform.h"   // [rc4l] Diligent-free, so this TU still never sees a Diligent header
#include "features/hwrender/computation/glwarm_compute.h"
#include "features/hwrender/computation/glbinary_compute.h"   // [Doruk-Aksoy] a helper's binaries kept in the bytecode cache's records
#include "features/server-hosting/computation/hostargs_compute.h"   // [Doruk-Aksoy] JoinWindowsCommandLine
#include <shellapi.h>   // [Doruk-Aksoy] CommandLineToArgvW
#include <cstddef>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace zx { namespace hwrender {

static LRESULT CALLBACK DgWndProc(HWND h, UINT msg, WPARAM w, LPARAM l)
{
	// [rc4l] The console owns this window's lifetime, not its close button -- destroying it out from
	// under a live swapchain would take the device with it.
	if (msg == WM_CLOSE) return 0;
	return DefWindowProc(h, msg, w, l);
}

// [rc4l] Keep the embedded surface exactly over the engine's client area, as a mode change resizes it.
void Fua_SyncBackendWindowToParent(void *hwnd)
{
	HWND h = (HWND)hwnd;
	if (h == NULL || GetParent(h) == NULL) return;
	RECT cr;
	if (!GetClientRect(GetParent(h), &cr)) return;
	// [rc4l] A MINIMIZED parent has a client rect of nothing, and following it collapses the
	// swapchain to a single pixel -- everything drawn until the window comes back is drawn into it.
	// With fua_render_in_background on, those frames are the point: a minimized capture came out
	// 1x1 while reporting a healthy 0.45 ms and 126 batches, which is the most convincing way for a
	// frame to be wrong. Keeping the last good size costs nothing; restoring sends a real rect and
	// the next sync follows it, which is the path a drag already takes.
	if (cr.right <= 0 || cr.bottom <= 0) return;
	RECT own;
	if (GetClientRect(h, &own) &&
		own.right == cr.right && own.bottom == cr.bottom) return;
	SetWindowPos(h, HWND_TOP, 0, 0, cr.right, cr.bottom, SWP_NOACTIVATE);
}

void *Fua_CreateBackendWindow(const char *title, int w, int h)
{
	static bool registered = false;
	if (!registered)
	{
		WNDCLASSEXA wc;
		memset(&wc, 0, sizeof(wc));
		wc.cbSize = sizeof(wc);
		// [Doruk-Aksoy] A DC of its own, which a GL context made on the window keeps for its life.
		wc.style = CS_OWNDC;
		wc.lpfnWndProc = DgWndProc;
		wc.hInstance = GetModuleHandle(NULL);
		wc.hCursor = LoadCursor(NULL, IDC_ARROW);
		wc.hIcon = LoadIcon(wc.hInstance, MAKEINTRESOURCE(IDI_ICONST));
		wc.lpszClassName = "FuaDiligentWnd";
		if (!RegisterClassExA(&wc)) return NULL;
		registered = true;
	}

	// [rc4l] A disabled child covering the engine window's client area, so input stays with the engine's window and the only pixels are the backend's.
	if (Window == NULL) return NULL;
	RECT cr;
	GetClientRect(Window, &cr);
	HWND child = CreateWindowExA(0, "FuaDiligentWnd", title, WS_CHILD | WS_VISIBLE | WS_DISABLED,
		0, 0, cr.right, cr.bottom, Window, NULL, GetModuleHandle(NULL), NULL);
	return (void *)child;
}

// [rc4l] The engine's own message pump does not service this window, so it would otherwise show as
// "not responding" and never repaint. Called once per presented frame.
// [rc4l] The swapchain follows the surface's size itself.
bool Fua_BackendSurfaceSize(void *, int &, int &) { return false; }

bool Fua_BackendClientSize(void *window, int &w, int &h)
{
	RECT rc;
	if (window == NULL || !GetClientRect((HWND)window, &rc)) return false;
	w = rc.right - rc.left;
	h = rc.bottom - rc.top;
	return true;
}

void Fua_PumpBackendWindow(void *hwnd)
{
	MSG msg;
	while (PeekMessage(&msg, (HWND)hwnd, 0, 0, PM_REMOVE))
	{
		TranslateMessage(&msg);
		DispatchMessage(&msg);
	}
}

void Fua_KeepWindowResponsive()
{
	// [Doruk-Aksoy] Windows counts a thread responsive by when it last looked at its input, so input is peeked and left queued, running no window procedure.
	MSG msg;
	PeekMessage(&msg, NULL, 0, 0, PM_NOREMOVE | PM_QS_INPUT);
}

bool Fua_BackendWindowHandles(void *window, BackendWindowHandles &out)
{
	memset(&out, 0, sizeof(out));
	out.hwnd = window;
	return window != NULL;
}

// [rc4l] The Vulkan loader is a system DLL here, found without help.
void Fua_PrepareVulkanLoader() {}

bool Fua_ProbeOpenGL(std::string &version, std::string &renderer, std::string &extensions, std::string &why)
{
	why.clear();
	static bool registered = false;
	if (!registered)
	{
		WNDCLASSA wc;
		memset(&wc, 0, sizeof(wc));
		wc.style = CS_OWNDC;
		wc.lpfnWndProc = DefWindowProcA;
		wc.hInstance = GetModuleHandle(NULL);
		wc.lpszClassName = "FuaGLProbe";
		if (!RegisterClassA(&wc)) return false;
		registered = true;
	}
	HWND w = CreateWindowExA(0, "FuaGLProbe", "", WS_POPUP, 0, 0, 1, 1, NULL, NULL, GetModuleHandle(NULL), NULL);
	if (w == NULL) return false;
	HDC dc = GetDC(w);
	PIXELFORMATDESCRIPTOR pfd;
	memset(&pfd, 0, sizeof(pfd));
	pfd.nSize = sizeof(pfd);
	pfd.nVersion = 1;
	pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
	pfd.iPixelType = PFD_TYPE_RGBA;
	pfd.cColorBits = 32;
	pfd.cDepthBits = 24;
	pfd.iLayerType = PFD_MAIN_PLANE;
	bool ok = false;
	const int format = ChoosePixelFormat(dc, &pfd);
	if (format != 0 && SetPixelFormat(dc, format, &pfd))
	{
		// [Doruk-Aksoy] A compatibility context, which on Windows reports the driver's highest version and its whole extension string.
		HGLRC rc = wglCreateContext(dc);
		if (rc != NULL && wglMakeCurrent(dc, rc))
		{
			auto read = [](GLenum e) { const char *s = (const char *)glGetString(e); return std::string(s != NULL ? s : ""); };
			version = read(GL_VERSION);
			renderer = read(GL_RENDERER);
			extensions = read(GL_EXTENSIONS);
			ok = !version.empty();
			wglMakeCurrent(NULL, NULL);
		}
		if (rc != NULL) wglDeleteContext(rc);
	}
	ReleaseDC(w, dc);
	DestroyWindow(w);
	return ok;
}

// [Doruk-Aksoy] Diligent makes its own WGL context on the window, and frees it with the device.
bool Fua_AppMakesGLContext() { return false; }
bool Fua_MakeBackendGLContext(void *, bool, std::string &) { return true; }
bool Fua_WindowCarriesBackendGL(void *) { return false; }
void Fua_ReleaseBackendGLContext() {}

// [rc4l] Un-minimizes the engine's own window without taking focus, since GL reads nothing back from a minimized one; true if it was minimized.
bool Fua_RestoreEngineWindow()
{
	if (Window == NULL || !IsIconic(Window)) return false;
	ShowWindow(Window, SW_SHOWNOACTIVATE);
	return true;
}

std::string Fua_ExeStamp()
{
	char path[MAX_PATH];
	WIN32_FILE_ATTRIBUTE_DATA info;
	const DWORD len = GetModuleFileNameA(NULL, path, MAX_PATH);
	if (len == 0 || len >= MAX_PATH || !GetFileAttributesExA(path, GetFileExInfoStandard, &info)) return "";
	return std::to_string(info.nFileSizeLow) + ":" + std::to_string(info.ftLastWriteTime.dwHighDateTime) + "." + std::to_string(info.ftLastWriteTime.dwLowDateTime);
}

bool Fua_LibrariesLoad(const std::string &first, const std::string &second)
{
	HMODULE a = LoadLibraryA(first.c_str());
	HMODULE b = a != NULL ? LoadLibraryA(second.c_str()) : NULL;
	if (b != NULL) FreeLibrary(b);
	if (a != NULL) FreeLibrary(a);
	return b != NULL;
}

std::vector<std::pair<std::string, double>> Fua_SubfolderAges(const std::string &dir)
{
	std::vector<std::pair<std::string, double>> out;
	FILETIME nowFt;
	GetSystemTimeAsFileTime(&nowFt);
	const ULONGLONG now = ((ULONGLONG)nowFt.dwHighDateTime << 32) | nowFt.dwLowDateTime;
	WIN32_FIND_DATAA fd;
	HANDLE h = FindFirstFileA((dir + "/*").c_str(), &fd);
	if (h == INVALID_HANDLE_VALUE) return out;
	do
	{
		if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || strcmp(fd.cFileName, ".") == 0 || strcmp(fd.cFileName, "..") == 0) continue;
		const ULONGLONG written = ((ULONGLONG)fd.ftLastWriteTime.dwHighDateTime << 32) | fd.ftLastWriteTime.dwLowDateTime;
		// [Doruk-Aksoy] FILETIME counts 100 ns steps, 864e9 of them a day.
		out.emplace_back(fd.cFileName, now > written ? (double)(now - written) / 864e9 : 0.0);
	} while (FindNextFileA(h, &fd));
	FindClose(h);
	return out;
}

void Fua_RemoveFlatFolder(const std::string &dir)
{
	WIN32_FIND_DATAA fd;
	HANDLE h = FindFirstFileA((dir + "/*").c_str(), &fd);
	if (h != INVALID_HANDLE_VALUE)
	{
		do
		{
			if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) DeleteFileA((dir + "/" + fd.cFileName).c_str());
		} while (FindNextFileA(h, &fd));
		FindClose(h);
	}
	RemoveDirectoryA(dir.c_str());
}

// [Doruk-Aksoy] UTF-8 to UTF-16 and back, as helpers' paths and command lines cross between the two.
static std::wstring Wide(const std::string &s)
{
	const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), NULL, 0);
	std::wstring out(n > 0 ? (size_t)n : 0, L'\0');
	if (n > 0) MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &out[0], n);
	return out;
}

static std::string Narrow(const wchar_t *s)
{
	const int n = WideCharToMultiByte(CP_UTF8, 0, s, -1, NULL, 0, NULL, NULL);
	std::string out(n > 1 ? (size_t)(n - 1) : 0, '\0');
	if (n > 1) WideCharToMultiByte(CP_UTF8, 0, s, -1, &out[0], n, NULL, NULL);
	return out;
}

std::string Fua_WriteHelperFile(const std::string &bytes)
{
	wchar_t dir[MAX_PATH + 1], path[MAX_PATH + 1];
	const DWORD len = GetTempPathW(MAX_PATH + 1, dir);
	if (len == 0 || len > MAX_PATH || GetTempFileNameW(dir, L"fua", 0, path) == 0) return "";
	HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_TEMPORARY, NULL);
	DWORD written = 0;
	const bool ok = f != INVALID_HANDLE_VALUE && WriteFile(f, bytes.data(), (DWORD)bytes.size(), &written, NULL) && written == bytes.size();
	if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
	if (!ok) { DeleteFileW(path); return ""; }
	return Narrow(path);
}

void Fua_RemoveHelperFile(const std::string &path)
{
	if (!path.empty()) DeleteFileW(Wide(path).c_str());
}

// [Doruk-Aksoy] The job every helper joins before it runs, which the system ends with all in it once this process ends and its handle closes.
static HANDLE HelperJob()
{
	static HANDLE job = NULL;
	if (job != NULL) return job;
	job = CreateJobObjectW(NULL, NULL);
	if (job == NULL) return NULL;
	JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits;
	memset(&limits, 0, sizeof(limits));
	limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
	if (!SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof(limits)))
	{
		CloseHandle(job);
		job = NULL;
	}
	return job;
}

void *Fua_StartHelper(const std::vector<std::string> &args)
{
	wchar_t exe[32768];
	const DWORD len = GetModuleFileNameW(NULL, exe, 32768);
	HANDLE job = HelperJob();
	if (job == NULL || len == 0 || len >= 32768) return NULL;
	std::vector<std::string> all = { Narrow(exe) };
	all.insert(all.end(), args.begin(), args.end());
	std::wstring line = Wide(zx::JoinWindowsCommandLine(all));
	STARTUPINFOW startup;
	memset(&startup, 0, sizeof(startup));
	startup.cb = sizeof(startup);
	startup.dwFlags = STARTF_USESHOWWINDOW;
	startup.wShowWindow = SW_HIDE;
	PROCESS_INFORMATION info;
	memset(&info, 0, sizeof(info));
	// [Doruk-Aksoy] Suspended until it is in the job, so it never runs unbound.
	if (!CreateProcessW(exe, &line[0], NULL, NULL, FALSE, CREATE_SUSPENDED | CREATE_NO_WINDOW | BELOW_NORMAL_PRIORITY_CLASS, NULL, NULL, &startup, &info)) return NULL;
	if (!AssignProcessToJobObject(job, info.hProcess))
	{
		TerminateProcess(info.hProcess, 1);
		CloseHandle(info.hThread);
		CloseHandle(info.hProcess);
		return NULL;
	}
	ResumeThread(info.hThread);
	CloseHandle(info.hThread);
	return info.hProcess;
}

bool Fua_HelperEnded(void *helper, int &code)
{
	if (helper == NULL || WaitForSingleObject((HANDLE)helper, 0) != WAIT_OBJECT_0) return false;
	DWORD exit = 0;
	GetExitCodeProcess((HANDLE)helper, &exit);
	code = (int)exit;
	return true;
}

void Fua_LetGoOfHelper(void *helper)
{
	if (helper == NULL) return;
	if (WaitForSingleObject((HANDLE)helper, 0) != WAIT_OBJECT_0) TerminateProcess((HANDLE)helper, 1);
	CloseHandle((HANDLE)helper);
}

// [Doruk-Aksoy] GL's values and entry points past 1.1 that a helper's links need, as gl.h stops at 1.1.
enum : GLenum { kGLFragmentShader = 0x8B30, kGLVertexShader = 0x8B31, kGLCompileStatus = 0x8B81, kGLLinkStatus = 0x8B82, kGLProgramSeparable = 0x8258,
	kGLBinaryRetrievable = 0x8257, kGLBinaryLength = 0x8741 };
enum : int { kWglMajor = 0x2091, kWglMinor = 0x2092, kWglFlags = 0x2094, kWglForwardCompatible = 0x0002, kWglProfile = 0x9126, kWglCore = 0x00000001 };
typedef HGLRC(WINAPI *CreateContextAttribsFn)(HDC, HGLRC, const int *);
typedef GLuint(APIENTRY *CreateShaderFn)(GLenum);
typedef void(APIENTRY *ShaderSourceFn)(GLuint, GLsizei, const char *const *, const GLint *);
typedef void(APIENTRY *ShaderOpFn)(GLuint);
typedef void(APIENTRY *GetivFn)(GLuint, GLenum, GLint *);
typedef GLuint(APIENTRY *CreateProgramFn)();
typedef void(APIENTRY *ProgramParameteriFn)(GLuint, GLenum, GLint);
typedef void(APIENTRY *AttachShaderFn)(GLuint, GLuint);
typedef void(APIENTRY *GetProgramBinaryFn)(GLuint, GLsizei, GLsizei *, GLenum *, void *);

// [Doruk-Aksoy] A record's bytes written beside its path and moved there, so the engine reading it never sees half a file; one written first by another stays; the path in the ANSI code page, as the engine's cache folder is (M_GetCachePath).
static void KeepRecord(const std::string &path, const std::string &bytes)
{
	const std::string tmp = path + "." + std::to_string(GetCurrentProcessId()) + ".tmp";
	HANDLE f = CreateFileA(tmp.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
	if (f == INVALID_HANDLE_VALUE) return;
	DWORD written = 0;
	const bool ok = WriteFile(f, bytes.data(), (DWORD)bytes.size(), &written, NULL) && written == bytes.size();
	CloseHandle(f);
	if (!ok || !MoveFileExA(tmp.c_str(), path.c_str(), 0)) DeleteFileA(tmp.c_str());
}

// [Doruk-Aksoy] Each program compiled first, which the driver spreads over its own threads, then each linked as Diligent links one and its binary kept in its record for the engine to load; the count that failed.
static int LinkGLPrograms(const std::vector<GLWarmProgram> &programs, int begin, int end)
{
	GetProgramBinaryFn getProgramBinary = (GetProgramBinaryFn)wglGetProcAddress("glGetProgramBinary");
	CreateShaderFn createShader = (CreateShaderFn)wglGetProcAddress("glCreateShader");
	ShaderSourceFn shaderSource = (ShaderSourceFn)wglGetProcAddress("glShaderSource");
	ShaderOpFn compileShader = (ShaderOpFn)wglGetProcAddress("glCompileShader");
	GetivFn getShaderiv = (GetivFn)wglGetProcAddress("glGetShaderiv");
	CreateProgramFn createProgram = (CreateProgramFn)wglGetProcAddress("glCreateProgram");
	ProgramParameteriFn programParameteri = (ProgramParameteriFn)wglGetProcAddress("glProgramParameteri");
	AttachShaderFn attachShader = (AttachShaderFn)wglGetProcAddress("glAttachShader");
	ShaderOpFn linkProgram = (ShaderOpFn)wglGetProcAddress("glLinkProgram");
	GetivFn getProgramiv = (GetivFn)wglGetProcAddress("glGetProgramiv");
	if (!createShader || !shaderSource || !compileShader || !getShaderiv || !createProgram || !programParameteri || !attachShader || !linkProgram || !getProgramiv || !getProgramBinary) return end - begin;
	std::vector<GLuint> shaders;
	for (int i = begin; i < end; i++)
	{
		const GLWarmProgram &p = programs[(size_t)i];
		const GLuint s = createShader(p.vertex ? kGLVertexShader : kGLFragmentShader);
		const char *text = p.text.c_str();
		const GLint size = (GLint)p.text.size();
		shaderSource(s, 1, &text, &size);
		compileShader(s);
		shaders.push_back(s);
	}
	int failed = 0;
	for (size_t k = 0; k < shaders.size(); k++)
	{
		const GLWarmProgram &p = programs[(size_t)begin + k];
		GLint ok = 0;
		getShaderiv(shaders[k], kGLCompileStatus, &ok);
		if (ok)
		{
			const GLuint program = createProgram();
			programParameteri(program, kGLProgramSeparable, 1);
			programParameteri(program, kGLBinaryRetrievable, 1);
			attachShader(program, shaders[k]);
			linkProgram(program);
			getProgramiv(program, kGLLinkStatus, &ok);
			GLint size = 0;
			if (ok) getProgramiv(program, kGLBinaryLength, &size);
			std::vector<unsigned char> binary(size > 0 ? (size_t)size : 0);
			GLsizei got = 0;
			GLenum format = 0;
			if (size > 0) getProgramBinary(program, size, &got, &format, binary.data());
			if (got > 0 && !p.path.empty()) KeepRecord(p.path, ComputeBytecodeRecord(p.key, ComputeGLBinaryCode(format, binary.data(), (size_t)got)));
		}
		failed += ok ? 0 : 1;
	}
	return failed;
}

// [Doruk-Aksoy] A hidden window's core context current, as the GL device's own would be, NULL where none could be made.
static HGLRC MakeHelperContext()
{
	WNDCLASSW wc;
	memset(&wc, 0, sizeof(wc));
	wc.style = CS_OWNDC;
	wc.lpfnWndProc = DefWindowProcW;
	wc.hInstance = GetModuleHandleW(NULL);
	wc.lpszClassName = L"FuaGLHelper";
	if (!RegisterClassW(&wc)) return NULL;
	HWND w = CreateWindowExW(0, L"FuaGLHelper", L"", WS_POPUP, 0, 0, 1, 1, NULL, NULL, wc.hInstance, NULL);
	HDC dc = w != NULL ? GetDC(w) : NULL;
	if (dc == NULL) return NULL;
	PIXELFORMATDESCRIPTOR pfd;
	memset(&pfd, 0, sizeof(pfd));
	pfd.nSize = sizeof(pfd);
	pfd.nVersion = 1;
	pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
	pfd.iPixelType = PFD_TYPE_RGBA;
	pfd.cColorBits = 32;
	pfd.cDepthBits = 24;
	pfd.iLayerType = PFD_MAIN_PLANE;
	const int format = ChoosePixelFormat(dc, &pfd);
	if (format == 0 || !SetPixelFormat(dc, format, &pfd)) return NULL;
	// [Doruk-Aksoy] A legacy context first, the only way to reach wglCreateContextAttribsARB.
	HGLRC legacy = wglCreateContext(dc);
	if (legacy == NULL || !wglMakeCurrent(dc, legacy)) return NULL;
	CreateContextAttribsFn createAttribs = (CreateContextAttribsFn)wglGetProcAddress("wglCreateContextAttribsARB");
	const int attribs[] = { kWglMajor, 4, kWglMinor, 4, kWglFlags, kWglForwardCompatible, kWglProfile, kWglCore, 0, 0 };
	HGLRC core = createAttribs != NULL ? createAttribs(dc, NULL, attribs) : NULL;
	wglMakeCurrent(NULL, NULL);
	wglDeleteContext(legacy);
	if (core == NULL || !wglMakeCurrent(dc, core)) return NULL;
	return core;
}

// [Doruk-Aksoy] A batch file's bytes, "" where it cannot be read.
static std::string ReadHelperFile(const std::string &path)
{
	std::string bytes;
	HANDLE f = CreateFileW(Wide(path).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
	if (f == INVALID_HANDLE_VALUE) return bytes;
	LARGE_INTEGER size;
	if (GetFileSizeEx(f, &size) && size.QuadPart > 0 && size.QuadPart < 0x40000000)
	{
		bytes.resize((size_t)size.QuadPart);
		DWORD got = 0;
		if (!ReadFile(f, &bytes[0], (DWORD)bytes.size(), &got, NULL) || got != bytes.size()) bytes.clear();
	}
	CloseHandle(f);
	return bytes;
}

// [Doruk-Aksoy] backendonly.h's, defined here without its header, whose basictypes.h redefines windows.h's DWORD.
bool RunAsGLHelper(int &code)
{
	int argc = 0;
	wchar_t **argv = CommandLineToArgvW(GetCommandLineW(), &argc);
	if (argv == NULL) return false;
	std::vector<std::string> args;
	for (int i = 0; i < argc; i++) args.push_back(Narrow(argv[i]));
	LocalFree(argv);
	std::string batch;
	int begin = 0, end = 0;
	if (!ComputeGLWarmArgs(args, batch, begin, end)) return false;
	// [Doruk-Aksoy] No error box from a driver's fault, as nobody watches a helper.
	SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
	std::vector<GLWarmProgram> programs;
	code = end - begin;
	if (!ComputeReadGLWarmBatch(ReadHelperFile(batch), programs) || (size_t)end > programs.size()) return true;
	HGLRC context = MakeHelperContext();
	if (context == NULL) return true;
	code = LinkGLPrograms(programs, begin, end);
	wglMakeCurrent(NULL, NULL);
	wglDeleteContext(context);
	return true;
}

}} // namespace zx::hwrender

#endif // FUA_DILIGENT
