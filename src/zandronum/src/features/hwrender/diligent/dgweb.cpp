// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The backend's window in a browser: the page's canvas, which SDL's window already is and the WebGPU swapchain draws on by its selector.

#ifdef FUA_DILIGENT

#include <string.h>
#include <SDL.h>
#include <emscripten/html5.h>

#include "features/hwrender/diligent/dgplatform.h"

// [rc4l] The window the engine's frame buffer made (posix/sdl/sdlvideo.cpp), NULL before it has one.
SDL_Window *I_EngineWindow();

namespace zx { namespace hwrender {

// [rc4l] A page has one canvas, the engine's window, which the swapchain takes over whole.
void *Fua_CreateBackendWindow(const char *, int, int)
{
	return I_EngineWindow();
}

bool Fua_BackendWindowHandles(void *window, BackendWindowHandles &out)
{
	memset(&out, 0, sizeof(out));
	if (window == NULL) return false;
	// [rc4l] Emscripten's SDL draws on Module.canvas, which the page gives this id.
	out.canvasId = "#canvas";
	return true;
}

void Fua_SyncBackendWindowToParent(void *) {}

// [rc4l] The browser delivers the canvas's events to SDL, which the engine already pumps.
void Fua_PumpBackendWindow(void *) {}

// [Doruk-Aksoy] The browser cannot be told the page is busy without returning to it.
void Fua_KeepWindowResponsive() {}

// [rc4l] The canvas's drawing buffer, which SDL keeps at the page's layout of it; the WebGPU swapchain does not follow it on its own.
bool Fua_BackendSurfaceSize(void *, int &w, int &h)
{
	return emscripten_get_canvas_element_size("#canvas", &w, &h) == EMSCRIPTEN_RESULT_SUCCESS && w > 0 && h > 0;
}

// [Doruk-Aksoy] There is no OpenGL device in a browser, whose canvas Fua_BackendSurfaceSize reads.
bool Fua_BackendClientSize(void *, int &, int &) { return false; }

// [Doruk-Aksoy] There is no OpenGL device here.
bool Fua_AppMakesGLContext() { return false; }
bool Fua_WindowCarriesBackendGL(void *) { return false; }
void Fua_ReleaseBackendGLContext() {}

bool Fua_RestoreEngineWindow() { return false; }

// [rc4l] There is no Vulkan in a browser.
void Fua_PrepareVulkanLoader() {}

}} // namespace zx::hwrender

#endif // FUA_DILIGENT
