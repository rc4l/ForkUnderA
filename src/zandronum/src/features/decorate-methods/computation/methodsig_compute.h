// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_METHODSIG_COMPUTE_H
#define ZX_METHODSIG_COMPUTE_H

#include <cstddef>
#include <string>
#include <vector>

namespace zx { namespace decoratemethods {

// [Doruk-Aksoy] What a parameter or a result of a UZDoom declaration holds, as DECORATE sees it.
enum MethodKind
{
	kKindVoid,
	kKindBool,
	kKindInt,
	kKindFloat,
	kKindName,
	kKindString,
	kKindSound,
	kKindColor,
	kKindStateLabel,
	kKindClass,	// [Doruk-Aksoy] class<T>, T in typeName.
	kKindObject,	// [Doruk-Aksoy] An Actor or one of its kin (Inventory, ...), its class in typeName.
	kKindState,
	kKindVector,
	kKindOther,	// [Doruk-Aksoy] Anything else: uint, a struct, a Line, PlayerInfo, a function pointer.
};

// [Doruk-Aksoy] How a parameter's default is written.
enum DefaultKind
{
	kDefaultNone,
	kDefaultNumber,	// [Doruk-Aksoy] A number, true or false, in number.
	kDefaultText,	// [Doruk-Aksoy] A quoted string or name, in text.
	kDefaultNull,
	kDefaultConstant,	// [Doruk-Aksoy] A constant's name, such as ATTN_NORM, in text.
	kDefaultOther,	// [Doruk-Aksoy] Anything else, such as a vector, in text.
};

// [Doruk-Aksoy] The most parameters a method of the tables may declare.
const unsigned kMaxMethodArgs = 12;

struct MethodParam
{
	MethodKind kind = kKindOther;
	std::string typeName;
	std::string name;
	bool out = false;
	DefaultKind defaultKind = kDefaultNone;
	double number = 0;
	std::string text;
};

struct MethodSignature
{
	bool ok = false;
	std::string error;
	MethodKind result = kKindVoid;
	std::string resultType;
	std::string name;
	std::vector<MethodParam> params;
};

// [Doruk-Aksoy] A UZDoom declaration as its .zs file writes it, such as "bool GiveInventory(class<Inventory> type, int amount, bool givecheat = false)".
MethodSignature ComputeMethodSignature(const std::string &declaration);

// [Doruk-Aksoy] The kind a UZDoom type name is, its class name in typeName for class<T> and objects.
MethodKind ComputeMethodKind(const std::string &type, std::string *typeName);

// [Doruk-Aksoy] Whether UZDoom's ParseParameter reads a parameter of this kind: anything else stops a DECORATE load.
bool ComputeKindIsPlain(MethodKind kind);

// [Doruk-Aksoy] Whether DECORATE may call it: every parameter with no default plain and no out parameter, as UZDoom's DECORATE allows.
bool ComputeCallableFromDecorate(const MethodSignature &sig);

// [Doruk-Aksoy] How many arguments DECORATE may pass: those before the first parameter it cannot read.
size_t ComputeMethodMaxArgs(const MethodSignature &sig);

// [Doruk-Aksoy] How many it must pass: the parameters with no default.
size_t ComputeMethodMinArgs(const MethodSignature &sig);

// [Doruk-Aksoy] Whether a call's argument at index is read as UZDoom's ParseParameter reads a word: a name, string, sound, colour or class.
bool ComputeArgumentIsWord(const MethodSignature &sig, size_t index);

}} // namespace zx::decoratemethods

#endif // ZX_METHODSIG_COMPUTE_H
