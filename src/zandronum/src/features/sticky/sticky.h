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
class ImpactScope
{
public:
	explicit ImpactScope(AActor *mo, bool atSpawn = false);
	~ImpactScope() { Close(); }
	// [MGOOOOOO] Ends the scope before the actor's own actions run, so an A_Die is no impact.
	void Close();
	ImpactScope(const ImpactScope &) = delete;
	ImpactScope &operator=(const ImpactScope &) = delete;

private:
	AActor *previous;
	bool previousAtSpawn;
	bool open;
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

// [MGOOOOOO] A_fua_Stick and fua_Stick: sticks mo (any actor but a player's body) to host, where it is or at the given offset (GIVEN_ flags), where this machine decides it; false when refused.
bool StickTo(AActor *mo, AActor *host, int flags, double x, double y, double z);

// [MGOOOOOO] A_fua_Unstick and fua_Unstick: lets go where it is, at rest, where this machine decides it; false when it was not stuck.
bool Unstick(AActor *mo);

// [MGOOOOOO] The actor it is stuck to, NULL for none or for geometry.
AActor *HostOf(const AActor *mo);

// [MGOOOOOO] fua_StickInfo: one of the INFO_ answers, -1 for a line, sector or polyobject it has none of.
int Info(const AActor *mo, int what);

}} // namespace zx::sticky

#endif // ZX_STICKY_H
