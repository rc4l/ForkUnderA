/*
** thingdef-properties.cpp
**
** Actor definitions - properties and flags handling
**
**---------------------------------------------------------------------------
** Copyright 2002-2007 Christoph Oelckers
** Copyright 2004-2007 Randy Heit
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
** 4. When not used as part of ZDoom or a ZDoom derivative, this code will be
**    covered by the terms of the GNU General Public License as published by
**    the Free Software Foundation; either version 2 of the License, or (at
**    your option) any later version.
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

#include "features/decorate-uzdoom/computation/decorateprops_compute.h"
#include "gi.h"
#include "actor.h"
#include "info.h"
#include "tarray.h"
#include "w_wad.h"
#include "templates.h"
#include "r_defs.h"
#include "a_pickups.h"
#include "s_sound.h"
#include "cmdlib.h"
#include "p_lnspec.h"
#include "a_action.h"
#include "decallib.h"
#include "m_random.h"
#include "i_system.h"
#include "p_local.h"
#include "p_effect.h"
#include "v_palette.h"
#include "doomerrors.h"
#include "a_hexenglobal.h"
#include "features/trnslate/trnslate.h"
#include "a_weaponpiece.h"
#include "p_conversation.h"
#include "v_text.h"
#include "thingdef.h"
#include "a_sharedglobal.h"
#include "r_data/r_translate.h"
#include "a_morph.h"
#include "colormatcher.h"
#include "teaminfo.h"
#include "v_video.h"
#include "r_data/colormaps.h"
#include "features/subtic/subtic.h"	// [Doruk-Aksoy] AddMinAnimTics
#include <cstdint>
#include <climits>


//==========================================================================
//
// Gets a class pointer and performs an error check for correct type
//
//==========================================================================
static const PClass *FindClassTentative(const char *name, const char *ancestor)
{
	// "" and "none" mean 'no class'
	if (name == NULL || *name == 0 || !stricmp(name, "none"))
	{
		return NULL;
	}

	const PClass *anc = PClass::FindClass(ancestor);
	assert(anc != NULL);	// parent classes used here should always be natively defined	
	const PClass *cls = const_cast<PClass*>(anc)->FindClassTentative(name);
	assert (cls != NULL);	// cls can not ne NULL here
	if (!cls->IsDescendantOf(anc))
	{
		I_Error("%s does not inherit from %s\n", name, ancestor);
	}
	return cls;
}

//==========================================================================
//
// Sets or clears a flag, taking field width into account.
//
//==========================================================================
void ModActorFlag(AActor *actor, FFlagDef *fd, bool set)
{
	// Little-Endian machines only need one case, because all field sizes
	// start at the same address. (Unless the machine has unaligned access
	// exceptions, in which case you'll need multiple cases for it too.)
#ifdef __BIG_ENDIAN__
	if (fd->fieldsize == 4)
#endif
	{
		DWORD *flagvar = (DWORD *)((char *)actor + fd->structoffset);
		if (set)
		{
			*flagvar |= fd->flagbit;
		}
		else
		{
			*flagvar &= ~fd->flagbit;
		}
	}
#ifdef __BIG_ENDIAN__
	else if (fd->fieldsize == 2)
	{
		WORD *flagvar = (WORD *)((char *)actor + fd->structoffset);
		if (set)
		{
			*flagvar |= fd->flagbit;
		}
		else
		{
			*flagvar &= ~fd->flagbit;
		}
	}
	else
	{
		assert(fd->fieldsize == 1);
		BYTE *flagvar = (BYTE *)((char *)actor + fd->structoffset);
		if (set)
		{
			*flagvar |= fd->flagbit;
		}
		else
		{
			*flagvar &= ~fd->flagbit;
		}
	}
#endif
}

//==========================================================================
//
// Returns whether an actor flag is true or not.
//
//==========================================================================

INTBOOL CheckActorFlag(const AActor *owner, FFlagDef *fd)
{
	if (fd->structoffset == -1)
	{
		return CheckDeprecatedFlags(owner, owner->GetClass()->ActorInfo, fd->flagbit);
	}
	else
#ifdef __BIG_ENDIAN__
	if (fd->fieldsize == 4)
#endif
	{
		return fd->flagbit & *(DWORD *)(((char*)owner) + fd->structoffset);
	}
#ifdef __BID_ENDIAN__
	else if (fd->fieldsize == 2)
	{
		return fd->flagbit & *(WORD *)(((char*)owner) + fd->structoffset);
	}
	else
	{
		assert(fd->fieldsize == 1);
		return fd->flagbit & *(BYTE *)(((char*)owner) + fd->structoffset);
	}
#endif
}

INTBOOL CheckActorFlag(const AActor *owner, const char *flagname, bool printerror)
{
	const char *dot = strchr (flagname, '.');
	FFlagDef *fd;
	const PClass *cls = owner->GetClass();

	if (dot != NULL)
	{
		FString part1(flagname, dot-flagname);
		fd = FindFlag (cls, part1, dot+1);
	}
	else
	{
		fd = FindFlag (cls, flagname, NULL);
	}

	if (fd != NULL)
	{
		return CheckActorFlag(owner, fd);
	}
	else
	{
		if (printerror) Printf("Unknown flag '%s' in '%s'\n", flagname, cls->TypeName.GetChars());
		return false;
	}
}

//===========================================================================
//
// HandleDeprecatedFlags
//
// Handles the deprecated flags and sets the respective properties
// to appropriate values. This is solely intended for backwards
// compatibility so mixing this with code that is aware of the real
// properties is not recommended
//
//===========================================================================
void HandleDeprecatedFlags(AActor *defaults, FActorInfo *info, bool set, int index)
{
	switch (index)
	{
	case DEPF_FIREDAMAGE:
		defaults->DamageType = set? NAME_Fire : NAME_None;
		break;
	case DEPF_ICEDAMAGE:
		defaults->DamageType = set? NAME_Ice : NAME_None;
		break;
	case DEPF_LOWGRAVITY:
		defaults->gravity = set? FRACUNIT/8 : FRACUNIT;
		break;
	case DEPF_SHORTMISSILERANGE:
		defaults->SetExt(&ZxActorExt::maxtargetrange, set? 896*FRACUNIT : 0);
		break;
	case DEPF_LONGMELEERANGE:
		defaults->SetExt(&ZxActorExt::meleethreshold, set? 196*FRACUNIT : 0);
		break;
	case DEPF_QUARTERGRAVITY:
		defaults->gravity = set? FRACUNIT/4 : FRACUNIT;
		break;
	case DEPF_FIRERESIST:
		info->SetDamageFactor(NAME_Fire, set? FRACUNIT/2 : FRACUNIT);
		break;
	// the bounce flags will set the compatibility bounce modes to remain compatible
	case DEPF_HERETICBOUNCE:
		defaults->BounceFlags &= ~(BOUNCE_TypeMask|BOUNCE_UseSeeSound);
		if (set) defaults->BounceFlags |= BOUNCE_HereticCompat;
		break;
	case DEPF_HEXENBOUNCE:
		defaults->BounceFlags &= ~(BOUNCE_TypeMask|BOUNCE_UseSeeSound);
		if (set) defaults->BounceFlags |= BOUNCE_HexenCompat;
		break;
	case DEPF_DOOMBOUNCE:
		defaults->BounceFlags &= ~(BOUNCE_TypeMask|BOUNCE_UseSeeSound);
		if (set) defaults->BounceFlags |= BOUNCE_DoomCompat;
		break;
	// [Doruk-Aksoy] UZDoom: MBF21's higher missile chance is MinMissileChance 160, back to 200 when cleared.
	case DEPF_HIGHERMPROB:
		defaults->MinMissileChance = set ? 160 : 200;
		break;
	case DEPF_PICKUPFLASH:
		if (set)
		{
			static_cast<AInventory*>(defaults)->PickupFlash = FindClassTentative("PickupFlash", "Actor");
		}
		else
		{
			static_cast<AInventory*>(defaults)->PickupFlash = NULL;
		}
		break;
	case DEPF_INTERHUBSTRIP: // Old system was 0 or 1, so if the flag is cleared, assume 1.
		static_cast<AInventory*>(defaults)->InterHubAmount = set ? 0 : 1;
	default:
		break;	// silence GCC
	}
}

//===========================================================================
//
// CheckDeprecatedFlags
//
// Checks properties related to deprecated flags, and returns true only
// if the relevant properties are configured exactly as they would have
// been by setting the flag in HandleDeprecatedFlags.
//
//===========================================================================

bool CheckDeprecatedFlags(const AActor *actor, FActorInfo *info, int index)
{
	// A deprecated flag is false if
	// a) it hasn't been added here
	// b) any property of the actor differs from what it would be after setting the flag using HandleDeprecatedFlags

	// Deprecated flags are normally replaced by something more flexible, which means a multitude of related configurations
	// will report "false".

	switch (index)
	{
	case DEPF_FIREDAMAGE:
		return actor->DamageType == NAME_Fire;
	case DEPF_ICEDAMAGE:
		return actor->DamageType == NAME_Ice;
	case DEPF_LOWGRAVITY:
		return actor->gravity == FRACUNIT/8;
	case DEPF_SHORTMISSILERANGE:
		return actor->Ext().maxtargetrange == 896*FRACUNIT;
	case DEPF_LONGMELEERANGE:
		return actor->Ext().meleethreshold == 196*FRACUNIT;
	case DEPF_QUARTERGRAVITY:
		return actor->gravity == FRACUNIT/4;
	case DEPF_FIRERESIST:
		if (info->DamageFactors)
		{
			fixed_t *df = info->DamageFactors->CheckKey(NAME_Fire);
			return df && (*df) == FRACUNIT / 2;
		}
		return false;

	case DEPF_HERETICBOUNCE:
		return (actor->BounceFlags & (BOUNCE_TypeMask|BOUNCE_UseSeeSound)) == BOUNCE_HereticCompat;

	case DEPF_HEXENBOUNCE:
		return (actor->BounceFlags & (BOUNCE_TypeMask|BOUNCE_UseSeeSound)) == BOUNCE_HexenCompat;
	
	case DEPF_DOOMBOUNCE:
		return (actor->BounceFlags & (BOUNCE_TypeMask|BOUNCE_UseSeeSound)) == BOUNCE_DoomCompat;

	case DEPF_PICKUPFLASH:
		return static_cast<const AInventory*>(actor)->PickupFlash == PClass::FindClass("PickupFlash");
		// A pure name lookup may or may not be more efficient, but I know no static identifier for PickupFlash.

	case DEPF_INTERHUBSTRIP:
		return !(static_cast<const AInventory*>(actor)->InterHubAmount);

	case DEPF_HIGHERMPROB:
		return actor->MinMissileChance <= 160;
	}

	return false; // Any entirely unknown flag is not set
}

//==========================================================================
//
// 
//
//==========================================================================
int MatchString (const char *in, const char **strings)
{
	int i;

	for (i = 0; *strings != NULL; i++)
	{
		if (!stricmp(in, *strings++))
		{
			return i;
		}
	}
	return -1;
}

//==========================================================================
//
// Info Property handlers
//
//==========================================================================

//==========================================================================
//
//==========================================================================
DEFINE_INFO_PROPERTY(game, S, Actor)
{
	PROP_STRING_PARM(str, 0);
	if (!stricmp(str, "Doom"))
	{
		info->GameFilter |= GAME_Doom;
	}
	else if (!stricmp(str, "Heretic"))
	{
		info->GameFilter |= GAME_Heretic;
	}
	else if (!stricmp(str, "Hexen"))
	{
		info->GameFilter |= GAME_Hexen;
	}
	else if (!stricmp(str, "Raven"))
	{
		info->GameFilter |= GAME_Raven;
	}
	else if (!stricmp(str, "Strife"))
	{
		info->GameFilter |= GAME_Strife;
	}
	else if (!stricmp(str, "Chex"))
	{
		info->GameFilter |= GAME_Chex;
	}
	else if (!stricmp(str, "Any"))
	{
		info->GameFilter = GAME_Any;
	}
	else
	{
		I_Error ("Unknown game type %s", str);
	}
}

//==========================================================================
//
//==========================================================================
DEFINE_INFO_PROPERTY(spawnid, I, Actor)
{
	PROP_INT_PARM(id, 0);
	// [Doruk-Aksoy] Ported from uzdoom@b6a4511dd1e74440fad99bc673c1f2b3680dba48: the full WORD range.
	if (id<0 || id>65535)
	{
		I_Error ("SpawnID must be in the range [0,65535]");
	}
	else info->SpawnID=(WORD)id;
}

//==========================================================================
//
//==========================================================================
DEFINE_INFO_PROPERTY(conversationid, IiI, Actor)
{
	PROP_INT_PARM(convid, 0);
	PROP_INT_PARM(id1, 1);
	PROP_INT_PARM(id2, 2);

	// Handling for Strife teaser IDs - only of meaning for the standard items
	// as PWADs cannot be loaded with the teasers.
	if (PROP_PARM_COUNT > 1)
	{
		if ((gameinfo.flags & (GI_SHAREWARE|GI_TEASER2)) == (GI_SHAREWARE))
			convid=id1;

		if ((gameinfo.flags & (GI_SHAREWARE|GI_TEASER2)) == (GI_SHAREWARE|GI_TEASER2))
			convid=id2;

	}

	// [rc4l] uzdoom@b6a4511dd -- record it on the actor info and let RegisterIDs enter it, the
	// same way spawn and editor numbers work, so a MAPINFO definition can be overridden by DECORATE.
	if (convid <= 0) return;	// 0 is not usable because the dialogue scripts use it as 'no object'.
	info->ConversationID = convid;
}

//==========================================================================
//
// Property handlers
//
//==========================================================================

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(skip_super, 0, Actor)
{
	if (info->Class->IsDescendantOf(RUNTIME_CLASS(AInventory)))
	{
		bag.ScriptPosition.Message(MSG_WARNING,
			"'skip_super' in definition of inventory item '%s' ignored.", info->Class->TypeName.GetChars() );
		return;
	}
	if (bag.StateSet)
	{
		bag.ScriptPosition.Message(MSG_WARNING,
			"'skip_super' must appear before any state definitions.");
		return;
	}

	defaults->CopyClassDefaults(GetDefault<AActor>());
	info->Fields = RUNTIME_CLASS(AActor)->ActorInfo->Fields;	// [Doruk-Aksoy] And the class values its actors read (features/actor-layout).
	if (bag.DropItemList != NULL)
	{
		FreeDropItemChain (bag.DropItemList);
	}
	ResetBaggage (&bag, RUNTIME_CLASS(AActor));
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(tag, S, Actor)
{
	PROP_STRING_PARM(str, 0);
	defaults->SetTag(str);
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(health, I, Actor)
{
	PROP_INT_PARM(id, 0);
	defaults->health=id;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(gibhealth, I, Actor)
{
	PROP_INT_PARM(id, 0);
	info->Class->Meta.SetMetaInt (AMETA_GibHealth, id);
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(woundhealth, I, Actor)
{
	PROP_INT_PARM(id, 0);
	info->Class->Meta.SetMetaInt (AMETA_WoundHealth, id);
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(reactiontime, I, Actor)
{
	PROP_INT_PARM(id, 0);
	defaults->reactiontime=id;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(painchance, ZI, Actor)
{
	PROP_STRING_PARM(str, 0);
	PROP_INT_PARM(id, 1);
	if (str == NULL)
	{
		defaults->PainChance=id;
	}
	else
	{
		FName painType;
		if (!stricmp(str, "Normal")) painType = NAME_None;
		else painType=str;

		info->SetPainChance(painType, id);
	}
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(painthreshold, I, Actor)
{
	PROP_INT_PARM(id, 0);

	defaults->PainThreshold = id;
}

//==========================================================================
//
// [Doruk-Aksoy] uzdoom@62afe5f0a9: Threshold, DefThreshold, the MBF21 groups, MissileChanceMult, SelfDamageFactor,
// StealthAlpha, FriendlySeeBlocks, MinRespawnTics and RespawnDice (features/decorate-uzdoom).
//
//==========================================================================

// [Doruk-Aksoy] A negative value UZDoom refuses is a script error here too.
static int NonNegativeProperty(Baggage &bag, int value, const char *what)
{
	if (value < 0)
		bag.ScriptPosition.Message(MSG_ERROR, "%s cannot be negative.", what);
	return value;
}

DEFINE_PROPERTY(threshold, I, Actor)
{
	PROP_INT_PARM(id, 0);
	defaults->threshold = NonNegativeProperty(bag, id, "Threshold");
}

DEFINE_PROPERTY(defthreshold, I, Actor)
{
	PROP_INT_PARM(id, 0);
	defaults->ExtW().DefThreshold = NonNegativeProperty(bag, id, "DefThreshold");
}

// [Doruk-Aksoy] One group property onto the field our DEHACKED fills too.
static void SetGroupProperty(Baggage &bag, int value, zx::decorateuzdoom::GroupKind kind, int &field, const char *what)
{
	int stored = 0;
	if (!zx::decorateuzdoom::ComputeDecorateGroupStored(kind, value, &stored))
		bag.ScriptPosition.Message(MSG_ERROR, "%s must be >= %d.", what, kind == zx::decorateuzdoom::kProjectileGroup ? -1 : 0);
	field = stored;
}

DEFINE_PROPERTY(infightinggroup, I, Actor)
{
	PROP_INT_PARM(i, 0);
	SetGroupProperty(bag, i, zx::decorateuzdoom::kInfightingGroup, info->Fields.InfightingGroup, "Infighting groups");
}

DEFINE_PROPERTY(projectilegroup, I, Actor)
{
	PROP_INT_PARM(i, 0);
	SetGroupProperty(bag, i, zx::decorateuzdoom::kProjectileGroup, info->Fields.ProjectileGroup, "Projectile groups");
}

DEFINE_PROPERTY(splashgroup, I, Actor)
{
	PROP_INT_PARM(i, 0);
	SetGroupProperty(bag, i, zx::decorateuzdoom::kSplashGroup, info->Fields.SplashGroup, "Splash groups");
}

DEFINE_PROPERTY(missilechancemult, F, Actor)
{
	PROP_FIXED_PARM(i, 0);
	info->Class->Meta.SetMetaFixed(AMETA_MissileChanceMult, i);
}

DEFINE_PROPERTY(selfdamagefactor, F, Actor)
{
	PROP_FIXED_PARM(i, 0);
	info->Class->Meta.SetMetaFixed(AMETA_SelfDamageFactor, i);
}

DEFINE_PROPERTY(stealthalpha, F, Actor)
{
	PROP_FIXED_PARM(i, 0);
	info->Class->Meta.SetMetaFixed(AMETA_StealthAlpha, i);
}

DEFINE_PROPERTY(friendlyseeblocks, I, Actor)
{
	PROP_INT_PARM(i, 0);
	info->Class->Meta.SetMetaInt(AMETA_FriendlySeeBlocks, i);
}

DEFINE_PROPERTY(minrespawntics, I, Actor)
{
	PROP_INT_PARM(i, 0);
	info->Class->Meta.SetMetaInt(AMETA_MinRespawnTics, i);
}

DEFINE_PROPERTY(respawndice, I, Actor)
{
	PROP_INT_PARM(i, 0);
	info->Class->Meta.SetMetaInt(AMETA_RespawnDice, i);
}

// [Doruk-Aksoy] uzdoom@a21d0c70: the sound a pushable thing makes when pushed.
DEFINE_PROPERTY(pushsound, S, Actor)
{
	PROP_STRING_PARM(str, 0);
	info->Class->Meta.SetMetaInt(AMETA_PushSound, S_FindSound(str));
}

// [Doruk-Aksoy] uzdoom@a72fdd7e: the floor normal's z below which a slope is too steep to stand on.
DEFINE_PROPERTY(maxslopesteepness, F, Actor)
{
	PROP_FIXED_PARM(i, 0);
	info->Class->Meta.SetMetaFixed(AMETA_MaxSlopeSteepness, i);
}

// [Doruk-Aksoy] uzdoom@0d9855cf: the falling speed past which a landing is hard.
DEFINE_PROPERTY(landingspeed, F, Actor)
{
	PROP_FIXED_PARM(i, 0);
	info->Class->Meta.SetMetaFixed(AMETA_LandingSpeed, i);
}

// [Doruk-Aksoy] uzdoom@150e893c: how much a shadow spoils this shooter's aim.
DEFINE_PROPERTY(shadowaimfactor, F, Actor)
{
	PROP_FIXED_PARM(i, 0);
	info->Class->Meta.SetMetaFixed(AMETA_ShadowAimFactor, i);
}

// [Doruk-Aksoy] uzdoom@150e893c: how much this actor's shadow, or its SHADOWBLOCK, spoils an aim at it.
DEFINE_PROPERTY(shadowpenaltyfactor, F, Actor)
{
	PROP_FIXED_PARM(i, 0);
	info->Class->Meta.SetMetaFixed(AMETA_ShadowPenaltyFactor, i);
}

// [Doruk-Aksoy] uzdoom@2c7a0c87: how far a FLOATBOB actor bobs, 1.0 being 8 units.
DEFINE_PROPERTY(floatbobstrength, F, Actor)
{
	PROP_FIXED_PARM(i, 0);
	info->Class->Meta.SetMetaFixed(AMETA_FloatBobStrength, i);
}

// [Doruk-Aksoy] uzdoom@994078fe: how fast a FLOATBOB actor bobs, above 0.
DEFINE_PROPERTY(floatbobfactor, F, Actor)
{
	PROP_FIXED_PARM(i, 0);
	if (i <= 0) I_Error("FloatBobFactor must be above 0.0");
	info->Class->Meta.SetMetaFixed(AMETA_FloatBobFactor, i);
}

//==========================================================================
// [Doruk-Aksoy] uzdoom@3f0ed5d252: the int CVar whose value is the farthest from the view the actor is drawn.
//==========================================================================
DEFINE_PROPERTY(distancecheck, S, Actor)
{
	PROP_STRING_PARM(cvar, 0);
	FBaseCVar *scratch;
	FBaseCVar *cv = FindCVar(cvar, &scratch);
	if (cv == NULL)
	{
		I_Error("CVar %s not defined", cvar);
	}
	else if (cv->GetRealType() == CVAR_Int)
	{
		info->DistanceCheck = static_cast<FIntCVar *>(cv);
	}
	else
	{
		I_Error("CVar %s must of type Int", cvar);
	}
}

//==========================================================================
// [Doruk-Aksoy] uzdoom@712d21e26a: the RFF_ features a renderer must have, and those it must not, to draw the actor.
//==========================================================================
DEFINE_PROPERTY(renderrequired, I, Actor)
{
	PROP_INT_PARM(f, 0);
	info->RenderRequired = uint32_t(f);
}

DEFINE_PROPERTY(renderhidden, I, Actor)
{
	PROP_INT_PARM(f, 0);
	info->RenderHidden = uint32_t(f);
}

// [Doruk-Aksoy] uzdoom@42db31b816: the FOV a player sees through this actor with when it is their camera.
DEFINE_PROPERTY(camerafov, F, Actor)
{
	PROP_FIXED_PARM(i, 0);
	info->Class->Meta.SetMetaFixed(AMETA_CameraFOV, i);
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(damage, X, Actor)
{
	PROP_INT_PARM(id, 0);

	// Damage can either be a single number, in which case it is subject
	// to the original damage calculation rules. Or, it can be an expression
	// and will be calculated as-is, ignoring the original rules. For
	// compatibility reasons, expressions must be enclosed within
	// parentheses.

	defaults->Damage = id;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(projectilekickback, I, Actor)
{
	PROP_INT_PARM(id, 0);

	info->Fields.projectileKickback = id;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(speed, F, Actor)
{
	PROP_FIXED_PARM(id, 0);
	defaults->Speed = id;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(floatspeed, F, Actor)
{
	PROP_FIXED_PARM(id, 0);
	defaults->FloatSpeed=id;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(radius, F, Actor)
{
	PROP_FIXED_PARM(id, 0);
	defaults->radius=id;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(height, F, Actor)
{
	PROP_FIXED_PARM(id, 0);
	defaults->height=id;
}

//==========================================================================
//
// Vertical attack extent, independent of the physical (movement) height.
// [MGOOOOOO] HitHeight is the canonical name; ProjectilePassHeight is kept as a
// backward-compatible alias (stock decorations and existing content still use it).
//
//==========================================================================
DEFINE_PROPERTY(hitheight, F, Actor)
{
	PROP_FIXED_PARM(id, 0);
	defaults->projectilepassheight=id;
}

DEFINE_PROPERTY(projectilepassheight, F, Actor)
{
	PROP_FIXED_PARM(id, 0);
	defaults->projectilepassheight=id;
}

//==========================================================================
//
// [MGOOOOOO] Horizontal analog of HitHeight: an effective attack radius (half-width)
// independent of the physical movement radius. >0 overrides (widen or narrow);
// 0 falls back to the movement radius. ProjectilePassRadius is kept as an alias.
//
//==========================================================================
DEFINE_PROPERTY(hitradius, F, Actor)
{
	PROP_FIXED_PARM(id, 0);
	defaults->projectilepassradius=id;
}

DEFINE_PROPERTY(projectilepassradius, F, Actor)
{
	PROP_FIXED_PARM(id, 0);
	defaults->projectilepassradius=id;
}

//==========================================================================
//
// [MGOOOOOO] features/hitshape: how many sides the attack hitbox has across the map, 4 (the box) to 32.
//
//==========================================================================
DEFINE_PROPERTY(fua_hitsides, I, Actor)
{
	PROP_INT_PARM(id, 0);
	defaults->ExtW().HitSides = zx::hitshape::ComputeHitSides(id);
}

//==========================================================================
//
// [Doruk-Aksoy] Ported from uzdoom@87b23d160bcbfe8ed35d6ff0921b72f54109ae41: how far round itself an actor is drawn from, for a model wider than its radius; features/modelreach.
//
//==========================================================================
DEFINE_PROPERTY(renderradius, F, Actor)
{
	PROP_FLOAT_PARM(r, 0);
	defaults->renderradius = r;
}

//==========================================================================
// [Doruk-Aksoy] A property of one number from 0 to limit, or the two ends of a range (features/fine-chase).
//==========================================================================
static void SetRange(FActorInfo *info, Baggage &bag, const char *name, int limit, int least, int most, unsigned metaLeast, unsigned metaMost)
{
	if (least < 0 || most < least || most > limit)
		bag.ScriptPosition.Message(MSG_ERROR, "%s needs a number from 0 to %d, or two with the lower first, not %d, %d", name, limit, least, most);
	info->Class->Meta.SetMetaInt(metaLeast, least);
	info->Class->Meta.SetMetaInt(metaMost, most);
}

//==========================================================================
// [Doruk-Aksoy] fua_TrackingError 20, 60: how badly A_fua_Chase finds a target out of sight.
//==========================================================================
DEFINE_PROPERTY(fua_trackingerror, Ii, Actor)
{
	PROP_INT_PARM(least, 0);
	PROP_INT_PARM(most, 1);
	SetRange(info, bag, "fua_TrackingError", 100, least, PROP_PARM_COUNT < 2 ? least : most, AMETA_FuaTrackingError, AMETA_FuaTrackingErrorMost);
}

//==========================================================================
// [Doruk-Aksoy] fua_LookAroundTics 20, 40: how long one with a tracking error stands and looks round, 0 for never.
//==========================================================================
DEFINE_PROPERTY(fua_lookaroundtics, Ii, Actor)
{
	PROP_INT_PARM(least, 0);
	PROP_INT_PARM(most, 1);
	SetRange(info, bag, "fua_LookAroundTics", 35 * 60, least, PROP_PARM_COUNT < 2 ? least : most, AMETA_FuaLookAroundTics, AMETA_FuaLookAroundTicsMost);
}

//==========================================================================
// [Doruk-Aksoy] fua_DodgeChance 30, 70: how often A_fua_Chase steps out of a missile's way.
//==========================================================================
DEFINE_PROPERTY(fua_dodgechance, Ii, Actor)
{
	PROP_INT_PARM(least, 0);
	PROP_INT_PARM(most, 1);
	SetRange(info, bag, "fua_DodgeChance", 100, least, PROP_PARM_COUNT < 2 ? least : most, AMETA_FuaDodgeChance, AMETA_FuaDodgeChanceMost);
}

//==========================================================================
// [Doruk-Aksoy] fua_CruiseHeight 128: how high over its target a flyer of A_fua_Chase keeps until it dives, 0 for level with it (features/fine-chase).
//==========================================================================
DEFINE_PROPERTY(fua_cruiseheight, I, Actor)
{
	PROP_INT_PARM(height, 0);
	info->Class->Meta.SetMetaInt(AMETA_FuaCruiseHeight, clamp(height, 0, 4096));
}

//==========================================================================
// [Doruk-Aksoy] fua_BankAngle 30: how far, in degrees, a flyer is drawn leaning into its turns (features/fine-chase).
//==========================================================================
DEFINE_PROPERTY(fua_bankangle, I, Actor)
{
	PROP_INT_PARM(most, 0);
	info->Fields.FuaBankAngle = clamp(most, 0, 90);
}

//==========================================================================
// [Doruk-Aksoy] fua_MinAnimTics "Fire", 2: the shortest a speed factor may make a run of that phase ("*" for every phase), one tic unless set (features/subtic).
//==========================================================================
DEFINE_PROPERTY(fua_minanimtics, SF, Actor)
{
	PROP_STRING_PARM(phase, 0);
	if (!zx::subtic::AddMinAnimTics(info, phase, params[2].f))
		bag.ScriptPosition.Message(MSG_ERROR, "fua_MinAnimTics needs a known phase or \"*\", and a time of at least 0, not \"%s\", %g", phase, params[2].f);
}

//==========================================================================
// [Doruk-Aksoy] fua_AnimSpeed "Missile", 2: plays that phase's frames at that speed ("*" for every phase), inherited, a weapon's on its layers (features/subtic).
//==========================================================================
DEFINE_PROPERTY(fua_animspeed, SF, Actor)
{
	PROP_STRING_PARM(phase, 0);
	if (!zx::subtic::AddAnimSpeed(info, phase, params[2].f))
		bag.ScriptPosition.Message(MSG_ERROR, "fua_AnimSpeed needs a known phase or \"*\", and a speed above 0, not \"%s\", %g", phase, params[2].f);
}

//==========================================================================
// [Doruk-Aksoy] fua_AnimPhase "Charge", "Missile": a label of the class's own that sets a phase, inherited (features/subtic).
//==========================================================================
DEFINE_PROPERTY(fua_animphase, SS, Actor)
{
	PROP_STRING_PARM(label, 0);
	PROP_STRING_PARM(phase, 1);
	if (!zx::subtic::AddAnimPhase(info, label, phase))
		bag.ScriptPosition.Message(MSG_ERROR, "fua_AnimPhase needs a label and a known phase, not \"%s\", \"%s\"", label, phase);
}

//==========================================================================
// [Doruk-Aksoy] fua_Material: the GLDEFS fua_Material the actor starts with, by name, resolved as it spawns since GLDEFS is read after DECORATE (features/actormaterials).
//==========================================================================
DEFINE_PROPERTY(fua_material, S, Actor)
{
	PROP_STRING_PARM(str, 0);
	defaults->ExtW().fua_MaterialName = stricmp(str, "none") == 0 ? "" : str;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(mass, I, Actor)
{
	PROP_INT_PARM(id, 0);
	defaults->Mass = id;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(xscale, F, Actor)
{
	PROP_FIXED_PARM(id, 0);
	defaults->scaleX = id;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(yscale, F, Actor)
{
	PROP_FIXED_PARM(id, 0);
	defaults->scaleY = id;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(scale, F, Actor)
{
	PROP_FIXED_PARM(id, 0);
	defaults->scaleX = defaults->scaleY = id;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(floatbobphase, I, Actor)
{
	PROP_INT_PARM(id, 0);
	if (id < -1 || id >= 64) I_Error ("FloatBobPhase must be in range [-1,63]");
	defaults->FloatBobPhase = id;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(args, Iiiii, Actor)
{
	for (int i = 0; i < PROP_PARM_COUNT; i++)
	{
		PROP_INT_PARM(id, i);
		defaults->args[i] = id;
	}
	defaults->flags2|=MF2_ARGSDEFINED;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(seesound, S, Actor)
{
	PROP_STRING_PARM(str, 0);
	defaults->SetExt(&ZxActorExt::SeeSound, str);
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(attacksound, S, Actor)
{
	PROP_STRING_PARM(str, 0);
	defaults->SetExt(&ZxActorExt::AttackSound, str);
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(bouncesound, S, Actor)
{
	PROP_STRING_PARM(str, 0);
	info->Fields.BounceSound = str;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(wallbouncesound, S, Actor)
{
	PROP_STRING_PARM(str, 0);
	info->Fields.WallBounceSound = str;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(painsound, S, Actor)
{
	PROP_STRING_PARM(str, 0);
	defaults->SetExt(&ZxActorExt::PainSound, str);
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(deathsound, S, Actor)
{
	PROP_STRING_PARM(str, 0);
	defaults->SetExt(&ZxActorExt::DeathSound, str);
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(activesound, S, Actor)
{
	PROP_STRING_PARM(str, 0);
	defaults->SetExt(&ZxActorExt::ActiveSound, str);
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(howlsound, S, Actor)
{
	PROP_STRING_PARM(str, 0);
	info->Class->Meta.SetMetaInt (AMETA_HowlSound, S_FindSound(str));
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(crushpainsound, S, Actor)
{
	PROP_STRING_PARM(str, 0);
	info->Fields.CrushPainSound = str;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(dropitem, S_i_i, Actor)
{
	PROP_STRING_PARM(type, 0);

	// create a linked list of dropitems
	if (!bag.DropItemSet)
	{
		bag.DropItemSet = true;
		bag.DropItemList = NULL;
	}

	FDropItem *di = new FDropItem;

	di->Name =type;
	di->probability=255;
	di->amount=-1;

	if (PROP_PARM_COUNT > 1)
	{
		PROP_INT_PARM(prob, 1);
		di->probability = prob;
		if (PROP_PARM_COUNT > 2)
		{
			PROP_INT_PARM(amt, 2);
			di->amount = amt;
		}
	}
	di->Next = bag.DropItemList;
	bag.DropItemList = di;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(renderstyle, S, Actor)
{
	PROP_STRING_PARM(str, 0);
	static const char * renderstyles[]={
		"NONE", "NORMAL", "FUZZY", "SOULTRANS", "OPTFUZZY", "STENCIL", 
		"TRANSLUCENT", "ADD", "SHADED", "SHADOW", "SUBTRACT", "ADDSTENCIL", "ADDSHADED",
		"COLORBLEND", "COLORADD", "MULTIPLY", NULL };	// [Doruk-Aksoy] uzdoom@59b4e297c0's three colour styles

	static const int renderstyle_values[]={
		STYLE_None, STYLE_Normal, STYLE_Fuzzy, STYLE_SoulTrans, STYLE_OptFuzzy,
			STYLE_TranslucentStencil, STYLE_Translucent, STYLE_Add, STYLE_Shaded,
			STYLE_Shadow, STYLE_Subtract, STYLE_AddStencil, STYLE_AddShaded,
			STYLE_ColorBlend, STYLE_ColorAdd, STYLE_Multiply};

	// make this work for old style decorations, too.
	if (!strnicmp(str, "style_", 6)) str+=6;

	int style = MatchString(str, renderstyles);
	if (style < 0) I_Error("Unknown render style '%s'", str);
	defaults->RenderStyle = LegacyRenderStyles[renderstyle_values[style]];
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(defaultalpha, 0, Actor)
{
	defaults->alpha = gameinfo.gametype == GAME_Heretic ? HR_SHADOW : HX_SHADOW;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(alpha, F, Actor)
{
	PROP_FIXED_PARM(id, 0);
	defaults->alpha = id;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(obituary, S, Actor)
{
	PROP_STRING_PARM(str, 0);
	info->Class->Meta.SetMetaString (AMETA_Obituary, str);
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(hitobituary, S, Actor)
{
	PROP_STRING_PARM(str, 0);
	info->Class->Meta.SetMetaString (AMETA_HitObituary, str);
}

//==========================================================================
// [SB]
//==========================================================================
DEFINE_PROPERTY(selfobituary, S, Actor)
{
	PROP_STRING_PARM(str, 0);
	info->Class->Meta.SetMetaString (AMETA_SelfObituary, str);
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(donthurtshooter, 0, Actor)
{
	info->Class->Meta.SetMetaInt (ACMETA_DontHurtShooter, true);
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(explosionradius, I, Actor)
{
	PROP_INT_PARM(id, 0);
	info->Class->Meta.SetMetaInt (ACMETA_ExplosionRadius, id);
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(explosiondamage, I, Actor)
{
	PROP_INT_PARM(id, 0);
	info->Class->Meta.SetMetaInt (ACMETA_ExplosionDamage, id);
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(deathheight, F, Actor)
{
	PROP_FIXED_PARM(h, 0);
	// AActor::Die() uses a height of 0 to mean "cut the height to 1/4",
	// so if a height of 0 is desired, store it as -1.
	info->Class->Meta.SetMetaFixed (AMETA_DeathHeight, h <= 0 ? -1 : h);
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(burnheight, F, Actor)
{
	PROP_FIXED_PARM(h, 0);
	// The note above for AMETA_DeathHeight also applies here.
	info->Class->Meta.SetMetaFixed (AMETA_BurnHeight, h <= 0 ? -1 : h);
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(maxtargetrange, F, Actor)
{
	PROP_FIXED_PARM(id, 0);
	defaults->SetExt(&ZxActorExt::maxtargetrange, id);
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(meleethreshold, F, Actor)
{
	PROP_FIXED_PARM(id, 0);
	defaults->SetExt(&ZxActorExt::meleethreshold, id);
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(meleedamage, I, Actor)
{
	PROP_INT_PARM(id, 0);
	info->Class->Meta.SetMetaInt (ACMETA_MeleeDamage, id);
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(meleerange, F, Actor)
{
	PROP_FIXED_PARM(id, 0);
	defaults->meleerange = id;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(meleesound, S, Actor)
{
	PROP_STRING_PARM(str, 0);
	info->Class->Meta.SetMetaInt (ACMETA_MeleeSound, S_FindSound(str));
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(missiletype, S, Actor)
{
	PROP_STRING_PARM(str, 0);
	info->Class->Meta.SetMetaInt (ACMETA_MissileName, FName(str));
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(missileheight, F, Actor)
{
	PROP_FIXED_PARM(id, 0);
	info->Class->Meta.SetMetaFixed (ACMETA_MissileHeight, id);
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(pushfactor, F, Actor)
{
	PROP_FIXED_PARM(id, 0);
	info->Fields.pushfactor = id;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(translation, L, Actor)
{
	PROP_INT_PARM(type, 0);

	if (type == 0)
	{
		PROP_INT_PARM(trans, 1);
		// [rc4l] uzdoom@2ec8e2c2a -- the Game directives are gone from DECORATE, so this can no
		// longer narrow the range by game filter: every actor is parsed under every game now, and
		// Strife's Translation 3 to 6 would be rejected while running Doom.
		int max = 6;// (gameinfo.gametype == GAME_Strife || (info->GameFilter&GAME_Strife)) ? 6 : 2;
		if (trans < 0 || trans > max)
		{
			I_Error ("Translation must be in the range [0,%d]", max);
		}
		defaults->Translation = TRANSLATION(TRANSLATION_Standard, trans);
	}
	else 
	{
		FRemapTable CurrentTranslation;

		CurrentTranslation.MakeIdentity();
		for(int i = 1; i < PROP_PARM_COUNT; i++)
		{
			PROP_STRING_PARM(str, i);
			// [Doruk-Aksoy] uzdoom@a505e910: a lone string naming a translation (TRNSLATE's, Ice, None, PlayerN) takes it.
			int tnum;
			if (i== 1 && PROP_PARM_COUNT == 2 && (tnum = R_FindCustomTranslation(str)) != INVALID_TRANSLATION)
			{
				defaults->Translation = tnum;
				return;
			}
			else
			{
				CurrentTranslation.AddToTranslation(str);
			}
		}
		defaults->Translation = CurrentTranslation.StoreTranslation ();
	}
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(stencilcolor, C, Actor)
{
	PROP_COLOR_PARM(color, 0);

	defaults->ExtW().fillcolor = color | (ColorMatcher.Pick (RPART(color), GPART(color), BPART(color)) << 24);
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(bloodcolor, C, Actor)
{
	PROP_COLOR_PARM(color, 0);

	PalEntry pe = color;
	pe.a = CreateBloodTranslation(pe);
	info->Class->Meta.SetMetaInt (AMETA_BloodColor, pe);
}


//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(bloodtype, Sss, Actor)
{
	PROP_STRING_PARM(str, 0)
	PROP_STRING_PARM(str1, 1)
	PROP_STRING_PARM(str2, 2)

	FName blood = str;
	// normal blood
	info->Class->Meta.SetMetaInt (AMETA_BloodType, blood);

	if (PROP_PARM_COUNT > 1)
	{
		blood = str1;
	}
	// blood splatter
	info->Class->Meta.SetMetaInt (AMETA_BloodType2, blood);

	if (PROP_PARM_COUNT > 2)
	{
		blood = str2;
	}
	// axe blood
	info->Class->Meta.SetMetaInt (AMETA_BloodType3, blood);
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(bouncetype, S, Actor)
{
	static const char *names[] = { "None", "Doom", "Heretic", "Hexen", "DoomCompat", "HereticCompat", "HexenCompat", "Grenade", "Classic", NULL };
	static const ActorBounceFlag flags[] = { BOUNCE_None,
		BOUNCE_Doom, BOUNCE_Heretic, BOUNCE_Hexen,
		BOUNCE_DoomCompat, BOUNCE_HereticCompat, BOUNCE_HexenCompat,
		BOUNCE_Grenade, BOUNCE_Classic, };
	PROP_STRING_PARM(id, 0);
	int match = MatchString(id, names);
	if (match < 0)
	{
		I_Error("Unknown bouncetype %s", id);
		match = 0;
	}
	defaults->BounceFlags &= ~(BOUNCE_TypeMask | BOUNCE_UseSeeSound);
	defaults->BounceFlags |= flags[match];
	if (defaults->BounceFlags & (BOUNCE_Actors | BOUNCE_AllActors))
	{
		// PASSMOBJ is irrelevant for normal missiles, but not for bouncers.
		defaults->flags2 |= MF2_PASSMOBJ;
	}
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(bouncefactor, F, Actor)
{
	PROP_FIXED_PARM(id, 0);
	defaults->ExtW().bouncefactor = clamp<fixed_t>(id, 0, FRACUNIT);
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(wallbouncefactor, F, Actor)
{
	PROP_FIXED_PARM(id, 0);
	defaults->ExtW().wallbouncefactor = clamp<fixed_t>(id, 0, FRACUNIT);
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(bouncecount, I, Actor)
{
	PROP_INT_PARM(id, 0);
	defaults->bouncecount = id;
}

//==========================================================================
//
// [MGOOOOOO] Ripper controls -- see features/ripper/README.md. Every budget is clamped
// non-negative because a negative one has no meaning and 0 already spells "unlimited".
//
//==========================================================================
DEFINE_PROPERTY(rippermaxdamage, I, Actor)
{
	PROP_INT_PARM(id, 0);
	info->Fields.RipperMaxDamage = MAX<int>(0, id);
}

DEFINE_PROPERTY(rippercount, I, Actor)
{
	PROP_INT_PARM(id, 0);
	info->Fields.RipperCount = MAX<int>(0, id);
}

DEFINE_PROPERTY(rippermaxcount, I, Actor)
{
	PROP_INT_PARM(id, 0);
	info->Fields.RipperMaxCount = MAX<int>(0, id);
}

DEFINE_PROPERTY(ripperdamagefactor, F, Actor)
{
	PROP_FIXED_PARM(id, 0);
	info->Fields.RipperDamageFactor = MAX<fixed_t>(0, id);
}

//==========================================================================
//
// [MGOOOOOO] Burrow controls -- see features/burrow/README.md. Clamped non-negative, as 0 already means no limit or flight speed.
//
//==========================================================================
DEFINE_PROPERTY(burrowdistance, F, Actor)
{
	PROP_FIXED_PARM(id, 0);
	defaults->ExtW().BurrowDistance = MAX<fixed_t>(0, id);
}

DEFINE_PROPERTY(burrowentertime, I, Actor)
{
	PROP_INT_PARM(id, 0);
	defaults->ExtW().BurrowEnterTime = MAX<int>(0, id);
}

DEFINE_PROPERTY(burrowexittime, I, Actor)
{
	PROP_INT_PARM(id, 0);
	defaults->ExtW().BurrowExitTime = MAX<int>(0, id);
}

DEFINE_PROPERTY(burrowcount, I, Actor)
{
	PROP_INT_PARM(id, 0);
	defaults->ExtW().BurrowCount = MAX<int>(0, id);
}

//==========================================================================
//
// [MGOOOOOO] features/sticky: the alpha a stuck actor shows its host's own view, held between 0 and 1.
//
//==========================================================================
DEFINE_PROPERTY(stickhostalpha, F, Actor)
{
	PROP_FIXED_PARM(id, 0);
	defaults->ExtW().StickHostAlpha = clamp<fixed_t>(id, 0, FRACUNIT);
}

//==========================================================================
//
// [rc4l] uzdoom@30acb7200 + dcab57b23: per-actor teleport fog. An empty string,
// "none" or "null" means spawn nothing at all, which the original could not say.
//
//==========================================================================
DEFINE_PROPERTY(telefogsourcetype, S, Actor)
{
	PROP_STRING_PARM(str, 0);
	if (!stricmp(str, "") || !stricmp(str, "none")) defaults->SetExt(&ZxActorExt::TeleFogSourceType, nullptr);
	else defaults->SetExt(&ZxActorExt::TeleFogSourceType, FindClassTentative(str, "TeleportFog"));
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(telefogdesttype, S, Actor)
{
	PROP_STRING_PARM(str, 0);
	if (!stricmp(str, "") || !stricmp(str, "none")) defaults->SetExt(&ZxActorExt::TeleFogDestType, nullptr);
	else defaults->SetExt(&ZxActorExt::TeleFogDestType, FindClassTentative(str, "TeleportFog"));
}

//==========================================================================
//
// [rc4l] uzdoom@99b2cfa14: scales the damage this actor DEALS, as opposed to
// DamageFactor which scales what it TAKES.
//
//==========================================================================
DEFINE_PROPERTY(damagemultiply, F, Actor)
{
	PROP_FIXED_PARM(id, 0);
	defaults->ExtW().DamageMultiply = id;
}

DEFINE_PROPERTY(ripperlevel, I, Actor)
{
	PROP_INT_PARM(id, 0);
	defaults->ExtW().RipperLevel = id;
}

DEFINE_PROPERTY(riplevelmin, I, Actor)
{
	PROP_INT_PARM(id, 0);
	defaults->ExtW().RipLevelMin = id;
}

DEFINE_PROPERTY(riplevelmax, I, Actor)
{
	PROP_INT_PARM(id, 0);
	defaults->ExtW().RipLevelMax = id;
}

// [MGOOOOOO] The field already existed for MBF21's DeHackEd "Rip sound"; this just makes it
// authorable in DECORATE. An empty string leaves it at 0, which means "misc/ripslop".
DEFINE_PROPERTY(ripsound, S, Actor)
{
	PROP_STRING_PARM(str, 0);
	info->Fields.RipSound = str;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(weaveindexXY, I, Actor)
{
	PROP_INT_PARM(id, 0);
	defaults->WeaveIndexXY = id;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(weaveindexZ, I, Actor)
{
	PROP_INT_PARM(id, 0);
	defaults->WeaveIndexZ = id;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(minmissilechance, I, Actor)
{
	PROP_INT_PARM(id, 0);
	defaults->MinMissileChance=id;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(damagetype, S, Actor)
{
	PROP_STRING_PARM(str, 0);
	if (!stricmp(str, "Normal")) defaults->DamageType = NAME_None;
	else defaults->DamageType=str;
}

//==========================================================================

//==========================================================================
DEFINE_PROPERTY(paintype, S, Actor)
{
	PROP_STRING_PARM(str, 0);
	if (!stricmp(str, "Normal")) info->Fields.PainType = NAME_None;
	else info->Fields.PainType=str;
}

//==========================================================================

//==========================================================================
DEFINE_PROPERTY(deathtype, S, Actor)
{
	PROP_STRING_PARM(str, 0);
	if (!stricmp(str, "Normal")) info->Fields.DeathType = NAME_None;
	else info->Fields.DeathType=str;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(damagefactor, ZF, Actor)
{
	PROP_STRING_PARM(str, 0);
	PROP_FIXED_PARM(id, 1);

	if (str == NULL)
	{
		defaults->ExtW().DamageFactor = id;
	}
	else
	{
		FName dmgType;
		if (!stricmp(str, "Normal")) dmgType = NAME_None;
		else dmgType=str;

		info->SetDamageFactor(dmgType, id);
	}
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(decal, S, Actor)
{
	PROP_STRING_PARM(str, 0);
	defaults->ExtW().DecalGenerator = (FDecalBase *)intptr_t(int(FName(str)));
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(maxstepheight, F, Actor)
{
	PROP_FIXED_PARM(i, 0);
	defaults->MaxStepHeight = i;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(maxdropoffheight, F, Actor)
{
	PROP_FIXED_PARM(i, 0);
	defaults->MaxDropOffHeight = i;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(poisondamage, Iii, Actor)
{
	PROP_INT_PARM(poisondamage, 0);
	PROP_INT_PARM(poisonduration, 1);
	PROP_INT_PARM(poisonperiod, 2);

	defaults->ExtW().PoisonDamage = poisondamage;
	if (PROP_PARM_COUNT == 1)
	{
		defaults->ExtW().PoisonDuration = INT_MIN;
	}
	else
	{
		defaults->ExtW().PoisonDuration = poisonduration;

		if (PROP_PARM_COUNT > 2)
			defaults->ExtW().PoisonPeriod = poisonperiod;
		else
			defaults->ExtW().PoisonPeriod = 0;
	}
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(poisondamagetype, S, Actor)
{
	PROP_STRING_PARM(poisondamagetype, 0);

	defaults->ExtW().PoisonDamageType = poisondamagetype;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(fastspeed, F, Actor)
{
	PROP_FIXED_PARM(i, 0);
	info->Class->Meta.SetMetaFixed (AMETA_FastSpeed, i);
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(radiusdamagefactor, F, Actor)
{
	PROP_FIXED_PARM(i, 0);
	info->Class->Meta.SetMetaFixed (AMETA_RDFactor, i);
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(cameraheight, F, Actor)
{
	PROP_FIXED_PARM(i, 0);
	info->Class->Meta.SetMetaFixed (AMETA_CameraHeight, i);
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(vspeed, F, Actor)
{
	PROP_FIXED_PARM(i, 0);
	defaults->velz = i;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(spriteangle, F, Actor)
{
	PROP_FLOAT_PARM(i, 0);
	// [Doruk-Aksoy] uzdoom@dfed6ac1fb: the rotation +SPRITEANGLE draws.
	defaults->ExtW().SpriteAngle = i;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(spriterotation, F, Actor)
{
	PROP_FLOAT_PARM(i, 0);
	// [Doruk-Aksoy] uzdoom@dfed6ac1fb: the turn its sprite's rotation takes beyond its angle.
	defaults->ExtW().SpriteRotation = i;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(visibleangles, FF, Actor)
{
	PROP_FLOAT_PARM(start, 0);
	PROP_FLOAT_PARM(end, 1);
	// [Doruk-Aksoy] uzdoom@dfa4f38c8f: the band of view angles +MASKROTATION shows it from.
	defaults->ExtW().VisibleStartAngle = start;
	defaults->ExtW().VisibleEndAngle = end;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(visiblepitch, FF, Actor)
{
	PROP_FLOAT_PARM(start, 0);
	PROP_FLOAT_PARM(end, 1);
	// [Doruk-Aksoy] uzdoom@dfa4f38c8f: the band of view pitches +MASKROTATION shows it from.
	defaults->ExtW().VisibleStartPitch = start;
	defaults->ExtW().VisibleEndPitch = end;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(lightlevel, I, Actor)
{
	PROP_INT_PARM(i, 0);
	// [Doruk-Aksoy] uzdoom@3d14cec191: the light it is drawn at in place of its sector's, kept as UZDoom's int16_t field keeps it.
	defaults->ExtW().LightLevel = (int16_t)i;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(angledrolloffset, F, Actor)
{
	PROP_FLOAT_PARM(i, 0);
	// [Doruk-Aksoy] uzdoom@19291c5e5c: the turn +ANGLEDROLL takes off its angle before leaning.
	defaults->ExtW().AngledRollOffset = i;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(leanroll, 0, Actor)
{
	// [Doruk-Aksoy] uzdoom@19291c5e5c: the standard flags for a roll that leans with its angle.
	defaults->renderflags |= RF_ROLLSPRITE;
	defaults->renderflags2 |= RF2_STRETCHPIXELS | RF2_ANGLEDROLL;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(gravity, F, Actor)
{
	PROP_FIXED_PARM(i, 0);

	if (i < 0) I_Error ("Gravity must not be negative.");
	defaults->gravity = i;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(friction, F, Actor)
{
	PROP_FIXED_PARM(i, 0);

	if (i < 0) I_Error ("Friction must not be negative.");
	defaults->Friction = i;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(species, S, Actor)
{
	PROP_STRING_PARM(n, 0);
	defaults->Species = n;
}

//==========================================================================
// [Doruk-Aksoy] features/thru-bits: UZDoom's pass-through groups, one per bit.
//==========================================================================
DEFINE_PROPERTY(thrubits, I, Actor)
{
	PROP_INT_PARM(bits, 0);
	defaults->ThruBits = bits;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(clearflags, 0, Actor)
{
	// [rc4l] uzdoom@ca012bc9b -- each word is cleared separately now that they are distinct types.
	defaults->flags = 0;
	defaults->flags2 &= MF2_ARGSDEFINED;	// this flag must not be cleared
	defaults->flags3 = 0;
	defaults->flags4 = 0;
	defaults->flags5 = 0;
	defaults->flags6 = 0;
	defaults->flags7 = 0;
	defaults->flags8 = 0;
	defaults->flags9 = 0;
	defaults->fua_flags = 0;

	// [BC] Also zero out ST's flags.
	defaults->STFlags = 0;
	defaults->NetworkFlags = 0;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(monster, 0, Actor)
{
	// sets the standard flags for a monster
	defaults->flags|=MF_SHOOTABLE|MF_COUNTKILL|MF_SOLID; 
	defaults->flags2|=MF2_PUSHWALL|MF2_MCROSS|MF2_PASSMOBJ;
	defaults->flags3|=MF3_ISMONSTER;
	defaults->flags4|=MF4_CANUSEWALLS;
}

//==========================================================================
//
// [Doruk-Aksoy] features/effects: a cosmetic actor kept as a record in the effects' pool, with the flags nothing else then touches.
//
//==========================================================================
DEFINE_PROPERTY(fua_effect, 0, Actor)
{
	SetFuaEffect(defaults);
}

// [Doruk-Aksoy] What FUA_EFFECT sets, from DECORATE or a DeHackEd "FUA Bits" line.
void SetFuaEffect(AActor *defaults)
{
	defaults->fua_flags |= FUAF_EFFECT;
	defaults->NetworkFlags |= NETFL_CLIENTSIDEONLY;
	defaults->flags |= MF_NOBLOCKMAP|MF_NOGRAVITY;
	defaults->flags2 |= MF2_NOTELEPORT;
	defaults->flags3 |= MF3_DONTSPLASH;
	defaults->flags6 |= MF6_NOTONAUTOMAP;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(projectile, 0, Actor)
{
	// sets the standard flags for a projectile
	defaults->flags|=MF_NOBLOCKMAP|MF_NOGRAVITY|MF_DROPOFF|MF_MISSILE; 
	defaults->flags2|=MF2_IMPACT|MF2_PCROSS|MF2_NOTELEPORT;
	if (gameinfo.gametype&GAME_Raven) defaults->flags5|=MF5_BLOODSPLATTER;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(activation, N, Actor)
{
	// How the thing behaves when activated by death, USESPECIAL or BUMPSPECIAL
	PROP_INT_PARM(val, 0);
	defaults->activationtype = val;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(designatedteam, I, Actor)
{
	PROP_INT_PARM(val, 0);
	// [BB] Zandronum handles teams differently.
	if(val < 0 || (val >= (signed) teams.Size() && val != TEAM_None))
		I_Error("Invalid team designation.\n");
	defaults->ExtW().DesignatedTeam = val;
}

//==========================================================================
// [BB]
//==========================================================================
DEFINE_PROPERTY(limitedtoteam, I, Actor)
{
	PROP_INT_PARM(i, 0);
	defaults->ExtW().LimitedToTeam=i+1;
}

//==========================================================================
// [BB]
//==========================================================================
DEFINE_PROPERTY(visibletoteam, I, Actor)
{
	PROP_INT_PARM(i, 0);
	defaults->ExtW().VisibleToTeam=i+1;
}

//==========================================================================
// [BB]
//==========================================================================
DEFINE_PROPERTY(visibletoplayerclass, Ssssssssssssssssssss, Actor)
{
	info->VisibleToPlayerClass.Clear();
	for(int i = 0;i < PROP_PARM_COUNT;++i)
	{
		PROP_STRING_PARM(n, i);
		if (*n != 0)
			info->VisibleToPlayerClass.Push(FindClassTentative(n, "PlayerPawn"));
	}
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(accuracy, I, Actor)
{
	PROP_INT_PARM(i, 0);
	defaults->ExtW().accuracy = i;
}

//==========================================================================
//
//==========================================================================
DEFINE_PROPERTY(stamina, I, Actor)
{
	PROP_INT_PARM(i, 0);
	defaults->ExtW().stamina = i;
}

//==========================================================================
//
// Special inventory properties
//
//==========================================================================

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(restrictedto, Ssssssssssssssssssss, Inventory)
{
	info->RestrictedToPlayerClass.Clear();
	for(int i = 0;i < PROP_PARM_COUNT;++i)
	{
		PROP_STRING_PARM(n, i);
		if (*n != 0)
			info->RestrictedToPlayerClass.Push(FindClassTentative(n, "PlayerPawn"));
	}
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(forbiddento, Ssssssssssssssssssss, Inventory)
{
	info->ForbiddenToPlayerClass.Clear();
	for(int i = 0;i < PROP_PARM_COUNT;++i)
	{
		PROP_STRING_PARM(n, i);
		if (*n != 0)
			info->ForbiddenToPlayerClass.Push(FindClassTentative(n, "PlayerPawn"));
	}
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(backpackamount, I, Ammo)
{
	PROP_INT_PARM(i, 0);
	defaults->BackpackAmount = i;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(backpackmaxamount, I, Ammo)
{
	PROP_INT_PARM(i, 0);
	defaults->BackpackMaxAmount = i;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(dropamount, I, Ammo)
{
	PROP_INT_PARM(i, 0);
	info->Class->Meta.SetMetaInt (AIMETA_DropAmount, i);
}

// [Doruk-Aksoy] uzdoom@987a07bc: a further factor on the skill's dropped ammo.
DEFINE_CLASS_PROPERTY(dropammofactormultiplier, F, Ammo)
{
	PROP_FIXED_PARM(i, 0);
	info->Class->Meta.SetMetaFixed(AMETA_DropAmmoFactorMultiplier, i);
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(armor, maxsaveamount, I, BasicArmorBonus)
{
	PROP_INT_PARM(i, 0);
	defaults->MaxSaveAmount = i;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(armor, maxbonus, I, BasicArmorBonus)
{
	PROP_INT_PARM(i, 0);
	defaults->BonusCount = i;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(armor, maxbonusmax, I, BasicArmorBonus)
{
	PROP_INT_PARM(i, 0);
	defaults->BonusMax = i;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(saveamount, I, Armor)
{
	PROP_INT_PARM(i, 0);

	// Special case here because this property has to work for 2 unrelated classes
	if (info->Class->IsDescendantOf(RUNTIME_CLASS(ABasicArmorPickup)))
	{
		((ABasicArmorPickup*)defaults)->SaveAmount=i;
	}
	else if (info->Class->IsDescendantOf(RUNTIME_CLASS(ABasicArmorBonus)))
	{
		((ABasicArmorBonus*)defaults)->SaveAmount=i;
	}
	else
	{
		I_Error("\"Armor.SaveAmount\" requires an actor of type \"Armor\"");
	}
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(savepercent, F, Armor)
{
	PROP_FIXED_PARM(i, 0);

	i = clamp(i, 0, 100*FRACUNIT)/100;
	// Special case here because this property has to work for 2 unrelated classes
	if (info->Class->IsDescendantOf(RUNTIME_CLASS(ABasicArmorPickup)))
	{
		((ABasicArmorPickup*)defaults)->SavePercent = i;
	}
	else if (info->Class->IsDescendantOf(RUNTIME_CLASS(ABasicArmorBonus)))
	{
		((ABasicArmorBonus*)defaults)->SavePercent = i;
	}
	else
	{
		I_Error("\"Armor.SavePercent\" requires an actor of type \"Armor\"\n");
	}
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(maxabsorb, I, Armor)
{
	PROP_INT_PARM(i, 0);

	// Special case here because this property has to work for 2 unrelated classes
	if (info->Class->IsDescendantOf(RUNTIME_CLASS(ABasicArmorPickup)))
	{
		((ABasicArmorPickup*)defaults)->MaxAbsorb = i;
	}
	else if (info->Class->IsDescendantOf(RUNTIME_CLASS(ABasicArmorBonus)))
	{
		((ABasicArmorBonus*)defaults)->MaxAbsorb = i;
	}
	else
	{
		I_Error("\"Armor.MaxAbsorb\" requires an actor of type \"Armor\"\n");
	}
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(maxfullabsorb, I, Armor)
{
	PROP_INT_PARM(i, 0);

	// Special case here because this property has to work for 2 unrelated classes
	if (info->Class->IsDescendantOf(RUNTIME_CLASS(ABasicArmorPickup)))
	{
		((ABasicArmorPickup*)defaults)->MaxFullAbsorb = i;
	}
	else if (info->Class->IsDescendantOf(RUNTIME_CLASS(ABasicArmorBonus)))
	{
		((ABasicArmorBonus*)defaults)->MaxFullAbsorb = i;
	}
	else
	{
		I_Error("\"Armor.MaxFullAbsorb\" requires an actor of type \"Armor\"\n");
	}
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(amount, I, Inventory)
{
	PROP_INT_PARM(i, 0);
	defaults->Amount = i;
}

//==========================================================================
//
//==========================================================================
// [Doruk-Aksoy] An item's icon by name, warning when it is missing, shared by Icon and AltHUDIcon as uzdoom@eebe09fb59.
static FTextureID LookUpIcon(Baggage &bag, FActorInfo *info, const char *i)
{
	FTextureID icon;
	if (i == NULL || i[0] == '\0')
	{
		icon.SetNull();
	}
	else
	{
		icon = TexMan.CheckForTexture(i, FTexture::TEX_MiscPatch);
		if (!icon.isValid())
		{
			// Don't print warnings if the item is for another game or if this is a shareware IWAD.
			// Strife's teaser doesn't contain all the icon graphics of the full game.
			if ((info->GameFilter == GAME_Any || info->GameFilter & gameinfo.gametype) &&
				!(gameinfo.flags&GI_SHAREWARE) && Wads.GetLumpFile(bag.Lumpnum) != 0)
			{
				bag.ScriptPosition.Message(MSG_WARNING,
					"Icon '%s' for '%s' not found\n", i, info->Class->TypeName.GetChars());
			}
		}
	}
	return icon;
}

DEFINE_CLASS_PROPERTY(icon, S, Inventory)
{
	PROP_STRING_PARM(i, 0);
	defaults->Icon = LookUpIcon(bag, info, i);
}

//==========================================================================
//
//==========================================================================
void SetHUDIcon(PClass *cls, FTextureID tex);

// [Doruk-Aksoy] uzdoom@eebe09fb59: the alternative HUD's own icon for the item, which ALTHUDCF still overrides.
DEFINE_CLASS_PROPERTY(althudicon, S, Inventory)
{
	PROP_STRING_PARM(i, 0);
	SetHUDIcon(info->Class, LookUpIcon(bag, info, i));
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(interhubamount, I, Inventory)
{
	PROP_INT_PARM(i, 0);
	defaults->InterHubAmount = i;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(maxamount, I, Inventory)
{
	PROP_INT_PARM(i, 0);
	defaults->MaxAmount = i;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(defmaxamount, 0, Inventory)
{
	defaults->MaxAmount = gameinfo.definventorymaxamount;
}


//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(pickupflash, S, Inventory)
{
	PROP_STRING_PARM(str, 0);
	defaults->PickupFlash = FindClassTentative(str, "Actor");
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(pickupmessage, T, Inventory)
{
	PROP_STRING_PARM(str, 0);
	info->Class->Meta.SetMetaString(AIMETA_PickupMessage, str);
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(pickupsound, S, Inventory)
{
	PROP_STRING_PARM(str, 0);
	defaults->PickupSound = str;
}

//==========================================================================
// Dummy for Skulltag compatibility...
//==========================================================================
DEFINE_CLASS_PROPERTY(pickupannouncerentry, S, Inventory)
{
	// [BB] Not a dummy in Zandronum.
	PROP_STRING_PARM(str, 0);
	sprintf( defaults->szPickupAnnouncerEntry, "%s", str );
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(respawntics, I, Inventory)
{
	PROP_INT_PARM(i, 0);
	defaults->RespawnTics = i;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(usesound, S, Inventory)
{
	PROP_STRING_PARM(str, 0);
	info->Fields.UseSound = str;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(givequest, I, Inventory)
{
	PROP_INT_PARM(i, 0);
	info->Class->Meta.SetMetaInt(AIMETA_GiveQuest, i);
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(lowmessage, IT, Health)
{
	PROP_INT_PARM(i, 0);
	PROP_STRING_PARM(str, 1);
	info->Class->Meta.SetMetaInt(AIMETA_LowHealth, i);
	info->Class->Meta.SetMetaString(AIMETA_LowHealthMessage, str);
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(autouse, I, HealthPickup)
{
	PROP_INT_PARM(i, 0);
	defaults->autousemode = i;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(number, I, PuzzleItem)
{
	PROP_INT_PARM(i, 0);
	defaults->PuzzleItemNumber = i;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(failmessage, T, PuzzleItem)
{
	PROP_STRING_PARM(str, 0);
	info->Class->Meta.SetMetaString(AIMETA_PuzzFailMessage, str);
}

// [Doruk-Aksoy] uzdoom@d862bf43: the sound a puzzle item makes where it fails.
DEFINE_CLASS_PROPERTY(failsound, S, PuzzleItem)
{
	PROP_STRING_PARM(str, 0);
	info->Class->Meta.SetMetaInt(AMETA_PuzzFailSound, S_FindSound(str));
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(ammogive, I, Weapon)
{
	PROP_INT_PARM(i, 0);
	defaults->AmmoGive1 = i;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(ammogive1, I, Weapon)
{
	PROP_INT_PARM(i, 0);
	defaults->AmmoGive1 = i;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(ammogive2, I, Weapon)
{
	PROP_INT_PARM(i, 0);
	defaults->AmmoGive2 = i;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(ammotype, S, Weapon)
{
	PROP_STRING_PARM(str, 0);
	if (!stricmp(str, "none") || *str == 0) defaults->AmmoType1 = NULL;
	else defaults->AmmoType1 = FindClassTentative(str, "Ammo");
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(ammotype1, S, Weapon)
{
	PROP_STRING_PARM(str, 0);
	if (!stricmp(str, "none") || *str == 0) defaults->AmmoType1 = NULL;
	else defaults->AmmoType1 = FindClassTentative(str, "Ammo");
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(ammotype2, S, Weapon)
{
	PROP_STRING_PARM(str, 0);
	if (!stricmp(str, "none") || *str == 0) defaults->AmmoType1 = NULL;
	else defaults->AmmoType2 = FindClassTentative(str, "Ammo");
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(ammouse, I, Weapon)
{
	PROP_INT_PARM(i, 0);
	defaults->AmmoUse1 = i;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(ammouse1, I, Weapon)
{
	PROP_INT_PARM(i, 0);
	defaults->AmmoUse1 = i;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(ammouse2, I, Weapon)
{
	PROP_INT_PARM(i, 0);
	defaults->AmmoUse2 = i;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(kickback, I, Weapon)
{
	PROP_INT_PARM(i, 0);
	defaults->Kickback = i;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(defaultkickback, 0, Weapon)
{
	defaults->Kickback = gameinfo.defKickback;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(readysound, S, Weapon)
{
	PROP_STRING_PARM(str, 0);
	defaults->ReadySound = str;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(selectionorder, I, Weapon)
{
	PROP_INT_PARM(i, 0);
	defaults->SelectionOrder = i;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(minselectionammo1, I, Weapon)
{
	PROP_INT_PARM(i, 0);
	defaults->MinSelAmmo1 = i;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(minselectionammo2, I, Weapon)
{
	PROP_INT_PARM(i, 0);
	defaults->MinSelAmmo2 = i;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(sisterweapon, S, Weapon)
{
	PROP_STRING_PARM(str, 0);
	defaults->SisterWeaponType = FindClassTentative(str, "Weapon");
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(upsound, S, Weapon)
{
	PROP_STRING_PARM(str, 0);
	defaults->UpSound = str;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(yadjust, F, Weapon)
{
	PROP_FIXED_PARM(i, 0);
	defaults->YAdjust = i;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(bobstyle, S, Weapon)
{
	static const char *names[] = { "Normal", "Inverse", "Alpha", "InverseAlpha", "Smooth", "InverseSmooth", NULL };
	static const int styles[] = { AWeapon::BobNormal,
		AWeapon::BobInverse, AWeapon::BobAlpha, AWeapon::BobInverseAlpha,
		AWeapon::BobSmooth, AWeapon::BobInverseSmooth, };
	PROP_STRING_PARM(id, 0);
	int match = MatchString(id, names);
	if (match < 0)
	{
		I_Error("Unknown bobstyle %s", id);
		match = 0;
	}
	defaults->BobStyle = styles[match];
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(bobspeed, F, Weapon)
{
	PROP_FIXED_PARM(i, 0);
	defaults->BobSpeed = i;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(bobrangex, F, Weapon)
{
	PROP_FIXED_PARM(i, 0);
	defaults->BobRangeX = i;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(bobrangey, F, Weapon)
{
	PROP_FIXED_PARM(i, 0);
	defaults->BobRangeY = i;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(slotnumber, I, Weapon)
{
	PROP_INT_PARM(i, 0);
	info->Class->Meta.SetMetaInt(AWMETA_SlotNumber, i);
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(slotpriority, F, Weapon)
{
	PROP_FIXED_PARM(i, 0);
	info->Class->Meta.SetMetaFixed(AWMETA_SlotPriority, i);
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(preferredskin, S, Weapon)
{
	PROP_STRING_PARM(str, 0);
	// [BB] Not a dummy in Zandronum
	defaults->PreferredSkin = str;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(number, I, WeaponPiece)
{
	PROP_INT_PARM(i, 0);
	defaults->PieceValue = 1 << (i-1);
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(weapon, S, WeaponPiece)
{
	PROP_STRING_PARM(str, 0);
	defaults->WeaponClass = FindClassTentative(str, "Weapon");
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(powerup, color, C_f, Inventory)
{
	static const char *specialcolormapnames[] = {
		"INVERSEMAP", "GOLDMAP", "REDMAP", "GREENMAP", "BLUEMAP", NULL };

	int alpha;
	PalEntry * pBlendColor;

	if (info->Class->IsDescendantOf(RUNTIME_CLASS(APowerup)))
	{
		pBlendColor = &((APowerup*)defaults)->BlendColor;
	}
	else if (info->Class->IsDescendantOf(RUNTIME_CLASS(APowerupGiver)))
	{
		pBlendColor = &((APowerupGiver*)defaults)->BlendColor;
	}
	else
	{
		I_Error("\"powerup.color\" requires an actor of type \"Powerup\"\n");
		return;
	}

	PROP_INT_PARM(mode, 0);
	PROP_INT_PARM(color, 1);

	if (mode == 1)
	{
		PROP_STRING_PARM(name, 1);

		// We must check the old special colormap names for compatibility
		int v = MatchString(name, specialcolormapnames);
		if (v >= 0)
		{
			*pBlendColor = MakeSpecialColormap(v);
			return;
		}
		// [rc4l] uzdoom@e6de24a7d with its fix uzdoom@b2452b806 folded in: a PowerupGiver may say
		// "none" to mean "leave the blend already in effect alone". The sentinel written here is
		// what APowerup::InitEffect tests for; without the return it fell through and V_GetColor
		// overwrote it, so the sentinel never reached the actor.
		else if (!stricmp(name, "none") && info->Class->IsDescendantOf(RUNTIME_CLASS(APowerupGiver)))
		{
			*pBlendColor = MakeSpecialColormap(65535);
			return;
		}

		color = V_GetColor(NULL, name);
	}
	if (PROP_PARM_COUNT > 2)
	{
		PROP_FLOAT_PARM(falpha, 2);
		alpha=int(falpha*255);
	}
	else alpha = 255/3;

	alpha=clamp<int>(alpha, 0, 255);
	if (alpha != 0) *pBlendColor = MAKEARGB(alpha, 0, 0, 0) | color;
	else *pBlendColor = 0;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(powerup, colormap, FFFfff, Inventory)
{
	PalEntry * pBlendColor;

	if (info->Class->IsDescendantOf(RUNTIME_CLASS(APowerup)))
	{
		pBlendColor = &((APowerup*)defaults)->BlendColor;
	}
	else if (info->Class->IsDescendantOf(RUNTIME_CLASS(APowerupGiver)))
	{
		pBlendColor = &((APowerupGiver*)defaults)->BlendColor;
	}
	else
	{
		I_Error("\"powerup.colormap\" requires an actor of type \"Powerup\"\n");
		return;
	}

	if (PROP_PARM_COUNT == 3)
	{
		PROP_FLOAT_PARM(r, 0);
		PROP_FLOAT_PARM(g, 1);
		PROP_FLOAT_PARM(b, 2);
		*pBlendColor = MakeSpecialColormap(AddSpecialColormap(0, 0, 0, r, g, b));
	}
	else if (PROP_PARM_COUNT == 6)
	{
		PROP_FLOAT_PARM(r1, 0);
		PROP_FLOAT_PARM(g1, 1);
		PROP_FLOAT_PARM(b1, 2);
		PROP_FLOAT_PARM(r2, 3);
		PROP_FLOAT_PARM(g2, 4);
		PROP_FLOAT_PARM(b2, 5);
		*pBlendColor = MakeSpecialColormap(AddSpecialColormap(r1, g1, b1, r2, g2, b2));
	}
	else
	{
		I_Error("\"power.colormap\" must have either 3 or 6 parameters\n");
	}
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(powerup, duration, I, Inventory)
{
	int *pEffectTics;

	if (info->Class->IsDescendantOf(RUNTIME_CLASS(APowerup)))
	{
		pEffectTics = &((APowerup*)defaults)->EffectTics;
	}
	else if (info->Class->IsDescendantOf(RUNTIME_CLASS(APowerupGiver)))
	{
		pEffectTics = &((APowerupGiver*)defaults)->EffectTics;
	}
	else
	{
		I_Error("\"powerup.duration\" requires an actor of type \"Powerup\"\n");
		return;
	}

	PROP_INT_PARM(i, 0);
	*pEffectTics = (i >= 0) ? i : -i * TICRATE;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(powerup, strength, F, Inventory)
{
	fixed_t *pStrength;

	if (info->Class->IsDescendantOf(RUNTIME_CLASS(APowerup)))
	{
		pStrength = &((APowerup*)defaults)->Strength;
	}
	else if (info->Class->IsDescendantOf(RUNTIME_CLASS(APowerupGiver)))
	{
		pStrength = &((APowerupGiver*)defaults)->Strength;
	}
	else
	{
		I_Error("\"powerup.strength\" requires an actor of type \"Powerup\"\n");
		return;
	}
	PROP_FIXED_PARM(f, 0);
	*pStrength = f;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(powerup, mode, S, Inventory)
{
	PROP_STRING_PARM(str, 0);
	FName *pMode;
	if (info->Class->IsDescendantOf(RUNTIME_CLASS(APowerup)))
	{
		pMode = &((APowerup*)defaults)->Mode;
	}
	else if (info->Class->IsDescendantOf(RUNTIME_CLASS(APowerupGiver)))
	{
		pMode = &((APowerupGiver*)defaults)->Mode;
	}
	else
	{
		I_Error("\"powerup.mode\" requires an actor of type \"Powerup\"\n");
		return;
	}
	*pMode = (FName)str;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(powerup, type, S, PowerupGiver)
{
	PROP_STRING_PARM(str, 0);

	// Yuck! What was I thinking when I decided to prepend "Power" to the name? 
	// Now it's too late to change it...
	const PClass *cls = PClass::FindClass(str);
	if (cls == NULL || !cls->IsDescendantOf(RUNTIME_CLASS(APowerup)))
	{
		FString st;
		st.Format("%s%s", strnicmp(str, "power", 5)? "Power" : "", str);
		cls = FindClassTentative(st, "Powerup");
	}

	defaults->PowerupType = cls;
}

//==========================================================================
//	[BC] These are new.
//	[TP] This now only exists for compatibility
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(rune, type, S, RuneGiver)
{
	FString typestr;

	PROP_STRING_PARM(str, 0);
	typestr.Format ("Rune%s", str);
	const PClass * runetype=PClass::FindClass(typestr);
	if (!runetype)
	{
		I_Error("Unknown rune type '%s' in '%s'\n", str, bag.Info->Class->TypeName.GetChars());
	}
	else if (!runetype->IsDescendantOf(RUNTIME_CLASS(APowerup)))
	{
		I_Error("Invalid rune type '%s' in '%s'\n", str, bag.Info->Class->TypeName.GetChars());
	}
	else
	{
		defaults->PowerupType=runetype;
	}
}

//==========================================================================
//
// [GRB] Special player properties
//
//==========================================================================

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(player, displayname, S, PlayerPawn)
{
	PROP_STRING_PARM(str, 0);
	info->Class->Meta.SetMetaString (APMETA_DisplayName, str);
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(player, soundclass, S, PlayerPawn)
{
	PROP_STRING_PARM(str, 0);

	FString tmp = str;
	tmp.ReplaceChars (' ', '_');
	info->Class->Meta.SetMetaString (APMETA_SoundClass, tmp);
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(player, face, S, PlayerPawn)
{
	PROP_STRING_PARM(str, 0);
	FString tmp = str;

	tmp.ToUpper();
	if (tmp.Len() != 3)
	{
		bag.ScriptPosition.Message(MSG_WARNING,
			"Invalid face '%s' for '%s';\nSTF replacement codes must be 3 characters.\n",
			tmp.GetChars(), info->Class->TypeName.GetChars ());
	}

	bool valid = (
		(((tmp[0] >= 'A') && (tmp[0] <= 'Z')) || ((tmp[0] >= '0') && (tmp[0] <= '9'))) &&
		(((tmp[1] >= 'A') && (tmp[1] <= 'Z')) || ((tmp[1] >= '0') && (tmp[1] <= '9'))) &&
		(((tmp[2] >= 'A') && (tmp[2] <= 'Z')) || ((tmp[2] >= '0') && (tmp[2] <= '9')))
		);
	if (!valid)
	{
		bag.ScriptPosition.Message(MSG_WARNING,
			"Invalid face '%s' for '%s';\nSTF replacement codes must be alphanumeric.\n",
			tmp.GetChars(), info->Class->TypeName.GetChars ());
	}
	
	info->Class->Meta.SetMetaString (APMETA_Face, tmp);
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(player, colorrange, I_I, PlayerPawn)
{
	PROP_INT_PARM(start, 0);
	PROP_INT_PARM(end, 1);

	if (start > end)
		swapvalues (start, end);

	info->Class->Meta.SetMetaInt (APMETA_ColorRange, (start & 255) | ((end & 255) << 8));
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(player, colorset, ISIIIiiiiiiiiiiiiiiiiiiiiiiii, PlayerPawn)
{
	PROP_INT_PARM(setnum, 0);
	PROP_STRING_PARM(setname, 1);
	PROP_INT_PARM(rangestart, 2);
	PROP_INT_PARM(rangeend, 3);
	PROP_INT_PARM(representative_color, 4);

	FPlayerColorSet color;
	color.Name = setname;
	color.Lump = -1;
	color.FirstColor = rangestart;
	color.LastColor = rangeend;
	color.RepresentativeColor = representative_color;
	color.NumExtraRanges = 0;

	if (PROP_PARM_COUNT > 5)
	{
		int count = PROP_PARM_COUNT - 5;
		int start = 5;

		while (count >= 4)
		{
			PROP_INT_PARM(range_start, start+0);
			PROP_INT_PARM(range_end, start+1);
			PROP_INT_PARM(first_color, start+2);
			PROP_INT_PARM(last_color, start+3);
			int extra = color.NumExtraRanges++;
			assert (extra < (int)countof(color.Extra));

			color.Extra[extra].RangeStart = range_start;
			color.Extra[extra].RangeEnd = range_end;
			color.Extra[extra].FirstColor = first_color;
			color.Extra[extra].LastColor = last_color;
			count -= 4;
			start += 4;
		}
		if (count != 0)
		{
			bag.ScriptPosition.Message(MSG_WARNING, "Extra ranges require 4 parameters each.\n");
		}
	}

	if (setnum < 0)
	{
		bag.ScriptPosition.Message(MSG_WARNING, "Color set number must not be negative.\n");
	}
	else
	{
		info->SetColorSet(setnum, &color);
	}
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(player, colorsetfile, ISSI, PlayerPawn)
{
	PROP_INT_PARM(setnum, 0);
	PROP_STRING_PARM(setname, 1);
	PROP_STRING_PARM(rangefile, 2);
	PROP_INT_PARM(representative_color, 3);

	FPlayerColorSet color;
	color.Name = setname;
	color.Lump = Wads.CheckNumForName(rangefile);
	color.RepresentativeColor = representative_color;
	color.NumExtraRanges = 0;

	if (setnum < 0)
	{
		bag.ScriptPosition.Message(MSG_WARNING, "Color set number must not be negative.\n");
	}
	else if (color.Lump >= 0)
	{
		info->SetColorSet(setnum, &color);
	}
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(player, clearcolorset, I, PlayerPawn)
{
	PROP_INT_PARM(setnum, 0);

	if (setnum < 0)
	{
		bag.ScriptPosition.Message(MSG_WARNING, "Color set number must not be negative.\n");
	}
	else
	{
		info->SetColorSet(setnum, NULL);
	}
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(player, attackzoffset, F, PlayerPawn)
{
	PROP_FIXED_PARM(z, 0);
	defaults->AttackZOffset = z;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(player, jumpz, F, PlayerPawn)
{
	PROP_FIXED_PARM(z, 0);
	defaults->JumpZ = z;
}

// [Doruk-Aksoy] uzdoom@b6d0d5008e: the tics a teleport freezes the player for, 0 for none.
DEFINE_CLASS_PROPERTY_PREFIX(player, teleportfreezetime, I, PlayerPawn)
{
	PROP_INT_PARM(time, 0);
	defaults->TeleportFreezeTime = time;
}

// [Doruk-Aksoy] uzdoom@73159dac: how fast a player climbs out of water up a wall, 0 for not at all.
DEFINE_CLASS_PROPERTY_PREFIX(player, waterclimbspeed, F, PlayerPawn)
{
	PROP_FIXED_PARM(speed, 0);
	defaults->WaterClimbSpeed = speed;
}

// [Doruk-Aksoy] uzdoom@e0efdd97b3 and 21b690a3c7: how far the view and the weapon bob, the view's held between 0 and 1.5.
DEFINE_CLASS_PROPERTY_PREFIX(player, viewbob, F, PlayerPawn)
{
	PROP_FIXED_PARM(bob, 0);
	defaults->ViewBob = bob;
}

// [Doruk-Aksoy] uzdoom@d354d7332f: how many tics one view bob of a moving player takes.
DEFINE_CLASS_PROPERTY_PREFIX(player, viewbobspeed, F, PlayerPawn)
{
	PROP_FIXED_PARM(speed, 0);
	defaults->ViewBobSpeed = speed;
}

// [Doruk-Aksoy] uzdoom@0d23816179: how far a flying player's body bobs.
DEFINE_CLASS_PROPERTY_PREFIX(player, flybob, F, PlayerPawn)
{
	PROP_FIXED_PARM(bob, 0);
	defaults->FlyBob = bob;
}

//==========================================================================
//
// [rc4l] Ported from qzandronum@397272811e4f71b168f1949d21369d3e91a7146c: Player.MvType selects the
// movement model. Anything that isn't MVTYPE_DOOM is rejected rather than silently falling through
// to Quake movement, so a typo in a mod is a parse error instead of a physics surprise.
//
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(player, mvtype, I, PlayerPawn)
{
	PROP_INT_PARM(type, 0);
	if (type != MVTYPE_DOOM && type != MVTYPE_QUAKE)
	{
		I_Error ("Player.MvType must be %d (Doom) or %d (Quake), got %d", MVTYPE_DOOM, MVTYPE_QUAKE, type);
	}
	defaults->MvType = type;
}

//==========================================================================
//
// [rc4l] Ported from qzandronum@397272811e4f71b168f1949d21369d3e91a7146c: the Quake movement
// tuning knobs. Every one is inert unless the pawn also sets Player.MvType 1.
//
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(player, airacceleration, F, PlayerPawn)
{
	PROP_FIXED_PARM(accel, 0);
	defaults->AirAcceleration = accel;
}

DEFINE_CLASS_PROPERTY_PREFIX(player, velocitycap, F, PlayerPawn)
{
	PROP_FIXED_PARM(cap, 0);
	defaults->VelocityCap = cap;
}

DEFINE_CLASS_PROPERTY_PREFIX(player, groundacceleration, F, PlayerPawn)
{
	PROP_FLOAT_PARM(accel, 0);
	defaults->GroundAcceleration = accel;
}

DEFINE_CLASS_PROPERTY_PREFIX(player, groundfriction, F, PlayerPawn)
{
	PROP_FLOAT_PARM(friction, 0);
	defaults->GroundFriction = friction;
}

DEFINE_CLASS_PROPERTY_PREFIX(player, cpmairacceleration, F, PlayerPawn)
{
	PROP_FLOAT_PARM(accel, 0);
	defaults->CpmAirAcceleration = accel;
}

DEFINE_CLASS_PROPERTY_PREFIX(player, cpmmaxforwardanglerad, F, PlayerPawn)
{
	PROP_FLOAT_PARM(angle, 0);
	defaults->CpmMaxForwardAngleRad = angle;
}

//==========================================================================
//
// [rc4l] Jump tuning (stage 3). Player.JumpZ already exists; these add the horizontal component
// and the second-jump system. Inert unless the pawn sets Player.MvType 1.
//
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(player, jumpxy, F, PlayerPawn)
{
	PROP_FIXED_PARM(xy, 0);
	defaults->JumpXY = xy;
}

DEFINE_CLASS_PROPERTY_PREFIX(player, jumpdelay, I, PlayerPawn)
{
	PROP_INT_PARM(tics, 0);
	defaults->JumpDelay = tics;
}

DEFINE_CLASS_PROPERTY_PREFIX(player, secondjumpxy, F, PlayerPawn)
{
	PROP_FIXED_PARM(xy, 0);
	defaults->SecondJumpXY = xy;
}

DEFINE_CLASS_PROPERTY_PREFIX(player, secondjumpz, F, PlayerPawn)
{
	PROP_FIXED_PARM(z, 0);
	defaults->SecondJumpZ = z;
}

DEFINE_CLASS_PROPERTY_PREFIX(player, secondjumpdelay, I, PlayerPawn)
{
	PROP_INT_PARM(tics, 0);
	defaults->SecondJumpDelay = tics;
}

// -1 means unlimited second jumps; 0 disables them.
DEFINE_CLASS_PROPERTY_PREFIX(player, secondjumpamount, I, PlayerPawn)
{
	PROP_INT_PARM(amount, 0);
	defaults->SecondJumpAmount = amount;
}

DEFINE_CLASS_PROPERTY_PREFIX(player, doubletapmaxtics, I, PlayerPawn)
{
	PROP_INT_PARM(tics, 0);
	defaults->DoubleTapMaxTics = tics;
}

//==========================================================================
//
// [rc4l] Traversal tuning (stage 4). Inert unless the pawn sets MvType 1 AND the matching MV_*
// flag, so adding these to a class changes nothing on its own.
//
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(player, crouchslideacceleration, F, PlayerPawn)
{
	PROP_FLOAT_PARM(accel, 0);
	defaults->CrouchSlideAcceleration = accel;
}

DEFINE_CLASS_PROPERTY_PREFIX(player, crouchslidefriction, F, PlayerPawn)
{
	PROP_FLOAT_PARM(friction, 0);
	defaults->CrouchSlideFriction = friction;
}

DEFINE_CLASS_PROPERTY_PREFIX(player, crouchslidemaxtics, F, PlayerPawn)
{
	PROP_FLOAT_PARM(tics, 0);
	defaults->CrouchSlideMaxTics = tics;
}

DEFINE_CLASS_PROPERTY_PREFIX(player, crouchslideregen, F, PlayerPawn)
{
	PROP_FLOAT_PARM(regen, 0);
	defaults->CrouchSlideRegen = regen;
}

DEFINE_CLASS_PROPERTY_PREFIX(player, crouchslideeffectinterval, I, PlayerPawn)
{
	PROP_INT_PARM(tics, 0);
	defaults->CrouchSlideEffectInterval = tics;
}

DEFINE_CLASS_PROPERTY_PREFIX(player, wallclimbspeed, F, PlayerPawn)
{
	PROP_FIXED_PARM(speed, 0);
	defaults->WallClimbSpeed = speed;
}

DEFINE_CLASS_PROPERTY_PREFIX(player, wallclimbfriction, F, PlayerPawn)
{
	PROP_FLOAT_PARM(friction, 0);
	defaults->WallClimbFriction = friction;
}

DEFINE_CLASS_PROPERTY_PREFIX(player, wallclimbmaxtics, F, PlayerPawn)
{
	PROP_FLOAT_PARM(tics, 0);
	defaults->WallClimbMaxTics = tics;
}

DEFINE_CLASS_PROPERTY_PREFIX(player, wallclimbregen, F, PlayerPawn)
{
	PROP_FLOAT_PARM(regen, 0);
	defaults->WallClimbRegen = regen;
}

DEFINE_CLASS_PROPERTY_PREFIX(player, wallclimbeffectinterval, I, PlayerPawn)
{
	PROP_INT_PARM(tics, 0);
	defaults->WallClimbEffectInterval = tics;
}

DEFINE_CLASS_PROPERTY_PREFIX(player, airwallrunmaxtics, F, PlayerPawn)
{
	PROP_FLOAT_PARM(tics, 0);
	defaults->AirWallRunMaxTics = tics;
}

DEFINE_CLASS_PROPERTY_PREFIX(player, airwallrunregen, F, PlayerPawn)
{
	PROP_FLOAT_PARM(regen, 0);
	defaults->AirWallRunRegen = regen;
}

DEFINE_CLASS_PROPERTY_PREFIX(player, airwallrunminvelocity, F, PlayerPawn)
{
	PROP_FIXED_PARM(velocity, 0);
	defaults->AirWallRunMinVelocity = velocity;
}

// [rc4l] Player.EffectActor "<slot>" "<class>" -- the cosmetic actor emitted while a traversal move
// runs. An unknown slot name is a parse error rather than a silent no-op, since a typo would
// otherwise look like "my dust just doesn't appear".
DEFINE_CLASS_PROPERTY_PREFIX(player, effectactor, SS, PlayerPawn)
{
	PROP_STRING_PARM(slot, 0);
	PROP_STRING_PARM(className, 1);

	int index;
	if ( stricmp( slot, "CrouchSlide" ) == 0 )
		index = EA_CROUCH_SLIDE;
	else if ( stricmp( slot, "WallClimb" ) == 0 )
		index = EA_WALL_CLIMB;
	else if ( stricmp( slot, "Footstep" ) == 0 )
		index = EA_FOOTSTEP;
	else
	{
		I_Error( "Unknown Player.EffectActor slot '%s' (expected CrouchSlide, WallClimb or Footstep)", slot );
		return;
	}

	defaults->EffectActors[index] = ( className[0] != '\0' )
		? PClass::FindClass( className )
		: NULL;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(player, GruntSpeed, F, PlayerPawn)
{
	PROP_FIXED_PARM(z, 0);
	defaults->GruntSpeed = z;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(player, FallingScreamSpeed, FF, PlayerPawn)
{
	PROP_FIXED_PARM(minz, 0);
	PROP_FIXED_PARM(maxz, 0);
	defaults->FallingScreamMinSpeed = minz;
	defaults->FallingScreamMaxSpeed = maxz;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(player, spawnclass, L, PlayerPawn)
{
	PROP_INT_PARM(type, 0);

	if (type == 0)
	{
		PROP_INT_PARM(val, 1);
		if (val > 0) defaults->SpawnMask |= 1<<(val-1);
	}
	else 
	{
		for(int i=1; i<PROP_PARM_COUNT; i++)
		{
			PROP_STRING_PARM(str, i);

			if (!stricmp(str, "Any"))
				defaults->SpawnMask = 0;
			else if (!stricmp(str, "Fighter"))
				defaults->SpawnMask |= 1;
			else if (!stricmp(str, "Cleric"))
				defaults->SpawnMask |= 2;
			else if (!stricmp(str, "Mage"))
				defaults->SpawnMask |= 4;

		}
	}
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(player, viewheight, F, PlayerPawn)
{
	PROP_FIXED_PARM(z, 0);
	defaults->ViewHeight = z;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(player, userange, F, PlayerPawn)
{
	PROP_FIXED_PARM(z, 0);
	defaults->UseRange = z;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(player, aircapacity, F, PlayerPawn)
{
	PROP_FIXED_PARM(z, 0);
	defaults->AirCapacity = z;
}

//==========================================================================
//
//==========================================================================
// [rc4l] Extended to four tiers (walk, run, crouch-walk, crouch-run) for features/quake-movement.
// Omitted tiers mirror the ones before them, so `Player.ForwardMove 1` and `Player.ForwardMove 1, 1`
// mean exactly what they always did and no existing class changes.
DEFINE_CLASS_PROPERTY_PREFIX(player, forwardmove, F_fff, PlayerPawn)
{
	PROP_FIXED_PARM(m, 0);
	defaults->ForwardMove1 = defaults->ForwardMove2 = m;
	if (PROP_PARM_COUNT > 1)
	{
		PROP_FIXED_PARM(m2, 1);
		defaults->ForwardMove2 = m2;
	}
	defaults->ForwardMove3 = defaults->ForwardMove1;
	defaults->ForwardMove4 = defaults->ForwardMove2;
	if (PROP_PARM_COUNT > 2)
	{
		PROP_FIXED_PARM(m3, 2);
		defaults->ForwardMove3 = m3;
	}
	if (PROP_PARM_COUNT > 3)
	{
		PROP_FIXED_PARM(m4, 3);
		defaults->ForwardMove4 = m4;
	}
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(player, sidemove, F_fff, PlayerPawn)
{
	PROP_FIXED_PARM(m, 0);
	defaults->SideMove1 = defaults->SideMove2 = m;
	if (PROP_PARM_COUNT > 1)
	{
		PROP_FIXED_PARM(m2, 1);
		defaults->SideMove2 = m2;
	}
	defaults->SideMove3 = defaults->SideMove1;
	defaults->SideMove4 = defaults->SideMove2;
	if (PROP_PARM_COUNT > 2)
	{
		PROP_FIXED_PARM(m3, 2);
		defaults->SideMove3 = m3;
	}
	if (PROP_PARM_COUNT > 3)
	{
		PROP_FIXED_PARM(m4, 3);
		defaults->SideMove4 = m4;
	}
}

//==========================================================================
//
// [rc4l] Crouch and footstep tuning (features/quake-movement stage 5). CrouchScale and
// CrouchChangeSpeed default to the engine's historic constants, so they are behaviour-neutral
// unless a class overrides them; the footstep properties only do anything under MvType 1.
//
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(player, crouchscale, F, PlayerPawn)
{
	PROP_FIXED_PARM(scale, 0);
	// A scale above 1 would mean "crouching makes you taller", and 0 would collapse the pawn to
	// nothing and wedge it in the floor; clamp rather than trust the author.
	defaults->CrouchScale = clamp<fixed_t>( scale, FRACUNIT / 16, FRACUNIT );
}

DEFINE_CLASS_PROPERTY_PREFIX(player, crouchchangespeed, F, PlayerPawn)
{
	PROP_FIXED_PARM(speed, 0);
	// Zero would make crouching never complete; negative would invert it.
	defaults->CrouchChangeSpeed = ( speed > 0 ) ? speed : fixed_t( FRACUNIT / 12 );
}

DEFINE_CLASS_PROPERTY_PREFIX(player, footstepinterval, I, PlayerPawn)
{
	PROP_INT_PARM(tics, 0);
	defaults->FootstepInterval = tics;
}

DEFINE_CLASS_PROPERTY_PREFIX(player, footstepvolume, F, PlayerPawn)
{
	PROP_FLOAT_PARM(volume, 0);
	defaults->FootstepVolume = volume;
}

// Per move tier: walk, run, crouch-walk, crouch-run. Omitted tiers mirror the ones before them.
DEFINE_CLASS_PROPERTY_PREFIX(player, footstepsenabled, I_iii, PlayerPawn)
{
	PROP_INT_PARM(e1, 0);
	defaults->FootstepsEnabled1 = defaults->FootstepsEnabled2 = ( e1 != 0 );
	if (PROP_PARM_COUNT > 1)
	{
		PROP_INT_PARM(e2, 1);
		defaults->FootstepsEnabled2 = ( e2 != 0 );
	}
	defaults->FootstepsEnabled3 = defaults->FootstepsEnabled1;
	defaults->FootstepsEnabled4 = defaults->FootstepsEnabled2;
	if (PROP_PARM_COUNT > 2)
	{
		PROP_INT_PARM(e3, 2);
		defaults->FootstepsEnabled3 = ( e3 != 0 );
	}
	if (PROP_PARM_COUNT > 3)
	{
		PROP_INT_PARM(e4, 3);
		defaults->FootstepsEnabled4 = ( e4 != 0 );
	}
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(player, maxhealth, I, PlayerPawn)
{
	PROP_INT_PARM(z, 0);
	defaults->MaxHealth = z;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(player, mugshotmaxhealth, I, PlayerPawn)
{
	PROP_INT_PARM(z, 0);
	defaults->MugShotMaxHealth = z;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(player, runhealth, I, PlayerPawn)
{
	PROP_INT_PARM(z, 0);
	defaults->RunHealth = z;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(player, morphweapon, S, PlayerPawn)
{
	PROP_STRING_PARM(z, 0);
	defaults->MorphWeapon = FName(z);
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(player, flechettetype, S, PlayerPawn)
{
	PROP_STRING_PARM(str, 0);
	defaults->FlechetteType = FindClassTentative(str, "ArtiPoisonBag");
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(player, scoreicon, S, PlayerPawn)
{
	PROP_STRING_PARM(z, 0);
	defaults->ScoreIcon = TexMan.CheckForTexture(z, FTexture::TEX_MiscPatch);
	if (!defaults->ScoreIcon.isValid())
	{
		bag.ScriptPosition.Message(MSG_WARNING,
			"Icon '%s' for '%s' not found\n", z, info->Class->TypeName.GetChars ());
	}
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(player, crouchsprite, S, PlayerPawn)
{
	PROP_STRING_PARM(z, 0);
	if (strlen(z) == 4)
	{
		defaults->crouchsprite = GetSpriteIndex (z);
	}
	else if (*z == 0)
	{
		defaults->crouchsprite = 0;
	}
	else
	{
		I_Error("Sprite name must have exactly 4 characters");
	}
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(player, damagescreencolor, Cfs, PlayerPawn)
{
	PROP_COLOR_PARM(c, 0);

	PalEntry color = c;

	if (PROP_PARM_COUNT < 3)		// Because colors count as 2 parms
	{
		color.a = 255;
		defaults->DamageFade = color;
	}
	else if (PROP_PARM_COUNT < 4)
	{
		PROP_FLOAT_PARM(a, 2);

		color.a = BYTE(255 * clamp(a, 0.f, 1.f));
		defaults->DamageFade = color;
	}
	else
	{
		PROP_FLOAT_PARM(a, 2);
		PROP_STRING_PARM(type, 3);

		color.a = BYTE(255 * clamp(a, 0.f, 1.f));
		info->SetPainFlash(type, color);
	}
}

//==========================================================================
//
// [GRB] Store start items in drop item list
//
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(player, startitem, S_i, PlayerPawn)
{
	PROP_STRING_PARM(str, 0);

	// create a linked list of startitems
	if (!bag.DropItemSet)
	{
		bag.DropItemSet = true;
		bag.DropItemList = NULL;
	}

	FDropItem * di=new FDropItem;

	di->Name = str;
	di->probability = 255;
	di->amount = 1;
	if (PROP_PARM_COUNT > 1)
	{
		PROP_INT_PARM(amt, 1);
		di->amount = amt;
	}
	di->Next = bag.DropItemList;
	bag.DropItemList = di;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(player, invulnerabilitymode, S, PlayerPawn)
{
	PROP_STRING_PARM(str, 0);
	info->Class->Meta.SetMetaInt (APMETA_InvulMode, (FName)str);
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(player, healradiustype, S, PlayerPawn)
{
	PROP_STRING_PARM(str, 0);
	info->Class->Meta.SetMetaInt (APMETA_HealingRadius, (FName)str);
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(player, hexenarmor, FFFFF, PlayerPawn)
{
	for (int i=0;i<5;i++)
	{
		PROP_FIXED_PARM(val, i);
		info->Class->Meta.SetMetaFixed (APMETA_Hexenarmor0+i, val);
	}
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(player, portrait, S, PlayerPawn)
{
	PROP_STRING_PARM(val, 0);
	info->Class->Meta.SetMetaString (APMETA_Portrait, val);
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(player, weaponslot, ISsssssssssssssssssssssssssssssssssssssssssss, PlayerPawn)
{
	PROP_INT_PARM(slot, 0);

	if (slot < 0 || slot > 9)
	{
		I_Error("Slot must be between 0 and 9.");
	}
	else
	{
		FString weapons;

		for(int i = 1; i < PROP_PARM_COUNT; ++i)
		{
			PROP_STRING_PARM(str, i);
			weapons << ' ' << str;
		}
		info->Class->Meta.SetMetaString(APMETA_Slot0 + slot, &weapons[1]);
	}
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(playerclass, S, MorphProjectile)
{
	PROP_STRING_PARM(str, 0);
	defaults->PlayerClass = FName(str);
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(monsterclass, S, MorphProjectile)
{
	PROP_STRING_PARM(str, 0);
	defaults->MonsterClass = FName(str);
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(duration, I, MorphProjectile)
{
	PROP_INT_PARM(i, 0);
	defaults->Duration = i >= 0 ? i : -i*TICRATE;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(morphstyle, M, MorphProjectile)
{
	PROP_INT_PARM(i, 0);
	defaults->MorphStyle = i;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(morphflash, S, MorphProjectile)
{
	PROP_STRING_PARM(str, 0);
	defaults->MorphFlash = FName(str);
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(unmorphflash, S, MorphProjectile)
{
	PROP_STRING_PARM(str, 0);
	defaults->UnMorphFlash = FName(str);
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(playerclass, S, PowerMorph)
{
	PROP_STRING_PARM(str, 0);
	defaults->PlayerClass = FName(str);
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(morphstyle, M, PowerMorph)
{
	PROP_INT_PARM(i, 0);
	defaults->MorphStyle = i;
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(morphflash, S, PowerMorph)
{
	PROP_STRING_PARM(str, 0);
	defaults->MorphFlash = FName(str);
}

//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(unmorphflash, S, PowerMorph)
{
	PROP_STRING_PARM(str, 0);
	defaults->UnMorphFlash = FName(str);
}

// [Doruk-Aksoy] uzdoom@2c09a443: the MorphedMonster a monster holding this powerup turns into.
DEFINE_CLASS_PROPERTY(monsterclass, S, PowerMorph)
{
	PROP_STRING_PARM(str, 0);
	info->Class->Meta.SetMetaInt(AMETA_MorphMonsterClass, FName(str).GetIndex());
}

// [Doruk-Aksoy] uzdoom@cde450dd: whether a reflection keeps the attack's own damage type, 1, or deals Reflection damage, 0.
DEFINE_CLASS_PROPERTY(reflecttype, I, PowerReflection)
{
	PROP_INT_PARM(type, 0);
	info->Class->Meta.SetMetaInt(AMETA_ReflectType, type);
}

// [Doruk-Aksoy] UZDoom's PowerSpeed.NoTrail, the NOTRAIL flag as a property: any value but 0 leaves no trail.
DEFINE_CLASS_PROPERTY(notrail, I, PowerSpeed)
{
	PROP_INT_PARM(notrail, 0);
	if (notrail != 0) defaults->SpeedFlags |= PSF_NOTRAIL;
	else defaults->SpeedFlags &= ~PSF_NOTRAIL;
}

//==========================================================================
// [TP]
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX( player, maxskinsizefactor, F_F, PlayerPawn )
{
	PROP_FIXED_PARM( widthfactor, 0 );
	PROP_FIXED_PARM( heightfactor, 1 );

	if ( widthfactor < 0 || heightfactor < 0 )
		I_Error( "Maximum skin size factors may not be negative.");

	info->Class->Meta.SetMetaFixed( APMETA_MaxSkinWidthFactor, widthfactor );
	info->Class->Meta.SetMetaFixed( APMETA_MaxSkinHeightFactor, heightfactor );
}

//==========================================================================
// [AK]
//==========================================================================
DEFINE_CLASS_PROPERTY(stillbobspeed, F, Weapon)
{
	PROP_FIXED_PARM(i, 0);
	defaults->StillBobSpeed = i;
}

//==========================================================================
// [AK]
//==========================================================================
DEFINE_CLASS_PROPERTY(stillbobrange, F, Weapon)
{
	PROP_FIXED_PARM(i, 0);
	defaults->StillBobRange = i;
}

//==========================================================================
// [JM]
//==========================================================================
DEFINE_CLASS_PROPERTY(swaystyle, S, Weapon)
{
	static const char* names[] = { "Normal", "DownOnly", "UpOnly", "HorizontalOnly", NULL };
	static const int styles[] = { WEAPON_SWAY_NORMAL, WEAPON_SWAY_DOWNONLY, WEAPON_SWAY_UPONLY, WEAPON_SWAY_HORIZONTALONLY };
	PROP_STRING_PARM(id, 0);
	int match = MatchString(id, names);
	if (match < 0)
	{
		I_Error("Unknown swaystyle %s", id);
		match = 0;
	}
	defaults->SwayStyle = styles[match];
}

//==========================================================================
// [JM]
//==========================================================================
DEFINE_CLASS_PROPERTY(viewswayspeed, F, Weapon)
{
	PROP_FIXED_PARM(i, 0);
	defaults->ViewSwaySpeed = i;
}

//==========================================================================
// [AK]
//==========================================================================
DEFINE_CLASS_PROPERTY(motionswayspeed, F, Weapon)
{
	PROP_FIXED_PARM(i, 0);
	defaults->MotionSwaySpeed = i;
}

//==========================================================================
// [AK]
//==========================================================================
DEFINE_CLASS_PROPERTY(jumpswayspeed, F, Weapon)
{
	PROP_FIXED_PARM(i, 0);
	defaults->JumpSwaySpeed = i;
}

//==========================================================================
// [JM]
//==========================================================================
DEFINE_CLASS_PROPERTY(viewpitchstyle, S, Weapon)
{
	static const char* names[] = { "Full", "UpOnly", "DownOnly", "DownAndUp", "Centered", NULL };
	static const int styles[] = { WEAPON_PITCH_FULL, WEAPON_PITCH_UPONLY, WEAPON_PITCH_DOWNONLY, WEAPON_PITCH_DOWNANDUP, WEAPON_PITCH_CENTERED };
	PROP_STRING_PARM(id, 0);
	int match = MatchString(id, names);
	if (match < 0)
	{
		I_Error("Unknown viewpitchstyle %s", id);
		match = 0;
	}
	defaults->ViewPitchStyle = styles[match];
}

//==========================================================================
// [JM]
//==========================================================================
DEFINE_CLASS_PROPERTY(viewpitchoffset, F, Weapon)
{
	PROP_FIXED_PARM(i, 0);
	defaults->ViewPitchOffset = i;
}

//==========================================================================
// [Doruk-Aksoy] uzdoom@0b93aef776: the scale the weapon's layers draw at, 1.0 by 1.2 by default.
//==========================================================================
DEFINE_CLASS_PROPERTY(weaponscalex, F, Weapon)
{
	PROP_FIXED_PARM(i, 0);
	info->Class->Meta.SetMetaFixed(AMETA_WeaponScaleX, i);
}

DEFINE_CLASS_PROPERTY(weaponscaley, F, Weapon)
{
	PROP_FIXED_PARM(i, 0);
	info->Class->Meta.SetMetaFixed(AMETA_WeaponScaleY, i);
}

//==========================================================================
// [Doruk-Aksoy] uzdoom@cabe0c583e: a multiplier for the holder's turn and look, as FOVScale's without the zoom.
//==========================================================================
DEFINE_CLASS_PROPERTY(lookscale, F, Weapon)
{
	PROP_FIXED_PARM(i, 0);
	info->Class->Meta.SetMetaFixed(AMETA_LookScale, i);
}

//==========================================================================
// [rc4l] Ported from zandronum@f6f2e6ee1991123e36a712985f37df73bf1e1ace, which took it from Q-Zandronum.
//==========================================================================
DEFINE_CLASS_PROPERTY_PREFIX(player, rejumpdelay, I, PlayerPawn)
{
	PROP_INT_PARM(i, 0);
	defaults->RejumpDelay = i;
}
