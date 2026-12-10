// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/zscript/computation/fieldsjson_compute.h"

#include <cmath>
#include <cstdio>
#include "features/json/computation/json_compute.h"

namespace zs {

std::string ComputeFieldsJson(const std::vector<FieldValues> &fields)
{
	std::string out = "{";
	for (size_t i = 0; i < fields.size(); i++)
	{
		if (i > 0) out += ",";
		out += zx::json::ComputeJsonQuoted(fields[i].name) + ":[";
		for (size_t k = 0; k < fields[i].values.size(); k++) out += (k > 0 ? "," : "") + fields[i].values[k];
		out += "]";
	}
	return out + "}";
}

std::string ComputeJsonNumber(double value)
{
	if (!std::isfinite(value)) return "null";
	char text[32];
	if (value == std::floor(value) && std::fabs(value) < 9007199254740992.0) std::snprintf(text, sizeof(text), "%.0f", value);
	else std::snprintf(text, sizeof(text), "%.17g", value);
	return text;
}

} // namespace zs
