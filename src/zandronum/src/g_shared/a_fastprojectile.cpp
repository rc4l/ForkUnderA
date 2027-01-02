
#include "a_sharedglobal.h"
#include "p_local.h"
#include "g_level.h"
#include "r_sky.h"
#include "p_lnspec.h"
// [BB] New #includes.
#include "network.h"
#include "features/swept-missiles/sweptmove.h" // [Doruk-Aksoy] quiet steps skipped
#include "features/burrow/burrow.h" // [MGOOOOOO] burrowing missiles
#include "features/sticky/sticky.h" // [MGOOOOOO] sticky missiles
#include "features/actor-hold/actorhold.h" // [Doruk-Aksoy] a held one's state clock
#include "features/net-snapshot/capture.h" // [Kaori-Chani] the trail, left to clients
#include "features/plane-impact/planeimpact.h" // [MGOOOOOO] floor and ceiling impacts where the missile first touched


IMPLEMENT_CLASS(AFastProjectile)


//----------------------------------------------------------------------------
//
// AFastProjectile :: Tick
//
// Thinker for the ultra-fast projectiles used by Heretic and Hexen
//
//----------------------------------------------------------------------------

void AFastProjectile::Tick ()
{
	// [MGOOOOOO] features/net-snapshot: a hidden copy stands still through AActor::Tick, as its mirror flies and leaves the trail.
	if ( STFlags & STFL_SNAPGHOSTHIDDEN )
	{
		Super::Tick( );
		return;
	}

	int i;
	fixed_t xfrac;
	fixed_t yfrac;
	fixed_t zfrac;
	int changexy;

	PrevX = x;
	PrevY = y;
	PrevZ = z;
	fixed_t oldz = z;
	PrevAngle = angle;

	if (!(flags5 & MF5_NOTIMEFREEZE))
	{
		//Added by MC: Freeze mode.
		if (/*bglobal.freeze ||*/ level.flags2 & LEVEL2_FROZEN)
		{
			return;
		}
	}


	// [RH] Ripping is a little different than it was in Hexen
	FCheckPosition tm(!!(flags2 & MF2_RIP));

	int shift = 3;
	int count = 8;
	if (radius > 0)
	{
		while ( ((abs(velx) >> shift) > radius) || ((abs(vely) >> shift) > radius))
		{
			// we need to take smaller steps.
			shift++;
			count<<=1;
		}
	}

	// [MGOOOOOO] features/sticky: a stuck fast projectile is placed on its host instead of its sub-steps.
	const bool fuaStuck = zx::sticky::Stuck(this);
	if (fuaStuck && !zx::sticky::Tick(this))
		return;
	// [MGOOOOOO] features/sticky: what its sub-steps strike, a burrow's tic included, may stick it.
	zx::sticky::ImpactScope fuaImpact(this);

	// [MGOOOOOO] features/burrow: a burrowing fast projectile follows its tunnel instead of its sub-steps.
	const bool fuaBurrowing = zx::burrow::Running(this);
	if (fuaBurrowing && !zx::burrow::Tick(this))
		return;

	// Handle movement
	// [MGOOOOOO] features/burrow: one that died inside stays there, rather than exploding again on the floor or ceiling.
	if (!fuaStuck && !fuaBurrowing && !zx::burrow::Buried(this) && (velx || vely || (z != floorz) || velz))
	{
		xfrac = velx >> shift;
		yfrac = vely >> shift;
		zfrac = velz >> shift;
		changexy = xfrac || yfrac;
		int ripcount = count >> 3;
		// [Doruk-Aksoy] features/swept-missiles: runs of steps that would only move the projectile are done without their P_TryMove but the last, planned again past each loud step.
		zx::sweptmove::FastPlan plan = { 0, -1, 3 };
		if (changexy) zx::sweptmove::PlanFast(this, plan, 0, count, xfrac, yfrac, zfrac);
		for (i = 0; i < count; i++)
		{
			if (i < plan.emulateTo)
			{
				if (!zx::sweptmove::EmulateQuietFastStep(this, tm, ripcount, count >> 3, xfrac, yfrac, zfrac, oldz)) plan.emulateTo = 0, plan.loudAt = -1;
				continue;
			}
			if (changexy)
			{
				if (--ripcount <= 0)
				{
					tm.LastRipped = NULL;	// [RH] Do rip damage each step, like Hexen
				}
				
				if (!P_TryMove (this, x + xfrac,y + yfrac, true, NULL, tm))
				{ // Blocked move
					if (!(flags3 & MF3_SKYEXPLODE))
					{
						if (tm.ceilingline &&
							tm.ceilingline->backsector &&
							tm.ceilingline->backsector->GetTexture(sector_t::ceiling) == skyflatnum &&
							z >= tm.ceilingline->backsector->ceilingplane.ZatPoint (x, y))
						{
							// Hack to prevent missiles exploding against the sky.
							// Does not handle sky floors.
							Destroy ();
							return;
						}
						// [RH] Don't explode on horizon lines.
						if (BlockingLine != NULL && BlockingLine->special == Line_Horizon)
						{
							Destroy ();
							return;
						}
					}

					// [MGOOOOOO] features/burrow: one that can burrow the geometry it struck goes in.
					if (BlockingMobj == NULL && zx::burrow::TryBegin(this))
						return;

					// [AK] Potentially reward the player who shot this missile with an accuracy/precision medal.
					if (( STFlags & STFL_EXPLODEONDEATH ) == false )
						PLAYER_CheckStruckPlayer( target );

					P_ExplodeMissile (this, BlockingLine, BlockingMobj);
					return;
				}
				// [Doruk-Aksoy] features/portals: past a portal its steps turn with it, planned again from there.
				if (tm.portalcrossed)
				{
					P_TurnPastPortal(tm, xfrac, yfrac);
					oldz = z;
					plan.loudAt = i;
				}
			}
			z += zfrac;
			UpdateWaterLevel (oldz);
			oldz = z;
			if (z <= floorz)
			{ // Hit the floor

				if (floorpic == skyflatnum && !(flags3 & MF3_SKYEXPLODE))
				{
					// [RH] Just remove the missile without exploding it
					//		if this is a sky floor.
					Destroy ();
					return;
				}

				// [MGOOOOOO] features/plane-impact: it ends where this sub-step first touched the floor, burrowing in or exploding.
				const zx::planeimpact::StrikeScope fuaStrike(this, false, z - zfrac, z, xfrac, yfrac);
				zx::planeimpact::Place(this);

				// [MGOOOOOO] features/burrow: one that can burrow the floor goes in from its surface.
				if (zx::burrow::TryBegin(this))
					return;

				// [AK] Potentially reward the player who shot this missile with an accuracy/precision medal.
				if (( STFlags & STFL_EXPLODEONDEATH ) == false )
					PLAYER_CheckStruckPlayer( target );

				z = floorz;
				P_HitFloor (this);
				P_ExplodeMissile (this, NULL, NULL);
				return;
			}
			if (z + height > ceilingz)
			{ // Hit the ceiling

				if (ceilingpic == skyflatnum &&  !(flags3 & MF3_SKYEXPLODE))
				{
					Destroy ();
					return;
				}

				// [MGOOOOOO] features/plane-impact: it ends where this sub-step first touched the ceiling, burrowing in or exploding.
				const zx::planeimpact::StrikeScope fuaStrike(this, true, z - zfrac, z, xfrac, yfrac);
				zx::planeimpact::Place(this);

				// [MGOOOOOO] features/burrow: one that can burrow the ceiling goes in from its surface.
				if (zx::burrow::TryBegin(this))
					return;

				// [AK] Potentially reward the player who shot this missile with an accuracy/precision medal.
				if (( STFlags & STFL_EXPLODEONDEATH ) == false )
					PLAYER_CheckStruckPlayer( target );

				z = ceilingz - height;
				P_ExplodeMissile (this, NULL, NULL);
				return;
			}
			if (changexy && ripcount <= 0)
			{
				ripcount = count >> 3;
				// [Kaori-Chani] features/net-snapshot: through the module, which leaves a server's
				// trail to each client's copy or mirror.
				zx::netsnapshot::FastProjectileEffect(this);
			}
			if (changexy && i == plan.loudAt) zx::sweptmove::PlanFast(this, plan, i + 1, count, xfrac, yfrac, zfrac);
		}
	}

	// [MGOOOOOO] features/sticky: its movement is done, so its states' actions below raise no impact.
	fuaImpact.Close();

	// [MGOOOOOO] +USERIPSTATE (features/ripper): applied here, outside the sub-step loop and so
	// outside the blockmap iterator, for the same reason as in P_XYMovement. A fast projectile
	// resets tm.LastRipped each sub-step and can therefore rip several times in one tic; the
	// state is still entered only once, and the explode paths above have all returned already.
	if (P_EnterRipState(this, tm))
		return;

	// [Doruk-Aksoy] features/actor-hold: a held one flies on, its states standing still.
	if (zx::actorhold::Held(this) && zx::actorhold::SkipsClock(this))
		return;

	// Advance the state
	if (tics != -1)
	{
		if (tics > 0) tics--;
		while (!tics)
		{
			if (!SetState (state->GetNextState ()))
			{ // mobj was removed
				return;
			}
		}
	}
}


void AFastProjectile::Effect()
{
	//if (pr_smoke() < 128)	// [RH] I think it looks better if it's consistent
	{
		FName name = (ENamedName) this->GetClass()->Meta.GetMetaInt (ACMETA_MissileName, NAME_None);
		if (name != NAME_None)
		{
			fixed_t hitz = z-8*FRACUNIT;

			if (hitz < floorz)
			{
				hitz = floorz;
			}
			// Do not clip this offset to the floor.
			hitz += GetClass()->Meta.GetMetaFixed (ACMETA_MissileHeight);
		
			const PClass *trail = PClass::FindClass(name);
			// [BB] Check whether to spawn, but have the client always spawn it.
			if ( (trail != NULL) && ( NETWORK_ShouldActorNotBeSpawned ( this, trail, NETWORK_InClientMode() ) == false ) )
			{
				AActor *act = Spawn (trail, x, y, hitz, ALLOW_REPLACE);
				if (act != NULL)
				{
					act->angle = this->angle;
					// [Doruk-Aksoy] uzdoom: the trail's target is the projectile, or with +GETOWNER its shooter (features/decorate-uzdoom).
					act->target = ((flags5 & MF5_GETOWNER) && target != NULL) ? (AActor *)target : (AActor *)this;

					// [BB] Assume that the trail is just for decorative purposes and let the
					// client spawn it on its own.
					if ( NETWORK_InClientMode() )
						act->NetworkFlags |= NETFL_CLIENTSIDEONLY;
					// [BB] Since clients spawn these on their own, prevent the 
					// server from printing warnings by marking this as SERVERSIDEONLY.
					else if ( NETWORK_GetState( ) == NETSTATE_SERVER )
					{
						act->NetworkFlags |= NETFL_SERVERSIDEONLY;
						act->FreeNetID ();
					}
				}
			}
		}
	}
}

