// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Script event handlers in FUA: the native classes and the events' payloads, as UZDoom's events.h declares them.
#pragma once

#include "dobject.h"
#include "name.h"
#include "zstring.h"
#include "features/zscript/utility/vectors.h"
#include "features/zscript/computation/events_compute.h"

class AActor;
struct event_t;
struct FState;
struct line_t;
struct sector_t;
struct PClass;

// [rc4l] A handler that lives from the game's start to its end, or with DEventHandler for one level.
class DStaticEventHandler : public DObject
{
	DECLARE_CLASS (DStaticEventHandler, DObject)
public:
	int Order = 0;
	bool IsUiProcessor = false;
	bool RequireMouse = false;

	virtual bool IsStatic () { return true; }
	void Serialize (FArchive &arc);
	void Destroy ();
};

class DEventHandler : public DStaticEventHandler
{
	DECLARE_CLASS (DEventHandler, DStaticEventHandler)
public:
	bool IsStatic () { return false; }
};

namespace zs {

// [rc4l] UZDoom's FWorldEvent; RailParams is left out, so a handler that reads it does not compile.
struct FWorldEvent
{
	bool IsSaveGame = false;
	bool IsReopen = false;
	FString NextMap;
	AActor *Thing = nullptr;
	AActor *Inflictor = nullptr;
	int Damage = 0;
	AActor *DamageSource = nullptr;
	FName DamageType = NAME_None;
	int DamageFlags = 0;
	double DamageAngle = 0;
	line_t *ActivatedLine = nullptr;
	int ActivationType = 0;
	bool ShouldActivate = true;
	int DamageSectorPart = 0;
	line_t *DamageLine = nullptr;
	sector_t *DamageSector = nullptr;
	int DamageLineSide = -1;
	DVector3 DamagePosition = { 0, 0, 0 };
	bool DamageIsRadius = false;
	int NewDamage = 0;
	FState *CrushedState = nullptr;
	int AttackLineFlags = 0;
	double AttackAngle = 0;
	double AttackPitch = 0;
	double AttackDistance = 0;
	DVector3 AttackPos = { 0, 0, 0 };
	double AttackOffsetForward = 0;
	double AttackOffsetSide = 0;
	double AttackZ = 0;
	PClass *AttackPuffType = nullptr;
};

struct FPlayerEvent
{
	int PlayerNumber = 0;
	bool IsReturn = false;
};

// [rc4l] A console, network or interface event: who sent it, its name and three integers, and whether a command typed it.
struct FConsoleEvent
{
	int Player = -1;
	FString Name;
	int Args[3] = { 0, 0, 0 };
	bool IsManual = false;
};

struct FReplaceEvent
{
	PClass *Replacee = nullptr;
	PClass *Replacement = nullptr;
	bool IsFinal = false;
};

struct FReplacedEvent
{
	PClass *Replacee = nullptr;
	PClass *Replacement = nullptr;
	bool IsFinal = false;
};

// [rc4l] UZDoom's FRenderEvent, read from the console player's camera as the HUD is recorded, once a tic, so FracTic is 0.
struct FRenderEvent
{
	DVector3 ViewPos = { 0, 0, 0 };
	double ViewAngle = 0;
	double ViewPitch = 0;
	double ViewRoll = 0;
	double FracTic = 0;
	AActor *Camera = nullptr;
};

// [rc4l] A GUI event as a script's UiEvent holds it.
struct FUiEvent
{
	int Type;
	FString KeyString;
	int KeyChar;
	int MouseX;
	int MouseY;
	bool IsShift;
	bool IsCtrl;
	bool IsAlt;
};

// [rc4l] A game event as a script's InputEvent holds it.
struct FInputEvent
{
	int Type;
	int KeyScan;
	FString KeyString;
	int KeyChar;
	int MouseX;
	int MouseY;
};

FUiEvent UiEventOf(const event_t &ev);
FInputEvent InputEventOf(const event_t &ev);

// [rc4l] Every event some registered handler overrides, one bit each, which the engine checks before it builds a payload.
extern uint64_t HandledEvents;

// [rc4l] Unregisters and destroys every handler, as a restart frees their classes.
void ShutdownEventHandlers();

// [rc4l] Sends an event to the static handlers and the level's on this machine, client or server, for the ui events and the network events' own scheduling.
void SendEventHere(EScriptEvent ev, void *payload);

} // namespace zs
