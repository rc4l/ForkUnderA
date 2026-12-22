// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The backend's window on macOS: the engine window's Metal-layered view in a launch without GL, else a window beside it, drawn through MoltenVK, and the Vulkan loader the .app carries.

#ifdef FUA_DILIGENT

#import <Cocoa/Cocoa.h>

#include <dlfcn.h>
#include <stdlib.h>
#include <string.h>

#include "features/hwrender/diligent/dgplatform.h"
#include "features/hwrender/backendonly.h"

// [rc4l] The engine window's content view (posix/cocoa/i_video.mm), nil before there is one.
void *I_EngineContentView();

namespace zx { namespace hwrender {

void *Fua_CreateBackendWindow(const char *, int, int)
{
	// [rc4l] The engine window's Metal-layered view, which the swapchain takes over whole.
	return I_EngineContentView();
}

bool Fua_BackendWindowHandles(void *window, BackendWindowHandles &out)
{
	memset(&out, 0, sizeof(out));
	out.nsView = window;
	return window != NULL;
}

// [rc4l] Nothing is nested in the engine's window here, so nothing follows it.
void Fua_SyncBackendWindowToParent(void *) {}

// [rc4l] The application's run loop services every window, and the engine runs it.
void Fua_PumpBackendWindow(void *) {}

// [Doruk-Aksoy] Untested on macOS, which beachballs after about 2 s without reading events: a Mac author, please peek the queue here ([NSApp nextEventMatchingMask:... dequeue:NO]) and check a long precache.
void Fua_KeepWindowResponsive() {}

// [rc4l] The swapchain follows the surface's size itself.
bool Fua_BackendSurfaceSize(void *, int &, int &) { return false; }

// [Doruk-Aksoy] There is no OpenGL device on a Mac, whose swapchains all follow their surface.
bool Fua_BackendClientSize(void *, int &, int &) { return false; }

// [Doruk-Aksoy] There is no OpenGL device here.
bool Fua_AppMakesGLContext() { return false; }
bool Fua_WindowCarriesBackendGL(void *) { return false; }
void Fua_ReleaseBackendGLContext() {}

bool Fua_RestoreEngineWindow()
{
	NSView *view = (NSView *)I_EngineContentView();
	NSWindow *w = view != nil ? [view window] : nil;
	if (w == nil || ![w isMiniaturized]) return false;
	[w deminiaturize:nil];
	return true;
}

void Fua_PrepareVulkanLoader()
{
	// [rc4l] The .app carries the Vulkan loader and MoltenVK beside the executable and MoltenVK's driver file in its resources (mac_compile.sh); a Vulkan SDK on the machine is used when there is none.
	NSBundle *bundle = [NSBundle mainBundle];
	NSFileManager *files = [NSFileManager defaultManager];
	NSString *icd = [[bundle resourcePath] stringByAppendingPathComponent:@"vulkan/icd.d/MoltenVK_icd.json"];
	if ([files fileExistsAtPath:icd] && getenv("VK_ICD_FILENAMES") == NULL && getenv("VK_DRIVER_FILES") == NULL)
		setenv("VK_DRIVER_FILES", [icd fileSystemRepresentation], 0);
	// [rc4l] Loaded by its path first, so volk's later dlopen by bare name finds it already in the process.
	NSString *loader = [[[bundle executablePath] stringByDeletingLastPathComponent] stringByAppendingPathComponent:@"libvulkan.1.dylib"];
	if ([files fileExistsAtPath:loader]) dlopen([loader fileSystemRepresentation], RTLD_NOW | RTLD_GLOBAL);
}

}} // namespace zx::hwrender

#endif // FUA_DILIGENT
