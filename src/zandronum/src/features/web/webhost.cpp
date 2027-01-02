// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The SDL layer's host in a browser (posix/sdl/sdlhost.h): the page's frame loop, its arguments, its canvas, its pointer lock and its error panel.

#include <emscripten.h>
#include <emscripten/html5.h>

#include "posix/sdl/sdlhost.h"
#include "features/web/webdriver.h"
#include "features/telemetry/telemetry.h"
#include "features/web/computation/offer_compute.h"
#include "c_dispatch.h"   // [rc4l] CCMD
#include "cmdlib.h"       // [rc4l] FileExists
#include "m_misc.h"       // [rc4l] M_GetSavegamesPath

namespace zx { namespace sdlhost {

// [rc4l] A file the engine wrote for the player, such as a telemetry capture, leaves a browser only as a download from the page.
static void OfferFile(const char *path)
{
	EM_ASM({ if (Module.fuaOfferFile) Module.fuaOfferFile(UTF8ToString($0)); }, path);
}

// [rc4l] A file in the page's home downloaded for the player, such as a save to send with a report: fua_offer heavy, or a path.
CCMD(fua_offer)
{
	if (argv.argc() < 2) { Printf("Usage: fua_offer <save name or path>\n"); return; }
	const std::string path = zx::web::ComputeOfferedPath(argv[1], M_GetSavegamesPath().GetChars());
	if (!FileExists(path.c_str())) { Printf("fua_offer: there is no %s\n", path.c_str()); return; }
	OfferFile(path.c_str());
}

// [rc4l] A browser has no signals to catch a crash with; the page catches one (web/crashreport.js).
void Start(int, char **, void (*terms)(), int (*)(char *, char *))
{
	zx::web::InstallDriver(terms);
	zx::telemetry::SetFileOfferer(OfferFile);
}

void AddArgs(DArgs *args) { zx::web::AppendPageArgs(args); }

bool OwnsFullscreen() { return true; }

void SetFullscreen(bool on) { zx::web::SetPageFullscreen(on); }

bool MouseHeld()
{
	EmscriptenPointerlockChangeEvent lock;
	return emscripten_get_pointerlock_status(&lock) == EMSCRIPTEN_RESULT_SUCCESS && lock.isActive;
}

void ShowFatal(const char *text) { zx::web::Fatal(text); }

bool CanAskForIWad() { return false; }

// [rc4l] The page copies the canvas after the frame (Module.postMainLoop), the one moment it still holds it.
bool CaptureFrameLater(const char *path)
{
	return EM_ASM_INT({
		if (!Module.fuaCaptureFrame) return 0;
		Module.fuaCaptureFrame(UTF8ToString($0));
		return 1;
	}, path) != 0;
}

void PutInClipboard(const char *text)
{
	EM_ASM({ if (Module.fuaClipboard) Module.fuaClipboard.put(UTF8ToString($0)); }, text);
}

std::string GetFromClipboard()
{
	char *const text = (char *)EM_ASM_PTR({ return stringToNewUTF8(Module.fuaClipboard ? Module.fuaClipboard.get() : ''); });
	const std::string copy = text;
	free(text);
	return copy;
}

}} // namespace zx::sdlhost
