// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#pragma once

namespace zx { namespace decorateuzdoom {

// [Doruk-Aksoy] r_vanillatrans's values, as UZDoom's VanillaTrans menu names them (uzdoom@72791b33).
enum
{
	kVanillaTransAuto = -1,          // [Doruk-Aksoy] Vanilla for the engine's own actors only.
	kVanillaTransZDoom = 0,          // [Doruk-Aksoy] ZDoom's translucency, forced.
	kVanillaTransVanilla = 1,        // [Doruk-Aksoy] Vanilla Doom's opaque sprites, forced.
	kVanillaTransAutoZDoom = 2,      // [Doruk-Aksoy] Vanilla only when DEHACKED patched an actor that relied on being opaque.
	kVanillaTransAutoVanilla = 3,    // [Doruk-Aksoy] Vanilla unless a mod's own actor relies on the translucency.
};

// [Doruk-Aksoy] Who defined a class with ZDOOMTRANS: no one yet, the engine's own files, or a mod's.
enum { kTransClaimNone = 0, kTransClaimCore = 1, kTransClaimMod = 2 };

// [Doruk-Aksoy] UZDoom's UseVanillaTransparency: 1 for every ZDOOMTRANS actor, -1 for the engine's own only, 0 for none.
int ComputeVanillaTransparency(int mode, bool dehackedTrans, bool moddedTrans);

// [Doruk-Aksoy] Whether a sprite drops its ZDoom translucency and draws opaque, as hw_sprites.cpp decides.
bool ComputeVanillaSolid(int useVanilla, bool zdoomTrans, bool coreClass);

// [Doruk-Aksoy] A class's claim once a DECORATE lump is parsed: an unclaimed ZDOOMTRANS class becomes that lump's file's.
int ComputeTransClaim(int claim, bool zdoomTrans, bool engineLump);

// [Doruk-Aksoy] Whether a class is a mod's own that relies on the translucency, which keeps mode 3 translucent.
bool ComputeModdedTrans(bool zdoomTrans, int claim, bool replaced);

// [Doruk-Aksoy] Whether a DEHACKED-patched thing kept ZDOOMTRANS unreplaced, which turns mode 2 opaque.
bool ComputeDehackedTrans(bool zdoomTrans, bool replaced);

// [Doruk-Aksoy] MBF21's TRANSLUCENT bit as A_JumpIfFlagsSet reads it, a ZDOOMTRANS actor counting as opaque (uzdoom@9082ef7d).
bool ComputeDehTranslucentSet(bool zdoomTrans, double alpha);

// [Doruk-Aksoy] The render styles DEHACKED's SHADOW bit picks between.
enum { kDehStyleNormal = 0, kDehStyleTranslucent = 1, kDehStyleOptFuzzy = 2 };

// [Doruk-Aksoy] The style MBF21's SHADOW bit gives, fuzzy when set and by the alpha when cleared (uzdoom@a9cba906).
int ComputeDehShadowStyle(bool set, double alpha);

}} // namespace zx::decorateuzdoom
