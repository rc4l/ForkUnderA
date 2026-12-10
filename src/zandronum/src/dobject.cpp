/*
** dobject.cpp
** Implements the base class DObject, which most other classes derive from
**
**---------------------------------------------------------------------------
** Copyright 1998-2006 Randy Heit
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

#include <stdlib.h>
#include "features/handoff/seam.h"   // [rc4l] gc seams
#include <string.h>

#include "cmdlib.h"
#include "dobject.h"
#include "i_system.h"
#include <cstddef>

// [rc4l] actor-pool -- see the declaration in dobject.h. Buckets are keyed by the
// allocator's real block size, read identically on both ends, so a recycled block
// always exactly fits its bucket. GC::AllocBytes is adjusted exactly as
// M_Malloc/M_Free would, so collection pacing does not change.
// [Doruk-Aksoy] Every block starts on a 64-byte cache line, so a field sits on the same line of every actor and a layout can be planned by line.
#if defined(__APPLE__)
#include <malloc/malloc.h>
#include <stdlib.h>
#define ZX_POOL_MSIZE(p) malloc_size(p)
#elif defined(_WIN32)
#include <malloc.h>
#define ZX_POOL_MSIZE(p) _aligned_msize(p, ZX_OBJECT_ALIGN, 0)
#else
#include <malloc.h>
#include <stdlib.h>
#define ZX_POOL_MSIZE(p) malloc_usable_size(p)
#endif

namespace
{
	// [Doruk-Aksoy] A block from the platform's aligned allocator, which ZX_POOL_MSIZE measures and FreeObjectBlock returns.
	void *AllocObjectBlock(size_t len)
	{
#if defined(_WIN32)
		void *block = _aligned_malloc(len, ZX_OBJECT_ALIGN);
#else
		void *block = NULL;
		if (posix_memalign(&block, ZX_OBJECT_ALIGN, len) != 0) block = NULL;
#endif
		if (block == NULL) I_FatalError("Could not malloc %zu bytes", len);
		GC::AllocBytes += ZX_POOL_MSIZE(block); // as M_Malloc counts it
		return block;
	}

	void FreeObjectBlock(void *block)
	{
		GC::AllocBytes -= ZX_POOL_MSIZE(block); // as M_Free counts it
#if defined(_WIN32)
		_aligned_free(block);
#else
		free(block);
#endif
	}

	const size_t POOL_MAX_BLOCK = 8192;            // objects only; anything bigger goes to the allocator
	const unsigned int POOL_MAX_PER_BUCKET = 4096; // cap hoarding after a storm ends

	TMap<size_t, TArray<void *> > *PoolBuckets;
	TMap<size_t, size_t> *PoolRealSize; // request len -> allocator's real block size
}

void *DObject::operator new(size_t len)
{
	// malloc returns the same real block size for the same request, so the len -> real
	// size mapping is learned once and pool hits then cost no allocator call at all.
	if (PoolBuckets != NULL && PoolRealSize != NULL)
	{
		size_t *known = PoolRealSize->CheckKey(len);
		if (known != NULL)
		{
			TArray<void *> *bucket = PoolBuckets->CheckKey(*known);
			if (bucket != NULL && bucket->Size() > 0)
			{
				void *mem = (*bucket)[bucket->Size() - 1];
				bucket->Delete(bucket->Size() - 1);
				GC::AllocBytes += *known; // exactly what M_Malloc would have added
				return mem;
			}
		}
	}
	void *block = AllocObjectBlock(len);
	if (PoolRealSize == NULL)
		PoolRealSize = new TMap<size_t, size_t>;
	PoolRealSize->Insert(len, ZX_POOL_MSIZE(block));
	return block;
}

void DObject::operator delete (void *mem)
{
	if (mem == NULL) return;
	size_t realsize = ZX_POOL_MSIZE(mem);
	if (realsize <= POOL_MAX_BLOCK)
	{
		if (PoolBuckets == NULL)
			PoolBuckets = new TMap<size_t, TArray<void *> >;
		TArray<void *> *bucket = PoolBuckets->CheckKey(realsize);
		if (bucket == NULL)
		{
			PoolBuckets->Insert(realsize, TArray<void *>());
			bucket = PoolBuckets->CheckKey(realsize);
		}
		if (bucket->Size() < POOL_MAX_PER_BUCKET)
		{
#ifndef NDEBUG
			memset(mem, 0xDD, realsize); // poison: stale references fail loudly
#endif
			bucket->Push(mem);
			GC::AllocBytes -= realsize; // exactly what M_Free would have subtracted
			return;
		}
	}
	FreeObjectBlock(mem);
}


PClass DObject::_StaticType;
ClassReg DObject::RegistrationInfo =
{
	&DObject::_StaticType,			// MyClass
	"DObject",						// Name
	NULL,							// ParentType
	sizeof(DObject),				// SizeOf
	NULL,							// Pointers
	&DObject::InPlaceConstructor	// ConstructNative
};
_DECLARE_TI(DObject)

FMetaTable::~FMetaTable ()
{
	FreeMeta ();
}

FMetaTable::FMetaTable (const FMetaTable &other)
{
	Meta = NULL;
	CopyMeta (&other);
}

FMetaTable &FMetaTable::operator = (const FMetaTable &other)
{
	CopyMeta (&other);
	return *this;
}

void FMetaTable::FreeMeta ()
{
	while (Meta != NULL)
	{
		FMetaData *meta = Meta;

		switch (meta->Type)
		{
		case META_String:
			delete[] meta->Value.String;
			break;
		default:
			break;
		}
		Meta = meta->Next;
		delete meta;
	}
}

void FMetaTable::CopyMeta (const FMetaTable *other)
{
	const FMetaData *meta_src;
	FMetaData **meta_dest;

	FreeMeta ();

	meta_src = other->Meta;
	meta_dest = &Meta;
	while (meta_src != NULL)
	{
		FMetaData *newmeta = new FMetaData (meta_src->Type, meta_src->ID);
		switch (meta_src->Type)
		{
		case META_String:
			newmeta->Value.String = copystring (meta_src->Value.String);
			break;
		default:
			newmeta->Value = meta_src->Value;
			break;
		}
		*meta_dest = newmeta;
		meta_dest = &newmeta->Next;
		meta_src = meta_src->Next;
	}
	*meta_dest = NULL;
}

FMetaData *FMetaTable::FindMeta (EMetaType type, DWORD id) const
{
	FMetaData *meta = Meta;

	while (meta != NULL)
	{
		if (meta->ID == id && meta->Type == type)
		{
			return meta;
		}
		meta = meta->Next;
	}
	return NULL;
}

FMetaData *FMetaTable::FindMetaDef (EMetaType type, DWORD id)
{
	FMetaData *meta = FindMeta (type, id);
	if (meta == NULL)
	{
		meta = new FMetaData (type, id);
		meta->Next = Meta;
		meta->Value.String = NULL;
		Meta = meta;
	}
	return meta;
}

void FMetaTable::SetMetaInt (DWORD id, int parm)
{
	FMetaData *meta = FindMetaDef (META_Int, id);
	meta->Value.Int = parm;
}

int FMetaTable::GetMetaInt (DWORD id, int def) const
{
	FMetaData *meta = FindMeta (META_Int, id);
	return meta != NULL ? meta->Value.Int : def;
}

void FMetaTable::SetMetaFixed (DWORD id, fixed_t parm)
{
	FMetaData *meta = FindMetaDef (META_Fixed, id);
	meta->Value.Fixed = parm;
}

fixed_t FMetaTable::GetMetaFixed (DWORD id, fixed_t def) const
{
	FMetaData *meta = FindMeta (META_Fixed, id);
	return meta != NULL ? meta->Value.Fixed : def;
}

void FMetaTable::SetMetaString (DWORD id, const char *parm)
{
	FMetaData *meta = FindMetaDef (META_String, id);
	ReplaceString (&meta->Value.String, parm);
}

const char *FMetaTable::GetMetaString (DWORD id) const
{
	FMetaData *meta = FindMeta (META_String, id);
	return meta != NULL ? meta->Value.String : NULL;
}

void DObject::InPlaceConstructor (void *mem)
{
	new ((EInPlace *)mem) DObject;
}

DObject::DObject ()
: Class(0), ObjectFlags(0)
{
	ZX_SEAM_UNTIMED ("gc/object", GameData);   // [rc4l] features/handoff: an object joins the collector's list, a tic's or the handoff's to touch
	ObjectFlags = GC::CurrentWhite & OF_WhiteBits;
	ObjNext = GC::Root;
	GC::Root = this;
}

DObject::DObject (PClass *inClass)
: Class(inClass), ObjectFlags(0)
{
	ZX_SEAM_UNTIMED ("gc/object", GameData);
	ObjectFlags = GC::CurrentWhite & OF_WhiteBits;
	ObjNext = GC::Root;
	GC::Root = this;
}

DObject::~DObject ()
{
	PClass *type = GetClass();
	// [rc4l] A released object is no longer the collector's, so it is freed without a warning or an unlink.
	if (!(ObjectFlags & (OF_Cleanup | OF_Released)))
	{
		DObject **probe;

		if (!(ObjectFlags & OF_YesReallyDelete))
		{
			Printf ("Warning: '%s' is freed outside the GC process.\n",
				type != NULL ? type->TypeName.GetChars() : "==some object==");
		}

		// Find all pointers that reference this object and NULL them.
		StaticPointerSubstitution(this, NULL);

		// Now unlink this object from the GC list.
		for (probe = &GC::Root; *probe != NULL; probe = &((*probe)->ObjNext))
		{
			if (*probe == this)
			{
				*probe = ObjNext;
				if (&ObjNext == GC::SweepPos)
				{
					GC::SweepPos = probe;
				}
				break;
			}
		}

		// If it's gray, also unlink it from the gray list.
		if (this->IsGray())
		{
			for (probe = &GC::Gray; *probe != NULL; probe = &((*probe)->GCNext))
			{
				if (*probe == this)
				{
					*probe = GCNext;
					break;
				}
			}
		}
	}
	// [rc4l] uzdoom@da81b347eaa009b5a88a1aaf1d4b9406ffacc05f: a script class's strings, arrays and maps go with the object.
	if (type != NULL && !PClass::bShutdown)
	{
		type->DestroySpecials(this);
	}
}

void DObject::Destroy ()
{
	ObjectFlags = (ObjectFlags & ~OF_Fixed) | OF_EuthanizeMe;
}

// [rc4l] Ported from uzdoom@da81b347eaa009b5a88a1aaf1d4b9406ffacc05f: src/common/objects/dobject.cpp, DObject::Release.
void DObject::Release()
{
	DObject **probe;

	// Unlink this object from the GC list.
	for (probe = &GC::Root; *probe != NULL; probe = &((*probe)->ObjNext))
	{
		if (*probe == this)
		{
			*probe = ObjNext;
			if (&ObjNext == GC::SweepPos)
			{
				GC::SweepPos = probe;
			}
			break;
		}
	}

	// If it's gray, also unlink it from the gray list.
	if (this->IsGray())
	{
		for (probe = &GC::Gray; *probe != NULL; probe = &((*probe)->GCNext))
		{
			if (*probe == this)
			{
				*probe = GCNext;
				break;
			}
		}
	}
	ObjNext = NULL;
	GCNext = NULL;
	ObjectFlags |= OF_Released;
}

size_t DObject::PropagateMark()
{
	const PClass *info = GetClass();
	if (!PClass::bShutdown)
	{
		const size_t *offsets = info->FlatPointers;
		if (offsets == NULL)
		{
			const_cast<PClass *>(info)->BuildFlatPointers();
			offsets = info->FlatPointers;
		}
		while (*offsets != ~(size_t)0)
		{
			GC::Mark((DObject **)((BYTE *)this + *offsets));
			offsets++;
		}
		const_cast<PClass *>(info)->MarkScriptFields(this);
		return info->Size;
	}
	return 0;
}

size_t DObject::PointerSubstitution (DObject *old, DObject *notOld)
{
	const PClass *info = GetClass();

	const size_t *offsets = info->FlatPointers;
	size_t changed = 0;
	if (offsets == NULL)
	{
		const_cast<PClass *>(info)->BuildFlatPointers();
		offsets = info->FlatPointers;
	}
	while (*offsets != ~(size_t)0)
	{
		if (*(DObject **)((BYTE *)this + *offsets) == old)
		{
			*(DObject **)((BYTE *)this + *offsets) = notOld;
			changed++;
		}
		offsets++;
	}
	changed += const_cast<PClass *>(info)->SubstituteScriptFields(this, old, notOld);
	return changed;
}

size_t (*DObject::EngineSubstitution) (DObject *old, DObject *notOld);

size_t DObject::StaticPointerSubstitution (DObject *old, DObject *notOld)
{
	DObject *probe;
	size_t changed = 0;

	// Go through all objects.
	for (probe = GC::Root; probe != NULL; probe = probe->ObjNext)
	{
		changed += probe->PointerSubstitution(old, notOld);
	}

	// [rc4l] Then the engine's own pointers outside any object: the body queue, players and sectors.
	if (EngineSubstitution != NULL)
	{
		changed += EngineSubstitution(old, notOld);
	}
	return changed;
}

void DObject::Serialize (FArchive &arc)
{
	ObjectFlags |= OF_SerialSuccess;
}

void DObject::CheckIfSerialized () const
{
	if (!(ObjectFlags & OF_SerialSuccess))
	{
		I_Error (
			"BUG: %s::Serialize\n"
			"(or one of its superclasses) needs to call\n"
			"Super::Serialize\n",
			StaticType()->TypeName.GetChars());
	}
}

