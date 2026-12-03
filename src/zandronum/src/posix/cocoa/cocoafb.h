/*
 ** cocoafb.h
 **
 **---------------------------------------------------------------------------
 ** Copyright 2012-2014 Alexey Lysiuk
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


// [Doruk-Aksoy] The Cocoa window's frame buffer, which the backend's own derives from (backendfb.h).


#ifndef COCOA_COCOAFB_H_INCLUDED
#define COCOA_COCOAFB_H_INCLUDED

#include <stdint.h>

#include "v_video.h"


class CocoaFB : public DFrameBuffer
{
	// [rc4l] The backend's frame buffer declares DECLARE_CLASS(DiligentFrameBuffer, CocoaFB), which needs this to be a registered DObject type.
	DECLARE_CLASS(CocoaFB, DFrameBuffer)
public:
	// This must have the same parameters as the Windows version, even if they are not used!
	CocoaFB(void *hMonitor, int width, int height, int, int, bool fullscreen, bool withGL = false);

	// [rc4l] The current render height, as the other platforms' frame buffers have it.
	int GetTrueHeight() { return GetHeight(); }

	// [rc4l] windowed-video: overrides DFrameBuffer::SetWindowSize (a base no-op). vid_setsize and
	// the menu's "Apply windowed size" reach the backend only through this virtual.
	virtual void SetWindowSize(int w, int h);
	~CocoaFB();

	virtual bool Lock(bool buffered = true);
	virtual void Unlock();
	virtual bool IsLocked();

	virtual bool IsFullscreen();

	int GetClientWidth();
	int GetClientHeight();
	// [rc4l] The content view's size in backing pixels; false while it has none.
	bool ClientSize(int &w, int &h);

protected:
	int                 m_lock;
	bool                m_isUpdatePending;

	static const uint32_t GAMMA_CHANNEL_SIZE = 256;
	static const uint32_t GAMMA_CHANNEL_COUNT = 3;
	static const uint32_t GAMMA_TABLE_SIZE = GAMMA_CHANNEL_SIZE * GAMMA_CHANNEL_COUNT;

	bool				m_supportsGamma;
	WORD				m_originalGamma[GAMMA_TABLE_SIZE];

	CocoaFB();

	bool CanUpdate();

	void SetGammaTable(WORD* table);
	void ResetGammaTable();
};

#endif // COCOA_COCOAFB_H_INCLUDED
