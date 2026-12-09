// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] ZScript's Dictionary as JSON text, in the shape UZDoom writes and reads it: one object of string values.
#ifndef ZX_DICTIONARYJSON_COMPUTE_H
#define ZX_DICTIONARYJSON_COMPUTE_H

#include <string>
#include <utility>
#include <vector>

namespace zx { namespace zscript {

typedef std::vector<std::pair<std::string, std::string>> DictionaryPairs;

// [rc4l] The pairs as one JSON object, keys and values as strings, in the order given.
std::string ComputeDictionaryToJson(const DictionaryPairs &pairs);

// [rc4l] The pairs a JSON object of string values holds; false with error saying why for anything else.
bool ComputeDictionaryFromJson(const std::string &text, DictionaryPairs &out, std::string &error);

}} // namespace zx::zscript

#endif // ZX_DICTIONARYJSON_COMPUTE_H
