// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Script fields on the wire: variable-length integers, 32-bit floats, capped text, and a script event's payload of an object's id, a field mask and the fields' values.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace zx { namespace netsnapshot {

// [rc4l] The most bytes of text a script field sends, the rest cut.
constexpr size_t SCRIPT_TEXT_MAX = 127;

// [rc4l] The most fields a class replicates, one bit each in an event's mask.
constexpr size_t SCRIPT_FIELDS_MAX = 64;

// [rc4l] Seven bits a byte, the top bit saying another follows.
void ComputeWirePutVarint(std::string &out, uint64_t value);
bool ComputeWireGetVarint(const uint8_t *p, size_t len, size_t &at, uint64_t &value);

// [rc4l] A signed value folded so a small negative one takes as few bytes as a small positive one.
uint64_t ComputeWireZigzag(int64_t value);
int64_t ComputeWireUnzigzag(uint64_t value);

// [rc4l] A float or double as the four bytes of a 32-bit float.
void ComputeWirePutFloat(std::string &out, double value);
bool ComputeWireGetFloat(const uint8_t *p, size_t len, size_t &at, double &value);

// [rc4l] Text behind its length, cut at SCRIPT_TEXT_MAX bytes.
void ComputeWirePutText(std::string &out, const std::string &text);
bool ComputeWireGetText(const uint8_t *p, size_t len, size_t &at, std::string &text);

// [rc4l] A script event's payload: an object's id when it is one, the mask of the fields it carries, then their values in field order, as many of mask's fields as fit in cap bytes, which fitted says.
std::string ComputeScriptPayload(bool object, uint32_t objectId, uint64_t mask, const std::vector<std::string> &values, size_t cap, uint64_t &fitted);

// [rc4l] A payload's head: the object's id when it carries one, the field mask, and where the values start; false when it is cut short.
bool ComputeScriptPayloadHead(const uint8_t *p, size_t len, bool object, uint32_t &objectId, uint64_t &mask, size_t &at);

}} // namespace zx::netsnapshot
