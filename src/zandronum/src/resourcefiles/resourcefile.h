

#ifndef __RESFILE_H
#define __RESFILE_H

#include <string>
#include <vector>
#include "files.h"

class FResourceFile;
class FTexture;

struct FResourceLump
{
	friend class FResourceFile;

	int				LumpSize;
	FString			FullName;		// only valid for files loaded from a non-wad archive
	union
	{
		char		Name[9];

		DWORD		dwName;			// These are for accessing the first 4 or 8 chars of
		QWORD		qwName;			// Name as a unit without breaking strict aliasing rules
	};
	BYTE			Flags;
	SBYTE			RefCount;
	char *			Cache;
	FResourceFile *	Owner;
	FTexture *		LinkedTexture;
	int				Namespace;

	FResourceLump()
	{
		Cache = NULL;
		Owner = NULL;
		Flags = 0;
		RefCount = 0;
		Namespace = 0;	// ns_global
		*Name = 0;
		LinkedTexture = NULL;
	}

	virtual ~FResourceLump();
	virtual FileReader *GetReader();
	virtual FileReader *NewReader();
	virtual int GetFileOffset() { return -1; }
	virtual int GetIndexNum() const { return 0; }
	// [Doruk-Aksoy] The lump's first `len` bytes (at most its size) unpacked alone into buffer, or -1 where that saves nothing over caching it whole.
	virtual long ReadPrefix(void *buffer, long len) { return -1; }
	// [Doruk-Aksoy] features/lump-ahead: the lump's first `len` bytes (all of it when negative) read through `reader`, a separate handle on its archive, so a pool thread may read it; false where only the archive's own reader can.
	virtual bool ReadThrough(FileReader &reader, std::vector<unsigned char> &out, long len) { return false; }
	void LumpNameSetup(FString iname);
	void CheckEmbedded();

	void *CacheLump();
	int ReleaseCache();

protected:
	virtual int FillCache() = 0;

};

class FResourceFile
{
public:
	FileReader *Reader;
	const char *Filename;
	bool IsOptional; // [TP]
	bool ContainsAuthenticatedLumps; // [SB]
protected:
	DWORD NumLumps;

	FResourceFile(const char *filename, FileReader *r);

	// for archives that can contain directories
	void PostProcessArchive(void *lumps, size_t lumpsize);

private:
	DWORD FirstLump;

	int FilterLumps(FString filtername, void *lumps, size_t lumpsize, DWORD max);
	int FilterLumpsByGameType(int gametype, void *lumps, size_t lumpsize, DWORD max);
	bool FindPrefixRange(FString filter, void *lumps, size_t lumpsize, DWORD max, DWORD &start, DWORD &end);
	void JunkLeftoverFilters(void *lumps, size_t lumpsize, DWORD max);

public:
	static FResourceFile *OpenResourceFile(const char *filename, FileReader *file, bool quiet = false);
	static FResourceFile *OpenDirectory(const char *filename, bool quiet = false);
	virtual ~FResourceFile();
	FileReader *GetReader() const { return Reader; }
	// [Doruk-Aksoy] features/lump-ahead: a new handle on the archive's file for ReadThrough, which the caller deletes; NULL where its reader is not a whole file on disk.
	FileReader *OpenSeparateReader() const;
	DWORD LumpCount() const { return NumLumps; }
	DWORD GetFirstLump() const { return FirstLump; }
	void SetFirstLump(DWORD f) { FirstLump = f; }

	virtual void FindStrifeTeaserVoices ();
	virtual bool Open(bool quiet) = 0;
	virtual FResourceLump *GetLump(int no) = 0;
};

struct FUncompressedLump : public FResourceLump
{
	int				Position;

	virtual FileReader *GetReader();
	virtual int FillCache();
	virtual int GetFileOffset() { return Position; }

};


// Base class for uncompressed resource files (WAD, GRP, PAK and single lumps)
class FUncompressedFile : public FResourceFile
{
protected:
	FUncompressedLump * Lumps;


	FUncompressedFile(const char *filename, FileReader *r);
	virtual ~FUncompressedFile();
	virtual FResourceLump *GetLump(int no) { return ((unsigned)no < NumLumps)? &Lumps[no] : NULL; }

public:
};


struct FExternalLump : public FResourceLump
{
	const char *filename;	// the actual file name. This is not necessarily the same as the lump name!

	FExternalLump(const char *_filename, int filesize = -1);
	~FExternalLump();
	virtual int FillCache();

};

// [rc4l] The lump `name` from the top of a 7z archive, for a worker: no FString, no Printf. False when the file is no such archive, `out` empty when it has no such lump.
bool Read7ZLump(const char *filename, const char *name, std::string &out);

#endif
