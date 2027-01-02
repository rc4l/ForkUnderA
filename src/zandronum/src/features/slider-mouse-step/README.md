# slider-mouse-step

MENUDEF `fua_MouseStep <number>`: what dragging the `Slider` just above it moves by, apart from the step its arrow keys
use. 0 drags freely, as every slider without the line does. `IfOption(fua)` is true in FUA alone, so a mod that puts the
line in such a block still loads in Zandronum and UZDoom, which skip blocks for a word they don't know.

- **Computation:** `computation/slidermousestep_compute` (`ComputeSliderMouseValue`, `ComputeSliderMouseValueInt`),
  tested in `slidermousestep_compute_test.cpp`.
- **Scenario:** `tools/fuactl/scenarios/slidermousestep.mjs`.

## Hooks

- `menu/menudef.cpp`: `ParseMouseStep`, called from the list, option and freeform menu bodies, and `fua` in `CheckSkipOptionBlock`.
- `menu/menu.h`: `FListMenuItem::SetMouseStep`, which only a slider takes, and `FSliderItem`'s own.
- `menu/optionmenuitems.h`, `menu/playermenu.cpp`, `features/freeform-menu/freeformmenu.cpp`: each slider's `MouseEvent`.

The sliders in `wadsrc/static/menudef.*` drag by half their keyboard step. Those without the line are the player's colours
and whole-number settings that already step by 1.
