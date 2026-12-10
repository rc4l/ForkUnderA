// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/json/computation/jsonread_compute.h"

#include <cmath>
#include <cstddef>

namespace zx { namespace json {

JsonValue::JsonValue() = default;
JsonValue::JsonValue(const JsonValue &other) = default;
JsonValue::JsonValue(JsonValue &&other) noexcept = default;
JsonValue &JsonValue::operator=(const JsonValue &other) = default;
JsonValue &JsonValue::operator=(JsonValue &&other) noexcept = default;
JsonValue::~JsonValue() = default;

const JsonValue *JsonValue::Find(const std::string &key) const
{
	if (kind != Kind::Object) return nullptr;
	for (const auto &m : members)
		if (m.first == key) return &m.second;
	return nullptr;
}

namespace {

// [Doruk-Aksoy] A recursive-descent reader over one document, its failure the first reason it met.
struct Reader
{
	const std::string &s;
	size_t pos = 0;
	std::string error;

	explicit Reader(const std::string &text) : s(text) {}

	bool Fail(const std::string &why)
	{
		int line = 1;
		for (size_t i = 0; i < pos && i < s.size(); i++)
			if (s[i] == '\n') line++;
		error = "line " + std::to_string(line) + ": " + why;
		return false;
	}

	void SkipSpace()
	{
		while (pos < s.size() && (s[pos] == ' ' || s[pos] == '\t' || s[pos] == '\n' || s[pos] == '\r')) pos++;
	}

	bool Word(const char *word, size_t len)
	{
		if (s.compare(pos, len, word) != 0) return Fail(std::string("expected ") + word);
		pos += len;
		return true;
	}

	static void AppendUtf8(std::string &out, unsigned long cp)
	{
		if (cp < 0x80) out += (char)cp;
		else if (cp < 0x800) { out += (char)(0xC0 | (cp >> 6)); out += (char)(0x80 | (cp & 0x3F)); }
		else if (cp < 0x10000) { out += (char)(0xE0 | (cp >> 12)); out += (char)(0x80 | ((cp >> 6) & 0x3F)); out += (char)(0x80 | (cp & 0x3F)); }
		else { out += (char)(0xF0 | (cp >> 18)); out += (char)(0x80 | ((cp >> 12) & 0x3F)); out += (char)(0x80 | ((cp >> 6) & 0x3F)); out += (char)(0x80 | (cp & 0x3F)); }
	}

	bool Hex4(unsigned long &cp)
	{
		if (pos + 4 > s.size()) return Fail("a \\u escape needs four hex digits");
		cp = 0;
		for (int i = 0; i < 4; i++)
		{
			const char c = s[pos++];
			int v;
			if (c >= '0' && c <= '9') v = c - '0';
			else if (c >= 'a' && c <= 'f') v = c - 'a' + 10;
			else if (c >= 'A' && c <= 'F') v = c - 'A' + 10;
			else return Fail("a \\u escape needs four hex digits");
			cp = cp * 16 + (unsigned long)v;
		}
		return true;
	}

	bool String(std::string &out)
	{
		pos++;	// the opening quote
		while (true)
		{
			if (pos >= s.size()) return Fail("a string never ends");
			const char c = s[pos++];
			if (c == '"') return true;
			if ((unsigned char)c < 0x20) { pos--; return Fail("a control character inside a string"); }	// [Doruk-Aksoy] the error names the line the character is on
			if (c != '\\') { out += c; continue; }
			if (pos >= s.size()) return Fail("a string never ends");
			const char e = s[pos++];
			switch (e)
			{
			case '"': out += '"'; break;
			case '\\': out += '\\'; break;
			case '/': out += '/'; break;
			case 'b': out += '\b'; break;
			case 'f': out += '\f'; break;
			case 'n': out += '\n'; break;
			case 'r': out += '\r'; break;
			case 't': out += '\t'; break;
			case 'u':
			{
				unsigned long cp;
				if (!Hex4(cp)) return false;
				if (cp >= 0xD800 && cp <= 0xDBFF)
				{
					unsigned long low;
					if (s.compare(pos, 2, "\\u") != 0) return Fail("a high surrogate without its low half");
					pos += 2;
					if (!Hex4(low)) return false;
					if (low < 0xDC00 || low > 0xDFFF) return Fail("a high surrogate without its low half");
					cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
				}
				else if (cp >= 0xDC00 && cp <= 0xDFFF) return Fail("a low surrogate on its own");
				AppendUtf8(out, cp);
				break;
			}
			default: return Fail(std::string("an unknown escape \\") + e);
			}
		}
	}

	bool Digits()
	{
		const size_t start = pos;
		while (pos < s.size() && s[pos] >= '0' && s[pos] <= '9') pos++;
		return pos > start;
	}

	// [Doruk-Aksoy] Read by hand rather than strtod, whose decimal point follows the C locale.
	bool Number(double &out)
	{
		const bool negative = s[pos] == '-';
		if (negative) pos++;
		const size_t intStart = pos;
		if (!Digits()) return Fail("a number needs digits");
		if (s[intStart] == '0' && pos - intStart > 1) return Fail("a number with a leading zero");
		double value = 0;
		for (size_t i = intStart; i < pos; i++) value = value * 10 + (s[i] - '0');
		if (pos < s.size() && s[pos] == '.')
		{
			pos++;
			const size_t fracStart = pos;
			if (!Digits()) return Fail("a number's fraction needs digits");
			double scale = 0.1;
			for (size_t i = fracStart; i < pos; i++, scale /= 10) value += (s[i] - '0') * scale;
		}
		if (pos < s.size() && (s[pos] == 'e' || s[pos] == 'E'))
		{
			pos++;
			bool expNegative = false;
			if (pos < s.size() && (s[pos] == '+' || s[pos] == '-')) expNegative = s[pos++] == '-';
			const size_t expStart = pos;
			if (!Digits()) return Fail("a number's exponent needs digits");
			int exponent = 0;
			for (size_t i = expStart; i < pos && exponent < 10000; i++) exponent = exponent * 10 + (s[i] - '0');
			value *= std::pow(10.0, expNegative ? -exponent : exponent);
		}
		out = negative ? -value : value;
		return true;
	}

	bool Value(JsonValue &out, int depth)
	{
		SkipSpace();
		if (pos >= s.size()) return Fail("a value was expected");
		const char c = s[pos];
		if (c == '{' || c == '[')
		{
			if (depth >= kJsonMaxDepth) return Fail("nested too deep");
			return c == '{' ? Object(out, depth + 1) : Array(out, depth + 1);
		}
		if (c == '"') { out.kind = JsonValue::Kind::String; return String(out.text); }
		if (c == 't') { out.kind = JsonValue::Kind::Bool; out.boolean = true; return Word("true", 4); }
		if (c == 'f') { out.kind = JsonValue::Kind::Bool; out.boolean = false; return Word("false", 5); }
		if (c == 'n') { out.kind = JsonValue::Kind::Null; return Word("null", 4); }
		if (c == '-' || (c >= '0' && c <= '9')) { out.kind = JsonValue::Kind::Number; return Number(out.number); }
		return Fail(std::string("unexpected '") + c + "'");
	}

	bool Array(JsonValue &out, int depth)
	{
		out.kind = JsonValue::Kind::Array;
		pos++;
		SkipSpace();
		if (pos < s.size() && s[pos] == ']') { pos++; return true; }
		while (true)
		{
			out.items.emplace_back();
			if (!Value(out.items.back(), depth)) return false;
			SkipSpace();
			if (pos >= s.size()) return Fail("an array never ends");
			if (s[pos] == ']') { pos++; return true; }
			if (s[pos++] != ',') return Fail("expected ',' or ']' in an array");
		}
	}

	bool Object(JsonValue &out, int depth)
	{
		out.kind = JsonValue::Kind::Object;
		pos++;
		SkipSpace();
		if (pos < s.size() && s[pos] == '}') { pos++; return true; }
		while (true)
		{
			SkipSpace();
			if (pos >= s.size() || s[pos] != '"') return Fail("an object's key must be a string");
			std::string key;
			if (!String(key)) return false;
			SkipSpace();
			if (pos >= s.size() || s[pos] != ':') return Fail("expected ':' after a key");
			pos++;
			out.members.emplace_back(key, JsonValue());
			if (!Value(out.members.back().second, depth)) return false;
			SkipSpace();
			if (pos >= s.size()) return Fail("an object never ends");
			if (s[pos] == '}') { pos++; return true; }
			if (s[pos++] != ',') return Fail("expected ',' or '}' in an object");
		}
	}
};

} // namespace

bool ComputeJsonParse(const std::string &text, JsonValue &out, std::string &error)
{
	Reader r(text);
	out = JsonValue();
	if (!r.Value(out, 0)) { error = r.error; return false; }
	r.SkipSpace();
	if (r.pos != text.size()) { r.Fail("text after the document"); error = r.error; return false; }
	error.clear();
	return true;
}

std::string ComputeJsonString(const JsonValue &obj, const char *key)
{
	const JsonValue *v = obj.Find(key);
	return v != nullptr && v->kind == JsonValue::Kind::String ? v->text : std::string();
}

double ComputeJsonNumber(const JsonValue &obj, const char *key)
{
	const JsonValue *v = obj.Find(key);
	return v != nullptr && v->kind == JsonValue::Kind::Number ? v->number : 0;
}

const JsonValue *ComputeJsonArray(const JsonValue &obj, const char *key)
{
	const JsonValue *v = obj.Find(key);
	return v != nullptr && v->kind == JsonValue::Kind::Array ? v : nullptr;
}

bool ComputeJsonBool(const JsonValue &obj, const char *key, bool fallback)
{
	const JsonValue *v = obj.Find(key);
	return v != nullptr && v->kind == JsonValue::Kind::Bool ? v->boolean : fallback;
}

bool ComputeJsonHasNumber(const JsonValue &obj, const char *key, double &out)
{
	const JsonValue *v = obj.Find(key);
	if (v == nullptr || v->kind != JsonValue::Kind::Number) return false;
	out = v->number;
	return true;
}

bool ComputeJsonAbsent(const JsonValue &obj, const char *key)
{
	const JsonValue *v = obj.Find(key);
	return v == nullptr || v->kind == JsonValue::Kind::Null;
}

const JsonValue *ComputeJsonLumpData(const JsonValue &doc, const char *type)
{
	if (ComputeJsonString(doc, "type") != type || ComputeJsonString(doc, "version").compare(0, 2, "1.") != 0) return nullptr;
	const JsonValue *data = doc.Find("data");
	return data != nullptr && data->kind == JsonValue::Kind::Object ? data : nullptr;
}

}} // namespace zx::json
