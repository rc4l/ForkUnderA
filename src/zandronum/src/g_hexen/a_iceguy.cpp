/*
#include "actor.h"
#include "info.h"
#include "p_local.h"
#include "features/portals/portalcross.h"	// [Doruk-Aksoy] things made and put beside an actor through an interactive portal
#include "s_sound.h"
#include "p_enemy.h"
#include "a_action.h"
#include "m_random.h"
#include "thingdef/thingdef.h"
*/

static FRandom pr_iceguylook ("IceGuyLook");
static FRandom pr_iceguychase ("IceGuyChase");

static const char *WispTypes[2] =
{
	"IceGuyWisp1",
	"IceGuyWisp2",
};

//============================================================================
//
// A_IceGuyLook
//
//============================================================================

DEFINE_ACTION_FUNCTION(AActor, A_IceGuyLook)
{
	fixed_t dist;
	fixed_t an;
	AActor *mo; // [RK] Added mo

	// [MGOOOOOO] features/net-snapshot: a mirror only breathes, as its server looks and chases for it.
	if ((self->NetworkFlags & NETFL_MIRROR) == 0)
		CALL_ACTION(A_Look, self);
	if (pr_iceguylook() < 64)
	{
		dist = ((pr_iceguylook()-128)*self->radius)>>7;
		an = fixed_t::FromUnsignedBits((self->angle+ANG90)>>ANGLETOFINESHIFT);

		mo = P_SpawnBeside (self, WispTypes[pr_iceguylook()&1],
			self->x+FixedMul(dist, finecosine[(int)(an)]),
			self->y+FixedMul(dist, finesine[(int)(an)]),
			self->z+60*FRACUNIT, ALLOW_REPLACE);

		// [RK] Clients spawn these on their own. In order to prevent the 
		// server from printing warnings when the server calls P_ExplodeMissile,
		// we also mark this as SERVERSIDEONLY.
		if ( NETWORK_GetState() == NETSTATE_SERVER && mo )
		{
			mo->NetworkFlags |= NETFL_SERVERSIDEONLY;
			mo->FreeNetID();
		}
	}
}

//============================================================================
//
// A_IceGuyChase
//
//============================================================================

DEFINE_ACTION_FUNCTION(AActor, A_IceGuyChase)
{
	fixed_t dist;
	fixed_t an;
	AActor *mo;

	if ((self->NetworkFlags & NETFL_MIRROR) == 0)
		A_Chase (self);
	if (pr_iceguychase() < 128)
	{
		dist = ((pr_iceguychase()-128)*self->radius)>>7;
		an = fixed_t::FromUnsignedBits((self->angle+ANG90)>>ANGLETOFINESHIFT);

		mo = P_SpawnBeside (self, WispTypes[pr_iceguychase()&1],
			self->x+FixedMul(dist, finecosine[(int)(an)]),
			self->y+FixedMul(dist, finesine[(int)(an)]),
			self->z+60*FRACUNIT, ALLOW_REPLACE);
		if (mo)
		{
			mo->velx = self->velx;
			mo->vely = self->vely;
			mo->velz = self->velz;
			mo->target = self;

			// [RK] Clients spawn these on their own. In order to prevent the 
			// server from printing warnings when the server calls P_ExplodeMissile,
			// we also mark this as SERVERSIDEONLY.
			if ( NETWORK_GetState() == NETSTATE_SERVER )
			{
				mo->NetworkFlags |= NETFL_SERVERSIDEONLY;
				mo->FreeNetID();
			}
		}
	}
}

// [Doruk-Aksoy] One of the two shots, from beside it at that angle.
static void IceGuyShoot (AActor *self, angle_t side)
{
	const angle_t an = side >> ANGLETOFINESHIFT;
	fixed_t x = self->x + FixedMul (self->radius>>1, finecosine[an]);
	fixed_t y = self->y + FixedMul (self->radius>>1, finesine[an]);
	P_PortalOffset (self->x, self->y, x, y);
	P_SpawnMissileXYZ (x, y, self->z+40*FRACUNIT, self, self->target,
		PClass::FindClass ("IceGuyFX"), true, NULL, true);	// [BB] Inform the clients.
}

//============================================================================
//
// A_IceGuyAttack
//
//============================================================================

DEFINE_ACTION_FUNCTION(AActor, A_IceGuyAttack)
{
	fixed_t an;

	// [BB] This is server-side.
	if ( NETWORK_InClientMode() )
	{
		return;
	}

	if(!self->target) 
	{
		return;
	}
	IceGuyShoot (self, self->angle+ANG90);
	IceGuyShoot (self, self->angle-ANG90);
	S_Sound (self, CHAN_WEAPON, self->Ext().AttackSound, 1, ATTN_NORM, true);	// [BB] Inform the clients.
}

//============================================================================
//
// A_IceGuyDie
//
//============================================================================

DEFINE_ACTION_FUNCTION(AActor, A_IceGuyDie)
{
	self->velx = 0;
	self->vely = 0;
	self->velz = 0;
	self->height = self->GetDefault()->height;
	CALL_ACTION(A_FreezeDeathChunks, self);
}

//============================================================================
//
// A_IceGuyMissileExplode
//
//============================================================================

DEFINE_ACTION_FUNCTION(AActor, A_IceGuyMissileExplode)
{
	AActor *mo;
	unsigned int i;

	// [RK] The server does this.
	if ( NETWORK_InClientMode() )
		return;

	for (i = 0; i < 8; i++)
	{
		mo = P_SpawnMissileAngleZ (self, self->z+3*FRACUNIT, 
			PClass::FindClass("IceGuyFX2"), i*ANG45, (fixed_t)(-0.3*double(FRACUNIT)), true); // [RK] Inform the clients.
		if (mo)
		{
			mo->target = self->target;
		}
	}
}

