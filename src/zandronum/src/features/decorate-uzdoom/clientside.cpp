// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-uzdoom/clientside.h"

#include "actor.h"
#include "c_console.h"
#include "info.h"
#include "v_text.h"

namespace zx { namespace decorateuzdoom {

bool IsClientSideClass(const PClass *cls)
{
	return cls != NULL && cls->Defaults != NULL && IsClientSide((const DObject *)cls->Defaults);
}

void FinishClientSideClass(PClass *cls)
{
	AActor *defaults = (AActor *)cls->Defaults;
	const bool clientSideOnly = ComputeClassClientSideOnly(IsClientSide(defaults), IsClientSideClass(cls->ParentClass),
		(defaults->NetworkFlags & NETFL_CLIENTSIDEONLY) != 0);
	defaults->NetworkFlags = clientSideOnly ? (defaults->NetworkFlags | NETFL_CLIENTSIDEONLY) : (defaults->NetworkFlags & ~NETFL_CLIENTSIDEONLY);
}

bool ReplacementAllowed(const FActorInfo *replacee, const FActorInfo *replacement)
{
	if (ComputeReplacementAllowed(IsClientSideClass(replacee->Class), IsClientSideClass(replacement->Class)))
		return true;
	Printf(TEXTCOLOR_RED "Class %s tried to replace class %s with mismatched client-side handling which is not allowed\n",
		replacement->Class->TypeName.GetChars(), replacee->Class->TypeName.GetChars());
	return false;
}

}} // namespace zx::decorateuzdoom
