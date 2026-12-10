// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The engine services features/zscript/compat names, answered by FUA's own: arguments, sounds, textures, colours, fonts, strings and translations.

#include "m_argv.h"
#include "s_sound.h"
#include "v_video.h"
#include "v_font.h"
#include "stringtable.h"
#include "gstrings.h"
#include "textures/textures.h"
#include "features/trnslate/trnslate.h"
#include "features/zscript/compat/engine.h"

namespace zs {

static ArgList EngineArgs;
ArgList *Args = &EngineArgs;

int ArgList::CheckParm(const char *name) const
{
	return ::Args->CheckParm(name);
}

const char *ArgList::CheckValue(const char *name) const
{
	return ::Args->CheckValue(name);
}

FSoundID S_FindSound(const char *name)
{
	return FSoundID::fromInt(::S_FindSound(name));
}

static SoundEngine EngineSounds;
SoundEngine *soundEngine = &EngineSounds;

const char *SoundEngine::GetSoundName(FSoundID id) const
{
	const unsigned index = unsigned(id.index());
	return index > 0 && index < ::S_sfx.Size() ? ::S_sfx[index].name.GetChars() : "";
}

// [rc4l] FUA's texture use types share UZDoom's order up to FirstDefined.
static_assert(int(ETextureType::Autopage) == FTexture::TEX_Autopage && int(ETextureType::FirstDefined) == FTexture::TEX_FirstDefined, "texture use types out of step");

static ::FTextureID EngineTextureID(FTextureID id)
{
	return ::FNullTextureID() + id.GetIndex();
}

TextureManager TexMan;

int TextureManager::NumTextures() const
{
	return ::TexMan.NumTextures();
}

FTextureID TextureManager::GetTextureID(const char *name, ETextureType usetype, int flags) const
{
	FTextureID id;
	id.SetIndex(::TexMan.CheckForTexture(name, int(usetype), flags).GetIndex());
	return id;
}

// [rc4l] A game texture here is FUA's FTexture behind the compat layer's opaque type.
FGameTexture *TextureManager::GetGameTexture(FTextureID id, bool) const
{
	return reinterpret_cast<FGameTexture *>(::TexMan[EngineTextureID(id)]);
}

// [rc4l] FUA keeps no lump-to-texture link; saves, which phase 3 brings, name such textures by name.
FGameTexture *TextureManager::GetLinkedTexture(int) const
{
	return nullptr;
}

const unsigned *TextureManager::TextureCountAddress() const
{
	return ::TexMan.CountAddress();
}

FString FGameTexture::GetName() const
{
	return reinterpret_cast<const FTexture *>(this)->Name;
}

int FGameTexture::GetSourceLump() const
{
	return const_cast<FTexture *>(reinterpret_cast<const FTexture *>(this))->GetSourceLump();
}

ETextureType FGameTexture::GetUseType() const
{
	return ETextureType(reinterpret_cast<const FTexture *>(this)->UseType);
}

FTranslationID R_FindCustomTranslation(FName name)
{
	return FTranslationID::fromInt(::R_FindCustomTranslation(name));
}

int V_GetColor(const char *str, FScriptPosition *)
{
	return ::V_GetColor(NULL, str);
}

FFont *V_GetFont(const char *name)
{
	return ::V_GetFont(name);
}

StringTable GStrings;

const char *StringTable::GetString(const char *name) const
{
	return ::GStrings[name];
}

} // namespace zs
