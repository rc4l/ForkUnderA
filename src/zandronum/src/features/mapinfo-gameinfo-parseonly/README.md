# mapinfo-gameinfo-parseonly

GAMEINFO keys ZandroX recognises but leaves inert (menu, statscreen and renderer values our C++ menu
and renderer don't consume). Each is logged once as "parsed but not yet wired (uzdoom@<sha>)", or
"not supported" for the ZScript class keys; unknown keys stay silently ignored as before.

Authoritative tracker: `ZXUnhandledGameInfoKeys[]` in `src/zandronum/src/gi.cpp`. `cheatKey`,
`easyKey`, `normforwardmove` and `normsidemove` are wired (`features/gameinfo-movespeed` for the
speeds).

**Parse-only**

| key | uzdoom | why |
|---|---|---|
| usepausestring | c98042ed0 | |
| menuslidercolor | a1cc548af* | |
| menusliderbackcolor | a2b8ad79e | |
| statscreen_authorfont | 3e9921696 | |
| statscreen_contentfont | 2fd170b06 | |
| bloodsplatdecaldistance | 47f6f4cb1 | |
| bluramount | a1cc548af* | |
| forcenogfxsubstitution | ba13a540e | |
| forcetextinmenus | 2874a36fb | |
| nomergepickupmsg | 7d5df1dd7 | our pickup messages never merge, so it is a correct no-op |
| fullscreenautoaspect | db5efddf1 | `DTA_Fullscreen` is a fixed stretch here |
| BasicArmorClass | 0d43272c8 | the armor-add sites name `ABasicArmor` directly |

**Not supported** (ZScript classes): statusbarclass, althudclass,
MessageBoxClass, HelpMenuClass, MenuDelegateClass, defaultconversationmenuclass, statscreen_single,
statscreen_coop, statscreen_dm. eventhandlers and addeventhandlers start script event handlers (features/zscript).

\* `a1cc548af` is the 2019 gamedata-reorg commit (the literal's earliest touch in the current path);
the true introduction predates it.
