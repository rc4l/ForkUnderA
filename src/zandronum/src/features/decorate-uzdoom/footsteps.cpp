// [Doruk-Aksoy] uzdoom@12d1afcc4e, 3a88281c10, d07d08ce9f: PlayerPawn.MakeFootsteps and DoFootstep, sounded and splashed by every machine but a server, as a step has no gameplay here.
#include "features/decorate-uzdoom/footsteps.h"
#include "features/decorate-uzdoom/computation/footsteps_compute.h"

#include <cmath>
#include "c_cvars.h"
#include "cl_main.h"
#include "d_player.h"
#include "doomdef.h"
#include "doomstat.h"
#include "m_fixed.h"
#include "features/net-session/netrole.h"
#include "features/net-snapshot/ghostactor.h"
#include "features/reverse-gravity/reversegravity.h"
#include "p_local.h"
#include "p_terrain.h"
#include "r_defs.h"
#include "s_sound.h"

// [Doruk-Aksoy] uzdoom@d0e6bce4e6, f2b52f620b: every step's volume.
CVAR(Float, snd_footstepvolume, 1.f, CVAR_ARCHIVE | CVAR_GLOBALCONFIG)

extern fixed_t forwardmove[4], sidemove[4];
extern float normforwardmove[4];

namespace zx { namespace decorateuzdoom {

namespace {

// [Doruk-Aksoy] DoFootstep: the terrain's sound for this step, and a splash whatever the pawn's fall.
void DoFootstep(APlayerPawn *mo, const FTerrainDef &ground)
{
	const ZxFootstepSound which = ComputeFootstepSound(mo->TerrainSteps, ground.StepSound != 0);
	const FSoundID step = which == kFootstepGeneric ? ground.StepSound : which == kFootstepLeft ? ground.LeftStepSound : ground.RightStepSound;
	if (step != 0)
		S_Sound(mo, CHAN_BODY | CHAN_OVERLAP, step, ground.StepVolume * snd_footstepvolume, ATTN_NORM);

	// [MGOOOOOO] features/reverse-gravity: a step on a ceiling splashes no water below.
	if (zx::reversegravity::Reversed(mo))
		return;
	const int heavy = (mo->Mass >= 200) ? 0 : THW_SMALL;
	P_HitWater(mo, mo->Sector, mo->x, mo->y, mo->Sector->floorplane.ZatPoint(mo->x, mo->y), true, false, heavy | THW_NOVEL | THW_FUA_LOCAL);
}

}

void MakeFootsteps(player_t *player)
{
	APlayerPawn *const mo = player->mo;
	if (mo == NULL || (mo->PlayerFlags & PPF_MAKEFOOTSTEPS) == 0 || player->bSpectating)
		return;
	if (CLIENT_PREDICT_IsPredicting() || zx::net::IsServer())
		return;

	// [MGOOOOOO] features/reverse-gravity: a reversed pawn steps on its ceiling's flat.
	const FTerrainDef &ground = Terrains[zx::reversegravity::GroundTerrain(mo)];
	// [Kaori-Chani] Speed and floor contact from the actor this client draws for the player, at
	// level 3 its mirror, since the legacy pawn there stands still.
	const AActor *const drawn = zx::netsnapshot::DrawnPlayerActor((int)(player - players));
	const AActor *const body = (drawn != NULL) ? drawn : mo;
	const double speed = std::sqrt(FIXED2DBL(body->velx) * FIXED2DBL(body->velx)
		+ FIXED2DBL(body->vely) * FIXED2DBL(body->vely));

	ZxFootstepTic tic;
	tic.onFloor = zx::reversegravity::GroundGap(zx::reversegravity::Reversed(mo), body) <= 0;
	tic.speed = speed;
	tic.stepDistance = ground.StepDistance;
	tic.stepDistanceMinVel = ground.StepDistanceMinVel;
	tic.walkStepTics = ground.WalkStepTics;
	tic.runStepTics = ground.RunStepTics;

	if (zx::net::InClientMode() && (player - players) != consoleplayer)
	{
		const double frictionLoss = 1.0 - FIXED2DBL(ORIG_FRICTION);
		const double speedFactor = FIXED2DBL(mo->Speed);
		const ZxRemoteStride stride = ComputeRemoteStride(speed, mo->TerrainStepsPrevSpeed,
			ComputeSteadyMoveSpeed(normforwardmove[0], speedFactor * FIXED2DBL(mo->ForwardMove1), frictionLoss),
			ComputeSteadyMoveSpeed(normforwardmove[1], speedFactor * FIXED2DBL(mo->ForwardMove2), frictionLoss));
		tic.moving = stride.moving;
		tic.running = stride.running;
	}
	else
	{
		const usercmd_t &cmd = player->cmd.ucmd;
		tic.moving = cmd.forwardmove != 0 || cmd.sidemove != 0;
		tic.running = ComputeCommandRunning(cmd.forwardmove, cmd.sidemove, (int)forwardmove[0] << 8, (int)sidemove[0] << 8);
	}
	tic.runToggled = tic.running != mo->TerrainStepsRan;
	mo->TerrainStepsRan = tic.running;
	mo->TerrainStepsPrevSpeed = speed;

	const int steps = ComputeFootstepTic(mo->TerrainSteps, tic);
	for (int i = 0; i < steps; i++)
		DoFootstep(mo, ground);
}

} }
