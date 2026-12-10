# ZScript functionality tracker

One row per piece of UZDoom's ZScript at a pinned UZDoom commit, and how much of it FUA has. The commit tracker
records which UZDoom commits we have handled; this records which parts of the language and its library we have.

```sh
npx fuactl tracker zscript next             # the first pending row
npx fuactl tracker zscript show fn:Actor.A_Chase
npx fuactl tracker zscript list 'fn:Actor.*' --status pending
npx fuactl tracker zscript mark 'fn:VisualThinker.*' lacking --note "FUA has no VisualThinker"
npx fuactl tracker zscript pull             # move to UZDoom's newest commit and report what changed
npx fuactl tracker zscript check            # what CI runs
npx fuactl tracker zscript registry         # the statuses FUA's code decides, against the rows; --apply writes them
npx fuactl tracker zscript left --by area   # the rows left to bind, counted by class, area or kind
```

The viewer is `index.html` here, a ZScript view beside the commit tracker's ledgers on its site.

## Files

| file            | what it is                                                                     |
|-----------------|--------------------------------------------------------------------------------|
| `zscript.tsv`   | the tracker, one row per piece; generated columns plus the three you curate    |
| `progress.json` | counts per status, kind and area, and how many verdicts went stale; CI holds it to the rows |
| `config.json`   | the UZDoom commit the rows describe                                            |
| `netfields.tsv` | the networking schema's engine half: how each engine field a script can write reaches clients today |
| `surface.py`    | the extraction: reading the compiler's symbol dump and scanning C++, tested by `tools/zscript_tracker_test.py` |
| `zstracker.py`  | the commands; `commit-tracker/tracker.py zscript ...` and `fuactl tracker zscript ...` run it |

## Rows

Ids are `kind:Owner.Name`, with the case UZDoom declares:

| kind     | read from                                                                        |
|----------|----------------------------------------------------------------------------------|
| `class` `struct` `mixin` `enum` `const` `field` `fn` `prop` `flag` | the ported compiler's symbol dump of the `.zs` files `wadsrc/static/zscript.txt` includes |
| `flag` `prop` | also the actor flag and property tables in UZDoom's C++ (`thingdef_data.cpp`, `thingdef_properties.cpp`) |
| `hook`   | each place UZDoom's C++ calls into script: `IFVIRTUAL*`, `IFOVERRIDENVIRTUALPTRNAME`, `IFVM` and `FindFunction` |
| `kw`     | each keyword the scanner gates on the declared version (`sc_man_scanner.re`)     |

Columns: `id area scope version deprecated flags sig file native fua hash status seen note`.

- `scope` and `version` are what the compiler applies, the class's when the member names none.
- `file` is the declaration in UZDoom; `native` is the C++ that implements a native function or field, or every site
  of a hook.
- `fua` says where FUA already has the piece under the same name: a DECORATE `action`, a DECORATE `var`, a C++
  `member` of the same struct, a `class` or `struct`, a `decorate` actor, a `flag`, a `prop`, a DECORATE `const`, or
  for an enum how many of its values (`consts 3/5`). It is a hint for whoever binds the piece, not a verdict.
- `hash` covers the declaration's syntax tree and its body, blind to spacing, comments and letter case; a class's or
  struct's covers its head, and a hook's the C++ functions that call it, not their lines.
- `status`, `seen` and `note` are curated, and survive every regen and pull.

## Statuses

| status          | meaning                                                         |
|-----------------|-----------------------------------------------------------------|
| `pending`       | not judged yet                                                  |
| `bound`         | FUA has it: a typed binding, a hook FUA's C++ calls, a keyword FUA's compiler takes |
| `script`        | UZDoom's own script body runs on FUA's VM unchanged             |
| `stub-cosmetic` | declared, warns and is skipped; skipping it loses only visuals  |
| `stub-gameplay` | declared, warns and is skipped; skipping it can change play     |
| `refused`       | never bound, by NetsafeZScript                                  |
| `lacking`       | the engine feature does not exist in FUA                        |

`seen` is the `hash` a verdict was given against (`/` while pending). When UZDoom changes a piece after its
verdict, `hash` moves and `seen` does not, so the row is stale: `next --stale` and `list --stale` find it, and `mark`
judges it again. A stale verdict is reported, never failed, so a pull cannot break CI.

## Engine fields on the network

An engine field a script can write is a native, writable `field` of `Actor`, `PlayerInfo`, `Sector`, `LevelLocals`,
`Line`, `Side` or the globals (`_`). `netfields.tsv` gives each one, curated by hand from FUA's code, a carrier and an
audience; `show` prints them.

| carrier     | what sends a change today                                               |
|-------------|-------------------------------------------------------------------------|
| `snapshot`  | the per-tic actor snapshots (`features/net-snapshot`)                   |
| `changeset` | the sector, line and side change set (`features/net-replication`)      |
| `send`      | an existing `SERVERCOMMANDS_*` call made where the engine changes it    |
| `none`      | nothing: it stays on the server, or each machine computes its own       |

The audience is who receives it: `server` (no client, and only for `none`), `owner` (the owning player and whoever
watches through their eyes), `team` or `all`. A pull that adds an engine field fails the check until it has a row.

## Keeping it current

`pull` fetches UZDoom, extracts the newest commit, moves `config.json`'s pin, and lists the pieces added, removed
and changed, with the UZDoom commits that touched the file of each stale or removed verdict. `show` lists a row's
file's last commits with their status in the commit tracker, so a change seen here can be ported there.

`regen` extracts the pin again, after a change to the extraction or to FUA's tree, since the `fua` hints read our
checkout. Both need the UZDoom clone the commit tracker uses (`../UZDoom`, or `$UZDOOM`), and the headless test
binary that holds the ported compiler (`zandrox_tests_zscript`, from a build of `tests/` into `build-tests`, or
`$ZS_SYMBOLS_EXE`): its `SymbolDump` test parses the revision's script library and writes one line per declaration,
and the tracker reads each signature and the spelling of each name from the file at the line the dump gives.

## Statuses from the code

`registry` reads what FUA's code decides about each piece its script library declares, and fails where a row says
otherwise; `registry --apply` gives those rows the code's status.

- A native function or field of FUA's library takes the status the binding registry's rules give it
  (`features/zscript/computation/nativestatus_compute.cpp`): `refused` where NetsafeZScript refuses it, else `bound`
  where FUA's C++ binds it, else a stub, cosmetic in ui scope or by rule.
- It is bound where the headless test binary's export tables hold it, or where a file of FUA's C++ that binds script
  defines it: a file of `features/zscript`, or one that includes `features/zscript/vm/vm.h`.
- A native field of an engine class the headless binary stands in for, such as `Actor`, is `bound` where FUA's C++
  exports it.
- A native function of `Actor` or a class below it that FUA's C++ does not export is `bound` where FUA's DECORATE has an
  action of its name whose parameters its arguments fit (`ComputeDecorateCallPlan`), as the engine binds it.
- An actor flag or property FUA's DECORATE has (its `fua` hint is `flag` or `prop`) is `bound`, since a script class's
  defaults and `b` fields reach it through DECORATE's own tables.
- A member of `StateProvider`, which FUA's library declares on `Inventory` where FUA's DECORATE has it, takes the
  status of its `Inventory` namesake (`OWNER_HOMES`).
- A script function of FUA's library whose hash is UZDoom's is `script`.
- A function or field the code decides nothing about can be `pending`, `refused` or `lacking`, never `bound`,
  `script` or a stub.

The binary's `Registry.WritesTheLibrarysNatives` test compiles FUA's library and writes each native with the status
the rules give it bound and unbound; `SymbolDump` dumps the library for the script hashes.

## What CI checks

`tools/commit-tracker-check.sh` runs `zscript check`: every row has the columns, a known kind and status, a 10-hex
hash; a pending row's `seen` is `/` and a verdict's is a hash; the header's pin is `config.json`'s;
`progress.json` matches the rows; and every engine field has exactly one row in `netfields.tsv`, with a known carrier
and audience. After the tests build the headless binary, CI runs `zscript registry`.
