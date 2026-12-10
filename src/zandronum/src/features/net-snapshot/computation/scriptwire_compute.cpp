// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Script fields on the wire (scriptwire_compute.h).
#include "scriptwire_compute.h"

#include <cstring>

namespace zx { namespace netsnapshot {

void ComputeWirePutVarint(std::string &out, uint64_t value)
{
	while (value >= 0x80)
	{
		out.push_back((char)(uint8_t)(value | 0x80));
		value >>= 7;
	}
	out.push_back((char)(uint8_t)value);
}

bool ComputeWireGetVarint(const uint8_t *p, size_t len, size_t &at, uint64_t &value)
{
	value = 0;
	for (unsigned shift = 0; shift < 64; shift += 7)
	{
		if (at >= len) return false;
		const uint8_t b = p[at++];
		value |= (uint64_t)(b & 0x7F) << shift;
		if ((b & 0x80) == 0) return true;
	}
	return false;
}

uint64_t ComputeWireZigzag(int64_t value)
{
	return ((uint64_t)value << 1) ^ (uint64_t)(value >> 63);
}

int64_t ComputeWireUnzigzag(uint64_t value)
{
	return (int64_t)(value >> 1) ^ -(int64_t)(value & 1);
}

void ComputeWirePutFloat(std::string &out, double value)
{
	const float f = (float)value;
	uint32_t bits = 0;
	memcpy(&bits, &f, sizeof(bits));
	for (int i = 0; i < 4; i++) out.push_back((char)(uint8_t)(bits >> (8 * i)));
}

bool ComputeWireGetFloat(const uint8_t *p, size_t len, size_t &at, double &value)
{
	if (len < at + 4) return false;
	uint32_t bits = 0;
	for (int i = 0; i < 4; i++) bits |= (uint32_t)p[at + i] << (8 * i);
	at += 4;
	float f = 0;
	memcpy(&f, &bits, sizeof(f));
	value = f;
	return true;
}

void ComputeWirePutText(std::string &out, const std::string &text)
{
	const size_t n = text.size() < SCRIPT_TEXT_MAX ? text.size() : SCRIPT_TEXT_MAX;
	ComputeWirePutVarint(out, n);
	out.append(text, 0, n);
}

bool ComputeWireGetText(const uint8_t *p, size_t len, size_t &at, std::string &text)
{
	uint64_t n = 0;
	if (!ComputeWireGetVarint(p, len, at, n) || n > SCRIPT_TEXT_MAX || len - at < n) return false;
	text.assign((const char *)p + at, (size_t)n);
	at += (size_t)n;
	return true;
}

std::string ComputeScriptPayload(bool object, uint32_t objectId, uint64_t mask, const std::vector<std::string> &values, size_t cap, uint64_t &fitted)
{
	// [rc4l] The head is sized by the whole mask, which no subset of it outgrows.
	std::string head;
	if (object) ComputeWirePutVarint(head, objectId);
	std::string maskBytes;
	ComputeWirePutVarint(maskBytes, mask);
	size_t room = cap > head.size() + maskBytes.size() ? cap - head.size() - maskBytes.size() : 0;
	fitted = 0;
	std::string body;
	for (size_t f = 0; f < values.size() && f < SCRIPT_FIELDS_MAX; f++)
	{
		if ((mask & (1ull << f)) == 0 || values[f].size() > room) continue;
		fitted |= 1ull << f;
		body += values[f];
		room -= values[f].size();
	}
	if (fitted == 0) return std::string();
	ComputeWirePutVarint(head, fitted);
	return head + body;
}

bool ComputeScriptPayloadHead(const uint8_t *p, size_t len, bool object, uint32_t &objectId, uint64_t &mask, size_t &at)
{
	at = 0;
	objectId = 0;
	uint64_t id = 0;
	if (object && (!ComputeWireGetVarint(p, len, at, id) || id > 0xFFFFFFFFull)) return false;
	objectId = (uint32_t)id;
	return ComputeWireGetVarint(p, len, at, mask);
}

}} // namespace zx::netsnapshot
