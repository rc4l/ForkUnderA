// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Script actor classes on FUA's DECORATE machinery.
#pragma once

class AActor;
class FName;

namespace zs {

// [rc4l] Runs a script class's DamageMobj override, which the engine's damage calls in place of its own.
int CallDamageMobj(AActor *target, AActor *inflictor, AActor *source, int damage, FName mod, int flags);

// [rc4l] Points the compiler's actor hooks at FUA's DECORATE machinery, before a load.
void InstallActorHooks();

// [rc4l] Forgets what the last load kept of its actor classes, whose classes a restart or a failed mod frees.
void ForgetActorClasses();

} // namespace zs
