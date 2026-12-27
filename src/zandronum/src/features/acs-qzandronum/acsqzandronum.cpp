// [Doruk-Aksoy] The engine glue of features/acs-qzandronum, after q-zandronum@master p_acs.cpp (github.com/IgeNiaI/Q-Zandronum).

#include "features/acs-qzandronum/acsqzandronum.h"

#include <cstdint>

#include "actor.h"
#include "campaign.h"
#include "doomstat.h"
#include "dsectoreffect.h"
#include "m_random.h"
#include "network.h"
#include "p_tags.h"
#include "r_defs.h"
#include "r_state.h"
#include "unlagged.h"
#include "features/acs-qzandronum/computation/acsqzandronum_compute.h"
#include "features/net-replication/actorstate.h"
#include "features/net-session/netrole.h"

// [Doruk-Aksoy] The NETSTATE_ constants mods compile against are this enum's values.
static_assert(NETSTATE_SINGLE == zx::acsqz::kNetStateSingle && NETSTATE_SINGLE_MULTIPLAYER == zx::acsqz::kNetStateLocalMultiplayer && NETSTATE_CLIENT == zx::acsqz::kNetStateClient && NETSTATE_SERVER == zx::acsqz::kNetStateServer, "NETSTATE_ numbering");

namespace zx { namespace acsqz {

namespace {

FRandom pr_velIntercept("VelIntercept");

// [Doruk-Aksoy] The rewind a script holds: whose it is and the run nesting that took it; it never outlives that run, so nothing of it reaches a savegame.
struct Hold
{
	bool active;
	TObjPtr<AActor> shooter;
	int depth;
};
Hold g_hold = { false, TObjPtr<AActor>(static_cast<AActor *>(NULL)), 0 };
int g_runDepth = 0;

double Units(fixed_t v)
{
	return double(v.Raw()) / 65536;
}

} // namespace

int CheckSolidFooting(AActor *actor, int threshold)
{
	if (actor == NULL) return kFootingInAir;
	return ComputeSolidFooting(actor->z.Raw(), actor->floorz.Raw(), threshold, (actor->flags2 & MF2_ONMOBJ) != 0);
}

int GetNetworkState()
{
	return ComputeNetworkState(zx::net::IsServer(), zx::net::IsClient(), zx::net::IsLocalMultiplayer());
}

int UnlaggedReconcile(AActor *actor)
{
	if (actor == NULL || !ComputeMayReconcile(zx::net::IsServer(),g_hold.active, UNLAGGED_IsReconciled())) return 0;
	// [Kaori-Chani] The shooter stays, as a script spawns missiles from them while it holds this.
	UNLAGGED_Reconcile(actor, false);
	const bool rewound = UNLAGGED_IsReconciled();
	if (rewound)
	{
		// [Doruk-Aksoy] A blocker, as features/acs-traces takes, so a weapon fired while the script holds it neither rewinds again (which ends the game) nor puts it back.
		UNLAGGED_AddReconciliationBlocker();
		g_hold.active = true;
		g_hold.shooter = actor;
		g_hold.depth = g_runDepth;
	}
	return ComputeUnlaggedRewind(rewound, gametic, UNLAGGED_Gametic(actor->player));
}

void UnlaggedRestore()
{
	if (!g_hold.active) return;
	g_hold.active = false;
	UNLAGGED_RemoveReconciliationBlocker();
	UNLAGGED_Restore(g_hold.shooter);
	g_hold.shooter = NULL;
}

int TagActive(int tag)
{
	FSectorTagIterator it(tag);
	for (int secnum; (secnum = it.Next()) >= 0;)
	{
		if (sectors[secnum].floordata || sectors[secnum].ceilingdata) return 1;
	}
	return 0;
}

int InCampaign()
{
	return CAMPAIGN_InCampaign() ? 1 : 0;
}

int VelIntercept(AActor *mobj, AActor *targ, int speed)
{
	if (mobj == NULL || targ == NULL) return 0;
	InterceptIn in;
	const fixedvec3 to = mobj->Vec3To(targ);
	in.ax = Units(to.x);
	in.ay = Units(to.y);
	in.az = Units(to.z + targ->height / 2);
	in.vx = Units(targ->velx);
	in.vy = Units(targ->vely);
	in.vz = Units(targ->velz);
	in.speed = double(speed) / 65536;
	in.gravity = !(targ->flags & MF_NOGRAVITY) && targ->waterlevel < 3;
	in.multiplier = ComputeInterceptMultiplier(pr_velIntercept.Random2());
	const InterceptOut out = ComputeVelIntercept(in);
	mobj->angle = ComputeDirectionAngle(out.dx, out.dy);
	zx::netreplication::SendThingAngle(mobj, true);
	return 0;
}

ScriptRun::ScriptRun()
	: depth(++g_runDepth)
{
}

ScriptRun::~ScriptRun()
{
	if (ComputeReleaseOnRunEnd(g_hold.active, g_hold.depth, depth)) UnlaggedRestore();
	--g_runDepth;
}

}} // namespace zx::acsqz
