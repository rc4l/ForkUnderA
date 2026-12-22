// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The backend's window on each platform (dgwin32.cpp, dgsdl.cpp, dgcocoa.mm), kept free of Diligent's headers so those files never include them.

#ifndef ZX_DGPLATFORM_H
#define ZX_DGPLATFORM_H

#include <string>
#include <utility>
#include <vector>

namespace zx { namespace hwrender {

// [rc4l] What a swapchain is made on: an HWND on Windows; an X11 window and display, or a Wayland surface and display, on Linux; a Metal-layered NSView on macOS; a canvas's CSS selector in a browser.
struct BackendWindowHandles
{
	void *hwnd;
	unsigned long x11Window;
	void *x11Display;
	void *waylandSurface;
	void *waylandDisplay;
	void *nsView;
	const char *canvasId;
};

// [rc4l] A window for the backend `w` by `h`: the engine's own, or one nested inside it where the platform needs that; NULL when there is none.
void *Fua_CreateBackendWindow(const char *title, int w, int h);

// [rc4l] The window's handles for the swapchain; false when its window system is one the backend cannot draw to.
bool Fua_BackendWindowHandles(void *window, BackendWindowHandles &out);

// [rc4l] Keep a nested window over the engine's client area as it resizes.
void Fua_SyncBackendWindowToParent(void *window);


// [rc4l] Service a window the engine's event loop does not, once a presented frame.
void Fua_PumpBackendWindow(void *window);

// [Doruk-Aksoy] Tells the window system the calling thread still reads its messages, handling none, so long loading work between frames is not marked Not Responding.
void Fua_KeepWindowResponsive();

// [rc4l] The size the window's swapchain should have now, where nothing tells the swapchain itself (a browser's canvas); false where it follows its surface on its own.
bool Fua_BackendSurfaceSize(void *window, int &w, int &h);

// [Doruk-Aksoy] The window's client area in pixels, for a swapchain sized only when made (OpenGL's); false where it cannot be read.
bool Fua_BackendClientSize(void *window, int &w, int &h);

// [rc4l] Un-minimize the engine's window without taking focus; true if it was minimized.
bool Fua_RestoreEngineWindow();

// [rc4l] Make the Vulkan loader findable before the device is made, as a bundle that carries its own must.
void Fua_PrepareVulkanLoader();


// [Doruk-Aksoy] A throwaway GL context's GL_VERSION, GL_RENDERER and GL_EXTENSIONS, read before the backend's window exists; false with the reason where none could be made (Windows and Linux, beside the OpenGL device).
bool Fua_ProbeOpenGL(std::string &version, std::string &renderer, std::string &extensions, std::string &why);

// [Doruk-Aksoy] Whether the platform makes the GL context Diligent's GL device attaches to (GLX on Linux), where on Windows Diligent makes its own.
bool Fua_AppMakesGLContext();

// [Doruk-Aksoy] Where the platform makes it, the backend's GL context made on the window and made current, once; false with the reason (Windows and Linux).
bool Fua_MakeBackendGLContext(void *window, bool debug, std::string &why);

// [Doruk-Aksoy] Whether the window carries the backend's GL context, which Diligent swaps on the window it was made with, so a remade frame buffer keeps the window.
bool Fua_WindowCarriesBackendGL(void *window);

// [Doruk-Aksoy] The backend's GL context released at shutdown while the window system is still up, so what Diligent frees later calls GL with no context current.
void Fua_ReleaseBackendGLContext();

// [Doruk-Aksoy] The running exe's size and write time as text, "" where they cannot be read (Windows only, for Direct3D's bytecode cache).
std::string Fua_ExeStamp();

// [Doruk-Aksoy] Whether both libraries load, the first before the second, each freed again (Windows only, for Direct3D 12's DXC).
bool Fua_LibrariesLoad(const std::string &first, const std::string &second);

// [Doruk-Aksoy] The folders directly inside dir, each with the days since it was last written (Windows only, for Direct3D's bytecode cache).
std::vector<std::pair<std::string, double>> Fua_SubfolderAges(const std::string &dir);

// [Doruk-Aksoy] Removes dir's files and then dir, which holds no folders of its own (Windows only, for Direct3D's bytecode cache).
void Fua_RemoveFlatFolder(const std::string &dir);

// [Doruk-Aksoy] Bytes kept in a new temporary file for helpers to read, its UTF-8 path or "" where none could be written (Windows only, for OpenGL's helpers).
std::string Fua_WriteHelperFile(const std::string &bytes);

// [Doruk-Aksoy] A temporary file Fua_WriteHelperFile wrote, removed.
void Fua_RemoveHelperFile(const std::string &path);

// [Doruk-Aksoy] This exe started again with `args`, hidden, below normal priority and bound to end with this process however it ends; NULL where it could not be (Windows only, for OpenGL's helpers).
void *Fua_StartHelper(const std::vector<std::string> &args);

// [Doruk-Aksoy] Whether a helper has ended, with its exit code.
bool Fua_HelperEnded(void *helper, int &code);

// [Doruk-Aksoy] A helper let go of, ended first if it still runs.
void Fua_LetGoOfHelper(void *helper);

}} // namespace zx::hwrender

#endif // ZX_DGPLATFORM_H
