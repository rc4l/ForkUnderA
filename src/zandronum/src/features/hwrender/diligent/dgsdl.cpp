// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The backend's window on Linux, through SDL2: the engine's own window in a launch without GL, else one beside it, and its X11 or Wayland handles for the Vulkan surface.
// [Doruk-Aksoy] On OpenGL, the GLX context Diligent attaches to, which the engine makes on that window.

#ifdef FUA_DILIGENT

#include <string.h>
#include <SDL.h>
#include <SDL_syswm.h>

#include "features/hwrender/diligent/dgplatform.h"
#include "features/hwrender/backendonly.h"   // [rc4l] BackendOnly
#include "features/hwrender/computation/glapi_compute.h"   // [Doruk-Aksoy] ComputeGLWindowSystemUsable

// [rc4l] The window the engine's frame buffer made (posix/sdl/sdlglvideo.cpp), NULL before it has one.
SDL_Window *I_EngineWindow();

namespace zx { namespace hwrender {

void *Fua_CreateBackendWindow(const char *title, int w, int h)
{
	// [rc4l] A launch without GL made the engine's window without a GL context, so the swapchain takes it over whole.
	if (BackendOnly() && I_EngineWindow() != NULL) return I_EngineWindow();
	// [rc4l] Beside GL a window of its own, since SDL nests no window in another and the engine's carries GL's context.
	return SDL_CreateWindow(title, SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, w, h, SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE | (BackendWindowNeedsGL() ? SDL_WINDOW_OPENGL : 0));
}

bool Fua_BackendWindowHandles(void *window, BackendWindowHandles &out)
{
	memset(&out, 0, sizeof(out));
	if (window == NULL) return false;
	SDL_SysWMinfo info;
	SDL_VERSION(&info.version);
	if (!SDL_GetWindowWMInfo((SDL_Window *)window, &info)) return false;
	switch (info.subsystem)
	{
#if defined(SDL_VIDEO_DRIVER_X11)
	case SDL_SYSWM_X11:
		out.x11Window = (unsigned long)info.info.x11.window;
		out.x11Display = info.info.x11.display;
		return true;
#endif
#if defined(SDL_VIDEO_DRIVER_WAYLAND)
	case SDL_SYSWM_WAYLAND:
		out.waylandSurface = info.info.wl.surface;
		out.waylandDisplay = info.info.wl.display;
		return true;
#endif
	default:
		return false;
	}
}

// [rc4l] Nothing is nested in the engine's window here, so nothing follows it.
void Fua_SyncBackendWindowToParent(void *) {}

void Fua_ShowBackendWindow(void *window, int visible)
{
	if (window == NULL || window == I_EngineWindow()) return;
	if (visible) SDL_ShowWindow((SDL_Window *)window);
	else SDL_HideWindow((SDL_Window *)window);
}

// [rc4l] SDL has one event queue for every window, which the engine already pumps.
void Fua_PumpBackendWindow(void *) {}

// [rc4l] The swapchain follows the surface's size itself.
bool Fua_BackendSurfaceSize(void *, int &, int &) { return false; }

bool Fua_BackendClientSize(void *window, int &w, int &h)
{
	if (window == NULL) return false;
	SDL_GL_GetDrawableSize((SDL_Window *)window, &w, &h);
	return true;
}

bool Fua_RestoreEngineWindow()
{
	SDL_Window *engine = I_EngineWindow();
	if (engine == NULL || !(SDL_GetWindowFlags(engine) & SDL_WINDOW_MINIMIZED)) return false;
	SDL_RestoreWindow(engine);
	return true;
}

// [rc4l] libvulkan.so.1 is the system's, which volk finds itself.
void Fua_PrepareVulkanLoader() {}

// [Doruk-Aksoy] GL's own values and entry points, looked up through SDL so this file includes no GL header.
enum : unsigned { kGLRenderer = 0x1F01, kGLVersion = 0x1F02, kGLExtensions = 0x1F03, kGLNumExtensions = 0x821D };
typedef const unsigned char *(*GLGetStringFn)(unsigned);
typedef const unsigned char *(*GLGetStringiFn)(unsigned, unsigned);
typedef void (*GLGetIntegervFn)(unsigned, int *);

// [Doruk-Aksoy] The context the backend's GL device attaches to, made on the window it swaps on.
static SDL_GLContext g_glContext = NULL;
static SDL_Window *g_glWindow = NULL;

// [Doruk-Aksoy] A core 4.3 context, the least the backend runs on (ComputeOpenGLUsable), which drivers answer with the highest they have.
static void AskBackendContext(bool debug)
{
	SDL_GL_ResetAttributes();
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, debug ? SDL_GL_CONTEXT_DEBUG_FLAG : 0);
}

// [Doruk-Aksoy] The current context's version, renderer and extensions, the last read one by one as a core context lists them.
static bool ReadGLStrings(std::string &version, std::string &renderer, std::string &extensions, std::string &why)
{
	GLGetStringFn getString = (GLGetStringFn)SDL_GL_GetProcAddress("glGetString");
	GLGetStringiFn getStringi = (GLGetStringiFn)SDL_GL_GetProcAddress("glGetStringi");
	GLGetIntegervFn getIntegerv = (GLGetIntegervFn)SDL_GL_GetProcAddress("glGetIntegerv");
	if (getString == NULL || getStringi == NULL || getIntegerv == NULL)
	{
		why = "the OpenGL context has no glGetString";
		return false;
	}
	auto text = [](const unsigned char *s) { return std::string(s != NULL ? (const char *)s : ""); };
	version = text(getString(kGLVersion));
	renderer = text(getString(kGLRenderer));
	int count = 0;
	getIntegerv(kGLNumExtensions, &count);
	extensions.clear();
	for (int i = 0; i < count; i++)
	{
		const std::string name = text(getStringi(kGLExtensions, (unsigned)i));
		if (name.empty()) continue;
		if (!extensions.empty()) extensions += ' ';
		extensions += name;
	}
	if (version.empty()) why = "the OpenGL context reports no version";
	return !version.empty();
}

// [Doruk-Aksoy] A hidden window's context, asked as the backend's will be, read and thrown away.
static bool ReadProbeContext(std::string &version, std::string &renderer, std::string &extensions, std::string &why)
{
	AskBackendContext(false);
	SDL_Window *w = SDL_CreateWindow("", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, 1, 1, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
	if (w == NULL)
	{
		why = std::string("no window for OpenGL could be made: ") + SDL_GetError();
		return false;
	}
	SDL_GLContext ctx = SDL_GL_CreateContext(w);
	bool ok = false;
	if (ctx == NULL) why = std::string("no OpenGL 4.3 core context could be made: ") + SDL_GetError();
	else if (SDL_GL_MakeCurrent(w, ctx) != 0) why = std::string("the OpenGL context could not be made current: ") + SDL_GetError();
	else ok = ReadGLStrings(version, renderer, extensions, why);
	if (ctx != NULL)
	{
		SDL_GL_MakeCurrent(w, NULL);
		SDL_GL_DeleteContext(ctx);
	}
	SDL_DestroyWindow(w);
	return ok;
}

bool Fua_ProbeOpenGL(std::string &version, std::string &renderer, std::string &extensions, std::string &why)
{
	why.clear();
	// [Doruk-Aksoy] Counted, so video is left as it was found whether or not it was up.
	if (SDL_InitSubSystem(SDL_INIT_VIDEO) != 0)
	{
		why = std::string("SDL video could not start: ") + SDL_GetError();
		return false;
	}
	const char *driver = SDL_GetCurrentVideoDriver();
	const bool ok = ComputeGLWindowSystemUsable(driver != NULL ? driver : "", why) && ReadProbeContext(version, renderer, extensions, why);
	SDL_GL_ResetAttributes();
	SDL_QuitSubSystem(SDL_INIT_VIDEO);
	return ok;
}

bool Fua_AppMakesGLContext() { return true; }

bool Fua_MakeBackendGLContext(void *window, bool debug, std::string &why)
{
	SDL_Window *w = (SDL_Window *)window;
	if (g_glContext != NULL)
	{
		if (w == g_glWindow) return true;
		why = "the backend's OpenGL context is on another window";
		return false;
	}
	if (w == NULL || !(SDL_GetWindowFlags(w) & SDL_WINDOW_OPENGL))
	{
		why = "the backend's window was made without OpenGL";
		return false;
	}
	AskBackendContext(debug);
	SDL_GLContext ctx = SDL_GL_CreateContext(w);
	if (ctx == NULL)
	{
		why = std::string("no OpenGL 4.3 core context could be made: ") + SDL_GetError();
		return false;
	}
	if (SDL_GL_MakeCurrent(w, ctx) != 0)
	{
		why = std::string("the OpenGL context could not be made current: ") + SDL_GetError();
		SDL_GL_DeleteContext(ctx);
		return false;
	}
	g_glContext = ctx;
	g_glWindow = w;
	return true;
}

bool Fua_WindowCarriesBackendGL(void *window)
{
	return window != NULL && window == g_glWindow && g_glContext != NULL;
}

void Fua_ReleaseBackendGLContext()
{
	if (g_glContext == NULL) return;
	SDL_GL_MakeCurrent(g_glWindow, NULL);
	SDL_GL_DeleteContext(g_glContext);
	g_glContext = NULL;
	g_glWindow = NULL;
}

}} // namespace zx::hwrender

#endif // FUA_DILIGENT
