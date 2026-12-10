// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Script fields in FUA's saves, each value through FArchive as the engine's own fields go.

#include "farchive.h"
#include "info.h"
#include "p_pspr.h"
#include "s_sound.h"
#include "textures/textures.h"
#include "features/zscript/interface/savefields.h"
#include "features/zscript/zscript.h"

namespace zs {

namespace {

// [rc4l] A save's values through FArchive.
class ArchiveFields : public FieldArchive
{
	FArchive &Arc;

public:
	explicit ArchiveFields(FArchive &arc) : Arc(arc) {}
	bool Storing() const override { return Arc.IsStoring(); }
	void Int(int &value) override { Arc << value; }
	void Float(double &value) override { Arc << value; }
	void String(FString &value) override { Arc << value; }
	void Name(FName &value) override { Arc << value; }
	void Sound(int &id) override
	{
		FSoundID sound = id;
		Arc << sound;
		id = sound;
	}
	void Texture(int &id) override
	{
		static_assert(sizeof(FTextureID) == sizeof(int), "a script's texture field holds one FTextureID");
		Arc << *reinterpret_cast<FTextureID *>(&id);
	}
	// [rc4l] FArchive's own DObject operator only reads, so a pointer goes through SerializeObject both ways.
	// [rc4l] A PSprite is its layer's, which the save keeps on its own, so a reference to one is saved as null.
	void Object(DObject *&value) override
	{
		DObject *saved = Arc.IsStoring() && value != nullptr && value->IsKindOf(RUNTIME_CLASS(DPSprite)) ? nullptr : value;
		Arc.SerializeObject(saved, RUNTIME_CLASS(DObject));
		if (Arc.IsLoading()) value = saved;
	}
	void State(FState *&value) override { Arc << value; }
	void Class(PClass *&value) override
	{
		const PClass *cls = value;
		Arc << cls;
		value = const_cast<PClass *>(cls);
	}
	void Count(unsigned &count) override
	{
		if (Arc.IsStoring()) Arc.WriteCount(count);
		else count = Arc.ReadCount();
	}
};

} // namespace

void ArchiveScriptFields(DObject *obj, FArchive &arc)
{
	if (!HasSavedScriptFields(obj->GetClass())) return;
	ArchiveFields fields(arc);
	SerializeScriptFields(obj, fields);
}

} // namespace zs
