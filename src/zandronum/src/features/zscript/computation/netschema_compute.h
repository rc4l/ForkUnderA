// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Which script fields replicate and to whom: the audiences ui reads give, a FUANET lump's rules over them, and the hash both ends of a connection compare.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace zs {

// [rc4l] A field's audience, as the snapshot's channel takes it, or none for a field that stays on the server.
enum NetAudience : uint8_t
{
	NetAudience_All = 0,
	NetAudience_Owner = 1,
	NetAudience_None = 2,
};

// [rc4l] Two reads of one field: one through any actor but the console player's reaches everyone, so it wins.
uint8_t ComputeNetAudienceMerge(uint8_t a, uint8_t b);

// [rc4l] One FUANET line: "Class.field all|owner|none".
struct NetFieldRule
{
	std::string cls;
	std::string field;
	uint8_t audience = NetAudience_All;
};

// [rc4l] A FUANET lump's rules, with a line for each it cannot read, "//" starting a comment.
std::vector<NetFieldRule> ComputeNetFieldRules(const std::string &text, std::vector<std::string> &problems);

// [rc4l] The schema's hash, over its lines ("Class.field type audience") in any order, 0 for none.
uint32_t ComputeNetSchemaHash(std::vector<std::string> lines);

} // namespace zs
