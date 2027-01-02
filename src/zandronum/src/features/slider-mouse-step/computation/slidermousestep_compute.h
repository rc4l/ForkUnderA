// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] MENUDEF's fua_MouseStep: the values a slider lands on when it is dragged, apart from the step its arrow keys move by.

#ifndef ZX_SLIDERMOUSESTEP_COMPUTE_H
#define ZX_SLIDERMOUSESTEP_COMPUTE_H

namespace zx { namespace slidermousestep {

// [rc4l] The nearest multiple of step to dragged, or either end of the range when that is nearer; dragged itself for a step of 0.
double ComputeSliderMouseValue(double dragged, double min, double max, double step);

// [rc4l] The same for a slider that holds whole numbers.
int ComputeSliderMouseValueInt(int dragged, int min, int max, double step);

}} // namespace zx::slidermousestep

#endif // ZX_SLIDERMOUSESTEP_COMPUTE_H
