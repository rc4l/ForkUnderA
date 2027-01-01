// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] net-replication's public header for one-shot effects a server's scripts make, which each client makes itself.

#ifndef ZX_NETREPLICATION_EFFECTS_H
#define ZX_NETREPLICATION_EFFECTS_H

class AActor;
class FSoundID;
namespace zx { namespace acsparity { struct ParticleSpawn; } }

namespace zx { namespace netreplication {

// [Doruk-Aksoy] A particle a server script spawned: sent to each client whose view is within kParticleSendRange of it, at most kParticlesPerTic a tic each.
void SendParticle(const acsparity::ParticleSpawn &particle);

// [Doruk-Aksoy] features/line-specials: Polyobj_StopSound silencing a polyobject, which every client's own sequence follows.
void SendPolyobjSoundStop(int polyNum);

// [Doruk-Aksoy] features/acs-parity: a local PlaySound or A_PlaySound, heard unplaced at no attenuation only by whoever views from `viewed`: a server sends it to those clients alone, anything else plays it for its own view.
void PlayLocalSound(AActor *viewed, int channel, FSoundID sound, float volume, int pitch = -1, float startTime = 0.f);

// [Doruk-Aksoy] features/acs-parity: ACS SoundVolume on an actor's channel (-1 every channel), on a server: to every client, and into the looping record a joiner is sent.
void SendSoundVolume(AActor *actor, int channel, float volume);

// [Doruk-Aksoy] features/decorate-uzdoom: A_SoundPitch on an actor's one channel, on a server: to every client, and into the looping record a joiner is sent.
void SendSoundPitch(AActor *actor, int channel, int pitch);

// [Doruk-Aksoy] features/decorate-uzdoom: a sound started startTime seconds in, on a server: to every client, skipped where ifNotPlaying finds it already playing.
void SendSoundAt(AActor *actor, int channel, FSoundID sound, float volume, float attenuation, int pitch, float startTime, bool ifNotPlaying);

// [Doruk-Aksoy] features/decorate-uzdoom: a mugshot state, to each client viewing from viewer, or to every client when needsLocalView is false.
void SendMugShotState(AActor *viewer, const char *name, bool needsLocalView);

// [Doruk-Aksoy] features/decorate-uzdoom: A_CopySpriteFrame's look on a networked actor, after its state when the copy is onto the caller, so a client entering that state later keeps the look.
void SendCopiedLook(AActor *actor, bool ontoCaller);

// [MGOOOOOO] What an actor just spawned took over from its maker and its class doesn't tell, on a server: its picture, alpha, style and roll, each where it did, to every client.
void SendTakenLook(AActor *actor, bool picture, bool alpha, bool style, bool roll);

// [Doruk-Aksoy] features/decorate-uzdoom: A_SpriteOffset's shift on a networked actor, to every client.
void SendSpriteOffset(AActor *actor);

// [Doruk-Aksoy] features/decorate-uzdoom: a networked actor's view angles, to every client but, when ownerRan, a player's own, which ran the action itself.
void SendViewAngles(AActor *actor, bool ownerRan);

// [Doruk-Aksoy] features/decorate-uzdoom: a networked actor's SpriteAngle and SpriteRotation, to every client.
void SendSpriteAngles(AActor *actor);

// [Doruk-Aksoy] features/decorate-uzdoom: a networked actor's VisibleAngles and VisiblePitch, to every client.
void SendVisibleRotation(AActor *actor);

// [Doruk-Aksoy] features/line-specials: Line_SetAutomapFlags marking a line mapped or not, one change each client makes to its own mapped lines.
void SendLineMapped(int line);

}} // namespace zx::netreplication

#endif // ZX_NETREPLICATION_EFFECTS_H
