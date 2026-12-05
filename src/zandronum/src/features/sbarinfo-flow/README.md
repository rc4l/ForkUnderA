# sbarinfo-flow

UZDoom's SBARINFO tests `IfCVarInt [not] cvar, value [, equal]`, `IfWaterLevel [not] level` and `IfInvulnerable [not]`,
on UZDoom's negatable flow-control base.
- **Provenance:** uzdoom@2ed4208a1b, uzdoom@1f2c8181bb, uzdoom@42edd7db22 · **Class:** PORTABLE
- **Computation:** `computation/sbarinfoflow_compute` (`ComputeCVarIntTruth`, `ComputeWaterLevelTruth`,
  `ComputeInvulnerableTruth`, `ComputeNegatedTruth`), tested in `sbarinfoflow_compute_test.cpp`.

## Hooks

- `g_shared/sbarinfo.cpp`: the compute header and `c_cvars.h`.
- `g_shared/sbarinfo_commands.cpp`: `SBarInfoNegatableFlowControl`, the three commands, their names, enum entries and
  factory cases.

A status bar draws on each machine from its own player, so nothing goes over the wire; `IfCVarInt` reads the CVar on the
machine drawing it.
