// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/acs-keyinput/uipointer.h"

#include <cstdlib>
#include <cstring>

#include "doomtype.h"
#include "c_cvars.h"
#include "c_dispatch.h"
#include "d_event.h"
#include "d_gui.h"
#include "i_system.h"
#include "features/acs-keyinput/computation/uipointer_compute.h"
#include "features/acs-keyinput/keyinput.h"

// [Doruk-Aksoy] How many times as far as the desktop moves it the pointer goes in a script's menu, 0.25 to 4.
CVAR(Float, fua_uicursor_speed, 1.f, CVAR_ARCHIVE | CVAR_GLOBALCONFIG)

EXTERN_CVAR(Bool, use_mouse)

namespace zx { namespace keyinput {

namespace {

PointerTrack g_track;
PointerHold g_hold;
// [Doruk-Aksoy] Where the pointer was as a mode took it.
PointerPoint g_before;
bool g_warned = false;
PointerPoint g_fake;

#ifdef FUA_DIAGNOSTICS
// [Doruk-Aksoy] fua_uipointer's stand-in for the system's pointer, since a test's hidden desktop has none and must not move the user's.
bool g_faked = false;
#else
constexpr bool g_faked = false;
#endif

bool CanPlace()
{
	return g_faked || I_CanPlaceUiPointer();
}

bool GetPointer(PointerPoint *at)
{
	*at = g_fake;
	return g_faked || I_GetUiPointer(&at->x, &at->y);
}

PointerPoint AreaSize()
{
	PointerPoint size;
	I_GetUiPointerArea(&size.x, &size.y);
	return size;
}

// [Doruk-Aksoy] Puts the pointer at `to` and says where it is then, which a screen's edge may keep short of it.
PointerPoint Place(PointerPoint to)
{
	PointerPoint at = to;
	if (g_faked)
		g_fake = to;
	else if (I_PlaceUiPointer(to.x, to.y))
		GetPointer(&at);
	return at;
}

// [Doruk-Aksoy] Moves the pointer on from `at` by what the player's speed adds; whether it moved since the last time.
bool Travel(PointerPoint *at, double speed, bool confined)
{
	PointerPoint to = g_track.Move(*at, speed);
	if (confined)
	{
		const PointerPoint size = AreaSize();
		to = ComputePointerConfined(to, size.x, size.y);
	}
	if (to != *at)
		*at = Place(to);
	return g_track.Placed(*at);
}

void WarnOnce()
{
	if (!g_warned)
		Printf("fua_uicursor_speed: the pointer cannot be moved on this system, so script menus keep the desktop's speed.\n");
	g_warned = true;
}

bool Inside(PointerPoint at)
{
	const PointerPoint size = AreaSize();
	return ComputePointerInside(at, size.x, size.y);
}

} // namespace

bool ScaleUiPointer(int *x, int *y, bool *still)
{
	*still = false;
	if (fua_uicursor_speed == 1.f)
		return false;
	PointerPoint at;
	if (!WantsCursor() || !I_WindowIsActive() || !CanPlace() || !GetPointer(&at) || !Inside(at))
	{
		g_track.Restart();
		return false;
	}
	*still = !Travel(&at, ComputePointerSpeed(fua_uicursor_speed), false);
	// [Doruk-Aksoy] It has left the window, where the desktop moves it, and starts afresh when it comes back.
	if (!Inside(at))
		g_track.Restart();
	*x = at.x;
	*y = at.y;
	return true;
}

void HoldUiPointer(bool canHold)
{
	int session = 0;
	const bool wanted = WantsPointer(&session) && (canHold || g_faked);
	const bool held = g_hold.On();
	const PointerStep step = g_hold.Update(wanted, session);
	if (step == PointerStep::kNone)
		return;
	g_track.Restart();
	if (step == PointerStep::kEnd)
	{
		Place(g_before);
		if (!g_faked)
			I_HoldUiPointer(false);
		return;
	}
	// [Doruk-Aksoy] One mode straight after another gives back the place the first one found.
	if (!held)
		GetPointer(&g_before);
	if (!g_faked)
	{
		I_HoldUiPointer(true);
		I_ConfineUiPointer();
	}
	const PointerPoint size = AreaSize();
	const PointerPoint start = Place(g_hold.Start(size.x, size.y));
	g_track.Move(start, 1.0);
	g_track.Placed(start);
	g_hold.See(start);
}

void PumpUiPointer()
{
	PointerPoint at;
	if (!g_hold.On())
		return;
	if (!g_faked)
		I_ConfineUiPointer();
	if (!GetPointer(&at) || !Travel(&at, ComputePointerSpeed(fua_uicursor_speed), true))
		return;
	g_hold.See(at);
	I_UiPointerToRender(&at.x, &at.y);
	event_t ev = {};
	ev.type = EV_GUI_Event;
	ev.subtype = EV_GUI_MouseMove;
	ev.data1 = at.x;
	ev.data2 = at.y;
	D_PostEvent(&ev);
}

bool UiPointerHeld()
{
	return g_hold.On();
}

void CheckUiPointer()
{
	// [Doruk-Aksoy] Without the mouse a mode's pointer could never move, so a script is told to keep a way of its own.
	SetPointerAllowed(CanPlace() && (use_mouse || g_faked));
	if (g_hold.On())
		return;
	PointerPoint at;
	const bool scales = fua_uicursor_speed != 1.f && WantsCursor() && I_WindowIsActive();
	if (scales && !CanPlace())
		WarnOnce();
	if (!scales || (GetPointer(&at) && !Inside(at)))
		g_track.Restart();
}

}} // namespace zx::keyinput

// [Doruk-Aksoy] The pointer for tests: `fake 0|1` stands in for the system's, `move x y` moves that as a mouse does, and it prints "uipointer held x y width height faked".
DIAG_ONLY_CCMD(fua_uipointer)
{
	using namespace zx::keyinput;
#ifdef FUA_DIAGNOSTICS
	if (argv.argc() == 3 && strcmp(argv[1], "fake") == 0)
	{
		g_faked = atoi(argv[2]) != 0;
	}
	else if (argv.argc() == 4 && strcmp(argv[1], "move") == 0)
	{
		g_fake.x += atoi(argv[2]);
		g_fake.y += atoi(argv[3]);
	}
#endif
	PointerPoint at;
	GetPointer(&at);
	const PointerPoint size = AreaSize();
	Printf("uipointer %d %d %d %d %d %d\n", g_hold.On() ? 1 : 0, at.x, at.y, size.x, size.y, g_faked ? 1 : 0);
}
