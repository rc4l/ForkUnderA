// [Doruk-Aksoy] Ported from uzdoom@e80264406d2f6d6f4995a387dd2e39aabaa350d2: src/common/audio/music/i_soundfont.cpp, over this engine's FileReader and lump directory.
/*
** i_soundfont.cpp
** The sound font manager for the MIDI synths
**
**---------------------------------------------------------------------------
** Copyright 2018 Christoph Oelckers
** Copyright 2019-2025 GZDoom Maintainers and Contributors
** Copyright 2025-2026 UZDoom Maintainers and Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**---------------------------------------------------------------------------
*/

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "cmdlib.h"
#include "doomtype.h"
#include "files.h"
#include "gameconfigfile.h"
#include "resourcefiles/resourcefile.h"
#include "w_wad.h"
#include "features/zmusic/filereadermusicinterface.h"
#include "features/zmusic/soundfonts.h"
#include "features/zmusic/computation/zmusic_compute.h"

FSoundFontManager sfmanager;

#ifdef _WIN32
static const bool PathsAreWindows = true;
#else
static const bool PathsAreWindows = false;
#endif

static bool IsAbsPath(const char *name)
{
	return ComputeIsAbsolutePath(name, PathsAreWindows);
}

// [Doruk-Aksoy] A loose file opened for reading, or nullptr where UZDoom's FileReader would be left closed.
static FileReader *OpenLooseFile(const char *name)
{
	FileReader *fr = new FileReader;
	if (!fr->Open(name))
	{
		delete fr;
		return nullptr;
	}
	return fr;
}

static int ReadHead(const char *name, uint8_t (&head)[16])
{
	memset(head, 0, sizeof(head));
	FileReader fr;
	if (!fr.Open(name)) return -1;
	return (int)fr.Read(head, 16);
}

FileReader *FSoundFontReader::LookupFile(const char *name)
{
	if (!IsAbsPath(name))
	{
		for (int i = mPaths.Size() - 1; i >= 0; i--)
		{
			FString fullname = mPaths[i] + name;
			FileReader *fr = OpenFile(fullname);
			if (fr != nullptr) return fr;
		}
	}
	return OpenFile(name);
}

void FSoundFontReader::AddPath(const char *strp)
{
	if (*strp == 0) return;
	if (!mAllowAbsolutePaths && IsAbsPath(strp)) return;

	FString str = strp;
	FixPathSeperator(str);
	if (str[str.Len() - 1] != '/') str += '/';
	for (unsigned i = 0; i < mPaths.Size(); i++)
	{
		if (pathcmp(mPaths[i], str) == 0)
		{
			// [Doruk-Aksoy] uzdoom: a path added again moves to the back, where it is searched first.
			mPaths.Delete(i);
			mPaths.Push(str);
			return;
		}
	}
	mPaths.Push(str);
}

int FSoundFontReader::pathcmp(const char *p1, const char *p2)
{
	return mCaseSensitivePaths ? strcmp(p1, p2) : stricmp(p1, p2);
}

ZMusicCustomReader *FSoundFontReader::open_interface(const char *name)
{
	FileReader *fr = name == nullptr ? OpenMainConfigFile() : LookupFile(name);
	if (fr == nullptr) return nullptr;
	return GetMusicReader(fr);
}

FSF2Reader::FSF2Reader(const char *fn)
{
	mMainConfigForSF2.Format("soundfont \"%s\"\n", fn);
	mFilename = fn;
}

FileReader *FSF2Reader::OpenMainConfigFile()
{
	return new MemoryReader(mMainConfigForSF2.GetChars(), (long)mMainConfigForSF2.Len());
}

FileReader *FSF2Reader::OpenFile(const char *name)
{
	if (mFilename.CompareNoCase(name) == 0)
	{
		return OpenLooseFile(name);
	}
	return nullptr;
}

FZipPatReader::FZipPatReader(const char *filename)
{
	mAllowAbsolutePaths = true;
	resf = FResourceFile::OpenResourceFile(filename, nullptr, true);
}

FZipPatReader::~FZipPatReader()
{
	delete resf;
}

FileReader *FZipPatReader::OpenMainConfigFile()
{
	return OpenFile("timidity.cfg");
}

// [Doruk-Aksoy] The entry of an archive with this full name, or -1; UZDoom's FResourceFile::FindEntry, which this engine's lacks.
static int FindEntry(FResourceFile *resf, const char *name)
{
	for (DWORD i = 0; i < resf->LumpCount(); i++)
	{
		if (resf->GetLump(i)->FullName.CompareNoCase(name) == 0) return (int)i;
	}
	return -1;
}

FileReader *FZipPatReader::OpenFile(const char *name)
{
	if (resf != nullptr)
	{
		const int lump = FindEntry(resf, name);
		if (lump >= 0)
		{
			return resf->GetLump(lump)->NewReader();
		}
	}
	return OpenLooseFile(name);
}

FPatchSetReader::FPatchSetReader(const char *filename)
{
#ifndef _WIN32
	mCaseSensitivePaths = true;
	const char *paths[] = {
		"/usr/local/lib/timidity",
		"/etc/timidity",
		"/etc"
	};
#else
	const char *paths[] = {
		"C:/TIMIDITY",
		"/TIMIDITY",
		progdir.GetChars()
	};
#endif
	mAllowAbsolutePaths = true;
	FileReader fr;
	if (fr.Open(filename))
	{
		mFullPathToConfig = filename;
	}
	else if (!IsAbsPath(filename))
	{
		for (auto c : paths)
		{
			FString fullname;
			fullname.Format("%s/%s", c, filename);
			if (fr.Open(fullname))
			{
				mFullPathToConfig = fullname;
			}
		}
	}
	if (mFullPathToConfig.Len() > 0)
	{
		FixPathSeperator(mFullPathToConfig);
		mBasePath = ExtractFilePath(mFullPathToConfig);
		if (mBasePath.Len() > 0 && mBasePath[mBasePath.Len() - 1] != '/') mBasePath += '/';
	}
}

FileReader *FPatchSetReader::OpenMainConfigFile()
{
	return OpenLooseFile(mFullPathToConfig);
}

FileReader *FPatchSetReader::OpenFile(const char *name)
{
	FString path;
	if (IsAbsPath(name)) path = name;
	else path = mBasePath + name;
	return OpenLooseFile(path);
}

FLumpPatchSetReader::FLumpPatchSetReader(const char *filename)
{
	mLumpIndex = Wads.CheckNumForFullName(filename);

	mBasePath = filename;
	FixPathSeperator(mBasePath);
	mBasePath = ExtractFilePath(mBasePath);
	if (mBasePath.Len() > 0 && mBasePath[mBasePath.Len() - 1] != '/') mBasePath += '/';
}

FileReader *FLumpPatchSetReader::OpenMainConfigFile()
{
	return Wads.ReopenLumpNum(mLumpIndex);
}

FileReader *FLumpPatchSetReader::OpenFile(const char *name)
{
	if (IsAbsPath(name)) return nullptr;
	FString path = mBasePath + name;
	const int index = Wads.CheckNumForFullName(path);
	if (index < 0) return nullptr;
	return Wads.ReopenLumpNum(index);
}

void FSoundFontManager::ProcessOneFile(const char *fn)
{
	FString fb = ExtractFileBase(fn, false);
	FString fbe = ExtractFileBase(fn, true);
	for (unsigned i = 0; i < soundfonts.Size(); i++)
	{
		if (soundfonts[i].mName.CompareNoCase(fb) == 0) return;
	}

	uint8_t head[16];
	const int got = ReadHead(fn, head);
	if (got < 0) return;
	const int type = ComputeSoundFontHeaderType(head, (size_t)got);
	if (type == ZX_SF_MAYBE_ZIP)
	{
		FResourceFile *zip = FResourceFile::OpenResourceFile(fn, nullptr, true);
		if (zip != nullptr)
		{
			// [Doruk-Aksoy] uzdoom: an archive of one entry cannot be a packed GUS patch set.
			if (zip->LumpCount() > 1 && FindEntry(zip, "timidity.cfg") >= 0)
			{
				soundfonts.Push({ fb, fbe, fn, SF_GUS });
			}
			delete zip;
		}
	}
	else if (type != 0)
	{
		soundfonts.Push({ fb, fbe, fn, type });
	}
}

void FSoundFontManager::CollectSoundfonts()
{
	FString prefix;
#ifdef __linux__
	const char *appdir = getenv("APPDIR");
	if (appdir != nullptr) prefix = appdir;
#endif

	auto AddDir = [this](FString dir)
	{
		dir = NicePath(dir);
		FixPathSeperator(dir);
		// [Doruk-Aksoy] This engine's ScanDirectory stops the game on a folder it cannot open and wants the trailing slash.
		if (dir.IsEmpty() || !DirEntryExists(dir) || FileExists(dir)) return;
		if (dir[dir.Len() - 1] != '/') dir += '/';
		TArray<FFileList> list;
		ScanDirectory(list, dir);
		for (unsigned i = 0; i < list.Size(); i++)
		{
			if (!list[i].isDirectory) ProcessOneFile(list[i].Filename);
		}
	};

	if (GameConfig != nullptr && GameConfig->SetSection("SoundfontSearch.Directories"))
	{
		const char *key;
		const char *value;
		while (GameConfig->NextInSection(key, value))
		{
			if (stricmp(key, "Path") == 0)
			{
				if (prefix.IsNotEmpty()) AddDir(prefix + "/" + value);
				AddDir(value);
			}
		}
	}

	if (soundfonts.Size() == 0)
	{
		FString path = NicePath(ZX_BUNDLED_SOUNDFONT);
		if (prefix.IsNotEmpty()) ProcessOneFile(prefix + "/" + path);
		ProcessOneFile(path);
	}
}

const FSoundFontInfo *FSoundFontManager::FindSoundFont(const char *name, int allowed) const
{
	TArray<SoundFontEntry> entries;
	for (unsigned i = 0; i < soundfonts.Size(); i++) entries.Push({ soundfonts[i].mName.GetChars(), soundfonts[i].mNameExt.GetChars(), soundfonts[i].type });
	const int pick = ComputeSoundFontPick(entries.Size() > 0 ? &entries[0] : nullptr, (int)entries.Size(), name, allowed);
	return pick >= 0 ? &soundfonts[pick] : nullptr;
}

FSoundFontReader *FSoundFontManager::OpenSoundFont(const char *const name, int allowed)
{
	if (name == nullptr) return nullptr;
	// [Doruk-Aksoy] uzdoom: a loaded lump is used only for a name ending in .cfg, so it never shadows a soundfont.
	const size_t len = strlen(name);
	const char *ext = len >= 4 ? name + len - 4 : "";
	if (len > 4 && !stricmp(ext, ".cfg") && Wads.CheckNumForFullName(name) >= 0)
	{
		return new FLumpPatchSetReader(name);
	}

	uint8_t head[16];
	const int got = ReadHead(name, head);
	if (got >= 0)
	{
		const int type = ComputeSoundFontHeaderType(head, (size_t)got);
		if ((allowed & SF_SF2) && type == ZX_SF_SF2)
		{
			return new FSF2Reader(name);
		}
		if ((allowed & SF_GUS) && type == ZX_SF_MAYBE_ZIP)
		{
			auto r = new FZipPatReader(name);
			if (r->isOk()) return r;
			delete r;
		}
	}
	// [Doruk-Aksoy] uzdoom: a loose config is taken only by its .cfg name, since nothing else in it can be checked.
	if ((allowed & SF_GUS) && len > 4 && !stricmp(ext, ".cfg") && FileExists(name))
	{
		return new FPatchSetReader(name);
	}

	auto sfi = FindSoundFont(name, allowed);
	if (sfi != nullptr)
	{
		if (sfi->type == SF_SF2) return new FSF2Reader(sfi->mFilename);
		return new FZipPatReader(sfi->mFilename);
	}
	return nullptr;
}

void I_InitSoundFonts()
{
	sfmanager.CollectSoundfonts();
}
