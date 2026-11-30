// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_MODELNORMAL_COMPUTE_H
#define ZX_MODELNORMAL_COMPUTE_H

namespace zx { namespace models {

// [Doruk-Aksoy] uzdoom@62afe5f0 i_modelvertexbuffer.h FModelVertex::SetNormal: each component times 512, held to -512..511, packed 10:10:10 with x lowest and nothing in the top two bits.
unsigned ComputePackNormal(float nx, float ny, float nz);

// [Doruk-Aksoy] A packed normal as the GPU reads a signed normalized 10:10:10 attribute, each component over 511 and held to -1, as the dynamic vertex shader decodes it.
void ComputeUnpackNormal(unsigned packed, float out[3]);

// [Doruk-Aksoy] A plain MD2 normal from tab_anorms.h (z up) put on the same axes as its positions (models.h's VX, VZ, VY), which UZDoom leaves unswapped.
void ComputeMd2Normal(const float in[3], float out[3]);

}} // namespace zx::models

#endif // ZX_MODELNORMAL_COMPUTE_H
