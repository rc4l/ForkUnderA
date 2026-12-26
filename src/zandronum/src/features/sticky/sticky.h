// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

// [MGOOOOOO] The engine side of sticky missiles: the stick at an impact, its place each tic, its end and its savegame (see README.md).
#ifndef ZX_STICKY_H
#define ZX_STICKY_H

#include "actor.h"
#include "features/sticky/computation/sticky_compute.h"

struct line_t;

namespace zx { namespace sticky {

// [MGOOOOOO] Whether a stick holds this actor, a client's hold at an impact included.
inline bool Stuck(const AActor *mo)
{
	return mo->Ext().StickAnchor != ANCHOR_None;
}

// [MGOOOOOO] While open, explosions of this actor are impacts its own movement raised (or its spawn, whose sends wait for the tic's end), so they may stick.
// [MGOOOOOO] spawnLine is the line a spawn ran into, which a stick there anchors to though the explosion is told of no line.
class ImpactScope
{
public:
	explicit ImpactScope(AActor *mo, bool atSpawn = false, line_t *spawnLine = NULL);
	~ImpactScope() { Close(); }
	// [MGOOOOOO] Ends the scope before the actor's own actions run, so an A_Die is no impact.
	void Close();
	ImpactScope(const ImpactScope &) = delete;
	ImpactScope &operator=(const ImpactScope &) = delete;

private:
	AActor *previous;
	bool previousAtSpawn;
	line_t *previousLine;
	bool open;
};

// [MGOOOOOO] While open, pointer substitutions are a respawn's, from the old body (left as a corpse) to the new one, which a stick does not follow.
class RespawnScope
{
public:
	RespawnScope();
	~RespawnScope();
	RespawnScope(const RespawnScope &) = delete;
	RespawnScope &operator=(const RespawnScope &) = delete;

private:
	bool previous;
};

// [MGOOOOOO] Whether the struck target counts as struck (shootable, a corpse, just killed or a player), copying it into the missile's +HIT* pointers when it does.
bool Struck(AActor *mo, AActor *target);

// [MGOOOOOO] From P_ExplodeMissile: true when the missile stuck to what it struck (or a client holds it for the server's word); an explosion of one already stuck ends its stick and returns false.
bool TryBegin(AActor *mo, line_t *line, AActor *target);

// [MGOOOOOO] A stuck actor's own tic, in place of the movers: false when it ended itself.
bool Tick(AActor *mo);

// [MGOOOOOO] After every thinker ran: each stuck actor on its host where the host ended the tic, then the sends that waited.
void EndOfTic();

// [MGOOOOOO] From AActor::Destroy: its stick ends, and its host counts it no more.
void Forget(AActor *mo);

// [MGOOOOOO] After a savegame loaded its fields: a stuck actor joins the end-of-tic pass.
void Loaded(AActor *mo);

// [MGOOOOOO] After every actor of a savegame loaded: each stick's offset goes with the height its host was saved at.
void AllLoaded();

// [MGOOOOOO] A_fua_Stick and fua_Stick: sticks mo (any actor but a player's body) to host, where it is or at the given offset (GIVEN_ flags), where this machine decides it; false when refused.
bool StickTo(AActor *mo, AActor *host, int flags, double x, double y, double z);

// [MGOOOOOO] A_fua_Unstick and fua_Unstick: lets go where it is, at rest, where this machine decides it; false when it was not stuck.
bool Unstick(AActor *mo);

// [MGOOOOOO] The actor it is stuck to, NULL for none or for geometry.
AActor *HostOf(const AActor *mo);

// [MGOOOOOO] Whether a and b are one body (ComputeOneBody), so one's attacks and moves pass the other: false at once for any actor that neither rides nor carries another.
bool OneBody(const AActor *a, const AActor *b);

// [MGOOOOOO] From AActor::PointerSubstitution, for mo stuck to old: true when the stick moved to now (ComputeStickFollowsSubstitute, never in a RespawnScope), the host count with it and a server's clients told at the tic's end.
bool Rehost(AActor *mo, AActor *old, AActor *now);

// [MGOOOOOO] fua_StickInfo: one of the INFO_ answers, -1 for a line, sector or polyobject it has none of.
int Info(const AActor *mo, int what);

// [MGOOOOOO] The stick as the wire carries it, its host by net id.
WireStick WireOf(const AActor *mo);

// [MGOOOOOO] On a client, the server's stick for its copy, or its release (into Stick.Lost with STICK_Lost).
void ApplyFromServer(AActor *mo, const WireStick &w);

// [MGOOOOOO] On a server, every stuck actor's stick to a client joining now, entering no state, with the frame it is in.
void SendToJoiner(int client);

// [MGOOOOOO] On a snapshot client, the place and last place to draw the mirror of copy (its legacy copy) at when it is stuck to this client's own body; false leaves them as they are.
bool MirrorPose(const AActor *copy, fixed_t pos[3], fixed_t prev[3]);

// [Doruk-Aksoy] On a client once a fill's mirrors are posed: each stuck actor drawn as itself onto its host's pose as drawn (ComputeDrawnHost), so a client's own effect on a mirrored host is drawn on it, not a tic behind.
void FollowDrawnHosts();

// [MGOOOOOO] The alpha a camera sees it at: its own, times its StickHostAlpha when it is stuck to that camera's body.
fixed_t ViewerAlpha(const AActor *mo, const AActor *camera);

// [MGOOOOOO] APROP_FUA_StickHostAlpha as raw 16.16.
int HostAlpha(const AActor *mo);

// [MGOOOOOO] Sets it, held between 0 and 1, and a server tells its clients of a change.
void SetHostAlpha(AActor *mo, int value);

}} // namespace zx::sticky

#endif // ZX_STICKY_H
