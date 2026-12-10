#ifndef DOBJTYPE_H
#define DOBJTYPE_H

#ifndef __DOBJECT_H__
#error You must #include "dobject.h" to get dobjtype.h
#endif

#include <utility>
#include "thingdef/thingdef_type.h"
#include "features/actor-layout/computation/memberblock_compute.h"   // [Doruk-Aksoy] MemberBlock

// [rc4l] The ZScript types a class keeps for the script compiler, defined in features/zscript.
namespace zs
{
	class PType;
	class PClassType;
	class PField;
	class PSymbol;
	class VMFunction;
	struct NetSchema;
	typedef std::pair<const PType *, unsigned> FTypeAndOffset;
	// [rc4l] The size a placeholder class has until its definition is compiled.
	static const unsigned int TentativeClass = ~0u;
}

// Symbol information -------------------------------------------------------

enum ESymbolType
{
	SYM_Const,
	SYM_Variable,
	SYM_ActionFunction
};

struct PSymbol
{
	virtual ~PSymbol();

	ESymbolType SymbolType;
	FName SymbolName;

protected:
	PSymbol(FName name, ESymbolType type) { SymbolType = type; SymbolName = name; }
};

// A constant value ---------------------------------------------------------

struct PSymbolConst : public PSymbol
{
	int ValueType;
	union
	{
		int Value;
		double Float;
	};

	PSymbolConst(FName name) : PSymbol(name, SYM_Const) {}
};

// A variable ---------------------------------------------------------

struct PSymbolVariable : public PSymbol
{
	FExpressionType ValueType;
	//int size;
	intptr_t offset;
	bool bUserVar;
	zx::actorlayout::MemberBlock Block = nullptr;	// [Doruk-Aksoy] Where offset counts from for one object, NULL for the object itself (features/actor-layout).

	PSymbolVariable(FName name) : PSymbol(name, SYM_Variable) {}
};

// An action function -------------------------------------------------------
//
// The Arguments string is a string of characters as understood by
// the DECORATE parser:
//
// If the letter is uppercase, it is required. Lowercase letters are optional.
//   i = integer
//   f = fixed point
//   s = sound name
//   m = actor name
//   t = string
//   l = jump label
//   c = color
//   x = expression
//   y = expression
// If the final character is a +, the previous parameter is repeated indefinitely,
// and an "imaginary" first parameter is inserted containing the total number of
// parameters passed.
struct FState;
struct StateCallData;
typedef void (*actionf_p)(AActor *self, AActor *stateowner, FState *state, int parameters, StateCallData *statecall);

struct PSymbolActionFunction : public PSymbol
{
	FString Arguments;
	actionf_p Function;
	int defaultparameterindex;

	PSymbolActionFunction(FName name) : PSymbol(name, SYM_ActionFunction) {}
};

// A symbol table -----------------------------------------------------------

class PSymbolTable
{
public:
	PSymbolTable() : ParentSymbolTable(NULL)
	{
	}

	~PSymbolTable();

	// Sets the table to use for searches if this one doesn't contain the
	// requested symbol.
	void SetParentTable (PSymbolTable *parent);

	// Finds a symbol in the table, optionally searching parent tables
	// as well.
	PSymbol *FindSymbol (FName symname, bool searchparents) const;

	// Places the symbol in the table and returns a pointer to it or NULL if
	// a symbol with the same name is already in the table. This symbol is
	// not copied and will be freed when the symbol table is destroyed.
	PSymbol *AddSymbol (PSymbol *sym);

	// Frees all symbols from this table.
	void ReleaseSymbols();

private:
	PSymbolTable *ParentSymbolTable;
	TArray<PSymbol *> Symbols;

	friend class DObject;
};

// [rc4l] The engine's part of a class's life when the class is an actor's, set by dobjtype_actor.cpp so the object core links without the engine.
struct FClassActorHooks
{
	void (*FreeData) (PClass *type);
	void (*Derived) (const PClass *parent, PClass *type);
	void (*Resize) (PClass *type, unsigned int size);
	// [rc4l] Before StaticRemoveSince frees the classes from mark on, so those that stay let go of them.
	void (*RemovingSince) (unsigned int mark);
};

// Meta-info for every class derived from DObject ---------------------------

struct PClass
{
	static FClassActorHooks ActorHooks;

	static void StaticInit ();
	static void StaticShutdown ();
	static void StaticFreeData (PClass *type);
	// [rc4l] Frees the classes registered after the first mark ones, as a script load that fails takes back what it made.
	static void StaticRemoveSince (unsigned int mark);
	static void ClearRuntimeData();

	// Per-class information -------------------------------------
	FName				 TypeName;		// this class's name
	unsigned int		 Size;			// this class's size
	PClass				*ParentClass;	// the class this class derives from
	const size_t		*Pointers;		// object pointers defined by this class *only*
	const size_t		*FlatPointers;	// object pointers defined by this class and all its superclasses; not initialized by default
	FActorInfo			*ActorInfo;
	PClass				*HashNext;
	FMetaTable			 Meta;
	BYTE				*Defaults;
	bool				 bRuntimeClass;	// class was defined at run-time, not compile-time
	unsigned short		 ClassIndex;
	PSymbolTable		 Symbols;

	// [BB] Added ActorNetworkIndex and corresponding access function.
	unsigned short		 ActorNetworkIndex;
	unsigned short getActorNetworkIndex () const {
		return ActorNetworkIndex;
	}

	void (*ConstructNative)(void *);
	void (*ConstructShim)(void *) = nullptr;	// [rc4l] features/zscript: the native class's script shim (TScriptShim), which a script class that overrides its virtuals is made as

	// [rc4l] What ZScript keeps per class, as UZDoom's PClass holds it; features/zscript fills and frees it.
	BYTE				*ScriptMeta = nullptr;	// per-class static script data
	unsigned int		 MetaSize = 0;
	FName				 SourceLumpName = NAME_None;
	bool				 bDecorateClass = false;
	bool				 bAbstract = false;
	bool				 bSealed = false;
	bool				 bFinal = false;
	bool				 bOptional = false;
	TArray<zs::VMFunction *> Virtuals;	// virtual function table
	TArray<zs::FTypeAndOffset> MetaInits;
	TArray<zs::FTypeAndOffset> SpecialInits;
	TArray<zs::PField *> Fields;
	zs::PClassType		*VMType = nullptr;
	uint64_t			 ScriptOverrides = 0;	// [rc4l] features/zscript: which engine virtuals a script override replaces (zs::EScriptOverride)
	const zs::NetSchema	*ScriptNetSchema = nullptr;	// [rc4l] features/zscript: the fields of this class a snapshot carries, none for most
	TArray<FName>		 SealedRestriction;
	const std::pair<size_t, zs::PType *> *ArrayPointers = nullptr;	// dynamic arrays holding object pointers
	const std::pair<size_t, zs::PType *> *MapPointers = nullptr;	// maps holding object pointers
	unsigned int		 ArrayPointersSize = 0;
	unsigned int		 MapPointersSize = 0;
	const std::pair<size_t, zs::PType *> *ScriptPointers = nullptr;	// script fields holding object pointers, this class's and its ancestors'
	unsigned int		 ScriptPointersSize = 0;

	// The rest are all functions and static data ----------------
	void InsertIntoHash ();
	DObject *CreateNew () const;
	PClass *CreateDerivedClass (FName name, unsigned int size);
	// [rc4l] Ported from uzdoom@da81b347eaa009b5a88a1aaf1d4b9406ffacc05f: the script compiler's side of a class, in features/zscript/core/classes.cpp.
	PClass *CreateDerivedClass (FName name, unsigned int size, bool *newlycreated, int fileno);
	void InitializeDefaults ();
	// [rc4l] Gives the class its own meta block, a copy of its parent's.
	void InheritScriptMeta ();
	// [rc4l] A class the engine derives from a script class, such as a DECORATE actor's, takes its script type, virtual table and script values.
	void DeriveScriptClass (int fileno);
	zs::PField *AddField (FName name, zs::PType *type, uint32_t flags, int fileno = 0);
	zs::PSymbol *FindSymbol (FName symname, bool searchparents) const;
	void InitializeSpecials (void *addr, void *defaults, TArray<zs::FTypeAndOffset> PClass::* Inits);
	void DestroySpecials (void *addr);
	void DestroyMeta (void *addr);
	// [rc4l] Destroys the script values in the class's defaults and meta, before every class forgets them with ForgetScriptData.
	void DestroyScriptValues ();
	// [rc4l] Forgets everything a script load gave the class, so the next load starts from the engine's registration.
	void ForgetScriptData ();
	void BuildArrayPointers ();
	void BuildMapPointers ();
	void BuildScriptPointers ();
	// [rc4l] Marks, or swaps where the type allows, the objects an object's script fields, arrays and maps hold.
	void MarkScriptFields (DObject *obj);
	size_t SubstituteScriptFields (DObject *obj, DObject *old, DObject *notOld);
	static zs::VMFunction *FindFunction (FName cls, FName func);
	static void FindFunction (zs::VMFunction **pptr, FName cls, FName func);
	static TArray<zs::VMFunction **> FunctionPtrList;
	static bool bVMOperational;
	unsigned int Extend(unsigned int extension);
	void InitializeActorInfo ();
	void BuildFlatPointers ();
	void FreeStateList();
	const PClass *NativeClass() const;

	// Returns true if this type is an ancestor of (or same as) the passed type.
	bool IsAncestorOf (const PClass *ti) const
	{
		while (ti)
		{
			if (this == ti)
				return true;
			ti = ti->ParentClass;
		}
		return false;
	}
	inline bool IsDescendantOf (const PClass *ti) const
	{
		return ti->IsAncestorOf (this);
	}
	// [rc4l] uzdoom@da81b347eaa009b5a88a1aaf1d4b9406ffacc05f: descent tested by the ancestor's name.
	bool IsDescendantOf (FName ti) const
	{
		for (const PClass *cls = this; cls != NULL; cls = cls->ParentClass)
		{
			if (cls->TypeName == ti)
				return true;
		}
		return false;
	}

	// Find a type, given its name.
	// [Doruk-Aksoy] features/name-memo: remembered by the name's pointer, which a script passes the same each call.
	static PClass *FindClass (const char *name);
	static PClass *FindClass (const FString &name) { return FindClass (FName (name, true)); }
	static PClass *FindClass (ENamedName name) { return FindClass (FName (name)); }
	static PClass *FindClass (FName name);
	// [Doruk-Aksoy] UZDoom's FindActor: the named class only when it is an actor's.
	static const PClass *FindActor (const char *name) { const PClass *cls = FindClass (name); return cls != NULL && cls->ActorInfo != NULL ? cls : NULL; }
	PClass *FindClassTentative (FName name);	// not static!
	PClass *GetReplacement() const;

	static TArray<PClass *> m_Types;
	static TArray<PClass *> m_RuntimeActors;

	enum { HASH_SIZE = 256 };
	static PClass *TypeHash[HASH_SIZE];

	static bool bShutdown;
};

#endif
