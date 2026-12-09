// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_DECORATEUZDOOM_CLIENTSIDE_H
#define ZX_DECORATEUZDOOM_CLIENTSIDE_H

#include "dobject.h"
#include "dthinker.h"
#include "features/decorate-uzdoom/computation/clientside_compute.h"

class AActor;
struct FActorInfo;

namespace zx { namespace decorateuzdoom {

// [Doruk-Aksoy] uzdoom@f7e62a8cd6: whether an object is client-side, which +CLIENTSIDE gives a class's actors.
inline bool IsClientSide(const DObject *obj)
{
	return obj != NULL && (obj->ObjectFlags & OF_ClientSide) != 0;
}

// [Doruk-Aksoy] Whether a class's actors are client-side.
bool IsClientSideClass(const PClass *cls);

// [Doruk-Aksoy] The thinkers of T on one side of the world: UZDoom keeps client-side ones in a list of their own, so a world caller never meets them.
template<class T> class TSideIterator : public TThinkerIterator<T>
{
public:
	explicit TSideIterator(bool clientSide) : TThinkerIterator<T>(), ClientSide(clientSide)
	{
	}
	T *Next()
	{
		T *found;
		while ((found = TThinkerIterator<T>::Next()) != NULL && !ComputeOnCallersSide(IsClientSide(found), ClientSide))
		{
		}
		return found;
	}

private:
	bool ClientSide;
};

// [Doruk-Aksoy] A finished DECORATE class: a client-side one is CLIENTSIDEONLY, so the server never spawns it and each client spawns its own.
void FinishClientSideClass(PClass *cls);

// [Doruk-Aksoy] uzdoom@1c3d7f4e99: whether replacement may replace replacee, printing UZDoom's refusal when it may not.
bool ReplacementAllowed(const FActorInfo *replacee, const FActorInfo *replacement);

}} // namespace zx::decorateuzdoom

#endif // ZX_DECORATEUZDOOM_CLIENTSIDE_H
