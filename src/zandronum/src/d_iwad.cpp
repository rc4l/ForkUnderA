/*
** d_iwad.cpp
** IWAD detection code
**
**---------------------------------------------------------------------------
** Copyright 1998-2009 Randy Heit
** Copyright 2009 CHristoph Oelckers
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
#include "d_main.h"
#include "gi.h"
#include "cmdlib.h"
#include "doomstat.h"
#include "i_system.h"
#include "w_wad.h"
#include "w_zip.h"
#include "v_palette.h"
#include "m_argv.h"
#include "m_misc.h"
#include "c_cvars.h"
#include "sc_man.h"
#include "v_video.h"
#include "gameconfigfile.h"
#include "resourcefiles/resourcefile.h"
#include "version.h"
// [BB] New #includes.
#include "doomerrors.h"

#include "features/iwad-registry/zx_iwadregistry.h" // [rc4l] fua IWAD registration
#include "features/iwad-startup/computation/iwadstartup_compute.h" // [rc4l] which IWAD starts, and whether to ask
#include "features/wad-folders/zx_wadfolders.h" // [rc4l] the player's WAD folders
#include "features/support-wad/computation/supportwad_compute.h" // [Doruk-Aksoy] the IWAD's support WAD
#include <cstddef>
#include <cstring>
#include <string>
#include <vector>


CVAR (Bool, queryiwad, true, CVAR_ARCHIVE|CVAR_GLOBALCONFIG);
CVAR (String, defaultiwad, "", CVAR_ARCHIVE|CVAR_GLOBALCONFIG);
// [rc4l] The IWADs found when defaultiwad was last picked, so an IWAD added since is offered once.
CVAR (String, fua_iwads_seen, "", CVAR_ARCHIVE|CVAR_GLOBALCONFIG);
// [Doruk-Aksoy] uzdoom@0432a7b6d: whether an IWAD's support WAD loads with it, never in a netgame.
CVAR (Bool, i_loadsupportwad, true, CVAR_ARCHIVE|CVAR_GLOBALCONFIG);
bool D_SupportWadLoaded = false;

//==========================================================================
//
// Clear check list
//
//==========================================================================

void FIWadManager::ClearChecks()
{
	mLumpsFound.Resize(mIWads.Size());
	for(unsigned i=0;i<mLumpsFound.Size(); i++)
	{
		mLumpsFound[i] = 0;
	}
}

//==========================================================================
//
// Check one lump
//
//==========================================================================

void FIWadManager::CheckLumpName(const char *name)
{
	for(unsigned i=0; i< mIWads.Size(); i++)
	{
		for(unsigned j=0; j < mIWads[i].Lumps.Size(); j++)
		{
			if (!mIWads[i].Lumps[j].CompareNoCase(name))
			{
				mLumpsFound[i] |= (1<<j);
			}
		}
	}
}

//==========================================================================
//
// Returns check result
//
//==========================================================================

int FIWadManager::GetIWadInfo()
{
	for(unsigned i=0; i< mIWads.Size(); i++)
	{
		if (mLumpsFound[i] == (1 << mIWads[i].Lumps.Size()) - 1)
		{
			return i;
		}
	}
	return -1;
}

//==========================================================================
//
// Parses IWAD definitions
//
//==========================================================================

void FIWadManager::ParseIWadInfo(const char *fn, const char *data, int datasize, FIWADInfo *result)
{
	FScanner sc;
	int blocks = 0;

	sc.OpenMem("IWADINFO", data, datasize);
	while (sc.GetString())
	{
		if (sc.Compare("IWAD"))
		{
			++blocks;

			// [rc4l] Into the caller's when it supplied one, since appending first would leave a
			// rejected file's claim in the list for everything afterwards to match against.
			FIWADInfo *iwad = (result != NULL) ? result : &mIWads[mIWads.Reserve(1)];
			sc.MustGetStringName("{");
			while (!sc.CheckString("}"))
			{
				sc.MustGetString();
				if (sc.Compare("Name"))
				{
					sc.MustGetStringName("=");
					sc.MustGetString();
					iwad->Name = sc.String;
				}
				else if (sc.Compare("Autoname"))
				{
					sc.MustGetStringName("=");
					sc.MustGetString();
					iwad->Autoname = sc.String;
				}
				else if (sc.Compare("Config"))
				{
					sc.MustGetStringName("=");
					sc.MustGetString();
					iwad->Configname = sc.String;
				}
				else if (sc.Compare("Game"))
				{
					sc.MustGetStringName("=");
					sc.MustGetString();
					if (sc.Compare("Doom")) iwad->gametype = GAME_Doom;
					else if (sc.Compare("Heretic")) iwad->gametype = GAME_Heretic;
					else if (sc.Compare("Hexen")) iwad->gametype = GAME_Hexen;
					else if (sc.Compare("Strife")) iwad->gametype = GAME_Strife;
					else if (sc.Compare("Chex")) iwad->gametype = GAME_Chex;
					else sc.ScriptError(NULL);
				}
				else if (sc.Compare("Mapinfo"))
				{
					sc.MustGetStringName("=");
					sc.MustGetString();
					iwad->MapInfo = sc.String;
				}
				else if (sc.Compare("Compatibility"))
				{
					sc.MustGetStringName("=");
					do
					{
						sc.MustGetString();
						if(sc.Compare("NoTextcolor")) iwad->flags |= GI_NOTEXTCOLOR;
						else if(sc.Compare("Poly1")) iwad->flags |= GI_COMPATPOLY1;
						else if(sc.Compare("Poly2")) iwad->flags |= GI_COMPATPOLY2;
						else if(sc.Compare("Shareware")) iwad->flags |= GI_SHAREWARE;
						else if(sc.Compare("Teaser2")) iwad->flags |= GI_TEASER2;
						else if(sc.Compare("Extended")) iwad->flags |= GI_MENUHACK_EXTENDED;
						else if(sc.Compare("Shorttex")) iwad->flags |= GI_COMPATSHORTTEX;
						else if(sc.Compare("Stairs")) iwad->flags |= GI_COMPATSTAIRS;
						else sc.ScriptError(NULL);
					}
					while (sc.CheckString(","));
				}
				else if (sc.Compare("MustContain"))
				{
					sc.MustGetStringName("=");
					do
					{
						sc.MustGetString();
						iwad->Lumps.Push(FString(sc.String));
					}
					while (sc.CheckString(","));
				}
				else if (sc.Compare("BannerColors"))
				{
					sc.MustGetStringName("=");
					sc.MustGetString();
					iwad->FgColor = V_GetColor(NULL, sc.String);
					sc.MustGetStringName(",");
					sc.MustGetString();
					iwad->BkColor = V_GetColor(NULL, sc.String);
				}
				else if (sc.Compare("Load"))
				{
					sc.MustGetStringName("=");
					do
					{
						sc.MustGetString();
						iwad->Load.Push(FString(sc.String));
					}
					while (sc.CheckString(","));
				}
				else if (sc.Compare("SupportWAD"))	// [Doruk-Aksoy] uzdoom@a663d9796
				{
					sc.MustGetStringName("=");
					sc.MustGetString();
					iwad->SupportWAD = sc.String;
				}
				else if (sc.Compare("Required"))
				{
					sc.MustGetStringName("=");
					sc.MustGetString();
					iwad->Required = sc.String;
				}
				else
				{
					sc.ScriptError("Unknown keyword '%s'", sc.String);
				}
			}
			if (iwad->MapInfo.IsEmpty())
			{
				// [rc4l] uzdoom@268e7df99 -- an IWAD that names no MAPINFO gets the minimum set, or it starts
				// with no editor numbers defined at all and every thing in its maps is unknown.
				iwad->MapInfo = "mapinfo/mindefaults.txt";
			}
		}
		else if (sc.Compare("NAMES"))
		{
			// [rc4l] Never from a candidate, because NAMES extends the list the engine searches for
			// and that is a claim about the whole install rather than about the file itself.
			if (result != NULL)
			{
				sc.MustGetStringName("{");
				while (!sc.CheckString("}"))
					sc.MustGetString();
				continue;
			}

			sc.MustGetStringName("{");
			mIWadNames.Push(FString());
			while (!sc.CheckString("}"))
			{
				sc.MustGetString();
				FString wadname = sc.String;
#if defined(_WIN32) || defined(__APPLE__) // Turns out Mac OS X is case insensitive.
				mIWadNames.Push(wadname);
#else
				// check for lowercase, uppercased first letter and full uppercase on Linux etc.
				wadname.ToLower();
				mIWadNames.Push(wadname);
				wadname.LockBuffer()[0] = toupper(wadname[0]);
				wadname.UnlockBuffer();
				mIWadNames.Push(wadname);
				wadname.ToUpper();
				mIWadNames.Push(wadname);
#endif
			}
		}
	}

	// [rc4l] A DECLARATION is one block and a LIST is many, and both go by the same lump name.
	//
	// Read as a self-declaration, the engine's own catalogue of every game it recognises says "this
	// file is the first game in its own list", which registered fua_core.pk3 as an IWAD.
	//
	// Refused by count rather than by excluding the base pk3 by name, because what matters is what
	// the lump says rather than which file it came out of.
	if ((result != NULL) && (blocks != 1))
		result->Name = "";
}

//==========================================================================
//
// Look for IWAD definition lump
//
//==========================================================================

void FIWadManager::ParseIWadInfos(const char *fn)
{
	FResourceFile *resfile = FResourceFile::OpenResourceFile(fn, NULL, true);
	if (resfile != NULL)
	{
		DWORD cnt = resfile->LumpCount();
		for(int i=cnt-1; i>=0; i--)
		{
			FResourceLump *lmp = resfile->GetLump(i);

			if (lmp->Namespace == ns_global && !stricmp(lmp->Name, "IWADINFO"))
			{
				// Found one!
				ParseIWadInfo(resfile->Filename, (const char*)lmp->CacheLump(), lmp->LumpSize);
				break;
			}
		}
		delete resfile;
	}
	if (mIWadNames.Size() == 0 || mIWads.Size() == 0)
	{
		I_FatalError("No IWAD definitions found");
	}
}


//==========================================================================
//
// ScanIWAD
//
// Scan the contents of an IWAD to determine which one it is
//==========================================================================

// [rc4l] Adapted from uzdoom@cdff5bdc08a2f4eac784f3984b18cd788e16be42 ("rewrite of the IWAD loading
// mechanism"), which introduced FIWadManager::CheckIWADInfo so that a file carrying its own
// IWADINFO says what it is instead of being guessed at from the lumps it happens to contain.
//
// ONE PIECE of that rewrite, the rest of which rebuilds discovery around a FileSystem this tree
// does not have, so that row stays pending.
//
// ADAPTED rather than ported, because upstream builds a whole FileSystem to read one lump where
// this tree has the FResourceFile that ParseIWadInfos twelve lines up already uses.
//
// Worth having because MustContain is deliberately coarse, Doom II's being "MAP01" and nothing
// else, so recognition can only ever answer what a file can run as rather than what it is.
int FIWadManager::CheckIWADInfo(const char *fn)
{
	FResourceFile *resfile = FResourceFile::OpenResourceFile(fn, NULL, true);
	if (resfile == NULL)
		return -1;

	int found = -1;

	for (int i = (int)resfile->LumpCount() - 1; i >= 0; i--)
	{
		FResourceLump *lmp = resfile->GetLump(i);

		if ((lmp->Namespace != ns_global) || stricmp(lmp->Name, "IWADINFO"))
			continue;

		try
		{
			FIWADInfo declared;
			ParseIWadInfo(fn, (const char *)lmp->CacheLump(), lmp->LumpSize, &declared);

			// A block that named nothing is not a claim, and pushing it would grow an anonymous
			// entry that the first file with any lump at all would match.
			if (declared.Name.IsEmpty())
				break;

			// Already known by that name, so this is another copy of a game we can describe, which
			// is the rule that stops a shelf full of one IWAD filling the picker with duplicates.
			for (unsigned j = 0; j < mIWads.Size(); ++j)
			{
				if (mIWads[j].Name.CompareNoCase(declared.Name) == 0)
				{
					found = (int)j;
					break;
				}
			}

			if (found < 0)
				found = (int)mIWads.Push(declared);
		}
		catch (CRecoverableError &err)
		{
			// A malformed declaration costs that file its claim and nothing else, where letting the
			// error escape would stop the engine starting at all.
			Printf(TEXTCOLOR_RED "%s: %s\nIgnoring its IWADINFO.\n", fn, err.GetMessage());
			found = -1;
		}

		break;
	}

	delete resfile;
	return found;
}

int FIWadManager::ScanIWAD (const char *iwad)
{
	// [rc4l] What the file says about itself beats what its lumps imply, a declaration being exact
	// where recognition is a guess.
	//
	// This opens the file a second time, which happens a handful of times at startup and never in
	// a frame.
	const int declared = CheckIWADInfo(iwad);
	if (declared >= 0)
		return declared;

	FResourceFile *iwadfile = FResourceFile::OpenResourceFile(iwad, NULL, true);

	if (iwadfile != NULL)
	{
		ClearChecks();
		for(DWORD ii = 0; ii < iwadfile->LumpCount(); ii++)
		{
			FResourceLump *lump = iwadfile->GetLump(ii);

			CheckLumpName(lump->Name);
			if (lump->FullName.IsNotEmpty())
			{
				if (strnicmp(lump->FullName, "maps/", 5) == 0)
				{
					FString mapname(&lump->FullName[5], strcspn(&lump->FullName[5], "."));
					CheckLumpName(mapname);
				}
			}
		}
		delete iwadfile;
	}
	return GetIWadInfo();
}

//==========================================================================
//
// CheckIWAD
//
// Tries to find an IWAD from a set of known IWAD names, and checks the
// contents of each one found to determine which game it belongs to.
// Returns the number of new wads found in this pass (does not count wads
// found from a previous call).
// 
//==========================================================================

// [rc4l] Register every IWAD in one folder, whatever the engine is doing about finding one.
//
// Separate from CheckIWAD because that runs only while the engine still needs an IWAD, and a -iwad
// that resolves skips the whole directory search (see IdentifyVersion) along with the rest of the
// player's collection.
void FIWadManager::RegisterIWADsIn(const char *dir)
{
	if ((dir == NULL) || (*dir == '\0'))
		return;

	const char *slash = (dir[strlen(dir) - 1] != '/') ? "/" : "";

	for (unsigned i = 0; i < mIWadNames.Size(); i++)
	{
		if (mIWadNames[i].IsEmpty())
			continue;

		FString path;
		path.Format("%s%s%s", dir, slash, mIWadNames[i].GetChars());
		FixPathSeperator(path);

		// A stat per known name, with only files that exist opened at all.
		if (!FileExists(path))
			continue;

		// Still has to BE one, the name list being what to look for rather than what a file is.
		if (ScanIWAD(path) == -1)
			continue;

		zx::RegisterIwad(path.GetChars());
	}
}

#ifndef _WIN32
// [rc4l] Every entry name in `dir`, for the case-insensitive IWAD lookup below.
static void ListFolderNames (const char *dir, std::vector<std::string> &out)
{
	findstate_t entry;
	FString spec;
	spec.Format ("%s%s*", dir, (dir[strlen (dir)-1] != '/') ? "/" : "");
	void *handle = I_FindFirst (spec, &entry);
	if (handle == (void *)-1)
		return;
	do
	{
		const char *name = I_FindName (&entry);
		if (name != NULL && name[0] != '\0')
			out.push_back (name);
	} while (I_FindNext (handle, &entry) == 0);
	I_FindClose (handle);
}
#endif

int FIWadManager::CheckIWAD (const char *doomwaddir, WadStuff *wads, unsigned int numwadslots)
{
	const char *slash;
	int numfound;

	numfound = 0;

	slash = (doomwaddir[0] && doomwaddir[strlen (doomwaddir)-1] != '/') ? "/" : "";

#ifndef _WIN32
	// [rc4l] The folder's names, listed only when a lower-case IWAD name is missing, so a DOOM2.WAD from Steam or GOG is found on a case-sensitive disk.
	std::vector<std::string> entries;
	bool listed = (doomwaddir[0] == '\0');
#endif

	// Search for a pre-defined IWAD.
	//
	// [rc4l] Bounded by the caller's allocation, NOT by mIWadNames.Size(): ScanIWAD below parses
	// the candidate's own IWADINFO (CheckIWADInfo), and a file declaring a Names block pushes onto
	// mIWadNames mid-loop. The caller sized `wads` before that could happen, so trusting the table
	// here walked off the end of the array and dereferenced a garbage FString -- the crash seen
	// when hosting from the presets menu, which restarts the engine and rescans with mod files
	// present.
	for (unsigned i=0; i < mIWadNames.Size() && i < numwadslots; i++)
	{
		if (mIWadNames[i].IsNotEmpty() && wads[i].Path.IsEmpty())
		{
			FString iwad;
			
			iwad.Format ("%s%s%s", doomwaddir, slash, mIWadNames[i].GetChars());
			FixPathSeperator (iwad);
#ifndef _WIN32
			if (!FileExists (iwad))
			{
				if (!listed)
				{
					ListFolderNames (doomwaddir, entries);
					listed = true;
				}
				const std::string match = zx::ComputeFindNameIgnoringCase (entries, mIWadNames[i].GetChars());
				if (!match.empty())
				{
					iwad.Format ("%s%s%s", doomwaddir, slash, match.c_str());
					FixPathSeperator (iwad);
				}
			}
#endif
			if (FileExists (iwad))
			{
				wads[i].Type = ScanIWAD (iwad);
				// [rc4l] The type indexes mIWads, so it has to be a live row: scanning parses the
				// candidate's own IWADINFO and can push new games, and a manager that never parsed
				// has no rows at all. Reading past the end handed the assignment below a pointer
				// that was not a string.
				if (wads[i].Type >= 0 && (unsigned)wads[i].Type < mIWads.Size())
				{
					wads[i].Path = iwad;
					wads[i].Name = mIWads[wads[i].Type].Name;
					numfound++;
				}
			}
		}
	}

	return numfound;
}

//==========================================================================
//
// IdentifyVersion
//
// Tries to find an IWAD in one of four directories under DOS or Win32:
//	  1. Current directory
//	  2. Executable directory
//	  3. $DOOMWADDIR
//	  4. $HOME
//
// Under UNIX OSes, the search path is:
//	  1. Current directory
//	  2. $DOOMWADDIR
//	  3. $HOME/.config/zdoom
//	  4. The share directory defined at compile time (/usr/local/share/zdoom)
//
// The search path can be altered by editing the IWADSearch.Directories
// section of the config file.
//
//==========================================================================

// [Doruk-Aksoy] Every folder an IWAD is looked for in, where a support WAD may sit too.
static std::vector<std::string> SupportWadFolders ()
{
	std::vector<std::string> folders;
	if (GameConfig->SetSection ("IWADSearch.Directories"))
	{
		const char *key;
		const char *value;
		while (GameConfig->NextInSection (key, value))
		{
			if (stricmp (key, "Path") == 0)
			{
				FString nice = NicePath(value);
				FixPathSeperator(nice);
				folders.push_back(nice.GetChars());
			}
		}
	}
	const std::vector<std::string> wadFolders = zx::wadfolders::SearchRoots();
	folders.insert(folders.end(), wadFolders.begin(), wadFolders.end());
	TArray<FString> steam_path = I_GetSteamPath();
	for (unsigned i = 0; i < steam_path.Size(); ++i)
		folders.push_back(steam_path[i].GetChars());
	return folders;
}

int FIWadManager::IdentifyVersion (TArray<FString> &wadfiles, const char *iwad, const char *zdoom_wad)
{
	TArray<WadStuff> wads;
	TArray<size_t> foundwads;
	const char *iwadparm = Args->CheckValue ("-iwad");
	size_t numwads;
	int pickwad;
	size_t i;
	bool iwadparmfound = false;
	FString custwad;

	// [rc4l] The IWAD dialog comes back here after adding a WAD folder, since the config cannot be saved for a restart this early.
rescan:
	wads.Clear();
	foundwads.Clear();
	iwadparm = Args->CheckValue ("-iwad");
	iwadparmfound = false;
	wads.Resize(mIWadNames.Size());
	foundwads.Resize(mIWads.Size());
	memset(&foundwads[0], 0, foundwads.Size() * sizeof(foundwads[0]));

	if (iwadparm == NULL && iwad != NULL && *iwad != 0)
	{
		iwadparm = iwad;
	}

	if (iwadparm)
	{
		custwad = iwadparm;
		FixPathSeperator (custwad);
		if (CheckIWAD (custwad, &wads[0], wads.Size()))
		{ // -iwad parameter was a directory
			iwadparm = NULL;
		}
		else
		{
			DefaultExtension (custwad, ".wad");
			iwadparm = custwad;
			mIWadNames[0] = custwad;
			CheckIWAD ("", &wads[0], wads.Size());
		}
	}

	if (iwadparm == NULL || wads[0].Path.IsEmpty() || mIWads[wads[0].Type].Required.IsNotEmpty())
	{
		if (GameConfig->SetSection ("IWADSearch.Directories"))
		{
			const char *key;
			const char *value;

			while (GameConfig->NextInSection (key, value))
			{
				if (stricmp (key, "Path") == 0)
				{
					FString nice = NicePath(value);
					FixPathSeperator(nice);
					CheckIWAD(nice, &wads[0], wads.Size());
				}
			}
		}
		// [rc4l] The top of each of the player's WAD folders too, so an IWAD kept in a WAD dump is offered (features/wad-folders).
		const std::vector<std::string> wadFolders = zx::wadfolders::SearchRoots();
		for (i = 0; i < wadFolders.size(); ++i)
		{
			CheckIWAD(wadFolders[i].c_str(), &wads[0], wads.Size());
		}
		// [rc4l] uzdoom@86372fce3: Steam IWAD detection is no longer Windows-only. The candidate
		// directories move into each platform's I_GetSteamPath -- the registry on Windows,
		// Steam's libraryfolders/config VDFs on POSIX (posix/i_steam.cpp) -- so this just walks
		// whatever it is handed. Before this, macOS and Linux found no Steam IWADs at all.
		TArray<FString> steam_path = I_GetSteamPath();
		for (i = 0; i < steam_path.Size(); ++i)
		{
			CheckIWAD (steam_path[i], &wads[0], wads.Size());
		}
	}

	if (iwadparm != NULL && !wads[0].Path.IsEmpty())
	{
		iwadparmfound = true;
	}

	// [rc4l] Scanning above can have grown both tables (a candidate file's IWADINFO declaring new
	// names/games), so re-sync the parallel arrays before anything indexes them. New name slots
	// were never scanned, so they are empty and skipped; new game slots start not-found.
	if (mIWadNames.Size() > wads.Size())
	{
		wads.Resize(mIWadNames.Size());
	}
	if (mIWads.Size() > foundwads.Size())
	{
		const unsigned int oldsize = foundwads.Size();
		foundwads.Resize(mIWads.Size());
		memset(&foundwads[oldsize], 0, (foundwads.Size() - oldsize) * sizeof(foundwads[0]));
	}

	for (i = numwads = 0; i < mIWadNames.Size(); i++)
	{
		if (!wads[i].Path.IsEmpty())
		{
			if (i != numwads)
			{
				wads[numwads] = wads[i];
			}
			foundwads[wads[numwads].Type] = numwads + 1;
			numwads++;
		}
	}

	for (unsigned i=0; i<mIWads.Size(); i++)
	{
		if (mIWads[i].Required.IsNotEmpty() && foundwads[i])
		{
			bool found = false;
			// needs to be loaded with another IWAD (HexenDK)
			for (unsigned j=0; j<mIWads.Size(); j++)
			{
				if (!mIWads[i].Required.Compare(mIWads[j].Name))
				{
					if (foundwads[j])
					{
						found = true;
						mIWads[i].preload = j;
					}
					break;
				}
			}
			// The required WAD is not there so this one can't be used and must be deleted from the list
			if (!found)
			{
				size_t kill = foundwads[i];
				for (size_t j = kill; j < numwads; ++j)
				{
					wads[j - 1] = wads[j];
				}
				numwads--;
				foundwads[i] = 0;
				for (unsigned j = 0; j < foundwads.Size(); ++j)
				{
					if (foundwads[j] > kill)
					{
						foundwads[j]--;
					}
				}

			}
		}
	}

	if (numwads == 0)
// [BB] Skulltag uses Rivecoder's IWAD setup screen now (only available under Windows).
#ifdef _WIN32
	{
		// [BB] Pass this FIWadManager instance. Creating a new one
		// would require parsing the IWAD definitions in BASEWAD again.
		I_ShowNoIWADsScreen( this );
		exit( 0 );
	}
#else
	{
		I_FatalError ("Cannot find a game IWAD (doom.wad, doom2.wad, heretic.wad, etc.).\n"
					  "Did you install " GAMENAME " properly? You can do either of the following:\n"
					  "\n"
#if defined(_WIN32)
					  "1. Place one or more of these wads in the same directory as " GAMENAME ".\n"
					  "2. Edit your " GAMENAMELOWERCASE "-username.ini and add the directories of your iwads\n"
					  "to the list beneath [IWADSearch.Directories]");
#elif defined(__APPLE__)
					  "1. Place one or more of these wads in ~/Library/Application Support/" GAMENAMELOWERCASE "/\n"
					  "2. Edit your ~/Library/Preferences/" GAMENAMELOWERCASE ".ini and add the directories\n"
					  "of your iwads to the list beneath [IWADSearch.Directories]");
#else
					  "1. Place one or more of these wads in ~/.config/" GAMENAMELOWERCASE "/.\n"
					  "2. Edit your ~/.config/" GAMENAMELOWERCASE "/" GAMENAMELOWERCASE ".ini and add the directories of your\n"
					  "iwads to the list beneath [IWADSearch.Directories]");
#endif
	}
#endif

	pickwad = 0;

	if (!iwadparmfound && numwads > 1)
	{
		// [rc4l] Freedoom alone starts without asking, and a player's own IWAD new since the last pick is offered even past "don't ask" (features/iwad-startup).
		std::vector<zx::IwadStartupCandidate> found;
		for (i = 0; i < numwads; ++i)
		{
			zx::IwadStartupCandidate candidate;
			candidate.base = ExtractFileBase (wads[i].Path).GetChars();
			candidate.autoname = mIWads[wads[i].Type].Autoname.GetChars();
			found.push_back(candidate);
		}
		const zx::IwadStartupChoice choice = zx::ComputeIwadStartup(found, *defaultiwad, *fua_iwads_seen, queryiwad);
#ifdef _WIN32
		// [rc4l] The welcome dialog's Add WAD folder asks this manager whether a folder holds an IWAD.
		extern FIWadManager *g_IWadMan;
		g_IWadMan = this;
#endif
		pickwad = I_PickIWad (&wads[0], (int)numwads, choice.ask, choice.pick);
		if (pickwad == zx::kIwadPickRescan)
			goto rescan;
		if (pickwad >= 0)
		{
			// The newly selected IWAD becomes the new default
			FString basename = ExtractFileBase (wads[pickwad].Path);
			defaultiwad = basename;
			fua_iwads_seen = zx::ComputeIwadSeenList(found).c_str();
		}
	}

	if (pickwad < 0)
		exit (0);

	// zdoom.pk3 must always be the first file loaded and the IWAD second.
	wadfiles.Clear();
	D_AddFile (wadfiles, zdoom_wad);

	if (mIWads[wads[pickwad].Type].preload >= 0)
	{
		D_AddFile (wadfiles, wads[foundwads[mIWads[wads[pickwad].Type].preload]-1].Path);
	}
	D_AddFile (wadfiles, wads[pickwad].Path);

	// [Doruk-Aksoy] uzdoom@a663d9796: the IWAD's support WAD, looked for beside it and in every IWAD folder.
	D_SupportWadLoaded = false;
	if (zx::supportwad::ComputeLoadSupportWad(i_loadsupportwad, Args->CheckParm("-host") != 0,
		Args->CheckParm("-connect") != 0 || Args->CheckParm("+connect") != 0))
	{
		const std::vector<std::string> candidates = zx::supportwad::ComputeSupportWadCandidates(
			mIWads[wads[pickwad].Type].SupportWAD.GetChars(), wads[pickwad].Path.GetChars(), SupportWadFolders());
		for (size_t c = 0; c < candidates.size(); ++c)
		{
			if (FileExists(candidates[c].c_str()))
			{
				D_AddFile (wadfiles, candidates[c].c_str());
				D_SupportWadLoaded = true;
				break;
			}
		}
	}

	for (unsigned i=0; i < mIWads[wads[pickwad].Type].Load.Size(); i++)
	{
		long lastslash = wads[pickwad].Path.LastIndexOf ('/');
		FString path;

		if (lastslash == -1)
		{
			path = "";//  wads[pickwad].Path;
		}
		else
		{
			path = FString (wads[pickwad].Path.GetChars(), lastslash + 1);
		}
		path += mIWads[wads[pickwad].Type].Load[i];
		D_AddFile (wadfiles, path);

	}
	return wads[pickwad].Type;
}


//==========================================================================
//
// Find an IWAD to use for this game
//
//==========================================================================

const FIWADInfo *FIWadManager::FindIWAD(TArray<FString> &wadfiles, const char *iwad, const char *basewad)
{
	int iwadType = IdentifyVersion(wadfiles, iwad, basewad);

	// [rc4l] Fua IWAD registration over every folder we know about, rather than only the ones
	// IdentifyVersion happened to need before it stopped at the first thing it could boot from.
	//
	// Run after identification so the definitions are loaded, at the cost of a stat per known name
	// per folder and a hash per file the first time it is seen.
	RegisterIWADsIn(progdir);

	static const char *const kSections[] = { "IWADSearch.Directories", "FileSearch.Directories" };

	const std::vector<std::string> wadFolders = zx::wadfolders::SearchRoots();
	for (size_t f = 0; f < wadFolders.size(); ++f)
		RegisterIWADsIn(wadFolders[f].c_str());

	for (size_t s = 0; s < sizeof(kSections) / sizeof(kSections[0]); ++s)
	{
		if (!GameConfig->SetSection(kSections[s]))
			continue;

		const char *key;
		const char *value;

		while (GameConfig->NextInSection(key, value))
		{
			if (stricmp(key, "Path") == 0)
				RegisterIWADsIn(NicePath(value));
		}
	}

	//gameiwad = iwadType;
	const FIWADInfo *iwad_info = &mIWads[iwadType];
	if (DoomStartupInfo.Name.IsEmpty()) DoomStartupInfo.Name = iwad_info->Name;
	if (DoomStartupInfo.BkColor == 0 && DoomStartupInfo.FgColor == 0)
	{
		DoomStartupInfo.BkColor = iwad_info->BkColor;
		DoomStartupInfo.FgColor = iwad_info->FgColor;
	}
	I_SetIWADInfo();
	return iwad_info;
}

//==========================================================================
//
// [RC] DoesDirectoryHaveIWADs
//
// Checks if a directory contains any IWADs.
// 
//==========================================================================

bool FIWadManager::DoesDirectoryHaveIWADs( const char *pszPath )
{
	TArray<WadStuff> wads;
	wads.Resize(mIWadNames.Size());
	return ( CheckIWAD( pszPath, &wads[0], wads.Size() ) > 0 );
}
