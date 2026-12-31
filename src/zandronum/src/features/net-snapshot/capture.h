// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: capture.h
//
// Description: The server's snapshot tick: the world capture, legacy
// suppression, mover capture, cosmetic events, snapshot sounds and the
// stats report. The per-client delta lives in clienttrack.h.
//
//-----------------------------------------------------------------------------

#ifndef ZX_NETSNAPSHOT_CAPTURE_H
#define ZX_NETSNAPSHOT_CAPTURE_H

// SnapPSpriteState and the other wire types, included here, not left to order.
#include "features/net-snapshot/format.h"
#include "features/net-snapshot/computation/unwalk_compute.h"	// [Kaori-Chani] SNAPUW_
#include "features/net-snapshot/computation/anim_compute.h"	// [Kaori-Chani] SNAP_WALK_
#include "features/net-snapshot/computation/statecode_compute.h"	// [MGOOOOOO] StateCodeLayout

#include <functional>

// The pump, at the end of every SERVER_Tick: the capture, each client's delta
// sent as SVC2_SNAPSHOT datagrams, and the statistics (capture.md).

namespace zx { namespace netsnapshot {

void ServerTick();
// [Kaori-Chani] The server's wait between tics: sends chunk datagrams a dev delay held, once due.
void ServerBetweenTics();

}} // namespace zx::netsnapshot

// The legacy suppression levels, each a superset of the one below, and the
// commands each stops (capture.md).
enum
{
	SNAPLEGACY_MOTION		= 1,
	SNAPLEGACY_ANIM			= 2,
	SNAPLEGACY_EXISTENCE	= 3,
};

class AActor;
class player_t;
struct FState;
struct PClass;
class FRandom;

namespace zx { namespace netsnapshot {

// The module's milliseconds, one clock for every figure it prints, stamps or records: the
// engine's I_MSTime, which the tic's end from I_GetTimeFrac is on and which pauses while the
// engine freezes time.
unsigned int NowMS();

// True when the snapshot channel has taken over this update class for this
// actor, so no legacy command is sent (players: SuppressesLegacyPlayer).
bool SuppressesLegacy( const AActor *pActor, int updateClass );

// [Kaori-Chani] Where a class's user variables lie, as four-byte words from its nearest native
// class's size to its own, for a class whose spawner parameters read one, as props carry them.
bool UserVarWords( const PClass *pType, unsigned int &first, unsigned int &words );

// [Kaori-Chani] Whether a frame sets a user variable: A_SetUserVar's four, or a { } block that
// calls one or assigns one.
bool IsSetterState( const FState *pState );

// [Kaori-Chani] Whether a mirror runs pState's setter: one of a class whose words props carry, as
// its readers read its write before the told set comes.
bool MirrorRunsSetter( const AActor *pActor, const FState *pState );

// [Kaori-Chani] AScriptedMarine::SetSprite's new override, which no legacy command sends, held
// by id for the props until it leaves.
void NoteMarineSprite( const AActor *pActor, int sprite );

// [Kaori-Chani] A_Jump's synced draw where it applies (jumpdraw_compute.h), opened before its
// parameters so a random() among them rolls by the same hash (JumpDrawRoll), closed with it.
class JumpDrawScope
{
public:
	JumpDrawScope( const AActor *pSelf, const AActor *pOwner );
	// [Kaori-Chani] A { } block's draw over its whole run, a call of its own, where a mirror runs
	// the block whole: a frame it may draw A_Jump in or a spawner's.
	JumpDrawScope( const AActor *pSelf, const AActor *pOwner, const FState *pBlock );
	~JumpDrawScope();
	// [Kaori-Chani] The jump's parameter or 0, else -1 for stock's roll.
	int Pick( int count, int maxchance );
	// [Kaori-Chani] Ends its rolls, before the jump runs the states it lands on.
	void Close();
	// [Kaori-Chani] A roll as rng(mod)'s range by the draw's hash, false where it isn't synced.
	bool Roll( int mod, int &out );
private:
	void Open( const AActor *pSelf, const AActor *pOwner );
	JumpDrawScope	*pOuter;
	unsigned int	id;
	int				tic;
	unsigned int	call;
	unsigned int	rolls;
	bool			bOpen;
	bool			bClosed;
	// [Kaori-Chani] A mirror's draw in a block a method call steers, numbered but never jumping.
	bool			bMethods;
};

// [Doruk-Aksoy] Counts the A_Jump calls the server numbers for a frame of its actor's that a mirror ran none of, id's on tic, so the mirror's next draw takes the server's number; a block's under a condition can't be told.
void SkipJumpDraws( unsigned int id, int tic, const FState *pState );

// [Kaori-Chani] Whether a frame is an A_Jump whose synced draw id's mirror can tell before it runs,
// with where it goes in pTo, NULL for on; `call` counts the tic's calls so far, -1 once unsure.
bool JumpDrawTells( const FState *pState, AActor *pActor, unsigned int id, int tic, int &call,
	FState *&pTo );

// [Kaori-Chani] The way on through an actor's last frames, for ComputeLastLeft, a jump's by its
// synced draw: `from` is the tic the walk is counted from.
struct LastWay
{
	unsigned int	id;
	int				from;
	int				tic;	// the last state's
	int				call;	// the A_Jump calls on it so far, as JumpDrawTells numbers them
	LastWay( unsigned int netId, int start ) : id( netId ), from( start ), tic( -1 ), call( 0 ) { }
	// [Kaori-Chani] False where a client can't tell it, a server's own Death or an unsynced jump.
	// [MGOOOOOO] pOn is where a jump takes it, NULL where it goes on by itself.
	bool Passes( FState *p, AActor *pActor, int at, FState *&pOn );
};

// [Kaori-Chani] rng's roll, by the open synced draw's hash in A_Jump's parameters: rng(mod)'s,
// rng()'s byte, and Random2's difference of two bytes under mask.
int JumpDrawRoll( FRandom &rng, int mod );
int JumpDrawByte( FRandom &rng );
int JumpDrawRandom2( FRandom &rng, int mask );

// [Kaori-Chani] A_Tracer's clock for its smoke and steering: the server's game tic on a snapshot
// server and a mirror's step's server tic, in no demo, else levelTime.
int TracerTic( const AActor *pSelf, int levelTime );

// [Doruk-Aksoy] SuppressesLegacy's animation class for an actor's own frame, state, death and explosion, which still go for one no capture has carried yet (ComputeAnimGoesBeforeCarry).
bool SuppressesLegacyAnim( const AActor *pActor );

// [Kaori-Chani] SERVERCOMMANDS_SetThingArguments' test: marks the id's args as changed for the
// property capture when sent to everyone, and answers as SuppressesLegacy's existence class.
bool SuppressesLegacyArgs( const AActor *pActor, bool bEveryone );

// [Kaori-Chani] SetThingProperty's test for APROP_Alpha: where it is suppressed and sent to
// everyone, marks the id for the props' exact alpha; answers as SuppressesLegacy's existence class.
bool SuppressesLegacyAlpha( const AActor *pActor, bool bEveryone );

// [Kaori-Chani] SetThingProperty's test: APROP_Alpha's as SuppressesLegacyAlpha, StickHostAlpha
// never, and any other as the existence class, a member's marked as SuppressesLegacyMember's.
bool SuppressesLegacyProperty( const AActor *pActor, int property, bool bEveryone );

// [Kaori-Chani] SetThingSpecial's and SetThingReactionTime's test: a send to everyone marks a
// non-player's member (SNAP_PROPSM_) for its props at any level; the existence class's answer.
bool SuppressesLegacyMember( const AActor *pActor, int member, bool bEveryone );

// [Kaori-Chani] A member the game changes with no command, a death's cleared special, marked as a
// send to everyone is where the props already hold it, since a mirror holds the class's otherwise.
void NoteMemberCleared( const AActor *pActor, int member );

// [Kaori-Chani] On the server, the death entry a missile's explosion takes, which the misc word
// carries to its mirror.
void NoteDeathEntry( AActor *pMissile, FState *pNext );

// [Kaori-Chani] On the server, the Death an actor is about to enter, NULL for none, which is its
// chain's head: from AActor::Die, and NoteDeathEntry for a missile.
void NoteDeath( AActor *pActor, FState *pDeath );

// [Kaori-Chani] Whether a mirror takes a frame's jump itself: a range or sight check, alone or in
// a { } block it runs, whose parameters it can work out (ended.md).
bool MirrorsOwnJump( FState *pState );

// [Kaori-Chani] On a snapshot server, the state an actor entered and the tic, from SetState and its
// spawn (bSpawn), which a capture once per SERVER_Tick dates its ages from (c44d10).
void NoteStateEntry( const AActor *pActor, bool bSpawn = false );
// [MGOOOOOO] From P_TakeReservedNetID: what is noted of an actor whose id was `from` goes with it to its new one, or its records would tell its state as entered anew.
void MoveEntryNote( const AActor *pActor, unsigned int from );

// [Kaori-Chani] A player's missile about to run `tics` extra tics from `muzzle`, as if fired that
// long ago, and the extra tic it died in, its death put `later` tics on (missilerun.h).
void NoteRunStarted( const AActor *pMissile, const fixed_t muzzle[3], int tics );
// [MGOOOOOO] P_CheckMissileSpawn: a random start cut the missile's first stay, for the enter to tell a mirror that runs it; asked again where compat_fua_oldnodelay gives that stay back.
void NoteMissileCut( const AActor *pMissile );
void NoteRunEnded( const AActor *pMissile, int step, int later );

// [Kaori-Chani] A fade's alpha, sent every tic and held by the render word's 63rds, unmarked.
void ForgetAlphaMark( const AActor *pActor );

// [Kaori-Chani] SetThingSpriteFrame's test: a send to everyone marks the id for the props' copied
// sprite at any level, as args; answers as SuppressesLegacy's existence class.
bool SuppressesLegacySprite( const AActor *pActor, bool bEveryone );

// Called by SERVER_SendClientPacket once an unreliable datagram is launched,
// with its payload size, its size on the wire and the launch's time on the raw
// counter (compression included), which only that site sees.
void NoteUnreliablePacket(unsigned int payloadBytes, unsigned int wireBytes, bool usedZstd,
	QWORD launchRaw);

// Called when a snapshot command is queued for a client, so the wire accounting
// can tell which datagrams carried one.
void NoteSnapshotQueued(unsigned int client);
bool ConsumeSnapshotQueued(unsigned int client);

// A client's ack of a snapshot datagram's sequence (datagrams, not frames).
void ClientAcknowledged(unsigned int client, unsigned int seq, unsigned int history);

// Per-client lifecycle, both of which must be wired, or a recycled slot is
// delta'd against the previous player's world.
void ClientConnected(unsigned int client);
void ClientDisconnected(unsigned int client);

// Called just before a level loads, forgetting presence on both sides, since
// IDList::clear hands the old map's ids to the new map's actors.
void MapChanged();

}} // namespace zx::netsnapshot

struct SnapFrame;

namespace zx { namespace netsnapshot {

// The loaded map's position frame, which SnapJoin carries and every position
// written for the map is relative to, computed on first use after a map change.
const SnapFrame& ServerMapFrame();

// [Kaori-Chani] An actor's 14 flag words in flags_compute.h's order, for the capture and a mirror.
void ReadFlagWords(const AActor *pActor, DWORD words[SNAP_FLAGWORDS]);

// [Kaori-Chani] The flag words the last capture took for an id, which FLAGS writes, NULL for none.
const SnapFlagWords* CapturedFlagWords(unsigned int id);

// [Doruk-Aksoy] features/actor-sync: an id's synced values as its actor's handle slot holds them now,
// for a record whose mask carries SYNCKEYS, else NULL; the next call's take its place.
const SnapSyncValues* CapturedSyncValues(unsigned int id, DWORD mask);

// The end of a map reset: counts it and sends DestroyAllSectorMovers with the
// count, or leaves that to the pump under fua_snap_debug_resetsplit.
void ResetEnd();
// [Kaori-Chani] SetDefaultSkybox to every client, for a map reset that moved the default to a
// new actor, whose mirror on a level-3 client never takes the default itself.
void SendDefaultSkybox();
// For DestroyAllSectorMovers and SnapJoin.
BYTE MapStamp();
BYTE MapResetCount();
BYTE MapResetCountSent();

// Legacy traffic by command (SVC, or SVC2 when extended), raw bytes summed over
// recipients, from the stock send paths for Phase 6's reclassify order.
void CountLegacyCommand(int svc, int svc2, unsigned int bytes, bool bReliable);
// A reliable packet's body on its first send and on a resend.
void CountLegacyFlush(unsigned int bytes);
void CountLegacyResend(unsigned int bytes);
// Time in SERVER_SendOutPackets and the resend tick, raw counter units.
void CountLegacySendRaw(QWORD raw);

// From S_Sound: an actor's sound to the clients that could hear it, for an
// entity whose legacy replication is suppressed, false when the caller should
// fall back to the legacy broadcast (bSoundOnClient: whether stock tells any).
// [Kaori-Chani] maxDist, when positive, culls past it in place of the attenuation's curve.
bool BroadcastActorSound(AActor *pActor, int channel, int soundId,
	float volume, float attenuation, bool bSoundOnClient = true, bool bNoStop = false,
	int pitch = -1, float maxDist = 0.f);
// [Kaori-Chani] Whether BroadcastActorSound sends this actor's sounds as sound events, so that
// a legacy command playing the same sound would double it.
bool SoundEventsCarry(const AActor *pActor);
// [Kaori-Chani] Whether BroadcastActorSound took this sound on this actor and channel this tic,
// so the caller's own SoundActor for it, arriving second to play nothing, is left unsent.
bool SoundTaken(const AActor *pActor, int channel, int soundId);

// True, and counted, for a sound no client can play (no sound, or no volume).
bool SoundUnplayable(int soundId, float volume);

// Called as Spawn hands out a NetID, counting those a cosmetic actor's took.
void NoteSpawnNetID(AActor *pActor);

}} // namespace zx::netsnapshot

// Cosmetic events (fua_snap_cosmetic_events 1 reports, 2 acts).
class DThinker;
extern DThinker *g_pSnapTickSelf;            // the thinker ticking, for Spawn's spawner
extern bool g_bSnapDetourWatch;              // [Doruk-Aksoy] AActor::SetState calls NoteDetour while up
class AFastProjectile;

namespace zx { namespace netsnapshot {

// Every spawn, before its NetID; true when it must get none (mode 2, or a client makes it alone).
bool NoteCosmeticSpawn(AActor *pActor);
// [Kaori-Chani] Runs a fast projectile's Effect; with the snapshot on, a server leaves the trail
// it spawns to each client's copy or mirror.
void FastProjectileEffect(AFastProjectile *pProjectile);
// [MGOOOOOO] Whether an actor's name tag is off its class's, one taken away among them.
bool TagOffClass(const AActor *pActor);
// [Kaori-Chani] Whether this machine makes rocket and grenade smoke in AActor::Tick: a server never
// does, as each client makes its own, a mirror's included.
bool MakesSmokeTrails();
void NoteCosmeticNetID(AActor *pActor);  // after the NetID, for report mode
void NoteFirstTick(DThinker *pThinker);  // after PostBeginPlay, before the first Tick
void NoteFirstTickDone(DThinker *pThinker);  // after the first Tick
// Server scripts that hold a copy: one started with the actor as activator, the
// end of a RunScript, and SetActorState or SetActorProperty on it.
void NoteScriptStart(AActor *pActivator, bool bClientSide);
void NoteScriptStopped(AActor *pActivator);
void NoteScriptChange(AActor *pActor);
// [Doruk-Aksoy] features/actor-hold: a tic an actor's hold kept its state clock from running, no part of the state's age.
void NoteHeldTic(const AActor *pActor);
// [Doruk-Aksoy] How many times a hold of an id's actor has begun or ended, wrapping, 0 for none since it came.
// [MGOOOOOO] And how many times the picture told for it apart from its state's changed.
WORD HoldEdgeOf(unsigned int id);
void ForgetCosmetic(AActor *pActor);     // AActor::Destroy
void ForgetCarried(const AActor *pActor);	// [Doruk-Aksoy] AActor::Destroy: its id's carried mark goes with it
// [Kaori-Chani] AActor::Destroy: frees a net id, kept taken while a client is owed its death's
// copies (B.23).
void ReleaseNetID(unsigned int netID);
// [Kaori-Chani] AActor::Destroy, and a hide where the map resets: keeps a last record of an actor
// whose flight or Death no capture showed, for its mirrors to draw and run (ended.md).
void KeepEnded(AActor *pActor);
// [Kaori-Chani] The kept records in this capture: how many, one's id and whether a client is sent
// it, and a client whose world begins anew, which is sent none.
unsigned int EndCount();
bool EndGoesTo(unsigned int index, unsigned int client, WORD &id);
void ForgetEnds(unsigned int client);
// A map thing the server spawned, counted for layer 1 (P_SpawnThings).
void NoteMapThing(AActor *pActor);
// DLevelScript::DoSpawn, whose Spawn has no spawner, marking the actor after.
void AcsSpawnScope(bool bOn);
void NoteAcsSpawn(AActor *pActor);
// [Doruk-Aksoy] A script took this spawn's reference (FUA_NEWREF, fua_LastSpawned), so a routed copy takes a NetID at its flush.
void NoteSpawnRef(AActor *pActor);
// [Doruk-Aksoy] A ref to this actor is sent before its flush, so a routed copy the TID rule would give a NetID takes it now.
void TakeRefNetID(AActor *pActor);
void NoteBloodSpawn(AActor *pBlood);     // P_SpawnBlood, P_BloodSplatter(2)
void NoteRipperBlood(AActor *pBlood);    // P_RipperBlood
// [MGOOOOOO] P_DoCrunch's, to every client but a crushed player's own, whose mover sprays its own, as no other client's copy is there to crush.
void NoteCrushBlood(AActor *pBlood, const AActor *pCrushed);
// [MGOOOOOO] An actor a player's own body made (a popped skull, a frozen body's pieces), which that player's client is never told of, its own copy of the body making its own.
void NoteOwnMade(const AActor *pMade, const player_t *pPlayer);
bool OwnMade(unsigned int client, WORD id);
// [MGOOOOOO] What a player whose body let go of them (a popped skull, a frozen body's head) looks from from here on, told to every other client, or to the one given as it joins.
void SendHead(const player_t *pPlayer, int client = -1);
// [MGOOOOOO] A turn from `before` that stock told to nobody, so clients go on being told that angle until something else turns the actor.
void NoteUntoldTurn(const AActor *pActor, angle_t before);
// Where P_SpawnBlood (which 0) or a splatter (1, 2) tells the clients, true
// when the event replaces stock's command (mode 2).
bool NoteBloodEvent(fixed_t x, fixed_t y, fixed_t z, unsigned int dir, int damage,
	AActor *pOriginator, int which);
void NotePuff(AActor *pPuff, AActor *pSource, bool bTellClients);
// One entity record the snapshot emitted: enter, update or leave.
void NoteCosmeticRecord(unsigned int id, unsigned int bytes);
// Mode 2: the actor reaches clients as an event, never a legacy command.
bool CosmeticRouted(const AActor *pActor);
// Mode 2: a sound the actor's own action plays, which its client copy plays.
bool CosmeticMutesSound(const AActor *pActor);

}} // namespace zx::netsnapshot

// Client: while an actor is run forward by its age, a repeat of its CHAN_AUTO
// sound does not start again.
extern bool g_bSnapCatchUp;

namespace zx { namespace netsnapshot {

bool CatchUpHoldsSound(AActor *pActor, int channel, int soundId);
// True when the server is sending this entity's sounds and the client must not play its own.
bool GhostSoundHandled(AActor *pActor);

// [Kaori-Chani] P_RemoveThing's guard: true for any mirror; a client script's removal of a standing
// one, or of the legacy copy in front of one, drops it and hides its id until the entity leaves.
bool MirrorRemovedByScript(AActor *pActor);
// [Kaori-Chani] Whether the server also plays this actor's sounds, as it does from level 2 in a
// joined stream: a client path that starts one of its own leaves it to the server then.
// [rc4l] bCarried false asks for an actor still in the tic it spawned, by the rule SoundEventsCarry sends by.
bool ServerPlaysActorSound(const AActor *pActor, bool bCarried = true);
// [MGOOOOOO] Whether this client leaves the sounds of a player's own states to the server: another player's, whose hidden copy runs none, once the server sends at level 2 or above.
bool ServerPlaysPlayerStates(const AActor *pActor);
// [MGOOOOOO] Takes the copy of another player's body that broke out of a client's world, as the server has it no more.
void PutAwayBody(AActor *pCopy);
// [MGOOOOOO] The body put away under a player's id, in the world again for the id the server renames it to, NULL for none.
AActor *TakeBackBody(unsigned int id);
// [MGOOOOOO] From a client's SetThingNetID: a body has this id now, so the mirror it gets under it doesn't run its Death again.
void NoteBodyMoved(unsigned int id);
// A player's stop, which no record can carry: sent whenever the gate is on, since with it
// off a client runs that player's states and stops the sound itself.
// [Kaori-Chani] And another actor's, to each client holding it, once its sounds go as events.
void SendActorStopSound(AActor *pActor, int channel);
// [Kaori-Chani] At a join, each sector's skyboxes (FuaSectorSkybox) to a level-3 client, whose
// mirrors run no SkyPicker.
void SendSectorSkyboxes(unsigned int client);

// Both sides' hash of the first `count` names of S_sfx, in unsigned int, since
// windows.h makes DWORD a different symbol in some units.
void SoundTableHash(unsigned int count, unsigned int& lo, unsigned int& hi);
// After S_Start's SNDINFO rebuild: this map's table size and hash.
void TakeSoundTable();
// After SnapJoin: that size and hash, to one client.
void SendSoundTable(unsigned int client);
// The level: a server's own, and on a client the server's, which SendLegacyLevel sends it at join.
int LegacyLevel();
// [MGOOOOOO] Whether every other player is shown on the tic a client plays, which its commands tell and a shot is rewound to: from level 2, where their mirrors are what is drawn.
bool PlaysPlayers();
void SendLegacyLevel(unsigned int client);
// The client's answer from CLC_SNAPSHOTACK (SNAP_SOUNDIDS_* bits).
void ClientSoundIds(unsigned int client, BYTE answer);
// [MGOOOOOO] CLC_VIEWPOINT: where a client looks from, in whole units, while that isn't its own living body, or not `bAway` when it is again.
void ClientView(unsigned int client, bool bAway, int x, int y, int z, angle_t angle);

// Whether this actor left its animation chain this tic, which the per-client
// pass sends as a SNAPEV_BRANCH event.
bool BranchedThisTic(unsigned int id);

// [Doruk-Aksoy] AActor::SetState on a server from level 2: notes a SetState from outside the actor's tick into a zero-tic chain that runs a mirror's actions (computation/detour_compute.h).
void NoteDetour(AActor *pActor, FState *pState);
// [MGOOOOOO] A state's action about to run on a server while the detour watch is up, kept till TellEnded if clients show something of it.
void NoteSpawnerRun(AActor *pActor, const FState *pState);
// [MGOOOOOO] Once a server tic, past its thinkers: tells every client the noted states of the actors gone since (FuaThingEnded), as no record will show those tics.
void TellEnded();
// [Doruk-Aksoy] Whether the capture took a detour for this id, and its qstate, which the per-client pass sends as a SNAPEV_DETOUR event.
bool DetouredThisTic(unsigned int id, WORD &qstate);
// [Kaori-Chani] Whether this actor teleported this tic, which the per-client pass sends as a
// SNAPEV_TELEPORT event.
bool TeleportedThisTic(unsigned int id);

// [Kaori-Chani] DThinker::RunThinkers ahead of the monsters' and missiles' list, once the players
// and powerups have set the level's freeze: a server notes whether this tic is frozen for them.
void NoteFreezeTic();
struct SnapFreezeHist;
// [Kaori-Chani] The tics noted, whose records the per-client pass sends as SNAPEV_FREEZE, and
// whether this id's actor moves through a freeze, as the last capture saw it.
const SnapFreezeHist& ServerFreeze();
bool FreezeExempted(unsigned int id);

// [Kaori-Chani] Where a client that drew the tics of `ahead` so had a player at a tic given in
// sixteenths, false where none is held; and a player's places dropped, as where one spawns.
struct SnapPastPlace;
struct SnapAhead;
bool PlayerPastAt(int player, int tic16, const SnapAhead &ahead, SnapPastPlace &out);
void ForgetPlayerPast(int player);

}} // namespace zx::netsnapshot

// Declared only, for units without info.h or dobjtype.h; PClass is a struct, or
// MSVC warns C4099 where the real one is seen.
struct FState;
struct PClass;
struct sector_t;
struct StateCallData;
typedef void (*actionf_p)(AActor *self, AActor *stateowner, FState *state, int parameters, StateCallData *statecall);

namespace zx { namespace netsnapshot {

// The gravity class's acceleration in fixed units per tic per tic: GetGravity
// from the class defaults, since a mirror forces MF_NOGRAVITY on itself.
double LawGravity(const PClass *pType, const sector_t *pSector);
// The same at a record's position, with the compat order, which both ends call
// on the record they extrapolate from; false for an unknown class.
bool LawAt(unsigned int classId, fixed_t x, fixed_t y, double &g, bool &bOldZ);

// Every snapshot cvar not at its default: the server at its first snapshot
// tick, a client when snapshot traffic starts.
void ReportCvars();

// [Kaori-Chani] The tics one server pump may run: every tic the clock passed while the gate
// is off, and at most fua_snap_maxcatchuptics while it is on (computation/catchup_compute.h).
unsigned int CatchUpTics(unsigned int deltaTics, unsigned int nowMS);

// Mirror spawns: the nine spawner actions.
// [Doruk-Aksoy] Also true for an action that marks only the client's world or look (A_SprayDecal, A_SpriteOffset, A_SetView*), which a mirror runs the same way.
// [Doruk-Aksoy] And for A_ClientsideACSExecute unless bScripts is false, as each client's own player code already runs a remote player's weapon frames.
bool IsSpawnerState(const FState *pState, bool bScripts = true);
// [Kaori-Chani] Whether a weapon's frame runs A_Raise or A_Lower, alone or in a { } block.
bool IsWeaponMoveState(const FState *pState);
// [MGOOOOOO] Whether it runs A_WeaponReady, which puts the weapon back at its resting place.
bool IsWeaponReadyState(const FState *pState);
// [Doruk-Aksoy] Whether the frame's one action is A_ClientsideACSExecute, whose arguments a legacy client's copy evaluated too, a special or CallACS among them.
bool IsClientScriptState(const FState *pState);
// [Doruk-Aksoy] Whether the frame's one action is A_CheckSightOrRange or A_CheckRange, which a 3.3 client ran on its own copy.
bool IsMirrorCheckState(const FState *pState);
// [Doruk-Aksoy] Whether the frame's action is A_Die, which kills only on the server, so a mirror never walks on past it alive.
bool IsServerDeathState(const FState *pState);
// [Kaori-Chani] The stay a frame of A_SetTics with a constant sets, -1 for any other's.
int StateSetsStay(const FState *pState);
// [Doruk-Aksoy] Whether running a frame evaluates a line special or script call, in its action's parameters or anywhere in its { } block, found once a state.
bool StateRunsSpecial(const FState *pState);
// A spawner state on the class or an ancestor, cached by class index.
bool ClassSpawns(const PClass *pType);
// [Kaori-Chani] Or a frame a mirror may draw A_Jump in (IsJumpDrawState), for its ring.
bool ClassMirrorRuns(const PClass *pType);
// [Kaori-Chani] A frame of A_Jump while draws are synced, alone or in a { } block of calls a mirror
// runs, which a mirror runs, and the states it may jump to, up to max, their count returned.
bool IsJumpDrawState(const FState *pState);
// [MGOOOOOO] A frame that is one A_SetAngle or A_SetPitch of the actor itself, by which a chain of zero-tic frames sends each of its spawns its own way.
bool IsTurnState(const FState *pState);
// [MGOOOOOO] Whether the frames one SetState to pState runs turn their actor after one of their spawners, so not every spawn went out by the angle it ends at, and name no jump, which may have led the server's another way.
bool RunTurnsAfterSpawn(const PClass *pType, const FState *pState);
// [MGOOOOOO] The turns of `count` frames and of those a SetState to pState runs, alone and from the angle pActor has; false where the server's may have been others: one that draws, or follows a user variable's setter.
bool TurnAsRun(AActor *pActor, const FState *const *pPath, unsigned int count, FState *pState);
int JumpDrawStates(const FState *pState, AActor *pActor, FState **pOut, int max);
// [Kaori-Chani] Whether a mirror makes one call of a { } block it runs: a spawner's, a client
// mark's, A_ClientsideACSExecute or A_Jump, as in a frame of its own.
bool MirrorRunsCall(const FState *pCall);
// [Doruk-Aksoy] Reads a frame whose action is several calls (a DECORATE { } block): how many, one as a frame of its own, and the one an actor is running; features/decorate-blocks installs it.
struct FrameCallReader
{
	int (*count)(const FState *pState);
	FState (*call)(const FState *pState, int i);
	actionf_p (*running)(const AActor *pActor, actionf_p fallback);
	// [Kaori-Chani] Whether a block does what a mirror refuses besides its calls.
	bool (*refuses)(const FState *pState);
	// [Kaori-Chani] Whether a block assigns a user variable, as a setter a mirror runs.
	bool (*assigns)(const FState *pState);
	// [Doruk-Aksoy] Whether a block evaluates a line special or script call, its calls' parameters included.
	bool (*specials)(const FState *pState);
	// [Doruk-Aksoy] How many calls of func every run of a block makes, those under no condition.
	int (*always)(const FState *pState, actionf_p func);
};
void SetFrameCallReader(const FrameCallReader &reader);
// [Doruk-Aksoy] The most states one action names that the entry walk follows.
static const int SNAP_JUMP_TARGETS = 16;
// [Doruk-Aksoy] The states pState's action names in its state-label arguments, as pType finds them, that it may jump to as it runs; fills out (up to maxOut) and returns how many.
int StateJumpTargets(const FState *pState, const PClass *pType, FState **out, int maxOut);
// [Kaori-Chani] A class's states as ended_compute.h's turns read them, alike on both ends.
struct SnapTurnOps
{
	const PClass*	pType;
	FState* next(FState* p) const;
	int named(FState* p, FState** out, int most) const;
};

// [Doruk-Aksoy] Drops what is kept by class, frame and action declaration, all of which a restart frees.
void ForgetClassData();

// [Doruk-Aksoy] Whether test passes any frame a class owns or can reach, a DEHACKED patch's frames, which no class owns, among them.
bool AnyReachableState(const PClass *pType, const std::function<bool(const FState *)> &test);
// [Kaori-Chani] The health HEALTH is a difference from: the class's spawn health at this skill as
// an unfriendly monster's, which the client computes from the class alone as the server does.
int HealthBase(const PClass *pType);
// [Kaori-Chani] What this state's A_CustomMissile or A_SpawnProjectile needs pSelf to hold to
// spawn, a SNAP_AIM_ value (ComputeAimNeed), SNAP_AIM_NONE for any other state or a refused class.
int MissileNeedsAim(const AActor *pSelf, const FState *pState);
// The shooter NetID the capture holds for a spawner missile, 0 for none.
WORD EnterTarget(unsigned int id);
// [Kaori-Chani] The generation that shooter's id held when the capture took it (B.11).
BYTE EnterTargetGen(unsigned int id);
// [Kaori-Chani] The velocity remainders the capture holds for a missile's enter, NULL for none.
const SnapVelFrac* EnterVelFrac(unsigned int id);

}} // namespace zx::netsnapshot

// Walks a state chain forward by exactly `elapsedTics` and returns where it
// lands, or NULL at a dead end; `ticsRemaining` is the starting phase
// (negative: a state the walk cannot leave), and `pFlags` may be NULL.
// [Kaori-Chani] pType, the actor's class, and flags5Xor, FLAGS's carried difference in its flags5,
// give its Fast and Slow scaling at this skill.

namespace zx { namespace netsnapshot {

// [Doruk-Aksoy] pTimed, the server's actor where it has one, flags each state it plays sped as SNAP_WALK_SUBTIC (zx::subtic::ActorStateSped).
FState * WalkChain(FState * pFrom, int ticsRemaining, int elapsedTics,
	int * pFlags, const PClass * pType = NULL, DWORD flags5Xor = 0, const AActor * pTimed = NULL);

// [MGOOOOOO] A state's code in a layout against a class, and the state a code names (statecode_compute).
int CodeForState(const StateCodeLayout & layout, const PClass * pType, const FState * pState);
FState * StateFromCode(const StateCodeLayout & layout, const PClass * pType, unsigned int code);

// Resolves a wire qstate against a class, the one resolver for both ends.
FState * StateFromQState(const PClass * pType, WORD qstate);

// The qstate for a state, the one encoder for the capture and the test below.
WORD QStateForState(const PClass * pType, FState * pState);

}} // namespace zx::netsnapshot

// Appearance suppression: whether the walk from what the client was told
// reaches what the server holds now, from wire values only.
#define SNAP_APPEAR_DERIVABLE	0	// client gets here unaided; withhold
#define SNAP_APPEAR_DIVERGED	1	// walk landed elsewhere; send
#define SNAP_APPEAR_UNWALKABLE	2	// no route the client can reproduce; send

// A bound on the walk's work and its random-duration states, not a client cap.
#define SNAP_APPEAR_MAX_TICS	70

namespace zx { namespace netsnapshot {

// [Kaori-Chani] flags5Xor is FLAGS's carried difference in the actor's flags5, as WalkChain's, and
// pReason, when given, takes why the answer is underivable (SNAPUW_) or SNAPUW_NONE.
// [Doruk-Aksoy] pTimed: the server's actor, whose sped states the walk's whole tics cannot time (TimedActorByNetID).
int AppearDerivable(WORD classId, WORD wasQState, BYTE wasQTics,
	int elapsedTics, WORD curQState, DWORD flags5Xor, int * pReason = NULL, const AActor * pTimed = NULL);

// [Doruk-Aksoy] The server's actor of a net id, NULL for none.
const AActor * TimedActorByNetID(unsigned int netID);

// [Kaori-Chani] One appearance decision of a class, with its SNAPUW_ reason, for the unwalkable
// census.
void NoteAppearDecision(WORD classId, int reason);

// This tic's psprite state for every player slot (MAXPLAYERS, by player
// number), weaponClass 0 for a slot with no player, pawn or weapon.
const SnapPSpriteState * PSpriteCapture();

// [Kaori-Chani] P_SetPsprite's call as a layer comes to rest: counts the weapon's entries of a
// state it doesn't loop on by itself, as a loop round to the same state would show no change.
void PSpriteEntered(const player_t *player, int position);
// [Kaori-Chani] That count for a player, a client's made by its copy of the weapon and set to its
// record's, and the tics a layer stays on a state.
BYTE & PSpriteEntries(unsigned int player);
// [Doruk-Aksoy] features/subtic: at the speeds of player's layer at position, NULL for none.
int PSpriteStay(const player_t *player, const FState *state, int position);

// [Kaori-Chani] A jump of a player's weapon or flash that a client can't take itself: its number
// and both states as a record names them, false where no records go or a state has no name.
bool WeaponJumpTold(unsigned int player, FState *from, FState *to, WORD & qfrom, WORD & qto,
	BYTE & number);

// The reserved entity id for a player number, or 0, by IDList's rule (3.1).
WORD PlayerReservedId(unsigned int playernum);

}} // namespace zx::netsnapshot

// Why a local block was or was not captured, a code per refusal.
enum
{
	SNAPLOCAL_CAP_OK = 0,
	SNAPLOCAL_CAP_NOPAWN,		// not in game, or no pawn yet
	SNAPLOCAL_CAP_SPECTATOR,	// excluded on purpose; position is client-owned
	SNAPLOCAL_CAP_NOCLIENT,		// no CLIENT_s: should never read nonzero
};

namespace zx { namespace netsnapshot {

// True only on the first enter emitted to `player` for this missile, giving its
// spawn tic, from a ring of recently fired missiles.
bool OwnMissileFirstEnter(WORD id, unsigned int player, int & spawnTic);

// Player-fired missiles seen spawning, ring entries overwritten before an enter
// went out (more than a trickle: the ring is too small), and re-sends refused.
void OwnMissileStats(unsigned int & spawns, unsigned int & evicted,
	unsigned int & resent, bool reset);

// The local player's block for one client, `out` zeroed on any refusal.
int LocalCapture(unsigned int playernum, SnapLocalState & out);

// Whether this client's periodic MovePlayer for OTHER players is suppressed
// (level 3).
bool SuppressesLegacyPlayer(unsigned int client);

// Client-frames the gate above suppressed since the last reset.
QWORD LegacyPlayerSkips(bool bReset);

// Mover capture, behind fua_snap_movers: a thinker hands its state in, `pOwner`
// naming the slot and `bGone` marking it destroyed.
void MoverCapturePlat(const void * pOwner, unsigned int index,
	const SnapMoverPlat & s, bool bBlocked, bool bGone);
void MoverCaptureCeiling(const void * pOwner, unsigned int index,
	const SnapMoverCeiling & s, bool bBlocked, bool bGone);
void MoverCaptureFloor(const void * pOwner, unsigned int index,
	const SnapMoverFloor & s, bool bStair, bool bBlocked, bool bGone);
void MoverCaptureDoor(const void * pOwner, unsigned int index,
	const SnapMoverDoor & s, bool bBlocked, bool bGone);
void MoverCaptureElevator(const void * pOwner, unsigned int index,
	const SnapMoverElevator & s, bool bBlocked, bool bGone);
void MoverCapturePillar(const void * pOwner, unsigned int index,
	const SnapMoverPillar & s, bool bGone);
// A whole polyobject by its FPolyObj and polyobjs[] index, no entries the GONE;
// `overCap` counts entries the full body left out, and `bAllocate` false only
// updates a live slot.
void MoverCapturePoly(const void * pOwner, unsigned int index,
	const SnapMoverPoly & s, unsigned int overCap, bool bAllocate);
// Polyobject slots reclaimed, entries over cap, and rotator re-anchors.
void MoverPolyStats(unsigned int & reclaimed, unsigned int & overCap,
	unsigned int & resyncs, bool bReset);
// [Kaori-Chani] An absolute write to a sector's plane, with its command's player and flags, folded
// into a GONE pending there when every client is sent it, which goes again with its height (B.43).
void FoldPlaneWrite(unsigned int sector, bool bCeiling, unsigned int playerExtra,
	unsigned int flags);
// [Kaori-Chani] The GONEs a broadcast plane write folded into (B.43).
void MoverFoldStats(unsigned int & folded, bool bReset);
// A fresh action generation, from the counter every mover slot draws on.
BYTE NewMoverGen();
// The capture's own gate.
bool MoversOn();
// Whether the snapshot is on as the server is acting on it: fua_snap latched
// at a map load, since an on mid-map waits for the next one.
bool GateOn();

// The legacy mover gate, latched once a pump, which stops the tracked classes'
// state commands and the door sound.
bool MoverGate();

// Every door sound passes here, sent to clients while that gate is on: a gated client runs
// the door off records and plays nothing itself.
void MoverSendDoorSound( sector_t * sec, int choice, bool bCheckSequence );

// Every ceiling sound passes here, and exactly one command goes out: keyed on the sector while
// the gate is on, since the client's ceiling waits on a record, and on the ceiling otherwise.
void MoverSendCeilingSound( sector_t * sec, int ceilingID, int silent );

// Every plat sound passes here, and exactly one command goes out: keyed on the sector while
// the gate is on, since the client's plat waits on a record, and on the plat otherwise.
void MoverSendPlatSound( sector_t * sec, int platID, int type );

// Every floor start sound passes here, and exactly one command goes out: keyed on the sector
// to `client` while the gate is on, and otherwise on the floor to everyone, as stock sends it.
void MoverSendFloorSound( sector_t * sec, int floorID, unsigned int client = MAXPLAYERS,
	unsigned int flags = 0 );

// An elevator's sound is the floor's own body, so it rides the shared command rather than a
// branch of the floor's, whose kind would have a client test the wrong class.
void MoverSendElevatorSound( sector_t * sec, int elevatorID );

// A pillar's sound had no command: client_DoPillar started it from the DoPillar it received.
// Gate off sends nothing, so gate-off bytes stand; gate on takes DoPillar's own recipients.
void MoverSendPillarSound( sector_t * sec, unsigned int client = MAXPLAYERS,
	unsigned int flags = 0 );

// Mover sounds this server sent, by which command carried them: the two counts must add
// up to every sound it played, and only one of them can be moving at a time.
void MoverSoundStats( unsigned int & bySector, unsigned int & legacy, bool bReset );

// The same counts per kind, for a window that zeroes them when its capture opens so that the
// counter and the wire cover one interval. SNAPSND_* indexes both arrays.
void MoverSoundStatsByKind( unsigned int * bySector, unsigned int * legacy, bool bReset );

// Tells one joining client the mover gate, if the snapshot is on at all.
void SendMoverGateTo(unsigned int client);
// True, and counted, when the gate stops a legacy send for this class (bPlane:
// a verification write, counted apart).
bool MoverServerStops(BYTE cls, bool bPlane = false);
void ServerMoverGateStats(unsigned int * stopped, unsigned int & planes,
	unsigned int & resent, unsigned int & tableResets, bool bReset);

// Once per pump, ahead of the capture.
void MoverTick();

}} // namespace zx::netsnapshot

struct sector_t;

namespace zx { namespace netsnapshot {

// A plane write from outside a mover thinker, behind fua_csnap_planetrace;
// `pFrom` is the sector that drove a propagated write, NULL for a direct one.
void TracePlaneWrite(sector_t * pSec, int plane, const char * pszWho,
	fixed_t before, fixed_t after, const sector_t * pFrom = NULL);

}} // namespace zx::netsnapshot

// Slots the capture table holds (7.1's 646 lifts, with room), here since the
// per-client pass sizes its arrays from it.
#define SNAPMV_MAXSLOTS			1024

namespace zx { namespace netsnapshot {

// Dropped with the level, since slot identity is a pointer.
void MoverReset();

// Reads one slot, false for a free slot or an unwritable class; `pBody` needs
// SNAPMV_BODY_MAX of room.
unsigned int MoverSlotCount();
bool MoverSlotRead(unsigned int slot, BYTE & cls, BYTE & flags,
	unsigned int & index, BYTE & gen, WORD & seq, BYTE * pBody, unsigned int & bodyBytes);

// The capture counters, `bumps` near `captures` meaning a compared plane.
void MoverCaptureStats(unsigned int & live, unsigned int & captures,
	unsigned int & bumps, unsigned int & full, unsigned int & blocked,
	unsigned int & recycled, unsigned int & recycledPlane,
	unsigned int & disowned, unsigned int & retired, unsigned int & narrowed,
	unsigned int & sweptUnstarted, unsigned int & sweptPressure,
	unsigned int & heldPast, unsigned int & heldLongest, unsigned int & heldNow,
	bool bReset);

// A cosmetic effect the snapshot must never carry: under the gate it gives up its NetID
// and is spawned id-less. True when it took it, so a site keeps its own send (README).
bool ClientEffect(AActor *pEffect, bool bSend, int level = SNAPLEGACY_EXISTENCE);
// Where the module writes: the fork's own per-user folder, under net-snapshot, made on
// demand. A bare name, since a recording belongs beside the others, not in a cwd.
FString SnapFilePath(const char *pszName);
// Where a reader looks: the module's folder for a bare name that is there, else the name
// as given, so a recording made before the move still opens.
FString SnapFileFind(const char *pszName);
// True for a name with a path separator in it, which these commands refuse: the folder is
// the module's to choose, and a stray path is how files end up wherever a server started.
bool SnapFileNameBad(const char *pszName);

// The entities whose properties a script moved off their class defaults, one slot each, as
// the mover table holds a mover: the generation is the whole dirty test.
#define SNAPPROP_MAXSLOTS	256
// A slot's id and generation, which is the whole dirty test: the set itself is a struct the
// size of a wire record, so the per-client walk reads it only past the guards.
bool PropSlotId(unsigned int slot, WORD & netID, WORD & gen);
bool PropSlotRead(unsigned int slot, WORD & netID, struct SnapProps & props, WORD & gen);
unsigned int PropSlots();
void PropForget();

// A set is told once to each client that holds the entity, so the table carries what changes
// during a life and nothing else.
#define SNAPPROP_NOSLOT	0xFFFF	// a props record told once a client, holding no slot
// The live set an id has to be told, read from the actor at send time: false for one that
// is its class, already holds a slot, or has gone.
bool PropsToTell(WORD netID, struct SnapProps & out);
// The ids with a set to tell, which the per-client walk reads rather than every id.
const WORD * PropsMarkedIds(unsigned int & count);
// [MGOOOOOO] Has every client told netID's set again, for a change that finds the table full.
void PropsTellAgain(WORD netID);
// [Kaori-Chani] The ids the last capture found a new occupant on, which each client enters again.
const WORD * ReusedIds(unsigned int & count);
void PropStats(unsigned int & live, unsigned int & changes, unsigned int & overflow,
	unsigned int & truncated, QWORD & walks, QWORD & steps, double & sweepMS, bool reset);
// [Kaori-Chani] An id's user-variable words off its class's, read from the actor now and packed
// as they travel, valid until the next call; false for an id whose actor has gone.
bool PropUserWords(WORD netID, struct SnapUserWords & out);

// [Doruk-Aksoy] features/subtic: an entity's timing values packed now, after `words` user-variable words, with the flags they need, for a set being sent; false for an id with no actor.
bool PropTimingBytes(WORD netID, unsigned int words, struct SnapTimingBytes & out, BYTE & flags4);
// [Kaori-Chani] The most words off its class's a captured actor held since the last report.
void UserWordCaptureStats(unsigned int & largest, bool reset);

// A teleport's two fogs, and whether the server took them: from MOTION a client's copy of
// the thing is record-driven, so its own fogs would stand at a stale position.
bool TeleportFogs(AActor *pThing, AActor **pFogs);

// [Kaori-Chani] A move the server made in a tic, P_Teleport's or (`bScripted`) a script's, which
// is sent unless it continues a series (ComputeTeleportSends).
void NoteTeleport(AActor *pActor, bool bScripted);

// [Kaori-Chani] An A_Warp or ACS Warp that moved an actor, noted as a script's move where it clears
// the interpolation, the one warp stock draws as a jump.
void NoteWarp(AActor *pCaller, AActor *pReference, int flags);

// Whether a client's own MoveLocalPlayer and SetLocalPlayerJumpTics give way to
// the local block (level 3), never for a spectator.
bool SuppressesLegacyLocal(unsigned int client);

void BranchCensus(int distUnits, int staleTics, int velUnitsPerTic, bool bDeath);
// [Kaori-Chani] Whether a captured sprite and frame show nothing, the empty sprite TNT1 (B.23).
bool SpriteFrameEmpty(WORD spriteframe);
// [MGOOOOOO] Which parts of the picture an actor shows a state leaves as they were, none for no state.
LookKeeps StateKeeps(const FState *pState);
// [MGOOOOOO] And whether pActor keeps a sprite it was given in a state of its class's spawn sprite (ComputeSkinKept), coming from another such or one that keeps what it finds.
bool SkinKept(const AActor *pActor, const FState *pState);
void BranchReset();
void StraightReset();

}} // namespace zx::netsnapshot

#endif // ZX_NETSNAPSHOT_CAPTURE_H
