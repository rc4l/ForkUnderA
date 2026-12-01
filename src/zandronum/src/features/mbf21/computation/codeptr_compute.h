// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] MBF21 codepointer maths as UZDoom's mbf21.zs has it, where our port had followed DSDA or neither.

#ifndef ZX_CODEPTR_COMPUTE_H
#define ZX_CODEPTR_COMPUTE_H

namespace zx { namespace mbf21 {

struct Vel3 { double x, y, z; };

// [Doruk-Aksoy] A missile's velocity turned by an extra pitch (degrees, positive down) about its own: its speed kept, as UZDoom's Vel3DFromAngle(Speed, angle, pitch + PitchFromVel()).
Vel3 ComputeMbf21PitchedVelocity(double speed, double velx, double vely, double velz, double angleRad, double pitchDeg);

// [Doruk-Aksoy] The exact distance across the ground UZDoom's Distance2D measures.
double ComputeDistance2D(double dx, double dy);

}} // namespace zx::mbf21

#endif
