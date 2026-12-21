#ifndef __P_ENEMY_H__
#define __P_ENEMY_H__

#include "thingdef/thingdef.h"
#include "tables.h"

struct sector_t;
class AActor;
class AInventory;
struct PClass;


enum dirtype_t
{
	DI_EAST,
	DI_NORTHEAST,
	DI_NORTH,
	DI_NORTHWEST,
	DI_WEST,
	DI_SOUTHWEST,
	DI_SOUTH,
	DI_SOUTHEAST,
	DI_NODIR,
	NUMDIRS
};

extern fixed_t xspeed[8], yspeed[8];

enum LO_Flags
{
	LOF_NOSIGHTCHECK = 1,
	LOF_NOSOUNDCHECK = 2,
	LOF_DONTCHASEGOAL = 4,
	LOF_NOSEESOUND = 8,
	LOF_FULLVOLSEESOUND = 16,
    LOF_NOJUMP = 32,
};

struct FLookExParams
{
	angle_t fov;
	fixed_t mindist;
	fixed_t maxdist;
	fixed_t maxheardist;
	int flags;
	FState *seestate;
};

void P_DaggerAlert (AActor *target, AActor *emitter);
bool P_HitFriend (AActor *self);
void P_NoiseAlert (AActor *target, AActor *emmiter, bool splash=false, fixed_t maxdist=0);
// [Doruk-Aksoy] features/alert-reuse: a new level's alerts owe nothing to the last level's.
void P_ForgetNoiseAlerts ();
bool P_CheckMeleeRange2 (AActor *actor);
bool P_Move (AActor *actor);
bool P_SmartMove (AActor *actor);	// [Doruk-Aksoy] uzdoom@d15f450fe
bool P_TryWalk (AActor *actor);
void P_NewChaseDir (AActor *actor);
// [Doruk-Aksoy] nomodifydrop (uzdoom) leaves the item at its own amount, dropamount and the skill's drop factor unapplied.
AInventory *P_DropItem (AActor *source, const PClass *type, int special, int chance, bool nomodifydrop = false);
void P_TossItem (AActor *item);
bool P_LookForPlayers (AActor *actor, INTBOOL allaround, FLookExParams *params);
bool P_IsVisible(AActor *lookee, AActor *other, INTBOOL allaround, FLookExParams *params);	// [Doruk-Aksoy] for A_Blast's BF_ONLYVISIBLETHINGS
void A_Weave(AActor *self, int xyspeed, int zspeed, fixed_t xydist, fixed_t zdist);
void A_Unblock(AActor *self, bool drop, bool okforclients = false); // [EP] Added 'okforclients'.

DECLARE_ACTION(A_Look)
DECLARE_ACTION(A_Wander)
DECLARE_ACTION(A_BossDeath)
DECLARE_ACTION(A_Pain)
DECLARE_ACTION(A_MonsterRail)
DECLARE_ACTION(A_NoBlocking)
DECLARE_ACTION(A_Scream)
DECLARE_ACTION(A_FreezeDeath)
DECLARE_ACTION(A_FreezeDeathChunks)
DECLARE_ACTION(A_BossDeath)

void A_Chase(AActor *self);
void A_FaceTarget (AActor *actor);	// [rc4l] uzdoom@c5161ee74
// [rc4l] uzdoom@d7d022144: face an arbitrary actor, not just target.
void A_Face (AActor *self, AActor *other, angle_t max_turn = 0, angle_t max_pitch = ANGLE_270, angle_t ang_offset = 0, angle_t pitch_offset = 0, int flags = 0, fixed_t z_add = 0);

bool A_RaiseMobj (AActor *, fixed_t speed);
bool A_SinkMobj (AActor *, fixed_t speed);

bool CheckBossDeath (AActor *);
int P_Massacre ();
bool P_CheckMissileRange (AActor *actor);

#define SKULLSPEED (20*FRACUNIT)
void A_SkullAttack(AActor *self, fixed_t speed);

// [rc4l] MBF21: exported so A_HealChase (thingdef_codeptr) can resurrect with a custom heal state
// and sound; the vanilla A_VileChase path passes the defaults.
bool P_CheckForResurrection(AActor *self, bool usevilestates, FState *customstate = NULL, FSoundID customsound = 0);

// [rc4l] uzdoom@53fd57d6b -- flags for A_Face*
enum
{
	FAF_BOTTOM = 1,
	FAF_MIDDLE = 2,
	FAF_TOP = 4,
	FAF_NODISTFACTOR = 8,	// deprecated -- uzdoom@c5161ee74/10fec95cd made both branches unconditional
};

#endif //__P_ENEMY_H__
