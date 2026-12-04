// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] net-replication's public header for one-shot effects a server's scripts make, which each client makes itself.

#ifndef ZX_NETREPLICATION_EFFECTS_H
#define ZX_NETREPLICATION_EFFECTS_H

class AActor;
namespace zx { namespace acsparity { struct ParticleSpawn; } }

namespace zx { namespace netreplication {

// [Doruk-Aksoy] A particle a server script spawned: sent to each client whose view is within kParticleSendRange of it, at most kParticlesPerTic a tic each.
void SendParticle(const acsparity::ParticleSpawn &particle);

// [Doruk-Aksoy] features/line-specials: Polyobj_StopSound silencing a polyobject, which every client's own sequence follows.
void SendPolyobjSoundStop(int polyNum);

// [Doruk-Aksoy] features/acs-parity: a local PlaySound, heard unplaced only by whoever views from `viewed`, so it goes to those clients alone.
void SendLocalSound(AActor *viewed, int channel, const char *sound, float volume, float attenuation);

// [Doruk-Aksoy] features/acs-parity: ACS SoundVolume on an actor's channel (-1 every channel), on a server: to every client, and into the looping record a joiner is sent.
void SendSoundVolume(AActor *actor, int channel, float volume);

// [Doruk-Aksoy] features/decorate-uzdoom: a mugshot state, to each client viewing from viewer, or to every client when needsLocalView is false.
void SendMugShotState(AActor *viewer, const char *name, bool needsLocalView);

// [Doruk-Aksoy] features/decorate-uzdoom: A_CopySpriteFrame's look on a networked actor, after its state when the copy is onto the caller, so a client entering that state later keeps the look.
void SendCopiedLook(AActor *actor, bool ontoCaller);

// [Doruk-Aksoy] features/decorate-uzdoom: A_SpriteOffset's shift on a networked actor, to every client.
void SendSpriteOffset(AActor *actor);

// [Doruk-Aksoy] features/decorate-uzdoom: a networked actor's view angles, to every client but, when ownerRan, a player's own, which ran the action itself.
void SendViewAngles(AActor *actor, bool ownerRan);

// [Doruk-Aksoy] features/line-specials: Line_SetAutomapFlags marking a line mapped or not, one change each client makes to its own mapped lines.
void SendLineMapped(int line);

}} // namespace zx::netreplication

#endif // ZX_NETREPLICATION_EFFECTS_H
