// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_CLIENTRANDOM_COMPUTE_H
#define ZX_CLIENTRANDOM_COMPUTE_H

namespace zx { namespace decorateuzdoom {

// [Doruk-Aksoy] Which random function an expression names.
enum RandomKind
{
	kRandomNone,
	kRandomInt,	// [Doruk-Aksoy] random(min, max)
	kRandomFloat,	// [Doruk-Aksoy] frandom(min, max)
	kRandom2,	// [Doruk-Aksoy] random2([mask])
	kRandomPick,	// [Doruk-Aksoy] randompick(a, b, ...)
	kRandomFloatPick,	// [Doruk-Aksoy] frandompick(a, b, ...)
};

// [Doruk-Aksoy] A random function's kind and whether it draws on the client streams (uzdoom@597b06ae52's crandom family).
struct RandomFunction
{
	RandomKind kind;
	bool client;
};

// [Doruk-Aksoy] The random function name names, case-insensitively, or kRandomNone when it names none.
RandomFunction ComputeRandomFunction(const char *name);

// [Doruk-Aksoy] Whether a stream draws on Doom's own table under compat_oldrandom, which a client stream never does since that table is the playsim's.
bool ComputeDrawsOnDoomTable(bool oldRandomCompat, bool clientStream);

}} // namespace zx::decorateuzdoom

#endif // ZX_CLIENTRANDOM_COMPUTE_H
