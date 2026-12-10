/*
** dobjtype_actor.cpp
** The actor part of the type information class, split from dobjtype.cpp
**
**---------------------------------------------------------------------------
** Copyright 1998-2008 Randy Heit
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

#include "dobject.h"
#include "actor.h"
#include "info.h"
#include "m_alloc.h"
#include "features/zscript/computation/classremoval_compute.h"

// [rc4l] StaticFreeData's actor part: the rare-field block its defaults own, its states and its actor info.
static void FreeActorData (PClass *type)
{
	// [Doruk-Aksoy] Actor defaults free the rare-field block they own, so a restart leaves none behind; ActorInfo marks them without walking parents already freed.
	if (type->Defaults != NULL && type->ActorInfo != NULL)
		((AActor *)type->Defaults)->FreeOwnedExt ();
	type->FreeStateList ();

	if (type->ActorInfo != NULL)
	{
		if (type->ActorInfo->OwnedStates != NULL)
		{
			delete[] type->ActorInfo->OwnedStates;
			type->ActorInfo->OwnedStates = NULL;
		}
		if (type->ActorInfo->DamageFactors != NULL)
		{
			delete type->ActorInfo->DamageFactors;
			type->ActorInfo->DamageFactors = NULL;
		}
		if (type->ActorInfo->PainChances != NULL)
		{
			delete type->ActorInfo->PainChances;
			type->ActorInfo->PainChances = NULL;
		}
		if (type->ActorInfo->ColorSets != NULL)
		{
			delete type->ActorInfo->ColorSets;
			type->ActorInfo->ColorSets = NULL;
		}
		delete type->ActorInfo;
		type->ActorInfo = NULL;
	}
}

// [rc4l] CreateDerivedClass's actor part: the copied defaults' rare-field block, and the new class's actor info.
static void DeriveActorClass (const PClass *parent, PClass *type)
{
	// [Doruk-Aksoy] A copied actor default owns its rare-field block, so a later write to the parent's (a decal, DeHackEd) stays the parent's.
	if (type->IsDescendantOf (RUNTIME_CLASS(AActor)))
		((AActor *)type->Defaults)->OwnExt ();

	// If this class has an actor info, then any classes derived from it
	// also need an actor info.
	if (parent->ActorInfo != NULL)
	{
		FActorInfo *info = type->ActorInfo = new FActorInfo;
		info->Class = type;
		info->GameFilter = GAME_Any;
		info->SpawnID = 0;
		info->ConversationID = 0;
		info->DoomEdNum = -1;
		info->OwnedStates = NULL;
		info->NumOwnedStates = 0;
		info->Replacement = NULL;
		info->Replacee = NULL;
		info->StateList = NULL;
		info->DamageFactors = NULL;
		info->PainChances = NULL;
		info->PainFlashes = NULL;
		info->ColorSets = NULL;
		// [Doruk-Aksoy] A derived class keeps its parent's DistanceCheck, as UZDoom's copied actor info does.
		info->DistanceCheck = parent->ActorInfo->DistanceCheck;
		info->RenderRequired = parent->ActorInfo->RenderRequired;
		info->RenderHidden = parent->ActorInfo->RenderHidden;
		// [Doruk-Aksoy] The class values its actors read (features/actor-layout), copied as its defaults just were.
		info->Fields = parent->ActorInfo->Fields;
		PClass::m_RuntimeActors.Push (type);
	}
}

// [rc4l] Extend's actor part: the defaults move, and keep the rare-field block they own.
static void ResizeActorDefaults (PClass *type, unsigned int size)
{
	// [Doruk-Aksoy] Actor defaults that own their rare-field block keep it if the realloc moves them, or a child class made at the old address would write the parent's.
	const bool ownsExt = type->IsDescendantOf (RUNTIME_CLASS(AActor)) && ((AActor *)type->Defaults)->OwnsExt ();
	type->Defaults = (BYTE *)M_Realloc(type->Defaults, size);
	if (ownsExt)
		((AActor *)type->Defaults)->ReclaimExt ();
}

// [rc4l] StaticRemoveSince's actor part: classes that stay forget replacements by those it removes, as a script class of a mod left out may already have replaced one.
static void ForgetRemovedReplacements (unsigned int mark)
{
	for (unsigned int i = 0; i < mark && i < PClass::m_Types.Size(); ++i)
	{
		FActorInfo *info = PClass::m_Types[i]->ActorInfo;
		if (info == NULL)
			continue;
		if (info->Replacement != NULL && !zs::ComputeSurvivesRemoval (info->Replacement->Class->ClassIndex, mark))
			info->Replacement = NULL;
		if (info->Replacee != NULL && !zs::ComputeSurvivesRemoval (info->Replacee->Class->ClassIndex, mark))
			info->Replacee = NULL;
	}
}

// [rc4l] Fills in the hooks before any class registers, as this file is part of every engine build.
static struct FActorHooksInstaller
{
	FActorHooksInstaller ()
	{
		PClass::ActorHooks.FreeData = FreeActorData;
		PClass::ActorHooks.Derived = DeriveActorClass;
		PClass::ActorHooks.Resize = ResizeActorDefaults;
		PClass::ActorHooks.RemovingSince = ForgetRemovedReplacements;
	}
} ActorHooksInstaller;

// This is used by DECORATE to assign ActorInfos to internal classes
void PClass::InitializeActorInfo ()
{
	Symbols.SetParentTable (&ParentClass->Symbols);
	Defaults = (BYTE *)M_Malloc(Size);
	if (ParentClass->Defaults != NULL) 
	{
		memcpy (Defaults, ParentClass->Defaults, ParentClass->Size);
		if (Size > ParentClass->Size)
		{
			memset (Defaults + ParentClass->Size, 0, Size - ParentClass->Size);
		}
		// [Doruk-Aksoy] A copied actor default owns its rare-field block, so a later write to the parent's (a decal, DeHackEd) stays the parent's.
		if (IsDescendantOf (RUNTIME_CLASS(AActor)))
			((AActor *)Defaults)->OwnExt ();
	}
	else
	{
		memset (Defaults, 0, Size);
	}

	FActorInfo *info = ActorInfo = new FActorInfo;
	info->Class = this;
	info->GameFilter = GAME_Any;
	info->SpawnID = 0;
	info->ConversationID = 0;
	info->DoomEdNum = -1;
	info->OwnedStates = NULL;
	info->NumOwnedStates = 0;
	info->Replacement = NULL;
	info->Replacee = NULL;
	info->StateList = NULL;
	info->DamageFactors = NULL;
	info->PainChances = NULL;
	info->PainFlashes = NULL;
	info->ColorSets = NULL;
	// [Doruk-Aksoy] The class values its actors read (features/actor-layout), its parent's as its defaults are, else zero as theirs.
	if (ParentClass->ActorInfo != NULL)
		info->Fields = ParentClass->ActorInfo->Fields;
	m_RuntimeActors.Push (this);
}

void PClass::FreeStateList ()
{
	if (ActorInfo != NULL && ActorInfo->StateList != NULL)
	{
		ActorInfo->StateList->Destroy();
		M_Free (ActorInfo->StateList);
		ActorInfo->StateList = NULL;
	}
}

PClass *PClass::GetReplacement() const
{
	return ActorInfo->GetReplacement()->Class;
}
