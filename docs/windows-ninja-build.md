# Fast Windows builds: Ninja and ccache

`fuactl build` can build with Ninja instead of Visual Studio's MSBuild. It is the same compiler and the same
output, `build-win/Release/forkundera.exe`, so scripts, scenarios and skills need no change.

Measured with 14 compilers at once on a 32-thread PC:

| `fuactl build` | Visual Studio | Ninja and ccache |
|---|---|---|
| one `.cpp` changed | 54 s | 8 s |
| nothing changed | – | 4 s |
| a new checkout, configured and built | 10 min | 2.5 min when another checkout has built the same sources |
| the first build on a PC, its cache empty | 10 min | 8 min |

## Switch

You need Visual Studio 2022, or only its Build Tools, with *Desktop development with C++*, *C++ CMake tools for
Windows* (it has Ninja) and the ATL component, which the Visual Studio build needs too.

1. Install ccache, once for each PC. It is optional, but it is what makes a second checkout fast:

   ```
   winget install Ccache.Ccache
   ```

2. Quit any engine that runs from `build-win`, then in your checkout:

   ```
   node tools/fuactl/src/cli.mjs build --ninja --no-stage
   ```

   Your old folder is renamed to `build-win-vs`, not deleted. The new `build-win` takes its options and library
   paths, and the DLLs and WADs beside its engine. If the new folder does not configure, the old one comes back.

3. From then on, plain `fuactl build` uses Ninja in that checkout. Delete `build-win-vs` when you no longer
   want it.

A **new worktree** needs no switch and no setup. The first `fuactl build` there checks out its submodules, copies the
main checkout's `dxsdk/`, and makes a Ninja folder with the settings of the main checkout's `build-win`.
`--from <checkout or build folder>` takes them from another one.

A **branch** from before this change cannot build a Ninja folder: its `fuactl` does not know how. Merge `main` into it
first.

A clone with no configured folder to copy from gets CMake's defaults, so CMake must be able to find the libraries
(vcpkg's `x64-windows-static`) by itself.

**To go back:** delete `build-win` and rename `build-win-vs` to `build-win`.

## Good to know

- **Measure performance on a full build.** A developer build leaves out Diligent's whole program optimization, and
  its incremental link keeps unused code. `fuactl build --set FUA_DILIGENT_LTCG=ON` turns both around, and the
  folder keeps it until you set it `OFF` ([diagnostics.md](diagnostics.md)).
- **Build through `fuactl build`,** and change CMake options with its `--set NAME=VALUE`. It sets up the compiler and
  ccache each time. A plain `cmake build-win` stops with an error. From an *x64 Native Tools* prompt, `cmake` and
  `ninja` work, but without fuactl's `CCACHE_*` settings checkouts do not share compiled files.
- **Checkouts share compiled files only when their settings match.** New worktrees all copy the main checkout, so theirs
  do. When you switch an older checkout, `--ninja --from <main checkout>` gives it the same settings.
- **Debugging a cached file** can open another checkout's copy of the source, because ccache gives back the object
  that checkout compiled. Set `FUACTL_CCACHE=0` and run `build --ninja` again for a folder you step through a lot.
- **Only Release** is in a Ninja folder. For a Debug build, use a Visual Studio folder (`build-win-vs`).
- **There is no solution file** in a Ninja folder. Visual Studio can open `src/zandronum` as a CMake folder, or
  keep `build-win-vs` for its solution.
- **The cache** holds 5 GB by default, and one whole build takes about 0.3 GB. With many worktrees, raise it:
  `ccache --max-size 20G`. `ccache --show-stats` shows how often it is hit.

| variable | does |
|---|---|
| `FUACTL_BUILD_THREADS` | compilers at once (half the CPUs by default) |
| `FUACTL_CCACHE` | path of `ccache.exe`, or `0` for none, read when the folder is configured |
| `FUACTL_CMAKE` | path of `cmake.exe` |
