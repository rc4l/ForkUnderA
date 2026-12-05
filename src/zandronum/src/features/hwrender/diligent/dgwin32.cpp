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

}} // namespace zx::hwrender

#endif // FUA_DILIGENT
