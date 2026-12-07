// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Whether a shader's SPIR-V goes through SPIRV-Tools' optimizer, about 93% of a compile on Vulkan with no GPU time saved, since the driver optimizes it again when it makes the pipeline.

#ifndef ZX_HWRENDER_SPIRVOPTIMIZE_COMPUTE_H
#define ZX_HWRENDER_SPIRVOPTIMIZE_COMPUTE_H

namespace zx { namespace hwrender {

// [Doruk-Aksoy] The device a shader's SPIR-V is made for.
enum class SpirvDevice { Vulkan, OpenGL, WebGPU, Direct3D };

// [Doruk-Aksoy] fua_dg_spirv_optimize's `setting`: 1 always, 0 never, anything else (the default) only on WebGPU, and never on OpenGL or Direct3D, whose translated text the optimizer's inlining grows (4.4 times on GL) for their own compiler to optimize again.
bool ComputeOptimizeSpirv(int setting, SpirvDevice device);

}} // namespace zx::hwrender

#endif // ZX_HWRENDER_SPIRVOPTIMIZE_COMPUTE_H
