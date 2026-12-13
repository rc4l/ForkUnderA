// [Doruk-Aksoy] Ported from uzdoom@e80264406d2f6d6f4995a387dd2e39aabaa350d2: src/common/audio/music/i_soundfont.h, over this engine's FileReader and lump directory.
/*
** Copyright 2018 Christoph Oelckers
** Copyright 2019-2025 GZDoom Maintainers and Contributors
** Copyright 2025-2026 UZDoom Maintainers and Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once

#include <zmusic.h>

#include "tarray.h"
#include "zstring.h"

class FileReader;
class FResourceFile;

struct FSoundFontInfo
{
	FString mName;     // [Doruk-Aksoy] The file name without its extension, which fluid_patchset and the other settings name it by.
	FString mNameExt;  // [Doruk-Aksoy] The same with its extension.
	FString mFilename; // [Doruk-Aksoy] The full path, which FluidSynth loads.
	int type;
};

class FSoundFontReader
{
protected:
	bool mAllowAbsolutePaths = false;
	bool mCaseSensitivePaths = false;
	TArray<FString> mPaths;

	int pathcmp(const char *p1, const char *p2);

public:
	virtual ~FSoundFontReader() {}
	virtual FileReader *OpenMainConfigFile() = 0;
	virtual FString MainConfigFileName()
	{
		return basePath() + "timidity.cfg";
	}

	virtual FileReader *OpenFile(const char *name) = 0;
	FileReader *LookupFile(const char *name);
	void AddPath(const char *str);
	virtual FString basePath() const
	{
		return "";
	}

	virtual void close()
	{
		delete this;
	}

	ZMusicCustomReader *open_interface(const char *name);
};

class FSF2Reader : public FSoundFontReader
{
	FString mMainConfigForSF2;
	FString mFilename;
public:
	FSF2Reader(const char *filename);
	FileReader *OpenMainConfigFile() override;
	FileReader *OpenFile(const char *name) override;
};

class FZipPatReader : public FSoundFontReader
{
	FResourceFile *resf;
public:
	FZipPatReader(const char *filename);
	~FZipPatReader();
	FileReader *OpenMainConfigFile() override;
	FileReader *OpenFile(const char *name) override;
	bool isOk() const { return resf != nullptr; }
};

class FLumpPatchSetReader : public FSoundFontReader
{
	int mLumpIndex;
	FString mBasePath;

public:
	FLumpPatchSetReader(const char *filename);
	FileReader *OpenMainConfigFile() override;
	FileReader *OpenFile(const char *name) override;
	FString basePath() const override
	{
		return mBasePath;
	}
};

class FPatchSetReader : public FSoundFontReader
{
	FString mBasePath;
	FString mFullPathToConfig;

public:
	FPatchSetReader(const char *filename);
	FileReader *OpenMainConfigFile() override;
	FileReader *OpenFile(const char *name) override;
	FString basePath() const override
	{
		return mBasePath;
	}
};

class FSoundFontManager
{
	TArray<FSoundFontInfo> soundfonts;

	void ProcessOneFile(const char *fn);

public:
	void CollectSoundfonts();
	const FSoundFontInfo *FindSoundFont(const char *name, int allowedtypes) const;
	FSoundFontReader *OpenSoundFont(const char *name, int allowedtypes);
	const TArray<FSoundFontInfo> &GetList() const { return soundfonts; }
};

extern FSoundFontManager sfmanager;

void I_InitSoundFonts();
