// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

#include "cosmetic_compute.h"

namespace zx { namespace netsnapshot {

int ComputeCosRow(bool bInert, bool bClientSide, bool bNoNetID, bool bAcsNamed)
{
	// [Kaori-Chani] An ACS-named class keeps its server copy: lookups by class name run on it.
	if (bClientSide)
		return (bInert && (bAcsNamed == false)) ? SNAPCOS_ROW_GONE : SNAPCOS_ROW_KEPT;
	if (bNoNetID)
		return bInert ? SNAPCOS_ROW_INERT : SNAPCOS_ROW_PLAIN;
	return SNAPCOS_ROW_NONE;
}

bool ComputeCosClientMakes(bool bFixedAction, bool bSpawnerNetworked)
{
	return bFixedAction && bSpawnerNetworked;
}

// [Kaori-Chani] Kept short and certain, the user-variable setters writing only their own actor.
static const char* const g_cosSafeNames[] =
{
	"A_FadeOut", "A_FadeIn", "A_FadeTo", "A_SetScale", "A_SetTranslucent",
	"A_SetAngle", "A_SetPitch", "A_Stop", "A_ScaleVelocity", "A_ChangeVelocity",
	"A_SetGravity", "A_Gravity", "A_LowGravity", "A_NoGravity",
	"A_PlaySound", "A_PlaySoundEx", "A_StopSound", "A_StopSoundEx",
	"A_Jump", "A_JumpIf", "A_SetTics", "A_Weave", "A_SetUserVar", "A_SetUserVarFloat",
	"A_SetUserArray", "A_SetUserArrayFloat",
	"A_SetFloorClip", "A_UnSetFloorClip", "A_HideThing", "A_UnHideThing",
	"A_SetShadow", "A_ClearShadow",
	"A_CheckFloor", "A_CheckCeiling", "A_CheckRange", "A_CheckSightOrRange",
};

const char* const* ComputeCosSafeNames(unsigned int& count)
{
	count = sizeof(g_cosSafeNames) / sizeof(g_cosSafeNames[0]);
	return g_cosSafeNames;
}

int ComputeCosDress(int material, int classMaterial, bool bUniforms)
{
	return ((material != classMaterial) ? SNAPCOSD_MATERIAL : 0)
		| (bUniforms ? SNAPCOSD_UNIFORMS : 0);
}

int ComputeCosTidRule(bool bExempt, bool bTid, bool bSpecial, bool bArgs, bool bReferenced, bool bIndexed)
{
	if (bExempt)
		return SNAPCOSR_NONE;
	if (bTid)
		return SNAPCOSR_TID;
	if (bSpecial)
		return SNAPCOSR_SPECIAL;
	if (bArgs)
		return SNAPCOSR_ARGS;
	if (bReferenced)
		return SNAPCOSR_REFERENCED;
	return bIndexed ? SNAPCOSR_INDEXED : SNAPCOSR_NONE;
}

bool ComputeCosTidExempt(bool bAcsClientSide, bool bByCopy, bool bOrphaned, bool bPlainRow)
{
	return bAcsClientSide || (bByCopy && !bOrphaned) || bPlainRow;
}

bool ComputeCosRefTakesNetID(bool bFlushed, bool bBlood, bool bExempt)
{
	return !bFlushed && !bBlood && !bExempt;
}

}} // namespace zx::netsnapshot
