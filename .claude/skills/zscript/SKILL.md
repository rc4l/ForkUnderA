---
name: zscript
description: How ZScript support comes to ForkUnderA — the rules every phase keeps (UZDoom's compiler on FUA's own interpreter beside the fixed64 engine, three-layer bindings, NetsafeZScript, warn and skip, the networking schema), the ZScript functionality tracker and its pinned upstream commit, trial mods, and the tooling pass before each phase. Use for any work on running mods' ZSCRIPT lumps, binding a script function or field to FUA's C++, writing or judging a trial mod, or updating the ZScript tracker.
---

# ZScript in FUA

A mod's ZSCRIPT lump compiles against FUA's script library and runs on FUA's own engine. FUA ports UZDoom's
compiler front end and runs the result on an interpreter of its own, built for speed, with no JIT. The engine
keeps its fixed64 physics, its C++ base game and its netcode. Phases 0 to 4 are the MVP: clear the ground, the
language core, lumps load, actors in single player, and event handlers run by the server. Phases 5 to 9 add the
networking bridge, `ui` code on clients, weapons and the predicted player, client-side play and menus, and the
rest of the API. All of it is one branch and one pull request.

## Before each phase: the tooling pass

Before a phase starts, work out which fuactl upgrades, tools and skills it needs, build them, and commit them on
the program's branch. It may need nothing; say so. The pass ends there: the phase itself starts only when asked.

## The pin

`commit-tracker/zscript/config.json` pins one commit of the upstream language. The tracker's rows and every
trial's reference run use that commit, and a reference build from any other commit judges nothing. A scenario
judges both engines by the verdict lines each logs, as `scenarios/decorateuzdoom.mjs` does.

## The functionality tracker

`fuactl tracker zscript` (`commit-tracker/zscript/README.md`): one row per class, struct, enum, constant, field,
function, property, flag, hook point and keyword of UZDoom's ZScript at the pin, each with a status: `pending`,
`bound`, `script`, `stub-cosmetic`, `stub-gameplay`, `refused` or `lacking`. Use `next` and `list` to pick work,
`show` to see a row with its upstream file and history, and `mark` to record a verdict. `pull` moves the pin, and
every trial's reference run moves with it. `check` runs in CI.

The status of each native FUA's library declares, and of each script function it takes unchanged, comes from the
code, never from `mark`: `registry` fails where a row disagrees, `registry --apply` writes the code's status, and CI
runs `registry` once the tests have built the headless binary. Run `registry --apply` after binding, stubbing or
refusing a native, and commit the rows with the code.

## Rules every phase keeps

- **Bindings come in three layers**, the pattern `features/decorate-uzdoom` set: a pure `Compute` helper, one typed
  engine function that DECORATE, ACS and ZScript all call, and a thin adapter per language. Never a ZScript-only
  copy of engine logic.
- **fixed64 stays.** Positions, velocities and heights stay 48.16 `fixed_t`, and angles stay BAM. Script code works
  in doubles. Engine fields load and store through fixed-point and BAM instructions, and a double written to one
  rounds as a DECORATE value does. Never read a `fixed_t` as a double in memory (`fixed64-widening`).
- **The base game stays C++.** A hook costs nothing unless a class overrides it, and a game with no ZSCRIPT lump
  runs exactly as fast as a build without ZScript.
- **NetsafeZScript never binds** console commands from script (`OptionMenuItemCommand.DoCommand`), `CVar.SaveConfig`,
  the `SavegameManager` natives, `Level.MakeAutoSave` and `MakeScreenShot`, `KeyBindings.SetBind` and
  `UnbindACommand`, the `JoystickConfig` setters and `Reset`, `MoviePlayer`, or the script debugger. The rules table in
  `features/zscript/computation/nativestatus_compute.cpp` lists them, and `trial_sandbox` calls each one the library
  declares. Cvar reads are the mod's own and an engine allow-list, never sensitive or password cvars; cvar
  writes are the mod's own CVARINFO cvars only; `Menu.SetMenu` opens the mod's own menus; `MSTime` in play code reads
  the game clock; ACS `ScriptCall` reaches `play` static functions only. A refused call warns and does nothing.
- **No runtime limits UZDoom lacks**: no instruction budget, recursion limit or memory cap. A script abort ends the
  game as it does on UZDoom.
- **Warn and skip.** A function FUA lacks is a stub that warns once and returns an empty value; a field it lacks is
  shadow storage. Cosmetic stubs skip quietly after one warning; gameplay stubs warn loudly. Each use also gives a
  load warning, and a trial that uses one lists its warnings in `trial.json`'s `warnings`.
- **Networking.** Play code runs on the server only; clients see mirrors. One schema gives every field a script can
  write a carrier (snapshots, a change set, an existing send, or none) and an audience (`server`, `owner` plus any
  client watching through their eyes, `team`, `all`). Engine fields keep today's audiences in the MVP; each one's
  is in `commit-tracker/zscript/netfields.tsv`, and CI fails on an engine field without one. A binding that changes
  actor, player or level state also follows `netcode-adaptation`.
- **Trials, not mod collections.** Each phase is proven by small trial mods written in the repository
  (`features/zscript/trials/`, run by `tools/fuactl/scenarios/zscripttrial.mjs <trial> [--uzdoom]`), each run on
  FUA and on upstream at the pin. Never gather or depend on existing mods. Language trials run in CI; trials that play
  the game run locally, since CI plays no game.
- **Benchmarks** live in `features/zscript/bench/`, run by `tools/fuactl/scenarios/zscriptbench.mjs [--uzdoom [--jit]]`
  and gated against a baseline in `~/.forkundera/baselines`. UZDoom's interpreter (`vm_jit 0`) is the number to
  beat; a change to the interpreter or a binding's calling path is measured before and after.
- **Ported code** carries provenance links (`provenance-links`), and identifiers FUA invents carry `fua_`
  (`fua-naming`).
