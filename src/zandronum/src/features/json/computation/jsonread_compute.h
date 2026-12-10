// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] A JSON document read into values, for lumps written as JSON (ID24's interlevel, and the like).

#ifndef ZX_JSONREAD_COMPUTE_H
#define ZX_JSONREAD_COMPUTE_H

#include <string>
#include <utility>
#include <vector>

namespace zx { namespace json {

// [Doruk-Aksoy] One JSON value: null, true or false, a number, a string, an array or an object, its members in the document's order.
struct JsonValue
{
	enum class Kind { Null, Bool, Number, String, Array, Object };

	Kind kind = Kind::Null;
	bool boolean = false;
	double number = 0;
	std::string text;
	std::vector<JsonValue> items;
	std::vector<std::pair<std::string, JsonValue>> members;

	// [rc4l] Defined in the .cpp, where JsonValue is complete: at C++20 an inline one makes libstdc++ destroy a pair of the type still being declared.
	JsonValue();
	JsonValue(const JsonValue &other);
	JsonValue(JsonValue &&other) noexcept;
	JsonValue &operator=(const JsonValue &other);
	JsonValue &operator=(JsonValue &&other) noexcept;
	~JsonValue();

	// [Doruk-Aksoy] The member named key, the first if it repeats, or null when this is no object or has none.
	const JsonValue *Find(const std::string &key) const;
};

// [Doruk-Aksoy] How deep arrays and objects may nest before a document is refused, so a hostile lump cannot exhaust the stack.
const int kJsonMaxDepth = 64;

// [Doruk-Aksoy] Reads one JSON document into out; false with error naming the line and the reason for anything that is not exactly one valid value.
bool ComputeJsonParse(const std::string &text, JsonValue &out, std::string &error);

// [Doruk-Aksoy] A member's string, or empty when it is missing or no string.
std::string ComputeJsonString(const JsonValue &obj, const char *key);

// [Doruk-Aksoy] A member's number, or 0 when it is missing or no number.
double ComputeJsonNumber(const JsonValue &obj, const char *key);

// [Doruk-Aksoy] The array under key, or null when the key is missing, null or no array.
const JsonValue *ComputeJsonArray(const JsonValue &obj, const char *key);

// [Doruk-Aksoy] A member's boolean, or fallback when it is missing or no boolean.
bool ComputeJsonBool(const JsonValue &obj, const char *key, bool fallback);

// [Doruk-Aksoy] The number under key into out; false when it is missing or no number.
bool ComputeJsonHasNumber(const JsonValue &obj, const char *key, double &out);

// [Doruk-Aksoy] Whether key is missing or null, as ID24 lumps allow for a part they do not have.
bool ComputeJsonAbsent(const JsonValue &obj, const char *key);

// [Doruk-Aksoy] An ID24 JSON lump's data object when its type is type and its version 1.x, else null.
const JsonValue *ComputeJsonLumpData(const JsonValue &doc, const char *type);

}} // namespace zx::json

#endif // ZX_JSONREAD_COMPUTE_H
