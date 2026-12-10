// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/zscript/interface/decoratecalls.h"
#include "features/zscript/core/types.h"

namespace zs {

VMFunction *(*BindThroughDecorate)(PContainerType *owner, FName name, PPrototype *proto, uint32_t varFlags) = nullptr;

ScriptArg ScriptArgOf(PType *type)
{
	if (type == TypeBool) return ScriptArg::Bool;
	if (type == TypeSound) return ScriptArg::Sound;
	if (type == TypeName) return ScriptArg::Name;
	if (type == TypeString) return ScriptArg::String;
	if (type == TypeStateLabel) return ScriptArg::StateLabel;
	if (type == TypeState) return ScriptArg::State;
	if (type == TypeColor) return ScriptArg::Color;
	if (type->isClassPointer()) return ScriptArg::Class;
	if (type->isFloat()) return ScriptArg::Float;
	if (type->isIntCompatible()) return ScriptArg::Int;
	return ScriptArg::Other;
}

ScriptResult ScriptResultOf(const PPrototype *proto)
{
	if (proto->ReturnTypes.Size() == 0) return ScriptResult::None;
	bool objects = true;
	for (PType *type : proto->ReturnTypes) objects = objects && type->isObjectPointer();
	if (objects) return ScriptResult::Objects;
	if (proto->ReturnTypes.Size() > 1) return ScriptResult::Other;
	const ScriptArg kind = ScriptArgOf(proto->ReturnTypes[0]);
	if (kind == ScriptArg::State) return ScriptResult::State;
	return kind == ScriptArg::Int || kind == ScriptArg::Bool ? ScriptResult::Value : ScriptResult::Other;
}

int ImplicitArgCount(uint32_t varFlags)
{
	return (varFlags & VARF_Action) ? 3 : (varFlags & VARF_Method) ? 1 : 0;
}

DecorateCallPlan DecoratePlan(const PPrototype *proto, uint32_t varFlags, const std::string &codes, const std::string &action)
{
	// [rc4l] An ellipsis stands in the prototype as a null type, its arguments of the last one's type unless the function takes any.
	std::vector<ScriptArg> args;
	bool ellipsis = false;
	for (unsigned i = ImplicitArgCount(varFlags); i < proto->ArgumentTypes.Size(); i++)
	{
		if (proto->ArgumentTypes[i] != nullptr) args.push_back(ScriptArgOf(proto->ArgumentTypes[i]));
		else ellipsis = true;
	}
	if (varFlags & VARF_VarArg) args.push_back(ScriptArg::Other);
	return ComputeDecorateCallPlan(args, ellipsis, ScriptResultOf(proto), codes, ComputeActionHandsBackActors(action));
}

} // namespace zs
