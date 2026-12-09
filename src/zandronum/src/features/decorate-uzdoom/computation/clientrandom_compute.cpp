// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-uzdoom/computation/clientrandom_compute.h"

#include <cctype>

namespace zx { namespace decorateuzdoom {

namespace {

struct NamedRandom
{
	const char *name;
	RandomFunction function;
};

const NamedRandom kRandomNames[] = {
	{ "random", { kRandomInt, false } },
	{ "frandom", { kRandomFloat, false } },
	{ "random2", { kRandom2, false } },
	{ "randompick", { kRandomPick, false } },
	{ "frandompick", { kRandomFloatPick, false } },
	{ "crandom", { kRandomInt, true } },
	{ "cfrandom", { kRandomFloat, true } },
	{ "crandom2", { kRandom2, true } },
	{ "crandompick", { kRandomPick, true } },
	{ "cfrandompick", { kRandomFloatPick, true } },
};

bool SameName(const char *a, const char *b)
{
	for (; *a != 0 && std::tolower(static_cast<unsigned char>(*a)) == std::tolower(static_cast<unsigned char>(*b)); a++, b++)
		;
	return *a == 0 && *b == 0;
}

} // namespace

RandomFunction ComputeRandomFunction(const char *name)
{
	if (name != nullptr)
		for (const NamedRandom &entry : kRandomNames)
			if (SameName(name, entry.name))
				return entry.function;
	return { kRandomNone, false };
}

bool ComputeDrawsOnDoomTable(bool oldRandomCompat, bool clientStream)
{
	return oldRandomCompat && !clientStream;
}

}} // namespace zx::decorateuzdoom
