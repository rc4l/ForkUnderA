// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_METHODS_COMPUTE_H
#define ZX_METHODS_COMPUTE_H

#include <cstddef>

namespace zx { namespace decoratemethods {

// [Doruk-Aksoy] uzdoom P_CheckFov: whether a target at angleTo degrees is within fov degrees of yaw either way, a fov of 0 or less keeping all.
bool ComputeInFov(double angleTo, double yaw, double fov);

// [Doruk-Aksoy] uzdoom RoughBlockCheck's frontonly: whether a target dx, dy from the searcher is on the side its frontline keeps, as UZDoom's divline (-sin, -cos) has it.
bool ComputeRoughFrontKeeps(double dx, double dy, double yaw);

// [Doruk-Aksoy] uzdoom TVector3::Pitch: the pitch of a velocity in degrees, positive downward.
double ComputePitchFromVel(double vx, double vy, double vz);

// [Doruk-Aksoy] uzdoom Tics2Seconds: whole seconds in tics.
int ComputeTicsToSeconds(int tics);

// [Doruk-Aksoy] uzdoom BAM: an angle in degrees as a binary angle, wrapped to 32 bits as UZDoom's int result holds it.
int ComputeBam(double degrees);

// [Doruk-Aksoy] uzdoom GetMorphTics for a monster: the tics left until it unmorphs, a time of 0 or less given back as it is.
int ComputeMorphTics(int unmorphTime, int levelTime);

// [Doruk-Aksoy] uzdoom GetDeathHeight: the burn height when fire killed it, else the death height, else a quarter of its height, a height below 0 being none.
double ComputeDeathHeight(double height, bool fire, double burnHeight, double deathHeight);

// [Doruk-Aksoy] uzdoom GetCameraHeight: its class's camera height, half its height when the class gives none (INT_MIN).
double ComputeCameraHeight(double cameraHeight, double height);

// [Doruk-Aksoy] One of UZDoom's SKILLP_ numbers as ours, through a table in UZDoom's order, -1 where ours has none.
int ComputeSkillPropertyIndex(int uzdoom, const int *ours, size_t count);

// [Doruk-Aksoy] uzdoom DmgFactors::Apply: damage scaled by its type's factor, else by the None factor, unscaled with neither or a factor below 0.
int ComputeApplyFactors(int damage, const double *typed, const double *fallback);

// [Doruk-Aksoy] Where a change a method makes runs: a player's own weapon layer on that client too, sending nothing, else where the actor is handled, a server sending it.
struct ChangeSide
{
	bool runs;
	bool sends;
};
ChangeSide ComputeChangeSide(bool ownWeapon, bool clientNotHandled);

// [Doruk-Aksoy] uzdoom Inventory.SetGiveAmount: the amount given, the give cheat's capped by what the receiver may hold.
int ComputeGiveAmount(bool givecheat, int amount, int maxAmount);

// [Doruk-Aksoy] uzdoom TakeInventory: whether ammo is spared, as notakeinfinite asks while ammo is infinite.
bool ComputeTakeSpares(bool notakeinfinite, bool infiniteAmmo, bool isAmmo);

// [Doruk-Aksoy] uzdoom TakeInventory's result: from DECORATE, whether it held any and was not spared, else false.
bool ComputeTakeResult(bool fromdecorate, bool spared, int heldAmount);

// [Doruk-Aksoy] What a class an argument named before its definition turned out to be once every class exists.
enum LateClassVerdict
{
	kLateKnown,
	kLateUnknown,
	kLateIncompatible,
};
LateClassVerdict ComputeLateClassVerdict(bool found, bool compatible);

// [Doruk-Aksoy] fua_actordata_bench's nanoseconds per call, 0 for no calls.
double ComputeNsPerCall(double elapsedNs, int calls);

}} // namespace zx::decoratemethods

#endif // ZX_METHODS_COMPUTE_H
