// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] FUA_EFFECT's pool: adoption at an effect's first tick, each record's tic, its stand-in actor, and its render record (see README.md).
#include "features/effects/effects.h"

#include "actor.h"
#include "c_cvars.h"
#include "c_dispatch.h"
#include "doomstat.h"
#include "dthinker.h"
#include "g_level.h"
#include "info.h"
#include "m_random.h"
#include "p_local.h"
#include "p_lnspec.h"
#include "r_sky.h"
#include "r_state.h"
#include "r_utility.h"
#include "s_sound.h"
#include "templates.h"
#include "v_text.h"
#include "thingdef/thingdef.h"
#include "thingdef/thingdef_exp.h"
#include "features/bounce/computation/bounce_compute.h"
#include "features/compat-oldnodelay/computation/oldnodelay_compute.h"
#include "features/decals/decals.h"
#include "features/gamecopy/actors.h"
#include "features/gamecopy/computation/serial_compute.h"
#include "features/mbf21/dehflags.h"
#include "features/net-session/netrole.h"
#include "features/telemetry/telemetry.h"

#include <cstddef>
#include <cstdint>
#include <deque>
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

thread_local FRandom *g_drawStream = NULL;

namespace {

// [Doruk-Aksoy] The stream effects draw from, a client stream so never saved, summed or sent.
FCRandom pr_effects("FuaEffects");

// [Doruk-Aksoy] Past this many records the oldest goes for each new one, as particles are recycled.
const int kMaxEffects = 16384;

// [Doruk-Aksoy] A class's verdict, its stand-in actor while a level runs, and the render record its effects start from.
struct EffectClass
{
	const PClass *type = NULL;
	AActor *defaults = NULL;
	bool eligible = false;
	size_t index = 0;
	std::vector<const PClass *> spawns;   // [Doruk-Aksoy] the FUA_EFFECT classes its states spawn
	AActor *standIn = NULL;
	zx::gamecopy::ActorRecord look;
	bool lookTaken = false;
	unsigned adopted = 0;
};

// [Doruk-Aksoy] Each class's, reached through its FActorInfo, kept here so a restart's new FActorInfo starts unjudged.
std::deque<EffectClass> g_classes;

// [Doruk-Aksoy] The actor members a record keeps, which its stand-in is loaded with to run an action and read back from after.
#define ZX_EFFECT_FIELDS(F) \
	F(x) F(y) F(z) F(PrevX) F(PrevY) F(PrevZ) F(velx) F(vely) F(velz) F(floorz) F(ceilingz) \
	F(alpha) F(scaleX) F(scaleY) F(angle) F(PrevAngle) F(pitch) F(roll) F(PrevRoll) \
	F(RenderStyle) F(flags) F(renderflags) F(Translation) F(tics) F(reactiontime) \
	F(bouncecount) F(BounceFlags) F(sprite) F(frame) F(state) F(Sector) F(subsector) F(floorpic) F(ceilingpic)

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
	unsigned serial;   // [Doruk-Aksoy] its render id, given at its first take
	bool noDelay;      // [Doruk-Aksoy] its first tic still owes a NoDelay spawn state its action
	bool dead;
};

std::vector<Effect> g_pool;
int g_live = 0;
size_t g_oldest = 0;          // [Doruk-Aksoy] no live record before this index
AActor *g_standIn = NULL;     // [Doruk-Aksoy] the stand-in running a record's action now
std::vector<AActor *> g_spawned;   // [Doruk-Aksoy] what that action spawned
bool g_ticking = false;
bool g_judgedAll = false;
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

void JudgeState(const FState &s, ClassFacts &facts, FString &detail, std::vector<const PClass *> &spawns)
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
	if (kind != ActionKind::Spawner) return;
	FxExpression *x = StateParams.Get(s.ParameterIndex - 1);
	const PClass *spawned = (x != NULL && x->isConstant()) ? x->EvalExpression(NULL).GetClass() : NULL;
	if (spawned == NULL || !(GetDefaultByType(spawned)->fua_flags & FUAF_EFFECT)) facts.spawnsActor = true;
	else spawns.push_back(spawned);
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
		for (int i = 0; i < info->NumOwnedStates; i++) JudgeState(info->OwnedStates[i], facts, detail, c.spawns);
		if (OwnsSpecialCall(p)) facts.callsSpecial = true;
	}
	facts.particleTrail = c.defaults->effects != 0;
	const Refusal refusal = ComputeVerdict(facts);
	c.eligible = refusal == Refusal::None;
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
		g_classes[i].eligible = false;
		Printf(TEXTCOLOR_ORANGE "FUA_EFFECT %s stays an actor: %s.\n", g_classes[i].type->TypeName.GetChars(), ComputeRefusalText(Refusal::SpawnsRefused));
	}
}

AActor *StandInFor(EffectClass &c)
{
	if (c.standIn == NULL)
	{
		AActor *a = static_cast<AActor *>(const_cast<PClass *>(c.type)->CreateNew());
		a->Park();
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
}

void Store(const AActor *a, Effect &e)
{
#define ZX_EFFECT_STORE(m) e.m = a->m;
	ZX_EFFECT_FIELDS(ZX_EFFECT_STORE)
#undef ZX_EFFECT_STORE
}

bool Named(AActor *a)
{
	return a->tid != 0 || a->master != NULL || a->tracer != NULL;
}

bool CanAdopt(AActor *a)
{
	if (a->state == NULL) return false;
	return ComputeAdoptable(fua_effects, zx::net::IsServer(), ClassOf(a->GetClass()).eligible, Named(a));
}

void Evict()
{
	for (int n = ComputeEvictions(g_live, kMaxEffects); n > 0 && g_oldest < g_pool.size(); g_oldest++)
	{
		if (g_pool[g_oldest].dead) continue;
		g_pool[g_oldest].dead = true;
		g_live--;
		g_evicted++;
		n--;
	}
}

// [Doruk-Aksoy] The actor's record joins the pool's end, and the actor goes.
void Adopt(AActor *a)
{
	Evict();
	EffectClass &c = ClassOf(a->GetClass());
	// [Doruk-Aksoy] Its stand-in made here on the game thread, never in the render copy's fill.
	StandInFor(c);
	Effect e;
	e.cls = &c;
#define ZX_EFFECT_TAKE(m) e.m = a->m;
	ZX_EFFECT_FIELDS(ZX_EFFECT_TAKE)
#undef ZX_EFFECT_TAKE
	e.serial = zx::gamecopy::kNoId;
	e.noDelay = (a->flags7 & MF7_HANDLENODELAY) != 0;
	e.dead = false;
	g_pool.push_back(e);
	g_live++;
	if (g_live > g_peak) g_peak = g_live;
	c.adopted++;
	g_adopted++;
	a->Destroy();
}

void Kill(size_t i)
{
	if (g_pool[i].dead) return;
	g_pool[i].dead = true;
	g_live--;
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

void Relocate(Effect &e)
{
	e.subsector = R_PointInSubsector(e.x, e.y);
	e.Sector = e.subsector->sector;
	e.floorz = e.Sector->floorplane.ZatPoint(e.x, e.y);
	e.ceilingz = e.Sector->ceilingplane.ZatPoint(e.x, e.y);
	e.floorpic = e.Sector->GetTexture(sector_t::floor);
	e.ceilingpic = e.Sector->GetTexture(sector_t::ceiling);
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

LineFacts FactsOf(const line_t *ld, fixed_t hx, fixed_t hy, fixed_t fromX, fixed_t fromY)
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

// [Doruk-Aksoy] P_XYMovement's line checks for one point: false when the effect ended.
bool MoveXY(size_t i)
{
	Effect &e = g_pool[i];
	const AActor *d = e.cls->defaults;
	const fixed_t dx = e.velx, dy = e.vely;
	Mover m;
	m.missile = !!(e.flags & MF_MISSILE);
	m.skyExplode = !!(d->flags3 & MF3_SKYEXPLODE);
	m.onFloor = e.z <= e.floorz;
	m.z = e.z.Raw();
	m.height = d->height.Raw();
	m.maxStep = d->MaxStepHeight.Raw();
	LineHit hit = LineHit::Pass;
	const line_t *hitLine = NULL;
	fixed_t hitFrac = 0;
	{
		FPathTraverse it(e.x, e.y, e.x + dx, e.y + dy, PT_ADDLINES);
		while (intercept_t *in = it.Next())
		{
			if (!in->isaline) continue;
			const fixed_t hx = e.x + FixedMul(dx, in->frac), hy = e.y + FixedMul(dy, in->frac);
			hit = ComputeLineHit(FactsOf(in->d.line, hx, hy, e.x, e.y), m);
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
		Relocate(e);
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
	const fixed_t gravity = noGravity ? fixed_t(0) : fixed_t(level.gravity * e.Sector->gravity * FIXED2FLOAT(d->gravity) * 81.92);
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
	if (e.Sector->GetTexture(floor ? sector_t::floor : sector_t::ceiling) == skyflatnum && !(d->flags3 & MF3_SKYEXPLODE))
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

// [Doruk-Aksoy] The movers of AActor::Tick for one point: false when the effect ended.
bool Move(size_t i)
{
	Effect &e = g_pool[i];
	const AActor *d = e.cls->defaults;
	if (d->flags5 & MF5_NOINTERACTION)
	{
		e.x += e.velx;
		e.y += e.vely;
		e.z += e.velz;
		Relocate(e);
		return true;
	}
	const fixed_t oldFloorz = e.floorz;
	if ((e.velx != 0 || e.vely != 0) && !MoveXY(i)) return false;
	Effect &moved = g_pool[i];
	if (!(moved.flags & MF_MISSILE) && moved.z <= moved.floorz && (moved.velx != 0 || moved.vely != 0))
	{
		int64_t vx = moved.velx.Raw(), vy = moved.vely.Raw();
		ComputeGroundFriction(vx, vy, moved.Sector->friction.Raw());
		moved.velx = fixed_t::FromRaw(vx);
		moved.vely = fixed_t::FromRaw(vy);
	}
	return MoveZ(i, oldFloorz);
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

// [Doruk-Aksoy] AActor::Tick for one record: its interpolation start, the freeze, its movers, a NoDelay spawn state, then its state's tics.
void TickOne(size_t i, bool frozen)
{
	Effect &e = g_pool[i];
	e.PrevX = e.x;
	e.PrevY = e.y;
	e.PrevZ = e.z;
	e.PrevAngle = e.angle;
	e.PrevRoll = e.roll;
	if (frozen && !(e.cls->defaults->flags5 & MF5_NOTIMEFREEZE)) return;
	if (!Move(i)) return;
	if (g_pool[i].noDelay)
	{
		g_pool[i].noDelay = false;
		if (g_pool[i].state->GetNoDelay() && !Run(i, RunNoDelay)) return;
	}
	Effect &after = g_pool[i];
	if (after.tics != -1 && --after.tics <= 0) Run(i, [](AActor *a) { a->SetState(a->state->GetNextState()); });
}

void Compact()
{
	size_t kept = 0;
	for (size_t i = 0; i < g_pool.size(); i++)
		if (!g_pool[i].dead) g_pool[kept++] = g_pool[i];
	g_pool.resize(kept);
	g_oldest = 0;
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
	return ComputeDrawsApart(ClassOf(actor->GetClass()).eligible, Named(actor));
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
	// [Doruk-Aksoy] By index, since a record an action spawns joins the end and ticks this same pass.
	for (size_t i = 0; i < g_pool.size(); i++)
		if (!g_pool[i].dead) TickOne(i, frozen);
	g_ticking = false;
	Compact();
	ZX_COUNT("sim/fxpool_live", "records", g_live);
}

namespace {

// [Doruk-Aksoy] Every record and stand-in gone.
void Drop()
{
	g_pool.clear();
	g_live = 0;
	g_oldest = 0;
	g_spawned.clear();
	g_standIn = NULL;
	for (EffectClass &c : g_classes)
	{
		c.lookTaken = false;
		if (c.standIn == NULL) continue;
		AActor *standIn = c.standIn;
		c.standIn = NULL;
		standIn->Destroy();
	}
}

} // namespace

void Clear()
{
	JudgeAllOnce();
	Drop();
}

void Forget()
{
	Drop();
	g_classes.clear();
	g_judgedAll = false;
	g_specialOwners.Clear();
	g_specialOwnersBuilt = false;
}

bool DestroyStandIn(AActor *actor)
{
	if (actor == NULL || actor != g_standIn) return false;
	actor->ObjectFlags |= OF_EuthanizeMe;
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
	Printf("effects: %d live, %d peak, %u adopted, %u evicted, %s\n", g_live, g_peak, g_adopted, g_evicted, fua_effects ? "on" : "off");
	for (const EffectClass &c : g_classes)
		Printf("  %s: %s, %u adopted\n", c.type->TypeName.GetChars(), c.eligible ? "effect" : "actor", c.adopted);
	if (argv.argc() < 2 || stricmp(argv[1], "list") != 0) return;
	for (const Effect &e : g_pool)
		if (!e.dead) PrintRow(e.cls->type, "record", e.x, e.y, e.z, e.sprite, e.frame);
	TThinkerIterator<AActor> it;
	for (AActor *a; (a = it.Next()) != NULL;)
		if (a->fua_flags & FUAF_EFFECT) PrintRow(a->GetClass(), "actor", a->x, a->y, a->z, a->sprite, a->frame);
}
