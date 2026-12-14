// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_METHODS_COMPUTE_H
#define ZX_METHODS_COMPUTE_H

namespace zx { namespace decoratemethods {

// [Doruk-Aksoy] uzdoom P_CheckFov: whether a target at angleTo degrees is within fov degrees of yaw either way, a fov of 0 or less keeping all.
bool ComputeInFov(double angleTo, double yaw, double fov);

// [Doruk-Aksoy] uzdoom RoughBlockCheck's frontonly: whether a target dx, dy from the searcher is on the side its frontline keeps, as UZDoom's divline (-sin, -cos) has it.
bool ComputeRoughFrontKeeps(double dx, double dy, double yaw);

}} // namespace zx::decoratemethods

#endif // ZX_METHODS_COMPUTE_H
