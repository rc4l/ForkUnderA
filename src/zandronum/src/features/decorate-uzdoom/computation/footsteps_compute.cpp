#include "footsteps_compute.h"

int ComputeFootstepTic(ZxFootstepState &state, const ZxFootstepTic &tic)
{
	// [Doruk-Aksoy] An airborne pawn keeps its cadence for when it lands.
	if (!tic.onFloor)
		return 0;

	if (!tic.moving)
	{
		state.counter = 0;
		state.length = tic.stepDistance;
		state.foot = false;
		return 0;
	}

	if (tic.runToggled)
	{
		state.counter = 0;
		state.length = tic.stepDistance;
	}

	if (tic.stepDistance > 0)
	{
		state.counter = 0;
		if (!(tic.speed > tic.stepDistanceMinVel))
		{
			state.length = tic.stepDistance;
			return 0;
		}
		state.length += tic.speed;
		int steps = 0;
		while (state.length > tic.stepDistance && steps < kMaxFootstepsPerTic)
		{
			state.length -= tic.stepDistance;
			steps++;
		}
		if (state.length > tic.stepDistance)
			state.length = tic.stepDistance;
		return steps;
	}

	const int delay = tic.running ? tic.runStepTics : tic.walkStepTics;
	if (delay <= 0)
		return 0;
	state.length = 0;
	const int steps = (state.counter % delay == 0) ? 1 : 0;
	state.counter = (state.counter + 1) % delay;
	return steps;
}

ZxFootstepSound ComputeFootstepSound(ZxFootstepState &state, bool hasGenericSound)
{
	if (hasGenericSound)
		return kFootstepGeneric;
	const ZxFootstepSound sound = state.foot ? kFootstepRight : kFootstepLeft;
	state.foot = !state.foot;
	return sound;
}

double ComputeSteadyMoveSpeed(double move, double moveFactor, double frictionLoss)
{
	if (!(frictionLoss > 0))
		return 0;
	return move * moveFactor / 32.0 / frictionLoss;
}

ZxRemoteStride ComputeRemoteStride(double speed, double prevSpeed, double walkTop, double runTop)
{
	// [Doruk-Aksoy] A pawn coasting to a stop loses about a tenth of its speed a tic to friction, and a held move does not, so a falling speed means no input.
	ZxRemoteStride stride;
	stride.moving = speed > 1.0 && speed >= prevSpeed * 0.95;
	stride.running = speed > (walkTop + runTop) / 2;
	return stride;
}

bool ComputeCommandRunning(int forwardMove, int sideMove, int walkForward, int walkSide)
{
	const int forward = forwardMove < 0 ? -forwardMove : forwardMove;
	const int side = sideMove < 0 ? -sideMove : sideMove;
	return forward > walkForward || side > walkSide;
}
