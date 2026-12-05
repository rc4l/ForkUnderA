# listmenu-size

MENUDEF `ListMenu` `Size width, height` / `Size clean` / `Size optclean`: the canvas a list menu's items draw on, and the
pointer mapped onto it, as UZDoom's `ListMenuDescriptor.DisplayWidth` and `ListMenu.MouseEvent` do with `m_cleanscale` off.
Also `StaticText`'s optional colour after the text.
- **Provenance:** uzdoom@acd71f7019, uzdoom@f1b0f32786, uzdoom@497c474fee, uzdoom@a669d3718f · **Class:** PORTABLE
- **Computation:** `computation/listmenusize_compute` (`ComputeListMenuCanvas`, `ComputeListMenuSizeWord`,
  `ComputeListMenuPointer`), tested in `listmenusize_compute_test.cpp`.

## Hooks

- `menu/menu.h`: `FListMenuDescriptor::mVirtWidth` / `mVirtHeight`, cleared by `Reset`.
- `menu/menudef.cpp`: `Size` in a list menu body, the size copied from `DefaultListMenu`, and `StaticText`'s colour.
- `menu/listmenu.cpp`: `ListMenuText` / `ListMenuTexture`, which `StaticPatch`, `StaticText`, `TextItem`, `PatchItem` and
  the selector draw with; `DListMenu::Drawer` sets the canvas and `DListMenu::MouseEvent` maps the pointer onto it.

The player-setup items draw on the clean page whatever the size, as UZDoom keeps sized drawing to the compatible items.
