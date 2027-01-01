// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: ghostactor.h
//
// Description: The client's mirror actors: the render shim that draws
// each snapshot ghost as a real AActor, its local animation and smoothing,
// cosmetic event copies, mirror spawns, and the client report.
//
//-----------------------------------------------------------------------------

#ifndef ZX_NETSNAPSHOT_GHOSTACTOR_H
#define ZX_NETSNAPSHOT_GHOSTACTOR_H

#include <functional>
#include <vector>
#include "tarray.h"

class AActor;	// declared here so an includer needs no particular header order
struct PClass;
struct sector_t;
class player_t;
struct SnapProps;
namespace ServerCommands { struct EndedState; }

// Each present ghost is drawn by a client-side actor of its class that never
// ticks, written from the sampler each frame (ghostactor.md).

namespace zx { namespace netsnapshot {

struct SnapDrawnTold;	// [Kaori-Chani] computation/drawntic_compute.h
struct SnapWatchView;	// [Kaori-Chani] computation/watchplay_compute.h
struct SnapShownFrame;	// [Kaori-Chani] computation/shownlog_compute.h

// [Kaori-Chani] The calls the client census times, each bracketed by a CensusScope at its site:
// the frame's own phases come from features/framephase, which already measures them.
enum ESnapCensusPhase
{
	SNAPCENSUS_THINKERS,	// DThinker::RunThinkers
	SNAPCENSUS_EFFECTS,		// P_RunEffects
	SNAPCENSUS_GTICKER,		// G_Ticker
	SNAPCENSUS_NETUPDATE,	// NetUpdate
	SNAPCENSUS_PREDTHINK,	// P_PlayerThink in the prediction replay
	SNAPCENSUS_PREDMOVE,	// the replay's AActor::Tick
	SNAPCENSUS_COUNT
};

// One timed call: the span from construction to destruction is added to the phase's window
// total, which the client's [snap] ghostframe and predict lines report.
class CensusScope
{
public:
	explicit CensusScope( ESnapCensusPhase phase );
	~CensusScope();
private:
	ESnapCensusPhase	m_phase;
	long long			m_startRaw;
};

// [Kaori-Chani] Called once a render-copy fill, from gamecopy's FillNow ahead of its walk,
// not once a drawn frame.
void GhostFrame();
// [Kaori-Chani] Whether this client takes the level's freeze from the server's records rather than
// its own powerups, whose masks and music it still runs: with the mirrors on, at level 3.
bool ServerTellsFreeze();

// [Kaori-Chani] After the fill's actor walk, while no tic runs, lists the mirrors a frame's pose
// places or measures, each with its record's index and id (features/gamecopy's FillNow).
void GhostFillTaken();

// [Kaori-Chani] Where a frame's blend draws a record of the last fill, false for one that fill
// doesn't hold with that id.
typedef bool (*GhostPoseDrawnFn)(int index, unsigned int id, fixed_t frac, fixed_t out[3]);

// [Kaori-Chani] Poses a record of the last fill where the frame draws it, false for one that fill
// doesn't hold with that id.
typedef bool (*GhostPoseWriteFn)(int index, unsigned int id, fixed_t x, fixed_t y, fixed_t z);

// [Kaori-Chani] A frame's pose of those mirrors at its own time, beside a tic if one runs: written
// for held leaves, and with the stats on measured against where drawn says the frame draws each.
void GhostPoseFrame(GhostPoseDrawnFn drawn, GhostPoseWriteFn write);

// [Kaori-Chani] Every mirror carrying effects, into this tic's effects registry: a mirror never
// ticks, so AActor::Tick's own registration never reaches one.
void RegisterMirrorEffects();

// [Kaori-Chani] The fold on the packet clock, called once for each payload applied: the
// state it leaves is what the frame's own folds are taken from.
void GhostFoldApplied(unsigned int nowMS);
// The [snap] report now, clearing its counts as the 5 s one does: fua_snap_fuzz
// calls it so its counts don't reach the next one.
void GhostReportNow();

// Hides the legacy actors for what the delta just applied brought, called from
// the packet path right after ApplyDelta, not the render loop.
void HideEnteredLegacy();

// The mirror actor for a NetID, or NULL: a real AActor of the right class
// at the ghost's drawn position, so it is a valid sound source for an
// entity the client has no legacy actor for. bCount false keeps a per-tic
// retry (a point pusher's source) out of the mirror lookup line.
AActor* MirrorForNetID(unsigned int id, bool bCount = true);
// For CLIENT_ReadActorFromNetID: an id with no legacy actor resolves to its mirror for the
// few commands that may use one, each resolution counted; a no-op for any other command.
void ResolveThroughMirror(unsigned short netID, const PClass *subclass, AActor *&actor,
	const char *commandName);
// [Kaori-Chani] The key a camera command passes DeferUntilMirror, so the last one wins; 0 is none.
constexpr unsigned int kSnapEarlyKeyCamera = 1;
// [Kaori-Chani] For a script or camera command's Execute: true when its parse found nothing yet for
// a named id, so `run` is called with the actor once found (RunEarlyCalls); a `key` drops its own.
bool DeferUntilMirror(const std::function<void(AActor*)> &run, unsigned int key = 0);
// [Kaori-Chani] The key bit a camera texture's command sets on its texture's index, so the last
// command for each texture wins.
constexpr unsigned int kSnapEarlyKeyCameraTexture = 0x80000000u;
// [Kaori-Chani] DeferUntilMirror for a hand-written command that looks its actor up itself: true
// when `pFound` is NULL and `netID` may still enter as a mirror, so `run` waits for it.
// [Kaori-Chani] Before the first snapshot any may, as the full update's come ahead of it.
bool DeferUntilMirrorFor(unsigned int netID, const AActor *pFound,
	const std::function<void(AActor*)> &run, unsigned int key = 0);
// [Doruk-Aksoy] features/actor-refs: DeferUntilMirror for fua_NamedExecuteRefs, which also waits until `ready` says its ref arguments' actors are in.
bool DeferUntilReady(const AActor *pActivator, const std::function<bool()> &ready,
	const std::function<void(AActor*)> &run);
// [Doruk-Aksoy] features/actor-refs: whether a mirror may still enter for `netID`: snapshot mirrors at level 3, an id neither just gone nor removed by a client script.
bool MirrorMayEnter(unsigned int netID);
// [Kaori-Chani] Stops every sound on `netID`'s mirror, where from level 2 its sounds play, for
// StopAllSoundsOnThing.
void StopMirrorSounds(unsigned int netID);
// [Kaori-Chani] The client tic's drain, before the thinkers: a waiting call runs on its actor once
// found, else with none once its id left, traffic stopped, or 35 tics and 35 frames passed.
void RunEarlyCalls();
// [Kaori-Chani] Before a client tic's thinkers: mirrors its body walked up to since the last run
// turn solid, as a frame can run a stall's tics at once.
void SolidAhead();

// The property sets this client is holding, and where they have gone.
unsigned int PropsKept();
void PropsStats(unsigned int & toMirror, unsigned int & held, bool reset);

// An item respawn for a copy behind a mirror: the record draws the item, so the copy stays
// hidden and only its sound and fog are made, at the ghost. True when it answered.
bool RespawnBehindMirror(AActor *pActor, bool bFog);

// [Doruk-Aksoy] The client's own actor a snapshot mirror draws, which scripts read, or NULL when it holds none or pMirror is no mirror.
AActor* ActorBehindMirror(const AActor *pMirror);
// [MGOOOOOO] The actor whose own view leaves this mirror out (MASTERNOSEE), its hidden copy where one stands, or NULL.
AActor* MirrorHiddenFrom(const AActor *pMirror);
// [MGOOOOOO] A legacy copy just spawned at a command, or NULL where its actor's mirror has come and left already, the command sent again after a loss.
AActor* TakeLateCopy(AActor *pCopy);
// [MGOOOOOO] That actor as the activator of a script its mirror starts, with the user variables the mirror holds, or pMirror itself with none behind it.
AActor* ScriptActivator(AActor *pMirror);
// [Kaori-Chani] Whether pMissile, fired by a mirror, passes pThing as its shooter's hidden legacy
// copy, which below level 3 stands where the mirror does (ComputeMissilePassesCopy).
bool MissilePassesOwnCopy(AActor *pMissile, const AActor *pThing);
// [Kaori-Chani] The net id scripts and tools see: a mirror's snapshot id, else the actor's NetID.
unsigned int NetIDOf(const AActor *pActor);
// [Kaori-Chani] Whether pActor is a mirror that stands in for its actor, no legacy actor holding
// its id on this client (level 3), so scripts take the mirror for the actor.
bool MirrorStandsIn(const AActor *pActor);
// [Kaori-Chani] The actor a script's net id names, the legacy actor holding it, else a mirror that
// stands in, each counted on the [snap] netid line.
AActor* ActorForNetID(unsigned int netID);
// [Kaori-Chani] The actor this client draws for `player`: from level 2 its mirror, where it has one,
// else its pawn (player->mo), as level 1 keeps; NULL for none.
AActor* DrawnPlayerActor(int player);
// [MGOOOOOO] SendHead's word at a client, 0 for the body itself, as each new one is; what whoever watches a player looks from; and whom a camera stands for, their head's mirror too, or -1.
void TakeHead(unsigned int player, unsigned int netID);
AActor* SeenFrom(int player);
int PlayerSeenFrom(const AActor* pCamera);
// [Kaori-Chani] What a move command tells the server of the tics the last frame shown before it
// drew the players on, back from the command's own `echoTic`; nothing without PlaysPlayers or
// before one.
// [Kaori-Chani] And how far before the command that frame was, within the `ownReach` steps the
// shooter's own places go back.
SnapDrawnTold DrawnTics(int echoTic, int ownReach);
// [Kaori-Chani] For this client's own shot, the other players it traces put where its newest
// command has the server put them, false where that told nothing, then back; between the two,
// how far one it hit was moved.
bool RewindShownPlayers();
void RestoreShownPlayers();
void RewoundOffset(const AActor* pActor, fixed_t by[3]);
// [Kaori-Chani] The steps back of its own place the newest command told.
int ToldOwnBack();
// [Kaori-Chani] A frame about to draw, `frac` of the way through the tic that ended as gametic
// became `tic`, and where it shows each player.
void NoteShownFrame(int tic, fixed_t frac);
void NoteShownPlayer(int player, const fixed_t at[3]);
// [Kaori-Chani] The frames that drew a player since this was last asked of them, oldest first, for
// the bridge's player.shown; returns how many more there was no room for.
unsigned int TakeShownFrames(int player, std::vector<SnapShownFrame>& out);
// [Kaori-Chani] Where the last frame before the newest move command showed a player, and how many
// tics before the command's own it was drawn; false for one it didn't show.
bool ShownAtCommand(int player, fixed_t at[3], fixed_t& back);
// [MGOOOOOO] Poses the mirror of copy (its legacy copy) when a higher feature holds that copy in place, features/sticky installing it; false leaves the pose as it is.
typedef bool (*MirrorPoseFn)(const AActor *copy, fixed_t pos[3], fixed_t prev[3]);
void SetMirrorPose(MirrorPoseFn pose);
// [Kaori-Chani] Whether the model a mirror's frame draws blends by its tics into the next frame's;
// features/change-model installs it.
typedef bool (*MirrorModelBlendsFn)(const AActor *mirror);
void SetMirrorModelBlends(MirrorModelBlendsFn blends);
// [Doruk-Aksoy] Called once a fill after every mirror is posed, so what rides one is drawn with it; features/sticky installs it.
typedef void (*MirrorsPosedFn)();
void SetMirrorsPosed(MirrorsPosedFn posed);
// [Kaori-Chani] Whether two actors are one body, by sticky's chains, so a projectile mirror passes
// them as the server's missile does; features/sticky installs it.
typedef bool (*OneBodyFn)(const AActor *a, const AActor *b);
void SetOneBody(OneBodyFn oneBody);
// [Kaori-Chani] Sets a mirror's attached lights to those its props carry, none without their flag,
// features/attach-light installing it.
typedef void (*MirrorLightsFn)(AActor *mirror, const SnapProps &props);
void SetMirrorLights(MirrorLightsFn lights);
// [MGOOOOOO] Whether a burrowing mirror's flight from pos at vel meets, within tics, a face the server's missile would not get through, features/burrow installing it; true stops its extrapolation there as a non-burrower's.
typedef bool (*MirrorStopsAheadFn)(AActor *mirror, const fixed_t pos[3], const fixed_t vel[3], double tics);
void SetMirrorStopsAhead(MirrorStopsAheadFn stops);
// [Doruk-Aksoy] Gives an actor the server's actor index its id's record carries, features/actor-refs installing it.
typedef void (*MirrorIndexFn)(AActor *actor, int index);
void SetMirrorIndex(MirrorIndexFn take);

// A snapshot point sound for an entity with no mirror yet, moved onto the
// mirror when it appears, if the S_Sound just made started it (bStarted).
void PointSoundPending(unsigned int netID, fixed_t x, fixed_t y, fixed_t z,
	int channel, int soundId, bool bStarted);
// Counted by the caller when the mirror already existed on arrival.
void CountPointSoundOnMirror();

}} // namespace zx::netsnapshot

class DThinker;
struct BYTESTREAM_s;

namespace zx { namespace netsnapshot {

// Cosmetic events (design doc 6.3, fua_snap_cosmetic_events 2).
// SVC2_SNAPCOSMETIC: make each event's copy.
void CosmeticEvents(BYTESTREAM_s *pByteStream);
// Clears the stats line's event counts, for fua_snap_fuzz to drop its own.
void CosmeticCountsReset();
// [Kaori-Chani] Drops what the mirrors keep by class or frame, the reports' counts among it, as
// ForgetClassData does the rest.
void ForgetMirrorClassData();
// Spawn: a copy run forward by its age passes the rest on to what it spawns.
void CosmeticSpawn(AActor *pActor);
// TickThinkers, before the first Tick: run the copy forward by its age.
void CosmeticFirstTick(DThinker *pThinker);
// AActor::Destroy.
void CosmeticForget(AActor *pActor);

}} // namespace zx::netsnapshot

// Mirror spawns (design doc 6.3): while this is up,
// SetState runs a mirror's spawner actions, as this lets them.
struct FState;
extern bool g_bSnapMirrorSpawns;
// [MGOOOOOO] Up on a client, whose legacy copies, the other players' bodies at any level, ask CopyLeavesToMirror in SetState and Tick.
extern bool g_bSnapCopyWatch;

namespace zx { namespace netsnapshot {

bool MirrorSpawnAction(const FState *pState);
// [MGOOOOOO] Whether a legacy copy leaves pState's action to its mirror, so a client shows it once; one it runs itself, with no mirror yet, is noted for the mirror to come.
bool CopyLeavesToMirror(const AActor *pCopy, const FState *pState);
// [MGOOOOOO] Open on a client while a server's command has an actor's legacy copy act by itself, as an activation, a stick or a burrow does: from level 2 the sounds of that come as events, so the copy makes none (GhostSoundHandled).
class CopyActsScope
{
public:
	explicit CopyActsScope(const AActor *pCopy);
	~CopyActsScope();
	CopyActsScope(const CopyActsScope &) = delete;
	CopyActsScope &operator=(const CopyActsScope &) = delete;
private:
	const AActor *const m_pOuter;
};
// [MGOOOOOO] FuaThingEnded's body: runs what an actor of pType spawned in the tic it went, at the place and angles it did, on the id's legacy copy, else its mirror, else a stand-in gone at once.
void TakeEnded(unsigned int netID, const PClass *pType, WORD stamp, const fixed_t *at, bool bStill,
	const TArray<ServerCommands::EndedState> &states);
// [Doruk-Aksoy] Whether DoJump takes pActor's jump to pJump: a mirror's not to a chain that ends.
bool MirrorTakesJump(AActor *pActor, FState *pJump);
// [Doruk-Aksoy] Whether pActor is a mirror running one frame's action alone, whose jump DoJump then leaves out, its state and tics as they were.
bool MirrorRunsAlone(const AActor *pActor);
// [Kaori-Chani] At a Stop, whether pActor is a mirror running its actor's last chain, which is over
// there and which it outlives.
bool MirrorOutlivesEnd(const AActor *pActor);
// [Kaori-Chani] After pState's action, takes the turn such a mirror's record told there; true once
// its chain is over, so SetState goes no further.
bool MirrorTakesTurn(AActor *pActor, FState *pState);

// [Kaori-Chani] The server id and tic of the mirror's advance step that runs a synced A_Jump, false
// outside one.
bool MirrorDrawTic(const AActor *pActor, unsigned int &id, int &tic);

// [Kaori-Chani] A mirror's setter run again over a later told set: pWhat names what runs, and index
// its parameters.
typedef void (*UvRerunFn)(AActor *pSelf, const void *pWhat, int index);

// [Kaori-Chani] Whether pActor's user variable is written now: always, but on a mirror whose told
// words hold its run's tic already, where the write is skipped and counted.
bool MirrorWritesUserVar(const AActor *pActor);

// [Kaori-Chani] Marks the random draws as a mirror's setter starts, before its value is worked out.
void MarkMirrorUserWrite();

// [Kaori-Chani] A mirror's write at pAt, logged at its run's tic to go again over a later told set:
// by fn where nothing drew since the mark, else by its value, counted.
void NoteMirrorUserWrite(AActor *pActor, const void *pAt, unsigned int bytes, UvRerunFn fn,
	const void *pWhat, int index);

// [Kaori-Chani] What the mirror running a missile action aims at when its target is gone: a point
// back along its velocity (ComputeTrailFallback), or NULL to keep the action's own test.
AActor* MirrorTrailAim(AActor *pSelf, int aimMode, int ptr);

// [Kaori-Chani] What a missile action on pSelf aims at in place of pRef: a player where this client
// draws it when pSelf is a mirror, and MirrorTrailAim's point when pRef is NULL.
AActor* MirrorAimRef(AActor *pSelf, AActor *pRef, int aimMode, int ptr);

// [MGOOOOOO] One flag word (SNAPFW_*) of the actor pActor shows: its own, but for a mirror, which is parked with bits of its own, its legacy copy's, else its class's with the wire's changes.
DWORD ShownFlagWord(const AActor* pActor, int word);

// The player number a mirror stands in for, or -1, by the reserved id rule
// (3.1), since a mirror's NetID is 0.
int MirrorPlayerNum(const AActor* pActor);

// [MGOOOOOO] On a client, as a player gives up their old body: its mirror, a new id's and no player's, shows the skin it wears by this client's own files.
void NoteBodyLeft(const AActor* pBody);

// [Doruk-Aksoy] How many mirrors this client holds, and the k-th with its snapshot id, for the bridge's world.actors; NULL past the count or for a slot already dropped.
unsigned int MirrorCount();
AActor* MirrorAt(unsigned int k, unsigned int& id);
// [Doruk-Aksoy] features/actor-sync: every mirror given its id's synced keys again, for a handle table
// that started over.
void GiveMirrorsSyncKeys();
// [Kaori-Chani] The k-th mirror if it stands in for its actor, else NULL: with MirrorCount, the
// walk a search adds after its thinker walk, which never reaches STAT_INFO.
AActor* StandingMirrorAt(unsigned int k, unsigned int& id);
// [Kaori-Chani] Whether a mirror's actor is dead on the server, by the wire's corpse bit, which
// its class health can't say until mirror health is carried.
bool MirrorIsDead(const AActor* pActor);
// [Kaori-Chani] How many living mirrors that stand in for their actors `counts` keeps, for ACS
// ThingCount's walk with tid 0.
int CountStandingMirrors(const std::function<bool(AActor*)>& counts);
// [Kaori-Chani] The first mirror standing in for an actor of `type` or a subclass in `pSector`, in
// the table's order, else NULL: what a search for the first such actor adds after its walk.
AActor* FirstStandingMirrorIn(const PClass* type, const sector_t* pSector);
// [Kaori-Chani] A client's own trace and its hit, counted for the [snap] shots line, and the id
// its shot log records: a mirror's snapshot id, else the NetID, -1 for no actor.
int ClientShotHit(const AActor* pShooter, const AActor* pHit);
// [Kaori-Chani] A puff this client's player predicted on `pVictim`, kept for a server's to pair.
void NotePredictedPuff(const AActor* pPuff, const AActor* pSource, const AActor* pVictim);
// [Kaori-Chani] A puff, copy or new mirror from the server: a double of a predicted puff it pairs.
void NoteServerPuff(const AActor* pPuff);

// Destroys every mirror actor, in a live level only; a level going away
// calls LevelUnloaded instead.
void GhostClearAll();

// Map units a tic this class can cover, from its default Speed (0 unknown).
unsigned int SpeedForClass(unsigned int classId);

// Drops every mirror reference without dereferencing any, and the ghost table,
// as every level teardown must.
void LevelUnloaded();

// [Kaori-Chani] SetDefaultSkybox's Execute: keeps the server's default skybox by net id and makes
// the actor holding it the default, now or as its mirror enters; 0 is none.
void TakeDefaultSkybox(unsigned int netID);

// [Kaori-Chani] FuaSectorSkybox's Execute: sets the sector's no-skybox bits and keeps each plane's
// viewpoint by net id, pointing the plane at it now or as its mirror enters; 0 leaves a plane.
void TakeSectorSkybox(sector_t *pSector, unsigned int ceiling, unsigned int floor,
	bool noCeiling, bool noFloor);

// [Kaori-Chani] A sound command's Execute whose parse found no actor: a loop's start, stop, volume
// or pitch kept by that net id until its mirror enters, else stock's warning.
void KeepSoundStart(const char *commandName, int channel, const char *sound, float volume,
	float attenuation, int pitch);
void KeepSoundStop(const char *commandName, int channel);
void KeepSoundVolume(const char *commandName, int channel, float volume);
void KeepSoundPitch(const char *commandName, int channel, int pitch);

// [Kaori-Chani] FuaThingModelData's Execute: keeps the text by the net id its parse named, for a
// mirror yet to enter, and returns that id's mirror already here, else NULL.
AActor* KeepModelText(const char *text);

// [Kaori-Chani] P_MovePsprites' two calls about a remote player on a client: before its layers run,
// the attack buttons its record told, and after them, the records since its last think settled.
void TakeToldButtons(player_t *player);
void SettlePsprites(player_t *player);

// [Kaori-Chani] Whether a remote player's records say when its weapon fires, not its ready state.
bool RecordsFire(const player_t *player);

// [Kaori-Chani] The class a remote player's shot told now came from, by their newest record, which
// this client's ready weapon may be behind; NULL where the ready one is all there is to go by.
const PClass *ShotWeaponClass(const player_t *player);

// [Kaori-Chani] Whether a remote player's raise, at its top here, waits there for the record that
// has the weapon up on the server, which runs Ready's entry.
bool RaiseWaits(const player_t *player);

// [Kaori-Chani] A client tic's start: the tic every remote player's records are played at goes on,
// where the client buffers move commands (cl_buffercommands).
void PlayTic(bool bBuffers);
// [Kaori-Chani] After it and before the thinkers: every played player's own actor is put where this
// tic shows them, so its scripts read them as legacy's do, whose pawns move first.
void PlacePlayed();
// [MGOOOOOO] After it: every hidden copy that moved since the last frame's run, or moves on between records, is put where its mirror will be drawn as the tic ends, for this tic's scripts, warps and icons, as legacy's copies stood by then.
void PlaceCopies();
// [Kaori-Chani] Keeps a view UpdatePlayerExtraData tells for the watched player's next record;
// false for a player whose records aren't held, whose view is set as the command has it.
bool TakeWatchedView(const player_t *player, const SnapWatchView &view);
// [Kaori-Chani] A teleport or a spawn moved a player: nothing older moves them back.
void PlayerMoved(player_t *player);

// [Kaori-Chani] A jump the server's weapon or flash took, its states as a record names them, kept
// for the record that includes its number, or taken at once where no records of that player's come.
void OnWeaponJump(player_t *player, int position, const PClass *weapon, WORD fromState,
	WORD toState, BYTE number);
// [Kaori-Chani] P_SetPsprite's question once a state's action has run: where a kept jump takes the
// layer from it, or NULL.
FState* TakeToldJump(const player_t *player, int position, FState *state);

// [Kaori-Chani] A player's switch told by the server, and by it which waiting records are older.
void NoteWeaponSwitch(const player_t *player);
// [Kaori-Chani] A player's weapon brought up in place of `pAway`'s, or none, and each state its
// layer runs, by which a record that comes mid-raise knows whether Ready's entry has run.
void NoteWeaponRaise(const player_t *player, const PClass *pAway);
void NoteWeaponState(const player_t *player, const FState *state);

// [Kaori-Chani] A script wrote a look (SNAP_OWN_*) on an actor, which a client shows on another
// player's mirror, their pawn being hidden, till the server's own moves.
// [MGOOOOOO] And below level 3 on any mirror, as a script finds the hidden legacy copy there.
void NoteScriptLook(const AActor *pActor, unsigned int look);
// [MGOOOOOO] This client itself placed or turned an actor (SNAP_OWN_X on), by a script or A_FaceConsolePlayer, which its mirror and the copy behind it keep as long.
void NoteOwnPose(const AActor *pActor, unsigned int own);
// [Kaori-Chani] A player's new pawn, on which none was written.
void ForgetScriptLooks(unsigned int player);

// [Kaori-Chani] A player's leaving, whose slot's next player their buttons must not fire for.
void ForgetPlayerWeapon(unsigned int player);

// Enable/disable ghost mirroring because live snapshot traffic started or
// stopped, without the player toggling anything.
void GhostsFromNetwork(bool active);

// [Doruk-Aksoy] Whether snapshot traffic is on and mirrors are made, as GhostsFromNetwork last set it.
bool GhostsOn();

}} // namespace zx::netsnapshot

// [Kaori-Chani] cl_main.cpp's: change-model's TakeFromServer for a mirror, which this module can't
// include, since change-model reaches it through net-replication.
void CLIENT_TakeModelText( AActor *pActor, const char *text );

#endif // ZX_NETSNAPSHOT_GHOSTACTOR_H
