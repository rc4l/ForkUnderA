#include "win32video_backend.h"

#include <cstring>

#include "templates.h"
#include "version.h"
#include "c_console.h"
#include "hardware.h"
#include "v_video.h"
#include "i_input.h"
#include "i_system.h"
#include "doomstat.h"
#include "v_text.h"
#include "m_argv.h"
#include "doomerrors.h"

#include "features/materials/material.h"   // [rc4l] FMaterial::FlushAll
// [rc4l] borderless-video: single pure source of truth for what `fullscreen` means. See
// features/borderless-video/computation/displaymode_compute.h. Backends ask it; never branch
// on the raw CVAR. Easy to replace when upstream's video backend is cherry-picked wholesale.
#include "features/borderless-video/computation/displaymode_compute.h"
#include "features/hwrender/backendonly.h"   // [rc4l] CreateBackendFrameBuffer

extern int NewWidth, NewHeight, NewBits, DisplayBits;

EXTERN_CVAR(Bool, fua_render_in_background)
EXTERN_CVAR(Int, vid_refreshrate)

//==========================================================================
//
//
//
//==========================================================================

Win32BackendVideo::Win32BackendVideo() : m_Modes(NULL), m_IsFullscreen(false)
{
	I_SetWndProc();
	m_DisplayWidth = vid_defwidth;
	m_DisplayHeight = vid_defheight;
	m_DisplayBits = 32;
	m_DisplayHz = 60;

	GetDisplayDeviceName();
	MakeModesList();
}

//==========================================================================
//
//
//
//==========================================================================

Win32BackendVideo::~Win32BackendVideo()
{
	FreeModes();
	FMaterial::FlushAll();
}

//==========================================================================
//
//
//
//==========================================================================

void Win32BackendVideo::SetWindowedScale(float scale)
{
}

//==========================================================================
//
//
//
//==========================================================================

struct MonitorEnumState
{
	int curIdx;
	HMONITOR hFoundMonitor;
};

static BOOL CALLBACK GetDisplayDeviceNameMonitorEnumProc(HMONITOR hMonitor, HDC, LPRECT, LPARAM dwData)
{
	MonitorEnumState *state = reinterpret_cast<MonitorEnumState *>(dwData);

	MONITORINFOEX mi;
	mi.cbSize = sizeof mi;
	GetMonitorInfo(hMonitor, &mi);

	// This assumes the monitors are returned by EnumDisplayMonitors in the
	// order they're found in the Direct3D9 adapters list. Fingers crossed...
	if (state->curIdx == vid_adapter)
	{
		state->hFoundMonitor = hMonitor;

		// Don't stop enumeration; this makes EnumDisplayMonitors fail. I like
        // proper fails.
	}

	++state->curIdx;

	return TRUE;
}

//==========================================================================
//
//
//
//==========================================================================

void Win32BackendVideo::GetDisplayDeviceName()
{
	// If anything goes wrong, anything at all, everything uses the primary
    // monitor.
	m_DisplayDeviceName = 0;
	m_hMonitor = 0;

	MonitorEnumState mes;

	mes.curIdx = 1;
	mes.hFoundMonitor = 0;

	// Could also use EnumDisplayDevices, I guess. That might work.
	if (EnumDisplayMonitors(0, 0, &GetDisplayDeviceNameMonitorEnumProc, LPARAM(&mes)))
	{
		if (mes.hFoundMonitor)
		{
			MONITORINFOEX mi;

			mi.cbSize = sizeof mi;

			if (GetMonitorInfo(mes.hFoundMonitor, &mi))
			{
				strcpy(m_DisplayDeviceBuffer, mi.szDevice);
				m_DisplayDeviceName = m_DisplayDeviceBuffer;

				m_hMonitor = mes.hFoundMonitor;
			}
		}
	}
}

//==========================================================================
//
//
//
//==========================================================================

void Win32BackendVideo::MakeModesList()
{
	ModeInfo *pMode, *nextmode;
	DEVMODE dm;
	int mode = 0;

	memset(&dm, 0, sizeof(DEVMODE));
	dm.dmSize = sizeof(DEVMODE);

	while (EnumDisplaySettings(m_DisplayDeviceName, mode, &dm))
	{
		this->AddMode(dm.dmPelsWidth, dm.dmPelsHeight, dm.dmBitsPerPel, dm.dmPelsHeight, dm.dmDisplayFrequency);
		++mode;
	}

	for (pMode = m_Modes; pMode != NULL; pMode = nextmode)
	{
		nextmode = pMode->next;
		if (pMode->realheight == pMode->height && pMode->height * 4/3 == pMode->width)
		{
			if (pMode->width >= 360)
			{
				AddMode (pMode->width, pMode->width * 9/16, pMode->bits, pMode->height, pMode->refreshHz);
			}
			if (pMode->width > 640)
			{
				AddMode (pMode->width, pMode->width * 10/16, pMode->bits, pMode->height, pMode->refreshHz);
			}
		}
	}
}

//==========================================================================
//
//
//
//==========================================================================

void Win32BackendVideo::StartModeIterator(int bits, bool fs)
{
	m_IteratorMode = m_Modes;
	// I think it's better to ignore the game-side settings of bit depth.
	// The renderer always draws at 32 bits.
	m_IteratorBits = 32;
	m_IteratorFS = fs;
}

//==========================================================================
//
//
//
//==========================================================================

bool Win32BackendVideo::NextMode(int *width, int *height, bool *letterbox)
{
	if (m_IteratorMode)
	{
		while (m_IteratorMode && m_IteratorMode->bits != m_IteratorBits)
		{
			m_IteratorMode = m_IteratorMode->next;
		}

		if (m_IteratorMode)
		{
			*width = m_IteratorMode->width;
			*height = m_IteratorMode->height;
			if (letterbox != NULL) *letterbox = m_IteratorMode->realheight != m_IteratorMode->height;
			m_IteratorMode = m_IteratorMode->next;
			return true;
		}
	}

	return false;
}

//==========================================================================
//
//
//
//==========================================================================

void Win32BackendVideo::AddMode(int x, int y, int bits, int baseHeight, int refreshHz)
{
	ModeInfo **probep = &m_Modes;
	ModeInfo *probe = m_Modes;

	// This mode may have been already added to the list because it is
	// enumerated multiple times at different refresh rates. If it's
	// not present, add it to the right spot in the list; otherwise, do nothing.
	// Modes are sorted first by width, then by height, then by depth. In each
	// case the order is ascending.
	for (; probe != 0; probep = &probe->next, probe = probe->next)
	{
		if (probe->width != x)		continue;
		// Width is equal
		if (probe->height != y)		continue;
		// Width is equal
		if (probe->realheight != baseHeight)	continue;
		// Height is equal
		if (probe->bits != bits)	continue;
		// Bits is equal
		if (probe->refreshHz > refreshHz) continue;
		probe->refreshHz = refreshHz;
		return;
	}

	*probep = new ModeInfo (x, y, bits, baseHeight, refreshHz);
	(*probep)->next = probe;
}

//==========================================================================
//
//
//
//==========================================================================

void Win32BackendVideo::FreeModes()
{
	ModeInfo *mode = m_Modes;

	while (mode)
	{
		ModeInfo *tempmode = mode;
		mode = mode->next;
		delete tempmode;
	}

	m_Modes = NULL;
}

//==========================================================================
//
//
//
//==========================================================================

bool Win32BackendVideo::GoFullscreen(bool yes)
{
	m_IsFullscreen = yes;

	m_trueHeight = m_DisplayHeight;

	if (yes)
	{
		// If in windowed mode, any height is good.
		for (ModeInfo *mode = m_Modes; mode != NULL; mode = mode->next)
		{
			if (mode->width == m_DisplayWidth && mode->height == m_DisplayHeight)
			{
				m_trueHeight = mode->realheight;
				break;
			}
		}
	}

	// [rc4l] borderless-video: fullscreen is now a borderless window at the desktop resolution,
	// matching upstream (b65b83edb) and our SDL2 backend. We never switch the display's mode, so
	// there is no exclusive resolution to set here -- and no broken desktop gamma to restore on a
	// crash. The popup window that covers the monitor is set up in the framebuffer constructor.
	SetFullscreen(m_DisplayDeviceName, 0, 0, 0, 0);
	return yes;
}


//==========================================================================
//
//
//
//==========================================================================

DFrameBuffer *Win32BackendVideo::CreateFrameBuffer(int width, int height, bool fs, DFrameBuffer *old)
{
	Win32BackendFrameBuffer *fb;

	m_DisplayWidth = width;
	m_DisplayHeight = height;
	m_DisplayBits = 32;
	m_DisplayHz = 60;

	if (vid_refreshrate == 0)
	{
		for (ModeInfo *mode = m_Modes; mode != NULL; mode = mode->next)
		{
			if (mode->width == m_DisplayWidth && mode->height == m_DisplayHeight && mode->bits == m_DisplayBits)
			{
				m_DisplayHz = MAX<int>(m_DisplayHz, mode->refreshHz);
			}
		}
	}
	else
	{
		m_DisplayHz = vid_refreshrate;
	}

	if (old != NULL)
	{ // Reuse the old framebuffer if its attributes are the same
		fb = static_cast<Win32BackendFrameBuffer *> (old);
		if (fb->m_Width == m_DisplayWidth &&
			fb->m_Height == m_DisplayHeight &&
			fb->m_Bits == m_DisplayBits &&
			fb->m_RefreshHz == m_DisplayHz &&
			fb->m_Fullscreen == fs)
		{
			return old;
		}
		//old->GetFlash(flashColor, flashAmount);
		delete old;
	}
	return zx::hwrender::CreateBackendFrameBuffer(m_hMonitor, m_DisplayWidth, m_DisplayHeight, m_DisplayBits, m_DisplayHz, fs);
}

//==========================================================================
//
//
//
//==========================================================================

bool Win32BackendVideo::SetResolution (int width, int height, int bits)
{
	FMaterial::FlushAll();
	I_ShutdownGraphics();

	Video = new Win32BackendVideo();
	if (Video == NULL) I_FatalError ("Failed to initialize display");

	bits=32;

	V_DoModeSetup(width, height, bits);
	return true;	// We must return true because the old video context no longer exists.
}

//==========================================================================
//
//
//
//==========================================================================

struct DumpAdaptersState
{
	unsigned index;
	char *displayDeviceName;
};

static BOOL CALLBACK DumpAdaptersMonitorEnumProc(HMONITOR hMonitor, HDC, LPRECT, LPARAM dwData)
{
	DumpAdaptersState *state = reinterpret_cast<DumpAdaptersState *>(dwData);

	MONITORINFOEX mi;
	mi.cbSize=sizeof mi;

	char moreinfo[64] = "";

	bool active = true;

	if (GetMonitorInfo(hMonitor, &mi))
	{
		bool primary = !!(mi.dwFlags & MONITORINFOF_PRIMARY);

		mysnprintf(moreinfo, countof(moreinfo), " [%ldx%ld @ (%ld,%ld)]%s",
			mi.rcMonitor.right - mi.rcMonitor.left,
			mi.rcMonitor.bottom - mi.rcMonitor.top,
			mi.rcMonitor.left, mi.rcMonitor.top,
			primary ? " (Primary)" : "");

		if (!state->displayDeviceName && !primary)
			active = false;//primary selected, but this ain't primary
		else if (state->displayDeviceName && strcmp(state->displayDeviceName, mi.szDevice) != 0)
			active = false;//this isn't the selected one
	}

	Printf("%s%u. %s\n",
		active ? TEXTCOLOR_BOLD : "",
		state->index,
		moreinfo);

	++state->index;

	return TRUE;
}

//==========================================================================
//
//
//
//==========================================================================

void Win32BackendVideo::DumpAdapters()
{
	DumpAdaptersState das;

	das.index = 1;
	das.displayDeviceName = m_DisplayDeviceName;

	EnumDisplayMonitors(0, 0, DumpAdaptersMonitorEnumProc, LPARAM(&das));
}

//==========================================================================
//
//
//
//==========================================================================

bool Win32BackendVideo::SetFullscreen(const char *devicename, int w, int h, int bits, int hz)
{
	DEVMODE dm;

	if (w==0)
	{
		ChangeDisplaySettingsEx(devicename, 0, 0, 0, 0);
	}
	else
	{
		dm.dmSize = sizeof(DEVMODE);
		dm.dmSpecVersion = DM_SPECVERSION;//Somebody owes me...
		dm.dmDriverExtra = 0;//...1 hour of my life back
		dm.dmPelsWidth = w;
		dm.dmPelsHeight = h;
		dm.dmBitsPerPel = bits;
		dm.dmDisplayFrequency = hz;
		dm.dmFields = DM_PELSWIDTH | DM_PELSHEIGHT | DM_BITSPERPEL | DM_DISPLAYFREQUENCY;
		if (DISP_CHANGE_SUCCESSFUL != ChangeDisplaySettingsEx(devicename, &dm, 0, CDS_FULLSCREEN, 0))
		{
			dm.dmFields &= ~DM_DISPLAYFREQUENCY;
			return DISP_CHANGE_SUCCESSFUL == ChangeDisplaySettingsEx(devicename, &dm, 0, CDS_FULLSCREEN, 0);
		}
	}
	return true;
}

//==========================================================================
//
//
//
//==========================================================================

IMPLEMENT_ABSTRACT_CLASS(Win32BackendFrameBuffer)

//==========================================================================
//
//
//
//==========================================================================

Win32BackendFrameBuffer::Win32BackendFrameBuffer(void *hMonitor, int width, int height, int bits, int refreshHz, bool fullscreen, bool) : BaseWinFB(width, height)
{
	m_Width = width;
	m_Height = height;
	m_Bits = bits;
	m_RefreshHz = refreshHz;
	m_Fullscreen = fullscreen;
	m_Lock=0;

	RECT r;
	LONG style, exStyle;

	static_cast<Win32BackendVideo *>(Video)->GoFullscreen(fullscreen);

	// [rc4l] Deliberately NOT calling I_SaveWindowedPos() here.
	//
	// This function runs on EVERY mode set, including the one returning FROM fullscreen -- and at
	// that point the window is still at fullscreen size, so saving overwrites the size we are about
	// to restore, and the restore below then reads its own clobbered value back. The save belongs at
	// the moment the fullscreen CVAR flips, while the window still means something; see the handler
	// in hardware.cpp.

	// [rc4l] video-scale: the OS window is the CLIENT size; the render size (width/height) may be
	// smaller when internal-resolution scaling is on. See features/video-scale.
	extern int zx_pendingClientWidth, zx_pendingClientHeight;
	int clientW = (zx_pendingClientWidth  > 0) ? zx_pendingClientWidth  : width;
	int clientH = (zx_pendingClientHeight > 0) ? zx_pendingClientHeight : GetTrueHeight();

	m_displayDeviceName = 0;
	// [rc4l] borderless-video: the borderless window covers the whole monitor at desktop
	// resolution, so we need the monitor's real pixel rect (not the requested mode).
	int monX = 0, monY = 0, monW = clientW, monH = clientH;

	if (hMonitor)
	{
		MONITORINFOEX mi;
		mi.cbSize = sizeof mi;

		if (GetMonitorInfo(HMONITOR(hMonitor), &mi))
		{
			strcpy(m_displayDeviceNameBuffer, mi.szDevice);
			m_displayDeviceName = m_displayDeviceNameBuffer;

			monX = int(mi.rcMonitor.left);
			monY = int(mi.rcMonitor.top);
			monW = int(mi.rcMonitor.right - mi.rcMonitor.left);
			monH = int(mi.rcMonitor.bottom - mi.rcMonitor.top);
		}
	}

	// [rc4l] borderless-video: ask the pure decision unit what kind of window `fullscreen` means
	// rather than branching on the flag directly, so the intent lives in one tested place.
	zx::WindowKind windowKind = zx::WindowKindForFullscreen(fullscreen);

	ShowWindow (Window, I_WindowShowCommand());
	GetWindowRect(Window, &r);
	style = WS_VISIBLE | WS_CLIPSIBLINGS;
	exStyle = 0;

	if (windowKind == zx::WINDOW_BORDERLESS_DESKTOP)
		style |= WS_POPUP;
	else
	{
		style |= WS_OVERLAPPEDWINDOW & ~WS_MAXIMIZEBOX;
		exStyle |= WS_EX_WINDOWEDGE;
	}

	SetWindowLong(Window, GWL_STYLE, style);
	SetWindowLong(Window, GWL_EXSTYLE, I_WindowExStyle(exStyle));
	SetWindowPos(Window, 0, 0, 0, 0, 0, I_WindowPosFlags(SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED));

	if (windowKind == zx::WINDOW_BORDERLESS_DESKTOP)
	{
		// [rc4l] borderless-video: cover the whole monitor (rect from the pure decision unit).
		// WS_POPUP above dropped the frame; no ChangeDisplaySettings means the desktop mode is
		// untouched.
		int bx, by, bw, bh;
		zx::BorderlessWindowRect(monX, monY, monW, monH, &bx, &by, &bw, &bh);
		MoveWindow(Window, bx, by, bw, bh, FALSE);

		// And now, seriously, it IS in the right place. Promise.
	}
	else
	{
		//   SUPERSEDED BY: uzdoom@f8e23500c73b9ba23a48f3cf0829593d22289f12, same as hardware.cpp. ON PORT: delete with it.
		// [rc4l] PROVENANCE: NO UPSTREAM COMMIT -- ours; see hardware.cpp.
		//
		// Prefer the size we were at before going fullscreen over the current mode's size. Without
		// this, coming back from fullscreen resized the window to the fullscreen dimensions, because
		// clientW/clientH describe the mode we are leaving rather than the window we want back.
		EXTERN_CVAR (Int, win_w)
		EXTERN_CVAR (Int, win_h)
		int restoreW = (win_w > 0) ? int(win_w) : clientW;
		int restoreH = (win_h > 0) ? int(win_h) : clientH;

		// [rc4l] video-scale: size the window's CLIENT area to the client size, not the (possibly
		// smaller) render size. The render target follows the client live via MaybeResizeForScale.
		//
		// AdjustWindowRectEx against the real style rather than SM_CXSIZEFRAME arithmetic: the frame
		// differs by DPI and theme, and getting it wrong makes the client a few pixels off, which
		// then gets SAVED as the new remembered size and drifts a little further every round trip.
		RECT wr = { 0, 0, restoreW, restoreH };
		AdjustWindowRectEx(&wr, GetWindowLong(Window, GWL_STYLE), FALSE, GetWindowLong(Window, GWL_EXSTYLE));
		MoveWindow(Window, r.left, r.top, wr.right - wr.left, wr.bottom - wr.top, FALSE);

		I_RestoreWindowedPos();
	}

	HDC hDC = GetDC(Window);
	m_supportsGamma = !!GetDeviceGammaRamp(hDC, (void *)m_origGamma);
	ReleaseDC(Window, hDC);
}

//==========================================================================
//
//
//
//==========================================================================

bool Win32BackendFrameBuffer::ClientSize(int &w, int &h) const
{
	RECT r;
	if (Window == NULL || !GetClientRect(Window, &r)) return false;
	w = int(r.right - r.left);
	h = int(r.bottom - r.top);
	return true;
}

Win32BackendFrameBuffer::~Win32BackendFrameBuffer()
{
	if (m_supportsGamma)
	{
		HDC hDC = GetDC(Window);
		SetDeviceGammaRamp(hDC, (void *)m_origGamma);
		ReleaseDC(Window, hDC);
	}
	I_SaveWindowedPos();

	static_cast<Win32BackendVideo *>(Video)->SetFullscreen(m_displayDeviceName, 0,0,0,0);

	ShowWindow (Window, I_WindowShowCommand());
	SetWindowLong(Window, GWL_STYLE, WS_VISIBLE | WS_CLIPSIBLINGS | WS_OVERLAPPEDWINDOW);
	SetWindowLong(Window, GWL_EXSTYLE, I_WindowExStyle(WS_EX_WINDOWEDGE));
	SetWindowPos(Window, 0, 0, 0, 0, 0, I_WindowPosFlags(SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED));
	I_GetEvent();
}

// [rc4l] windowed-video: resize the OS window's client area to w x h (windowed only). WM_SIZE then
// persists the new size and MaybeResizeForScale resizes the render target. See features/windowed-video.
//
// [rc4l] Ported from uzdoom@156ed5790ed2d98354c5d08e2a90a41ed4506d7e ("added vid_setsize CCMD"):
// AdjustWindowRectEx turns the client rect we want into the window rect SetWindowPos takes, using
// this window's real style rather than a guess assembled from system metrics.
//
// The guess was wrong and the error compounded. SM_CXSIZEFRAME omits SM_CXPADDEDBORDER on Windows
// 10 and 11, so the client area came out smaller than asked for, WM_SIZE persisted that smaller
// size, and the next press shrank it again from there. Pressing the menu's "Apply windowed size"
// repeatedly walked the window down to the 320x200 clamp.
void Win32BackendFrameBuffer::SetWindowSize (int w, int h)
{
	if (Window == NULL || IsFullscreen())
		return;

	// [rc4l] uzdoom@4f04fb4fb -- same reasoning as the WM_GETMINMAXINFO path above: size the frame
	// with AdjustWindowRectEx against the window's real style, not SM_CXSIZEFRAME arithmetic that
	// assumes a titled, framed window. This one was missed when that path was fixed, so a
	// SetWindowSize could still land a few pixels off and get persisted as the remembered size.
	RECT rect = { 0, 0, w, h };
	AdjustWindowRectEx(&rect, GetWindowLong(Window, GWL_STYLE), FALSE,
		GetWindowLong(Window, GWL_EXSTYLE));
	SetWindowPos(Window, NULL, 0, 0, rect.right - rect.left, rect.bottom - rect.top,
		I_WindowPosFlags(SWP_NOMOVE | SWP_NOZORDER));
}

//==========================================================================
//
//
//
//==========================================================================

bool Win32BackendFrameBuffer::CanUpdate()
{
	// [rc4l] Refusing here skips the 2D pass AND the present, so an inactive window keeps
	// whatever image it had. That is the right default -- nobody is looking -- and exactly wrong for
	// the cases fua_render_in_background exists for: a second monitor, a capture card, a recording,
	// a benchmark. See the cvar's note in s_sound.cpp.
	if (!AppActive && !fua_render_in_background) return false;
	return true;
}

//==========================================================================
//
//
//
//==========================================================================

void Win32BackendFrameBuffer::SetGammaTable(WORD *tbl)
{
	HDC hDC = GetDC(Window);
	SetDeviceGammaRamp(hDC, (void *)tbl);
	ReleaseDC(Window, hDC);
}

//==========================================================================
//
//
//
//==========================================================================

bool Win32BackendFrameBuffer::Lock(bool buffered)
{
	m_Lock++;
	Buffer = MemBuffer;
	return true;
}

bool Win32BackendFrameBuffer::Lock ()
{
	return Lock(false);
}

void Win32BackendFrameBuffer::Unlock ()
{
	m_Lock--;
}

bool Win32BackendFrameBuffer::IsLocked ()
{
	return m_Lock>0;// true;
}

//==========================================================================
//
//
//
//==========================================================================

bool Win32BackendFrameBuffer::IsFullscreen()
{
	return m_Fullscreen;
}

void Win32BackendFrameBuffer::PaletteChanged()
{
}

int Win32BackendFrameBuffer::QueryNewPalette()
{
	return 0;
}

HRESULT Win32BackendFrameBuffer::GetHR()
{
	return 0;
}

void Win32BackendFrameBuffer::Blank ()
{
}

bool Win32BackendFrameBuffer::PaintToWindow ()
{
	return false;
}

bool Win32BackendFrameBuffer::CreateResources ()
{
	return false;
}

void Win32BackendFrameBuffer::ReleaseResources ()
{
}

//==========================================================================
//
//
//
//==========================================================================

void Win32BackendFrameBuffer::NewRefreshRate ()
{
	if (m_Fullscreen)
	{
		setmodeneeded = true;
		NewWidth = screen->GetWidth();
		NewHeight = screen->GetHeight();
		NewBits = DisplayBits;
	}
}
