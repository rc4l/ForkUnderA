---
name: upstream-port
description: How to port anything from GZDoom/UZDoom (or Zandronum's zandronum-stable) into ZandroX — staircase renderer batches, post-wall C++ features, scriptified features, and born-in-ZScript features — using the features/ pattern, the scout, the Rosetta index, and the fixed64 + manual-E2E verification gates. Use whenever bringing upstream code, features, or fixes into this engine.
---

# Porting upstream (GZDoom/UZDoom) work into ZandroX

ZandroX is a fixed-point (64-bit 48.16), client/server engine. Upstream is float-sim and
ZScript-heavy. Every port goes through ONE of four routes, decided by the scout — never freehand.
Prior art and rationale: `docs/renderer-staircase.md`, `docs/hwrender-portability-scope.md` (the
seam catalog — read §12 before touching textures). The routes below bring engine features into C++;
ZScript itself (the language, the VM and its bindings) comes in through the `zscript` skill.

## Step 0 — always run the scout first

```
tools/backport-scout.sh ../UZDoom <upstream path>
```

It answers: whether the file touches the script VM, scriptification ancestor (Rosetta), and the delta since. Regenerate
the index after upstream pulls: `tools/zscript-rosetta-gen.sh <clone> > tools/data/zscript-rosetta.tsv`.

When porting a specific fix rather than a whole file, trace it to its origin commit (`cd $UP && git log --oneline -- <path>` or `git log -S<symbol>`) and port that change with its rationale — don't reason from the HEAD snapshot alone.

## Step 0.5 — the commit tracker is the coverage ledger

There are two ledgers: `commit-tracker/coverage.tsv` for UZDoom and `commit-tracker/zandronum/coverage.tsv`
for Zandronum's `zandronum-stable` (Mercurial, `../Zandronum`). `fuactl tracker show <sha>` finds the row
in either; `fuactl tracker mark` sets it, and its twin's. `commit-tracker/coverage.tsv` holds one row per
upstream commit from our parity anchor (`ad88cfc5e`) to UZDoom HEAD, each marked `pending` / `ported` / `adapted` / `skip`. Before
porting, look the commit up there; when a port lands, set its row (`ported` = faithful/re-diffable,
`adapted` = our own reimplementation, `skip` = won't take — note why). A deliberately scoped-down
port is `adapted` or stays `pending` with the leftover in the note — **never** `ported`; that is how
silent scope-narrowing is caught. To find which commits touched a file, use `commit-tracker/index.tsv`
(`path → shas`) — see `commit-tracker/README.md` for the query recipes. Re-run `commit-tracker/regen.sh`
after an upstream pull; it appends new commits as `pending` and preserves every status you've set.

**A Zandronum port** is usually the simplest route of all, because Zandronum's tree is ours: same
layout under `src/zandronum/`, same netcode, same ACS and DECORATE. `fuactl tracker diff <node> --apply`
lands it. But it is not free: Zandronum still assumes a **32-bit `fixed_t`**, so every Zandronum port
gets the `fixed64-widening` audit; Zandronum's netcode commits target its own transport, so the
behaviour is ported and our transport kept (`netcode-adaptation`); and where it overlaps something of
ours, its design is taken only if it is the better one (`sequential-backport`, "The Zandronum ledger").
Tag it `zandronum@<node>` (`provenance-links`).

## The four routes

1. **Staircase batch** (renderer commits, 2013-12→2016-01 window): cherry-pick the upstream commits
   of one flight (see the flight table in `docs/renderer-staircase.md`), hand-merge around the
   [BB]/[AK] Zandronum divergence. The window is ZScript-free.
2. **Post-wall clean C++** (scout says NONE, e.g. `common/rendering`): adapt directly, but check
   the seam catalog first — never adopt their scene layer, texture model (`FGameTexture`), or frame
   loop wholesale; the hybrid attempt's 15 seams are the map of what goes wrong.
3. **Scriptified feature** (Rosetta has an ancestor): take the C++ ancestor at `<commit>~1` as the
   skeleton, translate the ZScript delta since back into C++. The scriptification commit is a 1:1
   translation — use it as the Rosetta stone for idiom mapping.
4. **Born-in-ZScript** (no Rosetta record): the ZScript file IS the spec. Rewrite in C++ from
   reading it. Natives it calls usually still exist in our tree under old names; grep before
   reimplementing.

## Where the code lands (the features/ pattern — `src/zandronum/src/features/README.md` is law)

- New feature → `features/<kebab-name>/` with a README listing every in-place engine edit.
- Pure decisions → `features/<name>/computation/<x>_compute.{h,cpp}` + colocated `_test.cpp`.
  Globbed into the tests only, so list each in the engine's `add_executable` too — **must be header-pure** (no engine/GL/SDL includes).
  The engine and the tests both build at C++20.
- Feature glue `.cpp` → add to `add_executable( zdoom … )` **before `zzautozend.cpp`** (the creg
  link-order rule); never a trailing `target_sources` for anything with `IMPLEMENT_CLASS`.
- In-place edits to existing files stay in place; enumerate them in the feature README.
- Staircase batches are the exception: they modify `gl/` in place, mirroring upstream's own diffs.

## The non-negotiable gates, in order

0. **Proactive enforcement (user directive)**: any flight/port that REMOVES an API or dependency
   must, in the same commit, (a) append the removed API's call pattern to
   `tools/removed-api-tripwire.sh` and (b) sever its linkage in the build — the linker is part of
   the tripwire. Never rely on one platform's strictness to catch stragglers (the gluPerspective
   lesson: mac/linux tolerated a missed call for a full CI round because GLU was still linked
   there; only Windows enforced it).
1. **Tripwire**: `tools/removed-api-tripwire.sh` (in CI). A ported file's script exports (its
   `DEFINE_ACTION_FUNCTION`s, `IFVIRTUAL` calls and fields) are left out of the C++ port and become
   `features/zscript` bindings (the `zscript` skill); the F2DDrawer precedent says they are typically
   self-contained blocks under ~6% of the file.
2. **fixed64 audit** (see the `fixed64-widening` skill): every fixed→float crossing goes
   `int64 → double → float` (`features/hwrender/computation/vertexconvert_compute` is the tested
   reference); grep applied hunks for `fixed_t`, `FRACBITS`, `<<16`, `(int)` casts. Upstream code
   declaring its own `fixed_t` MUST defer to `basictypes.h` — the strong type catches collisions at
   compile time; treat any such error as a real finding, not noise.
3. **Client/server netcode** (see the `netcode-adaptation` skill): ZandroX is client/server, upstream
   is not. Any port touching **actor state, movement/collision, spawning, AI, player state, RNG, or
   sound** must be server-gated (`NETWORK_InClientMode()`) and broadcast via the matching
   `SERVERCOMMANDS_*`, with the sync RNG (`P_Random`) preserved and byte/bit-exact wire-format
   regression tests added. A desync is invisible to a single-player build+run, so this gate is
   verified only by a **multiplayer** E2E. Beware the inverse trap: an upstream commit that is *itself*
   a netcode fix targets P2P lockstep (`d_net.cpp`/ticcmd), a mechanism we replaced — skip it unless
   the gameplay bug reproduces under C/S, then write the C/S equivalent, never the diff.
4. **Build everywhere**: local `mac_compile.sh`, then CI (draft PR triggers Linux/Windows — branch
   pushes alone skip the build jobs). MSVC flags are spelled per-compiler; MSVC also catches real
   ODR bugs ELF/Mach-O swallow — same-name classes get a `Legacy` prefix rename (precedent:
   `LegacyFRenderState`, `LegacyFlatVertexBuffer`).

   **Build ALL targets, not the one you are iterating on.** `zdoom` is not the project. Several
   targets compile the same `src/` files with their own source lists — `forkundera-server-registry`
   compiles `gitinfo.cpp`, the test binaries compile every `*_compute.cpp` — so a function added to a
   shared file can link fine in the engine and fail in a sibling target that never listed the unit
   defining it. Iterating with `cmake --build <dir> --target zdoom` will not notice, however many
   times you run it: the sibling simply never relinks.

   This is a distinct trap from the stale-pk3 one in step 6. That one ships the wrong artifact; this
   one never builds the artifact at all, so "it compiles" stays true and stays misleading. It has
   already reached CI once, as three red platforms on a branch verified green locally.

   Before calling a branch done, build the default target (all of them) at least once. The
   `*_build_run` scripts in step 6 do this for you and are the reason to use them; if you build by
   hand anyway, it is `cmake --build <dir> --config Release` with **no** `--target`. If you have only
   ever built one target since a shared file changed, you have not verified the build.
5. **Tests**: `cmake --build build-tests && ctest` all green; new computation units at 100%
   coverage (`bash tests/coverage.sh --auto`).
6. **Manual E2E by the user is the verification standard** (their eye has overruled screenshot
   reads repeatedly). **Rebuild + refresh with `mac_build_run.sh` (`--run`), or on Windows `fuactl build`
   (see `zandronum-rebuild`) — never hand-roll `cmake --build --target zdoom` + manual copies.** That target does NOT
   rebuild the pk3s (`add_pk3` depends on the zipdir *tool*, not on `wadsrc/` content), so a
   hand-rolled build ships a stale or missing `zandronum.pk3` and a silently-failed link as if they
   were fine — the exact trap that has burned whole sessions. `mac_build_run.sh` fails CLOSED: it stops
   on a bad build, repacks any pk3 missing or older than its `wadsrc/`, syncs into
   `build/ForkUnderA.app/Contents/MacOS/` and hash-verifies the staged binary + pk3 against the build
   tree. `fuactl build` builds `zdoom` and the three pk3 targets (resolving `cmake` out of the VS install,
   so no Developer PowerShell), refuses while an engine runs, and copies the exe, its `.pdb`, the pk3s and
   `catalogue/` into `dist-windows/`; it does not hash-check them. Neither stages runtime deps (dylibs / DLLs, IWADs) — those come from a one-time
   `mac_compile.sh` / `windows_build.ps1`. Then drive with the `zandronum-session` skill. E2E must inspect the *artifacts an action leaves behind*,
   not just the action itself: fire at a wall and then WALK UP to the decals; kill and look at the
   corpse; open a door and look at the track (the white-decal miss — the muzzle flash verified,
   the bullet marks it left didn't). And cover the views nobody defaults to: LOOK STRAIGHT UP at
   the sky (`warp -600 1800` on MAP01 + `+lookup` — the white-zenith miss), look down from
   ledges, check a mirror/portal when the flight touches stencils. `warp x y` teleports; use it
   instead of walking. For visual deltas, A/B against the previous flight: `git stash` +
   rebuild beats reasoning from memory (screenshots of both sides settle it in minutes).
7. Commit per verified step, plain messages, no attribution (user's global rules). Do not merge
   WIP branches; draft PRs are the CI vehicle.

## Checking against UZDoom itself

A port's behaviour is checked against a running UZDoom, not only its code: a scenario's pk3 runs in
both, and each side's log is judged. `fuactl uzdoom --file a.pk3 --map MAP01 --chain "wait 35;puke 1;wait 35;quit"`
runs a UZDoom build (`FUACTL_UZDOOM`, else `UZDoom-build/Release/uzdoom.exe` beside the repository) with
its window never activated, muted, on a fresh config, and prints where its log went; `src/uzdoom.mjs`
(`runUzdoom`, `uzdoomScreenshot`) does the same for a harness or a scenario (`node scenarios/acsparity.mjs --uzdoom`); `tools/fuactl/uzdoom/` holds the light,
model and OBJ harnesses and its README the results so far. Three traps it handles: UZDoom's `wait` only
delays the rest of its own string, so the chain is one string; `+logfile` takes a bare name and writes
`log-<name>.txt` in the working directory (a path prints "Could not start log"), so UZDoom runs in the
output folder; and UZDoom stops its game while its window isn't active, so every run sets
`+i_pauseinbackground 0`. Never puke a script that crashes UZDoom (acsparity's
script 2, DamageActor on a missing tid): its crash dialog lands on the user's screen.

## Hard prohibitions

- No script VM code outside `features/zscript`; the base game stays C++ (the `zscript` skill).
- No float-sim adoption; the sim stays fixed-point — conversions are draw-side and one-way.
- No post-2016 `thingdef/*` cherry-picks (upstream DECORATE is VM-backed after 2016-10).
- No second render pipeline coexisting with the first (the 15-seam lesson).
- No upstream P2P-lockstep netcode diffs (`d_net.cpp`/ticcmd transport) ported as-is — that mechanism
  was replaced by client/server; adapt per `netcode-adaptation` or skip.

## Ledger (staircase flights)

Staircase flights record their status in the repo-wide commit tracker (see Step 0.5), same as any
other port — mark each upstream sha `ported`/`adapted`/`skip` in `commit-tracker/coverage.tsv` in the
SAME commit that lands the code, with your zandrox sha in the note. `tools/commit-tracker-check.sh`
(CI) guards the file's format and that every ported/adapted row's provenance commit exists. Strategy
and the flight table live in `docs/renderer-staircase.md`.
