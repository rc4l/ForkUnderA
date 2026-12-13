# ID24 SBARDEF

ID24's (Legacy of Rust's) SBARDEF status bars, after the ID24 specification with Woof! as the reference where the spec leaves gaps.
UZDoom has none of it.

- **Reading** (`ComputeSbarDefRead`): JSON of type `statusbar` and version 1, the last SBARDEF lump. The spec's error conditions (null
  or empty `numberfonts` or `statusbars`, an empty `conditions` or `children` array, animation `frames` that are empty or no array) and
  a missing field refuse the lump, with the reason in red, and the game keeps its own bar. An element is its first member naming one
  of the spec's seven types; one naming only Woof's own types (`component`, `list`, `string`, ...) is left out, as Woof leaves out what
  it cannot read.
- **Which bar**: bar 0 with the status bar up (or the automap), 1 with the fullscreen HUD, 2 with none, the last when there are fewer
  (`ComputeSbarIndex`). The alternative HUD draws itself instead. The view leaves room for bar 0's height, as for SBARINFO's.
- **Where**: a status bar draws in its own 320-wide space at the bottom of the 320x200 screen, where the stock bar does (scaled with
  `st_scale`); a fullscreen one in the 4:3 320x200 screen. Alignment places an element's corner or middle at its position; a patch's own
  offset applies on an axis it is not centred on, as Woof draws (`ComputePatchPlace`).
- **Numbers** (`ComputeNumberLayout`): digits from `<stem>NUM0`-`9`, a minus from `<stem>MINUS` and a percent from `<stem>PRCNT`. A
  mono font steps each glyph by its 0 glyph's width or its widest glyph's; a proportional one by each glyph's own. `maxlength` clamps
  the value, the minus taking one digit's room, as Woof does.
- **Conditions and numbers** (`ComputeSbarConditions`, `ComputeSbarNumber`): weapons and ammo by their DeHackEd numbers
  (`DEH_WeaponForNumber`, `DEH_AmmoForNumber`), matching a mod's replacement of them, and ID24's fuel (`ID24Fuel`) as ID24's number
  0x90000000, which id24res.wad's bar asks for (`ComputeSbarAmmoIndex`), while Legacy of Rust's asks for cells (2), which its DEHACKED
  has `ID24Fuel` replace (features/mbf21); slots by the player's weapon slots; items by their
  ID24 pickup type (keys, the backpack, the armor class `ComputeArmorClass` reads from what the armor saves, the computer map, the
  powerups, god mode as invulnerability). The feature level is 7, as Woof's is. A condition number the spec does not have holds.
- **Face**: the mug shot of the stock bar, with its damage tint; the face background is `STFBANY` in the player's colour.
- **Animations** step every tic whether shown or not, as the spec asks, each frame for its seconds as tics (at least one).
- **Precedence**: SBARDEF draws Doom's bar unless an SBARINFO lump comes after it.
- **Not supported**: `tranmap`, `translation` and `fillflat` (the sides keep the game's border flat), which Legacy of Rust does not use.

`fua_sbardef` prints the bars and fonts read, whether the SBARDEF bar is up, the last frame's bar and facts, and every patch it drew
with its corner in the 320x200 screen. It is a dev-mode tool, left out of public builds. The `id24sbardef` scenario judges it, ours only.

## In-engine hooks

- `d_main.cpp`: `zx::id24sbardef::Load` after `SBarInfo::Load`.
- `g_shared/sbarinfo.cpp`: `CreateStatusBar` takes the SBARDEF bar first.
- `d_dehacked.cpp`, `d_dehacked.h`: `DEH_WeaponForNumber`, `DEH_AmmoForNumber`, and `ReadDehSuppBlock` shared with `DEH_SoundForNumber`.
- `CMakeLists.txt`: `sbardef.cpp` in the engine's list.
