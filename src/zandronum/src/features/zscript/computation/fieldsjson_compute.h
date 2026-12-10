// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] An object's script fields as the bridge lists them: one JSON object of each field's name and the values its type flattens to.
#pragma once

#include <string>
#include <vector>

namespace zs {

// [rc4l] One field and its values in order, each already a JSON token.
struct FieldValues
{
	std::string name;
	std::vector<std::string> values;
};

// [rc4l] The fields as {"name":[values],...}, in the order given.
std::string ComputeFieldsJson(const std::vector<FieldValues> &fields);

// [rc4l] A number as JSON, whole numbers without a fraction so equal values print alike on every machine, and null for one JSON cannot hold.
std::string ComputeJsonNumber(double value);

} // namespace zs
