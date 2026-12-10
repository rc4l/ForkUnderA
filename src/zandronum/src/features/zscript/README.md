# zscript

UZDoom's ZScript language on FUA: a mod's ZSCRIPT lumps compile against FUA's script library and run on FUA's own
interpreter, beside the fixed64 engine. The base game stays C++; script costs only what a mod adds. The rules every
part keeps are in the `zscript` skill (`.claude/skills/zscript/SKILL.md`), and the plan's phases in the ZScript
build-up plan.

## Layout

| folder         | what it holds                                                                     |
|----------------|-----------------------------------------------------------------------------------|
| `frontend/`    | UZDoom's scanner grammar, parser and compiler front end (`zcc_*`)                 |
| `backend/`     | code generation and the instruction builder; `gamecodegen` holds the game's hooks |
| `vm/`          | the interpreter, its frames and its instruction set                               |
| `core/`        | types, symbols, script classes on FUA's `PClass`, arrays, maps and `Dictionary`   |
| `interface/`   | the loader, natives every script sees, and string formatting                      |
| `utility/`     | the scanner, vectors, version numbers and error mapping the port needs            |
| `compat/`      | UZDoom's engine API as declarations FUA answers, so ported files stay unchanged   |
| `computation/` | pure `Compute` helpers and their tests                                            |
| `engine/`      | the engine's answers to `compat/`: arguments, sounds, textures, fonts, strings     |
| `headless/`    | the harness and the tests that compile and run script with no engine              |
| `trials/`      | the trial mods, one folder each, packed as a pk3 by the runner                    |
| `bench/`       | the interpreter's benchmark mod                                                   |

The ported files keep UZDoom's names and layout under namespace `zs`; FUA's `PClass` and `DObject` are the script
classes and objects. FUA's script library is `zscript.txt` and `zscript/` in `wadsrc/static`.

## Loading

`LoadActors` reads the engine's own DECORATE, then compiles every mod's ZSCRIPT lumps in load order against FUA's
script library, then reads the mods' DECORATE, and then compiles the scripts' function bodies, which may name the
mods' DECORATE classes, as UZDoom's do. A game with no ZSCRIPT lump compiles nothing and reads DECORATE in one pass.
A lump that does not parse or declare is left out with every class its mod made, and the mods after it still load;
an engine class it already replaced gets its own spawns back. A function body that does not compile becomes a stub.
A restart or `wad_reload` frees every script class, function and type before the next load.

The compiler's expressions live in one arena, freed once the bodies are built, and each is listed until it is deleted.
A string constant still listed when the arena goes would leak its text, so the free notes where it was written;
`ExpressionArena` in the headless tests compiles the library and every trial and expects none.

FUA's library declares UZDoom's API. Each native is bound to FUA's C++, stubbed or refused by NetsafeZScript, by the
rules in `computation/nativestatus_compute.cpp`, and the functionality tracker takes its statuses from the same rules.
A mod that uses what FUA stubs, refuses or lacks still loads, with one warning per use: the console prints each mod's
counts, the log every warning, and `fua_zs_warnings` lists them again. A server sends each mod's counts in its launcher
reply (`SQF2_FUA_SCRIPT_WARNINGS`, `zs::ModWarningLines`), which the server browser shows under the server's files, and
the join screen shows a client's own once the server's files are loaded.

| warning         | given for                                                                |
|-----------------|--------------------------------------------------------------------------|
| `refused`       | a call to a native NetsafeZScript never binds                            |
| `stub-gameplay` | a call to a native FUA lacks that can change the game                    |
| `stub-cosmetic` | a call to a native FUA lacks that changes only what is drawn or heard    |
| `shadow`        | a use of a native field FUA lacks, kept for the script, unseen by the engine |
| `standin`       | a class that extends an engine class FUA lacks, whose hooks never run    |
| `body`          | a function whose body did not compile                                    |
| `skipped`       | a lump that did not parse or declare                                     |

ZSCRIPT lumps and every file they include join the lumps a server authenticates under `sv_pure`.

## Trials

A trial is a real ZScript mod built to prove one thing, so UZDoom runs it too and its result there is the
reference. Each folder holds the mod's files and a `trial.json`:

```json
{ "what": "what the trial proves, in a sentence", "checks": ["each check that must pass"], "map": "MAP01", "settleTics": 70,
  "warnings": ["each load warning, without the mod's name"], "uzdoom": "error",
  "summon": "TrialActorRunner", "saveload": { "saveAfterTics": 20 } }
```

The trial's script prints `zstrial <check> pass` or `zstrial <check> fail` for each check, and `zstrial done` when it
has finished. A check that fails, an expected check that logs nothing, or a trial with checks that never logs its end
fails the run; on UZDoom so does any script error. With `warnings`, ours must give exactly those load warnings, order
and case aside, and hosted, the first client's server browser must list the lines the server's log summarised. With
`"uzdoom": "error"`, UZDoom must refuse the mod with a script error. `summon` names a class the runner summons once
the level starts, on both engines, for a trial that drives itself from an actor. With
`saveload`, ours saves that many tics later and then loads the save: every `zstrial state <key> <value>` line the
trial printed after the save must print again, the same, after the load. UZDoom saves and loads at the same points,
into its run folder.

```sh
node tools/fuactl/scenarios/zscripttrial.mjs trial_empty            # on ours (the staged binary, or FUACTL_ENGINE)
node tools/fuactl/scenarios/zscripttrial.mjs trial_empty --uzdoom   # on a UZDoom build (FUACTL_UZDOOM)
```

Trials that play the game run locally, never in CI. `trial_lang`, `trial_load`, `trial_sandbox` and
`trial_badsyntax` also run headless in the `zandrox_tests_zscript` unit tests, which compile FUA's script library and
the trial with no engine.

| trial             | proves                                                                    | phase |
|-------------------|---------------------------------------------------------------------------|-------|
| `trial_empty`     | a ZSCRIPT lump with only its version line loads                           | 0     |
| `trial_lang`      | the language core gives UZDoom's results                                  | 1     |
| `trial_load`      | a lump with includes and a version line loads with exactly its warnings   | 2     |
| `trial_sandbox`   | each surface NetsafeZScript never binds refuses with a warning, the mod loads, and a client's server browser lists the server's warning counts | 2, 9 |
| `trial_badsyntax` | a lump that does not parse is skipped with a warning, and the game starts | 2     |
| `trial_actor`     | a script actor's overrides, fields and state function, a DECORATE child, and a save and load | 3 |
| `trial_badreplace` | a mod whose class replaced an actor and then failed is skipped, and the actor spawns as itself | 3 |
| `trial_handler`   | static and per-map handlers count spawns, damage and deaths, give items, change a level setting and swap a monster, alike on a server and its clients | 4 |
| `trial_stress`    | two thousand script movers and a handler on every spawn and damage, timed by `scenarios/zscriptstress.mjs` against their DECORATE twins | 4 |
| `trial_netfield`  | the play fields a HUD reads reach every client, and owner-only ones only their player's and a client watching it, through loss and to a late joiner | 5 |
| `trial_netevent`  | a key bound to `netevent` runs `NetworkProcess` on the server with the sender's player, which answers that player with an interface event | 5 |
| `trial_hud`       | a script status bar, a script HUD message and `RenderOverlay` draw the same on a player's screen, a hosted player's and an observer's | 6 |
| `trial_movement`  | a PlayerPawn's `CheckJump` override jumps again in the air and its `MovePlayer` override dashes, on a server and as its own client predicts them at 150 ms of ping | 7 |
| `trial_cosmetic`  | a ui handler's client-side thinker and actor run their overrides where they were made, only a client-side iterator finds them, a save keeps neither, and a server holds none | 8 |
| `trial_menu`      | a ui handler opens a script option menu MENUDEF builds with an item class of the mod's own, which works its counter, option and slider into the mod's cvars, opens a submenu and is returned to, and finds no password cvar | 8 |
| `trial_actions`   | a script actor's states and override call the engine's actions, which run FUA's DECORATE code: jumps returned as states, a list of labels, values of each kind, and the zombieman's attack, alike on a server and its clients | 9 |
| `trial_inventory` | script items of FUA's C++ inventory classes run their overrides where the C++ calls them, along an owner's chain and through `Super`, with the hit's source; a player's held amounts that script changed reach its client | 9 |
| `trial_weapon` | a script weapon fires through the engine's weapon actions and its own state function, its overrides of the C++ weapon's virtuals running, its ammo used and its target hit | 9 |
| `trial_custominventory` | script CustomInventory items run their pickup state on the toucher with the item as invoker, refuse a toucher when it returns false, use themselves up through their use state, run a chain from `CallStateChain`, and run their drop state when a monster drops them, alike on a server and its client | 9 |
| `trial_psprite` | a script weapon reads its own layer, makes an overlay from script and writes its fields, sets its state, walks the player's layers in order, and finds the overlay and a reference to it gone once it ended, on a server and as its client predicts it | 9 |
| `trial_input`  | a key reaches `InputProcess` before its binding, which does not run for a key the handler takes, a script menu's `OnInputEvent` takes a key while it is open, and a handler the server makes a UI processor takes typed text in `UiProcess`, offline and on a client | 9 |

`trial_lang` runs its checks from an event handler, in the engine and headless alike.

A trial.json with `"hosted": {"players": N, "observers": M}` also plays on a server: the checks must pass in the
server's log, and each client's world must agree with the server's, with no replication misses. With `"room": true`
the trial plays in a generated lit room as MAP01 in place of the IWAD's, whose flickering lights each client runs alone.

`hosted` may instead list configurations, each with a `name`, its `players` and `observers`, per-client `lag` and
`loss` as `fuactl netplay` takes them, and `"lateJoin": true` for a client that joins once the steps ran. `steps` run
on the clients of a role (`player` when none is named, `server` for the server) once the trial settled: `{"exec":
"bind k netevent ping"}` types a command, `{"key": "k"}` presses a letter key as a player does, `{"type": "hi"}` types text as GUI
character events, `{"read": ["Taps"]}`
reads the screen's text (`dumphud`) and fails on any text it lacks, and `tics` waits. Offline the player's steps run
the same way.
`serverChecks` names the server's checks when they differ from `checks`, `clientChecks` the checks each role's own log
must pass, and `netfields` the script fields netdiff holds each
client to: `{"Class.field": "all"}`, or `{"audience": "owner", "unsent": [0]}` for one only its player and
whoever watches them may hold, the rest keeping the unsent value (`world.actors` with `script`, `net.state`'s
`displayplayer`). `"hud": {"roles": ["player", "observer"]}` reads the offline run's script HUD (`ui.hud`), which must
have quads, and holds each hosted client of those roles to it quad by quad, its clients at the offline window size.
`"predict": {"roles": ["player"], "configs": ["lag"]}` holds those roles' clients in the named configurations to
predicting their own movement exactly while the steps run (`net.predict`): every correction the server sends must land
where the client had predicted, which no prediction holds under loss, as the server misses commands. With
`"uzdoom": "steps"` the player's typed steps also run on UZDoom, a second into the level, with `wait` for their tics;
a trial whose checks need a pressed key or typed text, which UZDoom's console cannot send, says `"uzdoom": "compiles"`
and is held there only to UZDoom taking the mod and entering the level.

## Actors

A script class that extends `Actor` becomes a runtime actor class as a DECORATE one does: its defaults, properties,
flags, replacement and states go through DECORATE's own code (`engine/actors.cpp`), and a state's script function
runs through the state's action. A DECORATE class may extend a script class and inherits its script fields.

Engine fields are exported by `engine/actornatives.cpp`; `pos`, `vel`, `prev` and `scale` load per component, the
fixed_t fields and the BAM angles convert as they load and store. Fields FUA keeps in the rare-field block, and
`pitch`, are not exported yet: they are declared, and a function that uses one does not compile and becomes a stub.

A library native FUA's C++ does not export runs FUA's DECORATE action of its name where the arguments fit
(`engine/decorateactions.cpp`). The compiler binds it when `ComputeDecorateCallPlan` maps the script's arguments onto
the action's parameter codes; a call fills a block of `StateParams` slots and runs the action as a block's call does
(`RunActionCall`, features/decorate-blocks), handing back the action's jump as the returned state or its result as the
value. An optional argument the script leaves at its default takes DECORATE's default. `zscript/actors/decorateactions.zs`
declares as natives UZDoom's `Actor` functions FUA's library lacks whose names FUA's DECORATE has, such as `A_PosAttack`.
A native whose arguments do not fit stays a stub. A script's `Spawn` on a server announces the actor at once, as
DECORATE's spawns do, so what the same tic sends about it finds it on the clients.

A class records which of `Tick`, `PostBeginPlay`, `BeginPlay`, `DamageMobj` and `CanCollideWith` its scripts override,
and the engine calls its C++ directly unless it has one. A client runs none of them, nor a state's script function, as
it sees what the server's play code did; a state's native action, such as `A_Wander` or one that runs a DECORATE
action, is the engine's own and runs there as DECORATE's does.

A client-side object runs its overrides and state functions on whatever machine made it (`zs::OverrideRunsHere`).
`Level.CreateClientSideThinker` and `Actor.SpawnClientSide`, which ui code may call, make one on this machine alone
(`engine/thinkers.cpp`): a thinker gets `OF_ClientSide` and `OF_Transient`, and an actor's class must be `CLIENTSIDE`
(features/decorate-uzdoom), so no save keeps either and no snapshot sends one. A server makes none and returns null, as
it holds no client-side actor, so play code that spawns a cosmetic on a server shows it to nobody. FUA keeps them in
the world's thinker lists, where UZDoom keeps a second set, so `ThinkerIterator.Create` walks one side: the world's
unless it asks for the client-side one. `UiTick` and `PostUiTick` run each tic the world runs on a machine with a
screen, beside the status bar's tick and after the thinkers, and not while the game is paused, where UZDoom runs them
every tic.

`PlayerPawn` declares UZDoom's fields, those FUA's engine keeps bound and the rest failing the code that uses them, and
UZDoom's movement virtuals `PlayerThink`, `MovePlayer` and `CheckJump`, whose bodies are FUA's C++ (`P_PlayerThinkNative`,
`P_MovePlayerNative`, `P_CheckJumpNative` in `p_user.cpp`). As in UZDoom, `CheckJump` runs after `MovePlayer`, so an
override of `MovePlayer` that never calls `Super` still jumps. A client runs its own pawn's overrides of these three,
and only those, as it predicts its movement: what such an override spawns, gives or sounds also happens on the client,
once per replayed tic, so movement overrides should only move. A script's write to a `PlayerPawn` engine field such as
`JumpZ` stays on the server, where ACS's `SetActorProperty` would send it. The engine includes only `zscript.h`, which declares what it calls here. A script's fields go into saves after the engine's
own, behind a signature of their names and types, and a save made with other scripts stops the load with an error.

`Inventory` declares UZDoom's fields that FUA's C++ keeps, and its virtuals as natives whose bodies are FUA's C++
(`engine/inventory.cpp`), so an override's `Super` runs FUA's code, which descends from ZDoom 2.8 and Zandronum rather
than UZDoom's current script. Each C++ inventory class registers a shim, a subclass whose virtuals run a script
override when the object's class has one (`inventoryshim.h`, `TInventoryShim`), and a script class that overrides an
inventory virtual is made as its engine class's shim (`ClassReg::ConstructShim`, chosen in `FindScriptOverrides`).
FUA's C++ steps along an owner's inventory inside each item's `HandlePickup`, `ModifyDamage`, `AbsorbDamage` and
`GetSpeedFactor`, where UZDoom's caller walks the list: for an item with a script override the shim takes the next
step after the script, and the C++ inside the script's `Super` takes none (`zs::ChainContinues`), so each item is
asked once whether its script calls `Super` or not. `ModifyDamage` and `AbsorbDamage` receive the hit's inflictor,
source and flags (`zs::DamageScope`), which FUA's C++ does not pass on. A script's `CallTryPickup` on a server tells
clients of the item as a touch does (`SendScriptPickup`, features/net-replication). The library's inventory helpers
are UZDoom's script, `DepleteBy` among them.

`CustomInventory` is FUA's `ACustomInventory`, whose `TryPickup`, `Use` and `SpecialDropAction` run the item's
`Pickup`, `Use` and `Drop` states as UZDoom's script does; a state function that returns `false` fails its chain
(`StateAction` in `engine/actors.cpp`), and `CallStateChain` runs one from script.

`Weapon` declares UZDoom's fields, those FUA's `AWeapon` keeps bound, and its virtuals `GetReadyState`, `GetUpState`,
`GetDownState`, `GetAtkState`, `GetAltAtkState`, `EndPowerup`, `CheckAmmo` and `DepleteAmmo` as natives whose bodies
are FUA's C++ (`engine/weapons.cpp`); a weapon's shim (`TWeaponShim`) runs their overrides too. UZDoom's
`StateProvider` functions are declared on `Inventory`, where FUA's DECORATE has them, and with `Weapon`'s actions they
run FUA's DECORATE action of their name, as `Actor`'s do; `A_FireProjectile` returns the missile FUA's action hands
back (features/decorate-blocks `HandBackActors`). A native called bare from a state, without its optional arguments,
takes DECORATE's defaults for them. FUA's `A_Lower` and `A_Raise` take UZDoom's speed and `A_FireRailgun` its offset. A weapon's state
functions, and its overrides of the virtuals that pick its states and use its ammo, run on its owner's client too,
which predicts its weapon as it does with DECORATE's: what they change on the weapon also changes there.

`PSprite` is FUA's weapon layer (`pspdef_t`, `p_pspr.h`), whose block keeps room for a `DPSprite` in front of it, so
a script's field reads and writes go straight to the layer the engine ticks and draws. A player's layer gets its
object the first time script asks for it while mod scripts are loaded; a collector root keeps the object while the
layer lives, and the layer's removal destroys it, so a kept reference reads null once the layer has ended.
`psprites` and `Next` list the layers that have a state, in order, as UZDoom's do, and `Caller` is the weapon, or
the pawn for a layer the player's own states made, set again whenever the layers change. `PSpriteTick`,
`TickPSprites` and `ResetPSprite` stay FUA's C++, `baseScale` and `firstTic` are not exported, and a saved reference
to a layer loads as null.

## Event handlers

GameInfo's `AddEventHandlers` start once the scripts are built and live for the game; MAPINFO's `EventHandlers`, and
GameInfo's that extend `EventHandler`, start with each level and are saved with it (`engine/events.cpp`, after UZDoom's
events.cpp). An event calls only the handlers that override it (`interface/eventslots.cpp`), so an event nobody
overrides costs a test of one bit, and a mod's override of an event FUA never sends is listed as a load warning.

Play code runs only where the game is decided: a server and single player send events, a client sends none and sees
what they did through what the server sends (features/net-replication's level and player rows, snapshots). On a
server `consoleplayer` reads the first player in the game, and a play function that reads it is a load warning.

Input goes to handlers where it is typed, between tics, as UZDoom's `Responder` sends it (`zs::InputResponder`,
`computation/inputevents_compute`): a key, and a mouse move before it turns the view, to `InputProcess`, the level's
handlers last to first and then the static ones, and a key a handler takes goes no further. A handler that is a UI
processor takes keys and the mouse as GUI events in `UiProcess`, the mouse's only with `RequireMouse`, which shows the
pointer; game input from the mouse is held back while one is. A click opens no menu then. Since play code runs on the
server, a mod whose handler overrides `UiProcess` sends its handlers' `IsUiProcessor` and `RequireMouse` to every
client, so one the server's play code sets is every client's.

Every call into script goes through `CallScript` (`interface/scriptcall.cpp`), which ends the game naming the class and
member on an abort, and in a diagnostics build times it as `zscript/class/<cls>` or `zscript/handler/<cls>`, with
`zscript/total` for the outermost call and `zscript/calls` counting them.

## Replication

A play field of a mod's class that some `ui` code reads is replicated: the compiler notes each read
(`interface/netfields.cpp`), and once the scripts are built a class's read fields become its schema, after its
parent's, at most 64 a class. A field read through `players[consoleplayer].mo` or `CPlayer.mo`, casts aside, reaches
only its player's client and clients watching that player; any other read sends it to every client. A mod's `FUANET`
lump sets a field's audience, one `Class.field all` or `Class.field owner` a line, for a read the compiler cannot tie
to the console player, such as one through a local. Native, meta, static and `ui` fields, and the library's own, are
never replicated, apart from a handler's UI flags (see Event handlers).

A `PlayerPawn` class that overrides a movement virtual sends every play field its mod declares on it and its ancestors
up to `PlayerPawn` to its player, who predicts them: the client keeps the server's values of the plain-value ones
(numbers, names, colours, vectors and arrays of them) for the tic each snapshot acknowledged, and puts them back before
it replays its moves from that tic (`zs::SavePredictedFields`, `zs::RestorePredictedFields` in `engine/netwire.cpp`).
An event for its own pawn is written over the values it kept, so a field the event leaves out is the server's and not a
prediction (`computation/predfields_compute`).

A server with a mod's scripts loaded compares each player's held amounts with what its clients were told, at the
tic's end, and sends each difference (features/net-replication `heldstate`), since script writes `Amount`, destroys a
held item or calls the library's `TakeInventory` where no command of FUA's C++ sends anything.

The server sends a changed field in the snapshot, as `SNAPEV_SCRIPT` for an actor and `SNAPEV_OBJECT` for an object
it names by index, such as an event handler (features/net-snapshot `scriptevents.cpp`), until the client acknowledges
it. The schema's hash is in the handshake, which refuses a client whose scripts replicate other fields, and in a
clientside demo's header.

`netevent name [a1 [a2 [a3]]]` and `EventHandler.SendNetworkEvent` run `NetworkProcess` where play code runs, with the
sender's player, at the start of its next tic. A client sends each in four packets with a sequence number, since its
packets are never resent. `event` runs `ConsoleProcess` where it is typed, and `SendInterfaceEvent` runs
`InterfaceProcess` on one player's machine (`engine/netevents.cpp`).

## HUD

`Screen`, `Font` and `TexMan` draw through FUA's canvas (`engine/screen.cpp`): a script's `DTA_` tags map to the
engine's (`computation/scriptdrawtags_compute`) and are read through the canvas's `FDrawTags`, as C++ draws' are. A
script may draw only inside ui code the engine calls to draw, `RenderOverlay`, `RenderUnderlay`, a status bar's or a
HUD message's `Draw`; anywhere else the draw aborts. `RenderUnderlay` runs before the status bar draws and
`RenderOverlay` after the HUD messages over it (`g_shared/shared_sbar.cpp`).

GameInfo's `StatusBarClass` makes a mod's script status bar (`engine/statusbar.cpp`, on `features/statusbar-core`),
which lives for the game as UZDoom's does, while a level's start drops its messages.
FUA's C++ status bars run each script override of a `BaseStatusBar` or `HUDMessageBase` virtual
(`interface/overrides.cpp`), and a script's `Super` call to a native virtual runs the C++. FUA passes `TicFrac` as 0,
since a frame draws the last tic. The status bar helpers that read inventory stay stubs until FUA's inventory classes
are script classes, and FUA's own status bars stay C++, so a mod's bar extends `BaseStatusBar`, not `DoomStatusBar`.

## Menus

MENUDEF builds an option menu as a script menu (`engine/menus.cpp`) when its `Class` is a script `OptionMenu` or one
of its items is a script `OptionMenuItem` class, as UZDoom's parser builds it: each item through its class's `Init`
and the arguments that takes. FUA's own menus stay C++. Script `Menu` is `DMenu`, whose C++ sends a script menu its
keys, mouse, ticks and back button and runs each override (`zs::UiOverride`); `OnReturn` runs when a submenu closes.
A mod reaches only what NetsafeZScript allows (`computation/scriptcvar_compute`): `CVar.FindCVar`, and a cvar named
in its code, find no password or private server setting, the engine's public and listed cvars only read, and only
the mod's own CVARINFO cvars change; `Menu.SetMenu` opens only the menus the mod defined. Script menus have no key
binding items, colour picker or list menus, keep UZDoom's tooltip settings; a script item
cannot join one of FUA's own menus, and `AddOptionMenu` adds at the end. `Menu.SetMenu` from a tic on the game thread
opens the menu when the tic is handed back.

## Benchmarks

`bench/` times loops, maths, fields, calls, virtual calls, strings, arrays and maps in script and prints
`zsbench <name> <ms>`. The scenario takes the median of its runs and gates it against a baseline saved in
`~/.forkundera/baselines`; on UZDoom it runs the interpreter (`vm_jit 0`), and `--jit` adds the JIT's readings.
`--headless` runs them in the headless test binary, with no engine, and `--browser chrome|firefox` in that browser on a
staged web build (`web_compile.sh`'s `dist-web`, or `--dir`), each against a baseline of its own.

```sh
node tools/fuactl/scenarios/zscriptbench.mjs                  # on ours
node tools/fuactl/scenarios/zscriptbench.mjs --headless       # in zandrox_tests_zscript, from build-tests
node tools/fuactl/scenarios/zscriptbench.mjs --browser chrome # on dist-web in headless Chrome; firefox runs headed, off-screen
node tools/fuactl/scenarios/zscriptbench.mjs --uzdoom --jit   # on a UZDoom build
```

## The interpreter

A call from script to script stays inside the interpreter's loop: the callee's frame comes from the thread's one
frame stack, its arguments are register moves, and its return pops back into the caller. Calls nested deeper than
`MaxNestedScriptCalls` abort the script, and an abort's trace lists the innermost and outermost calls and counts the
rest. Natives are called directly, with no per-call counter.

An engine field the engine keeps in fixed point (`fixed_t`) or as a BAM angle (`angle_t`) is exported with
`DEFINE_FIELD_FIXED` or `DEFINE_FIELD_BAM`, and the script declares it `double`. Each read and write is one
instruction (`LFX`/`SFX`, `LBAM`/`SBAM`) that converts on the way: a fixed field rounds to the nearest 1/65536 and
clamps, an angle reads as degrees in [0, 360) and wraps when written.

The pairs of instructions the trial mods run back to back most are fused (`vm/vmpairs`, `computation/fusion_compute`).
When a function is built, the first of each such pair takes a fused opcode that does its own work and then runs the
second's handler with no dispatch; the second stays in place, so a jump to it still runs it alone. The pairs are a
call's arguments (`PARAM` then `PARAM`, `PARAM` then `CALL_K`), a field's address then its read (`ADDA_RK` then `LW`
or `LDP`) and an increment then its store (`ADDI` then `SW`). They fill the opcode byte's last five values.

A function's code, line table and constants share one allocation, each part starting on its own alignment
(`computation/blocklayout_compute`), where UZDoom packs them and its doubles and pointers can land misaligned.

Script `int` addition, subtraction, multiplication and negation wrap as two's complement
(`computation/intwrap_compute`), where C++ leaves a signed overflow undefined.

## Fuzzing

`ParserFuzz` in the headless tests edits FUA's script library and the trial mods at random and parses each
result, which must be parsed or rejected but never crash. CI runs 3000 edits from seed 1; a local run widens it:

| variable             | what it does                                                         |
|----------------------|----------------------------------------------------------------------|
| `ZS_FUZZ_SEED`       | the seed, so one seed names the same run on every platform           |
| `ZS_FUZZ_ITERATIONS` | how many edits to make                                               |
| `ZS_FUZZ_CORPUS`     | a folder of more scripts to edit, such as another engine's library   |
| `ZS_FUZZ_FROM`       | makes the edits before this one without parsing them, to replay one  |
| `ZS_FUZZ_LAST`       | a file each input is written to before it is parsed                  |

A crash or a hang leaves its input in `ZS_FUZZ_LAST`; its fix comes with a test in `headless/parse_zstest.cpp`.

## Symbol dump

`SymbolDump` in the headless tests parses a script library with the ported parser and writes one line per
declaration: kind, owner, name, file, line, flags, scope, version, deprecation, parent, what it replaces, its parts
(an enum's values, a property's fields) and a hash of its syntax tree. The ZScript functionality tracker
(`commit-tracker/zscript`) reads UZDoom's surface from it, with `ZS_SYMBOLS_ROOT` naming the tree and `ZS_SYMBOLS_OUT`
the file. `Registry` compiles FUA's library and, with `ZS_REGISTRY_OUT` naming the file, writes each native with the
status the rules give it bound and unbound, which the tracker's `registry` command reads.

## Dev tools

`fua_zs_eval <statements>` (dev mode) compiles a line as the body of a static function against FUA's script
library, which it compiles on first use, and runs it; quote a line holding semicolons.

```
fua_zs_eval Console.Printf("%d", 6 * 7)
fua_zs_eval "int a = 2; for (int i = 0; i < 5; i++) a *= 2; Console.Printf(\"%d\", a)"
```

In a diagnostics build, `fua_zs_countpairs 1` (dev mode) counts each pair of instructions the interpreter runs back to
back (`vm/vmpairs`), and `fua_zs_pairs [n|clear]` prints the n run most as `zspair <first> <second> <count>`, every
one with 0; a public build has no counting check in its loop. `scenarios/zscriptpairs.mjs` runs every trial with
counting on and prints the pairs run most across them (`--skip trial_stress` leaves out its one hot loop), which
picked the interpreter's fused instructions.

## Engine hooks

| where                         | what                                                                                    |
|-------------------------------|-----------------------------------------------------------------------------------------|
| `dobject.cpp` `PropagateMark` | marks a script class's object fields, arrays and maps                                   |
| `dobject.cpp` `PointerSubstitution` | substitutes in a script class's object fields, arrays and maps                    |
| `dobjtype.cpp` `CreateNew`    | constructs a script class's strings, arrays and maps (`InitializeSpecials`)             |
| `dobjtype.h`                  | the script members of `PClass` (`VMType`, `Virtuals`, `Fields`, script pointers)        |
| `c_cvars.h` `ValueAddress`    | where a cvar's value lives, which compiled script reads directly                        |
| `textures.h` `CountAddress`   | the live texture count, which compiled texture-index bounds checks read                 |
| `CMakeLists.txt`              | `zscript.cmake`'s sources before `zzautozend.cpp`, and `engine/`'s files                |
| `thingdef.cpp` `LoadActors`   | the engine's DECORATE, the mods' ZSCRIPT (`zs::LoadModScripts`), the mods' DECORATE, then the function bodies (`zs::BuildModScripts`) |
| `thingdef.cpp` `DecoDerivedClass` | a DECORATE class that extends a script class gets its script type (`DeriveScriptClass`) |
| `thingdef_data.cpp` `GetFlagList` | the actor flags, which script reads as `b` fields                                   |
| `thingdef_codeptr.cpp` `pr_cajump` | the random generator script's `random` calls in state functions share with DECORATE |
| `dthinker.h` `CallTick`       | `Tick` or its script override (`zs::CallTick`), which every engine tick calls           |
| `dthinker.cpp`, `dthinker.h`  | `PostBeginPlay` through the virtual `CallPostBeginPlay` (`zs::CallPostBeginPlay`); `Level`, which script reads as `Thinker.Level` |
| `p_mobj.cpp`, `g_game.cpp`    | `BeginPlay` through `zs::CallBeginPlay`                                                 |
| `p_user.cpp`, `cl_demo.cpp`, `cl_main.cpp`, `net-snapshot/ghostactor.cpp` | each direct `Tick` through `CallTick`, `BeginPlay` and `PostBeginPlay` through `zs::Call*` |
| `p_interaction.cpp` `P_DamageMobj` | calls a `DamageMobj` override; the C++ is `P_DamageMobjNative`, which `Super` reaches |
| `p_user.cpp`, `p_local.h` `P_PlayerThink` | `PlayerThink`, `MovePlayer` and `CheckJump` through a script override (`zs::CallPlayerOverride`), the jump split out of `MovePlayer` into `CheckJump`; the C++ is `P_*Native`, which `Super` reaches |
| `cl_pred.cpp` | the pawn's predicted script fields put back with its position (`zs::RestorePredictedFields`), and `oldbuttons` the tic before's buttons on each replayed tic, as the server's are |
| `cl_main.cpp` `CLIENT_ApplyLocalBlock`, `MoveLocalPlayer` | the server's predicted script fields kept for the acknowledged tic (`zs::SavePredictedFields`) |
| `dobject_engine.cpp` `SerializeUserVars` | a script's fields after the engine's (`zs::ArchiveScriptFields`)             |
| `dobjtype_actor.cpp` `RemovingSince` | the classes that stay forget replacements by the classes a failed mod made       |
| `namedef.h`                   | the names UZDoom's game code generation uses                                           |
| `d_main.cpp` restart          | frees the scripts before `PClass::ClearRuntimeData` (`zs::UnloadScripts`)               |
| `p_map.cpp`                   | `CanCollideWith` where UZDoom asks it: `P_TeleportMove`, `PIT_CheckThing`, `P_TestMobjZ`, `P_PushUp`, `P_PushDown` |
| `p_enemy.h`                   | `DoWander`, the engine's `A_Wander` that script's calls                                 |
| `p_enemy.cpp` `P_DropItem`    | clients are told a dropped item its drop state used up is gone, as they were told of its spawn |
| `p_pspr.h`, `p_pspr.cpp`      | a weapon layer's block keeps room for its script object (`DPSprite`); the layers make, link and destroy their objects, and a collector root marks them |
| `features/sprites/pspritebuild.cpp` | a layer's corner offsets read from `coord`, the shape the script's `Coord0` to `Coord3` take |
| `features/decorate-blocks/blocks.cpp` | `RunActionCall`, which runs a DECORATE action for a native and hands back its jump and result |
| `dobjgc.cpp`                  | `zscript/gc_step` and `zscript/gc_full`, the collector's time                           |
| `dobjtype.cpp` `StaticRemoveSince` | takes back the classes a mod that failed to load made                              |
| `network.cpp` `NETWORK_Construct` | ZSCRIPT lumps under `sv_pure`; their includes join as the parser reads them         |
| `actor.h`, `p_mobj.cpp` `CallPostBeginPlay` | `WorldThingSpawned` once an actor's `PostBeginPlay` ran                    |
| `cl_main.cpp`                 | an actor a client spawns runs `CallPostBeginPlay`                                       |
| `p_mobj.cpp` `AActor::Destroy`, `Revive` | `WorldThingDestroyed`, `WorldThingRevived`                                   |
| `p_mobj.cpp` `P_SpawnPlayer`  | `PlayerSpawned` and `PlayerEntered` beside the ENTER scripts, `PlayerRespawned` beside the RESPAWN ones |
| `p_interaction.cpp`           | `WorldThingDied`, `PlayerDied`, `PlayerDisconnected`; `WorldThingDamaged` once per hit that dealt damage, from a wrapper around the damage body |
| `p_spec.cpp` `P_ActivateLine` | `WorldLinePreActivated`, which may refuse, and `WorldLineActivated`                     |
| `a_lightning.cpp`             | `WorldLightning` with each flash                                                        |
| `p_tick.cpp` `P_Ticker`       | `TicStarting` before the thinkers, `WorldTick` after them; where a screen is, `UiTick` beside the status bar's tick and `PostUiTick` at the tic's end |
| `p_setup.cpp` `P_SetupLevel`  | the level's handlers start once the map opens (`StartMapHandlers`)                      |
| `g_level.cpp`                 | `NewGameStarting` in `G_InitNew`, `LevelLoaded` before the deferred scripts, `LevelUnloading`, `ArchiveLevelHandlers` in the level's save |
| `sv_main.cpp`                 | `PlayerEntered` after a client's deferred ENTER scripts                                 |
| `info.cpp` `GetReplacement`, `GetReplacee` | `CheckReplacement` and `CheckReplacee` before the actor's own replacement  |
| `gi.cpp`, `g_mapinfo.cpp`     | GameInfo's `AddEventHandlers`/`EventHandlers` and MAPINFO's `EventHandlers`             |
| `version.h`                   | `SAVEVER` 4576, from which a level's save holds its handlers                            |
| `cl_main.cpp`, `sv_main.cpp` handshake | the schema hash, and `NETWORK_ERRORCODE_WRONGSCRIPTSCHEMA` for a client whose hash differs |
| `cl_main.cpp` `CLIENT_SendCmd` | a client's network events (`zs::WriteNetEvents`)                                        |
| `sv_main.cpp` `CLC_FUANETEVENT` | a client's network event read and queued for the next tic (`zs::ReadNetEvent`)        |
| `cl_main.cpp` `FuaInterfaceEvent::Execute` | an interface event from the server (`zs::InterfaceEventArrived`)            |
| `cl_commands.cpp`, `sv_commands.cpp`, `network_enums.h`, `protocolspec/spec.misc.txt` | `CLC_FUANETEVENT` and `SVC2_FUAINTERFACEEVENT` |
| `cl_demo.cpp`, `version.h`    | the schema hash in a clientside demo's header, from `DEMOGAMEVERSION` 0x21D             |
| `mcp_rpc.cpp` `world.actors`  | with `script`, each actor's script fields and the script objects by index, for netdiff  |
| `mcp_rpc.cpp` `ui.hud`        | a quad's palette remap as its colours' checksum (`MaterialRemapChecksum`), alike on every machine |
| `g_shared/shared_sbar.cpp`    | `RenderUnderlay` in `DrawBottomStuff`, `RenderOverlay` in `DrawTopStuff` (`zs::RenderUnderlay`, `zs::RenderOverlay`) |
| `v_video.h`, `v_draw.cpp`, `v_text.cpp` | `FDrawTags`, a draw's tags read through a reader, which a script's draw supplies |
| `dobjtype.h` `ScriptOverrides` | the virtuals a class's scripts override, which the status bar and inventory hooks test |
| `dobject.h` `IMPLEMENT_CLASS`, `dobjtype.h`, `dobjtype.cpp` | each class's `TScriptShim` constructor as `ClassReg::ConstructShim`, copied to the classes derived from it |
| `g_shared/a_pickups.h`        | includes `inventoryshim.h`, whose `TInventoryShim` overrides each inventory virtual for a script override, and `TWeaponShim` each weapon one; `AWeapon::CheckAmmo` and `DepleteAmmo` are virtual |
| `p_pspr.cpp`, `p_pspr.h`, `g_hexen/a_fighteraxe.cpp` | `A_Lower` and `A_Raise` take UZDoom's speed, `A_Raise`'s body as `P_RaiseWeapon`, which the fighter axe calls |
| `g_doom/a_doomweaps.cpp`, `wadsrc/static/actors/shared/inventory.txt` | `A_FireRailgun` takes UZDoom's offset; DECORATE's declarations of the three |
| `a_pickups.cpp`, `a_armor.cpp`, `a_artifacts.cpp`, `a_keys.cpp`, `a_weapons.cpp`, `g_strife/a_coin.cpp`, `g_hexen/a_flechette.cpp` | each step along an owner's inventory asks `zs::ChainContinues` |
| `p_interaction.cpp` `P_DamageMobjNative` | the hit's inflictor, source and flags for inventory overrides (`zs::DamageScope`) |
| `menu/menu.h`, `menu/menu.cpp` | `DMenu`'s script fields; each virtual runs its script override (`zs::UiOverride`), a GUI event `OnUIEvent` (`zs::MenuUiEvent`) and any other `OnInputEvent` (`zs::MenuInputEvent`), a closing submenu its parent's `OnReturn`, and `M_SetMenu` opens a script menu first (`zs::OpenScriptMenu`) |
| `g_game.cpp` `G_Responder`, `d_main.cpp` `D_PostEvent` | a key or GUI event, and a mouse move before it turns the view, offered to the handlers first (`zs::InputResponder`) |
| `win32/i_input.cpp`, `posix/sdl/i_input.cpp`, `posix/cocoa/i_input.mm` | a UI processor turns GUI capture on (`zs::WantsGuiCapture`); on SDL and Cocoa one that requires the mouse shows the pointer (`zs::WantsNativeMouse`) |
| `win32/i_mouse.cpp`, features/mouse-capture `nativemouse_compute` | a UI processor that requires the mouse shows the pointer, fullscreen too |
| `menu/menu.cpp` `M_Responder` | a click opens no menu while a UI processor holds input |
| `sv_main.h`, features/federated-server-registry `sv_serverregistry.cpp` | `SQF2_FUA_SCRIPT_WARNINGS` sends each mod's warning counts in a launcher reply, from the source `engine/library.cpp` installs (`SERVER_SERVERREGISTRY_SetScriptWarningSource`) |
| features/server-browser `browser.cpp`, `zx_serverbrowsermenu.cpp` | the browser asks for the warnings, reads them (`launcherfields_compute`) and lists them under the server's files |
| features/join-screen `joinscreen.cpp` | the join screen lists the warnings above its band from authenticating on |
| `menu/menudef.cpp`            | an option menu with a script class or script items built by `zs::ParseScriptOptionMenu`, each menu noted as a mod's or the engine's (`zs::NoteMenuDefined`), script menus pushed down for the tab bar (`zs::ShiftScriptMenusDown`) |
| `dobject.h`, `menu/optionmenu.cpp`, `menu/menuinput.cpp` | `IMPLEMENT_CLASS_NAMED`, which registers `DOptionMenu` and `DTextEnterMenu` under other names so `OptionMenu` and `TextEnterMenu` are the script classes |
