// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The binding registry's rules: which natives of FUA's script library NetsafeZScript refuses, and which stubs are cosmetic.
#pragma once

namespace zs {

// [rc4l] The tracker's statuses for a native, spelled as its rows spell them.
enum class NativeStatus
{
	Bound,
	StubCosmetic,
	StubGameplay,
	Refused,
};

// [rc4l] One rule: an owner, a name that is exact, "*" for every native of the owner, or a prefix ending in "*", and the status it gives.
struct NativeRule
{
	const char *owner;
	const char *name;
	NativeStatus status;
};

// [rc4l] The rules in the order they are tried, and how many there are.
const NativeRule *ComputeNativeRules(int &count);

// [rc4l] Whether a rule's name pattern takes the native's name, case aside.
bool ComputeRuleMatches(const NativeRule &rule, const char *owner, const char *name);

// [rc4l] A native's status: refused when a rule refuses it, bound or not, then bound when FUA exports it, then a stub, cosmetic in ui scope or by rule.
NativeStatus ComputeNativeStatus(const char *owner, const char *name, bool exported, bool uiScope);

// [rc4l] The status as the tracker spells it.
const char *ComputeNativeStatusName(NativeStatus status);

} // namespace zs
