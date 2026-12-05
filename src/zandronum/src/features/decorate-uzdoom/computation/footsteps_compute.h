#pragma once

// [Doruk-Aksoy] UZDoom's PlayerPawn.MakeFootsteps (uzdoom@12d1afcc4e, 3a88281c10, d07d08ce9f), apart from the engine.

// [Doruk-Aksoy] A pawn's footstep cadence, kept between tics.
struct ZxFootstepState
{
	int counter;
	double length;
	bool foot;
};

// [Doruk-Aksoy] One tic's footing, input and floor terrain, with speeds in map units a tic.
struct ZxFootstepTic
{
	bool onFloor;
	bool moving;
	bool running;
	bool runToggled;
	double speed;
	double stepDistance;
	double stepDistanceMinVel;
	int walkStepTics;
	int runStepTics;
};

enum ZxFootstepSound
{
	kFootstepGeneric,
	kFootstepLeft,
	kFootstepRight,
};

// [Doruk-Aksoy] The most steps one tic sounds, so a hostile StepDistance cannot stall the tic.
const int kMaxFootstepsPerTic = 8;

// [Doruk-Aksoy] How many steps sound this tic, advancing the cadence as MakeFootsteps does.
int ComputeFootstepTic(ZxFootstepState &state, const ZxFootstepTic &tic);

// [Doruk-Aksoy] Which sound a step plays: the terrain's generic one, else the next foot's, which then alternates.
ZxFootstepSound ComputeFootstepSound(ZxFootstepState &state, bool hasGenericSound);

// [Doruk-Aksoy] A pawn's top speed under a constant move, in map units a tic: Doom's move tables are 32nds of a unit a tic, and friction keeps 1 - frictionLoss of the speed.
double ComputeSteadyMoveSpeed(double move, double moveFactor, double frictionLoss);

// [Doruk-Aksoy] A remote pawn's walking and running, judged from its speed since a client has no other player's input.
struct ZxRemoteStride
{
	bool moving;
	bool running;
};
ZxRemoteStride ComputeRemoteStride(double speed, double prevSpeed, double walkTop, double runTop);

// [Doruk-Aksoy] Whether a ticcmd runs: a move past the walk table's, which holds +speed and cl_run alike, where UZDoom reads BT_RUN.
bool ComputeCommandRunning(int forwardMove, int sideMove, int walkForward, int walkSide);
