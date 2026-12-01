// [rc4l] A surface's colormap as both renderers light it (FColormap), the fixed colormap a view may be in, and the special colormap numbers; moved here from gl/renderer/gl_colormap.h, which includes it.

#ifndef ZX_RENDERSETTINGS_COLORMAP_H
#define ZX_RENDERSETTINGS_COLORMAP_H

#include "doomtype.h"
#include "v_palette.h"
#include "r_data/colormaps.h"

extern DWORD gl_fixedcolormap;


enum EColorManipulation
{

	CM_INVALID=-1,
	CM_DEFAULT=0,					// untranslated
	CM_FIRSTSPECIALCOLORMAP,		// first special fixed colormap

	CM_FOGLAYER = 0x10000000,	// Sprite shaped fog layer

	// These are not to be passed to the texture manager
	CM_LITE	= 0x20000000,		// special values to handle these items without excessive hacking
	CM_TORCH= 0x20000010,		// These are not real color manipulations
};

#define CM_MAXCOLORMAP int(CM_FIRSTSPECIALCOLORMAP + SpecialColormaps.Size())

  // for internal use
struct FColormap
{
	PalEntry		LightColor;		// a is saturation (0 full, 31=b/w, other=custom colormap)
	PalEntry		FadeColor;		// a is fadedensity>>1
	int				desaturation;
	int				blendfactor;
	int				fogDensity;		// [Doruk-Aksoy] the sector's own fog density as UZDoom's, 0 for the level's rules

	void Clear()
	{
		LightColor=0xffffff;
		FadeColor=0;
		desaturation = 0;
		blendfactor=0;
		fogDensity = 0;
	}

	void ClearColor()
	{
		LightColor.r=LightColor.g=LightColor.b=0xff;
		blendfactor=0;
		desaturation = 0;
	}


	FColormap & operator=(FDynamicColormap * from)
	{
		LightColor = from->Color;
		desaturation = from->Desaturate;
		FadeColor = from->Fade;
		blendfactor = from->Color.a;
		fogDensity = 0;
		return * this;
	}

	// [Doruk-Aksoy] A sector's colormap with its own fog density, from the sector or its render copy.
	template <class S> void FromSector(const S &sec)
	{
		*this = sec.ColorMap;
		fogDensity = sec.FogDensity;
	}

	void CopyLightColor(FDynamicColormap * from)
	{
		LightColor = from->Color;
		desaturation = from->Desaturate;
		blendfactor = from->Color.a;
	}

	void Decolorize()	// this for 'nocoloredspritelighting' and not the same as desaturation. The normal formula results in a value that's too dark.
	{
		int v = (LightColor.r + LightColor.g + LightColor.b) / 3;
		LightColor.r = LightColor.g = LightColor.b = (255 + v + v) / 3;
	}
};



#endif // ZX_RENDERSETTINGS_COLORMAP_H
