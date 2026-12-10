// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Script event handlers on FUA, after UZDoom's events.cpp: the game's static handlers and the level's, each event calling only the handlers that override it, and only where play code runs; input goes to them where it is typed.

#include <atomic>

#include "actor.h"
#include "d_event.h"
#include "d_gui.h"
#include "d_player.h"
#include "doomdef.h"
#include "doomstat.h"
#include "farchive.h"
#include "g_level.h"
#include "gi.h"
#include "info.h"
#include "p_local.h"
#include "r_defs.h"
#include "v_text.h"
#include "features/zscript/engine/events.h"
#include "features/zscript/inputwants.h"
#include "features/net-session/netrole.h"
#include "features/handoff/gamethread.h"

// [rc4l] Registered with the engine's macro, before the library's compat headers redefine it for ported files.
IMPLEMENT_CLASS (DStaticEventHandler)
IMPLEMENT_CLASS (DEventHandler)

// [rc4l] DECORATE's action macro of the same name, which the engine headers bring; these natives are the VM's.
#undef DEFINE_ACTION_FUNCTION

#include "features/zscript/zscript.h"
#include "features/zscript/vm/vm.h"
#include "features/zscript/core/types.h"
#include "features/zscript/interface/eventslots.h"
#include "features/zscript/interface/loader.h"
#include "features/zscript/interface/scriptcall.h"
#include "features/zscript/computation/fixedfield_compute.h"
#include "features/zscript/computation/overridemask_compute.h"
#include "features/zscript/computation/inputevents_compute.h"
#include "features/zscript/engine/screen.h"

namespace zs {

uint64_t HandledEvents = 0;

namespace {

// [rc4l] One set of handlers in order, and per event the ones that override it.
struct HandlerList
{
	TArray<DStaticEventHandler *> All;
	TArray<DStaticEventHandler *> Overriding[EV_Count];
	uint64_t Handled = 0;

	bool Holds(DStaticEventHandler *handler) const
	{
		for (auto h : All) if (h == handler) return true;
		return false;
	}

	DStaticEventHandler *Find(const PClass *type) const
	{
		for (auto h : All) if (h->GetClass() == type) return h;
		return nullptr;
	}
};

HandlerList Statics, Levels;

// [rc4l] The players whose PlayerEntered waits for the level to finish loading, as UZDoom sends it after every spawn.
TArray<int> EnteredWhileLoading;
bool Loading = false;
bool NewGamePending = false;


void Rebuild(HandlerList &list)
{
	list.Handled = 0;
	for (auto &overriding : list.Overriding) overriding.Clear();
	for (auto h : list.All)
	{
		const uint64_t mask = EventMask(h->GetClass());
		list.Handled |= mask;
		for (int ev = 0; ev < EV_Count; ev++)
		{
			if (mask & ComputeEventBit(EScriptEvent(ev))) list.Overriding[ev].Push(h);
		}
	}
	HandledEvents = Statics.Handled | Levels.Handled;
}

// [rc4l] Calls one handler's override with its payload, if the event has one; a script abort ends the game, as on UZDoom.
void Call(DStaticEventHandler *h, EScriptEvent ev, void *payload)
{
	VMValue params[2] = { (DObject *)h, payload };
	CallScript(EventFunction(h->GetClass(), ev), params, payload != nullptr ? 2 : 1, nullptr, 0, h->GetClass(), ScriptCallKind::Handler, ComputeScriptEvent(ev).Name);
}

// [rc4l] Calls each handler in a list that overrides the event, in order or backwards, skipping any destroyed on the way.
void CallList(HandlerList &list, EScriptEvent ev, void *payload, bool backwards)
{
	if (list.Overriding[ev].Size() == 0) return;
	TArray<DStaticEventHandler *> handlers = list.Overriding[ev];
	const int count = (int)handlers.Size();
	for (int i = 0; i < count; i++)
	{
		DStaticEventHandler *h = handlers[backwards ? count - 1 - i : i];
		if (!(h->ObjectFlags & OF_EuthanizeMe)) Call(h, ev, payload);
	}
}

// [rc4l] Runs one handler's UiProcess or InputProcess, true when it took the event.
bool CallProcess(DStaticEventHandler *h, EScriptEvent ev, void *payload)
{
	int taken = 0;
	VMReturn ret(&taken);
	VMValue params[2] = { (DObject *)h, payload };
	CallScript(EventFunction(h->GetClass(), ev), params, 2, &ret, 1, h->GetClass(), ScriptCallKind::Handler, ComputeScriptEvent(ev).Name);
	return taken != 0;
}

// [rc4l] Offers an input event to one list's handlers, last to first as UZDoom's Responder; true when one took it or a UI processor among them holds it back.
bool RespondList(HandlerList &list, const InputEventKind &kind, void *payload)
{
	bool anyUiProcessor = false;
	for (auto h : list.All) anyUiProcessor |= h->IsUiProcessor;
	if (ComputeInputHeldBack(kind, anyUiProcessor)) return true;
	const EScriptEvent ev = kind.Gui ? EV_UiProcess : EV_InputProcess;
	TArray<DStaticEventHandler *> handlers = list.Overriding[ev];
	for (int i = int(handlers.Size()) - 1; i >= 0; i--)
	{
		DStaticEventHandler *h = handlers[i];
		if ((h->ObjectFlags & OF_EuthanizeMe) || !ComputeHandlerTakesInput(kind, h->IsUiProcessor, h->RequireMouse)) continue;
		if (CallProcess(h, ev, payload)) return true;
	}
	return false;
}

// [rc4l] Whether a handler is a UI processor (bit 1) and one that requires the mouse (bit 2), as last read while no tic ran beside the main thread.
std::atomic<int> InputWants{0};

int ReadInputWants()
{
	if (!ScriptsLoaded()) return 0;
	if (zx::handoff::TicInFlight()) return InputWants.load(std::memory_order_relaxed);
	int wants = 0;
	for (HandlerList *list : { &Statics, &Levels })
		for (auto h : list->All) if (h->IsUiProcessor) wants |= h->RequireMouse ? 3 : 1;
	InputWants.store(wants, std::memory_order_relaxed);
	return wants;
}

// [rc4l] Which handlers an event goes to.
enum Audience
{
	ToStatics = 1,
	ToLevels = 2,
	ToBoth = ToStatics | ToLevels,
};

// [rc4l] Sends an event to the static handlers and then the level's, where play code runs and some handler overrides it.
void Send(EScriptEvent ev, void *payload = nullptr, int audience = ToBoth)
{
	if (!(HandledEvents & ComputeEventBit(ev)) || !PlayCodeRunsHere()) return;
	if (audience & ToStatics) CallList(Statics, ev, payload, false);
	if (audience & ToLevels) CallList(Levels, ev, payload, false);
}

bool Register(HandlerList &list, DStaticEventHandler *handler)
{
	if (handler == nullptr || (handler->ObjectFlags & OF_EuthanizeMe) || list.Holds(handler)) return false;
	if ((EventMask(handler->GetClass()) & ComputeEventBit(EV_OnRegister)) && PlayCodeRunsHere()) Call(handler, EV_OnRegister, nullptr);
	TArray<int> orders;
	for (auto h : list.All) orders.Push(h->Order);
	list.All.Insert(ComputeHandlerInsertAt(orders.Data(), orders.Size(), handler->Order), handler);
	GC::AddSoftRoot(handler);
	if (handler->IsStatic()) handler->ObjectFlags |= OF_Transient;
	Rebuild(list);
	return true;
}

bool Unregister(HandlerList &list, DStaticEventHandler *handler, bool destroying)
{
	if (!list.Holds(handler)) return false;
	if ((EventMask(handler->GetClass()) & ComputeEventBit(EV_OnUnregister)) && PlayCodeRunsHere()) Call(handler, EV_OnUnregister, nullptr);
	for (unsigned i = 0; i < list.All.Size(); i++)
	{
		if (list.All[i] == handler) list.All.Delete(i);
	}
	GC::DelSoftRoot(handler);
	handler->ObjectFlags &= ~OF_Transient;
	Rebuild(list);
	if (!destroying) handler->Destroy();
	return true;
}

void Shutdown(HandlerList &list)
{
	while (list.All.Size() > 0) Unregister(list, list.All.Last(), false);
}

// [rc4l] A handler class a GAMEINFO or MAPINFO list names, or null with a warning: the class may have been in a mod FUA skipped.
const PClass *HandlerClass(const FString &name)
{
	const PClass *type = PClass::FindClass(name.GetChars());
	if (type == nullptr || !type->IsDescendantOf(RUNTIME_CLASS(DStaticEventHandler)))
	{
		Printf(TEXTCOLOR_ORANGE "zscript: %s is no event handler class, so it does not run\n", name.GetChars());
		return nullptr;
	}
	return type;
}

void Start(HandlerList &list, const PClass *type)
{
	if (list.Find(type) == nullptr) Register(list, static_cast<DStaticEventHandler *>(type->CreateNew()));
}

FWorldEvent WorldEvent()
{
	FWorldEvent e;
	e.IsSaveGame = savegamerestore;
	e.IsReopen = level.FromSnapshot && !savegamerestore;
	return e;
}

void SendPlayer(EScriptEvent ev, int num)
{
	FPlayerEvent e;
	e.PlayerNumber = num;
	e.IsReturn = ev == EV_PlayerEntered && level.FromSnapshot;
	Send(ev, &e);
}

} // namespace

void SendEventHere(EScriptEvent ev, void *payload)
{
	if (!(HandledEvents & ComputeEventBit(ev))) return;
	CallList(Statics, ev, payload, false);
	CallList(Levels, ev, payload, false);
}

bool PlayCodeRunsHere()
{
	return !zx::net::InClientMode();
}

bool OverrideRunsHere(const DObject *self)
{
	return ComputeOverrideRunsHere(PlayCodeRunsHere(), self != nullptr && (self->ObjectFlags & OF_ClientSide) != 0);
}

unsigned NetObjectCount()
{
	return Statics.All.Size() + Levels.All.Size();
}

DObject *NetObject(unsigned index)
{
	if (index < Statics.All.Size()) return Statics.All[index];
	index -= Statics.All.Size();
	return index < Levels.All.Size() ? Levels.All[index] : nullptr;
}

void ShutdownEventHandlers()
{
	Shutdown(Levels);
	Shutdown(Statics);
	EnteredWhileLoading.Clear();
	Loading = false;
}

void StartStaticHandlers()
{
	Shutdown(Statics);
	if (!ScriptsLoaded()) return;
	for (const FString &name : gameinfo.EventHandlers)
	{
		const PClass *type = HandlerClass(name);
		if (type != nullptr && !type->IsDescendantOf(RUNTIME_CLASS(DEventHandler))) Start(Statics, type);
	}
	Send(EV_OnEngineInitialize, nullptr, ToStatics);
}

void NewGameStarting()
{
	if (level.info != nullptr && (Statics.Handled & ComputeEventBit(EV_WorldUnloaded)) && PlayCodeRunsHere())
	{
		FWorldEvent e = WorldEvent();
		CallList(Statics, EV_WorldUnloaded, &e, true);
	}
	// [rc4l] A loaded game is no new one.
	NewGamePending = !savegamerestore;
}

void StartMapHandlers()
{
	const bool newGame = NewGamePending;
	NewGamePending = false;
	Shutdown(Levels);
	Loading = true;
	EnteredWhileLoading.Clear();
	if (newGame) Send(EV_NewGame, nullptr, ToStatics);
	// [rc4l] A client makes the level's handlers too, for its ui code and the fields the server sends them, and runs none of their play code.
	if (!ScriptsLoaded() || savegamerestore) return;
	for (const FString &name : gameinfo.EventHandlers)
	{
		const PClass *type = HandlerClass(name);
		if (type != nullptr && type->IsDescendantOf(RUNTIME_CLASS(DEventHandler))) Start(Levels, type);
	}
	for (const FString &name : level.info->EventHandlers)
	{
		const PClass *type = HandlerClass(name);
		if (type == nullptr) continue;
		if (type->IsDescendantOf(RUNTIME_CLASS(DEventHandler))) Start(Levels, type);
		else Printf(TEXTCOLOR_ORANGE "zscript: %s is static, and a map's event handlers cannot be, so it does not run\n", name.GetChars());
	}
	if (newGame) Send(EV_NewGame, nullptr, ToLevels);
}

void LevelLoaded()
{
	Loading = false;
	for (int num : EnteredWhileLoading) SendPlayer(EV_PlayerEntered, num);
	EnteredWhileLoading.Clear();
	// [rc4l] A level's handlers that a save restored had their WorldLoaded when the level first loaded.
	FWorldEvent e = WorldEvent();
	Send(EV_WorldLoaded, &e, savegamerestore ? ToStatics : ToBoth);
}

void LevelUnloading(const char *nextMap)
{
	if (!(HandledEvents & ComputeEventBit(EV_WorldUnloaded)) || !PlayCodeRunsHere()) return;
	FWorldEvent e = WorldEvent();
	e.NextMap = nextMap != nullptr ? nextMap : "";
	CallList(Levels, EV_WorldUnloaded, &e, true);
	CallList(Statics, EV_WorldUnloaded, &e, true);
}

void ArchiveLevelHandlers(FArchive &arc)
{
	if (SaveVersion < 4578) return;
	if (arc.IsStoring())
	{
		arc.WriteCount(Levels.All.Size());
		for (auto h : Levels.All)
		{
			DObject *obj = h;
			arc.SerializeObject(obj, RUNTIME_CLASS(DStaticEventHandler));
		}
		return;
	}
	Shutdown(Levels);
	const DWORD count = arc.ReadCount();
	for (DWORD i = 0; i < count; i++)
	{
		DObject *obj = nullptr;
		arc.SerializeObject(obj, RUNTIME_CLASS(DStaticEventHandler));
		Register(Levels, static_cast<DStaticEventHandler *>(obj));
	}
}

void WorldThingSpawned(AActor *thing)
{
	if (!(HandledEvents & ComputeEventBit(EV_WorldThingSpawned)) || (thing->ObjectFlags & OF_EuthanizeMe)) return;
	FWorldEvent e = WorldEvent();
	e.Thing = thing;
	Send(EV_WorldThingSpawned, &e);
}

void WorldThingDied(AActor *thing, AActor *inflictor)
{
	if (!(HandledEvents & ComputeEventBit(EV_WorldThingDied)) || (thing->ObjectFlags & OF_EuthanizeMe)) return;
	FWorldEvent e = WorldEvent();
	e.Thing = thing;
	e.Inflictor = inflictor;
	Send(EV_WorldThingDied, &e);
}

void WorldThingRevived(AActor *thing)
{
	if (!(HandledEvents & ComputeEventBit(EV_WorldThingRevived))) return;
	FWorldEvent e = WorldEvent();
	e.Thing = thing;
	Send(EV_WorldThingRevived, &e);
}

void WorldThingDamaged(AActor *thing, AActor *inflictor, AActor *source, int damage, FName mod, int flags)
{
	if (!(HandledEvents & ComputeEventBit(EV_WorldThingDamaged))) return;
	FWorldEvent e = WorldEvent();
	e.Thing = thing;
	e.Inflictor = inflictor;
	e.DamageSource = source;
	e.Damage = damage;
	e.DamageType = mod;
	e.DamageFlags = flags;
	Send(EV_WorldThingDamaged, &e);
}

void WorldThingDestroyed(AActor *thing)
{
	if (!(HandledEvents & ComputeEventBit(EV_WorldThingDestroyed))) return;
	FWorldEvent e = WorldEvent();
	e.Thing = thing;
	Send(EV_WorldThingDestroyed, &e);
}

bool WorldLinePreActivated(line_t *line, AActor *actor, int activationType)
{
	if (!(HandledEvents & ComputeEventBit(EV_WorldLinePreActivated))) return true;
	FWorldEvent e = WorldEvent();
	e.Thing = actor;
	e.ActivatedLine = line;
	e.ActivationType = activationType;
	Send(EV_WorldLinePreActivated, &e);
	return e.ShouldActivate;
}

void WorldLineActivated(line_t *line, AActor *actor, int activationType)
{
	if (!(HandledEvents & ComputeEventBit(EV_WorldLineActivated))) return;
	FWorldEvent e = WorldEvent();
	e.Thing = actor;
	e.ActivatedLine = line;
	e.ActivationType = activationType;
	Send(EV_WorldLineActivated, &e);
}

void WorldLightning()
{
	FWorldEvent e = WorldEvent();
	Send(EV_WorldLightning, &e);
}

void WorldTick()
{
	Send(EV_WorldTick);
}

void UiTick()
{
	if (ScriptsLoaded()) SendEventHere(EV_UiTick, nullptr);
}

void PostUiTick()
{
	if (ScriptsLoaded()) SendEventHere(EV_PostUiTick, nullptr);
}

static_assert(InputEv_Mouse == EV_Mouse && InputEv_Gui == EV_GUI_Event && kGuiFirstMouseEvent == EV_GUI_FirstMouseEvent && kGuiLastMouseEvent == EV_GUI_LastMouseEvent, "inputevents_compute numbers the engine's events");
static_assert(kKeyMouse1 == KEY_MOUSE1 && kKeyMouse8 == KEY_MOUSE8, "inputevents_compute numbers the mouse buttons");

FInputEvent InputEventOf(const event_t &ev)
{
	const InputEventFields f = ComputeInputEventFields(ev.type, ev.data1, ev.data2, ev.x, ev.y);
	return { f.Type, f.KeyScan, f.KeyScan != 0 ? FString(char(f.KeyScan)) : FString(), f.KeyChar, f.MouseX, f.MouseY };
}

// [rc4l] Input reaches scripts between tics, as the main thread reads it; one beside a running tic is the game's alone.
bool InputResponder(const event_t *ev)
{
	if (!ScriptsLoaded() || zx::handoff::TicInFlight() || Statics.All.Size() + Levels.All.Size() == 0) return false;
	const InputEventKind kind = ComputeInputEventKind(ev->type, ev->subtype, ev->data1);
	FUiEvent gui = {};
	FInputEvent input = {};
	if (kind.Gui) gui = UiEventOf(*ev);
	else input = InputEventOf(*ev);
	void *payload = kind.Gui ? (void *)&gui : (void *)&input;
	return RespondList(Levels, kind, payload) || RespondList(Statics, kind, payload);
}

bool WantsGuiCapture()
{
	return (ReadInputWants() & 1) != 0;
}

bool WantsNativeMouse()
{
	return (ReadInputWants() & 2) != 0;
}

// [rc4l] A render event from the console player's camera, sent where script may draw and marked as a script's drawing.
static void SendRender(EScriptEvent ev)
{
	if (!(HandledEvents & ComputeEventBit(ev)) || !ScriptsLoaded()) return;
	FRenderEvent e;
	player_t &player = players[consoleplayer];
	AActor *camera = player.camera != nullptr ? player.camera : player.mo;
	if (camera != nullptr)
	{
		const fixed_t z = camera->player != nullptr ? camera->player->viewz : camera->z;
		e.ViewPos = DVector3(FIXED2DBL(camera->x), FIXED2DBL(camera->y), FIXED2DBL(z));
		e.ViewAngle = ComputeDegreesFromBam(camera->angle);
		e.ViewPitch = ComputeDegreesFromBam(uint32_t(camera->pitch));
		e.ViewRoll = ComputeDegreesFromBam(camera->roll);
		e.Camera = camera;
	}
	ScriptDrawScope scope;
	SendEventHere(ev, &e);
}

void RenderUnderlay(int)
{
	SendRender(EV_RenderUnderlay);
}

void RenderOverlay(int)
{
	SendRender(EV_RenderOverlay);
}

void PlayerEntered(int num)
{
	// [rc4l] A loaded game's players entered when it was saved.
	if (savegamerestore) return;
	if (Loading) EnteredWhileLoading.Push(num);
	else SendPlayer(EV_PlayerEntered, num);
}

void PlayerSpawned(int num)
{
	SendPlayer(EV_PlayerSpawned, num);
}

void PlayerRespawned(int num)
{
	SendPlayer(EV_PlayerRespawned, num);
}

void PlayerDied(int num)
{
	SendPlayer(EV_PlayerDied, num);
}

void PlayerDisconnected(int num)
{
	SendPlayer(EV_PlayerDisconnected, num);
}

bool CheckReplacement(const PClass *replacee, const PClass *&replacement)
{
	if (!(HandledEvents & ComputeEventBit(EV_CheckReplacement))) return false;
	FReplaceEvent e;
	e.Replacee = const_cast<PClass *>(replacee);
	e.Replacement = const_cast<PClass *>(replacement);
	Send(EV_CheckReplacement, &e);
	replacement = e.Replacement;
	return e.IsFinal;
}

bool CheckReplacee(const PClass *&replacee, const PClass *replacement)
{
	if (!(HandledEvents & ComputeEventBit(EV_CheckReplacee))) return false;
	FReplacedEvent e;
	e.Replacee = const_cast<PClass *>(replacee);
	e.Replacement = const_cast<PClass *>(replacement);
	Send(EV_CheckReplacee, &e);
	replacee = e.Replacee;
	return e.IsFinal;
}

// [rc4l] StaticEventHandler.Find looks among the static handlers and EventHandler.Find among the level's, each for the exact class.
DEFINE_ACTION_FUNCTION(DStaticEventHandler, Find)
{
	PARAM_PROLOGUE;
	PARAM_CLASS(t, DStaticEventHandler);
	ACTION_RETURN_OBJECT(Statics.Find(t));
}

DEFINE_ACTION_FUNCTION(DEventHandler, Find)
{
	PARAM_PROLOGUE;
	PARAM_CLASS(t, DStaticEventHandler);
	ACTION_RETURN_OBJECT(Levels.Find(t));
}

DEFINE_ACTION_FUNCTION(DStaticEventHandler, SetOrder)
{
	PARAM_SELF_PROLOGUE(DStaticEventHandler);
	PARAM_INT(order);
	self->Order = order;
	return 0;
}

DEFINE_FIELD_X(StaticEventHandler, DStaticEventHandler, Order)
DEFINE_FIELD_X(StaticEventHandler, DStaticEventHandler, IsUiProcessor)
DEFINE_FIELD_X(StaticEventHandler, DStaticEventHandler, RequireMouse)

DEFINE_FIELD_X(WorldEvent, FWorldEvent, IsSaveGame)
DEFINE_FIELD_X(WorldEvent, FWorldEvent, IsReopen)
DEFINE_FIELD_X(WorldEvent, FWorldEvent, NextMap)
DEFINE_FIELD_X(WorldEvent, FWorldEvent, Thing)
DEFINE_FIELD_X(WorldEvent, FWorldEvent, Inflictor)
DEFINE_FIELD_X(WorldEvent, FWorldEvent, Damage)
DEFINE_FIELD_X(WorldEvent, FWorldEvent, DamageSource)
DEFINE_FIELD_X(WorldEvent, FWorldEvent, DamageType)
DEFINE_FIELD_X(WorldEvent, FWorldEvent, DamageFlags)
DEFINE_FIELD_X(WorldEvent, FWorldEvent, DamageAngle)
DEFINE_FIELD_X(WorldEvent, FWorldEvent, ActivatedLine)
DEFINE_FIELD_X(WorldEvent, FWorldEvent, ActivationType)
DEFINE_FIELD_X(WorldEvent, FWorldEvent, ShouldActivate)
DEFINE_FIELD_X(WorldEvent, FWorldEvent, DamageSectorPart)
DEFINE_FIELD_X(WorldEvent, FWorldEvent, DamageLine)
DEFINE_FIELD_X(WorldEvent, FWorldEvent, DamageSector)
DEFINE_FIELD_X(WorldEvent, FWorldEvent, DamageLineSide)
DEFINE_FIELD_X(WorldEvent, FWorldEvent, DamagePosition)
DEFINE_FIELD_X(WorldEvent, FWorldEvent, DamageIsRadius)
DEFINE_FIELD_X(WorldEvent, FWorldEvent, NewDamage)
DEFINE_FIELD_X(WorldEvent, FWorldEvent, CrushedState)
DEFINE_FIELD_X(WorldEvent, FWorldEvent, AttackLineFlags)
DEFINE_FIELD_X(WorldEvent, FWorldEvent, AttackAngle)
DEFINE_FIELD_X(WorldEvent, FWorldEvent, AttackPitch)
DEFINE_FIELD_X(WorldEvent, FWorldEvent, AttackDistance)
DEFINE_FIELD_X(WorldEvent, FWorldEvent, AttackPos)
DEFINE_FIELD_X(WorldEvent, FWorldEvent, AttackOffsetForward)
DEFINE_FIELD_X(WorldEvent, FWorldEvent, AttackOffsetSide)
DEFINE_FIELD_X(WorldEvent, FWorldEvent, AttackZ)
DEFINE_FIELD_X(WorldEvent, FWorldEvent, AttackPuffType)

DEFINE_FIELD_X(RenderEvent, FRenderEvent, ViewPos)
DEFINE_FIELD_X(RenderEvent, FRenderEvent, ViewAngle)
DEFINE_FIELD_X(RenderEvent, FRenderEvent, ViewPitch)
DEFINE_FIELD_X(RenderEvent, FRenderEvent, ViewRoll)
DEFINE_FIELD_X(RenderEvent, FRenderEvent, FracTic)
DEFINE_FIELD_X(RenderEvent, FRenderEvent, Camera)

DEFINE_FIELD_X(PlayerEvent, FPlayerEvent, PlayerNumber)
DEFINE_FIELD_X(PlayerEvent, FPlayerEvent, IsReturn)

DEFINE_FIELD_X(ReplaceEvent, FReplaceEvent, Replacee)
DEFINE_FIELD_X(ReplaceEvent, FReplaceEvent, Replacement)
DEFINE_FIELD_X(ReplaceEvent, FReplaceEvent, IsFinal)

DEFINE_FIELD_X(ReplacedEvent, FReplacedEvent, Replacee)
DEFINE_FIELD_X(ReplacedEvent, FReplacedEvent, Replacement)
DEFINE_FIELD_X(ReplacedEvent, FReplacedEvent, IsFinal)

DEFINE_FIELD_X(InputEvent, FInputEvent, Type)
DEFINE_FIELD_X(InputEvent, FInputEvent, KeyScan)
DEFINE_FIELD_X(InputEvent, FInputEvent, KeyString)
DEFINE_FIELD_X(InputEvent, FInputEvent, KeyChar)
DEFINE_FIELD_X(InputEvent, FInputEvent, MouseX)
DEFINE_FIELD_X(InputEvent, FInputEvent, MouseY)

} // namespace zs

void DStaticEventHandler::Serialize (FArchive &arc)
{
	Super::Serialize (arc);
	arc << Order << IsUiProcessor << RequireMouse;
}

void DStaticEventHandler::Destroy ()
{
	zs::Unregister (IsStatic () ? zs::Statics : zs::Levels, this, true);
	Super::Destroy ();
}
