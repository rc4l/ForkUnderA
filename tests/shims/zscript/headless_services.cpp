// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The engine services the compat layer names, as a headless run has them: no arguments, sounds, textures, fonts, strings or cvars.
#include "features/zscript/compat/engine.h"

FRandom pr_exrandom("EX_Random");

FBaseCVar *FindCVar(const char *, FBaseCVar **prev)
{
	if (prev != nullptr) *prev = nullptr;
	return nullptr;
}

namespace zs {

static ArgList NoArgs;
ArgList *Args = &NoArgs;

int ArgList::CheckParm(const char *) const
{
	return 0;
}

const char *ArgList::CheckValue(const char *) const
{
	return nullptr;
}

FSoundID S_FindSound(const char *)
{
	return FSoundID::fromInt(0);
}

static SoundEngine NoSounds;
SoundEngine *soundEngine = &NoSounds;

const char *SoundEngine::GetSoundName(FSoundID) const
{
	return "";
}

TextureManager TexMan;

int TextureManager::NumTextures() const
{
	return 0;
}

FTextureID TextureManager::GetTextureID(const char *, ETextureType, int) const
{
	FTextureID id;
	id.SetInvalid();
	return id;
}

FGameTexture *TextureManager::GetGameTexture(FTextureID, bool) const
{
	return nullptr;
}

FGameTexture *TextureManager::GetLinkedTexture(int) const
{
	return nullptr;
}

const unsigned *TextureManager::TextureCountAddress() const
{
	static const unsigned none = 0;
	return &none;
}

FString FGameTexture::GetName() const
{
	return FString();
}

int FGameTexture::GetSourceLump() const
{
	return -1;
}

ETextureType FGameTexture::GetUseType() const
{
	return ETextureType::Any;
}

FTranslationID R_FindCustomTranslation(FName)
{
	return INVALID_TRANSLATION;
}

int V_GetColor(const char *, FScriptPosition *)
{
	return 0;
}

FFont *V_GetFont(const char *)
{
	return nullptr;
}

StringTable GStrings;

const char *StringTable::GetString(const char *) const
{
	return nullptr;
}

} // namespace zs
