# zscript

UZDoom's ZScript language on FUA: a mod's ZSCRIPT lumps compile against FUA's script library and run on FUA's own
interpreter, beside the fixed64 engine. The base game stays C++; script costs only what a mod adds. The rules every
part keeps are in the `zscript` skill (`.claude/skills/zscript/SKILL.md`), and the plan's phases in the ZScript
build-up plan.

## Layout

| folder    | what it holds                                                                 |
|-----------|-------------------------------------------------------------------------------|
| `trials/` | the trial mods, one folder each, packed as a pk3 by the runner                |
| `bench/`  | the interpreter's benchmark mod                                               |

## Trials

A trial is a real ZScript mod built to prove one thing, so UZDoom runs it too and its result there is the
reference. Each folder holds the mod's files and a `trial.json`:

```json
{ "what": "what the trial proves, in a sentence", "checks": ["each check that must pass"], "map": "MAP01", "settleTics": 70 }
```

The trial's script prints `zstrial <check> pass` or `zstrial <check> fail` for each check, and `zstrial done` when it
has finished. A check that fails, an expected check that logs nothing, or a trial with checks that never logs its end
fails the run; on UZDoom so does any script error.

```sh
node tools/fuactl/scenarios/zscripttrial.mjs trial_empty            # on ours (the staged binary, or FUACTL_ENGINE)
node tools/fuactl/scenarios/zscripttrial.mjs trial_empty --uzdoom   # on a UZDoom build (FUACTL_UZDOOM)
```

Trials that play the game run locally, never in CI.

| trial         | proves                                                      | phase |
|---------------|-------------------------------------------------------------|-------|
| `trial_empty` | a ZSCRIPT lump with only its version line loads             | 0     |
| `trial_lang`  | the language core gives UZDoom's results                    | 1     |

## Benchmarks

`bench/` times loops, maths, fields, calls, virtual calls, strings, arrays and maps in script and prints
`zsbench <name> <ms>`. The scenario takes the median of its runs and gates it against a baseline saved in
`~/.forkundera/baselines`; on UZDoom it runs the interpreter (`vm_jit 0`), and `--jit` adds the JIT's readings.

```sh
node tools/fuactl/scenarios/zscriptbench.mjs                  # on ours
node tools/fuactl/scenarios/zscriptbench.mjs --uzdoom --jit   # on a UZDoom build
```

## Engine hooks

None yet.
