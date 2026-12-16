// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
#ifndef ZX_INTERPOLATION_RETIRE_COMPUTE_H
#define ZX_INTERPOLATION_RETIRE_COMPUTE_H

namespace zx { namespace interpolation {

// [Doruk-Aksoy] Whether a tic's start retires an interpolation: no thinker holds it and the tic before moved nothing, so its last step has been drawn.
bool ComputeRetiresAtTic(int refcount, bool movedLastTic);

// [Doruk-Aksoy] Whether letting go of the last reference retires it at once, which only a server does, since it draws nothing and runs no tic's sweep.
bool ComputeRetiresOnRelease(int refcount, bool server);

}} // namespace zx::interpolation

#endif
