// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
#ifndef ZX_INTERPOLATION_RETIRE_COMPUTE_H
#define ZX_INTERPOLATION_RETIRE_COMPUTE_H

namespace zx { namespace interpolation {

// [Doruk-Aksoy] Whether a tic's start retires an interpolation: no thinker holds it and the tic before moved nothing, so its last step has been drawn.
bool ComputeRetiresAtTic(int refcount, bool movedLastTic);

// [Doruk-Aksoy] Whether letting go of the last reference retires it at once: on a server, which draws nothing and runs no tic's sweep, or when forced, by a mover that jumps to its end in one tic.
bool ComputeRetiresOnRelease(int refcount, bool server, bool force);

// [MGOOOOOO] Whether a floor at plane distance `at` gets to `dest` in one tic, or was sent the way that leads from it and so is put there at once.
template <typename T>
bool ComputeFloorInstant(int direction, T speed, T at, T dest)
{
	return (direction > 0 && dest > at) || (direction < 0 && dest < at) || speed >= (dest > at ? dest - at : at - dest);
}

// [MGOOOOOO] The same for a ceiling at `at`, whose way leads down to `bottom` or up to `top`.
template <typename T>
bool ComputeCeilingInstant(int direction, T speed, T at, T bottom, T top)
{
	return speed >= (direction < 0 ? at - bottom : top - at);
}

}} // namespace zx::interpolation

#endif
