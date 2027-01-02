#include "actor.h"
#include "info.h"
#include "m_random.h"
#include "m_fixed.h"
#include "network.h" // [RK] Added include
#include "features/net-replication/actorstate.h"
#include "features/net-snapshot/capture.h"	// [MGOOOOOO] SuppressesLegacyAnim
#include "features/portals/portalcross.h"	// [Doruk-Aksoy] things made and put beside an actor through an interactive portal

static FRandom pr_dirt ("SpawnDirt");

// Stained glass ------------------------------------------------------------

class AGlassShard : public AActor
{
	DECLARE_CLASS (AGlassShard, AActor)
public:
	bool FloorBounceMissile (secplane_t &plane)
	{
		if (!Super::FloorBounceMissile (plane))
		{
			if (abs (velz) < (FRACUNIT/2))
			{
				Destroy ();
			}
			return false;
		}
		return true;
	}
};

IMPLEMENT_CLASS(AGlassShard)

// Dirt stuff

AActor *P_SpawnDirt (AActor *actor, fixed_t radius, bool sends)
{
	fixed_t x,y,z;
	const PClass *dtype = NULL;
	AActor *mo = NULL;
	angle_t angle;

	// [MGOOOOOO] Nor does a client make any where the snapshot has it run none of this actor's states.
	sends = sends || zx::netsnapshot::SuppressesLegacyAnim( actor );

	angle = pr_dirt()<<5;		// <<24 >>19
	x = actor->x + FixedMul(radius,finecosine[angle]);
	y = actor->y + FixedMul(radius,finesine[angle]);
	z = actor->z + (pr_dirt()<<9) + FRACUNIT;

	char fmt[8];
	mysnprintf(fmt, countof(fmt), "Dirt%d", 1 + pr_dirt()%6);
	dtype = PClass::FindClass(fmt);
	if (dtype)
	{
		mo = P_SpawnBeside (actor, dtype, x, y, z, ALLOW_REPLACE);
		if (mo)
		{
			// [RK] Clients spawn these on their own. In order to prevent the 
			// server from printing warnings when the server calls P_ExplodeMissile,
			// we also mark this as SERVERSIDEONLY.
			if ( NETWORK_GetState() == NETSTATE_SERVER && !sends )
			{
				mo->NetworkFlags |= NETFL_SERVERSIDEONLY;
				mo->FreeNetID();
			}

			mo->velz = pr_dirt()<<10;
			// [Doruk-Aksoy] A DECORATE SpawnDirt's dirt, which no client makes on its own.
			if ( sends )
				zx::netreplication::SendSpawnedMovingThing( mo );
		}
	}
	return mo;
}
