/*
#include "actor.h"
#include "a_action.h"
#include "a_strifeglobal.h"
#include "m_random.h"
#include "p_local.h"
#include "features/portals/portalcross.h"	// [Doruk-Aksoy] things made and put beside an actor through an interactive portal
#include "s_sound.h"
#include "thingdef/thingdef.h"
*/

// Loremaster (aka Priest) --------------------------------------------------

class ALoreShot : public AActor
{
	DECLARE_CLASS (ALoreShot, AActor)
public:
	int DoSpecialDamage (AActor *target, int damage, FName damagetype);
};

IMPLEMENT_CLASS (ALoreShot)

// [rc4l] uzdoom@92fbe47ad + 1c375c910 + 04c6c5ca5 (settled form of uzdoom@f374cf514). The
// parameter was named `target`, shadowing the member of the same name, which is how the original
// DONTTHRUST fix ended up testing the SHOOTER's flag instead of the actor being thrust. Renamed to
// `victim` and the flag moved onto it, which is what the thrust actually applies to.
int ALoreShot::DoSpecialDamage (AActor *victim, int damage, FName damagetype)
{
	FVector3 thrust;
	
	if (victim != NULL && target != NULL && !(victim->flags7 & MF7_DONTTHRUST))
	{
		const fixedvec3 d = victim->Vec3To(target);
		thrust.X = float(d.x);
		thrust.Y = float(d.y);
		thrust.Z = float(d.z);
	
		thrust.MakeUnit();
		thrust *= float((255*50*FRACUNIT) / (victim->Mass ? victim->Mass : 1));
	
		victim->velx += fixed_t(thrust.X);
		victim->vely += fixed_t(thrust.Y);
		victim->velz += fixed_t(thrust.Z);
	}
	return damage;
}

DEFINE_ACTION_FUNCTION(AActor, A_LoremasterChain)
{
	S_Sound (self, CHAN_BODY, "loremaster/active", 1, ATTN_NORM);
	Spawn("LoreShot2", self->x, self->y, self->z, ALLOW_REPLACE);
	P_SpawnBeside(self, "LoreShot2", self->x - (self->velx >> 1), self->y - (self->vely >> 1), self->z - (self->velz >> 1), ALLOW_REPLACE);
	P_SpawnBeside(self, "LoreShot2", self->x - self->velx, self->y - self->vely, self->z - self->velz, ALLOW_REPLACE);
}
