# config-merge

A server and its client run from one folder share one ini. Each run reads it when it starts and used to
write all of it back when it quit, so whichever closed last put back everything it had read: closing a
hosted server after its client undid the volumes and keys the client had just saved.

A game config save now reads the ini on disk again and writes what this run changed since it read
it (or last wrote it) over what is there, keeping every other value another run saved meanwhile.

- `computation/configmerge_compute.{h,cpp}`: `ComputeConfigMerge (base, ours, theirs)`, the three-way
  merge, by section and by key, names ignoring case as the config finds them.
  - A section this run never changed is taken from disk, or stays gone if the disk lost it.
  - In a changed section each key this run set or removed applies over the disk's section, which keeps
    its own other keys and order. Keys this run added go after them.
  - A section with a repeated key (the IWAD search paths, the WAD folders) has no key to merge by, so a
    change to it takes this run's whole list.
  - A section this run deleted goes, unless the other run changed it since.
- `computation/configmerge_compute_test.cpp`: its tests; `configfile_nettest.cpp` runs the real
  `FConfigFile` as two runs sharing a file.

## In-engine hooks

- `configfile.{h,cpp}`: `EnableMergeOnWrite`; `LoadConfigFile` keeps what it read as the merge base;
  `WriteConfigFileTo` merges when writing a merging config to the path it was read from, writes through
  `WriteText`, and keeps what it wrote as the next base. A copy (`writeini <name>`) and every other
  config file are written whole, as before.
- `gameconfigfile.{h,cpp}`: the game config enables the merge. `ArchiveGameData` writes the key sections
  only once `DoKeySetup` has read them (`bKeySetup`), so a run that ends before its keys load clears no
  key in the file.
- `CMakeLists.txt` and `tests/CMakeLists.txt`: `configmerge_compute.cpp` in the engine and in
  `zandrox_tests_net`, beside `configfile.cpp`.
