// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-uzdoom/vanillatrans.h"

#include "actor.h"
#include "c_cvars.h"
#include "dobjtype.h"
#include "info.h"
#include "tarray.h"
#include "w_wad.h"
#include "features/wad-library/computation/wadlibrary_compute.h"

// [Doruk-Aksoy] uzdoom@72791b33: -1 auto, 0 ZDoom forced, 1 vanilla forced, 2 auto preferring ZDoom, 3 auto preferring vanilla.
CVAR(Int, r_vanillatrans, 0, CVAR_ARCHIVE)

namespace zx { namespace decorateuzdoom {

namespace
{
	// [Doruk-Aksoy] Each ZDOOMTRANS class's claim, UZDoom's AutoTrans being the kTransClaimCore ones.
	TMap<FName, int> g_claims;
	bool g_dehackedTrans = false;
	bool g_moddedTrans = false;

	int ClaimOf(FName name)
	{
		const int *claim = g_claims.CheckKey(name);
		return claim != NULL ? *claim : kTransClaimNone;
	}

	// [Doruk-Aksoy] A native class has no defaults until DECORATE declares it.
	bool HasDefaults(const PClass *cls)
	{
		return cls->ActorInfo != NULL && cls->Defaults != NULL && cls->IsDescendantOf(RUNTIME_CLASS(AActor));
	}

	bool HasZDoomTrans(const PClass *cls)
	{
		return (GetDefaultByType(cls)->renderflags & RF_ZDOOMTRANS) != 0;
	}
}

void VanillaTransReset()
{
	g_claims.Clear();
	g_dehackedTrans = false;
	g_moddedTrans = false;
}

void VanillaTransClaimLump(int lump)
{
	// [Doruk-Aksoy] UZDoom's engine actors are its first lump's; ours also come from skulltag_actors.pk3, which loads after the IWAD.
	const char *wad = Wads.GetWadName(Wads.GetLumpFile(lump));
	const bool engine = wad != NULL && IsEngineOwnedName(wad);
	for (unsigned i = 0; i < PClass::m_Types.Size(); i++)
	{
		const PClass *cls = PClass::m_Types[i];
		if (!HasDefaults(cls))
			continue;
		const int claim = ClaimOf(cls->TypeName);
		const int now = ComputeTransClaim(claim, HasZDoomTrans(cls), engine);
		if (now != claim)
			g_claims[cls->TypeName] = now;
	}
}

void VanillaTransFinishActors()
{
	for (unsigned i = 0; i < PClass::m_Types.Size() && !g_moddedTrans; i++)
	{
		const PClass *cls = PClass::m_Types[i];
		if (HasDefaults(cls))
			g_moddedTrans = ComputeModdedTrans(HasZDoomTrans(cls), ClaimOf(cls->TypeName), cls->ActorInfo->Replacement != NULL);
	}
}

void VanillaTransPatchedThing(const PClass *type, bool zdoomTrans, bool hadTranslucency)
{
	// [Doruk-Aksoy] uzdoom@72791b33 removes it from AutoTrans, so auto mode leaves the patch's translucency alone.
	if (hadTranslucency && ClaimOf(type->TypeName) == kTransClaimCore)
		g_claims[type->TypeName] = kTransClaimMod;
	if (ComputeDehackedTrans(zdoomTrans, type->ActorInfo->Replacement != NULL))
		g_dehackedTrans = true;
}

bool VanillaTransSolid(const PClass *type, bool zdoomTrans)
{
	if (!zdoomTrans)
		return false;
	const int use = ComputeVanillaTransparency(r_vanillatrans, g_dehackedTrans, g_moddedTrans);
	return ComputeVanillaSolid(use, true, use == kVanillaTransAuto && type != NULL && ClaimOf(type->TypeName) == kTransClaimCore);
}

}} // namespace zx::decorateuzdoom
