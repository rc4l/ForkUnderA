//-----------------------------------------------------------------------------
//
// Copyright 1993-1996 id Software
// Copyright 1999-2016 Marisa Heit
// Copyright 2002-2016 Christoph Oelckers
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
//		System specific interface stuff.
//
//-----------------------------------------------------------------------------


#ifndef __D_MAIN__
#define __D_MAIN__

#include "doomtype.h"
#include "gametype.h"
#include <string>
#include <vector>

struct event_t;

//
// D_DoomMain()
// Not a globally visible function, just included for source reference,
// calls all startup code, parses command line options.
// If not overrided by user input, calls N_AdvanceDemo.
//

struct CRestartException
{
	char dummy;
};

// [rc4l] Ask for a restart from ANY context, instead of throwing CRestartException on the spot.
//
// The throw has to unwind to D_DoomMain's catch, and on the Cocoa backend the whole engine runs
// inside applicationDidFinishLaunching -- so a console command dispatched from the event pump has
// Objective-C frames between it and that catch. A C++ exception cannot cross those: it reaches
// objc_exception_rethrow and the process aborts, after call_terms() has already torn the sound
// renderer down on the way past. wad_reload therefore killed the engine on macOS every time.
//
// Deferring means the throw happens at the top of D_DoomLoop instead, which is a plain C++ frame
// directly inside D_DoomMain's try, with nothing of AppKit's in between.
void D_RequestRestart();

void D_DoomMain (void);

// [rc4l] One pass of the main loop, which D_DoomLoop repeats and a browser calls once an animation frame.
void D_RunFrame ();

class CRecoverableError;
// [rc4l] Print a recoverable error and clean up after it, as the loop does.
void D_RecoverFromError (CRecoverableError &error);

// [rc4l] One tic of a running wipe once one is due, with the console and menu drawn over it; true once it has ended.
bool D_WipeStep ();
// [rc4l] Whether a wipe is running, which a stepped loop advances in place of a frame until it ends.
bool D_WipeRunning ();


void D_Display ();
void D_PrepareDisplay (bool input);
void D_DisplayBesideTic ();
void D_RunHandoffWork ();   // [rc4l] features/handoff: the loop's work that needs no tic in flight   // [rc4l] features/handoff: a frame from the copy and the recorded HUD, taking no input   // [rc4l] features/handoff: what a frame needs of the game, done between tics, input the frame's too


//
// BASE LEVEL
//
void D_PageTicker (void);
void D_PageDrawer (void);
void D_AdvanceDemo (void);
void D_StartTitle (void);
bool D_AddFile (TArray<FString> &wadfiles, const char *file, bool check = true, int position = -1);


// [RH] Set this to something to draw an icon during the next screen refresh.
extern const char *D_DrawIcon;


struct WadStuff
{
	WadStuff() : Type(0) {}

	FString Path;
	FString Name;
	FString SaveName;	// [rc4l] What defaultiwad calls it: a known IWAD's name without its extension, any other's whole file name.
	int Type;
};

extern bool D_StockExtrasLoaded;	// [Doruk-Aksoy] whether this startup loaded lights.pk3 or brightmaps.pk3 (features/stock-extras)

struct FIWADInfo
{
	FString Name;			// Title banner text for this IWAD
	FString Autoname;		// Name of autoload ini section for this IWAD
	FString Configname;		// Name of config section for this IWAD
	FString Required;		// Requires another IWAD
	DWORD FgColor;			// Foreground color for title banner
	DWORD BkColor;			// Background color for title banner
	EGameType gametype;		// which game are we playing?
	FString MapInfo;		// Base mapinfo to load
	TArray<FString> Load;	// Wads to be loaded with this one.
	TArray<FString> Lumps;	// Lump names for identification
	int flags;
	int preload;

	FIWADInfo() { flags = 0; preload = -1; FgColor = 0; BkColor= 0xc0c0c0; gametype = GAME_Doom; }
};

struct FStartupInfo
{
	FString Name;
	DWORD FgColor;			// Foreground color for title banner
	DWORD BkColor;			// Background color for title banner
	FString Song;
	int Type;
	// [Doruk-Aksoy] uzdoom@c471be4409 -- a mod's GAMEINFO LOADLIGHTS and LOADBRIGHTMAPS, -1 when it says nothing.
	int LoadLights = -1;
	int LoadBrightmaps = -1;
	enum
	{
		DefaultStartup,
		DoomStartup,
		HereticStartup,
		HexenStartup,
		StrifeStartup,
	};

};

extern FStartupInfo DoomStartupInfo;

//==========================================================================
//
// IWAD identifier class
//
//==========================================================================

class FIWadManager
{
	TArray<FIWADInfo> mIWads;
	TArray<FString> mIWadNames;
	TArray<int> mLumpsFound;

	// [rc4l] `result` non-NULL parses INTO it instead of appending to the list, so a candidate can
	// be read without joining the list until it has been accepted. See CheckIWADInfo.
	void ParseIWadInfo(const char *fn, const char *data, int datasize, FIWADInfo *result = NULL);

	// [rc4l] Let a file declare what it is, rather than being recognised by its lumps.
	int CheckIWADInfo(const char *fn);
	// [rc4l] The game this IWADINFO declares, or -1.
	int DeclareGame(const char *fn, const char *data, int datasize);

	FString mPickedPath;

	// [rc4l] Which game a file not named like a known IWAD is, or -1.
	int ScanGameFile(const char *path);
	// [rc4l] Adds the games in these folders that go by names of their own to `wads`.
	void CheckGameFiles(const std::vector<std::string> &folders, TArray<WadStuff> &wads);
	// [Doruk-Aksoy] Reads which game a file is into `found`, false when it is none.
	bool ScanIwadInto(const FString &path, WadStuff &found);
	// [Doruk-Aksoy] The first of these names in these folders that is an IWAD, or that is the game `mustBe` when it names one.
	bool FindOneIwad(const std::vector<int> &slots, const std::vector<std::string> &folders, const FString &mustBe, WadStuff &found);
	void ClearChecks();
	void CheckLumpName(const char *name);
	int GetIWadInfo();
	int ScanIWAD (const char *iwad);
	// [rc4l] numwadslots = entries the caller allocated in `wads`. Scanning a candidate file
	// parses its IWADINFO, which can PUSH new entries into mIWadNames/mIWads while this loop is
	// running, so the loop must be bounded by the caller's allocation and not by a table that
	// grows underneath it (that read past the end and crashed on restart -- see d_iwad.cpp).
	int CheckIWAD (const char *doomwaddir, WadStuff *wads, unsigned int numwadslots);
	int IdentifyVersion (TArray<FString> &wadfiles, const char *iwad, const char *zdoom_wad);
public:
	void ParseIWadInfos(const char *fn);
	const FIWADInfo *FindIWAD(TArray<FString> &wadfiles, const char *iwad, const char *basewad);
	// [rc4l] Every folder an IWAD is looked for in, in order.
	static std::vector<std::string> SearchFolders();
	// [rc4l] Whether a file not named like a known IWAD is a game all the same.
	bool IsGame(const char *path) { return ScanGameFile(path) >= 0; }
	// [rc4l] The same when its IWADINFO has been read already.
	bool IsGame(const char *path, const std::string &iwadinfo) { return DeclareGame(path, iwadinfo.data(), (int)iwadinfo.size()) >= 0; }
	// [Doruk-Aksoy] The file FindIWAD settled on, which a restart naming none runs again.
	const FString &PickedPath() const { return mPickedPath; }

	// [RC] Checks if a directory contains IWADs. Used by "no IWAD" setup screen in I_system.cpp.
	bool DoesDirectoryHaveIWADs( const char *pszPath );
	// [rc4l] uzdoom@dfda74ffe -- the config constructor walks the IWAD list to create autoload
	// sections, so it needs to read the names and flags.
	const FString *GetAutoname(unsigned int num) const
	{
		if (num < mIWads.Size()) return &mIWads[num].Autoname;
		else return NULL;
	}
	int GetIWadFlags(unsigned int num) const
	{
		if (num < mIWads.Size()) return mIWads[num].flags;
		else return false;
	}
};


#endif
