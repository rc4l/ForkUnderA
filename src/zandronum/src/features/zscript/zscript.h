// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] What the engine calls in the ZScript feature: loading mods' scripts, running a script class's overrides, saving its fields and unloading.
#pragma once

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <vector>

class AActor;
class AInventory;
class DMenu;
class DObject;
class FArchive;
class FName;
class FScanner;
class FString;
struct event_t;
struct line_t;
struct PClass;
struct BYTESTREAM_s;

namespace zs {

// [rc4l] Whether a file past the engine's has a ZSCRIPT lump.
bool HasModScripts();

// [rc4l] From LoadActors between the engine's DECORATE and the mods': when a mod has a ZSCRIPT lump, loads the library and every mod's scripts, skipping those that fail.
void LoadModScripts();

// [rc4l] From LoadActors after the mods' DECORATE: builds the scripts' functions, which may name DECORATE's classes, as UZDoom builds them after its DECORATE.
void BuildModScripts();

// [rc4l] Frees everything a load made but its classes, which PClass::ClearRuntimeData frees on a restart; does nothing when nothing is loaded.
void UnloadScripts();

// [rc4l] Writes or reads the object's script fields after its user variables, only for a class that has any, so other objects' saves keep their bytes.
void ArchiveScriptFields(DObject *obj, FArchive &arc);

// [rc4l] The object's saved script fields as a JSON object of each field's values, or empty when its class has none (the bridge's world.actors script).
std::string ScriptFieldsJson(DObject *obj);

// [rc4l] Whether any script class has fields a snapshot carries, so a game without them sends no script bytes.
bool HasNetFields();

// [rc4l] An object's replicated fields as wire bytes in its schema's order, with its class defaults' and each field's audience; false when its class has none.
bool NetFieldValues(DObject *obj, std::vector<std::string> &values, const std::vector<std::string> *&defaults, const std::vector<uint8_t> *&audiences);

// [rc4l] Writes a payload's values, from at, into the fields mask names, an object pointer found by net id through objectOf; false when the payload does not fit the object's schema.
bool ApplyNetFields(DObject *obj, uint64_t mask, const uint8_t *p, size_t len, size_t at, DObject *(*objectOf)(unsigned netId));

// [rc4l] The hash of the replicated fields' schema, 0 for none, which both ends of a connection compare.
uint32_t NetSchemaHash();

// [rc4l] The script objects a snapshot names by index: the static event handlers, then the level's.
unsigned NetObjectCount();
DObject *NetObject(unsigned index);

// [rc4l] A client's packet: its waiting network events, each sent in several packets (engine/netevents.cpp).
void WriteNetEvents();

// [rc4l] The server: one CLC_FUANETEVENT from a client's player, each sequence number taken once.
void ReadNetEvent(int player, BYTESTREAM_s *stream);

// [rc4l] A client: an SVC2_FUAINTERFACEEVENT from the server.
void InterfaceEventArrived(const char *name, int a1, int a2, int a3);

// [rc4l] A client's connection starts again, or with -1 this machine's own.
void ForgetNetEvents(int player);

// [rc4l] From LoadActors once the mods' scripts are built: the game's static event handlers, then their OnEngineInitialize.
void StartStaticHandlers();

// [rc4l] From G_InitNew: the static handlers' WorldUnloaded when a level was loaded, and a NewGame for the next level's start.
void NewGameStarting();

// [rc4l] From P_SetupLevel before anything spawns: the level's handlers, from GAMEINFO and the map's MAPINFO, and a pending NewGame.
void StartMapHandlers();

// [rc4l] From G_DoLoadLevel once the players are in: PlayerEntered for each player who entered while it loaded, then WorldLoaded.
void LevelLoaded();

// [rc4l] Before the level is left for nextMap: WorldUnloaded, the level's handlers first, each list backwards.
void LevelUnloading(const char *nextMap);

// [rc4l] The level's handlers in its save or hub snapshot, after its thinkers; nothing when no scripts are loaded.
void ArchiveLevelHandlers(FArchive &arc);

// [rc4l] From P_Ticker before any thinking: the globals script reads that change between tics, such as consoleplayer.
void TicStarting();

// [rc4l] The events the engine sends to script event handlers, each doing nothing unless some handler overrides it and play code runs here.
void WorldThingSpawned(AActor *thing);
void WorldThingDied(AActor *thing, AActor *inflictor);
void WorldThingRevived(AActor *thing);
void WorldThingDamaged(AActor *thing, AActor *inflictor, AActor *source, int damage, FName mod, int flags);
void WorldThingDestroyed(AActor *thing);
bool WorldLinePreActivated(line_t *line, AActor *actor, int activationType);
void WorldLineActivated(line_t *line, AActor *actor, int activationType);
void WorldLightning();
void WorldTick();

// [rc4l] UiTick and PostUiTick, each tic the world runs on a machine with a screen, beside the status bar's tick and after the thinkers.
void UiTick();
void PostUiTick();
// [rc4l] The HUD's render events with the status bar's state, the underlay before its messages under the HUD and the overlay after those over it, on every machine that draws.
void RenderUnderlay(int state);
void RenderOverlay(int state);
void PlayerEntered(int num);
void PlayerSpawned(int num);
void PlayerRespawned(int num);
void PlayerDied(int num);
void PlayerDisconnected(int num);

// [rc4l] CheckReplacement and CheckReplacee, which may change the class; true when a handler made the answer final.
bool CheckReplacement(const PClass *replacee, const PClass *&replacement);
bool CheckReplacee(const PClass *&replacee, const PClass *replacement);

// [rc4l] Offers a game event to the handlers' InputProcess, or a GUI event to their UiProcess, the level's handlers last to first and then the static ones; true when one took it.
bool InputResponder(const event_t *ev);

// [rc4l] One line for each mod whose scripts met what FUA stubs, refuses or left out, "mod.pk3: 1 refused call", for a browser or join screen.
std::vector<std::string> ModWarningLines();

// [rc4l] The engine virtuals a script class may override, one bit each in PClass::ScriptOverrides, a class getting only its ancestors' bits.
enum EScriptOverride : uint64_t
{
	SO_Tick = 1,
	SO_PostBeginPlay = 2,
	SO_BeginPlay = 4,
	SO_DamageMobj = 8,
	SO_CanCollideWith = 16,
	SO_SBarInit = 1u << 5,
	SO_SBarDraw = 1u << 6,
	SO_SBarTick = 1u << 7,
	SO_SBarAttachToPlayer = 1u << 8,
	SO_SBarNewGame = 1u << 9,
	SO_SBarScreenSizeChanged = 1u << 10,
	SO_SBarFlashItem = 1u << 11,
	SO_SBarFlashCrosshair = 1u << 12,
	SO_SBarShowPop = 1u << 13,
	SO_SBarMustDrawLog = 1u << 14,
	SO_SBarReceivedWeapon = 1u << 15,
	SO_SBarSetMugShotState = 1u << 16,
	SO_MsgTick = 1u << 17,
	SO_MsgDraw = 1u << 18,
	SO_MsgScreenSizeChanged = 1u << 19,
	SO_PlayerThink = 1u << 20,
	SO_MovePlayer = 1u << 21,
	SO_CheckJump = 1u << 22,
	SO_MenuEvent = 1u << 23,
	SO_MenuUiEvent = 1u << 24,
	SO_MenuMouseEvent = 1u << 25,
	SO_MenuDrawer = 1u << 26,
	SO_MenuTicker = 1u << 27,
	SO_MenuTranslateKeys = 1u << 28,
	SO_MenuOnReturn = 1u << 29,
	SO_InvUse = 1ull << 30,
	SO_InvTryPickup = 1ull << 31,
	SO_InvTryPickupRestricted = 1ull << 32,
	SO_InvHandlePickup = 1ull << 33,
	SO_InvCreateCopy = 1ull << 34,
	SO_InvCreateTossable = 1ull << 35,
	SO_InvAttachToOwner = 1ull << 36,
	SO_InvDetachFromOwner = 1ull << 37,
	SO_InvDoEffect = 1ull << 38,
	SO_InvModifyDamage = 1ull << 39,
	SO_InvAbsorbDamage = 1ull << 40,
	SO_InvGetSpeedFactor = 1ull << 41,
	SO_InvGetBlend = 1ull << 42,
	SO_InvOwnerDied = 1ull << 43,
	SO_InvPickupMessage = 1ull << 44,
	SO_InvPlayPickupSound = 1ull << 45,
	SO_InvDoPickupSpecial = 1ull << 46,
	SO_InvSpecialDropAction = 1ull << 47,
	SO_InvShouldStay = 1ull << 48,
	SO_InvShouldRespawn = 1ull << 49,
	SO_InvHide = 1ull << 50,
	SO_InvDepleteOrDestroy = 1ull << 51,
	SO_InvDrawPowerup = 1ull << 52,
	SO_WeapGetReadyState = 1ull << 53,
	SO_WeapGetUpState = 1ull << 54,
	SO_WeapGetDownState = 1ull << 55,
	SO_WeapGetAtkState = 1ull << 56,
	SO_WeapGetAltAtkState = 1ull << 57,
	SO_WeapEndPowerup = 1ull << 58,
	SO_WeapCheckAmmo = 1ull << 59,
	SO_WeapDepleteAmmo = 1ull << 60,
	SO_MenuInputEvent = 1ull << 61,
};

// [rc4l] The virtuals a script shim runs (TScriptShim), whose classes a script class that overrides one is made as.
constexpr uint64_t SO_ShimVirtuals = ~((1ull << 30) - 1);

// [rc4l] The shim virtuals that only answer a question, which run wherever the engine asks them, a client too, as it draws, predicts and prints what they answer.
constexpr uint64_t SO_QueryVirtuals = SO_InvGetSpeedFactor | SO_InvGetBlend | SO_InvPickupMessage | SO_InvDrawPowerup;

// [rc4l] The weapon virtuals that run where its owner's weapon states run, its owner's client too, which predicts them.
constexpr uint64_t SO_PredictedVirtuals = SO_WeapGetReadyState | SO_WeapGetUpState | SO_WeapGetDownState | SO_WeapGetAtkState | SO_WeapGetAltAtkState | SO_WeapCheckAmmo | SO_WeapDepleteAmmo;

// [rc4l] An argument of a ui virtual as its C++ caller holds it, so engine code passes it without the VM's headers.
struct OverrideArg
{
	enum Kind : uint8_t { Int, Float, Pointer, String };
	Kind kind;
	int i = 0;
	double f = 0;
	const void *p = nullptr;
	const char *s = nullptr;
	OverrideArg(int v) : kind(Int), i(v) {}
	OverrideArg(bool v) : kind(Int), i(v) {}
	OverrideArg(double v) : kind(Float), f(v) {}
	OverrideArg(const void *v) : kind(Pointer), p(v) {}
	OverrideArg(const char *v) : kind(String), s(v) {}
};

// [rc4l] A mod's status bar of the named script class, null with a message when there is no such class or it is not one.
DObject *CreateScriptStatusBar(const char *className);

// [rc4l] Runs a new status bar's Init override, as UZDoom does once it is made.
void StatusBarCreated(DObject *bar);

// [rc4l] Runs self's script override of a ui virtual, a status bar's, a HUD message's or a menu's, unless that override already runs on self, as when it calls its native Super; a draw runs where script may draw.
bool RunUiOverride(DObject *self, EScriptOverride which, std::initializer_list<OverrideArg> args, int *result);

// [rc4l] While one lives, self's override of which counts as running, so a native base calling the C++ virtual runs the C++ body and not the override again.
class UiBaseScope
{
public:
	UiBaseScope(DObject *self, EScriptOverride which);
	~UiBaseScope();
	UiBaseScope(const UiBaseScope &) = delete;
	UiBaseScope &operator=(const UiBaseScope &) = delete;
};

// [rc4l] True when self's class overrides the ui virtual and its override ran in place of the C++ one; result takes an int or bool return.
template<class T> inline bool UiOverride(T *self, EScriptOverride which, std::initializer_list<OverrideArg> args = {}, int *result = nullptr)
{
	return (self->GetClass()->ScriptOverrides & which) && RunUiOverride(self, which, args, result);
}

// [rc4l] Where a play override's return value goes: an int or bool, a float, an object or a string.
struct OverrideResult
{
	enum Kind : uint8_t { None, Int, Float, Pointer, String };
	Kind kind = None;
	void *at = nullptr;
	OverrideResult() {}
	OverrideResult(int *v) : kind(Int), at(v) {}
	OverrideResult(double *v) : kind(Float), at(v) {}
	OverrideResult(FString *v) : kind(String), at(v) {}
	template<class T> OverrideResult(T **v) : kind(Pointer), at(v) {}
};

// [rc4l] Runs self's script override of a shim virtual in place of the C++ one; false when it does not run here or a Super call of self's asked for the C++ one.
bool RunPlayOverride(DObject *self, EScriptOverride which, std::initializer_list<OverrideArg> args, OverrideResult result);

// [rc4l] True when self's class overrides the shim virtual and its override ran in place of the C++ one.
template<class T> inline bool PlayOverride(T *self, EScriptOverride which, std::initializer_list<OverrideArg> args = {}, OverrideResult result = {})
{
	return (self->GetClass()->ScriptOverrides & which) && RunPlayOverride(self, which, args, result);
}

// [rc4l] While one lives, a call of which on self runs the C++ virtual, as the native Super of a script override does, and self's C++ inventory chain stops at self.
class PlayBaseScope
{
public:
	PlayBaseScope(DObject *self, EScriptOverride which);
	~PlayBaseScope();
	PlayBaseScope(const PlayBaseScope &) = delete;
	PlayBaseScope &operator=(const PlayBaseScope &) = delete;
};

// [rc4l] Whether an item's C++ asks the next item in its owner's chain, which it does not while a Super call of the item's runs, so the script's caller asks the next as UZDoom's loop does.
bool ChainContinues(const DObject *item);

// [rc4l] The damage a call runs within, which ModifyDamage and AbsorbDamage overrides receive though FUA's C++ virtuals do not carry it.
class DamageScope
{
public:
	DamageScope(AActor *inflictor, AActor *source, int flags);
	~DamageScope();
	DamageScope(const DamageScope &) = delete;
	DamageScope &operator=(const DamageScope &) = delete;
};

// [rc4l] The inflictor, source and flags of the damage being dealt, nulls and 0 outside one.
void CurrentDamage(AActor *&inflictor, AActor *&source, int &flags);

// [rc4l] Whether play code runs in this process, which a client's does not, as it sees what the server's did.
bool PlayCodeRunsHere();

// [rc4l] Whether an object's play overrides run here: where play code runs, and on any machine for a client-side object, which lives where it was made.
bool OverrideRunsHere(const DObject *self);

// [rc4l] Calls the script override of a virtual that takes only self.
void RunOverride(DObject *self, EScriptOverride which);

// [rc4l] Whether a pawn's movement script runs here: where play code runs, and on a client for its own pawn, whose movement it predicts.
bool PlayerScriptRunsHere(const DObject *pawn);

// [rc4l] Runs a pawn's script override of a movement virtual in place of the C++ one; false when it has none or it does not run here.
template<class T> inline bool CallPlayerOverride(T *pawn, EScriptOverride which)
{
	if (pawn == nullptr || !(pawn->GetClass()->ScriptOverrides & which) || !PlayerScriptRunsHere(pawn)) return false;
	RunOverride(pawn, which);
	return true;
}

// [rc4l] A client keeps the server's values of its pawn's predicted script fields for the tic a snapshot acknowledged.
void SavePredictedFields(unsigned tic);

// [rc4l] Puts the predicted script fields back as the server had them at tic, before the client replays its moves from there.
void RestorePredictedFields(DObject *pawn, unsigned tic);

// [rc4l] Runs a script class's DamageMobj override, which the engine's damage calls in place of its own.
int CallDamageMobj(AActor *target, AActor *inflictor, AActor *source, int damage, FName mod, int flags);

// [rc4l] Asks the mover's CanCollideWith override, then the other actor's as the passive one, as UZDoom's P_CanCollideWith; false when either refuses.
bool CallCanCollideWith(DObject *mover, DObject *thing);

// [rc4l] Runs a thinker's virtual, its class's script override when it has one and play code runs here, else the C++ one.
template<class T> inline void CallTick(T *self)
{
	if ((self->GetClass()->ScriptOverrides & SO_Tick) && OverrideRunsHere(self)) RunOverride(self, SO_Tick);
	else self->Tick();
}

template<class T> inline void CallPostBeginPlay(T *self)
{
	if ((self->GetClass()->ScriptOverrides & SO_PostBeginPlay) && OverrideRunsHere(self)) RunOverride(self, SO_PostBeginPlay);
	else self->PostBeginPlay();
}

template<class T> inline void CallBeginPlay(T *self)
{
	if ((self->GetClass()->ScriptOverrides & SO_BeginPlay) && OverrideRunsHere(self)) RunOverride(self, SO_BeginPlay);
	else self->BeginPlay();
}

// [rc4l] Whether two actors may collide: always, unless a script class of either overrides CanCollideWith and refuses.
template<class T> inline bool CanCollideWith(T *mover, T *thing)
{
	if (!((mover->GetClass()->ScriptOverrides | thing->GetClass()->ScriptOverrides) & SO_CanCollideWith) || !OverrideRunsHere(mover)) return true;
	return CallCanCollideWith(mover, thing);
}

// [rc4l] Whether a MENUDEF option menu keyword names a script item, an OptionMenuItem class MENUDEF may build.
bool IsScriptMenuItem(const char *keyword);

// [rc4l] Whether a class is a script option menu, one MENUDEF builds as a script menu.
bool IsScriptOptionMenuClass(const char *name);

// [rc4l] Builds an option menu block as UZDoom does, every item a script object, replacing any script menu of that name; position, scrollTop and indent are the defaults.
void ParseScriptOptionMenu(::FScanner &sc, FName name, int position, int scrollTop, int indent);

// [rc4l] Adds a block's items to the script option menu of that name, false when there is none.
bool ParseAddScriptOptionMenu(::FScanner &sc, FName name);

// [rc4l] Drops the script option menu of that name, which a later MENUDEF menu replaced.
void ForgetScriptMenu(FName name);

// [rc4l] Records a menu MENUDEF defined, from a mod's lump or the engine's, for the menus a script may open.
void NoteMenuDefined(FName name, bool byMod);

// [rc4l] Opens the script option menu or script GenericMenu of that name; false when it names neither.
bool OpenScriptMenu(FName name, int param);

// [rc4l] Starts MENUDEF's script menus afresh, with the menu delegate scripts draw captions and play sounds through.
void ResetScriptMenus();

// [rc4l] Pushes every script option menu down by off, as FUA's own are pushed for the tab bar.
void ShiftScriptMenusDown(int off);

// [rc4l] Closes every script menu and frees what script menus hold, before the scripts go.
void ForgetScriptMenus();

// [rc4l] Runs a menu's OnUIEvent override for a GUI event, false when its class has none; handled takes what the override returned.
bool MenuUiEvent(DMenu *menu, const event_t *ev, int &handled);

// [rc4l] Runs a menu's OnInputEvent override for any other event, false when its class has none; handled takes what the override returned.
bool MenuInputEvent(DMenu *menu, const event_t *ev, int &handled);

} // namespace zs
