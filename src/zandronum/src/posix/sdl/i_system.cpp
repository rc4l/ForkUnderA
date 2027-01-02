//-----------------------------------------------------------------------------
//
// Copyright 1999-2016 Marisa Heit
// Copyright 2011-2020 Christoph Oelckers
// Copyright 2012-2024 Zandronum Development Team
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see http://www.gnu.org/licenses/
//
//-----------------------------------------------------------------------------
// DESCRIPTION:
//
//-----------------------------------------------------------------------------


#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <fnmatch.h>
#include <unistd.h>

// [EP] Compiling hack for OSX, purge this after code upgrade.
#ifdef __APPLE__
#include <CoreFoundation/CoreFoundation.h>
#endif

#include <stdarg.h>
#include <sys/types.h>
#include <sys/time.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <signal.h>
#include <errno.h>
#include <atomic>
#ifndef NO_GTK
#include <gtk/gtk.h>
#include <gdk/gdkkeysyms.h>
#endif

#include "networkheaders.h"

#include "doomerrors.h"
#include <math.h>

#include "SDL.h"
#include "doomtype.h"
#include "doomstat.h"
#include "features/crashreport/zx_crashreport.h" // [rc4l] report graceful fatals to GlitchTip
#include "features/fatallog/fatallog.h"
#include "features/acs-keyinput/uicursor.h"   // [Doruk-Aksoy] a script UI mode's pointer
#include "features/config-import/zx_configimport.h"	// [Doruk-Aksoy] another port's settings, offered on a first launch
#include "features/iwad-startup/computation/iwadstartup_compute.h"	// [Doruk-Aksoy] kIwadPickRescan
#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include "version.h"
#include "doomdef.h"
#include "cmdlib.h"
#include "m_argv.h"
#include "m_misc.h"
#include "i_video.h"
#include "i_sound.h"
#include "i_music.h"
#include "x86.h"

#include "d_main.h"
#include "d_net.h"
#include "g_game.h"
#include "i_system.h"
#include "i_tictime.h"	// [Kaori-Chani] the shared monotonic tic time base
#include "features/updater/computation/openurl_compute.h" // [rc4l] scheme allowlist for I_OpenURL
#include "c_dispatch.h"
#include "c_console.h"
#include "templates.h"
#include "v_palette.h"
#include "textures.h"
#include "bitmap.h"

#include "stats.h"
#include "hardware.h"
#include "gameconfigfile.h"

#include "m_fixed.h"
#include "g_level.h"

#include "cl_demo.h"
#include "cl_main.h"
#include "v_text.h"
#include "sdlhost.h"   // [rc4l] ShowFatal, CanAskForIWad

EXTERN_CVAR (String, language)

extern "C"
{
	double		SecondsPerCycle = 1e-8;
	double		CyclesPerSecond = 1e8;
}

#ifndef NO_GTK
extern bool GtkAvailable;
#elif defined(__APPLE__)
int I_PickIWad_Cocoa (WadStuff *wads, int numwads, bool showwin, int defaultiwad);
#endif
DWORD LanguageIDs[4];
	
int (*I_GetTime) (bool saveMS);
int (*I_WaitForTic) (int);
void (*I_FreezeTime) (bool frozen);

void I_Tactile (int /*on*/, int /*off*/, int /*total*/)
{
	// [rc4l] uzdoom@d941203ab: unused, and assigning the parameters to silence that was itself
	// the warning.
}

ticcmd_t emptycmd;
ticcmd_t *I_BaseTiccmd(void)
{
    return &emptycmd;
}

void I_BeginRead(void)
{
}

void I_EndRead(void)
{
}


// [Kaori-Chani] Tics come from the shared monotonic counter, and the spans are kept as raw
// counts so that no tic boundary is lost to millisecond rounding.
// [MGOOOOOO] Every count below is the tic clock's (TIC_GetClockCounter), so i_timescale runs the tics; only I_FPSTime keeps real time.
static tictime_raw_t RawBase;
static tictime_raw_t RawFreezeStart;
static tictime_raw_t TicStartRaw;
static tictime_raw_t TicNextRaw;
static uint32 TicNextMS;
// [Kaori-Chani] Plain again: the alarm handler that made this atomic is gone with the
// signal timer, and only the game thread freezes time.
static int TicFrozen;

void I_SelectTimer();

// [Kaori-Chani] Seeded on its first read, since I_MSTime can run before I_SelectTimer, so every
// reader takes the base first rather than let one expression read the counter before the seed.
static tictime_raw_t I_RawBase()
{
	if (RawBase == 0)
		RawBase = TIC_GetClockCounter();
	return RawBase;
}

// [RH] Returns time in milliseconds
unsigned int I_MSTime (void)
{
	// [Kaori-Chani] The same monotonic counter the tics come from, so the two cannot
	// disagree, and no NTP step or 49.7-day wrap moves it.
	const tictime_raw_t base = I_RawBase();
	return (unsigned int)TIC_ScaleRaw(TIC_GetClockCounter() - base, 1000);
}

// Exactly the same thing, but based does no modification to the time.
unsigned int I_FPSTime()
{
	return (unsigned int)TIC_ScaleRaw(TIC_GetRawCounter(), 1000);
}

//
// I_GetTime
// returns time in 1/35th second tics
//
int I_GetTimeSelect (bool saveMS)
{
	I_SelectTimer();
	return I_GetTime (saveMS);
}

int I_GetTimePolled (bool saveMS)
{
	if (TicFrozen != 0)
	{
		return TicFrozen;
	}

	const tictime_raw_t base = I_RawBase();
	const tictime_raw_t now = TIC_GetClockCounter();
	// [Kaori-Chani] One exact division across the whole span, so the tic count cannot
	// drift however long the process has been up.
	const tictime_raw_t curtic = TIC_ScaleRaw(now - base, TICRATE);

	if (saveMS)
	{
		TicStartRaw = base + TIC_TicsToRaw(curtic);
		TicNextRaw = base + TIC_TicsToRaw(curtic + 1);
		TicNextMS = (uint32)TIC_ScaleRaw(TicNextRaw - base, 1000);
	}
	return static_cast<int>(curtic);
}

int I_WaitForTicPolled (int prevtic)
{
	int time;

	assert (TicFrozen == 0);
	while ((time = I_GetTimePolled(false)) <= prevtic)
	{
		// [Kaori-Chani] Wait for the next tic's own boundary instead of spinning up to it.
		TIC_SleepUntilClock(I_RawBase() + TIC_TicsToRaw((tictime_raw_t)prevtic + 1));
	}

	return time;
}

void I_FreezeTimeSelect (bool frozen)
{
	I_SelectTimer();
	return I_FreezeTime (frozen);
}

void I_FreezeTimePolled (bool frozen)
{
	if (frozen)
	{
		assert(TicFrozen == 0);
		TicFrozen = I_GetTimePolled(false);
		RawFreezeStart = TIC_GetClockCounter();
	}
	else
	{
		assert(TicFrozen != 0);
		// [Kaori-Chani] Shift the base by the frozen span exactly, where the millisecond
		// form lost part of a tic on every freeze.
		RawBase = I_RawBase() + (TIC_GetClockCounter() - RawFreezeStart);
		TicFrozen = 0;
	}
}

int I_WaitForTicSelect (int prevtic)
{
	I_SelectTimer();
	return I_WaitForTic (prevtic);
}

//
// I_SelectTimer
// Sets up the polled timer on the shared monotonic time base.
//
void I_SelectTimer()
{
	// [Kaori-Chani] Nothing left to select between: the signal timer is gone, and the
	// polled one no longer burns a core.
	TIC_Init();
	(void)I_RawBase();
	I_GetTime = I_GetTimePolled;
	I_FreezeTime = I_FreezeTimePolled;
	I_WaitForTic = I_WaitForTicPolled;
}

// Returns the fractional amount of a tic passed since the most recent tic
fixed_t I_GetTimeFrac (uint32 *ms)
{
	const tictime_raw_t now = TIC_GetClockCounter();
	if (ms) *ms = TicNextMS;
	if (TicNextRaw <= TicStartRaw)
	{
		return FRACUNIT;
	}
	// [Kaori-Chani] FRACUNIT is a 48.16 value here, so the scale takes its raw 65536.
	const tictime_raw_t mul = (tictime_raw_t)FRACUNIT.Raw() * TICRATE;
	const tictime_raw_t frac = TIC_ScaleRaw(now - TicStartRaw, mul);
	return clamp<fixed_t>(fixed_t::FromRaw((int64_t)frac), 0, FRACUNIT);
}

void I_WaitVBL (int count)
{
    // I_WaitVBL is never used to actually synchronize to the
    // vertical blank. Instead, it's used for delay purposes.
    usleep (1000000 * count / 70);
}

//
// SetLanguageIDs
//
void SetLanguageIDs ()
{
	// [rc4l] uzdoom@0e3bee6f3, as corrected by uzdoom@d941203ab: this was an empty stub, so the
	// `language` CVAR did nothing at all on the SDL targets -- it only ever worked on Windows.
	// The fourth MAKE_ID argument is '\0', not '0': the character zero is 0x30, which would put a
	// stray byte in every language id. That was the bug d941203ab came back for.
	size_t langlen = strlen(language);

	DWORD lang = (langlen < 2 || langlen > 3) ?
		MAKE_ID('e','n','u','\0') :
		MAKE_ID(language[0],language[1],language[2],'\0');

	LanguageIDs[3] = LanguageIDs[2] = LanguageIDs[1] = LanguageIDs[0] = lang;
}

//
// I_Init
//
void I_Init (void)
{
	CheckCPUID (&CPU);
	DumpCPUInfo (&CPU);

	I_GetTime = I_GetTimeSelect;
	I_WaitForTic = I_WaitForTicSelect;
	I_FreezeTime = I_FreezeTimeSelect;
	atterm (I_ShutdownSound);
    I_InitSound ();
}

//
// I_Quit
//
static int has_exited;

void I_Quit (void)
{
	has_exited = 1;		/* Prevent infinitely recursive exits -- killough */

	if (demorecording)
		G_CheckDemoStatus();
	// [BC] Support for client-side demos.
	if ( CLIENTDEMO_IsRecording( ))
		CLIENTDEMO_FinishRecording( );

	// [rc4l] uzdoom@b6bbdf619: deinit the console HERE rather than via atterm, so anything Printf'd
	// during the rest of shutdown still reaches a live console.
	C_DeinitConsole();
}


//
// I_Error
//
extern FILE *Logfile;
bool gameisdead;

#ifdef __APPLE__
void Mac_I_FatalError(const char* errortext);
#endif

void STACK_ARGS I_FatalError (const char *error, ...)
{
    static bool alreadyThrown = false;
    gameisdead = true;

    if (!alreadyThrown)		// ignore all but the first message -- killough
    {
		alreadyThrown = true;
		char errortext[MAX_ERRORTEXT];
		int index;
		va_list argptr;
		va_start (argptr, error);
		index = vsnprintf (errortext, MAX_ERRORTEXT, error, argptr);
		va_end (argptr);

		// [rc4l] A fatal error is a graceful exit(), not a signal, so sentry's crash handler never
		// sees it. Report it here (before any blocking dialog) so bad-WAD / script-error fatals reach
		// GlitchTip/GitHub instead of vanishing. No-op if reporting is off.
		ZX_CrashReportFatal(errortext);
		// [Doruk-Aksoy] To stderr, the log and the bridge's log, before any dialog shows it.
		ZX_FatalLog(errortext);

#ifdef __APPLE__
		Mac_I_FatalError(errortext);
#endif // __APPLE__
		// [rc4l] A page has no stderr to look at, so its loop stops and the message shows on it.
		zx::sdlhost::ShowFatal(errortext);

		// [BB] Tell the server we're leaving the game.
		if ( NETWORK_GetState( ) == NETSTATE_CLIENT )
			CLIENT_QuitNetworkGame( NULL );

//		throw CFatalError (errortext);
		exit (-1);
    }

    if (!has_exited)	// If it hasn't exited yet, exit now -- killough
    {
		has_exited = 1;	// Prevent infinitely recursive exits -- killough
		exit(-1);
    }
}

void STACK_ARGS I_Error (const char *error, ...)
{
	va_list argptr;
	char errortext[MAX_ERRORTEXT];

	va_start (argptr, error);
	vsprintf (errortext, error, argptr);
	va_end (argptr);

	throw CRecoverableError (errortext);
}

void I_SetIWADInfo ()
{
}

void I_PrintStr (const char *cp)
{
	// Strip out any color escape sequences before writing to the log file
	char * copy = new char[strlen(cp)+1];
	const char * srcp = cp;
	char * dstp = copy;

	while (*srcp != 0)
	{
		if (*srcp!=0x1c && *srcp!=0x1d && *srcp!=0x1e && *srcp!=0x1f)
		{
			*dstp++=*srcp++;
		}
		else
		{
			if (srcp[1]!=0) srcp+=2;
			else break;
		}
	}
	*dstp=0;

	fputs (copy, stdout);
	delete [] copy;
	fflush (stdout);
}

// [Doruk-Aksoy] features/config-import: imports the offered ini at `index` and asks for the IWAD again, which the imported folders may add to.
static int ImportThenRescan (size_t index)
{
	std::string note;
	const std::string path = zx::configimport::StartupInis()[index].path;
	if (!zx::configimport::ImportAtStartup (path, false, note))
		fprintf (stderr, "%s\n", note.c_str());
	return zx::kIwadPickRescan;
}

#ifndef NO_GTK
// GtkTreeViews eats return keys. I want this to be like a Windows listbox
// where pressing Return can still activate the default button.
gint AllowDefault(GtkWidget *widget, GdkEventKey *event, gpointer func_data)
{
	if (event->type == GDK_KEY_PRESS && event->keyval == GDK_Return)
	{
		gtk_window_activate_default (GTK_WINDOW(func_data));
	}
	return FALSE;
}

// Double-clicking an entry in the list is the same as pressing OK.
gint DoubleClickChecker(GtkWidget *widget, GdkEventButton *event, gpointer func_data)
{
	if (event->type == GDK_2BUTTON_PRESS)
	{
		*(int *)func_data = 1;
		gtk_main_quit();
	}
	return FALSE;
}

// When the user presses escape, that should be the same as canceling the dialog.
gint CheckEscape (GtkWidget *widget, GdkEventKey *event, gpointer func_data)
{
	if (event->type == GDK_KEY_PRESS && event->keyval == GDK_Escape)
	{
		gtk_main_quit();
	}
	return FALSE;
}

void ClickedOK(GtkButton *button, gpointer func_data)
{
	*(int *)func_data = 1;
	gtk_main_quit();
}

// [Doruk-Aksoy] The import row's button, which closes the dialog as its own kind of answer.
void ClickedImport(GtkButton *button, gpointer func_data)
{
	*(int *)func_data = 2;
	gtk_main_quit();
}

EXTERN_CVAR (Bool, queryiwad);

int I_PickIWad_Gtk (WadStuff *wads, int numwads, bool showwin, int defaultiwad)
{
	GtkWidget *window;
	GtkWidget *vbox;
	GtkWidget *hbox;
	GtkWidget *bbox;
	GtkWidget *widget;
	GtkWidget *tree;
	GtkWidget *check;
	GtkListStore *store;
	GtkCellRenderer *renderer;
	GtkTreeViewColumn *column;
	GtkTreeSelection *selection;
	GtkTreeIter iter, defiter;
	int close_style = 0;
	int i;
	char caption[100];

	// Create the dialog window.
	window = gtk_window_new (GTK_WINDOW_TOPLEVEL);
	mysnprintf(caption, countof(caption), GAMESIG " %s: Select an IWAD to use", GetVersionString());
	gtk_window_set_title (GTK_WINDOW(window), caption);
	gtk_window_set_position (GTK_WINDOW(window), GTK_WIN_POS_CENTER);
	gtk_container_set_border_width (GTK_CONTAINER(window), 10);
	g_signal_connect (window, "delete_event", G_CALLBACK(gtk_main_quit), NULL);
	g_signal_connect (window, "key_press_event", G_CALLBACK(CheckEscape), NULL);

	// Create the vbox container.
	vbox = gtk_vbox_new (FALSE, 10);
	gtk_container_add (GTK_CONTAINER(window), vbox);

	// Create the top label.
	widget = gtk_label_new ("ZDoom found more than one IWAD\nSelect from the list below to determine which one to use:");
	gtk_box_pack_start (GTK_BOX(vbox), widget, false, false, 0);
	gtk_misc_set_alignment (GTK_MISC(widget), 0, 0);

	// Create a list store with all the found IWADs.
	store = gtk_list_store_new (3, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_INT);
	for (i = 0; i < numwads; ++i)
	{
		const char *filepart = strrchr (wads[i].Path, '/');
		if (filepart == NULL)
			filepart = wads[i].Path;
		else
			filepart++;
		gtk_list_store_append (store, &iter);
		gtk_list_store_set (store, &iter,
			0, filepart,
			1, wads[i].Name.GetChars(),
			2, i,
			-1);
		if (i == defaultiwad)
		{
			defiter = iter;
		}
	}

	// Create the tree view control to show the list.
	tree = gtk_tree_view_new_with_model (GTK_TREE_MODEL(store));
	renderer = gtk_cell_renderer_text_new ();
	column = gtk_tree_view_column_new_with_attributes ("IWAD", renderer, "text", 0, NULL);
	gtk_tree_view_append_column (GTK_TREE_VIEW(tree), column);
	renderer = gtk_cell_renderer_text_new ();
	column = gtk_tree_view_column_new_with_attributes ("Game", renderer, "text", 1, NULL);
	gtk_tree_view_append_column (GTK_TREE_VIEW(tree), column);
	gtk_box_pack_start (GTK_BOX(vbox), GTK_WIDGET(tree), true, true, 0);
	g_signal_connect(G_OBJECT(tree), "button_press_event", G_CALLBACK(DoubleClickChecker), &close_style);
	g_signal_connect(G_OBJECT(tree), "key_press_event", G_CALLBACK(AllowDefault), window);

	// Select the default IWAD.
	selection = gtk_tree_view_get_selection (GTK_TREE_VIEW(tree));
	gtk_tree_selection_select_iter (selection, &defiter);

	// [Doruk-Aksoy] On a first launch, another port's settings to import.
	const std::vector<zx::configimport::FoundIni> &inis = zx::configimport::StartupInis();
	GtkWidget *importlist = NULL;
	if (!inis.empty())
	{
		hbox = gtk_hbox_new (FALSE, 10);
		gtk_box_pack_start (GTK_BOX(vbox), hbox, false, false, 0);
		gtk_box_pack_start (GTK_BOX(hbox), gtk_label_new ("Import settings from:"), false, false, 0);
		importlist = gtk_combo_box_new_text ();
		for (const zx::configimport::FoundIni &ini : inis)
			gtk_combo_box_append_text (GTK_COMBO_BOX(importlist), zx::configimport::ComputeIniLabel (ini, 46).c_str());
		gtk_combo_box_set_active (GTK_COMBO_BOX(importlist), 0);
		gtk_box_pack_start (GTK_BOX(hbox), importlist, true, true, 0);
		widget = gtk_button_new_with_label ("Import");
		gtk_box_pack_start (GTK_BOX(hbox), widget, false, false, 0);
		g_signal_connect (widget, "clicked", G_CALLBACK(ClickedImport), &close_style);
	}

	// Create the hbox for the bottom row.
	hbox = gtk_hbox_new (FALSE, 0);
	gtk_box_pack_end (GTK_BOX(vbox), hbox, false, false, 0);

	// Create the "Don't ask" checkbox.
	check = gtk_check_button_new_with_label ("Don't ask me this again");
	gtk_box_pack_start (GTK_BOX(hbox), check, false, false, 0);
	gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON(check), !showwin);

	// Create the OK/Cancel button box.
	bbox = gtk_hbutton_box_new ();
	gtk_button_box_set_layout (GTK_BUTTON_BOX(bbox), GTK_BUTTONBOX_END);
	gtk_box_set_spacing (GTK_BOX(bbox), 10);
	gtk_box_pack_end (GTK_BOX(hbox), bbox, false, false, 0);

	// Create the OK button.
	widget = gtk_button_new_from_stock (GTK_STOCK_OK);
	gtk_box_pack_start (GTK_BOX(bbox), widget, false, false, 0);
	GTK_WIDGET_SET_FLAGS (widget, GTK_CAN_DEFAULT);
	gtk_widget_grab_default (widget);
	g_signal_connect (widget, "clicked", G_CALLBACK(ClickedOK), &close_style);
	g_signal_connect (widget, "activate", G_CALLBACK(ClickedOK), &close_style);

	// Create the cancel button.
	widget = gtk_button_new_from_stock (GTK_STOCK_CANCEL);
	gtk_box_pack_start (GTK_BOX(bbox), widget, false, false, 0);
	g_signal_connect (widget, "clicked", G_CALLBACK(gtk_main_quit), &window);

	// Finally we can show everything.
	gtk_widget_show_all (window);

	gtk_main ();

	const int importpick = (close_style == 2) ? gtk_combo_box_get_active (GTK_COMBO_BOX(importlist)) : -1;
	if (close_style == 1)
	{
		GtkTreeModel *model;
		GValue value = { 0, { {0} } };
		
		// Find out which IWAD was selected.
		gtk_tree_selection_get_selected (selection, &model, &iter);
		gtk_tree_model_get_value (GTK_TREE_MODEL(model), &iter, 2, &value);
		i = g_value_get_int (&value);
		g_value_unset (&value);
		
		// Set state of queryiwad based on the checkbox.
		queryiwad = !gtk_toggle_button_get_active (GTK_TOGGLE_BUTTON(check));
	}
	else
	{
		i = -1;
	}
	
	if (GTK_IS_WINDOW(window))
	{
		gtk_widget_destroy (window);
		// If we don't do this, then the X window might not actually disappear.
		while (g_main_context_iteration (NULL, FALSE)) {}
	}

	if (importpick >= 0)
		return ImportThenRescan (importpick);
	return i;
}
#endif

int I_PickIWad (WadStuff *wads, int numwads, bool showwin, int defaultiwad)
{
	int i;

	// [rc4l] A page has no dialog to ask with; it names the IWAD (-iwad) when the player picked one.
	if (!zx::sdlhost::CanAskForIWad()) showwin = false;
	if (!showwin)
	{
		return defaultiwad;
	}

	// [Doruk-Aksoy] The inis to import follow the IWADs in the lists that take only a number.
	const std::vector<zx::configimport::FoundIni> &inis = zx::configimport::StartupInis();
#if !defined(__APPLE__)
	const char *str;
	if((str=getenv("KDE_FULL_SESSION")) && strcmp(str, "true") == 0)
	{
		FString cmd("kdialog --title \"" GAMESIG " ");
		cmd << GetVersionString() << ": Select an IWAD to use\""
		            " --menu \"ZDoom found more than one IWAD\n"
		            "Select from the list below to determine which one to use:\"";

		for(i = 0; i < numwads; ++i)
		{
			const char *filepart = strrchr(wads[i].Path, '/');
			if(filepart == NULL)
				filepart = wads[i].Path;
			else
				filepart++;
			// Menu entries are specified in "tag" "item" pairs, where when a
			// particular item is selected (and the Okay button clicked), its
			// corresponding tag is printed to stdout for identification.
			cmd.AppendFormat(" \"%d\" \"%s (%s)\"", i, wads[i].Name.GetChars(), filepart);
		}

		for(size_t ini = 0; ini < inis.size(); ++ini)
			cmd.AppendFormat(" \"%d\" \"Import settings from %s\"", numwads + (int)ini, inis[ini].port.c_str());

		if(defaultiwad >= 0 && defaultiwad < numwads)
		{
			const char *filepart = strrchr(wads[defaultiwad].Path, '/');
			if(filepart == NULL)
				filepart = wads[defaultiwad].Path;
			else
				filepart++;
			cmd.AppendFormat(" --default \"%s (%s)\"", wads[defaultiwad].Name.GetChars(), filepart);
		}

		FILE *f = popen(cmd, "r");
		if(f != NULL)
		{
			char gotstr[16];

			if(fgets(gotstr, sizeof(gotstr), f) == NULL ||
			   sscanf(gotstr, "%d", &i) != 1)
				i = -1;

			// Exit status = 1 means the selection was canceled (either by
			// Cancel/Esc or the X button), not that there was an error running
			// the program. In that case, nothing was printed so fgets will
			// have failed. Other values can indicate an error running the app,
			// so fall back to whatever else can be used.
			int status = pclose(f);
			if(WIFEXITED(status) && (WEXITSTATUS(status) == 0 || WEXITSTATUS(status) == 1))
				return i >= numwads && i - numwads < (int)inis.size() ? ImportThenRescan(i - numwads) : i;
		}
	}
#endif
#ifndef NO_GTK
	if (GtkAvailable)
	{
		return I_PickIWad_Gtk (wads, numwads, showwin, defaultiwad);
	}
#elif defined(__APPLE__)
	return I_PickIWad_Cocoa (wads, numwads, showwin, defaultiwad);
#endif
	
	// [Doruk-Aksoy] With one IWAD only the import is asked about, which a launch with no terminal cannot answer.
	if (numwads == 1 && !isatty (STDIN_FILENO))
		return defaultiwad;
	printf ("Please select a game wad (or 0 to exit):\n");
	for (i = 0; i < numwads; ++i)
	{
		const char *filepart = strrchr (wads[i].Path, '/');
		if (filepart == NULL)
			filepart = wads[i].Path;
		else
			filepart++;
		printf ("%d. %s (%s)\n", i+1, wads[i].Name.GetChars(), filepart);
	}
	for (size_t ini = 0; ini < inis.size(); ++ini)
		printf ("%d. Import settings from %s (%s)\n", numwads + (int)ini + 1, inis[ini].port.c_str(), inis[ini].path.c_str());
	printf ("Which one? ");
	if (scanf ("%d", &i) != 1 || i > numwads + (int)inis.size())
		return -1;
	if (i > numwads)
		return ImportThenRescan (i - numwads - 1);
	return i-1;
}

bool I_WriteIniFailed ()
{
	printf ("The config file %s could not be saved:\n%s\n", GameConfig->GetPathName(), strerror(errno));
	return false;
	// return true to retry
}

// [rc4l] Per thread, since the wad library's and wad download's workers search folders while the main thread does.
static thread_local const char *pattern;

// [BB] Added FreeBSD checks
#if ( defined(__APPLE__) && MAC_OS_X_VERSION_MAX_ALLOWED < 1080 ) || ( defined ( __FreeBSD__ ) && ( __FreeBSD__ < 8 ) )
static int matchfile (struct dirent *ent)
#else
static int matchfile (const struct dirent *ent)
#endif
{
    return fnmatch (pattern, ent->d_name, FNM_NOESCAPE) == 0;
}

void *I_FindFirst (const char *filespec, findstate_t *fileinfo)
{
	FString dir;
	
	const char *slash = strrchr (filespec, '/');
	if (slash)
	{
		pattern = slash+1;
		dir = FString(filespec, slash-filespec+1);
	}
	else
	{
		pattern = filespec;
		dir = ".";
	}

    fileinfo->current = 0;
    fileinfo->count = scandir (dir.GetChars(), &fileinfo->namelist,
							   matchfile, alphasort);
    if (fileinfo->count > 0)
    {
		return fileinfo;
    }
    return (void*)-1;
}

int I_FindNext (void *handle, findstate_t *fileinfo)
{
    findstate_t *state = (findstate_t *)handle;
    if (state->current < fileinfo->count)
    {
	    return ++state->current < fileinfo->count ? 0 : -1;
	}
	return -1;
}

int I_FindClose (void *handle)
{
	findstate_t *state = (findstate_t *)handle;
	if (handle != (void*)-1 && state->count > 0)
	{
		for(int i = 0;i < state->count;++i)
			free (state->namelist[i]);
		state->count = 0;
		free (state->namelist);
		state->namelist = NULL;
	}
	return 0;
}

int I_FindAttr (findstate_t *fileinfo)
{
	dirent *ent = fileinfo->namelist[fileinfo->current];
	struct stat buf;

	if (stat(ent->d_name, &buf) == 0)
	{
		return S_ISDIR(buf.st_mode) ? FA_DIREC : 0;
	}
	return 0;
}

// Clipboard support comes from GTK+, or from the SDL layer's host without it
// TODO: GTK+ uses UTF-8. We don't, so some conversions would be appropriate.
void I_PutInClipboard (const char *str)
{
#ifndef NO_GTK
	if (GtkAvailable)
	{
		GtkClipboard *clipboard = gtk_clipboard_get(GDK_SELECTION_CLIPBOARD);
		if (clipboard != NULL)
		{
			gtk_clipboard_set_text(clipboard, str, -1);
		}
		/* Should I? I don't know. It's not actually a selection.
		clipboard = gtk_clipboard_get(GDK_SELECTION_PRIMARY);
		if (clipboard != NULL)
		{
			gtk_clipboard_set_text(clipboard, str, -1);
		}
		*/
	}
#else
	zx::sdlhost::PutInClipboard(str);
#endif
}

FString I_GetFromClipboard (bool use_primary_selection)
{
#ifndef NO_GTK
	if (GtkAvailable)
	{
		GtkClipboard *clipboard = gtk_clipboard_get(use_primary_selection ?
			GDK_SELECTION_PRIMARY : GDK_SELECTION_CLIPBOARD);
		if (clipboard != NULL)
		{
			gchar *text = gtk_clipboard_wait_for_text(clipboard);
			if (text != NULL)
			{
				FString copy(text);
				g_free(text);
				return copy;
			}
		}
	}
#else
	// [rc4l] Only GTK reads what is merely selected.
	if (!use_primary_selection) return zx::sdlhost::GetFromClipboard().c_str();
#endif
	return "";
}

// Return a random seed, preferably one with lots of entropy.
unsigned int I_MakeRNGSeed()
{
	unsigned int seed;
	int file;

	// Try reading from /dev/urandom first, then /dev/random, then
	// if all else fails, use a crappy seed from time().
	seed = time(NULL);
	file = open("/dev/urandom", O_RDONLY);
	if (file < 0)
	{
		file = open("/dev/random", O_RDONLY);
	}
	if (file >= 0)
	{
		read(file, &seed, sizeof(seed));
		close(file);
	}
	return seed;
}

// [rc4l] SDL2 has native color cursors (SDL_CreateColorCursor), which replaces both the old
// software-blitted cursor surface (whose blit consumer died with sdlvideo.cpp) and the
// USE_XCURSOR hack that fished the XDisplay out of SDL 1.2's private structs. The globals stay
// because i_input.cpp links them: cursorSurface remains NULL so its "custom cursor active" check
// resolves to showing the (now native) cursor, and cursorBlit is only positional bookkeeping.
SDL_Surface *cursorSurface = NULL;
SDL_Rect cursorBlit = {0, 0, 32, 32};
static SDL_Cursor *NativeCursor;

bool I_SetCursor(FTexture *cursorpic)
{
	if (cursorpic != NULL && cursorpic->UseType != FTexture::TEX_Null)
	{
		// Must be no larger than 32x32.
		if (cursorpic->GetWidth() > 32 || cursorpic->GetHeight() > 32)
		{
			return false;
		}

		// Render the texture into a 32x32 BGRA buffer and hand it to SDL, which copies it.
		BYTE buffer[32*32*4];
		memset(buffer, 0, 32*32*4);
		FBitmap bmp(buffer, 32*4, 32, 32);
		cursorpic->CopyTrueColorPixels(&bmp, 0, 0);
		SDL_Surface *surf = SDL_CreateRGBSurfaceFrom(buffer, 32, 32, 32, 32*4,
			MAKEARGB(0,255,0,0), MAKEARGB(0,0,255,0), MAKEARGB(0,0,0,255), MAKEARGB(255,0,0,0));
		if (surf == NULL)
		{
			return false;
		}
		SDL_Cursor *cursor = SDL_CreateColorCursor(surf, 0, 0);
		SDL_FreeSurface(surf);
		if (cursor == NULL)
		{
			return false;
		}
		SDL_SetCursor(cursor);
		SDL_ShowCursor(1);
		if (NativeCursor != NULL)
		{
			SDL_FreeCursor(NativeCursor);
		}
		NativeCursor = cursor;
	}
	else
	{
		SDL_SetCursor(SDL_GetDefaultCursor());
		SDL_ShowCursor(1);
		if (NativeCursor != NULL)
		{
			SDL_FreeCursor(NativeCursor);
			NativeCursor = NULL;
		}
	}
	return true;
}

// [Doruk-Aksoy] features/acs-keyinput: a script UI mode's pointer, an SDL colour cursor of any size up to the cap.
void *I_CreateUiCursor(const uint8_t *bgra, int width, int height, int hotX, int hotY)
{
	SDL_Surface *surf = SDL_CreateRGBSurfaceFrom(const_cast<uint8_t *>(bgra), width, height, 32, width*4,
		MAKEARGB(0,255,0,0), MAKEARGB(0,0,255,0), MAKEARGB(0,0,0,255), MAKEARGB(255,0,0,0));
	if (surf == NULL)
	{
		return NULL;
	}
	SDL_Cursor *cursor = SDL_CreateColorCursor(surf, hotX, hotY);
	SDL_FreeSurface(surf);
	return cursor;
}

void I_DestroyUiCursor(void *cursor)
{
	if (cursor != NULL)
	{
		SDL_FreeCursor(static_cast<SDL_Cursor *>(cursor));
	}
}

void I_ShowUiCursor(void *cursor)
{
	SDL_SetCursor(cursor != NULL ? static_cast<SDL_Cursor *>(cursor) : NativeCursor != NULL ? NativeCursor : SDL_GetDefaultCursor());
}

// [rc4l] Open a URL in the user's browser. The scheme allowlist is re-checked here (defense in depth
// behind the confirmation dialog): only http/https, so a mod that reaches this can't turn it into a
// file:// opener or a smuggled shell command. On macOS we defer to NSWorkspace (Mac_I_OpenURL in
// i_system_cocoa.mm); on Linux we launch xdg-open via a detached double-fork with an argv exec (never
// a shell) so the URL can't be reinterpreted and no zombie is left behind.
#ifdef __APPLE__
void Mac_I_OpenURL(const char* url);
#else
#include <sys/wait.h>
#endif

void I_OpenURL (const char *url)
{
	if (!zx::IsOpenableURL(url))
	{
		Printf("I_OpenURL: refusing to open %s (only http/https URLs are allowed)\n",
			url != NULL ? url : "(null)");
		return;
	}
#ifdef __APPLE__
	Mac_I_OpenURL(url);
#else
	// Detach so the browser outlives us and leaves no zombie: fork a middle child that we reap
	// immediately; it setsid()s and forks the grandchild that execs xdg-open (reparented to init).
	pid_t mid = fork();
	if (mid == 0)
	{
		setsid();
		if (fork() == 0)
		{
			execlp("xdg-open", "xdg-open", url, (char *)NULL);
			_exit(127); // exec failed
		}
		_exit(0);
	}
	else if (mid > 0)
	{
		int status;
		waitpid(mid, &status, 0);
	}
#endif
}

// [rc4l] Whether the window has focus, which is when SDL gives it the keyboard, a browser page's included since its focus and blur events move it.
bool I_WindowIsActive ()
{
	return SDL_GetKeyboardFocus () != NULL;
}

// [rc4l] Nothing here drops the process priority, so the background-render switch leaves it alone.
void I_UpdateBackgroundPriority ()
{
}
