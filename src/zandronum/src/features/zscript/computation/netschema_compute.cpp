// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Which script fields replicate and to whom (netschema_compute.h).
#include "netschema_compute.h"

#include <algorithm>
#include <cctype>
#include <sstream>

namespace zs {

uint8_t ComputeNetAudienceMerge(uint8_t a, uint8_t b)
{
	return a < b ? a : b;
}

namespace {

std::string Lower(std::string s)
{
	for (char &c : s) c = (char)tolower((unsigned char)c);
	return s;
}

} // namespace

std::vector<NetFieldRule> ComputeNetFieldRules(const std::string &text, std::vector<std::string> &problems)
{
	std::vector<NetFieldRule> rules;
	std::istringstream in(text);
	std::string line;
	for (int number = 1; std::getline(in, line); number++)
	{
		const size_t comment = line.find("//");
		if (comment != std::string::npos) line.erase(comment);
		std::istringstream words(line);
		std::string name, audience, extra;
		if (!(words >> name)) continue;
		words >> audience;
		const size_t dot = name.find('.');
		const std::string a = Lower(audience);
		NetFieldRule rule;
		rule.audience = a == "all" ? NetAudience_All : a == "owner" ? NetAudience_Owner : NetAudience_None;
		if (dot == std::string::npos || dot == 0 || dot + 1 == name.size() || (a != "all" && a != "owner" && a != "none") || (words >> extra))
		{
			problems.push_back("line " + std::to_string(number) + ": " + line);
			continue;
		}
		rule.cls = name.substr(0, dot);
		rule.field = name.substr(dot + 1);
		rules.push_back(rule);
	}
	return rules;
}

uint32_t ComputeNetSchemaHash(std::vector<std::string> lines)
{
	if (lines.empty()) return 0;
	for (std::string &l : lines) l = Lower(l);
	std::sort(lines.begin(), lines.end());
	uint32_t h = 2166136261u;
	for (const std::string &l : lines)
	{
		for (unsigned char c : l) h = (h ^ c) * 16777619u;
		h = (h ^ '\n') * 16777619u;
	}
	return h == 0 ? 1 : h;
}

} // namespace zs
