// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-uzdoom/decorateexpr.h"

#include <cstddef>
#include <vector>

#include "actor.h"
#include "actorptrselect.h"
#include "a_pickups.h"
#include "c_cvars.h"
#include "cmdlib.h"
#include "d_player.h"
#include "g_level.h"
#include "g_shared/a_keys.h"
#include "p_enemy.h"
#include "p_3dfloors.h"
#include "p_acs.h"
#include "p_local.h"
#include "features/portals/portalcross.h"	// [Doruk-Aksoy] a place beside an actor through an interactive portal
#include "p_pspr.h"
#include "r_defs.h"
#include "thingdef/thingdef.h"
#include "features/acs-parity/acsparity.h"
#include "features/decorate-uzdoom/checks.h"
#include "features/decorate-uzdoom/computation/checks_compute.h"
#include "features/decorate-uzdoom/computation/decorateexpr_compute.h"
#include "features/decorate-uzdoom/computation/decoratemath_compute.h"
#include "features/decorate-methods/methods.h"

namespace zx { namespace decorateuzdoom {

namespace {

const unsigned kMaxQueryArgs = 9;	// [Doruk-Aksoy] CheckLOF takes nine.

ExpVal IntVal(int v)
{
	ExpVal r;
	r.Type = VAL_Int;
	r.Int = v;
	return r;
}

ExpVal FloatVal(double v)
{
	ExpVal r;
	r.Type = VAL_Float;
	r.Float = v;
	return r;
}

double Degrees(angle_t a)
{
	return a * (360.0 / 4294967296.0);
}

// [Doruk-Aksoy] A class argument, given as a class or as a name looked up when the call runs.
const PClass *ClassOf(const ExpVal &v)
{
	const PClass *cls = v.GetClass();
	return cls != NULL ? cls : PClass::FindClass(v.GetName());
}

//==========================================================================
//
// The math builtins: one class for every entry of ComputeMathSpec's table.
//
//==========================================================================

class FxUZDoomMath : public FxGlobalFunctionCall
{
	MathSpec Spec;

public:
	FxUZDoomMath(FName name, FArgumentList *args, const FScriptPosition &pos, MathSpec spec)
	: FxGlobalFunctionCall(name, args, pos), Spec(spec)
	{
	}

	FxExpression *Resolve(FCompileContext &ctx)
	{
		CHECKRESOLVED();
		if (!ResolveArgs(ctx, Spec.minArgs, Spec.maxArgs, true))
			return NULL;
		bool allInt = true;
		for (unsigned i = 0; i < ArgList->Size(); i++)
		{
			if ((*ArgList)[i]->ValueType.Type != VAL_Int)
				allInt = false;
		}
		ValueType = ComputeMathResultIsInt(Spec.op, allInt) ? VAL_Int : VAL_Float;
		return this;
	}

	ExpVal EvalExpression(AActor *self)
	{
		std::vector<double> v(ArgList->Size());
		for (unsigned i = 0; i < ArgList->Size(); i++)
			v[i] = (*ArgList)[i]->EvalExpression(self).GetFloat();
		const double r = ComputeMath(Spec.op, v.data(), v.size());
		return ValueType.Type == VAL_Int ? IntVal(int(r)) : FloatVal(r);
	}
};

//==========================================================================
//
// The actor queries: one class for every entry of the table below.
//
//==========================================================================

// [Doruk-Aksoy] A query's arguments, those the call left out holding the query's defaults.
struct QueryArgs
{
	ExpVal v[kMaxQueryArgs];

	int Int(unsigned i) const { return v[i].GetInt(); }
	double Float(unsigned i) const { return v[i].GetFloat(); }
};

typedef ExpVal (*QueryEval)(AActor *self, const QueryArgs &a);

struct QuerySpec
{
	const char *name;
	unsigned minArgs, maxArgs;
	bool firstIsName;	// [Doruk-Aksoy] The first argument names a class or a cvar.
	ExpValType result;
	int defaults[kMaxQueryArgs];
	QueryEval eval;
	bool byClass = false;	// [MGOOOOOO] The class alone gives the answer, so a client's copy has the server's.
};

ExpVal CountInv(AActor *self, const QueryArgs &a)
{
	AActor *owner = COPY_AAPTR(self, a.Int(1));
	const PClass *cls = ClassOf(a.v[0]);
	if (owner == NULL || cls == NULL || !cls->IsDescendantOf(RUNTIME_CLASS(AInventory)))
		return IntVal(0);
	AInventory *item = owner->FindInventory(cls);
	return IntVal(item != NULL ? item->Amount : 0);
}

ExpVal GetCVarValue(AActor *self, const QueryArgs &a)
{
	FBaseCVar *cvar = P_FindScriptCVar(self, a.v[0].GetName().GetChars());
	return FloatVal(cvar != NULL ? cvar->GetGenericRep(CVAR_Float).Float : 0);
}

ExpVal GetCVarString(AActor *self, const QueryArgs &a)
{
	FBaseCVar *cvar = P_FindScriptCVar(self, a.v[0].GetName().GetChars());
	ExpVal r;
	r.Type = VAL_String;
	r.String = cvar != NULL ? cvar->GetGenericRep(CVAR_String).String : "";
	return r;
}

ExpVal GetDistance(AActor *self, const QueryArgs &a)
{
	AActor *target = COPY_AAPTR(self, a.Int(1));
	if (target == NULL || target == self)
		return FloatVal(0);
	const fixedvec3 d = self->Vec3To(target);
	return FloatVal(ComputeGetDistance(FIXED2DBL(d.x), FIXED2DBL(d.y),
		FIXED2DBL(d.z), FIXED2DBL(self->height), FIXED2DBL(target->height), a.Int(0) != 0));
}

ExpVal GetAngle(AActor *self, const QueryArgs &a)
{
	AActor *target = COPY_AAPTR(self, a.Int(1));
	if (target == NULL || target == self)
		return FloatVal(0);
	const int flags = a.Int(0);
	AActor *from = (flags & kGafSwitch) ? target : self;
	AActor *to = (flags & kGafSwitch) ? self : target;
	return FloatVal(ComputeGetAngle(FIXED2DBL(from->x), FIXED2DBL(from->y), FIXED2DBL(to->x), FIXED2DBL(to->y),
		Degrees(from->angle), flags));
}

ExpVal GetZAt(AActor *self, const QueryArgs &a)
{
	AActor *mobj = COPY_AAPTR(self, a.Int(4));
	if (mobj == NULL)
		return FloatVal(0);
	const int flags = a.Int(3);
	double x, y;
	ComputeGetZAtPoint(FIXED2DBL(mobj->x), FIXED2DBL(mobj->y), Degrees(mobj->angle), a.Float(0), a.Float(1), a.Float(2), flags, &x, &y);
	fixed_t fx = FLOAT2FIXED(x), fy = FLOAT2FIXED(y);
	if (!(flags & kGzfAbsolutePos))
		P_PortalOffset(mobj->x, mobj->y, fx, fy);
	sector_t *sec = P_PointInSector(fx, fy);
	if (sec == NULL)
		return FloatVal(0);
	const bool ceiling = (flags & kGzfCeiling) != 0;
	const double plane = FIXED2DBL(ceiling ? sec->ceilingplane.ZatPoint(fx, fy) : sec->floorplane.ZatPoint(fx, fy));
	if (flags & kGzfNo3DFloor)
		return FloatVal(plane);
	std::vector<Plane3D> floors;
	for (unsigned i = 0; i < sec->e->XFloor.ffloors.Size(); i++)
	{
		F3DFloor *ff = sec->e->XFloor.ffloors[i];
		Plane3D p = { FIXED2DBL(ff->top.plane->ZatPoint(fx, fy)), FIXED2DBL(ff->bottom.plane->ZatPoint(fx, fy)),
			(ff->flags & (FF_EXISTS | FF_SOLID)) == (FF_EXISTS | FF_SOLID) };
		floors.push_back(p);
	}
	const double z = FIXED2DBL(mobj->z);
	if (ceiling)
		return FloatVal(ComputeNextHighestCeiling(plane, floors.data(), floors.size(), z, z + FIXED2DBL(mobj->height)));
	return FloatVal(ComputeNextLowestFloor(plane, floors.data(), floors.size(), z, FIXED2DBL(mobj->MaxStepHeight),
		(flags & kGzf3DRestrict) != 0));
}

ExpVal GetSpawnHealth(AActor *self, const QueryArgs &)
{
	return IntVal(self->SpawnHealth());
}

ExpVal GetGibHealth(AActor *self, const QueryArgs &)
{
	return IntVal(self->GibHealth());
}

ExpVal GetMissileDamage(AActor *self, const QueryArgs &a)
{
	AActor *mobj = COPY_AAPTR(self, a.Int(2));
	return IntVal(mobj != NULL ? mobj->GetMissileDamage(a.Int(0), a.Int(1)) : 0);
}

ExpVal GetCrouchFactor(AActor *self, const QueryArgs &a)
{
	AActor *mobj = COPY_AAPTR(self, a.Int(0));
	return FloatVal(mobj != NULL && mobj->player != NULL ? FIXED2DBL(mobj->player->crouchfactor) : 1);
}

ExpVal CountProximity(AActor *self, const QueryArgs &a)
{
	return IntVal(zx::acsparity::Proximity(self, ClassOf(a.v[0]), a.Float(1), 0, a.Int(2), a.Int(3), true));
}

ExpVal GetPlayerInput(AActor *self, const QueryArgs &a)
{
	AActor *mobj = COPY_AAPTR(self, a.Int(1));
	return IntVal(mobj != NULL ? P_PlayerInputValue(mobj->player, a.Int(0)) : 0);
}

// [Doruk-Aksoy] uzdoom@dfed6ac1fb: GetSpriteAngle and GetSpriteRotation, the pointed actor's in degrees, 0 with none.
template<double ZxActorExt::*Field> ExpVal SpriteAngleField(AActor *self, const QueryArgs &a)
{
	AActor *mobj = COPY_AAPTR(self, a.Int(0));
	return FloatVal(mobj != NULL ? mobj->Ext().*Field : 0);
}

// [Doruk-Aksoy] Self's player's layer, 0 being the one whose state runs, as UZDoom's overlay queries find it.
const pspdef_t *OverlayLayer(AActor *self, int layer)
{
	if (self->player == NULL)
		return NULL;
	if (layer == 0)
		layer = P_GetCurrentPSpriteLayer();
	return layer != 0 ? self->player->psprites.Find(layer) : NULL;
}

// [Doruk-Aksoy] One fixed-point field of that layer, 0 when there is none.
template<fixed_t pspdef_t::*Field> ExpVal OverlayField(AActor *self, const QueryArgs &a)
{
	const pspdef_t *psp = OverlayLayer(self, a.Int(0));
	return FloatVal(psp != NULL ? FIXED2DBL(psp->*Field) : 0);
}

ExpVal BoolVal(bool v)
{
	return IntVal(v ? 1 : 0);
}

ExpVal NameVal(FName v)
{
	ExpVal r;
	r.Type = VAL_Name;
	r.Int = v;
	return r;
}

ExpVal StringVal(const char *v)
{
	ExpVal r;
	r.Type = VAL_String;
	r.String = v != NULL ? v : "";
	return r;
}

// [Doruk-Aksoy] checks.zs and inventory_util.zs: the true/false forms of the A_ jumps, each the test its jump makes.
ExpVal CheckInventoryQuery(AActor *self, const QueryArgs &a)
{
	return BoolVal(CheckInventory(COPY_AAPTR(self, a.Int(2)), ClassOf(a.v[0]), a.Int(1)));
}

ExpVal CheckArmorTypeQuery(AActor *self, const QueryArgs &a)
{
	return BoolVal(CheckArmorType(self, a.v[0].GetName(), a.Int(1)));
}

ExpVal CheckIfSeenQuery(AActor *self, const QueryArgs &)
{
	return BoolVal(CheckIfSeen(self));
}

ExpVal CheckSightOrRangeQuery(AActor *self, const QueryArgs &a)
{
	return BoolVal(CheckSightOrRange(self, a.Float(0), a.Int(1) != 0));
}

ExpVal CheckRangeQuery(AActor *self, const QueryArgs &a)
{
	return BoolVal(CheckRange(self, a.Float(0), a.Int(1) != 0));
}

ExpVal CheckLOFQuery(AActor *self, const QueryArgs &a)
{
	return BoolVal(CheckLOF(self, a.Int(0), FLOAT2FIXED(a.Float(1)), FLOAT2FIXED(a.Float(2)), FLOAT2ANGLE(a.Float(3)), FLOAT2ANGLE(a.Float(4)),
		FLOAT2FIXED(a.Float(5)), FLOAT2FIXED(a.Float(6)), a.Int(7), FLOAT2FIXED(a.Float(8))));
}

template<bool (*Check)(AActor *, angle_t, int, fixed_t, fixed_t)> ExpVal LOSQuery(AActor *self, const QueryArgs &a)
{
	return BoolVal(Check(self, FLOAT2ANGLE(a.Float(0)), a.Int(1), FLOAT2FIXED(a.Float(2)), FLOAT2FIXED(a.Float(3))));
}

ExpVal CheckProximityQuery(AActor *self, const QueryArgs &a)
{
	return BoolVal(zx::acsparity::Proximity(self, ClassOf(a.v[0]), a.Float(1), a.Int(2), a.Int(3), a.Int(4), false));
}

ExpVal CheckBlockQuery(AActor *self, const QueryArgs &a)
{
	return BoolVal(CheckBlock(self, a.Int(0), a.Int(1), a.Float(2), a.Float(3), a.Float(4), a.Float(5)));
}

// [Doruk-Aksoy] actor.zs: the monster checks and the key check, UZDoom's natives over the engine's own.
ExpVal CheckMeleeRangeQuery(AActor *self, const QueryArgs &a)
{
	return BoolVal(self->CheckMeleeRange(a.Float(0) < 0 ? fixed_t(-1) : FLOAT2FIXED(a.Float(0))));
}

ExpVal CheckMissileRangeQuery(AActor *self, const QueryArgs &)
{
	return BoolVal(P_CheckMissileRange(self));
}

ExpVal CheckKeysQuery(AActor *self, const QueryArgs &a)
{
	return BoolVal(P_CheckKeys(self, a.Int(0), a.Int(1) != 0, a.Int(2) != 0));
}

ExpVal CheckLocalViewQuery(AActor *self, const QueryArgs &a)
{
	const int num = a.Int(0) >= 0 && a.Int(0) < MAXPLAYERS ? a.Int(0) : consoleplayer;
	AActor *cam = players[num].camera;
	return BoolVal(ComputeIsLocalView(cam == self, players[num].mo == self, cam != NULL, cam != NULL && cam->player != NULL,
		cam != NULL && (cam->flags3 & MF3_ISMONSTER)));
}

// [Doruk-Aksoy] actor.zs: what an actor reads of itself.
ExpVal GetAgeQuery(AActor *self, const QueryArgs &)
{
	return IntVal(ComputeAge(level.totaltime, self->SpawnTime));
}

ExpVal GetLevelSpawnTimeQuery(AActor *self, const QueryArgs &)
{
	return IntVal(ComputeLevelSpawnTime(self->SpawnTime, level.totaltime, level.time));
}

ExpVal GetTagQuery(AActor *self, const QueryArgs &a)
{
	const FString def = a.v[0].GetString();
	return StringVal(self->GetTag(def.Len() == 0 ? NULL : def.GetChars()));
}

ExpVal GetSpeciesQuery(AActor *self, const QueryArgs &)
{
	return NameVal(self->GetSpecies());
}

ExpVal PlayerNumberQuery(AActor *self, const QueryArgs &)
{
	return IntVal(self->player != NULL ? int(self->player - players) : 0);
}

ExpVal CountsAsKillQuery(AActor *self, const QueryArgs &)
{
	return BoolVal(self->CountsAsKill());
}

ExpVal IsFrozenQuery(AActor *self, const QueryArgs &)
{
	const player_t *p = self->player;
	return BoolVal(ComputeIsFrozen((self->flags5 & MF5_NOTIMEFREEZE) != 0, (level.flags2 & LEVEL2_FROZEN) != 0, p != NULL,
		p != NULL && p->timefreezer != 0, p != NULL && p->bSpectating));
}

ExpVal GetGravityQuery(AActor *self, const QueryArgs &)
{
	return FloatVal(FIXED2DBL(self->GetGravity()));
}

ExpVal GetDefaultSpeedQuery(AActor *, const QueryArgs &a)
{
	return FloatVal(FIXED2DBL(::GetDefaultSpeed(ClassOf(a.v[0]))));
}

ExpVal AccuracyFactorQuery(AActor *self, const QueryArgs &)
{
	return FloatVal(ComputeAccuracyFactor(self->Ext().accuracy));
}

// [Doruk-Aksoy] uzdoom@62afe5f0a9: actor.zs, compatibility.zs and inventory_util.zs, with each one's defaults.
const QuerySpec kQueries[] = {
	{ "CountInv", 1, 2, true, VAL_Int, { 0, AAPTR_DEFAULT }, CountInv },
	{ "GetCVar", 1, 1, true, VAL_Float, { 0 }, GetCVarValue },
	{ "GetCVarString", 1, 1, true, VAL_String, { 0 }, GetCVarString },
	{ "GetDistance", 1, 2, false, VAL_Float, { 0, AAPTR_TARGET }, GetDistance },
	{ "GetAngle", 1, 2, false, VAL_Float, { 0, AAPTR_TARGET }, GetAngle },
	{ "GetZAt", 0, 5, false, VAL_Float, { 0, 0, 0, 0, AAPTR_DEFAULT }, GetZAt },
	{ "GetSpawnHealth", 0, 0, false, VAL_Int, { 0 }, GetSpawnHealth, true },
	{ "GetGibHealth", 0, 0, false, VAL_Int, { 0 }, GetGibHealth, true },
	{ "GetMissileDamage", 2, 3, false, VAL_Int, { 0, 0, AAPTR_DEFAULT }, GetMissileDamage },
	{ "GetCrouchFactor", 0, 1, false, VAL_Float, { AAPTR_PLAYER1 }, GetCrouchFactor },
	{ "CountProximity", 2, 4, true, VAL_Int, { 0, 0, 0, AAPTR_DEFAULT }, CountProximity },
	{ "GetPlayerInput", 1, 2, false, VAL_Int, { 0, AAPTR_DEFAULT }, GetPlayerInput },
	{ "GetSpriteAngle", 0, 1, false, VAL_Float, { AAPTR_DEFAULT }, SpriteAngleField<&ZxActorExt::SpriteAngle> },
	{ "GetSpriteRotation", 0, 1, false, VAL_Float, { AAPTR_DEFAULT }, SpriteAngleField<&ZxActorExt::SpriteRotation> },
	{ "OverlayX", 0, 1, false, VAL_Float, { 0 }, OverlayField<&pspdef_t::sx> },
	{ "OverlayY", 0, 1, false, VAL_Float, { 0 }, OverlayField<&pspdef_t::sy> },
	{ "OverlayAlpha", 0, 1, false, VAL_Float, { 0 }, OverlayField<&pspdef_t::alpha> },
	{ "CheckInventory", 2, 3, true, VAL_Int, { 0, 0, AAPTR_DEFAULT }, CheckInventoryQuery },
	{ "CheckArmorType", 1, 2, true, VAL_Int, { 0, 1 }, CheckArmorTypeQuery },
	{ "CheckIfSeen", 0, 0, false, VAL_Int, { 0 }, CheckIfSeenQuery },
	{ "CheckSightOrRange", 1, 2, false, VAL_Int, { 0, 0 }, CheckSightOrRangeQuery },
	{ "CheckRange", 1, 2, false, VAL_Int, { 0, 0 }, CheckRangeQuery },
	{ "CheckLOF", 0, 9, false, VAL_Int, { 0, 0, 0, 0, 0, 0, 0, AAPTR_DEFAULT, 0 }, CheckLOFQuery },
	{ "CheckIfTargetInLOS", 0, 4, false, VAL_Int, { 0, 0, 0, 0 }, LOSQuery<CheckIfTargetInLOS> },
	{ "CheckIfInTargetLOS", 0, 4, false, VAL_Int, { 0, 0, 0, 0 }, LOSQuery<CheckIfInTargetLOS> },
	{ "CheckProximity", 2, 5, true, VAL_Int, { 0, 0, 1, 0, AAPTR_DEFAULT }, CheckProximityQuery },
	{ "CheckBlock", 0, 6, false, VAL_Int, { 0, AAPTR_DEFAULT, 0, 0, 0, 0 }, CheckBlockQuery },
	{ "CheckMeleeRange", 0, 1, false, VAL_Int, { -1 }, CheckMeleeRangeQuery },
	{ "CheckMissileRange", 0, 0, false, VAL_Int, { 0 }, CheckMissileRangeQuery },
	{ "CheckKeys", 2, 3, false, VAL_Int, { 0, 0, 0 }, CheckKeysQuery },
	{ "CheckLocalView", 0, 1, false, VAL_Int, { -1 }, CheckLocalViewQuery },
	{ "GetAge", 0, 0, false, VAL_Int, { 0 }, GetAgeQuery },
	{ "GetLevelSpawnTime", 0, 0, false, VAL_Int, { 0 }, GetLevelSpawnTimeQuery },
	{ "GetTag", 0, 1, true, VAL_String, { 0 }, GetTagQuery },
	{ "GetSpecies", 0, 0, false, VAL_Name, { 0 }, GetSpeciesQuery },
	{ "PlayerNumber", 0, 0, false, VAL_Int, { 0 }, PlayerNumberQuery },
	{ "CountsAsKill", 0, 0, false, VAL_Int, { 0 }, CountsAsKillQuery },
	{ "isFrozen", 0, 0, false, VAL_Int, { 0 }, IsFrozenQuery },
	{ "GetGravity", 0, 0, false, VAL_Float, { 0 }, GetGravityQuery },
	{ "GetDefaultSpeed", 1, 1, true, VAL_Float, { 0 }, GetDefaultSpeedQuery, true },
	{ "AccuracyFactor", 0, 0, false, VAL_Float, { 0 }, AccuracyFactorQuery },
};

const QuerySpec *FindQuery(FName name)
{
	for (const QuerySpec &q : kQueries)
	{
		if (stricmp(name.GetChars(), q.name) == 0)
			return &q;
	}
	return NULL;
}

class FxUZDoomQuery : public FxGlobalFunctionCall
{
	const QuerySpec *Spec;

public:
	FxUZDoomQuery(FName name, FArgumentList *args, const FScriptPosition &pos, const QuerySpec *spec)
	: FxGlobalFunctionCall(name, args, pos), Spec(spec)
	{
	}

	FxExpression *Resolve(FCompileContext &ctx)
	{
		CHECKRESOLVED();
		if (!ResolveArgs(ctx, Spec->minArgs, Spec->maxArgs, false))
			return NULL;
		const unsigned count = ArgList != NULL ? ArgList->Size() : 0;
		for (unsigned i = 0; i < count; i++)
		{
			const int t = (*ArgList)[i]->ValueType.Type;
			const bool named = i == 0 && Spec->firstIsName;
			if (named ? (t != VAL_Name && t != VAL_Class) : !(*ArgList)[i]->ValueType.isNumeric())
			{
				ScriptPosition.Message(MSG_ERROR, named ? "%s expects a name for its first parameter" : "%s expects a number for parameter %u",
					Spec->name, i + 1);
				delete this;
				return NULL;
			}
		}
		// [MGOOOOOO] The rest go by what a client's copy lacks, an item count say, for StateParams' method mark.
		if (!Spec->byClass)
			FxNoteMethodCallResolve();
		ValueType = Spec->result;
		return this;
	}

	ExpVal EvalExpression(AActor *self)
	{
		QueryArgs a;
		for (unsigned i = 0; i < kMaxQueryArgs; i++)
			a.v[i] = IntVal(Spec->defaults[i]);
		const unsigned count = ArgList != NULL ? ArgList->Size() : 0;
		for (unsigned i = 0; i < count; i++)
			a.v[i] = (*ArgList)[i]->EvalExpression(self);
		if (self == NULL)
		{
			ExpVal none = Spec->result == VAL_Int ? IntVal(0) : FloatVal(0);
			none.Type = Spec->result;
			return none;
		}
		return Spec->eval(self, a);
	}
};

// [Doruk-Aksoy] The frame being parsed, for state(N).
int g_parsingStateIndex = -1;

// [Doruk-Aksoy] state(N): read when it runs, as the class's states are laid out only after its actions are parsed.
class FxStateByOffset : public FxExpression
{
	FxExpression *Index;
	const PClass *Cls;
	int Base;

public:
	FxStateByOffset(FxExpression *index, int base, const FScriptPosition &pos)
	: FxExpression(pos), Index(index), Cls(NULL), Base(base)
	{
	}

	~FxStateByOffset()
	{
		SAFE_DELETE(Index);
	}

	FxExpression *Resolve(FCompileContext &ctx)
	{
		CHECKRESOLVED();
		SAFE_RESOLVE(Index, ctx);
		if (!Index->ValueType.isNumeric())
		{
			ScriptPosition.Message(MSG_ERROR, "state() expects a label or a number");
			delete this;
			return NULL;
		}
		Cls = ctx.cls;
		ValueType = VAL_State;
		return this;
	}

	ExpVal EvalExpression(AActor *self)
	{
		ExpVal r;
		r.Type = VAL_State;
		r.pointer = NULL;
		const FActorInfo *info = Cls != NULL ? Cls->ActorInfo : NULL;
		if (info == NULL)
			return r;
		const int at = ComputeStateByOffset(Base, Index->EvalExpression(self).GetInt(), info->NumOwnedStates);
		if (at >= 0)
			r.pointer = info->OwnedStates + at;
		return r;
	}
};

// [Doruk-Aksoy] ResolveState("Label"): the label as a state parameter reads it, from the actor or its weapon.
class FxResolveState : public FxGlobalFunctionCall
{
public:
	FxResolveState(FName name, FArgumentList *args, const FScriptPosition &pos)
	: FxGlobalFunctionCall(name, args, pos)
	{
	}

	FxExpression *Resolve(FCompileContext &ctx)
	{
		CHECKRESOLVED();
		if (!ResolveArgs(ctx, 1, 1, false))
			return NULL;
		FxExpression *label = (*ArgList)[0];
		const int t = label->ValueType.Type;
		if (t == VAL_State)
		{
			(*ArgList)[0] = NULL;
			delete this;
			return label;
		}
		if (!label->isConstant() || (t != VAL_Name && t != VAL_String))
		{
			ScriptPosition.Message(MSG_ERROR, "ResolveState expects a state label");
			delete this;
			return NULL;
		}
		const FString text = label->EvalExpression(NULL).GetString();
		FxExpression *x = (text.IsEmpty() || text.CompareNoCase("None") == 0)
			? static_cast<FxExpression *>(new FxConstant((FState *)NULL, ScriptPosition))
			: static_cast<FxExpression *>(new FxMultiNameState(text, ScriptPosition));
		delete this;
		return x->Resolve(ctx);
	}
};

} // namespace

bool TakesNameFirst(FName name)
{
	// [Doruk-Aksoy] CheckClass's class<Actor> parameter is read as UZDoom's ParseParameter reads it, a bare word included.
	if (name == NAME_CheckClass)
	{
		return true;
	}
	const QuerySpec *spec = FindQuery(name);
	return spec != NULL && spec->firstIsName;
}

void SetParsingStateIndex(int index)
{
	g_parsingStateIndex = index;
}

int ParsingStateIndex()
{
	return g_parsingStateIndex;
}

FxExpression *CreateStateByOffset(FxExpression *index, const FScriptPosition &pos)
{
	if (g_parsingStateIndex < 0)
	{
		delete index;
		return NULL;
	}
	if (index->isConstant() && index->EvalExpression(NULL).GetInt() == 0)
	{
		delete index;
		return new FxConstant((FState *)NULL, pos);
	}
	return new FxStateByOffset(index, g_parsingStateIndex, pos);
}

FxExpression *CreateJumpOffset(FxExpression *index, const FScriptPosition &pos)
{
	if (index == NULL)
		return new FxConstant((FState *)NULL, pos);
	if (index->ValueType.Type == VAL_State)
		return index;
	if (g_parsingStateIndex < 0)
	{
		delete index;
		return NULL;
	}
	if (!index->ValueType.isNumeric())
	{
		pos.Message(MSG_ERROR, "A jump offset must be a number");
		delete index;
		return new FxConstant((FState *)NULL, pos);
	}
	if (!index->isConstant())
		return new FxStateByOffset(index, g_parsingStateIndex, pos);
	const int offset = index->EvalExpression(NULL).GetInt();
	delete index;
	if (offset < 0)
		pos.Message(MSG_ERROR, "State index must be positive");
	// [Doruk-Aksoy] A constant past 0 is the frame that many on, checked against the class's states once they are laid out, as a bare number is.
	if (offset <= 0)
		return new FxConstant((FState *)NULL, pos);
	return new FxStateByIndex(g_parsingStateIndex + offset, pos);
}

bool IsActorMethodName(FName name)
{
	return FindQuery(name) != NULL || ComputeIsOldActorMethod(name.GetChars()) || zx::decoratemethods::IsMethodName(name);
}

FxExpression *CreateGlobalCall(FName name, FArgumentList *args, const FScriptPosition &pos)
{
	if (stricmp(name.GetChars(), "ResolveState") == 0)
		return new FxResolveState(name, args, pos);
	const MathSpec math = ComputeMathSpec(name.GetChars());
	if (math.op != kMathNone)
		return new FxUZDoomMath(name, args, pos, math);
	if (const QuerySpec *q = FindQuery(name))
		return new FxUZDoomQuery(name, args, pos, q);
	// [Doruk-Aksoy] features/decorate-methods: UZDoom's Actor methods, declared as its .zs files declare them.
	return zx::decoratemethods::CreateMethodCall(name, args, pos);
}

}} // namespace zx::decorateuzdoom
