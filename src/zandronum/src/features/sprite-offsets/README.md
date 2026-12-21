# sprite-offsets

SPROFS lumps, as UZDoom reads them (`FTextureManager::AdjustSpriteOffsets`, uzdoom@6d6196388e33): each line `NAME, x, y [, iwad | iwadforced]` gives a sprite picture new offsets for the world and the weapon layer. 2D draws (status bar, HUD icons, menus) and decals keep the picture's own offsets, as in UZDoom.

- No fourth field: only a picture from the SPROFS lump's own file moves.
- `iwad`: only an IWAD picture moves, and not when a later file replaces some of that sprite's frames.
- `iwadforced`: an IWAD picture moves even then.
- `r_spriteadjust` (default 2, archived): bit 2 turns the offsets on. FUA has only hardware renderers, so bit 1, UZDoom's software renderer, does nothing. A change places every material again.
- The core pk3 ships UZDoom's stock `filter/{doom.id,heretic,hexen,strife}/sprofs.txt`, which fix offsets in the id, Heretic, Hexen and Strife IWADs' sprites.

## Files

- `computation/sprofs_compute.*`: the scope keywords, the sprite key, which pictures an entry moves, and the offset `r_spriteadjust` picks.
- `spriteoffsets.cpp`: reads the lumps with FScanner and sets the texture's SPROFS offsets; defines `r_spriteadjust`.

## In-engine hooks

- `textures/texturemanager.cpp` `FTextureManager::Init`: calls `zx::spriteoffsets::Apply()` last.
- `textures/textures.h`, `textures/texture.cpp`: `FTexture::SpriteLeftOffset`, `SpriteTopOffset`, `bSpriteOffsets`, which `CopySize` copies too.
- `features/materials/computation/materiallayout_compute.*`: `MaterialSource::spriteLeftOffset/spriteTopOffset` place the sprite rectangle; `leftOffset/topOffset` stay the texture's.
- `features/materials/material.cpp`: `FMaterial::Relayout` and `RelayoutAll`, kept trim bounds.
- `wadsrc/static/filter/*/sprofs.txt`: the stock lumps.
