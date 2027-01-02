// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/property-constants/computation/propertyconstants_compute.h"

#include <cstddef>

namespace zx
{

const char *ComputePropertyConstantProblem(PropertyConstantKind kind)
{
	switch (kind)
	{
	case PropertyConstantKind::Missing:
		return "is not a known constant";
	case PropertyConstantKind::NotConstant:
		return "is not a constant";
	case PropertyConstantKind::Float:
		return "is a float constant, where an integer is needed";
	case PropertyConstantKind::Int:
		break;
	}
	return NULL;
}

bool ComputeIsEmptyPropertyNumber(const char *text)
{
	return text[0] == '\0';
}

} // namespace zx
