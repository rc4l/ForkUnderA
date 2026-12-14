# Vendored ZMusic

- **Source:** UZDoom's `libraries/ZMusic` at
  [UZDoom/UZDoom@e80264406d2f6d6f4995a387dd2e39aabaa350d2](https://github.com/UZDoom/UZDoom/tree/e80264406d2f6d6f4995a387dd2e39aabaa350d2/libraries/ZMusic)
  (trunk, 2026-12-12), git tree `02e57495d74e169971c7cc8535e8ea49bc5445fe`. ZMusic 1.3.0 with FluidSynth 2.5.7.
- **License:** GPLv3 as a whole; parts are BSD, LGPLv2.1 and LGPLv3 (`licenses/legal.txt`). Listed in the
  repository root's `THIRD-PARTY-NOTICES.txt`.

Every file here except this one is byte for byte the tree above. To check:

```bash
git -C <UZDoom checkout> archive e80264406d2f6d6f4995a387dd2e39aabaa350d2 libraries/ZMusic | tar -x -C /tmp/zm --strip-components=2
diff -r --exclude=VENDORED.md /tmp/zm deps/zmusic
```

The engine adds it in `src/zandronum/CMakeLists.txt` as static libraries, with libsndfile and mpg123
linked rather than loaded at run time, so streamed songs use the same static libraries the engine's sound
code does.

## To upgrade

Replace everything but this file with the new UZDoom commit's `libraries/ZMusic`, then update the
commit, tree, versions and date above and the entry in `THIRD-PARTY-NOTICES.txt`.
