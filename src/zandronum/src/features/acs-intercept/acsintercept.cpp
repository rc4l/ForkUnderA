// [Doruk-Aksoy] The engine glue of features/acs-intercept: reads the shooter and target, spawns the projectile and turns the shooter.

#include "features/acs-intercept/acsintercept.h"

#include <cstdint>

#include "actor.h"
#include "doomstat.h"
#include "g_level.h"
#include "info.h"
#include "p_local.h"
#include "features/net-replication/actorstate.h"
#include "features/actor-motion/actormotion.h"
#include "features/actor-refs/actorrefs.h"	// [Doruk-Aksoy] GivenTid

namespace zx { namespace acsintercept {

namespace {

double Units(fixed_t v)
{
	return double(v.Raw()) / 65536;
}

double FromArg(int raw)
{
	return double(raw) / 65536;
}

fixed_t ToFixed(double units)
{
	return fixed_t::FromRaw(ComputeInterceptRaw(units));
}

InterceptOut Solve(AActor *shooter, AActor *target, const ShotArgs &a, bool useTime)
{
	InterceptIn in;
	in.shooter.x = Units(shooter->x);
	in.shooter.y = Units(shooter->y);
	in.shooter.z = Units(shooter->z);
	in.angle = double(shooter->angle) / 4294967296.0;
	in.target.x = Units(target->x);
	in.target.y = Units(target->y);
	in.target.z = Units(target->z);
	// [Doruk-Aksoy] The target's motion, its velocity plus a walker's steps, so a walking monster is led too.
	int32_t motion[3];
	zx::actormotion::Motion(target, motion);
	in.targetVel.x = FromArg(motion[0]);
	in.targetVel.y = FromArg(motion[1]);
	in.targetVel.z = FromArg(motion[2]);
	in.targetHeight = Units(target->height);
	in.targetNoGravity = (target->flags & MF_NOGRAVITY) != 0;
	in.speed = FromArg(a.speed);
	in.flags = a.flags;
	in.offset.x = FromArg(a.side);
	in.offset.y = FromArg(a.forward);
	in.offset.z = FromArg(a.up);
	in.hasZaim = a.hasZaim;
	in.zaim = FromArg(a.zaim);
	in.angoff = FromArg(a.angoff);
	in.spawnOffset.x = FromArg(a.spawnSide);
	in.spawnOffset.y = FromArg(a.spawnForward);
	in.spawnOffset.z = FromArg(a.spawnUp);
	in.time = useTime ? FromArg(a.time) : 0.0;
	return ComputeIntercept(in);
}

// [Doruk-Aksoy] The class to spawn after replacements, NULL for none, an unknown name, or a monster where monsters are off.
const PClass *SpawnClass(const char *type)
{
	if (type == NULL || type[0] == '\0') return NULL;
	const PClass *kind = PClass::FindClass(type);
	if (kind == NULL || kind->ActorInfo == NULL) return NULL;
	kind = kind->GetReplacement();
	if ((GetDefaultByType(kind)->flags3 & MF3_ISMONSTER) && ((dmflags & DF_NO_MONSTERS) || (level.flags2 & LEVEL2_NOMONSTERS))) return NULL;
	return kind;
}

} // namespace

int InterceptTime(AActor *shooter, AActor *target, const ShotArgs &a)
{
	if (shooter == NULL || target == NULL) return 0;
	const InterceptOut out = Solve(shooter, target, a, false);
	return out.reached ? ComputeInterceptTimeRaw(out.time) : 0;
}

int SpawnIntercept(AActor *shooter, AActor *target, const char *type, const ShotArgs &a)
{
	if (shooter == NULL || target == NULL) return 0;
	const InterceptOut out = Solve(shooter, target, a, true);

	if (a.flags & kSetAngle)
	{
		shooter->angle = ComputeInterceptAngle(out.leadAngle);
		zx::netreplication::SendThingAngle(shooter, true);
	}

	const PClass *kind = SpawnClass(type);
	if (kind != NULL)
	{
		AActor *mobj = Spawn(kind, ToFixed(out.spawn.x), ToFixed(out.spawn.y), ToFixed(out.spawn.z), ALLOW_REPLACE);
		if (mobj != NULL)
		{
			mobj->tid = zx::actorrefs::GivenTid(a.newtid, "fua_SpawnIntercept");
			mobj->AddToHash();
			P_PlaySpawnSound(mobj, shooter);
			// [Doruk-Aksoy] The shooter as its target, so it neither hits its shooter nor goes uncredited.
			mobj->target = shooter;
			if (a.flags & kSetTracer) mobj->tracer = target;
			mobj->angle = ComputeInterceptAngle(out.angle);
			mobj->velx = ToFixed(out.vel.x);
			mobj->vely = ToFixed(out.vel.y);
			mobj->velz = ToFixed(out.vel.z);
			// [Doruk-Aksoy] No advance from the spawn point, so the shot leaves exactly where the solve put it.
			P_Thing_LaunchProjectile(mobj, 0);
		}
	}
	return ComputeInterceptTimeRaw(out.time);
}

}} // namespace zx::acsintercept
