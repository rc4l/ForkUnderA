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

Trials that play the game run locally, never in CI. `trial_lang` also runs headless in the `zandrox_tests_zscript`
unit tests, which compile FUA's script library and the trial with no engine.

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

A crash leaves its input in `ZS_FUZZ_LAST`; its fix comes with a test in `headless/parse_zstest.cpp`.

## Dev tools

`fua_zs_eval <statements>` (dev mode) compiles a line as the body of a static function against FUA's script
library, which it compiles on first use, and runs it; quote a line holding semicolons.

```
fua_zs_eval Console.Printf("%d", 6 * 7)
fua_zs_eval "int a = 2; for (int i = 0; i < 5; i++) a *= 2; Console.Printf(\"%d\", a)"
```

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
