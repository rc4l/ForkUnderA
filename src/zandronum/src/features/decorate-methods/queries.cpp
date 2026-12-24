// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] uzdoom@a8e7a7c9c9 actor.zs, doombase.zs, morph.zs, inventory_util.zs, serpent.zs, base.zs and compatibility.zs: the methods that read and change nothing.

#include "actor.h"
#include "a_pickups.h"
#include "a_sharedglobal.h"
#include "d_player.h"
#include "decallib.h"
#include "dthinker.h"
#include "g_level.h"
#include "gi.h"
#include "gstrings.h"
#include "info.h"
#include "m_fixed.h"
#include "p_conversation.h"
#include "p_enemy.h"
#include "p_local.h"
#include "r_data/renderstyle.h"
#include "s_sound.h"
#include "features/decorate-methods/classmeta.h"
#include "features/decorate-methods/methodtable.h"
#include "features/decorate-methods/computation/methods_compute.h"
#include "features/reverse-gravity/reversegravity.h"

namespace zx { namespace decoratemethods {

namespace {

AMorphedMonster *MorphedOf(AActor *self)
{
	return self->IsKindOf(RUNTIME_CLASS(AMorphedMonster)) ? static_cast<AMorphedMonster *>(self) : NULL;
}

// [Doruk-Aksoy] A class's own damage factor for a type, NULL for none.
const fixed_t *FactorOf(const PClass *cls, FName type)
{
	const DmgFactors *df = cls->ActorInfo != NULL ? cls->ActorInfo->DamageFactors : NULL;
	return df != NULL ? df->CheckKey(type) : NULL;
}

ExpVal GetMaxHealth(AActor *self, const MethodArgs &a)
{
	if (!self->IsKindOf(RUNTIME_CLASS(APlayerPawn)))
		return IntResult(self->SpawnHealth());
	// [Doruk-Aksoy] Ours has no BonusHealth, so its upgrades are stamina alone.
	return IntResult(static_cast<APlayerPawn *>(self)->GetMaxHealth() + (a.Bool(0) ? self->Ext().stamina : 0));
}

ExpVal SpawnHealth(AActor *self, const MethodArgs &)
{
	return IntResult(self->SpawnHealth());
}

ExpVal GetBobOffset(AActor *self, const MethodArgs &a)
{
	return FloatResult(FIXED2DBL(self->GetBobOffset(FLOAT2FIXED(a.Float(0)))));
}

ExpVal GetCameraHeight(AActor *self, const MethodArgs &)
{
	return FloatResult(ComputeCameraHeight(CameraHeightOf(self->GetClass()), FIXED2DBL(self->height)));
}

ExpVal GetDeathHeight(AActor *self, const MethodArgs &)
{
	const FMetaTable &meta = self->GetClass()->Meta;
	return FloatResult(ComputeDeathHeight(FIXED2DBL(self->height), self->DamageType == NAME_Fire,
		FIXED2DBL(meta.GetMetaFixed(AMETA_BurnHeight, FLOAT2FIXED(-1.))), FIXED2DBL(meta.GetMetaFixed(AMETA_DeathHeight, FLOAT2FIXED(-1.)))));
}

ExpVal GetRenderStyle(AActor *self, const MethodArgs &)
{
	for (int i = 0; i < STYLE_Count; i++)
	{
		if (self->RenderStyle == LegacyRenderStyles[i])
			return IntResult(i);
	}
	return IntResult(-1);
}

ExpVal GetCharacterName(AActor *self, const MethodArgs &)
{
	const FStrifeDialogueNode *conversation = self->Ext().Conversation;
	if (conversation != NULL && conversation->SpeakerName != NULL && conversation->SpeakerName[0] != 0)
	{
		const char *name = conversation->SpeakerName;
		return StringResult(name[0] == '$' ? GStrings(name + 1) : name);
	}
	return StringResult(self->GetTag());
}

ExpVal GetDecalName(AActor *self, const MethodArgs &)
{
	const FDecalBase *decal = self->Ext().DecalGenerator;
	return NameResult(decal != NULL ? decal->GetName() : FName(NAME_None));
}

ExpVal GetReplacee(AActor *, const MethodArgs &a)
{
	const PClass *cls = a.Class(0);
	return ClassResult(cls != NULL && cls->ActorInfo != NULL ? cls->ActorInfo->GetReplacee()->Class : NULL);
}

ExpVal GetReplacement(AActor *, const MethodArgs &a)
{
	const PClass *cls = a.Class(0);
	return ClassResult(cls != NULL && cls->ActorInfo != NULL ? cls->GetReplacement() : NULL);
}

ExpVal GetSpawnableType(AActor *, const MethodArgs &a)
{
	return ClassResult(P_GetSpawnableType(a.Int(0)));
}

ExpVal GetSpriteIndex(AActor *, const MethodArgs &a)
{
	return IntResult(::GetSpriteIndex(a.Name(0).GetChars(), false));
}

ExpVal GetStatNum(AActor *self, const MethodArgs &)
{
	return IntResult(self->GetStatNum());
}

ExpVal GetAmmoCapacity(AActor *self, const MethodArgs &a)
{
	const PClass *type = a.Class(0);
	if (type == NULL || !type->IsDescendantOf(RUNTIME_CLASS(AInventory)))
		return IntResult(0);
	const AInventory *item = self->FindInventory(type);
	return IntResult(item != NULL ? item->MaxAmount : static_cast<AInventory *>(GetDefaultByType(type))->MaxAmount);
}

// [Doruk-Aksoy] Ours reads GameInfo's BasicArmorClass and HexenArmorClass without honouring them, so these are the base classes.
ExpVal GetBasicArmorClass(AActor *, const MethodArgs &)
{
	return ClassResult(RUNTIME_CLASS(ABasicArmor));
}

ExpVal GetHexenArmorClass(AActor *, const MethodArgs &)
{
	return ClassResult(RUNTIME_CLASS(AHexenArmor));
}

ExpVal GetMorphStyle(AActor *self, const MethodArgs &)
{
	const AMorphedMonster *morphed = MorphedOf(self);
	return IntResult(self->player != NULL ? self->player->MorphStyle : morphed != NULL ? morphed->MorphStyle : 0);
}

ExpVal GetMorphTics(AActor *self, const MethodArgs &)
{
	const AMorphedMonster *morphed = MorphedOf(self);
	return IntResult(self->player != NULL ? self->player->morphTics : morphed != NULL ? ComputeMorphTics(morphed->UnmorphTime, level.time) : 0);
}

ExpVal GetMorphExitFlash(AActor *self, const MethodArgs &)
{
	const AMorphedMonster *morphed = MorphedOf(self);
	return ClassResult(self->player != NULL ? self->player->MorphExitFlash : morphed != NULL ? morphed->MorphExitFlash : NULL);
}

ExpVal GetBloodType(AActor *self, const MethodArgs &a)
{
	return ClassResult(self->GetBloodType(a.Int(0)));
}

ExpVal ApplyDamageFactor(AActor *self, const MethodArgs &a)
{
	int damage = int(a.Int(1) * FIXED2DBL(self->Ext().DamageFactor));
	if (damage > 0)
		damage = DamageTypeDefinition::ApplyMobjDamageFactor(damage, a.Name(0), self->GetClass()->ActorInfo->DamageFactors);
	return IntResult(damage);
}

ExpVal ApplyDamageFactors(AActor *, const MethodArgs &a)
{
	const PClass *cls = a.Class(0);
	const DmgFactors *df = cls != NULL && cls->ActorInfo != NULL ? cls->ActorInfo->DamageFactors : NULL;
	if (df == NULL || df->CountUsed() == 0)
		return IntResult(a.Int(3));
	const fixed_t *typed = FactorOf(cls, a.Name(1)), *fallback = FactorOf(cls, NAME_None);
	const double typedValue = typed != NULL ? FIXED2DBL(*typed) : 0, fallbackValue = fallback != NULL ? FIXED2DBL(*fallback) : 0;
	return IntResult(ComputeApplyFactors(a.Int(2), typed != NULL ? &typedValue : NULL, fallback != NULL ? &fallbackValue : NULL));
}

// [Doruk-Aksoy] Ours's items each pass the damage on down the chain, as P_DamageMobj asks them.
ExpVal GetModifiedDamage(AActor *self, const MethodArgs &a)
{
	int damage = a.Int(1);
	if (self->Inventory != NULL)
		self->Inventory->ModifyDamage(damage, a.Name(0), damage, a.Bool(2));
	return IntResult(damage);
}

ExpVal HasConversation(AActor *self, const MethodArgs &)
{
	return BoolResult(self->Ext().Conversation != NULL);
}

ExpVal CanTalk(AActor *self, const MethodArgs &)
{
	return BoolResult(self->Ext().Conversation != NULL && self->health > 0 && !(self->flags4 & MF4_INCOMBAT));
}

ExpVal CanRaise(AActor *self, const MethodArgs &)
{
	return BoolResult(P_Thing_CanRaise(self));
}

// [Doruk-Aksoy] Ours keeps a damage expression in Damage itself, so no damage is a Damage of 0.
ExpVal IsZeroDamage(AActor *self, const MethodArgs &)
{
	return BoolResult(self->Damage == 0);
}

ExpVal IsActorPlayingSound(AActor *self, const MethodArgs &a)
{
	return BoolResult(S_IsActorPlayingSomething(self, a.Int(0), a.Sound(1)));
}

ExpVal IsClientSide(AActor *self, const MethodArgs &)
{
	return BoolResult((self->ObjectFlags & OF_ClientSide) != 0);
}

ExpVal PitchFromVel(AActor *self, const MethodArgs &)
{
	// [MGOOOOOO] features/reverse-gravity: in a half-turned player's own frame, as DECORATE reads its pitch.
	return FloatResult(zx::reversegravity::BodyPitch(self, ComputePitchFromVel(FIXED2DBL(self->velx), FIXED2DBL(self->vely), FIXED2DBL(self->velz))));
}

ExpVal Tics2Seconds(AActor *, const MethodArgs &a)
{
	return IntResult(ComputeTicsToSeconds(a.Int(0)));
}

ExpVal BAM(AActor *, const MethodArgs &a)
{
	return IntResult(ComputeBam(a.Float(0)));
}

ExpVal G_SkillName(AActor *, const MethodArgs &)
{
	return StringResult(::G_SkillName());
}

// [Doruk-Aksoy] UZDoom's SKILLP_ numbers in its order, the integer ones then the float ones, as ours numbers them; ours has no PlayerRespawn.
const int kSkillInts[] = { SKILLP_FastMonsters, SKILLP_Respawn, SKILLP_RespawnLimit, SKILLP_DisableCheats, SKILLP_AutoUseHealth, SKILLP_SpawnFilter,
	SKILLP_EasyBossBrain, SKILLP_ACSReturn, SKILLP_NoPain, SKILLP_EasyKey, SKILLP_SlowMonsters, SKILLP_Infight, -1, SKILLP_SpawnMulti,
	SKILLP_InstantReaction, SKILLP_SpawnMultiCoopOnly };
const int kSkillFloats[] = { SKILLP_AmmoFactor, SKILLP_DropAmmoFactor, SKILLP_ArmorFactor, SKILLP_HealthFactor, SKILLP_DamageFactor,
	SKILLP_Aggressiveness, SKILLP_MonsterHealth, SKILLP_FriendlyHealth, SKILLP_KickbackFactor };

ExpVal G_SkillPropertyInt(AActor *, const MethodArgs &a)
{
	const int prop = ComputeSkillPropertyIndex(a.Int(0), kSkillInts, sizeof(kSkillInts) / sizeof(kSkillInts[0]));
	return IntResult(prop < 0 ? 0 : G_SkillProperty(ESkillProperty(prop)));
}

// [Doruk-Aksoy] Ours gives a float property as fixed point.
ExpVal G_SkillPropertyFloat(AActor *, const MethodArgs &a)
{
	const int prop = ComputeSkillPropertyIndex(a.Int(0), kSkillFloats, sizeof(kSkillFloats) / sizeof(kSkillFloats[0]));
	return FloatResult(prop < 0 ? 0 : G_SkillProperty(ESkillProperty(prop)) / 65536.);
}

// [Doruk-Aksoy] A dedicated server, which loads no sound, reads 0.
ExpVal S_GetLength(AActor *, const MethodArgs &a)
{
	return FloatResult(S_GetMSLength(FSoundID(a.Sound(0))) / 1000.);
}

ExpVal CheckMeleeRange2(AActor *self, const MethodArgs &)
{
	return BoolResult(P_CheckMeleeRange2(self));
}

// [Doruk-Aksoy] uzdoom AActor::CheckNoDelay: a NoDelay spawn state's action run now rather than on its first tic, false when that freed it.
ExpVal CheckNoDelay(AActor *self, const MethodArgs &)
{
	if ((self->flags7 & MF7_HANDLENODELAY) && !(self->flags2 & MF2_DORMANT))
	{
		self->flags7 &= ~MF7_HANDLENODELAY;
		if (self->state->GetNoDelay() && self->state->CallAction(self, self) && (self->ObjectFlags & OF_EuthanizeMe))
			return BoolResult(false);
	}
	return BoolResult(true);
}

ExpVal TestMobjLocation(AActor *self, const MethodArgs &)
{
	return BoolResult(P_TestMobjLocation(self));
}

ExpVal TestMobjZ(AActor *self, const MethodArgs &a)
{
	return BoolResult(P_TestMobjZ(self, a.Bool(0)));
}

ExpVal HitFriend(AActor *self, const MethodArgs &)
{
	return BoolResult(P_HitFriend(self));
}

ExpVal GameType(AActor *, const MethodArgs &)
{
	return IntResult(gameinfo.gametype);
}

const MethodEntry kEntries[] = {
	{ "int GetMaxHealth(bool withupgrades = false)", GetMaxHealth },
	{ "int SpawnHealth()", SpawnHealth },
	{ "double GetBobOffset(double frac = 0)", GetBobOffset },
	{ "double GetCameraHeight()", GetCameraHeight },
	{ "double GetDeathHeight()", GetDeathHeight },
	{ "int GetRenderStyle()", GetRenderStyle },
	{ "string GetCharacterName()", GetCharacterName },
	{ "Name GetDecalName()", GetDecalName },
	{ "class<Actor> GetReplacee(class<Actor> cls)", GetReplacee },
	{ "class<Actor> GetReplacement(class<Actor> cls)", GetReplacement },
	{ "class<Actor> GetSpawnableType(int spawnnum)", GetSpawnableType },
	{ "int GetSpriteIndex(name sprt)", GetSpriteIndex },
	{ "int GetStatNum()", GetStatNum },
	{ "int GetAmmoCapacity(class<Ammo> type)", GetAmmoCapacity },
	{ "class<BasicArmor> GetBasicArmorClass()", GetBasicArmorClass },
	{ "class<HexenArmor> GetHexenArmorClass()", GetHexenArmorClass },
	{ "EMorphFlags GetMorphStyle()", GetMorphStyle },
	{ "int GetMorphTics()", GetMorphTics },
	{ "class<Actor> GetMorphExitFlash()", GetMorphExitFlash },
	{ "class<Actor> GetBloodType(int type)", GetBloodType },
	{ "int ApplyDamageFactor(Name damagetype, int damage)", ApplyDamageFactor },
	{ "int ApplyDamageFactors(class<Inventory> itemcls, Name damagetype, int damage, int defdamage)", ApplyDamageFactors },
	{ "int GetModifiedDamage(Name damagetype, int damage, bool passive, Actor inflictor = null, Actor source = null, int flags = 0, double angle = 0.)", GetModifiedDamage },
	{ "bool HasConversation()", HasConversation },
	{ "bool CanTalk()", CanTalk },
	{ "bool CanRaise()", CanRaise },
	{ "bool IsZeroDamage()", IsZeroDamage },
	{ "bool IsActorPlayingSound(int channel, Sound snd = -1)", IsActorPlayingSound },
	{ "bool IsClientSide()", IsClientSide },
	{ "double PitchFromVel()", PitchFromVel },
	{ "int Tics2Seconds(int tics)", Tics2Seconds },
	{ "uint BAM(double angle)", BAM },
	{ "String G_SkillName()", G_SkillName },
	{ "int G_SkillPropertyInt(int p)", G_SkillPropertyInt },
	{ "double G_SkillPropertyFloat(int p)", G_SkillPropertyFloat },
	{ "float S_GetLength(Sound sound_id)", S_GetLength },
	{ "bool CheckMeleeRange2()", CheckMeleeRange2 },
	{ "bool CheckNoDelay()", CheckNoDelay },
	{ "bool TestMobjLocation()", TestMobjLocation },
	{ "bool, Actor TestMobjZ(bool quick = false)", TestMobjZ },
	{ "bool HitFriend()", HitFriend },
	{ "int GameType()", GameType },
};

} // namespace

const MethodTable kQueryMethods = { kEntries, sizeof(kEntries) / sizeof(kEntries[0]) };

}} // namespace zx::decoratemethods
