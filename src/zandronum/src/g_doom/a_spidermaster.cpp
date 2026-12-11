/*
#include "templates.h"
#include "actor.h"
#include "m_random.h"
#include "s_sound.h"
#include "p_local.h"
#include "p_enemy.h"
#include "a_action.h"
#include "thingdef/thingdef.h"
#include "features/net-snapshot/capture.h"	// [Kaori-Chani] NoteBranchCause
*/

static FRandom pr_spidrefire ("SpidRefire");

DEFINE_ACTION_FUNCTION(AActor, A_SpidRefire)
{
	// keep firing unless target got out of sight
	A_FaceTarget (self);

	// [BC] Client spider masterminds continue to fire until told by the server to stop.
	if ( NETWORK_InClientMode() )
	{
		return;
	}

	if (pr_spidrefire() < 10)
		return;

	if (!self->target
		|| P_HitFriend (self)
		|| self->target->health <= 0
		|| !P_CheckSight (self, self->target, SF_SEEPASTBLOCKEVERYTHING|SF_SEEPASTSHOOTABLELINES))
	{
		// [BC] If we're the server, tell clients to update this thing's state.
		if ( NETWORK_GetState( ) == NETSTATE_SERVER )
			SERVERCOMMANDS_SetThingState( self, STATE_SEE );

		// [Kaori-Chani] A refire's stop, for the branch census.
		zx::netsnapshot::NoteBranchCause(self, SNAPBRB_REFIRE);
		self->SetState (self->Cls().SeeState);
	}
}

DEFINE_ACTION_FUNCTION(AActor, A_Metal)
{
	S_Sound (self, CHAN_BODY, "spider/walk", 1, ATTN_IDLE);
	A_Chase (self);
}
