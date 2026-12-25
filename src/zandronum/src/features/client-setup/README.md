# features/client-setup

The `ClientSetup` state label: frames each client copy of an actor runs once as the copy comes into being,
whatever state it starts in, and single player runs once before the actor's first tic. A dedicated server
never runs it. Asked for by DnD (`.claude/specs/fua-client-setup-label.md`) for the Avatar of Chaos's
client-side orbiting balls. Modder docs: `docs/modding/decorate/ClientSetup.html`.

- **Walk:** from the label's first frame through zero-tic frames, ending after a timed frame or one whose
  next state is not the one after it (a flow keyword), and before a frame another label starts
  (`ComputeSetupWalk`, at most `kMaxFrames`). Found once per class as its states are installed, kept in
  `FActorInfo::FuaClientSetup` and `FuaClientSetupFrames`.
- **Owned frames:** each walk frame gets `FState::FuaClientSetup`, so `SetState` never runs its action and a
  state machine passing the label (`Goto ClientSetup`) runs nothing twice. A first frame another label shares
  is left unmarked, and so is a frame the class inherited (`ComputeMarksFrame`), since states are shared with
  subclasses and only the ancestor's own pass knows its other labels.
- **Runs:** `RunWalk` calls each frame's action with a `StateCallData`, so a jump is handed back and dropped
  and the actor's state is untouched. It stops if the actor is destroyed.
- **Who runs it:** single player, and on a client an actor of its own (a cosmetic copy, a `+CLIENTSIDEONLY`
  spawn, net id 0), at its first tic (`ComputeSetupAtFirstTick`). A snapshot mirror is listed as it is made
  and runs the walk after the mirror pass that took its first record, with only the actions a mirror runs
  (spawners, client marks, `CLIENTSIDE` scripts whose parameters own no special).
- **What a mirror has:** position, angle, tid and state at its first run. Props (user variables, args, scale,
  material) come in `SNAPEV_PROPS` once the client acks the enter, so the first run can see class defaults;
  `target` comes once it resolves, `master` and `tracer` never. Running after the props would need the server
  to say a set is coming, a wire change left out.
- **Not for players:** the local and viewed players get no mirror (`ghost_ExcludedPlayer`) and have a net id,
  so neither runs it; the docs say the label is not meant for player classes.
- Needs snapshot level 3 online; a legacy client's copy (net id set) never runs it.

## Hooks

- `namedef.h`: `NAME_ClientSetup`.
- `info.h`: `FState::FuaClientSetup`; `FActorInfo::FuaClientSetup` and `FuaClientSetupFrames`.
- `p_states.cpp` `FStateDefinitions::InstallStates`: `CacheClass`.
- `p_mobj.cpp` `AActor::SetState`: an owned frame's action is not run.
- `dthinker.cpp` `FThinkerList` run: `AtFirstTick` after `PostBeginPlay`.
- `features/net-snapshot/ghostactor.cpp`: `g_csDue` filled in `ghost_CreateMirror`, emptied in
  `ghost_DropMirror` and the table clears, run by `ms_RunClientSetups` after the mirror pass; the entry-script
  walk skips owned frames.

## Tests

- `computation/clientsetup_compute_test.cpp`.
- `tools/fuactl/scenarios/netclientsetup.mjs`: offline and at snapshot level 3, with a reconnect and remade
  mirrors; a parent whose Glow shares its ClientSetup frame and a child overriding Glow; a server-set user
  variable and arg read at the first run and later.

## Follow-up

- `ClientTeardown`, run once when a client copy is dropped or destroyed, was left out: DnD's attachments end
  themselves when their owner is gone.
