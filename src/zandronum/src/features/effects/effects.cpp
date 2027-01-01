// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] FUA_EFFECT's pool: adoption at an effect's first tick, each record's tic, its stand-in actor, and its render record (see README.md).
#include "features/effects/effects.h"

#include "actor.h"
#include "a_pickups.h"
#include "c_cvars.h"
#include "c_dispatch.h"
#include "doomstat.h"
#include "dthinker.h"
#include "g_level.h"
#include "info.h"
#include "m_bbox.h"
#include "m_random.h"
#include "p_acs.h"
#include "p_local.h"
#include "p_lnspec.h"
#include "p_spec.h"
#include "r_sky.h"
#include "r_state.h"
#include "r_utility.h"
#include "s_sound.h"
#include "templates.h"
#include "v_text.h"
#include "thingdef/thingdef.h"
#include "thingdef/thingdef_exp.h"
#include "features/bounce/computation/bounce_compute.h"
#include "features/compat-rules/computation/compatrules_compute.h"
#include "features/acs-handles/acshandles.h"
#include "features/actormaterials/actormaterials.h"
#include "features/compat-oldnodelay/computation/oldnodelay_compute.h"
#include "features/decals/decals.h"
#include "features/decorate-uzdoom/clientside.h"
#include "features/effects/computation/acsscan_compute.h"
#include "features/effects/computation/scrollcells_compute.h"
#include "features/gamecopy/actors.h"
#include "features/gamecopy/computation/serial_compute.h"
#include "features/mbf21/dehflags.h"
#include "features/net-session/netrole.h"
#include "features/net-snapshot/capture.h"
#include "features/relink-in-place/computation/relink_compute.h"
#include "features/telemetry/telemetry.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <deque>
#include <map>
#include <vector>

// [Doruk-Aksoy] Off, FUA_EFFECT actors stay actors, for comparing the two.
CVAR(Bool, fua_effects, true, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)

EXTERN_CVAR(Int, zacompatflags)

namespace zx { namespace effects {

static_assert(ZX_EFFECT_BOUNCE_Walls == BOUNCE_Walls && ZX_EFFECT_BOUNCE_Floors == BOUNCE_Floors && ZX_EFFECT_BOUNCE_Ceilings == BOUNCE_Ceilings
	&& ZX_EFFECT_BOUNCE_AutoOff == BOUNCE_AutoOff && ZX_EFFECT_BOUNCE_HereticType == BOUNCE_HereticType
	&& ZX_EFFECT_BOUNCE_UseSeeSound == BOUNCE_UseSeeSound && ZX_EFFECT_BOUNCE_NoWallSound == BOUNCE_NoWallSound
	&& ZX_EFFECT_BOUNCE_Quiet == BOUNCE_Quiet && ZX_EFFECT_BOUNCE_MBF == BOUNCE_MBF
	&& ZX_EFFECT_BOUNCE_AutoOffFloorOnly == BOUNCE_AutoOffFloorOnly && ZX_EFFECT_BOUNCE_TypeMask == BOUNCE_TypeMask,
	"effects_compute.h's bounce bits are actor.h's");

static_assert(kSpecialThrustThing == ThrustThing && kSpecialThrustThingZ == ThrustThingZ, "the self specials keep actionspecials.h's numbers");
#define ZX_ACS_SAME(k, p) static_assert(k == DLevelScript::p, "acsscan_compute.h's " #k " is p_acs.h's " #p);
ZX_ACS_SAME(kAcsNop, PCD_NOP) ZX_ACS_SAME(kAcsTerminate, PCD_TERMINATE) ZX_ACS_SAME(kAcsSuspend, PCD_SUSPEND)
ZX_ACS_SAME(kAcsPushNumber, PCD_PUSHNUMBER) ZX_ACS_SAME(kAcsAdd, PCD_ADD) ZX_ACS_SAME(kAcsSubtract, PCD_SUBTRACT)
ZX_ACS_SAME(kAcsMultiply, PCD_MULTIPLY) ZX_ACS_SAME(kAcsDivide, PCD_DIVIDE) ZX_ACS_SAME(kAcsModulus, PCD_MODULUS)
ZX_ACS_SAME(kAcsEq, PCD_EQ) ZX_ACS_SAME(kAcsNe, PCD_NE) ZX_ACS_SAME(kAcsLt, PCD_LT) ZX_ACS_SAME(kAcsGt, PCD_GT)
ZX_ACS_SAME(kAcsLe, PCD_LE) ZX_ACS_SAME(kAcsGe, PCD_GE) ZX_ACS_SAME(kAcsAssignScriptVar, PCD_ASSIGNSCRIPTVAR)
ZX_ACS_SAME(kAcsPushScriptVar, PCD_PUSHSCRIPTVAR) ZX_ACS_SAME(kAcsAddScriptVar, PCD_ADDSCRIPTVAR)
ZX_ACS_SAME(kAcsSubScriptVar, PCD_SUBSCRIPTVAR) ZX_ACS_SAME(kAcsMulScriptVar, PCD_MULSCRIPTVAR)
ZX_ACS_SAME(kAcsDivScriptVar, PCD_DIVSCRIPTVAR) ZX_ACS_SAME(kAcsModScriptVar, PCD_MODSCRIPTVAR)
ZX_ACS_SAME(kAcsIncScriptVar, PCD_INCSCRIPTVAR) ZX_ACS_SAME(kAcsDecScriptVar, PCD_DECSCRIPTVAR)
ZX_ACS_SAME(kAcsGoto, PCD_GOTO) ZX_ACS_SAME(kAcsIfGoto, PCD_IFGOTO) ZX_ACS_SAME(kAcsDrop, PCD_DROP)
ZX_ACS_SAME(kAcsDelay, PCD_DELAY) ZX_ACS_SAME(kAcsDelayDirect, PCD_DELAYDIRECT) ZX_ACS_SAME(kAcsRestart, PCD_RESTART)
ZX_ACS_SAME(kAcsAndLogical, PCD_ANDLOGICAL) ZX_ACS_SAME(kAcsOrLogical, PCD_ORLOGICAL) ZX_ACS_SAME(kAcsAndBitwise, PCD_ANDBITWISE)
ZX_ACS_SAME(kAcsOrBitwise, PCD_ORBITWISE) ZX_ACS_SAME(kAcsEorBitwise, PCD_EORBITWISE) ZX_ACS_SAME(kAcsNegateLogical, PCD_NEGATELOGICAL)
ZX_ACS_SAME(kAcsLShift, PCD_LSHIFT) ZX_ACS_SAME(kAcsRShift, PCD_RSHIFT) ZX_ACS_SAME(kAcsUnaryMinus, PCD_UNARYMINUS)
ZX_ACS_SAME(kAcsIfNotGoto, PCD_IFNOTGOTO) ZX_ACS_SAME(kAcsCaseGoto, PCD_CASEGOTO) ZX_ACS_SAME(kAcsFixedMul, PCD_FIXEDMUL)
ZX_ACS_SAME(kAcsFixedDiv, PCD_FIXEDDIV) ZX_ACS_SAME(kAcsPushByte, PCD_PUSHBYTE) ZX_ACS_SAME(kAcsPushBytes, PCD_PUSHBYTES)
ZX_ACS_SAME(kAcsPush2Bytes, PCD_PUSH2BYTES) ZX_ACS_SAME(kAcsPush3Bytes, PCD_PUSH3BYTES) ZX_ACS_SAME(kAcsPush4Bytes, PCD_PUSH4BYTES)
ZX_ACS_SAME(kAcsPush5Bytes, PCD_PUSH5BYTES) ZX_ACS_SAME(kAcsDup, PCD_DUP) ZX_ACS_SAME(kAcsSwap, PCD_SWAP)
ZX_ACS_SAME(kAcsTagString, PCD_TAGSTRING) ZX_ACS_SAME(kAcsGetCVar, PCD_GETCVAR) ZX_ACS_SAME(kAcsCaseGotoSorted, PCD_CASEGOTOSORTED)
ZX_ACS_SAME(kAcsNegateBinary, PCD_NEGATEBINARY) ZX_ACS_SAME(kAcsSetActorState, PCD_SETACTORSTATE)
#undef ZX_ACS_SAME

thread_local FRandom *g_drawStream = NULL;

namespace {

// [Doruk-Aksoy] The stream effects draw from, a client stream so never saved, summed or sent.
FCRandom pr_effects("FuaEffects");

// [Doruk-Aksoy] Past this many records one goes for each new one (Evict), as particles are recycled.
const int kMaxEffects = 16384;

// [Doruk-Aksoy] A class's verdict, its stand-in actor while a level runs, and the render record its effects start from.
struct EffectClass
{
	const PClass *type = NULL;
	AActor *defaults = NULL;
	bool eligible = false;         // [Doruk-Aksoy] on this level
	bool staticEligible = false;   // [Doruk-Aksoy] on any level whose BEHAVIOR finds its scripts cosmetic
	bool warned = false;           // [Doruk-Aksoy] a level's refusal already printed
	size_t index = 0;
	std::vector<const PClass *> spawns;   // [Doruk-Aksoy] the FUA_EFFECT classes its states spawn
	std::vector<int> scripts;             // [Doruk-Aksoy] the scripts its states run, a name's as minus its FName
	std::vector<const PClass *> tokens;   // [Doruk-Aksoy] the inventory tokens its states give, take or check, at most kEffectTokens
	AActor *standIn = NULL;
	zx::gamecopy::ActorRecord look;
	bool lookTaken = false;
	unsigned adopted = 0;
	int live = 0;          // [Doruk-Aksoy] its live records
	int usual = 0;         // [Doruk-Aksoy] how many it had when the pool was last half empty
	size_t oldest = 0;     // [Doruk-Aksoy] none of them before this index
	int material = 0;   // [Doruk-Aksoy] the actor material, one up, its actors start on this level
	bool joins = false; // [Doruk-Aksoy] its actors join sector lists, so a carrying floor carries its records
	bool followsPointers = false; // [Doruk-Aksoy] a state's action works on the actor a pointer picks
	bool rides = false; // [Doruk-Aksoy] a moving sector moves its actors, so its records too
	UserSpan user = {};  // [Doruk-Aksoy] its user variables' bytes in the object, which each record keeps in g_userBytes
};

// [Doruk-Aksoy] Each class's, reached through its FActorInfo, kept here so a restart's new FActorInfo starts unjudged.
std::deque<EffectClass> g_classes;

// [Doruk-Aksoy] The actor members a record keeps, which its stand-in is loaded with to run an action and read back from after.
#define ZX_EFFECT_FIELDS(F) \
	F(x) F(y) F(z) F(PrevX) F(PrevY) F(PrevZ) F(velx) F(vely) F(velz) F(floorz) F(ceilingz) \
	F(alpha) F(scaleX) F(scaleY) F(angle) F(PrevAngle) F(pitch) F(roll) F(PrevRoll) \
	F(RenderStyle) F(flags) F(flags3) F(flags6) F(health) F(DamageType) F(renderflags) F(Translation) F(tics) F(reactiontime) \
	F(bouncecount) F(BounceFlags) F(sprite) F(frame) F(state) F(Sector) F(subsector) F(floorpic) F(ceilingpic) F(gravity) \
	F(waterlevel) F(boomwaterlevel)

// [Doruk-Aksoy] Those the render record takes from the effect over its class's.
#define ZX_EFFECT_DRAWN(F) \
	F(x) F(y) F(z) F(PrevX) F(PrevY) F(PrevZ) F(velx) F(vely) F(velz) F(floorz) F(ceilingz) \
	F(alpha) F(scaleX) F(scaleY) F(angle) F(PrevAngle) F(pitch) F(roll) F(PrevRoll) \
	F(RenderStyle) F(flags) F(renderflags) F(Translation) F(tics) F(reactiontime) \
	F(sprite) F(frame) F(state) F(Sector) F(subsector)

struct Effect
{
	EffectClass *cls;
#define ZX_EFFECT_DECLARE(m) decltype(AActor::m) m;
	ZX_EFFECT_FIELDS(ZX_EFFECT_DECLARE)
#undef ZX_EFFECT_DECLARE
	int tokens[kEffectTokens];   // [Doruk-Aksoy] each of its class's tokens' amount, 0 for none
	unsigned serial;   // [Doruk-Aksoy] its render id, given at its first take
	size_t userAt;     // [Doruk-Aksoy] where its user variables start in g_userBytes, for a class that has any
	bool noDelay;      // [Doruk-Aksoy] its first tic still owes a NoDelay spawn state its action
	bool fresh;        // [Doruk-Aksoy] in its first tic, which its actor would tick after the scripts' turn
	bool dead;
};

std::vector<Effect> g_pool;
std::vector<uint8_t> g_userBytes;   // [Doruk-Aksoy] each record's user variables, its class's span at its userAt
int g_live = 0;
size_t g_riders = 0;          // [Doruk-Aksoy] live records whose class rides
AActor *g_standIn = NULL;     // [Doruk-Aksoy] the stand-in running a record's action now
size_t g_running = 0;         // [Doruk-Aksoy] and that record's index
std::vector<AActor *> g_spawned;   // [Doruk-Aksoy] what that action spawned
// [Doruk-Aksoy] A script a record started in its first tic, run after the pool's next tick, as its actor's would run at the next tic's script turn.
struct QueuedScript { size_t record; int script; int flags; int argcount; int args[kDeferredScriptArgs]; };
std::vector<QueuedScript> g_scripts;
bool g_ticking = false;
bool g_judgedAll = false;
bool g_judgedLevel = false;
unsigned g_adopted = 0, g_evicted = 0;
int g_peak = 0;

// [Doruk-Aksoy] The classes owning an argument that runs a line special or a script.
TMap<const PClass *, bool> g_specialOwners;
bool g_specialOwnersBuilt = false;

bool OwnsSpecialCall(const PClass *type)
{
	if (!g_specialOwnersBuilt)
	{
		for (unsigned i = 0; i < StateParams.Size(); i++)
			if (const PClass *owner = StateParams.SpecialCallOwner(i)) g_specialOwners[owner] = true;
		g_specialOwnersBuilt = true;
	}
	return g_specialOwners.CheckKey(type) != NULL;
}

// [Doruk-Aksoy] Whether an item class is plain Inventory, its first native ancestor AInventory itself, so a token with no code of its own.
bool PlainInventory(const PClass *type)
{
	const PClass *p = type;
	while (p != NULL && p->bRuntimeClass) p = p->ParentClass;
	return p == RUNTIME_CLASS(AInventory);
}

void JudgeState(const FState &s, ClassFacts &facts, FString &detail, EffectClass &c)
{
	if (s.Light != 0) facts.hasLights = true;
	if (s.ActionFunc == NULL) return;
	const char *name = FindFunctionName(s.ActionFunc);
	const ActionKind kind = ComputeActionKind(name);
	if (kind == ActionKind::Refused)
	{
		if (!facts.refusedAction) detail.Format(" (%s)", name != NULL ? name : "a { } block");
		facts.refusedAction = true;
		return;
	}
	const int pointerArg = ComputePointerArg(name);
	FxExpression *pointer = pointerArg < 0 ? NULL : StateParams.Get(s.ParameterIndex - 1 + pointerArg);
	if (pointer != NULL && (!pointer->isConstant() || pointer->EvalExpression(NULL).GetInt() != 0)) c.followsPointers = true;
	for (const LoopArg &arg : ComputeSoundLoopArgs(name))
	{
		FxExpression *x = StateParams.Get(s.ParameterIndex - 1 + arg.index);
		const bool constant = x != NULL && x->isConstant();
		if (ComputeArgLoops(arg, constant, constant ? x->EvalExpression(NULL).GetInt() : 0)) facts.loopingSound = true;
	}
	if (kind == ActionKind::Token)
	{
		const TokenArgs args = ComputeTokenArgs(name);
		FxExpression *item = StateParams.Get(s.ParameterIndex - 1 + args.item);
		FxExpression *owner = StateParams.Get(s.ParameterIndex - 1 + args.owner);
		const bool ownerConstant = owner != NULL && owner->isConstant();
		const PClass *type = (item != NULL && item->isConstant()) ? item->EvalExpression(NULL).GetClass() : NULL;
		if (ComputeTokenUsable(type != NULL, type != NULL && PlainInventory(type), ownerConstant, ownerConstant ? owner->EvalExpression(NULL).GetInt() : 0))
		{
			if (std::find(c.tokens.begin(), c.tokens.end(), type) == c.tokens.end()) c.tokens.push_back(type);
			if (c.tokens.size() <= kEffectTokens) return;
		}
		if (!facts.refusedAction) detail.Format(" (%s)", name);
		facts.refusedAction = true;
		return;
	}
	if (kind == ActionKind::Special)
	{
		// [Doruk-Aksoy] A_CallSpecial's first parameter is the special, the rest its arguments, a missing one 0.
		FxExpression *num = StateParams.Get(s.ParameterIndex - 1);
		const bool numConstant = num != NULL && num->isConstant();
		const int special = numConstant ? num->EvalExpression(NULL).GetInt() : 0;
		const int tidArg = ComputeSelfSpecialTidArg(special);
		FxExpression *tid = tidArg < 0 ? NULL : StateParams.Get(s.ParameterIndex + tidArg);
		const bool tidConstant = tidArg >= 0 && (tid == NULL || tid->isConstant());
		if (ComputeSelfSpecial(numConstant, special, tidConstant, tid != NULL && tidConstant ? tid->EvalExpression(NULL).GetInt() : 0)) return;
		if (!facts.refusedAction) detail.Format(" (%s)", name);
		facts.refusedAction = true;
		return;
	}
	if (kind == ActionKind::Script)
	{
		const ScriptArgs args = ComputeScriptArgs(name);
		FxExpression *script = StateParams.Get(s.ParameterIndex - 1 + args.script);
		FxExpression *map = args.map < 0 ? NULL : StateParams.Get(s.ParameterIndex - 1 + args.map);
		const bool scriptConstant = script != NULL && script->isConstant(), mapConstant = map != NULL && map->isConstant();
		if (ComputeScriptCallFixed(args, scriptConstant, mapConstant, mapConstant ? map->EvalExpression(NULL).GetInt() : 0))
			c.scripts.push_back(-int(script->EvalExpression(NULL).GetName()));
		else facts.computedScript = true;
		return;
	}
	if (kind != ActionKind::Spawner) return;
	const int aimArg = ComputeSpawnAimArg(name);
	FxExpression *aim = aimArg < 0 ? NULL : StateParams.Get(s.ParameterIndex - 1 + aimArg);
	const bool aimConstant = aim == NULL || aim->isConstant();
	if (aimArg >= 0 && ComputeSpawnNeedsPointer(aimConstant, aim != NULL && aimConstant ? aim->EvalExpression(NULL).GetInt() : 0))
	{
		if (!facts.refusedAction) detail.Format(" (%s aimed at a pointer)", name);
		facts.refusedAction = true;
		return;
	}
	FxExpression *x = StateParams.Get(s.ParameterIndex - 1);
	const PClass *spawned = (x != NULL && x->isConstant()) ? x->EvalExpression(NULL).GetClass() : NULL;
	// [Doruk-Aksoy] Every spawner spawns what replaces the class it names; a skill's own replacement is not looked up, since a class is judged once for all skills.
	if (spawned != NULL && spawned->ActorInfo != NULL) spawned = spawned->ActorInfo->GetReplacement(false)->Class;
	if (spawned == NULL || !(GetDefaultByType(spawned)->fua_flags & FUAF_EFFECT)) facts.spawnsActor = true;
	else c.spawns.push_back(spawned);
}

void Judge(EffectClass &c)
{
	ClassFacts facts;
	FString detail;
	for (const PClass *p = c.type; p != NULL && p != RUNTIME_CLASS(AActor); p = p->ParentClass)
	{
		if (!p->bRuntimeClass) facts.nativeBase = true;
		const FActorInfo *info = p->ActorInfo;
		if (info == NULL) continue;
		if (info->FuaLightAssociations != nullptr) facts.hasLights = true;
		if (OwnsSpecialCall(p)) facts.callsSpecial = true;
	}
	zx::netsnapshot::AnyReachableState(c.type, [&](const FState *s) { JudgeState(*s, facts, detail, c); return false; });
	facts.particleTrail = c.defaults->effects != 0;
	facts.windThrust = !!(c.defaults->flags2 & MF2_WINDTHRUST);
	facts.shootable = !!(c.defaults->flags & MF_SHOOTABLE);
	const Refusal refusal = ComputeVerdict(facts);
	c.eligible = c.staticEligible = refusal == Refusal::None;
	if (!c.eligible)
		Printf(TEXTCOLOR_ORANGE "FUA_EFFECT %s stays an actor: %s%s.\n", c.type->TypeName.GetChars(), ComputeRefusalText(refusal),
			refusal == Refusal::Action ? detail.GetChars() : "");
}

EffectClass &ClassOf(const PClass *type)
{
	FActorInfo *info = type->ActorInfo;
	if (info->FuaEffect == nullptr)
	{
		g_classes.emplace_back();
		EffectClass &c = g_classes.back();
		c.type = type;
		c.index = g_classes.size() - 1;
		c.defaults = GetDefaultByType(type);
		const AActor *d = c.defaults;
		const bool asks = (d->flags5 & MF5_MOVEWITHSECTOR) || (d->flags2 & (MF2_FLOORCLIP | MF2_WINDTHRUST));
		c.joins = !zx::decorateuzdoom::IsClientSideClass(type) && ComputeJoinsSectorLists(!!(d->flags5 & MF5_NOINTERACTION), !!(d->NetworkFlags & NETFL_CLIENTSIDEONLY), asks);
		c.rides = ComputeRides(c.joins, !!(d->flags & MF_NOBLOCKMAP), !!(d->flags5 & MF5_MOVEWITHSECTOR));
		const PClass *native = type;
		while (native->bRuntimeClass && native->ParentClass != NULL) native = native->ParentClass;
		c.user = ComputeUserSpan(type->Size, native->Size);
		Judge(c);
		info->FuaEffect = &c;
	}
	return *static_cast<EffectClass *>(info->FuaEffect);
}

// [Doruk-Aksoy] Every FUA_EFFECT class judged once, at the first level, so a mod's author reads every refusal at once.
void JudgeAllOnce()
{
	if (g_judgedAll) return;
	g_judgedAll = true;
	for (unsigned i = 0; i < PClass::m_Types.Size(); i++)
	{
		const PClass *type = PClass::m_Types[i];
		if (type->ActorInfo != NULL && (GetDefaultByType(type)->fua_flags & FUAF_EFFECT)) ClassOf(type);
	}
	std::vector<bool> eligible;
	std::vector<std::vector<size_t>> spawns(g_classes.size());
	for (size_t i = 0; i < g_classes.size(); i++)
	{
		eligible.push_back(g_classes[i].eligible);
		for (const PClass *spawned : g_classes[i].spawns) spawns[i].push_back(ClassOf(spawned).index);
	}
	ComputeRefuseSpawners(eligible, spawns);
	for (size_t i = 0; i < g_classes.size(); i++)
	{
		if (eligible[i] == g_classes[i].eligible) continue;
		g_classes[i].eligible = g_classes[i].staticEligible = false;
		Printf(TEXTCOLOR_ORANGE "FUA_EFFECT %s stays an actor: %s.\n", g_classes[i].type->TypeName.GetChars(), ComputeRefusalText(Refusal::SpawnsRefused));
	}
}

// [Doruk-Aksoy] The verdict on script `number` in this level's modules, a script none holds running nothing for a record as for an actor.
ScriptScan ScanScript(int number)
{
	FBehavior *module = NULL;
	const ScriptPtr *ptr = FBehavior::StaticFindScript(number, module);
	if (ptr == NULL) return { ScriptFault::None, 0 };
	const uint8_t *data = reinterpret_cast<const uint8_t *>(module->Ofs2PC(0));
	return ComputeScriptScan(data, size_t(module->GetDataSize()), ptr->Address, module->GetFormat() == ACS_LittleEnhanced);
}

// [Doruk-Aksoy] Each class's verdict on this level, once its modules are loaded: a class whose script is not cosmetic here stays an actor, and so does each that spawns it.
void JudgeLevelOnce()
{
	if (g_judgedLevel) return;
	JudgeAllOnce();
	g_judgedLevel = true;
	std::map<int, ScriptScan> scans;
	std::vector<bool> eligible, scriptsOk;
	std::vector<std::vector<size_t>> spawns(g_classes.size());
	for (size_t i = 0; i < g_classes.size(); i++)
	{
		EffectClass &c = g_classes[i];
		c.material = zx::actormaterials::StartMaterial(c.defaults);
		bool ok = true;
		for (size_t k = 0; ok && c.staticEligible && k < c.scripts.size(); k++)
		{
			const int number = c.scripts[k];
			if (scans.find(number) == scans.end()) scans[number] = ScanScript(number);
			const ScriptScan &scan = scans[number];
			ok = scan.fault == ScriptFault::None;
			if (ok || c.warned) continue;
			c.warned = true;
			FString script;
			if (number < 0) script.Format("\"%s\"", FName(ENamedName(-number)).GetChars());
			else script.Format("%d", number);
			Printf(TEXTCOLOR_ORANGE "FUA_EFFECT %s stays an actor on this level: script %s %s (p-code %d).\n", c.type->TypeName.GetChars(),
				script.GetChars(), ComputeScriptFaultText(scan.fault), scan.op);
		}
		scriptsOk.push_back(ok);
		eligible.push_back(c.staticEligible && ok);
		for (const PClass *spawned : c.spawns) spawns[i].push_back(ClassOf(spawned).index);
	}
	ComputeRefuseSpawners(eligible, spawns);
	for (size_t i = 0; i < g_classes.size(); i++)
	{
		EffectClass &c = g_classes[i];
		c.eligible = eligible[i];
		if (c.eligible || !c.staticEligible || !scriptsOk[i] || c.warned) continue;
		c.warned = true;
		Printf(TEXTCOLOR_ORANGE "FUA_EFFECT %s stays an actor on this level: %s.\n", c.type->TypeName.GetChars(), ComputeRefusalText(Refusal::SpawnsRefused));
	}
}

AActor *StandInFor(EffectClass &c)
{
	if (c.standIn == NULL)
	{
		AActor *a = static_cast<AActor *>(const_cast<PClass *>(c.type)->CreateNew());
		a->Park();
		zx::actormaterials::InitActor(a);
		a->flags |= MF_NOSECTOR | MF_NOBLOCKMAP;
		a->state = a->SpawnState;
		a->Sector = &sectors[0];
		a->subsector = &subsectors[0];
		c.standIn = a;
	}
	return c.standIn;
}

void Load(const Effect &e, AActor *a)
{
#define ZX_EFFECT_LOAD(m) a->m = e.m;
	ZX_EFFECT_FIELDS(ZX_EFFECT_LOAD)
#undef ZX_EFFECT_LOAD
	const UserSpan &u = e.cls->user;
	if (u.size != 0) memcpy(reinterpret_cast<uint8_t *>(a) + u.offset, &g_userBytes[e.userAt], u.size);
}

void Store(const AActor *a, Effect &e)
{
#define ZX_EFFECT_STORE(m) e.m = a->m;
	ZX_EFFECT_FIELDS(ZX_EFFECT_STORE)
#undef ZX_EFFECT_STORE
	const UserSpan &u = e.cls->user;
	if (u.size != 0) memcpy(&g_userBytes[e.userAt], reinterpret_cast<const uint8_t *>(a) + u.offset, u.size);
}

// [Doruk-Aksoy] Whether an effect actor stays one: something names it (ComputeNamed), a temporary reference aside, or it holds a material its class does not.
bool Kept(AActor *a, const EffectClass &c)
{
	return ComputeNamed(a->tid != 0, acshandles::HoldsLastingRef(a), a->master != NULL, a->tracer != NULL, c.followsPointers) || ComputeOwnMaterial(a->fua_material, a->fua_materialSlot, c.material);
}

bool CanAdopt(AActor *a)
{
	if (a->state == NULL) return false;
	JudgeLevelOnce();
	const EffectClass &c = ClassOf(a->GetClass());
	return ComputeAdoptable(fua_effects, zx::net::IsServer(), c.eligible, Kept(a, c));
}

void Kill(size_t i)
{
	if (g_pool[i].dead) return;
	g_pool[i].dead = true;
	g_live--;
	g_pool[i].cls->live--;
	if (g_pool[i].cls->rides) g_riders--;
}

// [Doruk-Aksoy] Makes room for one record: the class that grew most since the pool was half empty loses its oldest, so a burst leaves what was there before it.
void Evict()
{
	for (int n = ComputeEvictions(g_live, kMaxEffects); n > 0; n--)
	{
		EffectClass &c = g_classes[ComputeMostLive(g_classes.size(), [](size_t i) { return g_classes[i].live - g_classes[i].usual; })];
		c.oldest = ComputeNextMatch(c.oldest, g_pool.size(), [&c](size_t i) { return !g_pool[i].dead && g_pool[i].cls == &c; });
		if (c.oldest == g_pool.size()) return;
		Kill(c.oldest);
		g_evicted++;
	}
}

// [Doruk-Aksoy] The actor's record joins the pool's end, and the actor goes.
void Adopt(AActor *a)
{
	EffectClass &c = ClassOf(a->GetClass());
	Evict();
	// [Doruk-Aksoy] Its stand-in made here on the game thread, never in the render copy's fill.
	StandInFor(c);
	Effect e;
	e.cls = &c;
#define ZX_EFFECT_TAKE(m) e.m = a->m;
	ZX_EFFECT_FIELDS(ZX_EFFECT_TAKE)
#undef ZX_EFFECT_TAKE
	for (size_t k = 0; k < kEffectTokens; k++)
	{
		AInventory *held = k < c.tokens.size() ? a->FindInventory(c.tokens[k]) : NULL;
		e.tokens[k] = held != NULL ? held->Amount : 0;
	}
	e.serial = zx::gamecopy::kNoId;
	e.userAt = g_userBytes.size();
	const uint8_t *user = reinterpret_cast<const uint8_t *>(a) + c.user.offset;
	g_userBytes.insert(g_userBytes.end(), user, user + c.user.size);
	e.noDelay = (a->flags7 & MF7_HANDLENODELAY) != 0;
	e.fresh = true;
	e.dead = false;
	g_pool.push_back(e);
	g_live++;
	c.live++;
	if (c.rides) g_riders++;
	if (g_live > g_peak) g_peak = g_live;
	c.adopted++;
	g_adopted++;
	a->Destroy();
}

// [Doruk-Aksoy] What an action run on a stand-in spawned loses its pointers to the stand-in, and in the pool's tic an effect of it becomes a record at once, as a fresh thinker ticks in the tic that made it.
void Settle(AActor *standIn)
{
	std::vector<AActor *> spawned;
	spawned.swap(g_spawned);
	for (AActor *s : spawned)
	{
		if (s->ObjectFlags & OF_EuthanizeMe) continue;
		if (s->target == standIn) s->target = NULL;
		if (s->master == standIn) s->master = NULL;
		if (s->tracer == standIn) s->tracer = NULL;
		if (!g_ticking || !(s->ObjectFlags & OF_JustSpawned) || !(s->fua_flags & FUAF_EFFECT) || !CanAdopt(s)) continue;
		s->PostBeginPlay();
		if (!(s->ObjectFlags & OF_EuthanizeMe)) Adopt(s);
	}
}

// [Doruk-Aksoy] Record i's stand-in loaded, run by fn, and read back; false when the record ended.
template <class Fn> bool Run(size_t i, Fn fn)
{
	AActor *a = StandInFor(*g_pool[i].cls);
	Load(g_pool[i], a);
	g_standIn = a;
	g_running = i;
	fn(a);
	g_standIn = NULL;
	if (a->ObjectFlags & OF_EuthanizeMe)
	{
		a->ObjectFlags &= ~OF_EuthanizeMe;
		Kill(i);
	}
	else Store(a, g_pool[i]);
	if (!g_spawned.empty()) Settle(a);
	return !g_pool[i].dead;
}

// [Doruk-Aksoy] Whether (x, y) lies strictly in front of each of the subsector's segs, the side test flooring so a point on one fails.
bool FrontOfEverySeg(const subsector_t &ss, fixed_t x, fixed_t y)
{
	for (DWORD k = 0; k < ss.numlines; k++)
	{
		const seg_t &seg = ss.firstline[k];
		if (DMulScale32(y - seg.v1->y, seg.v2->x - seg.v1->x, seg.v1->x - x, seg.v2->y - seg.v1->y) >= 0) return false;
	}
	return true;
}

std::vector<XFloor> g_xfloors;      // [Doruk-Aksoy] the solid 3D floors at the point being judged
std::vector<F3DFloor *> g_rovers;   // [Doruk-Aksoy] and the 3D floor each is

// [Doruk-Aksoy] Adds sector s's solid 3D floors at (x, y), as the engine's passes skip one that is not solid or does not exist.
void AddSolidXFloors(const sector_t *s, fixed_t x, fixed_t y)
{
	for (unsigned k = 0; k < s->e->XFloor.ffloors.Size(); k++)
	{
		F3DFloor *rover = s->e->XFloor.ffloors[k];
		if (!(rover->flags & FF_SOLID) || !(rover->flags & FF_EXISTS)) continue;
		g_xfloors.push_back(XFloor{ rover->bottom.plane->ZatPoint(x, y).Raw(), rover->top.plane->ZatPoint(x, y).Raw() });
		g_rovers.push_back(rover);
	}
}

// [Doruk-Aksoy] The floor and ceiling where the effect stands, as P_CheckPosition finds them at its point, 3D floors included.
void SetPlanes(Effect &e)
{
	const sector_t *s = e.Sector;
	e.floorz = s->floorplane.ZatPoint(e.x, e.y);
	e.ceilingz = s->ceilingplane.ZatPoint(e.x, e.y);
	e.floorpic = s->GetTexture(sector_t::floor);
	e.ceilingpic = s->GetTexture(sector_t::ceiling);
	if (s->e->XFloor.ffloors.Size() == 0) return;
	g_xfloors.clear();
	g_rovers.clear();
	AddSolidXFloors(s, e.x, e.y);
	const XPlanes p = ComputeXFloorPlanes(e.z.Raw(), e.cls->defaults->height.Raw(), e.floorz.Raw(), e.ceilingz.Raw(), g_xfloors, false);
	if (p.floorIndex >= 0)
	{
		e.floorz = fixed_t::FromRaw(p.floorz);
		e.floorpic = *g_rovers[p.floorIndex]->top.texture;
	}
	if (p.ceilingIndex >= 0)
	{
		e.ceilingz = fixed_t::FromRaw(p.ceilingz);
		e.ceilingpic = *g_rovers[p.ceilingIndex]->bottom.texture;
	}
}

// [Doruk-Aksoy] The effect's subsector, sector and planes where it stands, its subsector given when the caller found it already.
void Relocate(Effect &e, subsector_t *found = NULL)
{
	e.subsector = found != NULL ? found : R_PointInSubsector(e.x, e.y);
	e.Sector = e.subsector->sector;
	SetPlanes(e);
}

// [Doruk-Aksoy] The class values of an effect's class, read from its FActorInfo since a defaults object may hold its parent's Class.
const ZxClassFields &Fields(const Effect &e)
{
	return e.cls->type->ActorInfo->Fields;
}

void PlayBounce(const Effect &e, bool onFloor)
{
	AActor *d = e.cls->defaults;
	const ZxClassFields &f = Fields(e);
	const BounceSound kind = ComputeBounceSound((d->STFlags & STFL_USESTBOUNCESOUND) != 0, onFloor, e.BounceFlags, f.WallBounceSound > 0);
	if (kind == BounceSound::None) return;
	FSoundID sound = kind == BounceSound::Grenade ? FSoundID("weapons/grbnce")
		: kind == BounceSound::See ? d->Ext().SeeSound
		: kind == BounceSound::Bounce ? f.BounceSound : f.WallBounceSound;
	if (sound != 0) S_Sound(e.x, e.y, e.z, CHAN_VOICE, sound, 1, ATTN_IDLE);
}

void EnterState(AActor *a, FState *s)
{
	if (s != NULL) a->SetState(s);
}

LineFacts FactsOf(const line_t *ld, fixed_t hx, fixed_t hy, fixed_t fromX, fixed_t fromY, int64_t z, int64_t height)
{
	LineFacts f;
	f.oneSided = ld->backsector == NULL;
	f.blockEverything = (ld->flags & ML_BLOCKEVERYTHING) != 0;
	f.blocking = (ld->flags & ML_BLOCKING) != 0;
	f.blockProjectiles = (ld->flags & ML_BLOCKPROJECTILE) != 0;
	f.horizon = ld->special == Line_Horizon;
	if (f.oneSided) return f;
	f.open = ComputeOpening(ld->frontsector->floorplane.ZatPoint(hx, hy).Raw(), ld->frontsector->ceilingplane.ZatPoint(hx, hy).Raw(),
		ld->backsector->floorplane.ZatPoint(hx, hy).Raw(), ld->backsector->ceilingplane.ZatPoint(hx, hy).Raw());
	if (ld->frontsector->e->XFloor.ffloors.Size() || ld->backsector->e->XFloor.ffloors.Size())
	{
		g_xfloors.clear();
		g_rovers.clear();
		AddSolidXFloors(ld->frontsector, hx, hy);
		AddSolidXFloors(ld->backsector, hx, hy);
		const XPlanes p = ComputeXFloorPlanes(z, height, f.open.bottom, f.open.top, g_xfloors, true);
		f.open = { p.floorz, p.ceilingz };
	}
	const sector_t *beyond = P_PointOnLineSide(fromX, fromY, ld) == 0 ? ld->backsector : ld->frontsector;
	f.skyBeyond = beyond->GetTexture(sector_t::ceiling) == skyflatnum;
	f.skyCeiling = beyond->ceilingplane.ZatPoint(hx, hy).Raw();
	return f;
}

bool BounceWall(size_t i, const line_t *line)
{
	Effect &e = g_pool[i];
	if (zx::bounce::ComputeBounceSpent(e.bouncecount)) return Run(i, [](AActor *a) { EndStandIn(a); });
	const int side = P_PointOnLineSide(e.x, e.y, line);
	const double turn = zx::bounce::ComputeWallBounceAngle(line->dx.Raw(), line->dy.Raw(), side == 1, e.velx.Raw(), e.vely.Raw());
	if (!(e.BounceFlags & BOUNCE_KeepAngle)) e.angle = zx::bounce::ComputeAngleToBam(turn);
	const double speed = zx::bounce::ComputeWallBounceSpeed(e.velx.Raw(), e.vely.Raw(), zx::mbf21::ComputeWallBounceFactor(!!(e.BounceFlags & BOUNCE_DEH), !!(e.flags & MF_NOGRAVITY), e.cls->defaults->Ext().wallbouncefactor.Raw()));
	const zx::bounce::RawVector vel = zx::bounce::ComputeAlongAngle(speed, turn);
	e.velx = fixed_t::FromRaw(vel.x);
	e.vely = fixed_t::FromRaw(vel.y);
	PlayBounce(e, false);
	if (!(e.BounceFlags & BOUNCE_UseBounceState)) return true;
	return Run(i, [](AActor *a) { EnterState(a, a->FindState(NAME_Bounce, NAME_Wall)); });
}

// [Doruk-Aksoy] Whether line ld crosses box, as P_CreateSecNodeList links an actor into the sectors of each such line.
bool Crosses(const FBoundingBox &box, const line_t *ld)
{
	if (box.Right() <= ld->bbox[BOXLEFT] || box.Left() >= ld->bbox[BOXRIGHT] || box.Top() <= ld->bbox[BOXBOTTOM] || box.Bottom() >= ld->bbox[BOXTOP]) return false;
	return box.BoxOnLineSide(ld) == -1;
}

std::vector<const sector_t *> g_touchedSectors;
std::vector<ScrollTouch> g_touched;

// [Doruk-Aksoy] Sector s in record e's touching list once, as P_AddSecnode adds it, with what AActor::Tick reads of it for the carry.
void AddTouch(const Effect &e, const sector_t *s)
{
	if (std::find(g_touchedSectors.begin(), g_touchedSectors.end(), s) != g_touchedSectors.end()) return;
	g_touchedSectors.push_back(s);
	const FSectorScrollValues &v = level.Scrolls[s - sectors];
	ScrollTouch t;
	t.scrollx = v.ScrollX.Raw();
	t.scrolly = v.ScrollY.Raw();
	t.floorHeight = s->floorplane.ZatPoint(e.x, e.y).Raw();
	if (const sector_t *h = s->GetHeightSec())
	{
		t.heightSec = true;
		t.waterHeight = h->floorplane.ZatPoint(e.x, e.y).Raw();
	}
	g_touched.push_back(t);
}

ScrollCells g_scrollCells;             // [Doruk-Aksoy] where the sectors of g_scrolling lie
std::vector<int> g_scrolling;          // [Doruk-Aksoy] the sectors whose floor scrolls this tic
std::vector<int> g_scrollingNow;

// [Doruk-Aksoy] This tic's scrolling floors, marked again only when others scroll than last tic.
void MarkScrolling()
{
	g_scrollingNow.clear();
	if (level.Scrolls != NULL)
		for (int i = 0; i < numsectors; i++)
			if (level.Scrolls[i].ScrollX != 0 || level.Scrolls[i].ScrollY != 0) g_scrollingNow.push_back(i);
	if (g_scrollingNow == g_scrolling) return;
	g_scrolling.swap(g_scrollingNow);
	const int64_t block = int64_t(MAPBLOCKUNITS) << 16;
	g_scrollCells.Reset(ScrollBox{ bmaporgx.Raw(), bmaporgy.Raw(), bmaporgx.Raw() + block * bmapwidth, bmaporgy.Raw() + block * bmapheight });
	for (int i : g_scrolling)
		for (int k = 0; k < sectors[i].linecount; k++)
		{
			const fixed_t *box = sectors[i].lines[k]->bbox;
			g_scrollCells.Mark(ScrollBox{ box[BOXLEFT].Raw(), box[BOXBOTTOM].Raw(), box[BOXRIGHT].Raw(), box[BOXTOP].Raw() });
		}
}

// [Doruk-Aksoy] AActor::Tick's carry for record e, over the sectors P_CreateSecNodeList would link its actor into.
Scroll CarriedScroll(const Effect &e, bool strict)
{
	if (level.Scrolls == NULL || !e.cls->joins || (e.flags & (MF_NOCLIP | MF_NOSECTOR))) return Scroll{ 0, 0 };
	if (g_scrolling.empty()) return Scroll{ 0, 0 };
	const fixed_t radius = e.cls->defaults->radius;
	const FSectorScrollValues &own = level.Scrolls[e.Sector - sectors];
	if (own.ScrollX == 0 && own.ScrollY == 0
		&& !g_scrollCells.ComputeNear(ScrollBox{ (e.x - radius).Raw(), (e.y - radius).Raw(), (e.x + radius).Raw(), (e.y + radius).Raw() })) return Scroll{ 0, 0 };
	g_touchedSectors.clear();
	g_touched.clear();
	if (ComputeLinesCanStraddle(radius.Raw()))
	{
		FBoundingBox box(e.x, e.y, radius);
		FBlockLinesIterator it(box);
		while (line_t *ld = it.Next())
		{
			if (!Crosses(box, ld)) continue;
			AddTouch(e, ld->frontsector);
			if (ld->backsector) AddTouch(e, ld->backsector);
		}
	}
	AddTouch(e, e.Sector);
	return ComputeTouchedScroll(g_touched, e.z.Raw(), !!(e.flags & MF_NOGRAVITY), strict,
		zx::compatrules::ComputeAveragesScrollers(strict, false, (i_compatflags & COMPATF_BOOMSCROLL) != 0));
}

// [Doruk-Aksoy] P_XYMovement's line checks for one point moving by (dx, dy): false when the effect ended.
bool MoveXY(size_t i, fixed_t dx, fixed_t dy)
{
	Effect &e = g_pool[i];
	const AActor *d = e.cls->defaults;
	Mover m;
	m.missile = !!(e.flags & MF_MISSILE);
	m.skyExplode = !!(d->flags3 & MF3_SKYEXPLODE);
	m.onFloor = e.z <= e.floorz;
	m.z = e.z.Raw();
	m.height = d->height.Raw();
	m.maxStep = d->MaxStepHeight.Raw();
	subsector_t *end = R_PointInSubsector(e.x + dx, e.y + dy);
	if (ComputeSkipsLineTrace(end == e.subsector, end == e.subsector && FrontOfEverySeg(*end, e.x + dx, e.y + dy), po_NumPolyobjs > 0))
	{
		e.x += dx;
		e.y += dy;
		Relocate(e, end);
		return true;
	}
	LineHit hit = LineHit::Pass;
	const line_t *hitLine = NULL;
	fixed_t hitFrac = 0;
	{
		FPathTraverse it(e.x, e.y, e.x + dx, e.y + dy, PT_ADDLINES);
		while (intercept_t *in = it.Next())
		{
			if (!in->isaline) continue;
			const fixed_t hx = e.x + FixedMul(dx, in->frac), hy = e.y + FixedMul(dy, in->frac);
			hit = ComputeLineHit(FactsOf(in->d.line, hx, hy, e.x, e.y, m.z, m.height), m);
			if (hit == LineHit::Pass) continue;
			hitLine = in->d.line;
			hitFrac = in->frac;
			break;
		}
	}
	if (hit == LineHit::Pass)
	{
		e.x += dx;
		e.y += dy;
		Relocate(e, end);
		return true;
	}
	if (hit == LineHit::Sky)
	{
		Kill(i);
		return false;
	}
	if (e.BounceFlags & BOUNCE_Walls) return BounceWall(i, hitLine);
	if (!m.missile)
	{
		e.velx = e.vely = 0;
		return true;
	}
	const fixed_t frac = fixed_t::FromRaw(ComputeBackedFrac(hitFrac.Raw(), P_AproxDistance(dx, dy).Raw()));
	e.x += FixedMul(dx, frac);
	e.y += FixedMul(dy, frac);
	Relocate(e);
	line_t *struck = const_cast<line_t *>(hitLine);
	return Run(i, [struck](AActor *a) { EndStandIn(a, struck); });
}

bool BouncePlane(size_t i, bool floor, fixed_t gravity)
{
	Effect &e = g_pool[i];
	AActor *d = e.cls->defaults;
	if (zx::bounce::ComputeBounceSpent(e.bouncecount)) return Run(i, [](AActor *a) { EndStandIn(a); });
	const secplane_t &plane = floor ? e.Sector->floorplane : e.Sector->ceilingplane;
	const bool heretic = (e.BounceFlags & BOUNCE_HereticType) != 0, mbf = (e.BounceFlags & BOUNCE_MBF) != 0;
	const fixed_t factor = (heretic || mbf) ? fixed_t(FRACUNIT) : e.cls->defaults->Ext().bouncefactor;
	const Vel3 v = ComputePlaneBounce(Vel3{ e.velx.Raw(), e.vely.Raw(), e.velz.Raw() }, plane.a.Raw(), plane.b.Raw(), plane.c.Raw(), factor.Raw());
	e.velx = fixed_t::FromRaw(v.x);
	e.vely = fixed_t::FromRaw(v.y);
	e.velz = fixed_t::FromRaw(v.z);
	if (mbf) e.velz = FixedMul(e.velz, fixed_t::FromRaw(zx::mbf21::ComputeMbfBounceFactor(!!(e.BounceFlags & BOUNCE_DEH), !!(e.flags & MF_NOGRAVITY), !!(e.flags & MF_FLOAT),
		!!(e.flags & MF_DROPOFF), e.cls->defaults->Ext().bouncefactor.Raw())));
	if (!(e.BounceFlags & BOUNCE_KeepAngle)) e.angle = R_PointToAngle2(0, 0, e.velx, e.vely);
	if (heretic)
	{
		return Run(i, [](AActor *a) {
			a->flags |= MF_INBOUNCE;
			a->SetState(a->FindState(NAME_Death));
			a->flags &= ~MF_INBOUNCE;
		});
	}
	PlayBounce(e, true);
	if (mbf)
	{
		if (abs(e.velz) < (fixed_t)(d->Mass * gravity / 64)) e.velz = 0;
	}
	else e.BounceFlags = ComputeAutoOff(e.BounceFlags, floor, !!(e.flags & MF_NOGRAVITY), e.velz.Raw());
	if (!(e.BounceFlags & BOUNCE_UseBounceState)) return true;
	return Run(i, [floor](AActor *a) {
		FName names[2] = { NAME_Bounce, floor ? NAME_Floor : NAME_Ceiling };
		EnterState(a, a->FindState(2, names));
	});
}

// [Doruk-Aksoy] P_ZMovement for one point: false when the effect ended.
bool MoveZ(size_t i, fixed_t oldFloorz)
{
	Effect &e = g_pool[i];
	const AActor *d = e.cls->defaults;
	const bool noGravity = !!(e.flags & MF_NOGRAVITY);
	const fixed_t gravity = noGravity ? fixed_t(0) : fixed_t(level.gravity * e.Sector->gravity * FIXED2FLOAT(e.gravity) * 81.92);
	ZState s = { e.z.Raw(), e.velz.Raw() };
	const PlaneHit hit = ComputeZMove(s, gravity.Raw(), noGravity, e.floorz.Raw(), e.ceilingz.Raw(), d->height.Raw(), oldFloorz.Raw());
	e.z = fixed_t::FromRaw(s.z);
	e.velz = fixed_t::FromRaw(s.velz);
	if (hit == PlaneHit::None) return true;
	const bool floor = hit == PlaneHit::Floor;
	if (!(e.flags & MF_MISSILE))
	{
		e.z = floor ? e.floorz : e.ceilingz - d->height;
		if (floor ? e.velz < 0 : e.velz > 0) e.velz = 0;
		return true;
	}
	if ((floor ? e.floorpic : e.ceilingpic) == skyflatnum && !(d->flags3 & MF3_SKYEXPLODE))
	{
		Kill(i);
		return false;
	}
	e.z = floor ? e.floorz : e.ceilingz - d->height;
	if (e.BounceFlags & (floor ? BOUNCE_Floors : BOUNCE_Ceilings)) return BouncePlane(i, floor, gravity);
	if (floor && (d->flags3 & MF3_NOEXPLODEFLOOR))
	{
		e.velz = 0;
		return true;
	}
	if (floor && (d->flags3 & MF3_FLOORHUGGER)) return true;
	return Run(i, [](AActor *a) { EndStandIn(a); });
}

// [Doruk-Aksoy] The movers of AActor::Tick for one point, crash told whether Tick would call Crash after: false when the effect ended.
bool Move(size_t i, bool &crash)
{
	Effect &e = g_pool[i];
	const AActor *d = e.cls->defaults;
	crash = false;
	if (d->flags5 & MF5_NOINTERACTION)
	{
		e.x += e.velx;
		e.y += e.vely;
		e.z += e.velz;
		Relocate(e);
		return true;
	}
	const fixed_t oldFloorz = e.floorz;
	fixed_t dx = e.velx, dy = e.vely;
	const bool strict = (i_compatflags2 & COMPATF2_BOOMSCROLLSTRICT) != 0;
	const Scroll scroll = CarriedScroll(e, strict);
	if (scroll.x != 0 || scroll.y != 0)
	{
		const fixed_t sx = fixed_t::FromRaw(scroll.x), sy = fixed_t::FromRaw(scroll.y);
		const zx::compatrules::ScrollCarry carry = zx::compatrules::ComputeScrollCarry(e.velx.Raw(), e.vely.Raw(), dx.Raw(), dy.Raw(), scroll.x, scroll.y,
			FixedMul(sx, CARRYFACTOR).Raw(), FixedMul(sy, CARRYFACTOR).Raw(), kCarryStopSpeed, fixed_t(MAXMOVE).Raw(), strict);
		e.velx = fixed_t::FromRaw(carry.velx);
		e.vely = fixed_t::FromRaw(carry.vely);
		dx = fixed_t::FromRaw(carry.movex);
		dy = fixed_t::FromRaw(carry.movey);
	}
	if ((dx != 0 || dy != 0) && !MoveXY(i, dx, dy)) return false;
	Effect &moved = g_pool[i];
	if (!(moved.flags & MF_MISSILE) && moved.z <= moved.floorz && (moved.velx != 0 || moved.vely != 0))
	{
		int64_t vx = moved.velx.Raw(), vy = moved.vely.Raw();
		ComputeGroundFriction(vx, vy, moved.Sector->friction.Raw());
		moved.velx = fixed_t::FromRaw(vx);
		moved.vely = fixed_t::FromRaw(vy);
	}
	const bool zMoves = moved.velz != 0 || moved.z != moved.floorz, missile = !!(moved.flags & MF_MISSILE);
	if (!MoveZ(i, oldFloorz)) return false;
	crash = ComputeCrashCalled(zMoves, missile, g_pool[i].z <= g_pool[i].floorz);
	return true;
}

void RunNoDelay(AActor *a)
{
	if (zacompatflags & ZACOMPATF_FUA_OLD_NODELAY)
	{
		const int starttics = a->tics;
		if (a->SetState(a->state)) a->tics = zx::compat::ComputeOldNoDelayTics(starttics, a->tics);
	}
	else a->state->CallAction(a, a);
}

// [Doruk-Aksoy] AActor::Tick for one record: its interpolation start, the freeze, its movers and a landed corpse's crash, a NoDelay spawn state, then its state's tics.
void TickOne(size_t i, bool frozen)
{
	Effect &e = g_pool[i];
	e.PrevX = e.x;
	e.PrevY = e.y;
	e.PrevZ = e.z;
	e.PrevAngle = e.angle;
	e.PrevRoll = e.roll;
	if (frozen && !(e.cls->defaults->flags5 & MF5_NOTIMEFREEZE)) return;
	bool crash;
	if (!Move(i, crash)) return;
	const Effect &moved = g_pool[i];
	if (crash && ComputeCrashes(!!(moved.flags6 & MF6_DONTCORPSE), !!(moved.flags & MF_CORPSE), !!(moved.flags6 & MF6_KILLED), !!(moved.flags3 & MF3_CRASHED), !!(moved.flags & MF_ICECORPSE))
		&& !Run(i, [](AActor *a) { a->Crash(); })) return;
	const Effect &landed = g_pool[i];
	const sector_t *s = landed.Sector;
	if (ComputeUpdatesWater(!!(landed.cls->defaults->flags5 & MF5_NOINTERACTION), !!(s->MoreFlags & SECF_UNDERWATER), s->GetHeightSec() != NULL,
			s->e->XFloor.ffloors.Size() != 0, landed.waterlevel, landed.boomwaterlevel)
		&& !Run(i, [](AActor *a) { a->UpdateWaterLevel(a->z); })) return;
	if (g_pool[i].noDelay)
	{
		g_pool[i].noDelay = false;
		if (g_pool[i].state->GetNoDelay() && !Run(i, RunNoDelay)) return;
	}
	Effect &after = g_pool[i];
	if (after.tics != -1 && --after.tics <= 0) Run(i, [](AActor *a) { a->SetState(a->state->GetNextState()); });
}

// [Doruk-Aksoy] Whether record e touches sector s, as P_CreateSecNodeList links an actor into its own sector and each side of a line crossing its box.
bool Touches(const Effect &e, const sector_t *s)
{
	if (e.Sector == s) return true;
	const fixed_t radius = e.cls->defaults->radius;
	if (!ComputeLinesCanStraddle(radius.Raw())) return false;
	FBoundingBox box(e.x, e.y, radius);
	for (int k = 0; k < s->linecount; k++)
	{
		if (Crosses(box, s->lines[k])) return true;
	}
	return false;
}

// [Doruk-Aksoy] One PIT_ move of record i by the sector mover moved: its planes found again, as P_AdjustFloorCeil does, its height moved, and P_DoCrunch's grind; false when it ended.
bool Ride(size_t i, PlaneMove move, int moveAmount, const sector_t *mover)
{
	Effect &e = g_pool[i];
	const AActor *d = e.cls->defaults;
	RiderFacts f;
	f.z = e.z.Raw();
	f.velz = e.velz.Raw();
	f.height = d->height.Raw();
	f.oldFloorz = e.floorz.Raw();
	SetPlanes(e);
	f.floorz = e.floorz.Raw();
	f.ceilingz = e.ceilingz.Raw();
	f.moveAmount = moveAmount;
	f.noGravity = !!(e.flags & MF_NOGRAVITY);
	f.moveWithSector = !!(d->flags5 & MF5_MOVEWITHSECTOR);
	f.noLiftDrop = !!(e.flags & MF_NOLIFTDROP);
	f.relativeToFloor = !!(e.flags6 & MF6_RELATIVETOFLOOR);
	f.actLikeBridge = !!(d->flags4 & MF4_ACTLIKEBRIDGE);
	f.sectorFloorDrop = !!(mover->Flags & SECF_FLOORDROP);
	const RiderMove r = ComputeRide(move, f);
	e.z = fixed_t::FromRaw(r.z);
	return !r.crunch || Run(i, [](AActor *a) { a->Grind(true); });
}

// [Doruk-Aksoy] The moves of P_ChangeSector's walk over sector s's things, for each record that rides and touches s.
void RideAll(const sector_t *s, SectorMoves moves, int moveAmount, const sector_t *mover)
{
	if (moves.first == PlaneMove::None) return;
	for (size_t i = 0; i < g_pool.size(); i++)
	{
		if (g_pool[i].dead || !g_pool[i].cls->rides || !Touches(g_pool[i], s)) continue;
		if (Ride(i, moves.first, moveAmount, mover) && moves.second != PlaneMove::None) Ride(i, moves.second, moveAmount, mover);
	}
}

void Compact()
{
	if (!g_scripts.empty())
	{
		std::vector<bool> dead(g_pool.size());
		for (size_t i = 0; i < g_pool.size(); i++) dead[i] = g_pool[i].dead;
		const std::vector<long> moved = ComputeCompactedIndexes(dead);
		size_t queued = 0;
		for (QueuedScript &q : g_scripts)
			if (moved[q.record] >= 0) { q.record = size_t(moved[q.record]); g_scripts[queued++] = q; }
		g_scripts.resize(queued);
	}
	size_t kept = 0;
	std::vector<uint8_t> user;
	for (size_t i = 0; i < g_pool.size(); i++)
	{
		if (g_pool[i].dead) continue;
		Effect &e = g_pool[kept++] = g_pool[i];
		if (g_userBytes.empty()) continue;
		const size_t at = user.size();
		user.insert(user.end(), g_userBytes.begin() + e.userAt, g_userBytes.begin() + e.userAt + e.cls->user.size);
		e.userAt = at;
	}
	g_pool.resize(kept);
	g_userBytes.swap(user);
	for (EffectClass &c : g_classes) c.oldest = 0;
}

} // namespace

RunScope::RunScope(bool effect) : open(effect && g_drawStream == NULL)
{
	if (open) g_drawStream = &pr_effects;
}

RunScope::~RunScope()
{
	if (open) g_drawStream = NULL;
}

bool DrawsApart(AActor *actor)
{
	JudgeLevelOnce();
	const EffectClass &c = ClassOf(actor->GetClass());
	return ComputeDrawsApart(c.eligible, Kept(actor, c));
}

bool TryAdopt(DThinker *thinker)
{
	if (!thinker->IsKindOf(RUNTIME_CLASS(AActor))) return false;
	AActor *a = static_cast<AActor *>(thinker);
	if (!(a->fua_flags & FUAF_EFFECT) || !CanAdopt(a)) return false;
	Adopt(a);
	return true;
}

void Tick()
{
	if (g_pool.empty()) return;
	ZX_ZONE("sim/fxpool");   // [Doruk-Aksoy] every record's tic, in features/telemetry (sim/effects is the particles')
	const RunScope scope(true);
	g_ticking = true;
	const bool frozen = (level.flags2 & LEVEL2_FROZEN) != 0;
	MarkScrolling();
	std::vector<QueuedScript> due;
	due.swap(g_scripts);
	// [Doruk-Aksoy] By index, since a record an action spawns joins the end and ticks this same pass.
	size_t i = 0;
	const auto tickNew = [&i, frozen]() {
		for (; i < g_pool.size(); i++)
		{
			if (!g_pool[i].dead) TickOne(i, frozen);
			g_pool[i].fresh = false;
		}
	};
	tickNew();
	// [Doruk-Aksoy] Then last tic's first-tic scripts, at the scripts' turn after the actors, and what they spawned.
	for (const QueuedScript &q : due)
		if (!g_pool[q.record].dead) Run(q.record, [&q](AActor *a) { P_StartScript(a, NULL, q.script, NULL, q.args, q.argcount, q.flags | ACS_WANTRESULT); });
	tickNew();
	g_ticking = false;
	if (ComputeCompactDue(g_pool.size(), size_t(g_live))) Compact();
	if (ComputeHalfEmpty(g_live, kMaxEffects))
		for (EffectClass &c : g_classes) c.usual = c.live;
	ZX_COUNT("sim/fxpool_live", "records", g_live);
}

namespace {

// [Doruk-Aksoy] Every record and stand-in gone.
void Drop()
{
	g_pool.clear();
	g_userBytes.clear();
	g_scripts.clear();
	g_live = 0;
	g_riders = 0;
	g_scrolling.clear();
	g_spawned.clear();
	g_standIn = NULL;
	for (EffectClass &c : g_classes)
	{
		c.lookTaken = false;
		c.live = 0;
		c.usual = 0;
		c.oldest = 0;
		if (c.standIn == NULL) continue;
		AActor *standIn = c.standIn;
		c.standIn = NULL;
		standIn->Destroy();
	}
}

} // namespace

void GeometryChanged()
{
	for (Effect &e : g_pool)
		if (!e.dead) Relocate(e);
}

void Clear()
{
	JudgeAllOnce();
	Drop();
	g_judgedLevel = false;
}

void Forget()
{
	Drop();
	g_classes.clear();
	g_judgedAll = false;
	g_judgedLevel = false;
	g_specialOwners.Clear();
	g_specialOwnersBuilt = false;
}

bool DestroyStandIn(AActor *actor)
{
	if (actor == NULL || actor != g_standIn) return false;
	actor->ObjectFlags |= OF_EuthanizeMe;
	return true;
}

bool StandInToken(const AActor *self, const PClass *type, int *&slot)
{
	slot = NULL;
	if (self == NULL || self != g_standIn) return false;
	Effect &e = g_pool[g_running];
	for (size_t k = 0; k < e.cls->tokens.size() && k < kEffectTokens; k++)
		if (e.cls->tokens[k] == type) slot = &e.tokens[k];
	return true;
}

void SectorMoved(sector_t *sector, int floorOrCeil, int amount, int moveAmount)
{
	if (g_riders == 0) return;
	for (unsigned k = 0; k < sector->e->XFloor.attached.Size(); k++)
	{
		const sector_t *holder = sector->e->XFloor.attached[k];
		if (holder->heightsec != sector) RideAll(holder, ComputeSectorMoves(floorOrCeil, amount, true), moveAmount, sector);
	}
	RideAll(sector, ComputeSectorMoves(floorOrCeil, amount, false), moveAmount, sector);
}

bool DeferScript(int script, const int *args, int argcount, int flags)
{
	if (g_standIn == NULL || !ComputeDefersScript((flags & ACS_WANTRESULT) != 0, argcount, g_pool[g_running].fresh)) return false;
	QueuedScript q = { g_running, script, flags, argcount, {} };
	for (int k = 0; k < argcount; k++) q.args[k] = args[k];
	g_scripts.push_back(q);
	return true;
}

bool IsStandIn(const AActor *actor)
{
	return actor != NULL && actor == g_standIn;
}

void EndStandIn(AActor *a, line_t *line)
{
	zx::decals::MarkMissile(a, line, NULL, a->velx, a->vely, a->velz);
	a->velx = a->vely = a->velz = 0;
	const FSoundID death = a->Ext().DeathSound;
	if (death != 0) S_Sound(a->x, a->y, a->z, CHAN_VOICE, death, 1, (a->flags3 & MF3_FULLVOLDEATH) ? ATTN_NONE : ATTN_NORM);
	if (!a->SetState(a->FindState(NAME_Death))) return;
	if (a->ObjectFlags & OF_EuthanizeMe) return;
	if (a->flags4 & MF4_RANDOMIZE)
	{
		a->tics -= (pr_effects() & 3) * TICRATE / 35;
		if (a->tics < 1) a->tics = 1;
	}
	a->flags &= ~MF_MISSILE;
}

void NoteSpawned(AActor *actor)
{
	if (g_standIn != NULL) g_spawned.push_back(actor);
}

namespace {

// [Doruk-Aksoy] The records the render copy draws, and record i's actor record, installed as its extra source.
int Count()
{
	return (int)g_pool.size();
}

bool Take(int i, zx::gamecopy::ActorRecord &out)
{
	Effect &e = g_pool[i];
	if (e.dead || !!(e.flags & MF_NOSECTOR)) return false;
	EffectClass &c = *e.cls;
	if (!c.lookTaken)
	{
		zx::gamecopy::TakeActor(*c.standIn, c.look);
		c.lookTaken = true;
	}
	if (e.serial == zx::gamecopy::kNoId) e.serial = zx::gamecopy::NextSerial();
	out = c.look;
#define ZX_EFFECT_DRAW(m) out.m = e.m;
	ZX_EFFECT_DRAWN(ZX_EFFECT_DRAW)
#undef ZX_EFFECT_DRAW
	out.id = e.serial;
	out.nextInSector = -1;
	out.shownSprite = e.sprite;
	out.shownScaleX = e.scaleX;
	out.shownScaleY = e.scaleY;
	out.prevPitch = e.pitch;
	out.prevScaleX = e.scaleX;
	out.prevScaleY = e.scaleY;
	out.prevAlpha = e.alpha;
	return true;
}

const bool g_drawnInstalled = (zx::gamecopy::SetExtraActorSource(&Count, &Take), true);

}

}} // namespace zx::effects

namespace {

// [Doruk-Aksoy] One effect's row for `fua_dev_effects list`: its class, record or actor, position and shown frame.
void PrintRow(const PClass *type, const char *kind, fixed_t x, fixed_t y, fixed_t z, int sprite, int frame)
{
	Printf("fxrow %s %s %.1f %.1f %.1f %s%c\n", type->TypeName.GetChars(), kind, FIXED2DBL(x), FIXED2DBL(y), FIXED2DBL(z),
		(unsigned)sprite < sprites.Size() ? sprites[sprite].name : "????", 'A' + frame);
}

}

// [Doruk-Aksoy] The pool's size and each FUA_EFFECT class's verdict, and with `list` each live effect's row, pool records and FUA_EFFECT actors alike.
DIAG_ONLY_CCMD(fua_dev_effects)
{
	using namespace zx::effects;
	JudgeLevelOnce();
	Printf("effects: %d live, %d peak, %u adopted, %u evicted, %s\n", g_live, g_peak, g_adopted, g_evicted, fua_effects ? "on" : "off");
	for (const EffectClass &c : g_classes)
		Printf("  %s: %s, %u adopted, %d live\n", c.type->TypeName.GetChars(), c.eligible ? "effect" : "actor", c.adopted, c.live);
	if (argv.argc() < 2 || stricmp(argv[1], "list") != 0) return;
	for (const Effect &e : g_pool)
		if (!e.dead) PrintRow(e.cls->type, "record", e.x, e.y, e.z, e.sprite, e.frame);
	TThinkerIterator<AActor> it;
	for (AActor *a; (a = it.Next()) != NULL;)
		if (a->fua_flags & FUAF_EFFECT) PrintRow(a->GetClass(), "actor", a->x, a->y, a->z, a->sprite, a->frame);
}
