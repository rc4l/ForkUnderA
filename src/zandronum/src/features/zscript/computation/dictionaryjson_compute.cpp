// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/zscript/computation/dictionaryjson_compute.h"
#include "features/json/computation/json_compute.h"
#include "features/json/computation/jsonread_compute.h"

namespace zx { namespace zscript {

std::string ComputeDictionaryToJson(const DictionaryPairs &pairs)
{
	std::string out = "{";
	for (size_t i = 0; i < pairs.size(); i++)
	{
		if (i > 0) out += ",";
		out += json::ComputeJsonQuoted(pairs[i].first);
		out += ":";
		out += json::ComputeJsonQuoted(pairs[i].second);
	}
	out += "}";
	return out;
}

bool ComputeDictionaryFromJson(const std::string &text, DictionaryPairs &out, std::string &error)
{
	json::JsonValue doc;
	if (!json::ComputeJsonParse(text, doc, error))
	{
		error = "Dictionary is expected to be a JSON object.";
		return false;
	}
	if (doc.kind != json::JsonValue::Kind::Object)
	{
		error = "Dictionary is expected to be a JSON object.";
		return false;
	}
	for (const auto &member : doc.members)
	{
		if (member.second.kind != json::JsonValue::Kind::String)
		{
			error = "Dictionary value is expected to be a JSON string.";
			return false;
		}
		out.emplace_back(member.first, member.second.text);
	}
	return true;
}

}} // namespace zx::zscript
