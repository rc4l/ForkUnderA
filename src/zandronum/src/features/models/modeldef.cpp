/*
** modeldef.cpp (from gl_models.cpp)
**
** General model handling code
**
**---------------------------------------------------------------------------
** Copyright 2005 Christoph Oelckers
** All rights reserved.
**
** Redistribution and use in source and binary forms, with or without
** modification, are permitted provided that the following conditions
** are met:
**
** 1. Redistributions of source code must retain the above copyright
**    notice, this list of conditions and the following disclaimer.
** 2. Redistributions in binary form must reproduce the above copyright
**    notice, this list of conditions and the following disclaimer in the
**    documentation and/or other materials provided with the distribution.
** 3. The name of the author may not be used to endorse or promote products
**    derived from this software without specific prior written permission.
** 4. When not used as part of GZDoom or a GZDoom derivative, this code will be
**    covered by the terms of the GNU Lesser General Public License as published
**    by the Free Software Foundation; either version 2.1 of the License, or (at
**    your option) any later version.
**
** THIS SOFTWARE IS PROVIDED BY THE AUTHOR ``AS IS'' AND ANY EXPRESS OR
** IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
** OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
** IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR ANY DIRECT, INDIRECT,
** INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT
** NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
** DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
** THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
** (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
** THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
**---------------------------------------------------------------------------
**
*/

#include "w_wad.h"
#include "cmdlib.h"
#include "sc_man.h"
#include "m_crc32.h"
#include "c_console.h"
#include "g_game.h"
#include "doomstat.h"
#include "g_level.h"
#include "r_state.h"
#include "d_player.h"
#include "textures/textures.h"
#include "features/models/models.h"
#include "features/net-session/netrole.h"   // [Doruk-Aksoy] IsServer, which draws no model
#include "r_data/sprites.h"                 // [Doruk-Aksoy] the sprite frames VOXELDEF's voxels are on
#include "features/models/computation/fuamodel_compute.h"   // [Doruk-Aksoy] FUAMODEL
#include "v_text.h"                         // [Doruk-Aksoy] TEXTCOLOR_ORANGE for FUAMODEL's warnings

#include <cstddef>
#include <cstring>
#include <string>
#include <unordered_map>

// [rc4l] MODELDEF's switches, which the frame lookup and the frame blend read in either renderer.
CVAR(Bool, r_interpolate_model_frames, true, CVAR_ARCHIVE)
CVAR(Bool, r_use_models, true, CVAR_ARCHIVE)

extern TDeletingArray<FVoxel *> Voxels;
extern TDeletingArray<FVoxelDef *> VoxelDefs;


class DeletingModelArray : public TArray<FModel *>
{
public:

#if 1
	~DeletingModelArray()
	{
		for(unsigned i=0;i<Size();i++)
		{
			delete (*this)[i];
		}

	}
#endif
};

DeletingModelArray Models;


int ModelCount() { return (int)Models.Size(); }
static unsigned g_modelsGeneration = 0;
unsigned ModelsGeneration() { return g_modelsGeneration; }
FModel *ModelAt(int index) { return Models[index]; }

//===========================================================================
//
// FModel::~FModel
//
//===========================================================================

FModel::~FModel()
{
}




static TArray<FSpriteModelFrame> SpriteModelFrames;
static int * SpriteModelHash;
//TArray<FStateModelFrame> StateModelFrames;

static void DeleteModelHash()
{
	if (SpriteModelHash != NULL) delete [] SpriteModelHash;
	SpriteModelHash = NULL;
}

// [Doruk-Aksoy] Every sprite's model reach, built once the models are loaded; empty on a dedicated server, which draws nothing.
static TArray<zx::modelreach::ModelReach> SpriteReach;

const zx::modelreach::ModelReach &SpriteModelReach(int sprite)
{
	static const zx::modelreach::ModelReach none = {};
	return sprite >= 0 && (unsigned)sprite < SpriteReach.Size() ? SpriteReach[sprite] : none;
}

// [Doruk-Aksoy] How a MODELDEF frame places its models, in ModelPoseFor's (x, up, y).
static zx::modelreach::FramePlacement PlacementOf(const FSpriteModelFrame &smf)
{
	zx::modelreach::FramePlacement p = {};
	p.scale[0] = smf.xscale; p.scale[1] = smf.zscale; p.scale[2] = smf.yscale;
	p.offset[0] = smf.xoffset; p.offset[1] = smf.zoffset; p.offset[2] = smf.yoffset;
	p.stretch = smf.models[0] != NULL ? smf.models[0]->getAspectFactor() : 1.f;
	p.rotating = (smf.flags & MDL_ROTATING) != 0;
	p.spinCenter[0] = smf.rotationCenterX; p.spinCenter[1] = smf.rotationCenterY; p.spinCenter[2] = smf.rotationCenterZ;
	p.spinAxis[0] = smf.xrotate; p.spinAxis[1] = smf.yrotate; p.spinAxis[2] = smf.zrotate;
	p.tilts = (smf.flags & (MDL_PITCHFROMMOMENTUM | MDL_INHERITACTORPITCH | MDL_USEACTORPITCH | MDL_INHERITACTORROLL | MDL_ALIGNPITCH | MDL_ROLLAGAINSTANGLE)) != 0 ||
		smf.pitchoffset != 0 || smf.rolloffset != 0;
	return p;
}

// [Doruk-Aksoy] How far a model's vertices reach, every frame of it; built only to be measured, it is let go again, so a model no level draws holds no vertices and its first draw builds it once more.
static zx::modelreach::VertexReach ReachOfModel(FModel *model, std::unordered_map<FModel *, zx::modelreach::VertexReach> &known)
{
	const std::unordered_map<FModel *, zx::modelreach::VertexReach>::const_iterator found = known.find(model);
	if (found != known.end()) return found->second;
	const bool built = model->mGeometry.built;
	model->BuildGeometry();
	const FModelGeometry &g = model->mGeometry;
	const zx::modelreach::VertexReach r = zx::modelreach::ComputeVertexReach(g.verts.Size() ? &g.verts[0].x : NULL, (int)g.verts.Size(),
		int(sizeof(FModelVertex) / sizeof(float)));
	if (!built) model->mGeometry = FModelGeometry();
	known[model] = r;
	return r;
}

// [Doruk-Aksoy] Each sprite's reach from the MODELDEF frames on it and the VOXELDEF voxels on its frames, found as gl_FindModelFrame finds them.
static void BuildSpriteReach()
{
	SpriteReach.Clear();
	if (zx::net::IsServer()) return;
	static const zx::modelreach::ModelReach none = {};
	SpriteReach.Resize(sprites.Size());
	for (unsigned i = 0; i < SpriteReach.Size(); i++) SpriteReach[i] = none;
	std::unordered_map<FModel *, zx::modelreach::VertexReach> known;
	const auto add = [&](unsigned frameIndex, unsigned sprite)
	{
		if (frameIndex >= SpriteModelFrames.Size() || sprite >= SpriteReach.Size()) return;
		const FSpriteModelFrame &smf = SpriteModelFrames[frameIndex];
		const zx::modelreach::FramePlacement p = PlacementOf(smf);
		for (int k = 0; k < MAX_MODELS_PER_FRAME; k++)
			if (smf.models[k] != NULL) zx::modelreach::ComputeAddFrameReach(ReachOfModel(smf.models[k], known), p, SpriteReach[sprite]);
	};
	for (unsigned i = 0; i < SpriteModelFrames.Size(); i++)
		if (SpriteModelFrames[i].type != NULL) add(i, (unsigned)SpriteModelFrames[i].sprite);
	for (unsigned s = 0; s < sprites.Size(); s++)
		for (int f = 0; f < sprites[s].numframes; f++)
		{
			const FVoxelDef *voxel = SpriteFrames[sprites[s].spriteframes + f].Voxel;
			if (voxel == NULL) continue;
			add((unsigned)voxel->VoxeldefIndex, s);
			if (voxel->DroppedSpin != voxel->PlacedSpin) add((unsigned)voxel->VoxeldefIndex + 1, s);
		}
}

//===========================================================================
//
// FindGFXFile
//
//===========================================================================

static int FindGFXFile(FString & fn)
{
	int best = -1;
	int dot = fn.LastIndexOf('.');
	int slash = fn.LastIndexOf('/');
	if (dot > slash) fn.Truncate(dot);

	static const char * extensions[] = { ".png", ".jpg", ".tga", ".pcx", NULL };

	for (const char ** extp=extensions; *extp; extp++)
	{
		int lump = Wads.CheckNumForFullName(fn + *extp);
		if (lump >= best)  best = lump;
	}
	return best;
}


//===========================================================================
//
// LoadSkin
//
//===========================================================================

FTexture * LoadSkin(const char * path, const char * fn)
{
	FString buffer;

	buffer.Format("%s%s", path, fn);

	// [Doruk-Aksoy] Ported from uzdoom@cf9a364f719319666f2260ce6f1cc3236c0ad2db: a name that is no graphic file is looked up as a texture, so a skin or an OBJ material can name STARTAN2.
	int texlump = FindGFXFile(buffer);
	const char *texname = texlump >= 0 ? Wads.GetLumpFullName(texlump) : fn;
	return TexMan.FindTexture(texname, FTexture::TEX_Any, FTextureManager::TEXMAN_TryAny);
}

//===========================================================================
//
// ModelFrameHash
//
//===========================================================================

static int ModelFrameHash(FSpriteModelFrame * smf)
{
	const DWORD *table = GetCRCTable ();
	DWORD hash = 0xffffffff;

	const char * s = (const char *)(&smf->type);	// this uses type, sprite and frame for hashing
	const char * se= (const char *)(&smf->hashnext);

	for (; s<se; s++)
	{
		hash = CRC1 (hash, *s, table);
	}
	return hash ^ 0xffffffff;
}

//===========================================================================
//
// FindModel
//
//===========================================================================

static FModel * FindModel(const char * path, const char * modelfile)
{
	FModel * model = NULL;
	FString fullname;

	fullname.Format("%s%s", path, modelfile);
	int lump = Wads.CheckNumForFullName(fullname);

	if (lump<0)
	{
		Printf("FindModel: '%s' not found\n", fullname.GetChars());
		return NULL;
	}

	for(int i = 0; i< (int)Models.Size(); i++)
	{
		if (!Models[i]->mFileName.CompareNoCase(fullname)) return Models[i];
	}

	int len = Wads.LumpLength(lump);
	FMemLump lumpd = Wads.ReadLump(lump);
	char * buffer = (char*)lumpd.GetMem();

	// [Doruk-Aksoy] Ported from uzdoom@62afe5f0a914610bd70ea9302da992ede38a36ad: an OBJ is text with no magic, so it is known by its extension; and a file under four bytes is no binary model, rather than compared past its end.
	if (fullname.Len() >= 4 && !stricmp(fullname.GetChars() + fullname.Len() - 4, ".obj"))
	{
		model = new FOBJModel;
	}
	else if (len < 4)
	{
		model = NULL;
	}
	else if (!memcmp(buffer, "DMDM", 4))
	{
		model = new FDMDModel;
	}
	else if (!memcmp(buffer, "IDP2", 4))
	{
		model = new FMD2Model;
	}
	else if (!memcmp(buffer, "IDP3", 4))
	{
		model = new FMD3Model;
	}

	if (model != NULL)
	{
		if (!model->Load(path, lump, buffer, len))
		{
			delete model;
			return NULL;
		}
	}
	else
	{
		// try loading as a voxel
		FVoxel *voxel = R_LoadKVX(lump);
		if (voxel != NULL)
		{
			model = new FVoxelModel(voxel, true);
		}
		else
		{
			Printf("LoadModel: Unknown model format in '%s'\n", fullname.GetChars());
			return NULL;
		}
	}
	// The vertex buffer cannot be initialized here because this gets called before OpenGL is initialized
	model->mFileName = fullname;
	Models.Push(model);
	return model;
}

//===========================================================================
//
// gl_InitModels
//
//===========================================================================

void gl_InitModels()
{
	int Lump, lastLump;
	FString path;
	int index, surface;
	int i;

	FSpriteModelFrame smf;

	lastLump = 0;

	for(unsigned i=0;i<Models.Size();i++)
	{
		delete Models[i];
	}
	Models.Clear();
	g_modelsGeneration++;
	SpriteModelFrames.Clear();
	DeleteModelHash();

	// First, create models for each voxel
	for (unsigned i = 0; i < Voxels.Size(); i++)
	{
		FVoxelModel *md = new FVoxelModel(Voxels[i], false);
		Voxels[i]->VoxelIndex = Models.Push(md);
	}
	// now create GL model frames for the voxeldefs
	for (unsigned i = 0; i < VoxelDefs.Size(); i++)
	{
		FVoxelModel *md = (FVoxelModel*)Models[VoxelDefs[i]->Voxel->VoxelIndex];
		memset(&smf, 0, sizeof(smf));
		smf.models[0] = md;
		smf.skins[0] = md->GetPaletteTexture();
		smf.xscale = smf.yscale = smf.zscale = FIXED2FLOAT(VoxelDefs[i]->Scale);
		smf.angleoffset = VoxelDefs[i]->AngleOffset;
		if (VoxelDefs[i]->PlacedSpin != 0)
		{
			smf.yrotate = 1.f;
			smf.rotationSpeed = VoxelDefs[i]->PlacedSpin / 55.55f;
			smf.flags |= MDL_ROTATING;
		}
		VoxelDefs[i]->VoxeldefIndex = SpriteModelFrames.Push(smf);
		if (VoxelDefs[i]->PlacedSpin != VoxelDefs[i]->DroppedSpin)
		{
			if (VoxelDefs[i]->DroppedSpin != 0)
			{
				smf.yrotate = 1.f;
				smf.rotationSpeed = VoxelDefs[i]->DroppedSpin / 55.55f;
				smf.flags |= MDL_ROTATING;
			}
			else
			{
				smf.yrotate = 0;
				smf.rotationSpeed = 0;
				smf.flags &= ~MDL_ROTATING;
			}
			SpriteModelFrames.Push(smf);
		}
	}

	memset(&smf, 0, sizeof(smf));
	while ((Lump = Wads.FindLump("MODELDEF", &lastLump)) != -1)
	{
		FScanner sc(Lump);
		while (sc.GetString())
		{
			if (sc.Compare("model"))
			{
				path = "";
				sc.MustGetString();
				memset(&smf, 0, sizeof(smf));
				smf.xscale=smf.yscale=smf.zscale=1.f;

				smf.type = PClass::FindClass(sc.String);

				// [rc4l] PROVENANCE: upstream errors here, ours warns and skips the block.
				//   SUPERSEDED BY: nothing. Upstream keeps the error (r_data/models.cpp) and has no
				//   reason not to, since it does not have to load the Zandronum library.
				//   ON PORT: keep the warning, or DND and anything like it stops loading again.
				// [rc4l] A model for an undefined actor (DND's PutrefierBullet) warns and skips its block instead of failing the game.
				if (!smf.type || smf.type->Defaults == NULL)
				{
					FScriptPosition(sc).Message(MSG_WARNING,
						"MODELDEF: Unknown actor type '%s', so its model is ignored.", sc.String);

					// [rc4l] Past the block, so its contents are not read as top-level keywords.
					sc.MustGetStringName("{");
					int depth = 1;
					while (depth > 0 && sc.GetString())
					{
						if (sc.Compare("{")) depth++;
						else if (sc.Compare("}")) depth--;
					}
					continue;
				}

				GetDefaultByType(smf.type)->hasmodel=true;
				sc.MustGetStringName("{");
				while (!sc.CheckString("}"))
				{
					sc.MustGetString();
					if (sc.Compare("path"))
					{
						sc.MustGetString();
						FixPathSeperator(sc.String);
						path = sc.String;
						if (path[(int)path.Len()-1]!='/') path+='/';
					}
					else if (sc.Compare("model"))
					{
						sc.MustGetNumber();
						index=sc.Number;
						if (index<0 || index>=MAX_MODELS_PER_FRAME)
						{
							sc.ScriptError("Too many models in %s", smf.type->TypeName.GetChars());
						}
						sc.MustGetString();
						FixPathSeperator(sc.String);
						smf.models[index] = FindModel(path.GetChars(), sc.String);
						if (!smf.models[index])
						{
							Printf("%s: model not found in %s\n", sc.String, path.GetChars());
						}
					}
					else if (sc.Compare("scale"))
					{
						sc.MustGetFloat();
						smf.xscale=sc.Float;
						sc.MustGetFloat();
						smf.yscale=sc.Float;
						sc.MustGetFloat();
						smf.zscale=sc.Float;
					}
					// [BB] Added zoffset reading. 
					// Now it must be considered deprecated.
					else if (sc.Compare("zoffset"))
					{
						sc.MustGetFloat();
						smf.zoffset=sc.Float;
					}
					// Offset reading.
					else if (sc.Compare("offset"))
					{
						sc.MustGetFloat();
						smf.xoffset = sc.Float;
						sc.MustGetFloat();
						smf.yoffset = sc.Float;
						sc.MustGetFloat();
						smf.zoffset = sc.Float;
					}
					// angleoffset, pitchoffset and rolloffset reading.
					else if (sc.Compare("angleoffset"))
					{
						sc.MustGetFloat();
						smf.angleoffset = xs_RoundToUInt(sc.Float / 180. * ANGLE_180);   // [rc4l] gl_convert.h's FLOAT_TO_ANGLE
					}
					else if (sc.Compare("pitchoffset"))
					{
						sc.MustGetFloat();
						smf.pitchoffset = sc.Float;
					}
					else if (sc.Compare("rolloffset"))
					{
						sc.MustGetFloat();
						smf.rolloffset = sc.Float;
					}
					// [BB] Added model flags reading.
					else if (sc.Compare("ignoretranslation"))
					{
						smf.flags |= MDL_IGNORETRANSLATION;
					}
					else if (sc.Compare("pitchfrommomentum"))
					{
						smf.flags |= MDL_PITCHFROMMOMENTUM;
					}
					else if (sc.Compare("inheritactorpitch"))
					{
						smf.flags |= MDL_INHERITACTORPITCH;
					}
					else if (sc.Compare("inheritactorroll") || sc.Compare("useactorroll"))
					{
						smf.flags |= MDL_INHERITACTORROLL;
					}
					// [Doruk-Aksoy] uzdoom@bc7b439dd0: the actor's pitch taken the right way round, which inheritactorpitch keeps backwards.
					else if (sc.Compare("useactorpitch"))
					{
						smf.flags |= MDL_USEACTORPITCH;
					}
					else if (sc.Compare("rotating"))
					{
						smf.flags |= MDL_ROTATING;
						smf.xrotate = 0.;
						smf.yrotate = 1.;
						smf.zrotate = 0.;
						smf.rotationCenterX = 0.;
						smf.rotationCenterY = 0.;
						smf.rotationCenterZ = 0.;
						smf.rotationSpeed = 1.;
					}
					else if (sc.Compare("rotation-speed"))
					{
						sc.MustGetFloat();
						smf.rotationSpeed = sc.Float;
					}
					else if (sc.Compare("rotation-vector"))
					{
						sc.MustGetFloat();
						smf.xrotate = sc.Float;
						sc.MustGetFloat();
						smf.yrotate = sc.Float;
						sc.MustGetFloat();
						smf.zrotate = sc.Float;
					}
					else if (sc.Compare("rotation-center"))
					{
						sc.MustGetFloat();
						smf.rotationCenterX = sc.Float;
						sc.MustGetFloat();
						smf.rotationCenterY = sc.Float;
						sc.MustGetFloat();
						smf.rotationCenterZ = sc.Float;
					}
					else if (sc.Compare("interpolatedoubledframes"))
					{
						smf.flags |= MDL_INTERPOLATEDOUBLEDFRAMES;
					}
					else if (sc.Compare("nointerpolation"))
					{
						smf.flags |= MDL_NOINTERPOLATION;
					}
					else if (sc.Compare("alignangle"))
					{
						smf.flags |= MDL_ALIGNANGLE;
					}
					else if (sc.Compare("alignpitch"))
					{
						smf.flags |= MDL_ALIGNPITCH;
					}
					else if (sc.Compare("rollagainstangle"))
					{
						smf.flags |= MDL_ROLLAGAINSTANGLE;
					}
					// [Doruk-Aksoy] Ported from uzdoom@a4d146c843570561ac83a83c6d76b5f358e3ba8e: DONTCULLBACKFACES draws a blended model's back faces.
					else if (sc.Compare("dontcullbackfaces"))
					{
						smf.flags |= MDL_DONTCULLBACKFACES;
					}
					// [Doruk-Aksoy] Ported from uzdoom@bac12948e5f1a62b1820dc8d66e5fd1a8a503d8c: FORCECULLBACKFACES culls a model whatever its actor's style.
					else if (sc.Compare("forcecullbackfaces"))
					{
						smf.flags |= MDL_FORCECULLBACKFACES;
					}
					// [Doruk-Aksoy] uzdoom@62afe5f0 models.cpp: NOPERPIXELLIGHTING keeps a model on its actor's single light, as voxel-converted models want.
					else if (sc.Compare("noperpixellighting"))
					{
						smf.flags |= MDL_NOPERPIXELLIGHTING;
					}
					else if (sc.Compare("skin"))
					{
						sc.MustGetNumber();
						index=sc.Number;
						if (index<0 || index>=MAX_MODELS_PER_FRAME)
						{
							sc.ScriptError("Too many models in %s", smf.type->TypeName.GetChars());
						}
						sc.MustGetString();
						FixPathSeperator(sc.String);
						if (sc.Compare(""))
						{
							smf.skins[index]=NULL;
						}
						else
						{
							smf.skins[index]=LoadSkin(path.GetChars(), sc.String);
							if (smf.skins[index] == NULL)
							{
								Printf("Skin '%s' not found in '%s'\n",
									sc.String, smf.type->TypeName.GetChars());
							}
						}
					}
					else if (sc.Compare("surfaceskin"))
					{
						sc.MustGetNumber();
						index = sc.Number;
						sc.MustGetNumber();
						surface = sc.Number;

						if (index<0 || index >= MAX_MODELS_PER_FRAME)
						{
							sc.ScriptError("Too many models in %s", smf.type->TypeName.GetChars());
						}

						if (surface<0 || surface >= MD3_MAX_SURFACES)
						{
							sc.ScriptError("Invalid MD3 Surface %d in %s", MD3_MAX_SURFACES, smf.type->TypeName.GetChars());
						}

						sc.MustGetString();
						FixPathSeperator(sc.String);
						if (sc.Compare(""))
						{
							smf.surfaceskins[index][surface] = NULL;
						}
						else
						{
							smf.surfaceskins[index][surface] = LoadSkin(path.GetChars(), sc.String);
							if (smf.surfaceskins[index][surface] == NULL)
							{
								Printf("Surface Skin '%s' not found in '%s'\n",
									sc.String, smf.type->TypeName.GetChars());
							}
						}
					}
					else if (sc.Compare("frameindex") || sc.Compare("frame"))
					{
						bool isframe=!!sc.Compare("frame");

						sc.MustGetString();
						smf.sprite = -1;
						for (i = 0; i < (int)sprites.Size (); ++i)
						{
							if (strnicmp (sprites[i].name, sc.String, 4) == 0)
							{
								if (sprites[i].numframes==0)
								{
									//sc.ScriptError("Sprite %s has no frames", sc.String);
								}
								smf.sprite = i;
								break;
							}
						}
						if (smf.sprite==-1)
						{
							sc.ScriptError("Unknown sprite %s in model definition for %s", sc.String, smf.type->TypeName.GetChars());
						}

						sc.MustGetString();
						FString framechars = sc.String;

						sc.MustGetNumber();
						index=sc.Number;
						if (index<0 || index>=MAX_MODELS_PER_FRAME)
						{
							sc.ScriptError("Too many models in %s", smf.type->TypeName.GetChars());
						}
						if (isframe)
						{
							sc.MustGetString();
							if (smf.models[index]!=NULL) 
							{
								smf.modelframes[index] = smf.models[index]->FindFrame(sc.String);
								if (smf.modelframes[index]==-1) sc.ScriptError("Unknown frame '%s' in %s", sc.String, smf.type->TypeName.GetChars());
							}
							else smf.modelframes[index] = -1;
						}
						else
						{
							sc.MustGetNumber();
							smf.modelframes[index] = sc.Number;
						}

						for(i=0; framechars[i]>0; i++)
						{
							char map[29]={0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};
							int c = toupper(framechars[i])-'A';

							if (c<0 || c>=29)
							{
								sc.ScriptError("Invalid frame character %c found", c+'A');
							}
							if (map[c]) continue;
							smf.frame=c;
							SpriteModelFrames.Push(smf);
							map[c]=1;
						}
					}
					else
					{
						sc.ScriptMessage("Unrecognized string \"%s\"", sc.String);
					}
				}
			}
		}
	}

	// [Doruk-Aksoy] FUAMODEL after every MODELDEF, marking each named actor's model frames; what it cannot use is warned about, never fatal.
	lastLump = 0;
	while ((Lump = Wads.FindLump("FUAMODEL", &lastLump)) != -1)
	{
		FMemLump data = Wads.ReadLump(Lump);
		const zx::models::FuaModelDefs defs = zx::models::ComputeParseFuaModel((const char *)data.GetMem(), (size_t)Wads.LumpLength(Lump));
		for (const std::string &e : defs.errors) Printf(TEXTCOLOR_ORANGE "FUAMODEL: %s\n", e.c_str());
		for (const std::string &name : defs.flatSurfaces)
		{
			const PClass *cls = PClass::FindClass(name.c_str());
			unsigned marked = 0;
			for (unsigned i = 0; cls != NULL && i < SpriteModelFrames.Size(); i++)
				if (SpriteModelFrames[i].type == cls) { SpriteModelFrames[i].flags |= MDL_FUA_FLATSURFACE; marked++; }
			if (marked == 0) Printf(TEXTCOLOR_ORANGE "FUAMODEL: '%s' %s, so FlatSurface does nothing for it\n", name.c_str(), cls == NULL ? "is no actor" : "has no model");
		}
	}

	// create a hash table for quick access
	SpriteModelHash = new int[SpriteModelFrames.Size ()];
	atterm(DeleteModelHash);
	memset(SpriteModelHash, 0xff, SpriteModelFrames.Size () * sizeof(int));

	for (i = 0; i < (int)SpriteModelFrames.Size (); i++)
	{
		int j = ModelFrameHash(&SpriteModelFrames[i]) % SpriteModelFrames.Size ();

		SpriteModelFrames[i].hashnext = SpriteModelHash[j];
		SpriteModelHash[j]=i;
	}
	BuildSpriteReach();
}


//===========================================================================
//
// gl_FindModelFrame
//
//===========================================================================
EXTERN_CVAR (Bool, r_drawvoxels)

FSpriteModelFrame * gl_FindModelFrame(const PClass * ti, int sprite, int frame, bool dropped)
{
	// [BB] The user doesn't want to use models, so just pretend that there is no model for this frame.
	if ( r_use_models == false )
		return NULL;

	if (GetDefaultByType(ti)->hasmodel)
	{
		FSpriteModelFrame smf;

		memset(&smf, 0, sizeof(smf));
		smf.type=ti;
		smf.sprite=sprite;
		smf.frame=frame;

		int hash = SpriteModelHash[ModelFrameHash(&smf) % SpriteModelFrames.Size()];

		while (hash>=0)
		{
			FSpriteModelFrame * smff = &SpriteModelFrames[hash];
			if (smff->type==ti && smff->sprite==sprite && smff->frame==frame) return smff;
			hash=smff->hashnext;
		}
	}

	// Check for voxel replacements
	if (r_drawvoxels)
	{
		spritedef_t *sprdef = &sprites[sprite];
		if (frame < sprdef->numframes)
		{
			spriteframe_t *sprframe = &SpriteFrames[sprdef->spriteframes + frame];
			if (sprframe->Voxel != NULL)
			{
				int index = sprframe->Voxel->VoxeldefIndex;
				if (dropped && sprframe->Voxel->DroppedSpin !=sprframe->Voxel->PlacedSpin) index++;
				return &SpriteModelFrames[index];
			}
		}
	}
	return NULL;
}


//===========================================================================
//
// gl_IsHUDModelFor
//
//===========================================================================

// [rc4l] Whether MODELDEF draws this weapon in this state as a HUD model, the fill asking it of a player's ready weapon.
bool gl_IsHUDModelFor (const PClass *weapon, FState *state)
{
	if ( weapon == NULL || state == NULL )
		return false;

	FSpriteModelFrame *smf = gl_FindModelFrame(weapon, state->sprite, state->GetFrame(), false);
	return ( smf != NULL );
}

