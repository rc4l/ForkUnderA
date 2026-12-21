// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] MAPINFO's gl_renderer options against the player's settings, as GL resolved them at level start and on gl_resetmap.

#ifndef ZX_MAPOPTIONS_COMPUTE_H
#define ZX_MAPOPTIONS_COMPUTE_H

namespace zx { namespace rendersettings {

// [rc4l] Whether a map's MAPINFO light mode is one the renderers draw (0 to 4, or 8).
bool ComputeLightmodeValid(int mapLightmode);

// [Doruk-Aksoy] r_lightmode as it may be set: above 4 is 8, the software lighting kept clear of the bit mask, and below 0 is 0.
int ComputeLightmodeSetting(int value);

// [Doruk-Aksoy] The light mode a change of r_lightmode takes at once: the setting, or while the server forces the video defaults the map's valid MAPINFO choice, else r_lightmode's default.
int ComputeLiveLightmode(int setting, bool forced, int mapLightmode, int defaultSetting);

// [rc4l] A map's MAPINFO options, -1 where it leaves the setting to the player.
struct MapRenderOptions
{
	int lightmode;
	int brightfog;
	int nocoloredspritelighting;
	int notexturefill;
};

// [rc4l] The player's settings for them, the light mode's default, and whether the server forces the video defaults.
struct PlayerRenderSettings
{
	int lightmode;
	int lightmodeDefault;
	bool brightfog;
	bool nocoloredspritelighting;
	bool notexturefill;
	bool forced;
};

struct ResolvedRenderSettings
{
	int lightmode;
	bool brightfog;
	bool nocoloredspritelighting;
	bool notexturefill;
};

// [rc4l] What the level draws with: the map's choice where it makes one, else the player's (the light mode's default while forced).
ResolvedRenderSettings ComputeMapRenderSettings(const MapRenderOptions &map, const PlayerRenderSettings &player);

// [rc4l] The SetGlobalFogParameter special: type 0 sets the fog density and 1 the outside fog's, both halved, and 2 the sky's fog; false for any other type.
bool ComputeGlobalFogParameter(int type, int value, int &fogDensity, int &outsideFogDensity, int &skyFog);

}} // namespace zx::rendersettings

#endif // ZX_MAPOPTIONS_COMPUTE_H
