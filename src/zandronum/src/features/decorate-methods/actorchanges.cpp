// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] uzdoom@a8e7a7c9c9 actor.zs, morph.zs, base.zs and the natives behind them: the methods that change the actor.

#include "actor.h"
#include "a_morph.h"
#include "a_pickups.h"
#include "a_sharedglobal.h"
#include "d_player.h"
#include "doomstat.h"
#include "g_level.h"
#include "info.h"
#include "m_fixed.h"
#include "network.h"
#include "p_3dfloors.h"
#include "p_acs.h"
#include "p_enemy.h"
#include "p_local.h"
#include "features/actor-refs/actorrefs.h"
#include "features/decorate-methods/methodtable.h"
#include "features/decorate-methods/computation/actorchange_compute.h"
#include "features/decorate-methods/computation/methods_compute.h"
#include "features/net-replication/actorstate.h"
#include "features/net-replication/playerstate.h"
#include "features/reverse-gravity/reversegravity.h"

namespace zx { namespace decoratemethods {

namespace {

// [Doruk-Aksoy] The flag words a method may change, each sent once it changed.
const FlagSet kFlagWords[] = { FLAGSET_FLAGS, FLAGSET_FLAGS2, FLAGSET_FLAGS3, FLAGSET_FLAGS4, FLAGSET_FLAGS5, FLAGSET_FLAGS6, FLAGSET_FLAGS7,
	FLAGSET_FLAGSST, FLAGSET_BOUNCEFLAGS };
const unsigned kFlagWordCount = sizeof(kFlagWords) / sizeof(kFlagWords[0]);

DWORD FlagWord(const AActor *self, FlagSet set)
{
	switch (set)
	{
	case FLAGSET_FLAGS: return self->flags;
	case FLAGSET_FLAGS2: return self->flags2;
	case FLAGSET_FLAGS3: return self->flags3;
	case FLAGSET_FLAGS4: return self->flags4;
	case FLAGSET_FLAGS5: return self->flags5;
	case FLAGSET_FLAGS6: return self->flags6;
	case FLAGSET_FLAGS7: return self->flags7;
	case FLAGSET_FLAGSST: return self->STFlags;
	default: return self->BounceFlags;
	}
}

struct FlagWords
{
	DWORD w[kFlagWordCount];

	explicit FlagWords(const AActor *self)
	{
		for (unsigned i = 0; i < kFlagWordCount; i++)
			w[i] = FlagWord(self, kFlagWords[i]);
	}

	void SendChanged(AActor *self, bool sends) const
	{
		for (unsigned i = 0; sends && i < kFlagWordCount; i++)
			if (w[i] != FlagWord(self, kFlagWords[i]))
				zx::netreplication::SendThingFlags(self, kFlagWords[i]);
	}
};

// [Doruk-Aksoy] A move a method made, sent as A_Warp's is, only what changed.
struct MoveScope
{
	AActor *self;
	bool sends;
	const MoveThingData before;

	MoveScope(AActor *actor, bool send) : self(actor), sends(send), before(actor) {}
	~MoveScope() { if (sends) zx::netreplication::SendMovedThing(self, before); }
};

// [Doruk-Aksoy] A state set from inside self's own action, sent as a jump is, the client running the state's function when the server does; no state ends the actor, as uzdoom's SetState(null) does.
bool SetStateAndSend(AActor *self, FState *st, bool nofunction, const ChangeSide &side)
{
	if (!side.runs)
		return false;
	if (side.sends && st == NULL)
		zx::netreplication::SendDestroyedThing(self);
	else if (side.sends)
		zx::netreplication::SendThingFrame(self, st, !nofunction);
	return self->SetState(st, nofunction);
}

ExpVal AddZ(AActor *self, const MethodArgs &a)
{
	const ChangeSide side = ACTION_ChangeSide(self);
	if (side.runs)
	{
		MoveScope move(self, side.sends);
		self->z += ToFixed(a.Float(0));
		if (!a.Bool(1))
			self->PrevZ = self->z;
	}
	return IntResult(0);
}

ExpVal SetZ(AActor *self, const MethodArgs &a)
{
	const ChangeSide side = ACTION_ChangeSide(self);
	if (side.runs)
	{
		MoveScope move(self, side.sends);
		self->z = ToFixed(a.Float(0));
	}
	return IntResult(0);
}

// [Doruk-Aksoy] uzdoom's VelFromAngle and Thrust: its own speed and angle where a call leaves them out, set or added.
void HorizontalVelocity(AActor *self, const MethodArgs &a, bool add)
{
	const ChangeSide side = ACTION_ChangeSide(self);
	if (!side.runs)
		return;
	const double speed = ComputeGivenOr(a.Float(0), FIXED2DBL(self->Speed));
	const double angle = a.Float(0) == kUnsetDouble ? ANGLE2DBL(self->angle) : ComputeGivenOr(a.Float(1), ANGLE2DBL(self->angle));
	const MethodVec3 v = ComputeVelFromAngle(speed, angle);
	MoveScope move(self, side.sends);
	self->velx = (add ? self->velx : fixed_t(0)) + ToFixed(v.x);
	self->vely = (add ? self->vely : fixed_t(0)) + ToFixed(v.y);
}

ExpVal VelFromAngle(AActor *self, const MethodArgs &a)
{
	HorizontalVelocity(self, a, false);
	return IntResult(0);
}

ExpVal Thrust(AActor *self, const MethodArgs &a)
{
	HorizontalVelocity(self, a, true);
	return IntResult(0);
}

ExpVal Vel3DFromAngle(AActor *self, const MethodArgs &a)
{
	const ChangeSide side = ACTION_ChangeSide(self);
	if (side.runs)
	{
		// [MGOOOOOO] features/reverse-gravity: a half-turned player gives the pitch in its own frame, as DECORATE reads it.
		const MethodVec3 v = ComputeVel3DFromAngle(a.Float(0), a.Float(1), zx::reversegravity::BodyPitch(self, a.Float(2)));
		MoveScope move(self, side.sends);
		self->velx = ToFixed(v.x);
		self->vely = ToFixed(v.y);
		self->velz = ToFixed(v.z);
	}
	return IntResult(0);
}

ExpVal ChangeTid(AActor *self, const MethodArgs &a)
{
	const ChangeSide side = ACTION_ChangeSide(self);
	if (!side.runs)
		return IntResult(0);
	const int tid = zx::actorrefs::GivenTid(a.Int(0), "ChangeTid");
	if (self->tid == tid)
		return IntResult(0);
	self->RemoveFromHash();
	self->tid = tid;
	self->AddToHash();
	if (side.sends)
		zx::netreplication::SendThingTid(self);
	return IntResult(0);
}

ExpVal SetTag(AActor *self, const MethodArgs &a)
{
	const ChangeSide side = ACTION_ChangeSide(self);
	if (!side.runs)
		return IntResult(0);
	const FString before = self->GetTag();
	self->SetTag(a.String(0).GetChars());
	if (side.sends && before.Compare(self->GetTag()) != 0)
		zx::netreplication::SendThingStringProperty(self, APROP_NameTag);
	return IntResult(0);
}

ExpVal SetShade(AActor *self, const MethodArgs &a)
{
	const ChangeSide side = ACTION_ChangeSide(self);
	if (!side.runs)
		return IntResult(0);
	const DWORD before = self->Ext().fillcolor;
	self->SetShade(DWORD(a.Color(0)));
	if (side.sends && before != self->Ext().fillcolor)
		zx::netreplication::SendThingProperty(self, APROP_StencilColor);
	return IntResult(0);
}

// [Doruk-Aksoy] Damage is the server's alone, so neither sends.
ExpVal SetDamage(AActor *self, const MethodArgs &a)
{
	if (ACTION_ChangeSide(self).runs)
		self->Damage = ComputeLiteralDamage(a.Int(0));
	return IntResult(0);
}

ExpVal RestoreDamage(AActor *self, const MethodArgs &)
{
	if (ACTION_ChangeSide(self).runs)
		self->Damage = self->GetDefault()->Damage;
	return IntResult(0);
}

ExpVal RestoreRenderStyle(AActor *self, const MethodArgs &)
{
	const ChangeSide side = ACTION_ChangeSide(self);
	if (!side.runs)
		return IntResult(0);
	const AActor *def = self->GetDefault();
	const FlagWords before(self);
	self->flags = (self->flags & ~MF_SHADOW) | (def->flags & MF_SHADOW);
	self->flags3 = (self->flags3 & ~MF3_GHOST) | (def->flags3 & MF3_GHOST);
	self->RenderStyle = def->RenderStyle;
	self->alpha = def->alpha;
	before.SendChanged(self, side.sends);
	if (side.sends)
	{
		zx::netreplication::SendThingProperty(self, APROP_RenderStyle);
		zx::netreplication::SendThingProperty(self, APROP_Alpha);
	}
	return IntResult(0);
}

ExpVal ClearBounce(AActor *self, const MethodArgs &)
{
	const ChangeSide side = ACTION_ChangeSide(self);
	if (side.runs)
	{
		const FlagWords before(self);
		self->BounceFlags = 0;
		before.SendChanged(self, side.sends);
	}
	return IntResult(0);
}

// [Doruk-Aksoy] ClearCounters sends the map's totals itself.
ExpVal ClearCounters(AActor *self, const MethodArgs &)
{
	const ChangeSide side = ACTION_ChangeSide(self);
	if (side.runs)
	{
		const FlagWords before(self);
		self->ClearCounters();
		before.SendChanged(self, side.sends);
	}
	return IntResult(0);
}

ExpVal SetStateLabel(AActor *self, const MethodArgs &a)
{
	return BoolResult(SetStateAndSend(self, a.State(self, 0), a.Bool(1), ACTION_ChangeSide(self)));
}

ExpVal SetIdle(AActor *self, const MethodArgs &a)
{
	FState *idle = self->FindState(NAME_Idle);
	SetStateAndSend(self, idle != NULL ? idle : self->SpawnState, a.Bool(0), ACTION_ChangeSide(self));
	return IntResult(0);
}

// [Doruk-Aksoy] uzdoom's Revive raises nothing: its flags, health and the map's kills change, each sent.
ExpVal Revive(AActor *self, const MethodArgs &)
{
	const ChangeSide side = ACTION_ChangeSide(self);
	if (!side.runs)
		return IntResult(0);
	const FlagWords before(self);
	const int monsters = level.total_monsters;
	self->Revive();
	before.SendChanged(self, side.sends);
	if (side.sends)
	{
		zx::netreplication::SendHealedHealth(self);
		zx::netreplication::SendMapTotals(level.total_monsters != monsters, false, false);
	}
	return IntResult(0);
}

// [Doruk-Aksoy] uzdoom's RaiseMobj and SinkMobj move an actor out of or into the floor by its floorclip.
ExpVal FloorClipStep(AActor *self, const MethodArgs &a, bool sink)
{
	const ChangeSide side = ACTION_ChangeSide(self);
	if (!side.runs)
		return BoolResult(false);
	bool done = false;
	const double clip = FIXED2DBL(self->floorclip);
	const double next = sink ? ComputeSinkFloorClip(clip, FIXED2DBL(self->height), a.Float(0), &done) : ComputeRaiseFloorClip(clip, a.Float(0), &done);
	const fixed_t before = self->floorclip;
	self->floorclip = ToFixed(next);
	if (side.sends && before != self->floorclip)
		zx::netreplication::SendFloorClip(self);
	return BoolResult(done);
}

ExpVal RaiseMobj(AActor *self, const MethodArgs &a)
{
	return FloorClipStep(self, a, false);
}

ExpVal SinkMobj(AActor *self, const MethodArgs &a)
{
	return FloorClipStep(self, a, true);
}

ExpVal TriggerPainChance(AActor *self, const MethodArgs &a)
{
	const ChangeSide side = ACTION_ChangeSide(self);
	return BoolResult(side.runs && P_TriggerPainChance(self, a.Name(0), a.Bool(1), side.sends));
}

AMorphedMonster *Beast(AActor *self)
{
	return self->IsKindOf(RUNTIME_CLASS(AMorphedMonster)) ? static_cast<AMorphedMonster *>(self) : NULL;
}

// [Doruk-Aksoy] Morph timing and the exit flash are the server's alone, so neither sends.
ExpVal SetMorphTics(AActor *self, const MethodArgs &a)
{
	if (!ACTION_ChangeSide(self).runs)
		return IntResult(0);
	if (self->player != NULL)
		self->player->morphTics = a.Int(0);
	else if (AMorphedMonster *beast = Beast(self))
		beast->UnmorphTime = level.time + a.Int(0);
	return IntResult(0);
}

ExpVal SetMorphExitFlash(AActor *self, const MethodArgs &a)
{
	if (!ACTION_ChangeSide(self).runs)
		return IntResult(0);
	if (self->player != NULL)
		self->player->MorphExitFlash = a.Class(0);
	else if (AMorphedMonster *beast = Beast(self))
		beast->MorphExitFlash = a.Class(0);
	return IntResult(0);
}

// [Doruk-Aksoy] P_UndoMonsterMorph sends the swap itself.
ExpVal UndoMonsterMorph(AActor *self, const MethodArgs &a)
{
	AMorphedMonster *beast = Beast(self);
	return BoolResult(beast != NULL && ACTION_ChangeSide(self).runs && P_UndoMonsterMorph(beast, a.Bool(0)));
}

ExpVal CheckUnmorph(AActor *self, const MethodArgs &)
{
	AMorphedMonster *beast = Beast(self);
	return BoolResult(beast != NULL && ACTION_ChangeSide(self).runs && ComputeUnmorphDue(beast->UnmorphTime, level.time) && P_UndoMonsterMorph(beast, false));
}

// [Doruk-Aksoy] Each machine works out its own water level, floor and ceiling every tic, so these send nothing.
ExpVal UpdateWaterLevel(AActor *self, const MethodArgs &a)
{
	return BoolResult(ACTION_ChangeSide(self).runs && self->UpdateWaterLevel(self->z, a.Bool(0)));
}

ExpVal AdjustFloorClip(AActor *self, const MethodArgs &)
{
	const ChangeSide side = ACTION_ChangeSide(self);
	if (!side.runs)
		return IntResult(0);
	const fixed_t before = self->floorclip;
	self->AdjustFloorClip();
	if (side.sends && before != self->floorclip)
		zx::netreplication::SendFloorClip(self);
	return IntResult(0);
}

ExpVal FindFloorCeiling(AActor *self, const MethodArgs &a)
{
	if (ACTION_ChangeSide(self).runs)
		P_FindFloorCeiling(self, ComputeFloorCeilingFlags(a.Int(0)));
	return IntResult(0);
}

ExpVal CheckFakeFloorTriggers(AActor *self, const MethodArgs &a)
{
	if (ACTION_ChangeSide(self).runs)
		P_CheckFakeFloorTriggers(self, ToFixed(a.Float(0)), a.Bool(1));
	return IntResult(0);
}

ExpVal CheckFor3DFloorHit(AActor *self, const MethodArgs &a)
{
	return BoolResult(ACTION_ChangeSide(self).runs && P_CheckFor3DFloorHit(self, ToFixed(a.Float(0)), a.Bool(1)));
}

ExpVal CheckFor3DCeilingHit(AActor *self, const MethodArgs &a)
{
	return BoolResult(ACTION_ChangeSide(self).runs && P_CheckFor3DCeilingHit(self, ToFixed(a.Float(0)), a.Bool(1)));
}

ExpVal CheckBossDeath(AActor *self, const MethodArgs &)
{
	return BoolResult(::CheckBossDeath(self));
}

// [Doruk-Aksoy] Removes self as uzdoom's Destroy does, the map's counts untouched, but never a live player's pawn, a mirror or a held item.
ExpVal Destroy(AActor *self, const MethodArgs &)
{
	const ChangeSide side = ACTION_ChangeSide(self);
	const bool livePawn = self->player != NULL && self->player->mo == self;
	const bool held = self->IsKindOf(RUNTIME_CLASS(AInventory)) && static_cast<AInventory *>(self)->Owner != NULL;
	if (!side.runs || !ComputeDestroyRemoves(livePawn, (self->NetworkFlags & NETFL_MIRROR) != 0, held))
		return IntResult(0);
	if (side.sends)
		zx::netreplication::SendDestroyedThing(self);
	self->Destroy();
	return IntResult(0);
}

const MethodEntry kEntries[] = {
	{ "void AddZ(double zadd, bool moving = true)", AddZ },
	{ "void SetZ(double z)", SetZ },
	{ "void Thrust(double speed = 1e37, double angle = 1e37)", Thrust },
	{ "void VelFromAngle(double speed = 1e37, double angle = 1e37)", VelFromAngle },
	{ "void Vel3DFromAngle(double speed, double angle, double pitch)", Vel3DFromAngle },
	{ "void ChangeTid(int newtid)", ChangeTid },
	{ "void SetTag(string defstr = \"\")", SetTag },
	{ "void SetShade(color col)", SetShade },
	{ "void SetDamage(int dmg)", SetDamage },
	{ "void RestoreDamage()", RestoreDamage },
	{ "void RestoreRenderStyle()", RestoreRenderStyle },
	{ "void ClearBounce()", ClearBounce },
	{ "void ClearCounters()", ClearCounters },
	{ "bool SetStateLabel(statelabel st, bool nofunction = false)", SetStateLabel },
	{ "void SetIdle(bool nofunction = false)", SetIdle },
	{ "void Revive()", Revive },
	{ "bool RaiseMobj(double speed)", RaiseMobj },
	{ "bool SinkMobj(double speed)", SinkMobj },
	{ "bool TriggerPainChance(Name mod, bool forcedPain = false)", TriggerPainChance },
	{ "void SetMorphTics(int dur)", SetMorphTics },
	{ "void SetMorphExitFlash(class<Actor> flash)", SetMorphExitFlash },
	{ "bool UndoMonsterMorph(bool force = false)", UndoMonsterMorph },
	{ "bool CheckUnmorph()", CheckUnmorph },
	{ "bool UpdateWaterLevel(bool splash = true)", UpdateWaterLevel },
	{ "void AdjustFloorClip()", AdjustFloorClip },
	{ "void FindFloorCeiling(int flags = 0)", FindFloorCeiling },
	{ "void CheckFakeFloorTriggers(double oldz, bool oldz_has_viewheight = false)", CheckFakeFloorTriggers },
	{ "bool CheckFor3DFloorHit(double z, bool trigger)", CheckFor3DFloorHit },
	{ "bool CheckFor3DCeilingHit(double z, bool trigger)", CheckFor3DCeilingHit },
	{ "bool CheckBossDeath()", CheckBossDeath },
	{ "void Destroy()", Destroy },
};

} // namespace

const MethodTable kActorMethods = { kEntries, sizeof(kEntries) / sizeof(kEntries[0]) };

}} // namespace zx::decoratemethods
