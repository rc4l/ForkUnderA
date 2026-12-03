#ifndef __WIN32VIDEO_BACKEND_H__
#define __WIN32VIDEO_BACKEND_H__

// [Doruk-Aksoy] The engine's window on Windows: modes, borderless fullscreen, window size and gamma ramp, with no GL context of its own.

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef DIRECTDRAW_VERSION
#define DIRECTDRAW_VERSION 0x0300
#endif
#ifndef DIRECT3D_VERSION
#define DIRECT3D_VERSION 0x0900
#endif
// [Doruk-Aksoy] Windows' DWORD renamed while its headers are read, as doomtype.h has its own.
#define DWORD WINDOWS_DWORD
#include <windows.h>
#include <ddraw.h>
#include <d3d9.h>
#undef DWORD

#include "hardware.h"
#include "win32iface.h"
#include "v_video.h"
#include "tarray.h"

extern IVideo *Video;

extern BOOL AppActive;

EXTERN_CVAR(Int, vid_defwidth);
EXTERN_CVAR(Int, vid_defheight);
EXTERN_CVAR(Int, vid_adapter);

extern HINSTANCE g_hInst;
extern HWND Window;

class Win32BackendVideo : public IVideo
{
public:
	Win32BackendVideo();
	virtual ~Win32BackendVideo();

	EDisplayType GetDisplayType () { return DISPLAY_Both; }
	void SetWindowedScale (float scale);
	void StartModeIterator (int bits, bool fs);
	bool NextMode (int *width, int *height, bool *letterbox);
	bool GoFullscreen(bool yes);
	DFrameBuffer *CreateFrameBuffer (int width, int height, bool fs, DFrameBuffer *old);
	virtual bool SetResolution (int width, int height, int bits);
	void DumpAdapters();
	bool SetFullscreen(const char *devicename, int w, int h, int bits, int hz);

protected:
	struct ModeInfo
	{
		ModeInfo (int inX, int inY, int inBits, int inRealY, int inRefresh)
			: next (NULL),
			width (inX),
			height (inY),
			bits (inBits),
			refreshHz (inRefresh),
			realheight (inRealY)
		{}
		ModeInfo *next;
		int width, height, bits, refreshHz, realheight;
	} *m_Modes;

	ModeInfo *m_IteratorMode;
	int m_IteratorBits;
	bool m_IteratorFS;
	bool m_IsFullscreen;
	int m_trueHeight;
	int m_DisplayWidth, m_DisplayHeight, m_DisplayBits, m_DisplayHz;

	char m_DisplayDeviceBuffer[CCHDEVICENAME];
	char *m_DisplayDeviceName;
	HMONITOR m_hMonitor;

	void GetDisplayDeviceName();
	void MakeModesList();
	void AddMode(int x, int y, int bits, int baseHeight, int refreshHz);
	void FreeModes();
public:
	int GetTrueHeight() { return m_trueHeight; }

};



class Win32BackendFrameBuffer : public BaseWinFB
{
	DECLARE_CLASS(Win32BackendFrameBuffer, BaseWinFB)

public:
	Win32BackendFrameBuffer() {}
	// Actually, hMonitor is a HMONITOR, but it's passed as a void * as there
    // look to be some cross-platform bits in the way.
	// [Doruk-Aksoy] withGL is the platforms' shared signature; Diligent makes its own GL context on Windows, so the window needs nothing for it.
	Win32BackendFrameBuffer(void *hMonitor, int width, int height, int bits, int refreshHz, bool fullscreen, bool withGL = false);
	virtual ~Win32BackendFrameBuffer();

	// [rc4l] The window's client area in pixels, false when it cannot be read.
	bool ClientSize(int &w, int &h) const;


	// unused but must be defined
	virtual void Blank ();
	virtual bool PaintToWindow ();
	virtual HRESULT GetHR();

	virtual bool CreateResources ();
	virtual void ReleaseResources ();

	void NewRefreshRate ();


	// [rc4l] video-scale: the CURRENT render height, as SDL's frame buffer has it, since an in-place scale resize never updates the video's mode height.
	int GetTrueHeight() { return GetHeight(); }

	bool Lock(bool buffered);
	bool Lock ();
	void Unlock();
	bool IsLocked ();


	bool IsFullscreen();
	// [rc4l] windowed-video: resize the OS window (windowed only). See features/windowed-video.
	void SetWindowSize (int w, int h);
	void PaletteChanged();
	int QueryNewPalette();

protected:

	bool CanUpdate();
	void SetGammaTable(WORD * tbl);

	WORD m_origGamma[768];
	BOOL m_supportsGamma;
	bool m_Fullscreen;
	int m_Width, m_Height, m_Bits, m_RefreshHz;
	int m_Lock;
	char m_displayDeviceNameBuffer[CCHDEVICENAME];
	char *m_displayDeviceName;

	friend class Win32BackendVideo;

};

#endif //__WIN32VIDEO_BACKEND_H__
