// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-methods/computation/methodnoops_compute.h"

namespace zx { namespace decoratemethods {

// [Doruk-Aksoy] uzdoom@a8e7a7c9c9 actor.zs, morph.zs, attacks.zs, minotaur.zs, base.zs, doombase.zs and compatibility.zs, as each writes it.
namespace {

const char *const kDeclarations[] = {
	// [Doruk-Aksoy] Changes to the actor, until PR 4.
	"void AddZ(double zadd, bool moving = true)",
	"void SetZ(double z)",
	"void Thrust(double speed = 1e37, double angle = 1e37)",
	"void VelFromAngle(double speed = 1e37, double angle = 1e37)",
	"void Vel3DFromAngle(double speed, double angle, double pitch)",
	"void ChangeTid(int newtid)",
	"void SetTag(string defstr = \"\")",
	"void SetShade(color col)",
	"void SetDamage(int dmg)",
	"void RestoreDamage()",
	"void RestoreRenderStyle()",
	"void ClearBounce()",
	"void ClearCounters()",
	"bool SetStateLabel(statelabel st, bool nofunction = false)",
	"void SetIdle(bool nofunction = false)",
	"void Revive()",
	"bool RaiseMobj(double speed)",
	"bool SinkMobj(double speed)",
	"bool TriggerPainChance(Name mod, bool forcedPain = false)",
	"void SetMorphTics(int dur)",
	"void SetMorphExitFlash(class<Actor> flash)",
	"bool UndoMonsterMorph(bool force = false)",
	"bool CheckUnmorph()",
	"bool UpdateWaterLevel(bool splash = true)",
	"void AdjustFloorClip()",
	"void FindFloorCeiling(int flags = 0)",
	"void CheckFakeFloorTriggers(double oldz, bool oldz_has_viewheight = false)",
	"bool CheckFor3DFloorHit(double z, bool trigger)",
	"bool CheckFor3DCeilingHit(double z, bool trigger)",
	"bool CheckBossDeath()",
	"void Destroy()",
	// [Doruk-Aksoy] Spawns, effects and secrets, until PR 5.
	"Actor Spawn(class<Actor> type, vector3 pos = (0,0,0), int replace = NO_REPLACE)",
	"Actor SpawnClientSide(class<Actor> type, vector3 pos = (0,0,0), int replace = NO_REPLACE)",
	"Actor SpawnMissileAngle(class<Actor> type, double angle, double vz)",
	"Actor SpawnMissileAngleZ(double z, class<Actor> type, double angle, double vz, Actor owner = null)",
	"Actor SpawnMissileAngleZSpeed(double z, class<Actor> type, double angle, double vz, double speed, Actor owner = null, bool checkspawn = true)",
	"bool CheckMissileSpawn(double maxdist)",
	"void SpawnDirt(double radius)",
	"void DrawSplash(int count, double angle, int kind)",
	"bool HitFloor()",
	"void CheckSplash(double distance)",
	"void TraceBleedAngle(int damage, double angle, double pitch)",
	"void GiveSecret(bool printmsg = true, bool playsound = true)",
	"int ACS_ScriptCall(name script, int arg1=0, int arg2=0, int arg3=0, int arg4=0)",
	// [Doruk-Aksoy] Sound and music, until PR 6.
	"void PlayActiveSound()",
	"void PlayPushSound()",
	"void PlayBounceSound(bool onFloor, double volume = 1.0)",
	"void Howl()",
	"void S_StartSound(Sound sound_id, int channel, int flags = 0, float volume = 1, float attenuation = ATTN_NORM, float pitch = 0.0, float startTime = 0.0)",
	"void S_Sound(Sound sound_id, int channel, float volume = 1, float attenuation = ATTN_NORM, float pitch = 0.0, float startTime = 0.0)",
	"void MarkSound(Sound snd)",
	"bool S_ChangeMusic(String music_name, int order = 0, bool looping = true, bool force = false)",
	"void SetMusicVolume(float vol)",
	"SeqNode StartSoundSequence(Name seqname, int modenum)",
	"SeqNode StartSoundSequenceID(int sequence, int type, int modenum, bool nostop = false)",
	"void StopSoundSequence()",
	"void S_PauseSound(bool notmusic, bool notsfx)",
	"void S_ResumeSound(bool notsfx)",
	// [Doruk-Aksoy] Monster movement and search, until PR 7.
	"void NewChaseDir()",
	"void RandomChaseDir()",
	"bool MonsterMove()",
	"bool TryWalk()",
	"void FaceMovementDirection()",
	"bool LookForEnemies(bool allaround, LookExParams params = null)",
	"bool LookForMonsters()",
	"bool LookForPlayers(bool allaround, LookExParams params = null)",
	"bool LookForTid(bool allaround, LookExParams params = null)",
	// [Doruk-Aksoy] For good: vector values DECORATE has no use for, engine hooks, wall-clock time and rumble.
	"vector2 Vec2Angle(double length, double angle, bool absolute = false)",
	"vector2 Vec2Offset(double x, double y, bool absolute = false)",
	"vector3 Vec2OffsetZ(double x, double y, double atz, bool absolute = false)",
	"vector3 Vec3Angle(double length, double angle, double z = 0, bool absolute = false)",
	"vector3 Vec3Offset(double x, double y, double z, bool absolute = false)",
	"Vector2 AngleToVector(double angle, double length = 1)",
	"vector3, int G_PickDeathmatchStart()",
	"vector3, int G_PickPlayerStart(int pnum, int flags = 0)",
	"double, double GetFriction()",
	"void Tick()",
	"void BeginPlay()",
	"void PostBeginPlay()",
	"void OnDestroy()",
	"void OnLoad()",
	"void Travelled()",
	"void PreTravelled()",
	"void AddToTravellingList()",
	"void ChangeStatNum(int stat)",
	"bool ShouldSpawn()",
	"void MarkPrecacheSounds()",
	"void HandleSpawnFlags()",
	"void RemoveFromHash()",
	"void CheckPortalTransition(bool linked = true)",
	"void FallAndSink(double grav, double oldfloorz)",
	"bool Grind(bool items)",
	"Actor, int, int MorphedDeath()",
	"bool OnGiveSecret(bool printmsg, bool playsound)",
	"void PlayDiveOrSurfaceSounds(int oldlevel)",
	"void ClearInterpolation()",
	"void ClearFOVInterpolation()",
	"void EnableNetworking(bool enable)",
	"Name ValidateNameIndex(int index)",
	"class<Object> FindClass(Name cls, class<Object> baseType = null)",
	"Function<void> FindFunction(Class<Object> cls, Name fn)",
	"DropItem GetDropItems()",
	"TerrainDef GetFloorTerrain()",
	"uint GetNetworkID()",
	"double GetPhysicsTimeStep()",
	"int FindUniqueTid(int start = 0, int limit = 0)",
	"void C_MidPrint(string fontname, string textlabel, bool bold = false)",
	"uint MSTime()",
	"double MSTimeF()",
	"void PlayerTeleportedMakeRumble()",
	"void PlayerUsedSomethingMakeRumble(int activationType, int levelNum, int lineNum, int lineSpecial)",
};

} // namespace

const char *const *ComputeNoOpMethodDeclarations(size_t *count)
{
	*count = sizeof(kDeclarations) / sizeof(kDeclarations[0]);
	return kDeclarations;
}

}} // namespace zx::decoratemethods
