// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

// [MGOOOOOO] Pure rules for a sticky missile: whether an impact sticks, what carries it there, and where it is on each tic.
#ifndef ZX_STICKY_COMPUTE_H
#define ZX_STICKY_COMPUTE_H

#include <cstdint>
#include <functional>
#include <vector>

namespace zx { namespace sticky {

// [MGOOOOOO] The surfaces a missile may stick to, one bit each in the order of the STICKTO* flags.
enum Surface { SURF_None = 0, SURF_Wall = 1, SURF_Floor = 2, SURF_Ceiling = 4, SURF_Actor = 8, SURF_All = 15 };

// [MGOOOOOO] What StuckTo reads: nothing, an actor, a wall, a floor or a ceiling.
enum StuckTo { STUCK_None = 0, STUCK_Actor = 1, STUCK_Wall = 2, STUCK_Floor = 3, STUCK_Ceiling = 4 };

// [MGOOOOOO] The surface bit a StuckTo value stands for.
int ComputeSurfaceOf(int stuckTo);

// [MGOOOOOO] What an explosion was handed and where the missile was: raised by its own movement (or its spawn), an actor or a line struck, and the floor or ceiling it touches, moving at velz.
struct Impact
{
	bool inMover = false;
	bool hasActor = false, hasLine = false;
	bool onFloor = false, onCeiling = false;
	double velz = 0;
};

// [MGOOOOOO] What an explosion struck: an actor, a line, the floor or ceiling it moved into, a wall with no line (a 3D floor's side, a step), or nothing for one its movement did not raise (a timer, A_Die, a kill).
int ComputeImpactStuckTo(const Impact &i);

// [MGOOOOOO] Whether an explosion told of no line takes the line its spawn ran into: not when the spawn left the box past its floor or ceiling, as that plane stopped it and the line named is only the last one the check met.
bool ComputeTakesSpawnLine(bool toldOfLine, bool hasSpawnLine, bool pastFloor, bool pastCeiling);

// [MGOOOOOO] What decides whether an impact sticks: what it struck, the missile's STICKTO* bits, and what refuses it, a destroyed missile (a spawn on a horizon line) included.
struct StickAsk
{
	int stuckTo = STUCK_None;
	int surfaces = SURF_None;
	bool alreadyStuck = false;
	bool destroyed = false;
	bool diesInside = false;
	bool hostProof = false;
	bool enemiesOnly = false;
	bool hostIsAlly = false;
};

// [MGOOOOOO] Whether it sticks: a surface its flags allow, not stuck already, destroyed nor dying inside a burrow, and an actor that is neither +STICKPROOF nor, under +STICKENEMIESONLY, the shooter's ally.
bool ComputeStickAllowed(const StickAsk &a);

// [MGOOOOOO] What tells the shooter's allies from its enemies: the engine's own IsTeammate and IsFriend, who is a player or friendly, deathmatch, and a friendly monster that belongs to the other.
struct AllyAsk
{
	bool same = false;
	bool teammates = false, friends = false;
	bool shooterIsPlayer = false, hostIsPlayer = false;
	bool shooterFriendly = false, hostFriendly = false;
	bool deathmatch = false;
	bool belongs = false;
};

// [MGOOOOOO] Whether the struck actor is the shooter's ally: itself, a teammate or friend, a monster beside a monster, or a friendly monster beside a player in co-op or its own.
bool ComputeIsAlly(const AllyAsk &a);

// [MGOOOOOO] What carries a missile stuck to a wall: nothing (a one-sided wall, a blocking line's middle), the far sector's floor (a riser) or ceiling (a lintel, a door's face), or a solid 3D floor there (its side).
enum WallPart { PART_Static = 0, PART_FarFloor = 1, PART_FarCeiling = 2, PART_Slab = 3 };

// [MGOOOOOO] A solid 3D floor's span at a point, bottom to top.
struct Span { double bottom = 0, top = 0; };

// [MGOOOOOO] The part of a wall a box's middle height zMid meets, from the far sector's floor and ceiling and its solid 3D floors there; slab is the span's index for PART_Slab.
WallPart ComputeWallPart(bool twoSided, double zMid, double farFloor, double farCeiling, const std::vector<Span> &slabs, int &slab);

// [MGOOOOOO] A point or offset in map units.
struct Vec { double x = 0, y = 0, z = 0; };

// [MGOOOOOO] The offset that keeps self where it is from a host at host facing hostAngle (radians): world-aligned, or forward, left and up of the host when it turns with it.
Vec ComputeStickOffset(const Vec &self, const Vec &host, double hostAngle, bool turns);

// [MGOOOOOO] Where an offset puts it from its host, the inverse of ComputeStickOffset.
Vec ComputeStickPlace(const Vec &host, double hostAngle, const Vec &offset, bool turns);

// [MGOOOOOO] The offset A_fua_Stick and fua_Stick are given, as kept: (x, y, z) world-aligned, or forward, right and up of the host as A_Warp reads them, turned to fit whether it turns with the host.
Vec ComputeGivenOffset(double x, double y, double z, bool relative, bool turns, double hostAngle);

// [MGOOOOOO] The angle (BAM) a stuck actor faces each tic: its own, or its host's plus what it kept when it turns with it.
uint32_t ComputeStickAngle(uint32_t own, uint32_t hostAngle, uint32_t kept, bool turns);

// [MGOOOOOO] The angle (radians) +STICKFACESURFACE turns it to: out of a wall toward the side it struck from, away from an actor's centre, or its own on a floor or ceiling.
double ComputeFaceAngle(int stuckTo, double own, double lineDx, double lineDy, bool onFrontSide, double fromHostX, double fromHostY);

// [MGOOOOOO] Whether a stuck actor has lost its host: gone, a spectator, or dead unless +STICKPASTDEATH keeps it on the body.
bool ComputeHostLost(bool exists, bool dead, bool spectating, bool pastDeath);

// [MGOOOOOO] Where it was a tic ago for the renderer: moved as its host moved, so the two are drawn together between tics.
Vec ComputeStickPrev(const Vec &place, const Vec &host, const Vec &hostPrev);

// [MGOOOOOO] How many hosts deep a chain of sticks may run before a stick that would lengthen it is refused.
enum { kMaxChain = 64 };

// [MGOOOOOO] Whether sticking self to host would close a loop (or run past kMaxChain): host is self, or hostOf leads from host back to self; hostOf gives -1 for none.
bool ComputeStickLoops(int self, int host, const std::function<int(int)> &hostOf);

// [MGOOOOOO] The top of a's chain of hosts: a itself when it rides none, else where hostOf leads up to, kMaxChain hosts up at most; hostOf gives -1 for none.
int ComputeStickRoot(int a, const std::function<int(int)> &hostOf);

// [MGOOOOOO] Whether two actors are one body, whose own attacks and moves pass each other: one rides the other, or both ride one host, through any chain of sticks.
bool ComputeOneBody(int a, int b, const std::function<int(int)> &hostOf);

// [MGOOOOOO] Raw 16.16 alpha drawn for a viewer: its own, times StickHostAlpha when the viewer's body is what it is stuck to.
int ComputeViewerAlpha(int alpha, bool stuckToViewer, int hostAlpha);

// [Doruk-Aksoy] Whose pose an actor stuck to an actor follows on a snapshot client: its host's, the mirror drawing its host's hidden legacy copy, or none to leave.
enum DrawnHost { DRAWN_None = 0, DRAWN_Host = 1, DRAWN_HostMirror = 2 };

// [Doruk-Aksoy] The DrawnHost for one drawn as itself (neither a mirror nor hidden behind one) when its host is a mirror or was placed so this pass, or is hidden behind a mirror; DRAWN_None for any other, which the snapshot poses or which no mirror draws.
int ComputeDrawnHost(bool selfMirror, bool selfHidden, bool hostMirror, bool hostPlaced, bool hostHidden, bool hostHasMirror);

// [MGOOOOOO] What holds a stick: nothing, an actor, a fixed place, a sector's floor or ceiling, or a polyobject.
enum Anchor { ANCHOR_None = 0, ANCHOR_Actor = 1, ANCHOR_Static = 2, ANCHOR_Plane = 3, ANCHOR_Poly = 4 };

// [MGOOOOOO] A stick's flags: it turns with its host, its plane is a ceiling (on the wire, for an actor host, its offset is from the top of one hung by reversed gravity), its host was lost (wire), a client holds it for the server's word, it enters no Stick state (a script's, or one a joiner hears of), its send waits for the tic's end, a client has not got its host yet, or its pending send tells of a new body for its host.
enum
{
	STICK_Turns = 1,
	STICK_Ceiling = 2,
	STICK_Lost = 4,
	STICK_Held = 8,
	STICK_Quiet = 16,
	STICK_SendPending = 32,
	STICK_HostPending = 64,
	STICK_Rehosted = 128,
};

// [MGOOOOOO] The flags the wire carries; a hold, a pending send, a pending host and a new body are the machine's own.
enum { STICK_WireFlags = STICK_Turns | STICK_Ceiling | STICK_Lost | STICK_Quiet };

// [MGOOOOOO] The wire's flags for a stick sent at the tic's end: a new body for its host goes quietly, as the stick itself is no new one.
int ComputePendingWireFlags(int stickFlags);

// [MGOOOOOO] A stick's flags once its host has a new body: a send at the tic's end, quiet unless the stick's own first send is still waiting, which must enter the clients' Stick states.
int ComputeRehostFlags(int stickFlags);

// [MGOOOOOO] Whether a stick follows its host's pointers to a substitute: into a new body (a morph or an unmorph, a death's unmorph too), or to nothing as the host goes, but not off the body a respawn leaves behind as a corpse.
bool ComputeStickFollowsSubstitute(bool respawn, bool hasSubstitute);

// [MGOOOOOO] A stick as SVC2_FUATHINGSTICK carries it: its anchor and what it struck, the host's net id, sector, line or polyobject, the offset as raw 16.16, the angle it keeps, and its tics so far.
struct WireStick
{
	int anchor = ANCHOR_None;
	int stuckTo = STUCK_None;
	int flags = 0;
	int ref = 0;
	int line = -1;
	int ox = 0, oy = 0, oz = 0;
	uint32_t angle = 0;
	int tics = 0;
};

// [MGOOOOOO] Raw 48.16 held to the 32 bits the wire carries.
int ComputeToWire16(int64_t raw);

// [MGOOOOOO] The flags a stick sends, its anchor and what it struck checked against what the wire may carry: false for one a client should refuse.
bool ComputeWireValid(const WireStick &w);

// [MGOOOOOO] fua_StickInfo's questions.
enum
{
	INFO_StuckTo = 0,
	INFO_Tics = 1,
	INFO_Line = 2,
	INFO_Sector = 3,
	INFO_OffsetX = 4,
	INFO_OffsetY = 5,
	INFO_OffsetZ = 6,
	INFO_Count = 7,
	INFO_Polyobj = 8,
};

// [MGOOOOOO] A_fua_Stick's and fua_Stick's flags: at the given offset, read as A_Warp's forward, right and up, turning with the host, and entering its Stick states.
enum
{
	GIVEN_Offset = 1,
	GIVEN_Relative = 2,
	GIVEN_Turns = 4,
	GIVEN_States = 8,
};

// [MGOOOOOO] The ACS functions' and property's numbers, which mods compile in.
enum : int { kStick = 24100, kUnstick = 24101, kStickHost = 24102, kStickInfo = 24103 };
enum : int { kAPropStickHostAlpha = 61 };

}} // namespace zx::sticky

#endif // ZX_STICKY_COMPUTE_H
