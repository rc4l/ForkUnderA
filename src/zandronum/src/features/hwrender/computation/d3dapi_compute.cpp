// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/hwrender/computation/d3dapi_compute.h"

namespace zx { namespace hwrender {

std::string ComputeHlslAttribSemantic(unsigned location)
{
	return "ATTRIB" + std::to_string(location);
}

unsigned ComputeHlslShaderModel(BackendApi api)
{
	return api == kBackendApiD3D12 ? 51u : 50u;
}

}} // namespace zx::hwrender
