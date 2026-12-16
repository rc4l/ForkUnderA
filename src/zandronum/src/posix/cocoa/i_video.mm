/*
 ** i_video.mm
 **
 **---------------------------------------------------------------------------
 ** Copyright 2012-2015 Alexey Lysiuk
 ** All rights reserved.
 **
 ** Redistribution and use in source and binary forms, with or without
 ** modification, are permitted provided that the following conditions
 ** are met:
 **
 ** 1. Redistributions of source code must retain the above copyright
 **    notice, this list of conditions and the following disclaimer.
 ** 2. Redistributions in binary form must reproduce the above copyright
 **    notice, this list of conditions and the following disclaimer in the
 **    documentation and/or other materials provided with the distribution.
 ** 3. The name of the author may not be used to endorse or promote products
 **    derived from this software without specific prior written permission.
 **
 ** THIS SOFTWARE IS PROVIDED BY THE AUTHOR ``AS IS'' AND ANY EXPRESS OR
 ** IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
 ** OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
 ** IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR ANY DIRECT, INDIRECT,
 ** INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT
 ** NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
 ** DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
 ** THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 ** (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
 ** THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 **---------------------------------------------------------------------------
 **
 */

#include <assert.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "i_common.h"

#import <Carbon/Carbon.h>
#import <QuartzCore/CAMetalLayer.h>   // [rc4l] the Vulkan backend's view, drawn through MoltenVK
#import "metalview.h"

// Avoid collision between DObject class and Objective-C
#define Class ObjectClass

#include "bitmap.h"
#include "c_dispatch.h"
#include "doomstat.h"
#include "hardware.h"
#include "i_system.h"
#include "m_argv.h"
#include "m_png.h"
#include "r_renderer.h"
#if !defined(FUA_DILIGENT)
// [Doruk-Aksoy] The dedicated server's renderer, as posix/sdl/hardware.cpp has it.
#include "r_nullrenderer.h"
#endif
#include "st_console.h"
#include "stats.h"
#include "textures.h"
#include "v_palette.h"
#include "v_pfx.h"
#include "v_text.h"
#include "v_video.h"
#include "version.h"
#include "features/fua-branding/computation/fua_version_compute.h"   // [rc4l] FUA title
#include "features/hwrender/backendonly.h"                         // [rc4l] CreateBackendFrameBuffer
#include "cocoafb.h"
#include "features/frame/framedriver.h"   // [rc4l] CreateLaunchRenderer
#include "features/acs-keyinput/uicursor.h"   // [Doruk-Aksoy] a script UI mode's pointer
#include <cstddef>
#include <cstdint>

// [rc4l] video-scale: client size vs render size (v_video.cpp).
extern int zx_pendingClientWidth, zx_pendingClientHeight;

// [rc4l] windowed-video: the persisted windowed size, updated on resize.
EXTERN_CVAR (Int, vid_defwidth)
EXTERN_CVAR (Int, vid_defheight)

#undef Class


@implementation NSWindow(ExitAppOnClose)

- (void)exitAppOnClose
{
	NSButton* closeButton = [self standardWindowButton:NSWindowCloseButton];
	[closeButton setAction:@selector(terminate:)];
	[closeButton setTarget:NSApp];
}

@end

@interface NSWindow(EnterFullscreenOnZoom)
- (void)enterFullscreenOnZoom;
@end

@implementation NSWindow(EnterFullscreenOnZoom)

- (void)enterFullscreen:(id)sender
{
	ToggleFullscreen = true;
}

- (void)enterFullscreenOnZoom
{
	NSButton* zoomButton = [self standardWindowButton:NSWindowZoomButton];
	[zoomButton setEnabled:YES];
	[zoomButton setAction:@selector(enterFullscreen:)];
	[zoomButton setTarget:self];
}

@end


EXTERN_CVAR(Bool, ticker   )
EXTERN_CVAR(Bool, vid_vsync)
EXTERN_CVAR(Bool, vid_hidpi)

// [rc4l] CVAR_NOINITCALL and the null guard, mirroring the SDL backend (posix/sdl/hardware.cpp),
// which has carried both for years while this Cocoa copy had neither. The hosting feature spawns a
// `-host` server child that never initialises video; loading the config still queues this callback,
// so EnableCallbacks() during the child's D_DoomMain called screen->GetWidth() on a null screen and
// every hosted game crashed at startup on macOS before the server could say a word.
CUSTOM_CVAR(Bool, fullscreen, false, CVAR_ARCHIVE | CVAR_GLOBALCONFIG | CVAR_NOINITCALL)
{
	extern int NewWidth, NewHeight, NewBits, DisplayBits;

	if (screen == NULL)
		return;

	NewWidth      = screen->GetWidth();
	NewHeight     = screen->GetHeight();
	NewBits       = DisplayBits;
	setmodeneeded = true;
}

CUSTOM_CVAR(Bool, vid_autoswitch, true, CVAR_ARCHIVE | CVAR_GLOBALCONFIG | CVAR_NOINITCALL)
{
	Printf("You must restart " GAMENAME " to apply graphics switching mode\n");
}

// [rc4l] Zandronum's cl_main.cpp, mcp_renderinfo.cpp and v_video.h all reference a global
// `currentrenderer`, which posix/sdl/hardware.cpp used to define. The Cocoa backend owns it
// now: 1 unless this is a renderer-less dedicated server.
#if defined(FUA_DILIGENT)
int currentrenderer = 1;
#else
int currentrenderer = 0;
#endif

static int s_currentRenderer;

CUSTOM_CVAR(Int, vid_renderer, 1, CVAR_ARCHIVE | CVAR_GLOBALCONFIG | CVAR_NOINITCALL)
{
	// [Doruk-Aksoy] The backend is the only renderer, so any other value snaps back, as posix/sdl/hardware.cpp does.
	if (self != 1)
	{
		self = 1;
	}
}

RenderBufferOptions rbOpts;


// ---------------------------------------------------------------------------


namespace
{
	const NSInteger LEVEL_FULLSCREEN = NSMainMenuWindowLevel + 1;
	const NSInteger LEVEL_WINDOWED   = NSNormalWindowLevel;

	const NSUInteger STYLE_MASK_FULLSCREEN = NSBorderlessWindowMask;
	const NSUInteger STYLE_MASK_WINDOWED   = NSTitledWindowMask | NSClosableWindowMask | NSMiniaturizableWindowMask | NSResizableWindowMask;
}


// ---------------------------------------------------------------------------


// [rc4l] windowed-video: defined below, once CocoaVideo is a complete type.
static void ZX_CocoaWindowResized();

@interface CocoaWindow : NSWindow<NSWindowDelegate>
{
}

- (BOOL)canBecomeKeyWindow;

// [rc4l] windowed-video: Cocoa has no SDL_WINDOWEVENT_SIZE_CHANGED, so the window is its own
// delegate and reports resizes itself.
- (void)windowDidResize:(NSNotification*)notification;

@end


@implementation CocoaWindow

- (BOOL)canBecomeKeyWindow
{
	return true;
}

// [rc4l] windowed-video: dragged an edge, or vid_setsize. The work lives on CocoaVideo, which is
// declared below this class, so it is reached through the ZX_CocoaWindowResized hook.
- (void)windowDidResize:(NSNotification*)notification
{
	(void)notification;
	ZX_CocoaWindowResized();
}

@end


// ---------------------------------------------------------------------------


// [rc4l] The engine window's content view, a Metal layer the backend draws to (features/hwrender/diligent/dgcocoa.mm).
@implementation CocoaMetalView

- (CALayer*)makeBackingLayer
{
	return [CAMetalLayer layer];
}

- (BOOL)wantsUpdateLayer
{
	return YES;
}

- (void)resetCursorRects
{
	[super resetCursorRects];

	NSCursor* const cursor = nil == m_cursor
		? [NSCursor arrowCursor]
		: m_cursor;

	[self addCursorRect:[self bounds]
				 cursor:cursor];
}

- (void)setCursor:(NSCursor*)cursor
{
	m_cursor = cursor;
}

@end



// ---------------------------------------------------------------------------


class CocoaVideo : public IVideo
{
public:
	CocoaVideo();

	virtual EDisplayType GetDisplayType() { return DISPLAY_Both; }
	virtual void SetWindowedScale(float scale);

	virtual DFrameBuffer* CreateFrameBuffer(int width, int height, bool fs, DFrameBuffer* old);

	virtual void StartModeIterator(int bits, bool fullscreen);
	virtual bool NextMode(int* width, int* height, bool* letterbox);

	static bool IsFullscreen();
	static void UseHiDPI(bool hiDPI);
	static void SetCursor(NSCursor* cursor);
	static void SetWindowVisible(bool visible);

	// [rc4l] windowed-video. GetInstance moves up from private because CocoaFB::SetWindowSize and
	// the window delegate both need it.
	static CocoaVideo* GetInstance();

	// [rc4l] The view we own, read directly so the per-frame resize check sees it from any thread.
	static NSView* GetContentView();

	// [rc4l] Resize the OS window and bring the render target with it.
	void ResizeWindow(int width, int height);

	// [rc4l] The drawable changed -- a drag, or ResizeWindow. Reconciles rbOpts and the render target
	// with the window's new size.
	void OnWindowResized();

private:
	struct ModeIterator
	{
		size_t index;
		int    bits;
		bool   fullscreen;
	};

	ModeIterator m_modeIterator;

	CocoaWindow* m_window;

	int  m_width;
	int  m_height;
	bool m_fullscreen;
	bool m_hiDPI;

	void SetStyleMask(NSUInteger styleMask);
	void SetFullscreenMode(int width, int height);
	void SetWindowedMode(int width, int height);
	void SetMode(int width, int height, bool fullscreen, bool hiDPI);

};


// ---------------------------------------------------------------------------


// ---------------------------------------------------------------------------


EXTERN_CVAR(Float, Gamma)

CUSTOM_CVAR(Float, rgamma, 1.0f, CVAR_ARCHIVE | CVAR_GLOBALCONFIG)
{
	if (NULL != screen)
	{
		screen->SetGamma(Gamma);
	}
}

CUSTOM_CVAR(Float, ggamma, 1.0f, CVAR_ARCHIVE | CVAR_GLOBALCONFIG)
{
	if (NULL != screen)
	{
		screen->SetGamma(Gamma);
	}
}

CUSTOM_CVAR(Float, bgamma, 1.0f, CVAR_ARCHIVE | CVAR_GLOBALCONFIG)
{
	if (NULL != screen)
	{
		screen->SetGamma(Gamma);
	}
}


// ---------------------------------------------------------------------------


extern id appCtrl;


namespace
{

const struct
{
	uint16_t width;
	uint16_t height;
}
VideoModes[] =
{
	{  320,  200 },
	{  320,  240 },
	{  400,  225 },	// 16:9
	{  400,  300 },
	{  480,  270 },	// 16:9
	{  480,  360 },
	{  512,  288 },	// 16:9
	{  512,  384 },
	{  640,  360 },	// 16:9
	{  640,  400 },
	{  640,  480 },
	{  720,  480 },	// 16:10
	{  720,  540 },
	{  800,  450 },	// 16:9
	{  800,  480 },
	{  800,  500 },	// 16:10
	{  800,  600 },
	{  848,  480 },	// 16:9
	{  960,  600 },	// 16:10
	{  960,  720 },
	{ 1024,  576 },	// 16:9
	{ 1024,  600 },	// 17:10
	{ 1024,  640 },	// 16:10
	{ 1024,  768 },
	{ 1088,  612 },	// 16:9
	{ 1152,  648 },	// 16:9
	{ 1152,  720 },	// 16:10
	{ 1152,  864 },
	{ 1280,  540 }, // 21:9
	{ 1280,  720 },	// 16:9
	{ 1280,  854 },
	{ 1280,  800 },	// 16:10
	{ 1280,  960 },
	{ 1280, 1024 },	// 5:4
	{ 1360,  768 },	// 16:9
	{ 1366,  768 },
	{ 1400,  787 },	// 16:9
	{ 1400,  875 },	// 16:10
	{ 1400, 1050 },
	{ 1440,  900 },
	{ 1440,  960 },
	{ 1440, 1080 },
	{ 1600,  900 },	// 16:9
	{ 1600, 1000 },	// 16:10
	{ 1600, 1200 },
	{ 1680, 1050 },	// 16:10
	{ 1920, 1080 },
	{ 1920, 1200 },
	{ 2048, 1152 }, // 16:9, iMac Retina 4K 21.5", HiDPI off
	{ 2048, 1536 },
	{ 2304, 1440 }, // 16:10, MacBook Retina 12"
	{ 2560, 1080 }, // 21:9
	{ 2560, 1440 },
	{ 2560, 1600 },
	{ 2560, 2048 },
	{ 2880, 1800 }, // 16:10, MacBook Pro Retina 15"
	{ 3200, 1800 },
	{ 3440, 1440 }, // 21:9
	{ 3840, 2160 },
	{ 3840, 2400 },
	{ 4096, 2160 },
	{ 4096, 2304 }, // 16:9, iMac Retina 4K 21.5"
	{ 5120, 2160 }, // 21:9
	{ 5120, 2880 }  // 16:9, iMac Retina 5K 27"
};


CocoaWindow* CreateCocoaWindow(const NSUInteger styleMask)
{
	static const CGFloat TEMP_WIDTH  = VideoModes[0].width  - 1;
	static const CGFloat TEMP_HEIGHT = VideoModes[0].height - 1;

	CocoaWindow* const window = [CocoaWindow alloc];
	[window initWithContentRect:NSMakeRect(0, 0, TEMP_WIDTH, TEMP_HEIGHT)
					  styleMask:styleMask
						backing:NSBackingStoreBuffered
						  defer:NO];
	[window setOpaque:YES];
	[window makeFirstResponder:appCtrl];
	[window setAcceptsMouseMovedEvents:YES];

	return window;
}

} // unnamed namespace


// ---------------------------------------------------------------------------


CocoaVideo::CocoaVideo()
: m_window(CreateCocoaWindow(STYLE_MASK_WINDOWED))
, m_width(-1)
, m_height(-1)
, m_fullscreen(false)
, m_hiDPI(false)
{
	memset(&m_modeIterator, 0, sizeof m_modeIterator);

	// [rc4l] windowed-video: attach the delegate ONCE, here. It used to be set lazily inside
	// SetWindowedMode behind an "if the delegate is nil" guard, so it only ever attached during a
	// mode set -- dragging a window edge fired nothing at all.
	[m_window setDelegate:m_window];

	// [rc4l] A Metal-layered view, which the backend's swapchain draws to.
	const NSRect contentRect = [m_window contentRectForFrameRect:[m_window frame]];
	CocoaMetalView* metalView = [[CocoaMetalView alloc] initWithFrame:contentRect];
	[metalView setWantsLayer:YES];
	[m_window setContentView:metalView];
	[metalView release];

	if (FConsoleWindow::InstanceExists())
	{
		FConsoleWindow::GetInstance().Show(false);
	}
}

void CocoaVideo::StartModeIterator(const int bits, const bool fullscreen)
{
	m_modeIterator.index      = 0;
	m_modeIterator.bits       = bits;
	m_modeIterator.fullscreen = fullscreen;
}

bool CocoaVideo::NextMode(int* const width, int* const height, bool* const letterbox)
{
	assert(NULL != width);
	assert(NULL != height);

	const int bits = m_modeIterator.bits;

	if (8 != bits && 16 != bits && 24 != bits && 32 != bits)
	{
		return false;
	}

	size_t& index = m_modeIterator.index;

	if (index < sizeof(VideoModes) / sizeof(VideoModes[0]))
	{
		*width  = VideoModes[index].width;
		*height = VideoModes[index].height;

		if (m_modeIterator.fullscreen && NULL != letterbox)
		{
			const NSSize screenSize  = [[m_window screen] frame].size;
			const float  screenRatio = screenSize.width / screenSize.height;
			const float  modeRatio   = float(*width) / *height;

			*letterbox = fabs(screenRatio - modeRatio) > 0.001f;
		}

		++index;

		return true;
	}

	return false;
}

DFrameBuffer* CocoaVideo::CreateFrameBuffer(const int width, const int height, const bool fullscreen, DFrameBuffer* const old)
{
	PalEntry flashColor  = 0;
	int      flashAmount = 0;

	if (NULL != old)
	{
		if (width == m_width && height == m_height)
		{
			SetMode(width, height, fullscreen, vid_hidpi);
			return old;
		}

		old->GetFlash(flashColor, flashAmount);
		old->ObjectFlags |= OF_YesReallyDelete;

		if (old == screen)
		{
			screen = NULL;
		}

		delete old;
	}

	// [rc4l] The backend's frame buffer (features/hwrender/backendvideo.cpp).
	DFrameBuffer* fb = zx::hwrender::CreateBackendFrameBuffer(NULL, width, height, 32, 60, fullscreen);

	fb->SetFlash(flashColor, flashAmount);

	SetMode(width, height, fullscreen, vid_hidpi);

	return fb;
}

void CocoaVideo::SetWindowedScale(float scale)
{
}


bool CocoaVideo::IsFullscreen()
{
	CocoaVideo* const video = GetInstance();
	return NULL == video
		? false
		: video->m_fullscreen;
}

void CocoaVideo::UseHiDPI(const bool hiDPI)
{
	if (CocoaVideo* const video = GetInstance())
	{
		video->SetMode(video->m_width, video->m_height, video->m_fullscreen, hiDPI);
	}
}

void CocoaVideo::SetCursor(NSCursor* cursor)
{
	if (CocoaVideo* const video = GetInstance())
	{
		NSWindow*  const window = video->m_window;
		CocoaMetalView* const view = [window contentView];

		[view setCursor:cursor];
		[window invalidateCursorRectsForView:view];
	}
}

void CocoaVideo::SetWindowVisible(bool visible)
{
	if (CocoaVideo* const video = GetInstance())
	{
		if (visible)
		{
			[video->m_window orderFront:nil];
		}
		else
		{
			[video->m_window orderOut:nil];
		}

		I_SetNativeMouse(!visible);
	}
}


static bool HasModernFullscreenAPI()
{
	return NSAppKitVersionNumber >= AppKit10_6;
}

void CocoaVideo::SetStyleMask(const NSUInteger styleMask)
{
	// Before 10.6 it's impossible to change window's style mask
	// To workaround this new window should be created with required style mask
	// This method should not be called when running on Snow Leopard or newer

	assert(!HasModernFullscreenAPI());

	CocoaWindow* tempWindow = CreateCocoaWindow(styleMask);
	[tempWindow setContentView:[m_window contentView]];

	[m_window close];
	m_window = tempWindow;
}

void CocoaVideo::SetFullscreenMode(const int width, const int height)
{
	NSScreen* screen = [m_window screen];

	const NSRect screenFrame = [screen frame];
	const NSRect displayRect = vid_hidpi
		? [screen convertRectToBacking:screenFrame]
		: screenFrame;

	const float  displayWidth  = displayRect.size.width;
	const float  displayHeight = displayRect.size.height;

	const float pixelScaleFactorX = displayWidth  / static_cast<float>(width );
	const float pixelScaleFactorY = displayHeight / static_cast<float>(height);

	rbOpts.pixelScale = MIN(pixelScaleFactorX, pixelScaleFactorY);

	rbOpts.width  = width  * rbOpts.pixelScale;
	rbOpts.height = height * rbOpts.pixelScale;

	rbOpts.shiftX = (displayWidth  - rbOpts.width ) / 2.0f;
	rbOpts.shiftY = (displayHeight - rbOpts.height) / 2.0f;

	if (!m_fullscreen)
	{
		if (HasModernFullscreenAPI())
		{
			[m_window setLevel:LEVEL_FULLSCREEN];
			[m_window setStyleMask:STYLE_MASK_FULLSCREEN];
		}
		else
		{
			// Old Carbon-based way to make fullscreen window above dock and menu
			// It's supported on 64-bit, but on 10.6 and later the following is preferred:
			// [NSWindow setLevel:NSMainMenuWindowLevel + 1]

			SetSystemUIMode(kUIModeAllHidden, 0);
			SetStyleMask(STYLE_MASK_FULLSCREEN);
		}

		[m_window setHidesOnDeactivate:YES];
	}

	[m_window setFrame:screenFrame display:YES];
}

void CocoaVideo::SetWindowedMode(const int width, const int height)
{
	rbOpts.pixelScale = 1.0f;

	rbOpts.width  = static_cast<float>(width );
	rbOpts.height = static_cast<float>(height);

	rbOpts.shiftX = 0.0f;
	rbOpts.shiftY = 0.0f;

	// [rc4l] video-scale: the OS window is the CLIENT size; the render size (width/height above,
	// already stored in rbOpts) may be smaller when internal-resolution scaling is on. Both are in
	// BACKING PIXELS -- see the invariant in posix/README.md -- and only setContentSize: below
	// converts to points. See features/video-scale.
	const int clientW = (zx_pendingClientWidth  > 0) ? zx_pendingClientWidth  : width;
	const int clientH = (zx_pendingClientHeight > 0) ? zx_pendingClientHeight : height;

	const NSSize windowPixelSize = NSMakeSize(clientW, clientH);
	const NSSize windowSize = vid_hidpi
		? [[m_window contentView] convertSizeFromBacking:windowPixelSize]
		: windowPixelSize;

	if (m_fullscreen)
	{
		if (HasModernFullscreenAPI())
		{
			[m_window setLevel:LEVEL_WINDOWED];
			[m_window setStyleMask:STYLE_MASK_WINDOWED];
		}
		else
		{
			SetSystemUIMode(kUIModeNormal, 0);
			SetStyleMask(STYLE_MASK_WINDOWED);
		}

		[m_window setHidesOnDeactivate:NO];
	}

	[m_window setContentSize:windowSize];
	[m_window center];
	[m_window enterFullscreenOnZoom];
	[m_window exitAppOnClose];
}

void CocoaVideo::SetMode(const int width, const int height, const bool fullscreen, const bool hiDPI)
{
	if (fullscreen == m_fullscreen
		&& width   == m_width
		&& height  == m_height
		&& hiDPI   == m_hiDPI)
	{
		return;
	}

	// [rc4l] The Metal layer draws at the display's backing scale only when HiDPI is asked for.
	CALayer* const layer = [[m_window contentView] layer];
	[layer setContentsScale:(hiDPI && I_IsHiDPISupported()) ? [m_window backingScaleFactor] : 1.0];

	if (fullscreen)
	{
		SetFullscreenMode(width, height);
	}
	else
	{
		SetWindowedMode(width, height);
	}

	rbOpts.dirty = true;

	// [rc4l] FUA branding: the window title carries OUR version, and for a non-stable build the
	// commit hash too, so a screenshot of an experimental build always says which one it is. Same
	// text as the SDL backend's (posix/sdl/sdlvideo.cpp). Not cached in a static: the
	// string is build-constant but the code reads better without pretending otherwise.
	char caption[100];
	{
		const char *tag = GetFuaVersionTag();
		if (zx::FuaIsStableBuild(GetFuaDescribe()))
			mysnprintf(caption, countof(caption), FUA_NAME " %s (stable)", tag);
		else
			mysnprintf(caption, countof(caption), FUA_NAME " %s (experimental %s)", tag, GetGitHash());
	}
	[m_window setTitle:[NSString stringWithUTF8String:caption]];

	if (![m_window isKeyWindow])
	{
		[m_window makeKeyAndOrderFront:nil];
	}

	m_fullscreen = fullscreen;
	m_width      = width;
	m_height     = height;
	m_hiDPI      = hiDPI;
}


NSView* CocoaVideo::GetContentView()
{
	CocoaVideo* const video = GetInstance();
	return NULL == video ? nil : [video->m_window contentView];
}

// [rc4l] windowed-video: resize the window, then reconcile. Windowed only -- fullscreen already
// covers the display.
void CocoaVideo::ResizeWindow(const int width, const int height)
{
	if (m_fullscreen)
	{
		return;
	}

	const NSSize pixels = NSMakeSize(width, height);
	const NSSize points = vid_hidpi
		? [[m_window contentView] convertSizeFromBacking:pixels]
		: pixels;

	[m_window setContentSize:points];
	[m_window center];

	OnWindowResized();
}

// [rc4l] windowed-video: the drawable changed.
//
// Upstream needs no equivalent because it has no resizable window to react to. rbOpts, which the
// Cocoa backend uses for render-buffer geometry, has to come along or the per-frame reconcile in
// MaybeResizeForScale compares against stale values.
//
// NOTE: this is NOT the only path that changes the drawable -- SetMode resizes the window
// programmatically without coming through here, which is why MaybeResizeForScale must detect a
// changed client size on its own rather than relying on this being called.
void CocoaVideo::OnWindowResized()
{
	if (NULL == screen || m_fullscreen)
	{
		return;
	}

	const NSSize viewSize = I_GetContentViewSize(m_window);

	if (viewSize.width <= 0.0 || viewSize.height <= 0.0)
	{
		return;
	}

	rbOpts.width  = static_cast<float>(viewSize.width );
	rbOpts.height = static_cast<float>(viewSize.height);
	rbOpts.shiftX = 0.0f;
	rbOpts.shiftY = 0.0f;
	rbOpts.dirty  = true;

	// [rc4l] A Metal layer follows its view itself, and the backend's swapchain follows the layer.

	vid_defwidth  = static_cast<int>(viewSize.width );
	vid_defheight = static_cast<int>(viewSize.height);
}

static void ZX_CocoaWindowResized()
{
	if (CocoaVideo* const video = CocoaVideo::GetInstance())
	{
		video->OnWindowResized();
	}
}

CocoaVideo* CocoaVideo::GetInstance()
{
	return static_cast<CocoaVideo*>(Video);
}

// [rc4l] The engine window's content view, which the backend draws to (features/hwrender/diligent/dgcocoa.mm).
void* I_EngineContentView()
{
	return (void*)CocoaVideo::GetContentView();
}


// ---------------------------------------------------------------------------


// [rc4l] Companion to the DECLARE_CLASS in cocoafb.h.
IMPLEMENT_ABSTRACT_CLASS(CocoaFB)

// [rc4l] windowed-video: overrides DFrameBuffer::SetWindowSize, a no-op in the base. vid_setsize
// and the menu's "Apply windowed size" reach the backend only through this virtual, so without the
// override they silently did nothing on Cocoa.
void CocoaFB::SetWindowSize(const int w, const int h)
{
	if (CocoaVideo* const video = CocoaVideo::GetInstance())
	{
		video->ResizeWindow(w, h);
	}
}

CocoaFB::CocoaFB(void*, const int width, const int height, int, int, const bool fullscreen, bool)
: DFrameBuffer(width, height)
, m_lock(-1)
, m_isUpdatePending(false)
{
	CGGammaValue gammaTable[GAMMA_TABLE_SIZE];
	uint32_t actualChannelSize;

	const CGError result = CGGetDisplayTransferByTable(kCGDirectMainDisplay, GAMMA_CHANNEL_SIZE,
		gammaTable, &gammaTable[GAMMA_CHANNEL_SIZE], &gammaTable[GAMMA_CHANNEL_SIZE * 2], &actualChannelSize);
	m_supportsGamma = kCGErrorSuccess == result && GAMMA_CHANNEL_SIZE == actualChannelSize;

	if (m_supportsGamma)
	{
		for (uint32_t i = 0; i < GAMMA_TABLE_SIZE; ++i)
		{
			m_originalGamma[i] = static_cast<WORD>(gammaTable[i] * 65535.0f);
		}
	}
}

CocoaFB::CocoaFB()
{
}

CocoaFB::~CocoaFB()
{
}


bool CocoaFB::Lock(bool buffered)
{
	m_lock++;

	Buffer = MemBuffer;

	return true;
}

void CocoaFB::Unlock()
{
	if (m_isUpdatePending && 1 == m_lock)
	{
		Update();
	}
	else if (--m_lock <= 0)
	{
		m_lock = 0;
	}
}

bool CocoaFB::IsLocked()
{
	return m_lock > 0;
}


bool CocoaFB::IsFullscreen()
{
	return CocoaVideo::IsFullscreen();
}

bool CocoaFB::CanUpdate()
{
	if (m_lock != 1)
	{
		if (m_lock > 0)
		{
			m_isUpdatePending = true;
			--m_lock;
		}

		return false;
	}

	return true;
}

void CocoaFB::SetGammaTable(WORD* table)
{
	if (m_supportsGamma)
	{
		CGGammaValue gammaTable[GAMMA_TABLE_SIZE];

		for (uint32_t i = 0; i < GAMMA_TABLE_SIZE; ++i)
		{
			gammaTable[i] = static_cast<CGGammaValue>(table[i] / 65535.0f);
		}

		CGSetDisplayTransferByTable(kCGDirectMainDisplay, GAMMA_CHANNEL_SIZE,
			gammaTable, &gammaTable[GAMMA_CHANNEL_SIZE], &gammaTable[GAMMA_CHANNEL_SIZE * 2]);
	}
}

void CocoaFB::ResetGammaTable()
{
	if (m_supportsGamma)
	{
		SetGammaTable(m_originalGamma);
	}
}

int CocoaFB::GetClientWidth()
{
	// [rc4l] see CocoaVideo::GetContentView.
	NSView *view = CocoaVideo::GetContentView();
	if (nil == view) return Width;
	NSRect backingBounds = [view convertRectToBacking: [view bounds]];
	int clientWidth = (int)backingBounds.size.width;
	return clientWidth > 0 ? clientWidth : Width;
}

bool CocoaFB::ClientSize(int &w, int &h)
{
	if (nil == CocoaVideo::GetContentView()) return false;
	w = GetClientWidth();
	h = GetClientHeight();
	return w > 0 && h > 0;
}

int CocoaFB::GetClientHeight()
{
	// [rc4l] see GetClientWidth.
	NSView *view = CocoaVideo::GetContentView();
	if (nil == view) return Height;
	NSRect backingBounds = [view convertRectToBacking: [view bounds]];
	int clientHeight = (int)backingBounds.size.height;
	return clientHeight > 0 ? clientHeight : Height;
}


// ---------------------------------------------------------------------------


IVideo* Video;


// ---------------------------------------------------------------------------


void I_ShutdownGraphics()
{
	if (NULL != screen)
	{
		screen->ObjectFlags |= OF_YesReallyDelete;
		delete screen;
		screen = NULL;
	}

	delete Video;
	Video = NULL;
}

void I_InitGraphics()
{
	UCVarValue val;

	val.Bool = !!Args->CheckParm("-devparm");
	ticker.SetGenericRepDefault(val, CVAR_Bool);

	Video = new CocoaVideo;
	atterm(I_ShutdownGraphics);
}


static void I_DeleteRenderer()
{
	delete Renderer;
	Renderer = NULL;
}

void I_CreateRenderer()
{
	s_currentRenderer = vid_renderer;

	if (NULL == Renderer)
	{
#if defined(FUA_DILIGENT)
		Renderer = zx::frame::CreateLaunchRenderer();
#else
		// [rc4l] Dedicated server: the trivial null renderer.
		Renderer = new FNullRenderer;
#endif
		atterm(I_DeleteRenderer);
	}
}


DFrameBuffer* I_SetMode(int &width, int &height, DFrameBuffer* old)
{
	return Video->CreateFrameBuffer(width, height, fullscreen, old);
}

bool I_CheckResolution(const int width, const int height, const int bits)
{
	int twidth, theight;

	Video->StartModeIterator(bits, fullscreen);

	while (Video->NextMode(&twidth, &theight, NULL))
	{
		if (width == twidth && height == theight)
		{
			return true;
		}
	}

	return false;
}

void I_ClosestResolution(int *width, int *height, int bits)
{
	int twidth, theight;
	int cwidth = 0, cheight = 0;
	int iteration;
	DWORD closest = DWORD(-1);

	for (iteration = 0; iteration < 2; ++iteration)
	{
		Video->StartModeIterator(bits, fullscreen);

		while (Video->NextMode(&twidth, &theight, NULL))
		{
			if (twidth == *width && theight == *height)
			{
				return;
			}

			if (iteration == 0 && (twidth < *width || theight < *height))
			{
				continue;
			}

			const DWORD dist = (twidth - *width) * (twidth - *width)
				+ (theight - *height) * (theight - *height);

			if (dist < closest)
			{
				closest = dist;
				cwidth = twidth;
				cheight = theight;
			}
		}

		if (closest != DWORD(-1))
		{
			*width = cwidth;
			*height = cheight;
			return;
		}
	}
}


// ---------------------------------------------------------------------------


CUSTOM_CVAR(Bool, vid_hidpi, true, CVAR_ARCHIVE | CVAR_GLOBALCONFIG)
{
	if (I_IsHiDPISupported())
	{
		CocoaVideo::UseHiDPI(self);
	}
	else if (0 != self)
	{
		self = 0;
	}
}


// ---------------------------------------------------------------------------


CCMD(vid_listmodes)
{
	if (Video == NULL)
	{
		return;
	}

	static const char* const ratios[7] = { "", " - 16:9", " - 16:10", " - 17:10", " - 5:4", "", " - 21:9" };
	int width, height;
	bool letterbox;

	Video->StartModeIterator(32, screen->IsFullscreen());

	while (Video->NextMode(&width, &height, &letterbox))
	{
		const bool current = width == DisplayWidth && height == DisplayHeight;
		const int  ratio   = CheckRatio(width, height);

		Printf(current ? PRINT_BOLD : PRINT_HIGH, "%s%4d x%5d x%3d%s%s\n",
			current || !(ratio & 3) ? "" : TEXTCOLOR_GOLD,
			width, height, 32, ratios[ratio],
			current || !letterbox ? "" : TEXTCOLOR_BROWN " LB");
	}
}

CCMD(vid_currentmode)
{
	Printf("%dx%dx%d\n", DisplayWidth, DisplayHeight, DisplayBits);
}


// ---------------------------------------------------------------------------


// [Doruk-Aksoy] The pointer vid_cursor set (nil for the arrow), which a script UI mode's own hands back to.
static NSCursor* EngineCursor = nil;

bool I_SetCursor(FTexture* cursorpic)
{
	NSAutoreleasePool* pool = [[NSAutoreleasePool alloc] init];
	NSCursor* cursor = nil;

	if (NULL != cursorpic && FTexture::TEX_Null != cursorpic->UseType)
	{
		// Create bitmap image representation

		const NSInteger imageWidth  = cursorpic->GetWidth();
		const NSInteger imageHeight = cursorpic->GetHeight();
		const NSInteger imagePitch  = imageWidth * 4;

		NSBitmapImageRep* bitmapImageRep = [NSBitmapImageRep alloc];
		[bitmapImageRep initWithBitmapDataPlanes:NULL
									  pixelsWide:imageWidth
									  pixelsHigh:imageHeight
								   bitsPerSample:8
								 samplesPerPixel:4
										hasAlpha:YES
										isPlanar:NO
								  colorSpaceName:NSDeviceRGBColorSpace
									 bytesPerRow:imagePitch
									bitsPerPixel:0];

		// Load bitmap data to representation

		BYTE* buffer = [bitmapImageRep bitmapData];
		memset(buffer, 0, imagePitch * imageHeight);

		FBitmap bitmap(buffer, imagePitch, imageWidth, imageHeight);
		cursorpic->CopyTrueColorPixels(&bitmap, 0, 0);

		// Swap red and blue components in each pixel

		for (size_t i = 0; i < size_t(imageWidth * imageHeight); ++i)
		{
			const size_t offset = i * 4;

			const BYTE temp    = buffer[offset    ];
			buffer[offset    ] = buffer[offset + 2];
			buffer[offset + 2] = temp;
		}

		// Create image from representation and set it as cursor

		NSData* imageData = [bitmapImageRep representationUsingType:NSPNGFileType
														 properties:[NSDictionary dictionary]];
		NSImage* cursorImage = [[NSImage alloc] initWithData:imageData];

		cursor = [[NSCursor alloc] initWithImage:cursorImage
										 hotSpot:NSMakePoint(0.0f, 0.0f)];
	}
	
	EngineCursor = cursor;
	CocoaVideo::SetCursor(cursor);
	
	[pool release];
	
	return true;
}

// [Doruk-Aksoy] features/acs-keyinput: a script UI mode's pointer, an NSCursor of any size up to the cap, built as I_SetCursor builds vid_cursor's.
void* I_CreateUiCursor(const uint8_t* bgra, int width, int height, int hotX, int hotY)
{
	NSAutoreleasePool* pool = [[NSAutoreleasePool alloc] init];
	const NSInteger pitch = width * 4;

	NSBitmapImageRep* bitmapImageRep = [NSBitmapImageRep alloc];
	[bitmapImageRep initWithBitmapDataPlanes:NULL
								  pixelsWide:width
								  pixelsHigh:height
							   bitsPerSample:8
							 samplesPerPixel:4
									hasAlpha:YES
									isPlanar:NO
							  colorSpaceName:NSDeviceRGBColorSpace
								 bytesPerRow:pitch
								bitsPerPixel:0];

	// [Doruk-Aksoy] RGBA from the BGRA given.
	BYTE* buffer = [bitmapImageRep bitmapData];
	for (size_t i = 0; i < size_t(width) * size_t(height); ++i)
	{
		buffer[i * 4    ] = bgra[i * 4 + 2];
		buffer[i * 4 + 1] = bgra[i * 4 + 1];
		buffer[i * 4 + 2] = bgra[i * 4    ];
		buffer[i * 4 + 3] = bgra[i * 4 + 3];
	}

	NSData* imageData = [bitmapImageRep representationUsingType:NSPNGFileType
													 properties:[NSDictionary dictionary]];
	NSImage* cursorImage = [[NSImage alloc] initWithData:imageData];
	NSCursor* cursor = [[NSCursor alloc] initWithImage:cursorImage
											   hotSpot:NSMakePoint(hotX, hotY)];
	[cursorImage release];
	[bitmapImageRep release];

	[pool release];
	return cursor;
}

void I_DestroyUiCursor(void* cursor)
{
	[static_cast<NSCursor*>(cursor) release];
}

void I_ShowUiCursor(void* cursor)
{
	CocoaVideo::SetCursor(nil != cursor ? static_cast<NSCursor*>(cursor) : EngineCursor);
}


NSSize I_GetContentViewSize(const NSWindow* const window)
{
	const NSView* const view = [window contentView];
	const NSSize frameSize   = [view frame].size;

	return (vid_hidpi)
		? [view convertSizeToBacking:frameSize]
		: frameSize;
}

void I_SetMainWindowVisible(bool visible)
{
	CocoaVideo::SetWindowVisible(visible);
}
