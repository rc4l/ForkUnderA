// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_PLAYERFIELDS_COMPUTE_H
#define ZX_PLAYERFIELDS_COMPUTE_H

#include <cstdint>

#include "features/acs-fields/computation/fields_compute.h"

namespace zx { namespace playerfields {

// [Doruk-Aksoy] The ACS function number, by the handles' block.
enum Function
{
	kHandlePlayer = 24025,
};

// [Doruk-Aksoy] How a player field is held and how ACS sees it: numbers, text by name, a handle, or the class's own values.
enum Kind
{
	kInt,
	kFixed,
	kSingle,			// [Doruk-Aksoy] a float, read and written as ACS fixed point
	kBool,
	kName,				// [Doruk-Aksoy] an FName, as a string
	kInventoryClass,	// [Doruk-Aksoy] a class pointer to an Inventory class, by name
	kActorClass,		// [Doruk-Aksoy] a class pointer to any actor class, by name
	kTexture,			// [Doruk-Aksoy] an FTextureID, by texture name
	kSprite,			// [Doruk-Aksoy] a sprite number, by its four letters, "" for none
	kInventory,			// [Doruk-Aksoy] an inventory pointer, as a handle
	kSoundClass,		// [Doruk-Aksoy] the player's sound class, as APROP_SoundClass reads and writes it
	kMetaString,		// [Doruk-Aksoy] a string the class holds
	kMetaName,			// [Doruk-Aksoy] a name the class holds
	kMetaFixed,			// [Doruk-Aksoy] a fixed value the class holds
	kMetaLowByte,		// [Doruk-Aksoy] the low byte of an int the class holds
	kMetaHighByte,		// [Doruk-Aksoy] the second byte of an int the class holds
};

// [Doruk-Aksoy] Which ACS actor property a write goes through, so its sends and side effects are that property's own.
enum Route
{
	kRouteNone,
	kRouteJumpZ,
	kRouteViewHeight,
	kRouteMaxHealth,
	kRouteSoundClass,
	kRouteMvType,
	kRouteRejumpDelay,
};

// [Doruk-Aksoy] Whether a savegame holds the field: from before this feature, from the version that added the rest, or never (the class's own).
enum Save
{
	kSaveOld,
	kSaveNew,
	kSaveNone,
};

// [Doruk-Aksoy] Every field, as ZScript's PlayerPawn names it, then the fork's own by member name; a pawn's member of that name holds it.
// [Doruk-Aksoy] X(name, kind, count, writable, route, save); writable follows ZScript: plain fields yes, meta no, PlayerFlags hidden.
#define ZX_PLAYER_MEMBER_FIELDS(X) \
	X(crouchsprite, kSprite, 1, true, kRouteNone, kSaveNew) \
	X(MaxHealth, kInt, 1, true, kRouteMaxHealth, kSaveOld) \
	X(MugShotMaxHealth, kInt, 1, true, kRouteNone, kSaveNew) \
	X(RunHealth, kInt, 1, true, kRouteNone, kSaveOld) \
	X(InvFirst, kInventory, 1, false, kRouteNone, kSaveOld) \
	X(InvSel, kInventory, 1, false, kRouteNone, kSaveOld) \
	X(JumpZ, kFixed, 1, true, kRouteJumpZ, kSaveOld) \
	X(GruntSpeed, kFixed, 1, true, kRouteNone, kSaveOld) \
	X(FallingScreamMinSpeed, kFixed, 1, true, kRouteNone, kSaveOld) \
	X(FallingScreamMaxSpeed, kFixed, 1, true, kRouteNone, kSaveOld) \
	X(ViewHeight, kFixed, 1, true, kRouteViewHeight, kSaveNew) \
	X(ForwardMove1, kFixed, 1, true, kRouteNone, kSaveOld) \
	X(ForwardMove2, kFixed, 1, true, kRouteNone, kSaveOld) \
	X(ForwardMove3, kFixed, 1, true, kRouteNone, kSaveNew) \
	X(ForwardMove4, kFixed, 1, true, kRouteNone, kSaveNew) \
	X(SideMove1, kFixed, 1, true, kRouteNone, kSaveOld) \
	X(SideMove2, kFixed, 1, true, kRouteNone, kSaveOld) \
	X(SideMove3, kFixed, 1, true, kRouteNone, kSaveNew) \
	X(SideMove4, kFixed, 1, true, kRouteNone, kSaveNew) \
	X(ScoreIcon, kTexture, 1, true, kRouteNone, kSaveOld) \
	X(SpawnMask, kInt, 1, true, kRouteNone, kSaveOld) \
	X(MorphWeapon, kName, 1, true, kRouteNone, kSaveOld) \
	X(AttackZOffset, kFixed, 1, true, kRouteNone, kSaveNew) \
	X(FullHeight, kFixed, 1, true, kRouteNone, kSaveOld) \
	X(UseRange, kFixed, 1, true, kRouteNone, kSaveOld) \
	X(AirCapacity, kFixed, 1, true, kRouteNone, kSaveOld) \
	X(TeleportFreezeTime, kInt, 1, false, kRouteNone, kSaveNone) \
	X(FlechetteType, kInventoryClass, 1, true, kRouteNone, kSaveOld) \
	X(DamageFade, kInt, 1, true, kRouteNone, kSaveOld) \
	X(FlyBob, kFixed, 1, true, kRouteNone, kSaveNew) \
	X(ViewBob, kFixed, 1, true, kRouteNone, kSaveNew) \
	X(ViewBobSpeed, kFixed, 1, true, kRouteNone, kSaveNew) \
	X(WaterClimbSpeed, kFixed, 1, true, kRouteNone, kSaveNew) \
	X(MvType, kInt, 1, true, kRouteMvType, kSaveOld) \
	X(RejumpDelay, kInt, 1, true, kRouteRejumpDelay, kSaveOld) \
	X(AirAcceleration, kFixed, 1, true, kRouteNone, kSaveNew) \
	X(VelocityCap, kFixed, 1, true, kRouteNone, kSaveNew) \
	X(GroundAcceleration, kSingle, 1, true, kRouteNone, kSaveNew) \
	X(GroundFriction, kSingle, 1, true, kRouteNone, kSaveNew) \
	X(CpmAirAcceleration, kSingle, 1, true, kRouteNone, kSaveNew) \
	X(CpmMaxForwardAngleRad, kSingle, 1, true, kRouteNone, kSaveNew) \
	X(CrouchScale, kFixed, 1, true, kRouteNone, kSaveNew) \
	X(CrouchChangeSpeed, kFixed, 1, true, kRouteNone, kSaveNew) \
	X(FootstepInterval, kInt, 1, true, kRouteNone, kSaveNew) \
	X(FootstepVolume, kSingle, 1, true, kRouteNone, kSaveNew) \
	X(FootstepsEnabled1, kBool, 1, true, kRouteNone, kSaveNew) \
	X(FootstepsEnabled2, kBool, 1, true, kRouteNone, kSaveNew) \
	X(FootstepsEnabled3, kBool, 1, true, kRouteNone, kSaveNew) \
	X(FootstepsEnabled4, kBool, 1, true, kRouteNone, kSaveNew) \
	X(JumpXY, kFixed, 1, true, kRouteNone, kSaveNew) \
	X(JumpDelay, kInt, 1, true, kRouteNone, kSaveNew) \
	X(SecondJumpXY, kFixed, 1, true, kRouteNone, kSaveNew) \
	X(SecondJumpZ, kFixed, 1, true, kRouteNone, kSaveNew) \
	X(SecondJumpDelay, kInt, 1, true, kRouteNone, kSaveNew) \
	X(SecondJumpAmount, kInt, 1, true, kRouteNone, kSaveNew) \
	X(DoubleTapMaxTics, kInt, 1, true, kRouteNone, kSaveNew) \
	X(CrouchSlideAcceleration, kSingle, 1, true, kRouteNone, kSaveNew) \
	X(CrouchSlideFriction, kSingle, 1, true, kRouteNone, kSaveNew) \
	X(CrouchSlideMaxTics, kSingle, 1, true, kRouteNone, kSaveNew) \
	X(CrouchSlideRegen, kSingle, 1, true, kRouteNone, kSaveNew) \
	X(CrouchSlideEffectInterval, kInt, 1, true, kRouteNone, kSaveNew) \
	X(WallClimbSpeed, kFixed, 1, true, kRouteNone, kSaveNew) \
	X(WallClimbFriction, kSingle, 1, true, kRouteNone, kSaveNew) \
	X(WallClimbMaxTics, kSingle, 1, true, kRouteNone, kSaveNew) \
	X(WallClimbRegen, kSingle, 1, true, kRouteNone, kSaveNew) \
	X(WallClimbEffectInterval, kInt, 1, true, kRouteNone, kSaveNew) \
	X(AirWallRunMaxTics, kSingle, 1, true, kRouteNone, kSaveNew) \
	X(AirWallRunRegen, kSingle, 1, true, kRouteNone, kSaveNew) \
	X(AirWallRunMinVelocity, kFixed, 1, true, kRouteNone, kSaveNew) \
	X(EffectActors, kActorClass, 3, true, kRouteNone, kSaveNew)

// [Doruk-Aksoy] The fields the class holds rather than the pawn, read-only as ZScript's meta, but the sound class; Y(name, kind, count, writable, route, meta), meta naming the APMETA_ value.
#define ZX_PLAYER_CLASS_FIELDS(Y) \
	Y(SoundClass, kSoundClass, 1, true, kRouteSoundClass, SoundClass) \
	Y(Portrait, kMetaString, 1, false, kRouteNone, Portrait) \
	Y(Slot, kMetaString, 10, false, kRouteNone, Slot0) \
	Y(HexenArmor, kMetaFixed, 5, false, kRouteNone, Hexenarmor0) \
	Y(HealingRadiusType, kMetaName, 1, false, kRouteNone, HealingRadius) \
	Y(InvulMode, kMetaName, 1, false, kRouteNone, InvulMode) \
	Y(Face, kMetaString, 1, false, kRouteNone, Face) \
	Y(ColorRangeStart, kMetaLowByte, 1, false, kRouteNone, ColorRange) \
	Y(ColorRangeEnd, kMetaHighByte, 1, false, kRouteNone, ColorRange)

struct Field
{
	const char *name;
	Kind kind;
	int count;			// [Doruk-Aksoy] 1, or an array's length
	bool writable;
	Route route;
	Save save;
};

// [Doruk-Aksoy] How many fields there are, the pawn's members first.
int ComputeFieldCount();
int ComputeMemberFieldCount();

// [Doruk-Aksoy] Field `index`, which must be below ComputeFieldCount.
const Field &ComputeFieldAt(int index);

// [Doruk-Aksoy] The index of the field named `name`, any case, or -1.
int ComputeFieldIndex(const char *name);

// [Doruk-Aksoy] Whether ACS reads and writes the field as a string.
bool ComputeIsText(Kind kind);

// [Doruk-Aksoy] A number field's shape for acs-fields' reads and writes; kFieldNone for any other kind.
zx::acsfields::FieldShape ComputeNumberShape(const Field &field);

// [Doruk-Aksoy] Whether a script may write the field here: a writable field, element in range, never on a netgame's client.
bool ComputeWriteAllowed(const Field &field, int index, bool netClient);

// [Doruk-Aksoy] Whether a write is sent by this feature's command, rather than by its property's own or not at all.
bool ComputeSends(const Field &field);

// [Doruk-Aksoy] Whether a savegame of `saveVersion` holds the field in the block the version `newVersion` added.
bool ComputeSavedInBlock(const Field &field, int saveVersion, int newVersion);

// [Doruk-Aksoy] Whether a client takes the command for field `index`, element `element`: one the command sends, in range.
bool ComputeWireOk(int index, int element);

// [Doruk-Aksoy] fua_HandlePlayer: the player number of a handle's actor, or -1 for no player, a corpse left behind, or a doll unless `dolls`.
int ComputeHandlePlayer(bool hasPlayer, bool isPlayersBody, bool dolls, int playerNumber);

}} // namespace zx::playerfields

#endif
