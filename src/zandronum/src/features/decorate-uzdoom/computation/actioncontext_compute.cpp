// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-uzdoom/computation/actioncontext_compute.h"

#include <cctype>

namespace zx { namespace decorateuzdoom {

namespace {

// [Doruk-Aksoy] Whether text is word, case ignored, a null text being no word.
bool SameWord(const char *text, const char *word)
{
	if (text == nullptr)
		return false;
	for (; *text != 0 && std::tolower(static_cast<unsigned char>(*text)) == std::tolower(static_cast<unsigned char>(*word)); text++, word++)
		;
	return *text == 0 && *word == 0;
}

} // namespace

ImplicitPointer ComputeImplicitPointer(const char *identifier)
{
	if (SameWord(identifier, "invoker"))
		return kImplicitInvoker;
	if (SameWord(identifier, "stateinfo"))
		return kImplicitStateInfo;
	return kImplicitNone;
}

StateInfoField ComputeStateInfoField(const char *member)
{
	if (SameWord(member, "mStateType"))
		return kStateInfoStateType;
	if (SameWord(member, "mPSPIndex"))
		return kStateInfoPSPIndex;
	return kStateInfoNone;
}

StateCallType ComputeStateCallType(bool psprite, bool chain)
{
	if (chain)
		return kStateCallChain;
	return psprite ? kStateCallPsprite : kStateCallActor;
}

ActionContext ComputeContextFor(const ActionContext &current, const void *self)
{
	if (self != nullptr && current.self == self)
		return current;
	ActionContext own = { self, self, nullptr, kStateCallActor, 0 };
	return own;
}

}} // namespace zx::decorateuzdoom
