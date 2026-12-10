# zip-duplicates

`FZipFile::Open` names every lump a pk3 lists twice in one directory (`DuplicateLumps`, Zandronum's [AK] check). It
used to compare each name with every earlier name in the same directory, which is quadratic in the folder's size:
Lexicon's 10292-file `Textures` folder took 1.1 s of each launch. A hash set of the directory's names now finds the
same duplicates in linear time.

- **Computation:** `computation/zipduplicates_compute` (`ComputeRepeatInRun`), tested in `zipduplicates_compute_test.cpp`.

## Hooks

- `resourcefiles/file_zip.cpp`: `FZipFile::Open`, one `DirectoryRun` for the central directory.
