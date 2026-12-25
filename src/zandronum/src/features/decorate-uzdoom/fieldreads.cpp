// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-uzdoom/fieldreads.h"

#include <climits>
#include <cstddef>
#include <cstdint>

#include "actor.h"
#include "a_pickups.h"
#include "cmdlib.h"
#include "doomstat.h"
#include "features/net-session/netrole.h"
#include "thingdef/thingdef.h"
#include "thingdef/thingdef_exp.h"
#include "features/decorate-methods/classmeta.h"
#include "features/decorate-uzdoom/classprops.h"
#include "features/decorate-uzdoom/computation/fieldreads_compute.h"

namespace zx { namespace decorateuzdoom {

namespace {

ExpVal Typed(ExpValType type, int v)
{
	ExpVal r;
	r.Type = type;
	r.Int = v;
	return r;
}

ExpVal Number(double v)
{
	ExpVal r;
	r.Type = VAL_Float;
	r.Float = v;
	return r;
}

ExpVal Text(const char *v)
{
	ExpVal r;
	r.Type = VAL_String;
	r.String = v != NULL ? v : "";
	return r;
}

ExpVal Pointer(const void *v)
{
	ExpVal r;
	r.Type = VAL_Object;
	r.pointer = const_cast<void *>(v);
	return r;
}

typedef ExpVal (*FieldRead)(AActor *self);

// [Doruk-Aksoy] One of UZDoom's Actor fields (actor.zs) as ours keeps it, read as the type UZDoom's field has.
struct FieldSpec
{
	const char *name;
	ExpValType type;
	FieldRead read;
};

template<FNameNoInit AActor::*F> ExpVal NameMember(AActor *a) { return Typed(VAL_Name, FName(a->*F)); }
template<FSoundID ZxActorExt::*F> ExpVal ExtSound(AActor *a) { return Typed(VAL_Sound, int(a->Ext().*F)); }
template<typename T, T AActor::*F> ExpVal IntMember(AActor *a) { return Typed(VAL_Int, int(a->*F)); }
template<fixed_t AActor::*F> ExpVal FixedMember(AActor *a) { return Number(FIXED2DBL(a->*F)); }
template<typename T, T ZxActorExt::*F> ExpVal ExtInt(AActor *a) { return Typed(VAL_Int, int(a->Ext().*F)); }
template<typename T, T ZxActorExt::*F> ExpVal ExtNumber(AActor *a) { return Number(double(a->Ext().*F)); }
template<FNameNoInit ZxActorExt::*F> ExpVal ExtName(AActor *a) { return Typed(VAL_Name, FName(a->Ext().*F)); }
// [Doruk-Aksoy] A value of the actor's class (features/actor-layout/classfields.h).
template<FNameNoInit ZxClassFields::*F> ExpVal ClassName(AActor *a) { return Typed(VAL_Name, FName(a->Cls().*F)); }
template<FSoundIDNoInit ZxClassFields::*F> ExpVal ClassSound(AActor *a) { return Typed(VAL_Sound, int(a->Cls().*F)); }
template<typename T, T ZxClassFields::*F> ExpVal ClassInt(AActor *a) { return Typed(VAL_Int, int(a->Cls().*F)); }
template<fixed_t ZxClassFields::*F> ExpVal ClassFixed(AActor *a) { return Number(FIXED2DBL(a->Cls().*F)); }

// [Doruk-Aksoy] A class value, the default given being UZDoom's own for a class that set none.
template<uint32 Id, int Default> ExpVal MetaInt(AActor *a) { return Typed(VAL_Int, a->GetClass()->Meta.GetMetaInt(Id, Default)); }
template<uint32 Id, int Default> ExpVal MetaName(AActor *a) { return Typed(VAL_Name, a->GetClass()->Meta.GetMetaInt(Id, Default)); }
template<uint32 Id> ExpVal MetaSound(AActor *a) { return Typed(VAL_Sound, a->GetClass()->Meta.GetMetaInt(Id, 0)); }
template<uint32 Id> ExpVal MetaText(AActor *a) { return Text(a->GetClass()->Meta.GetMetaString(Id)); }
template<uint32 Id, int Default> ExpVal MetaFixed(AActor *a) { return Number(FIXED2DBL(a->GetClass()->Meta.GetMetaFixed(Id, Default * FRACUNIT))); }
template<fixed_t (*Prop)(AActor *)> ExpVal PropFixed(AActor *a) { return Number(FIXED2DBL(Prop(a))); }
template<fixed_t (*Prop)(const AActor *)> ExpVal ConstPropFixed(AActor *a) { return Number(FIXED2DBL(Prop(a))); }

ExpVal ExplosionRadius(AActor *a) { return Number(a->GetClass()->Meta.GetMetaInt(ACMETA_ExplosionRadius, -1)); }
ExpVal MissileHeight(AActor *a) { return Number(FIXED2DBL(a->GetClass()->Meta.GetMetaFixed(ACMETA_MissileHeight, 32 * FRACUNIT))); }
ExpVal CameraHeight(AActor *a) { return Number(zx::decoratemethods::CameraHeightOf(a->GetClass())); }
ExpVal CameraFOVField(AActor *a) { return Number(CameraFOV(a->GetClass())); }
ExpVal MinRespawnTicsField(AActor *a) { return Typed(VAL_Int, MinRespawnTics(a)); }
ExpVal RespawnDiceField(AActor *a) { return Typed(VAL_Int, RespawnDice(a)); }
ExpVal FriendlySeeBlocksField(AActor *a) { return Typed(VAL_Int, FriendlySeeBlocks(a)); }
ExpVal PushSoundField(AActor *a) { return Typed(VAL_Sound, PushSound(a)); }
ExpVal BloodColorField(AActor *a) { return Typed(VAL_Color, int(ComputeBloodColorRead(std::uint32_t(a->GetBloodColor())))); }
ExpVal FillColorField(AActor *a) { return Typed(VAL_Color, int(a->Ext().fillcolor)); }
ExpVal RenderRadiusField(AActor *a) { return Number(a->renderradius); }
ExpVal DontHurtShooterField(AActor *a) { return Typed(VAL_Int, a->GetClass()->Meta.GetMetaInt(ACMETA_DontHurtShooter, 0) != 0); }

// [Doruk-Aksoy] uzdoom actor.zs: an object field, a line, sector or player one too, which DECORATE only tests and compares.
template<typename T, TObjPtr<T> AActor::*F> ExpVal ObjectMember(AActor *a) { return Pointer(static_cast<T *>(a->*F)); }
// [Doruk-Aksoy] Named, not by member pointer, since only a direct read of the block keeps its object pointers mutable.
ExpVal LastLookActorField(AActor *a) { return Pointer(static_cast<AActor *>(a->Ext().LastLookActor)); }
ExpVal PoisonerField(AActor *a) { return Pointer(static_cast<AActor *>(a->Ext().Poisoner)); }
template<typename T, T *AActor::*F> ExpVal RawMember(AActor *a) { return Pointer(a->*F); }
ExpVal NoObject(AActor *) { return Pointer(NULL); }

// [Doruk-Aksoy] uzdoom actor.zs: the fields ours keeps without a DECORATE name, in its order; the rest are in the README.
const FieldSpec kFields[] = {
	{ "spriteAngle", VAL_Float, ExtNumber<double, &ZxActorExt::SpriteAngle> },
	{ "spriteRotation", VAL_Float, ExtNumber<double, &ZxActorExt::SpriteRotation> },
	{ "VisibleStartAngle", VAL_Float, ExtNumber<float, &ZxActorExt::VisibleStartAngle> },
	{ "VisibleStartPitch", VAL_Float, ExtNumber<float, &ZxActorExt::VisibleStartPitch> },
	{ "VisibleEndAngle", VAL_Float, ExtNumber<float, &ZxActorExt::VisibleEndAngle> },
	{ "VisibleEndPitch", VAL_Float, ExtNumber<float, &ZxActorExt::VisibleEndPitch> },
	{ "AngledRollOffset", VAL_Float, ExtNumber<double, &ZxActorExt::AngledRollOffset> },
	{ "fillcolor", VAL_Color, FillColorField },
	{ "DropoffZ", VAL_Float, FixedMember<&AActor::dropoffz> },
	{ "RenderRadius", VAL_Float, RenderRadiusField },
	{ "projectilekickback", VAL_Int, ClassInt<int, &ZxClassFields::projectileKickback> },
	{ "visdir", VAL_Int, IntMember<SBYTE, &AActor::visdir> },
	{ "movecount", VAL_Int, IntMember<SWORD, &AActor::movecount> },
	{ "strafecount", VAL_Int, IntMember<SWORD, &AActor::strafecount> },
	{ "DamageType", VAL_Name, NameMember<&AActor::DamageType> },
	{ "DamageTypeReceived", VAL_Name, NameMember<&AActor::DamageTypeReceived> },
	{ "FloatBobStrength", VAL_Float, ConstPropFixed<FloatBobStrength> },
	{ "FloatBobFactor", VAL_Float, ConstPropFixed<FloatBobFactor> },
	{ "Species", VAL_Name, NameMember<&AActor::Species> },
	{ "MissileChanceMult", VAL_Float, PropFixed<MissileChanceMult> },
	{ "LastLookPlayerNumber", VAL_Int, IntMember<SBYTE, &AActor::LastLookPlayerNumber> },
	{ "FastChaseStrafeCount", VAL_Int, ExtInt<int, &ZxActorExt::FastChaseStrafeCount> },
	{ "pushfactor", VAL_Float, ClassFixed<&ZxClassFields::pushfactor> },
	{ "activationtype", VAL_Int, IntMember<int, &AActor::activationtype> },
	{ "PoisonDamageType", VAL_Name, ExtName<&ZxActorExt::PoisonDamageType> },
	{ "PoisonDamageReceived", VAL_Int, ExtInt<int, &ZxActorExt::PoisonDamageReceived> },
	{ "PoisonDamageTypeReceived", VAL_Name, ExtName<&ZxActorExt::PoisonDamageTypeReceived> },
	{ "PoisonPeriodReceived", VAL_Int, ExtInt<int, &ZxActorExt::PoisonPeriodReceived> },
	{ "MinRespawnTics", VAL_Int, MinRespawnTicsField },
	{ "RespawnDice", VAL_Int, RespawnDiceField },
	{ "AttackSound", VAL_Sound, ExtSound<&ZxActorExt::AttackSound> },
	{ "DeathSound", VAL_Sound, ExtSound<&ZxActorExt::DeathSound> },
	{ "SeeSound", VAL_Sound, ExtSound<&ZxActorExt::SeeSound> },
	{ "PainSound", VAL_Sound, ExtSound<&ZxActorExt::PainSound> },
	{ "ActiveSound", VAL_Sound, ExtSound<&ZxActorExt::ActiveSound> },
	{ "UseSound", VAL_Sound, ClassSound<&ZxClassFields::UseSound> },
	{ "BounceSound", VAL_Sound, ClassSound<&ZxClassFields::BounceSound> },
	{ "WallBounceSound", VAL_Sound, ClassSound<&ZxClassFields::WallBounceSound> },
	{ "CrushPainSound", VAL_Sound, ClassSound<&ZxClassFields::CrushPainSound> },
	{ "MaxSlopeSteepness", VAL_Float, ConstPropFixed<MaxSlopeSteepness> },
	{ "PainChance", VAL_Int, IntMember<SWORD, &AActor::PainChance> },
	{ "PainType", VAL_Name, ClassName<&ZxClassFields::PainType> },
	{ "DeathType", VAL_Name, ClassName<&ZxClassFields::DeathType> },
	{ "CameraHeight", VAL_Float, CameraHeight },
	{ "CameraFOV", VAL_Float, CameraFOVField },
	{ "RadiusDamageFactor", VAL_Float, MetaFixed<AMETA_RDFactor, 1> },
	{ "SelfDamageFactor", VAL_Float, PropFixed<SelfDamageFactor> },
	{ "ShadowAimFactor", VAL_Float, ConstPropFixed<ShadowAimFactor> },
	{ "ShadowPenaltyFactor", VAL_Float, ConstPropFixed<ShadowPenaltyFactor> },
	{ "StealthAlpha", VAL_Float, PropFixed<StealthAlpha> },
	{ "WoundHealth", VAL_Int, MetaInt<AMETA_WoundHealth, 6> },
	{ "BloodColor", VAL_Color, BloodColorField },
	{ "FriendlySeeBlocks", VAL_Int, FriendlySeeBlocksField },
	{ "lightlevel", VAL_Int, ExtInt<int, &ZxActorExt::LightLevel> },
	{ "SpawnTime", VAL_Int, IntMember<int, &AActor::SpawnTime> },
	{ "LandingSpeed", VAL_Float, ConstPropFixed<LandingSpeed> },
	{ "Obituary", VAL_String, MetaText<AMETA_Obituary> },
	{ "HitObituary", VAL_String, MetaText<AMETA_HitObituary> },
	{ "SelfObituary", VAL_String, MetaText<AMETA_SelfObituary> },
	{ "DeathHeight", VAL_Float, MetaFixed<AMETA_DeathHeight, -1> },
	{ "BurnHeight", VAL_Float, MetaFixed<AMETA_BurnHeight, -1> },
	{ "GibHealth", VAL_Int, MetaInt<AMETA_GibHealth, INT_MIN> },
	{ "HowlSound", VAL_Sound, MetaSound<AMETA_HowlSound> },
	{ "BloodType", VAL_Name, MetaName<AMETA_BloodType, NAME_Blood> },
	{ "BloodType2", VAL_Name, MetaName<AMETA_BloodType2, NAME_BloodSplatter> },
	{ "BloodType3", VAL_Name, MetaName<AMETA_BloodType3, NAME_AxeBlood> },
	{ "DontHurtShooter", VAL_Int, DontHurtShooterField },
	{ "ExplosionRadius", VAL_Float, ExplosionRadius },
	{ "ExplosionDamage", VAL_Int, MetaInt<ACMETA_ExplosionDamage, 128> },
	{ "MeleeDamage", VAL_Int, MetaInt<ACMETA_MeleeDamage, 0> },
	{ "MeleeSound", VAL_Sound, MetaSound<ACMETA_MeleeSound> },
	{ "RipSound", VAL_Sound, ClassSound<&ZxClassFields::RipSound> },
	{ "MissileHeight", VAL_Float, MissileHeight },
	{ "MissileName", VAL_Name, MetaName<ACMETA_MissileName, NAME_None> },
	{ "FastSpeed", VAL_Float, MetaFixed<AMETA_FastSpeed, -1> },
	{ "PushSound", VAL_Sound, PushSoundField },
	{ "snext", VAL_Object, RawMember<AActor, &AActor::snext> },
	{ "Player", VAL_Object, RawMember<player_t, &AActor::player> },
	{ "CurSector", VAL_Object, RawMember<sector_t, &AActor::Sector> },
	{ "floorsector", VAL_Object, RawMember<sector_t, &AActor::floorsector> },
	{ "ceilingsector", VAL_Object, RawMember<sector_t, &AActor::ceilingsector> },
	{ "Target", VAL_Object, ObjectMember<AActor, &AActor::target> },
	{ "Master", VAL_Object, ObjectMember<AActor, &AActor::master> },
	{ "Tracer", VAL_Object, ObjectMember<AActor, &AActor::tracer> },
	{ "LastHeard", VAL_Object, ObjectMember<AActor, &AActor::LastHeard> },
	{ "LastEnemy", VAL_Object, ObjectMember<AActor, &AActor::lastenemy> },
	{ "LastLookActor", VAL_Object, LastLookActorField },
	{ "goal", VAL_Object, ObjectMember<AActor, &AActor::goal> },
	{ "BlockingMobj", VAL_Object, RawMember<AActor, &AActor::BlockingMobj> },
	{ "BlockingLine", VAL_Object, RawMember<line_t, &AActor::BlockingLine> },
	{ "Poisoner", VAL_Object, PoisonerField },
	{ "Inv", VAL_Object, ObjectMember<AInventory, &AActor::Inventory> },
	// [Doruk-Aksoy] Those ours does not keep, which read as nothing.
	{ "DamageSource", VAL_Object, NoObject },
	{ "Alternative", VAL_Object, NoObject },
	{ "MovementBlockingLine", VAL_Object, NoObject },
	{ "Blocking3DFloor", VAL_Object, NoObject },
	{ "BlockingCeiling", VAL_Object, NoObject },
	{ "BlockingFloor", VAL_Object, NoObject },
};

// [Doruk-Aksoy] engine/base.zs and doombase.zs: the globals UZDoom's DECORATE reads by name.
struct GlobalSpec
{
	const char *name;
	int (*read)();
};

int ReadGametic() { return gametic; }
int ReadMultiplayer() { return !zx::net::IsSinglePlayer(); }
int ReadConsoleplayer() { return consoleplayer; }
int ReadGameTicRate() { return TICRATE; }
int ReadDemoplayback() { return demoplayback; }

const GlobalSpec kGlobals[] = {
	{ "gametic", ReadGametic },
	{ "multiplayer", ReadMultiplayer },
	{ "consoleplayer", ReadConsoleplayer },
	{ "GameTicRate", ReadGameTicRate },
	{ "demoplayback", ReadDemoplayback },
};

class FxFieldRead : public FxExpression
{
	const FieldSpec *Spec;

public:
	FxFieldRead(const FieldSpec *spec, const FScriptPosition &pos) : FxExpression(pos), Spec(spec)
	{
		ValueType = spec->type;
	}

	FxExpression *Resolve(FCompileContext &)
	{
		// [Kaori-Chani] A pointer reads what a snapshot mirror lacks, for StateParams' method mark.
		if (Spec->type == VAL_Object)
			FxNoteMethodCallResolve();
		isresolved = true;
		return this;
	}

	ExpVal EvalExpression(AActor *self)
	{
		if (self == NULL)
			return Spec->type == VAL_Float ? Number(0) : Spec->type == VAL_String ? Text(NULL) : Spec->type == VAL_Object ? Pointer(NULL) : Typed(Spec->type, 0);
		return Spec->read(self);
	}
};

class FxFlagRead : public FxExpression
{
	FFlagDef *Flag;

public:
	FxFlagRead(FFlagDef *flag, const FScriptPosition &pos) : FxExpression(pos), Flag(flag)
	{
		ValueType = VAL_Int;
	}

	FxExpression *Resolve(FCompileContext &)
	{
		isresolved = true;
		return this;
	}

	ExpVal EvalExpression(AActor *self)
	{
		return Typed(VAL_Int, self != NULL && CheckActorFlag(self, Flag) ? 1 : 0);
	}
};

class FxGlobalRead : public FxExpression
{
	const GlobalSpec *Spec;

public:
	FxGlobalRead(const GlobalSpec *spec, const FScriptPosition &pos) : FxExpression(pos), Spec(spec)
	{
		ValueType = VAL_Int;
	}

	FxExpression *Resolve(FCompileContext &)
	{
		// [Kaori-Chani] A client counts its own game tic and player, for StateParams' method mark.
		if ((Spec->read == ReadGametic) || (Spec->read == ReadConsoleplayer))
			FxNoteMethodCallResolve();
		isresolved = true;
		return this;
	}

	ExpVal EvalExpression(AActor *)
	{
		return Typed(VAL_Int, Spec->read());
	}
};

template<class Spec, size_t N> const Spec *FindByName(const Spec (&table)[N], FName name)
{
	for (const Spec &s : table)
	{
		if (stricmp(name.GetChars(), s.name) == 0)
			return &s;
	}
	return NULL;
}

} // namespace

FxExpression *CreateFieldRead(FName name, const PClass *cls, const FScriptPosition &pos)
{
	if (const FieldSpec *field = FindByName(kFields, name))
		return new FxFieldRead(field, pos);
	if (const GlobalSpec *global = FindByName(kGlobals, name))
		return new FxGlobalRead(global, pos);
	const char *flagName = ComputeFlagFieldName(name.GetChars());
	if (flagName != NULL && cls != NULL)
	{
		if (FFlagDef *flag = FindFlag(cls, flagName, NULL))
			return new FxFlagRead(flag, pos);
	}
	return NULL;
}

}} // namespace zx::decorateuzdoom
