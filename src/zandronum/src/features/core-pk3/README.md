# core-pk3

The engine's own data pk3 is named for the build that produced it: `fua_core_<version>.pk3`.

## Why

A fixed `zandronum.pk3` loads happily when it is stale, and the engine then misbehaves somewhere far
from the cause. That failure mode has cost whole sessions here, which is why `mac_build_run.sh` and
`windows_build_run.ps1` exist at all: to hash-verify pk3s against the build tree because the engine
could not be relied on to notice.

Keyed to the build, a mismatched pair is simply not found, and the engine says so on line one. The
point of this feature is turning a silent wrong-data bug into a loud startup error.

The second thing it buys: a player can keep every core they have ever downloaded in one folder and
the right one still loads, because the engine asks for an exact filename rather than globbing.

## The single source

`src/zandronum/CMakeLists.txt` computes `FUA_CORE_PK3_NAME` once, from `FUA_VERSION`, and uses it
for both the file `zipdir` writes and the `-DFUA_CORE_PK3_NAME=` the engine compiles against. They
cannot drift apart within a build tree, which is what a glob would have allowed.

`FUA_VERSION` is the `v*` tag on the commit being built, or else the newest stable `v*` tag before it
(`git describe --tags --abbrev=0 --match "v[0-9]*" --exclude "v*.*.*.*"`), or `-DFUA_VERSION=` for a
build with no git. During a release build the tag does not exist yet, so `_build.yml` tags HEAD
with the version `release.yml` minted before compiling. An experimental release is tagged the same
way, so `v0.3.2.CROSSPLAY.0` builds `fua_core_v0.3.2.CROSSPLAY.0.pk3`. A later commit skips that
tag, so it builds `fua_core_v0.3.2.pk3` until the next stable release.

## In-place engine edits

| file | what |
|---|---|
| `src/zandronum/CMakeLists.txt` | computes `FUA_CORE_PK3_NAME`, pins the `pk3` target name, injects the define |
| `src/zandronum/wadsrc/CMakeLists.txt` | `add_pk3` takes the computed name |
| `src/zandronum/src/version.h` | `BASEWAD` is `FUA_CORE_PK3_NAME`, with a `fua_core_dev.pk3` fallback for builds that bypass our CMake |
| `src/zandronum/src/d_main.cpp` | `d_FuaDescribeFoundCores` scans beside the exe; the fatal error names what it found |

## What is here

`computation/corepk3_compute` owns the two decisions:

- `IsCorePk3Name` — is this filename one of ours. Case-insensitive, because Windows filesystems are.
  Used to filter the scan, and intended for the guard against a SECOND core arriving through `-file`,
  which would put two sets of engine lumps in play and leave `dup_const`'s first-definition-wins rule
  silently picking a winner.
- `DescribeFoundCores` — what to print under `Cannot find <expected>`. Never lists the expected one,
  which would contradict the line above it, and says something rather than nothing when there are no
  others, because "none at all" and "the wrong one" have different fixes.

The directory scan stays in `d_main.cpp`: it is I/O, not a decision.

## Not done yet

- The `-file` guard described above is not wired in; only the predicate it needs exists.
- Stale `fua_core_*.pk3` accumulate in build and dist directories. Packaging should delete the ones
  that are not this build's.
- `skulltag_actors.pk3` and `brightmaps.pk3` keep fixed names. Whether they should be keyed too is
  an open question; mixed conventions in one folder are worse than either answer applied uniformly.
