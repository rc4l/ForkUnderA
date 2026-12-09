// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The engine services the ported ZScript code calls, in UZDoom's shapes; features/zscript/engine implements them on FUA and the headless tests on stubs.
#pragma once

#include <cstdint>
#include "doomtype.h"
#include "tarray.h"
#include "zstring.h"
#include "name.h"
#include "stats.h"
#include "m_random.h"
#include "c_cvars.h"
#include "v_text.h"
#include "features/zscript/compat/basics.h"
#include "features/zscript/compat/printf.h"

class FFont;

// [rc4l] The ZScript language level FUA takes, which is UZDoom's at the pinned commit; a script may not ask for more.
#define VER_MAJOR 5
#define VER_MINOR 0
#define VER_REVISION 0

#ifndef GAMENAME
#define GAMENAME "ForkUnderA"
#endif

// [rc4l] UZDoom's named command-line switches, as the plain switch names FUA's argument list takes.
#define FARG(name, section, ...) static const char *const FArg_##name = "-" #name;
#define FARG_ADVANCED(name, section, ...) static const char *const FArg_##name = "-" #name;
#define EXTERN_FARG(name) static const char *const FArg_##name = "-" #name

extern FRandom pr_exrandom;

namespace zs {

// Variable arguments --------------------------------------------------------

struct VMValue;

struct VMVa_List
{
	VMValue *args;
	int curindex;
	int numargs;
	const uint8_t *reginfo;
};

// Command line --------------------------------------------------------------

class ArgList
{
public:
	int CheckParm(const char *name) const;
	const char *CheckValue(const char *name) const;
};

extern ArgList *Args;

// Sounds ----------------------------------------------------------------------

class FSoundID
{
public:
	FSoundID() = default;

private:
	constexpr FSoundID(int id) : ID(id) {}

public:
	static constexpr FSoundID fromInt(int i) { return FSoundID(i); }
	bool operator !=(FSoundID other) const { return ID != other.ID; }
	bool operator ==(FSoundID other) const { return ID == other.ID; }
	bool operator ==(int other) const = delete;
	bool operator !=(int other) const = delete;
	constexpr int index() const { return ID; }
	constexpr bool isvalid() const { return ID > 0; }

private:
	int ID;
};

constexpr FSoundID NO_SOUND = FSoundID::fromInt(0);
constexpr FSoundID INVALID_SOUND = FSoundID::fromInt(-1);

FSoundID S_FindSound(const char *name);

class SoundEngine
{
public:
	const char *GetSoundName(FSoundID id) const;
};

extern SoundEngine *soundEngine;

// Textures --------------------------------------------------------------------

enum class ETextureType : uint8_t
{
	Any,
	Wall,
	Flat,
	Sprite,
	WallPatch,
	Build,
	SkinSprite,
	Decal,
	MiscPatch,
	FontChar,
	Override,
	Autopage,
	SkinGraphic,
	Null,
	FirstDefined,
	Special,
	SWCanvas,
};

class FTextureID
{
public:
	FTextureID() = default;
	FTextureID(std::nullptr_t) : texnum(0) {}
	bool isNull() const { return texnum == 0; }
	bool isValid() const { return texnum > 0; }
	bool Exists() const { return texnum >= 0; }
	void SetInvalid() { texnum = -1; }
	void SetNull() { texnum = 0; }
	bool operator ==(const FTextureID &other) const { return texnum == other.texnum; }
	bool operator !=(const FTextureID &other) const { return texnum != other.texnum; }
	FTextureID operator +(int offset) const noexcept { return FTextureID(texnum + offset); }
	int GetIndex() const { return texnum; }
	void SetIndex(int index) { texnum = index; }
	int operator -(FTextureID other) const { return texnum - other.texnum; }
	bool operator < (FTextureID other) const { return texnum < other.texnum; }
	bool operator > (FTextureID other) const { return texnum > other.texnum; }

protected:
	constexpr FTextureID(int num) : texnum(num) {}

private:
	int texnum;
};

class FNullTextureID : public FTextureID
{
public:
	constexpr FNullTextureID() : FTextureID(0) {}
};

class FSetTextureID : public FTextureID
{
public:
	constexpr FSetTextureID(int v) : FTextureID(v) {}
};

// [rc4l] The engine's texture as the VM sees it: a name, and the lump and use it came from for saves.
class FGameTexture
{
public:
	FString GetName() const;
	int GetSourceLump() const;
	ETextureType GetUseType() const;
};

class TextureManager
{
public:
	enum
	{
		TEXMAN_TryAny = 1,
		TEXMAN_Overridable = 2,
		TEXMAN_ReturnFirst = 4,
		TEXMAN_AllowSkins = 8,
		TEXMAN_ShortNameOnly = 16,
		TEXMAN_DontCreate = 32,
		TEXMAN_Localize = 64,
		TEXMAN_ForceLookup = 128,
		TEXMAN_NoAlias = 256,
	};

	int NumTextures() const;
	FTextureID GetTextureID(const char *name, ETextureType usetype, int flags = 0) const;
	FGameTexture *GetGameTexture(FTextureID id, bool animate = false) const;
	FGameTexture *GetLinkedTexture(int lump) const;
	// [rc4l] Where the engine keeps its texture count, which compiled bounds checks read at run time.
	const unsigned *TextureCountAddress() const;
};

extern TextureManager TexMan;

// Translations ----------------------------------------------------------------

struct FTranslationID
{
public:
	FTranslationID() = default;

private:
	constexpr FTranslationID(int id) : ID(id) {}

public:
	static constexpr FTranslationID fromInt(int i) { return FTranslationID(i); }
	bool operator !=(FTranslationID other) const { return ID != other.ID; }
	bool operator ==(FTranslationID other) const { return ID == other.ID; }
	constexpr int index() const { return ID; }
	constexpr bool isvalid() const { return ID >= 0; }

private:
	int ID;
};

constexpr FTranslationID NO_TRANSLATION = FTranslationID::fromInt(0);
constexpr FTranslationID INVALID_TRANSLATION = FTranslationID::fromInt(-1);

struct SystemCallbacks
{
	FTranslationID (*RemapTranslation)(FTranslationID trans);
};

extern SystemCallbacks sysCallbacks;

FTranslationID R_FindCustomTranslation(FName name);

// Colours ---------------------------------------------------------------------

struct FScriptPosition;

// [rc4l] A colour from its name or hex text, as the engine's palette reads it.
int V_GetColor(const char *str, FScriptPosition *sc = nullptr);

// Fonts and strings -----------------------------------------------------------

FFont *V_GetFont(const char *name);

class StringTable
{
public:
	const char *GetString(const char *name) const;
};

extern StringTable GStrings;

// Cvars -------------------------------------------------------------------------

using ::FindCVar;

} // namespace zs
