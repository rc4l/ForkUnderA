# fileio

Reading a file whole into memory, which several features each did with their own loop.

- `computation/readfile_compute.h`, tested:
  - `ComputeReadWhole` reads an open file from where it stands to its end, in chunks, with an optional size cap.
  - `ComputeReadWholeFile` does the same for a path.
  - `ComputeFileText` gives a file's bytes, or none when it cannot be read.
- `computation/memseek_compute.h`, tested: `ComputeMemorySeek`, where a seek in a reader over memory lands, as GZDoom has it since 2018: the end is reachable and a seek outside the data fails. The clamp it replaces answered a seek to the end one byte short, and libxmp's loader spun forever on ZDCMP2's `Organic.it`.

## Users

- `addon-catalogue/zx_catalogue.cpp`: a catalogue entry, capped at 256 KB.
- `federated-server-registry/zx_serverregistrylist.cpp` and `server-browser/zx_customstore.cpp`: their stored lists.
- `frame/backendrenderer.cpp`: the save a later save picture goes into, and that picture's PNG.

## In-engine hooks

- `files.cpp`: `MemoryReader::Seek` and `MemoryArrayReader::Seek` call `ComputeMemorySeek`; `MemoryArrayReader::Read` returns 0 at the end.
