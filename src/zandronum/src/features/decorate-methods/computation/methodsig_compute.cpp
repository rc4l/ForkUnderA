// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-methods/computation/methodsig_compute.h"

#include <cctype>
#include <cstdlib>

namespace zx { namespace decoratemethods {

namespace {

std::string Trim(const std::string &s)
{
	size_t b = 0, e = s.size();
	while (b < e && std::isspace(static_cast<unsigned char>(s[b])))
		b++;
	while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1])))
		e--;
	return s.substr(b, e - b);
}

std::string Lower(std::string s)
{
	for (char &c : s)
		c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
	return s;
}

// [Doruk-Aksoy] Splits on top-level commas, those outside <>, () and quotes.
std::vector<std::string> SplitTopLevel(const std::string &s)
{
	std::vector<std::string> parts;
	std::string cur;
	int depth = 0;
	char quote = 0;
	for (char c : s)
	{
		if (quote != 0)
		{
			if (c == quote)
				quote = 0;
		}
		else if (c == '"' || c == '\'')
			quote = c;
		else if (c == '<' || c == '(')
			depth++;
		else if (c == '>' || c == ')')
			depth--;
		else if (c == ',' && depth == 0)
		{
			parts.push_back(Trim(cur));
			cur.clear();
			continue;
		}
		cur += c;
	}
	if (!Trim(cur).empty())
		parts.push_back(Trim(cur));
	return parts;
}

bool IsIdentifierChar(char c)
{
	return std::isalnum(static_cast<unsigned char>(c)) || c == '_';
}

// [Doruk-Aksoy] A default's text read as a number, true, false, null, quoted text, a constant's name or anything else.
void ReadDefault(const std::string &text, MethodParam &p)
{
	const std::string lower = Lower(text);
	if (lower == "true" || lower == "false")
	{
		p.defaultKind = kDefaultNumber;
		p.number = lower == "true" ? 1 : 0;
		return;
	}
	if (lower == "null")
	{
		p.defaultKind = kDefaultNull;
		return;
	}
	if (text.size() >= 2 && (text[0] == '"' || text[0] == '\'') && text.back() == text[0])
	{
		p.defaultKind = kDefaultText;
		p.text = text.substr(1, text.size() - 2);
		return;
	}
	char *end = nullptr;
	const double v = std::strtod(text.c_str(), &end);
	if (end != text.c_str() && *end == '\0')
	{
		p.defaultKind = kDefaultNumber;
		p.number = v;
		return;
	}
	bool identifier = !text.empty() && !std::isdigit(static_cast<unsigned char>(text[0]));
	for (char c : text)
		identifier = identifier && IsIdentifierChar(c);
	p.defaultKind = identifier ? kDefaultConstant : kDefaultOther;
	p.text = text;
}

} // namespace

MethodKind ComputeMethodKind(const std::string &type, std::string *typeName)
{
	const std::string t = Trim(type);
	const std::string lower = Lower(t);
	if (typeName != nullptr)
		typeName->clear();
	if (lower == "void")
		return kKindVoid;
	if (lower == "bool")
		return kKindBool;
	if (lower == "int")
		return kKindInt;
	if (lower == "double" || lower == "float")
		return kKindFloat;
	if (lower == "name")
		return kKindName;
	if (lower == "string")
		return kKindString;
	if (lower == "sound")
		return kKindSound;
	if (lower == "color")
		return kKindColor;
	if (lower == "statelabel")
		return kKindStateLabel;
	if (lower == "state")
		return kKindState;
	if (lower == "vector2" || lower == "vector3")
		return kKindVector;
	if (lower.compare(0, 5, "class") == 0)
	{
		const size_t open = t.find('<'), close = t.rfind('>');
		if (typeName != nullptr)
			*typeName = open != std::string::npos && close != std::string::npos && close > open ? Trim(t.substr(open + 1, close - open - 1)) : "Object";
		return kKindClass;
	}
	if (lower == "actor" || lower == "inventory" || lower == "weapon" || lower == "playerpawn" || lower == "ammo" || lower == "basicarmor"
		|| lower == "hexenarmor" || lower == "powerup")
	{
		if (typeName != nullptr)
			*typeName = t;
		return kKindObject;
	}
	return kKindOther;
}

bool ComputeKindIsPlain(MethodKind kind)
{
	switch (kind)
	{
	case kKindBool: case kKindInt: case kKindFloat: case kKindName: case kKindString:
	case kKindSound: case kKindColor: case kKindStateLabel: case kKindClass:
		return true;
	default:
		return false;
	}
}

MethodSignature ComputeMethodSignature(const std::string &declaration)
{
	MethodSignature sig;
	const size_t open = declaration.find('(');
	const size_t close = declaration.rfind(')');
	if (open == std::string::npos || close == std::string::npos || close < open)
	{
		sig.error = "no parameter list";
		return sig;
	}
	const std::string head = Trim(declaration.substr(0, open));
	size_t nameStart = head.size();
	while (nameStart > 0 && IsIdentifierChar(head[nameStart - 1]))
		nameStart--;
	sig.name = head.substr(nameStart);
	if (sig.name.empty())
	{
		sig.error = "no name";
		return sig;
	}
	// [Doruk-Aksoy] A multi-return such as "bool, Actor" gives DECORATE its first value.
	const std::vector<std::string> results = SplitTopLevel(head.substr(0, nameStart));
	if (results.empty())
	{
		sig.error = "no result type";
		return sig;
	}
	sig.resultType = results[0];
	sig.result = ComputeMethodKind(results[0], nullptr);
	if (sig.result == kKindClass || sig.result == kKindObject)
		ComputeMethodKind(results[0], &sig.resultType);
	for (const std::string &part : SplitTopLevel(declaration.substr(open + 1, close - open - 1)))
	{
		if (Lower(part) == "void")
			continue;
		MethodParam p;
		const size_t eq = part.find('=');
		std::string decl = Trim(part.substr(0, eq));
		if (eq != std::string::npos)
			ReadDefault(Trim(part.substr(eq + 1)), p);
		const std::string lower = Lower(decl);
		if (lower.compare(0, 4, "out ") == 0 || lower.compare(0, 4, "ref ") == 0)
		{
			p.out = true;
			decl = Trim(decl.substr(4));
		}
		size_t split = decl.size();
		while (split > 0 && IsIdentifierChar(decl[split - 1]))
			split--;
		p.name = decl.substr(split);
		const std::string type = Trim(decl.substr(0, split));
		if (p.name.empty() || type.empty())
		{
			sig.error = "a parameter has no type or name: " + part;
			return sig;
		}
		p.kind = ComputeMethodKind(type, &p.typeName);
		sig.params.push_back(p);
	}
	sig.ok = true;
	return sig;
}

bool ComputeCallableFromDecorate(const MethodSignature &sig)
{
	if (!sig.ok)
		return false;
	for (const MethodParam &p : sig.params)
	{
		if (p.out || (p.defaultKind == kDefaultNone && !ComputeKindIsPlain(p.kind)))
			return false;
	}
	return true;
}

size_t ComputeMethodMaxArgs(const MethodSignature &sig)
{
	size_t n = 0;
	while (n < sig.params.size() && ComputeKindIsPlain(sig.params[n].kind) && !sig.params[n].out)
		n++;
	return n;
}

size_t ComputeMethodMinArgs(const MethodSignature &sig)
{
	size_t n = 0;
	for (size_t i = 0; i < sig.params.size(); i++)
	{
		if (sig.params[i].defaultKind == kDefaultNone)
			n = i + 1;
	}
	return n;
}

bool ComputeArgumentIsWord(const MethodSignature &sig, size_t index)
{
	if (index >= sig.params.size())
		return false;
	switch (sig.params[index].kind)
	{
	case kKindName: case kKindString: case kKindSound: case kKindColor: case kKindClass:
		return true;
	default:
		return false;
	}
}

}} // namespace zx::decoratemethods
