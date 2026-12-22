Keep src/ at 100% test coverage for all new c++ code (statements, branches, functions, lines) added. No copping-out. If we are touching code that didn't have tests before, then make new tests. Use crashes as opportunities to write rigid tests; ie write failing tests to prove the crash and then write code to fix the crash and naturally the test should pass.

Extract as much logic as humanly possible into pure, dependency-free computation helpers so it can be unit-tested without linking the engine — leave only thin glue (engine globals, AL/decoder/OS calls) around them. Every such extracted helper MUST be named with a `Compute` prefix (e.g. `ComputeGravityOffset`, `ComputeMidiDeviceDefault`, `ComputeFloatToBytes`) so testable computations are recognizable at a glance and get colocated `*_test.cpp` coverage. When a computation must sit on top of a C API (e.g. OpenAL `al*`/`alc*`), mock that one interface with GoogleMock rather than pulling in the engine.

Don't write anti-patterns. Prefer generic, reusable helpers over hand-maintained boilerplate that grows per case. If you catch yourself copy-pasting a function for each new command/parser/tool, factor out the shared part instead.

When a feature is mostly new files, group its source, headers, and tests together in a subfolder under `features/` (package-by-feature) inside `src/zandronum/src/`, and list its in-engine hooks in that feature's README. Feature `.cpp` files that use `IMPLEMENT_CLASS` MUST be added to the `add_executable( zdoom … )` list before `zzautozend.cpp` (not appended via a trailing `target_sources`), or their class registration lands outside the linker's `creg` section and the class silently never registers — see `src/zandronum/src/features/README.md`.

Comments should be one sentence maximum with each comment being prefixed with the github account name. For example 'rc4l' becomes '// [rc4l]'

When using Zandronum MCP, prefer windowed mode as opposed to fullscreen so we can work on other things in parallel.

Keep pull request descriptions concise and minimal. Don't write an essay.

Don't modify the base README file without explicit permission.

Don't add CI steps that play the game. Tests that launch the engine or the browser page, such as `fuactl scenarios` on their template maps and `tools/web/check.mjs`, live in the repo and run locally.

A change that renders (textures, render optimizations, dynamic lights, sprites, models, shaders, the backends) must pass its scenarios on every renderer: Vulkan, OpenGL, D3D11 and D3D12 (`fuactl scenarios` runs Vulkan and OpenGL; add `--d3d11` and `--d3d12` runs). A gameplay change runs on one renderer (`--no-opengl`) once a search of the renderer code finds nothing reading the fields or code it changed; name the scope chosen when reporting results.

Never put a Claude session link (`claude.ai/code/session_...`, a `Claude-Session:` trailer) in a pull request, a commit message or anything else pushed; session links are private.

Every test or debug cvar and console command is a dev-mode tool: flag it `CVAR_FUA_DEV_MODE` or declare it `DEV_MODE_CCMD`, never a check of its own. Outside netcode and menu-reached tools, also flag it `CVAR_FUA_DIAG_ONLY` or declare it `DIAG_ONLY_CCMD` instead, so public builds leave it out. `src/zandronum/src/features/dev-mode/README.md` says which tools are.

Public builds carry no diagnostics: `FUA_DIAGNOSTICS` is off by default and compiles out telemetry, seams and allocation tracking (`docs/diagnostics.md`). Test and measurement builds turn it on (`ZX_DIAGNOSTICS=1` for the compile scripts, or `-DFUA_DIAGNOSTICS=ON`; the bridge turns it on too). When a release build for public use is made, build it with the flag off.

ACS actor handles are negative: every function that returns one gives an actor reference, at or below `FUA_REF_MAX` (-2^30), usable wherever a TID goes. A script, docs example or scenario judge must never test a handle with `> 0` or `>= 1` to mean a valid one; test `!= 0` (or `fua_HandleValid`). Never test `< 0` to tell a reference from a TID, since negative TIDs above `FUA_REF_MAX` are ordinary TIDs: scripts use `fua_IsRef` and judges `isRef` (`tools/fuactl/scenarios/acshandles.mjs`). No actor is ever given a TID at or below `FUA_REF_MAX` (`src/zandronum/src/features/actor-refs/README.md`).
