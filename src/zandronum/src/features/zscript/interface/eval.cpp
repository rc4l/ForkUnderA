// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/zscript/interface/eval.h"

#include <cstring>

#include "dobject.h"
#include "features/zscript/compat/engine.h"
#include "features/zscript/compat/filesystem.h"
#include "features/zscript/computation/evalsource_compute.h"
#include "features/zscript/interface/loader.h"
#include "features/zscript/vm/vm.h"

namespace zs {

int EvalLumpSource::FindFullName(const char *n) const
{
	return stricmp(n, name.GetChars()) == 0 ? EvalLump : base->FindFullName(n);
}

int EvalLumpSource::Container(int lump) const
{
	return lump == EvalLump ? EvalLump : base->Container(lump);
}

int EvalLumpSource::Length(int lump) const
{
	return lump == EvalLump ? int(text.size()) : base->Length(lump);
}

void EvalLumpSource::Read(int lump, void *dest) const
{
	if (lump == EvalLump) memcpy(dest, text.data(), text.size());
	else base->Read(lump, dest);
}

FString EvalLumpSource::FullName(int lump) const
{
	return lump == EvalLump ? name : base->FullName(lump);
}

std::vector<int> EvalLumpSource::ScriptRoots() const
{
	return base->ScriptRoots();
}

FString EvalLumpSource::ContainerName(int container) const
{
	return container == EvalLump ? FString("fua_zs_eval") : base->ContainerName(container);
}

static unsigned EvalSerial;

bool EvalLine(const char *line)
{
	const std::string className = ComputeEvalClassName(EvalSerial++);
	EvalLumpSource lumps;
	lumps.base = GetLumpSource();
	lumps.name = (className + ".zs").c_str();
	lumps.text = ComputeEvalSource(line, className);
	SetLumpSource(&lumps);
	int errors;
	try
	{
		errors = CompileScriptLump(EvalLump);
		if (errors > 0) DiscardScriptFunctions();
		else errors = BuildScriptFunctions();
	}
	catch (CRecoverableError &err)
	{
		Printf(TEXTCOLOR_RED "%s\n", err.GetMessage());
		DiscardScriptFunctions();
		errors = 1;
	}
	SetLumpSource(lumps.base);
	if (errors > 0) return false;

	VMFunction *run = PClass::FindFunction(FName(className.c_str()), FName("Run"));
	try
	{
		VMCall(run, nullptr, 0, nullptr, 0);
	}
	catch (CVMAbortException &err)
	{
		err.MaybePrintMessage();
		Printf("%s", err.stacktrace.GetChars());
		return false;
	}
	return true;
}

} // namespace zs
