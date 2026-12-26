#ifndef __THINGDEF_H
#define __THINGDEF_H

#include "doomtype.h"
#include "info.h"
#include "s_sound.h"
#include "sc_man.h"
#include "cmdlib.h"
#include <cstdint>	// [Doruk-Aksoy] intptr_t
#include "features/actor-layout/computation/memberblock_compute.h"   // [Doruk-Aksoy] MemberBlock
#include "features/decorate-methods/computation/methods_compute.h"   // [Doruk-Aksoy] ChangeSide


class FScanner;


//==========================================================================
//
// A flag descriptor
//
//==========================================================================

struct FFlagDef
{
	unsigned int flagbit;
	const char *name;
	int structoffset;
	int fieldsize;
};

FFlagDef *FindFlag (const PClass *type, const char *part1, const char *part2);
void HandleDeprecatedFlags(AActor *defaults, FActorInfo *info, bool set, int index);
bool CheckDeprecatedFlags(const AActor *actor, FActorInfo *info, int index);
const char *GetFlagName(unsigned int flagnum, int flagoffset);
void ModActorFlag(AActor *actor, FFlagDef *fd, bool set);
void SetFuaEffect(AActor *defaults);
INTBOOL CheckActorFlag(const AActor *actor, FFlagDef *fd);
INTBOOL CheckActorFlag(const AActor *owner, const char *flagname, bool printerror = true);

#define FLAG_NAME(flagnum, flagvar) GetFlagName(flagnum, myoffsetof(AActor, flagvar))


//==========================================================================
//
// State parser
//
//==========================================================================
class FxExpression;

struct FStateLabels;

enum EStateDefineFlags
{
	SDF_NEXT = 0,
	SDF_STATE = 1,
	SDF_STOP = 2,
	SDF_WAIT = 3,
	SDF_LABEL = 4,
	SDF_INDEX = 5,
	SDF_MASK = 7,
	SDF_DEHACKED = 8,	// Identify a state as having been modified by a dehacked lump
};

struct FStateDefine
{
	FName Label;
	TArray<FStateDefine> Children;
	FState *State;
	BYTE DefineFlags;
};

class FStateDefinitions
{
	TArray<FStateDefine> StateLabels;
	FState *laststate;
	FState *laststatebeforelabel;
	intptr_t lastlabel;
	TArray<FState> StateArray;

	static FStateDefine *FindStateLabelInList(TArray<FStateDefine> &list, FName name, bool create);
	static FStateLabels *CreateStateLabelList(TArray<FStateDefine> &statelist);
	static void MakeStateList(const FStateLabels *list, TArray<FStateDefine> &dest);
	static void RetargetStatePointers (intptr_t count, const char *target, TArray<FStateDefine> & statelist);
	FStateDefine *FindStateAddress(const char *name);
	FState *FindState(const char *name);

	FState *ResolveGotoLabel (AActor *actor, const PClass *mytype, char *name);
	static void FixStatePointers (FActorInfo *actor, TArray<FStateDefine> & list);
	void ResolveGotoLabels (FActorInfo *actor, AActor *defaults, TArray<FStateDefine> & list);

public:

	FStateDefinitions()
	{
		laststate = NULL;
		laststatebeforelabel = NULL;
		lastlabel = -1;
	}

	void SetStateLabel (const char * statename, FState * state, BYTE defflags = SDF_STATE);
	void AddStateLabel (const char * statename);
	int GetStateLabelIndex (FName statename);
	void InstallStates(FActorInfo *info, AActor *defaults);
	int FinishStates (FActorInfo *actor, AActor *defaults);

	void MakeStateDefines(const PClass *cls);
	void AddStateDefines(const FStateLabels *list);
	void RetargetStates (intptr_t count, const char *target);

	bool SetGotoLabel(const char *string);
	bool SetStop();
	bool SetWait();
	bool SetLoop();
	bool AddStates(FState *state, const char *framechars);
	int GetStateCount() const { return StateArray.Size(); }

};

//==========================================================================
//
//
//
//==========================================================================

struct FStateExpression
{
	FxExpression *expr;
	const PClass *owner;
	bool constant;
	bool cloned;
	// [Kaori-Chani] features/net-snapshot: resolving this expression made an
	// FxActionSpecialCall, so the cosmetic classifier can tell a state that runs a line special
	// or a script from one that does not. Defaulted here rather than at the two sites that
	// build an entry, so every construction path starts false, including any added since.
	bool callsSpecial = false;
	// [Kaori-Chani] features/net-snapshot: resolving this expression read a user variable, for the
	// classes whose mirrored states pass one, whose words the props carry (UserVarWords).
	bool readsUserVar = false;
	// [Kaori-Chani] features/net-snapshot: resolving this expression called an Actor method or read
	// a pointer field, gametic or consoleplayer, which a snapshot mirror lacks or holds as its own.
	bool callsMethod = false;
	// [Doruk-Aksoy] Parsed in a weapon's or an item's state, where self is the player and not the owner.
	bool selfAmbiguous = false;
};

class FStateExpressions
{
	TArray<FStateExpression> expressions;
	bool parsingSelfAmbiguous = false;

public:
	// [Doruk-Aksoy] Whether the States block being parsed is a weapon's or an item's, which stamps every entry added until it ends.
	void SetParsingSelfAmbiguous(bool ambiguous) { parsingSelfAmbiguous = ambiguous; }
	bool ParsingSelfAmbiguous() const { return parsingSelfAmbiguous; }
	~FStateExpressions() { Clear(); }
	void Clear();
	int Add(FxExpression *x, const PClass *o, bool c);
	int Reserve(int num, const PClass *cls);
	void Set(int num, FxExpression *x, bool cloned = false);
	// [Doruk-Aksoy] Set for a parameter parsed (and so resolved) since specialsBefore, marking it when that resolve made a special call.
	void SetParsed(int num, FxExpression *x, unsigned int specialsBefore,
		unsigned int userVarsBefore, unsigned int methodsBefore);
	void Copy(int dest, int src, int cnt);
	int ResolveAll();
	FxExpression *Get(int no);
	// [ForkUnderA] fua-caching: the class whose DECORATE owns entry no, so the
	// spawn-closure precache can group constant refs by class without the VM.
	const PClass *GetOwner(unsigned int no);
	unsigned int Size() { return expressions.Size(); }
	// [Kaori-Chani] features/net-snapshot: the owner of an expression that runs a line special
	// or script when evaluated, else NULL. GetOwner above answers for any entry; this one
	// answers only for those, which is the question the cosmetic classifier asks.
	const PClass *SpecialCallOwner(unsigned int no) const
	{
		return ((no < expressions.Size()) && expressions[no].callsSpecial)
			? expressions[no].owner : NULL;
	}
	// [Kaori-Chani] features/net-snapshot: whether entry no reads a user variable.
	bool ReadsUserVar(unsigned int no) const
	{
		return (no < expressions.Size()) && expressions[no].readsUserVar;
	}
	// [Kaori-Chani] features/net-snapshot: whether entry no reads as callsMethod says.
	bool CallsMethod(unsigned int no) const
	{
		return (no < expressions.Size()) && expressions[no].callsMethod;
	}
};

extern FStateExpressions StateParams;

// [Doruk-Aksoy] How many line special or script calls have been resolved, for SetParsed.
unsigned int FxActionSpecialResolveCount();

// [Kaori-Chani] features/net-snapshot: how many user-variable reads have been resolved, for
// SetParsed.
unsigned int FxUserVarReadResolveCount();

// [Kaori-Chani] features/net-snapshot: how many method calls and pointer, gametic and
// consoleplayer reads have been resolved, for SetParsed, counted by their resolvers' note.
unsigned int FxMethodCallResolveCount();
void FxNoteMethodCallResolve();

// [Kaori-Chani] features/net-snapshot: the DECORATE name of an action function, for the
// cosmetic classifier's report. Defined with the action function table.
const char *FindFunctionName(actionf_p func);


//==========================================================================
//
// Extra info maintained while defining an actor.
//
//==========================================================================
struct FDropItem;

struct Baggage
{
#ifdef _DEBUG
	FString ClassName;	// This is here so that during debugging the class name can be seen
#endif
	FActorInfo *Info;
	bool DropItemSet;
	bool StateSet;
	int CurrentState;
	int Lumpnum;
	FStateDefinitions statedef;

	FDropItem *DropItemList;

	FScriptPosition ScriptPosition;
};

inline void ResetBaggage (Baggage *bag, const PClass *stateclass)
{
	bag->DropItemList = NULL;
	bag->DropItemSet = false;
	bag->CurrentState = 0;
	bag->StateSet = false;
	bag->statedef.MakeStateDefines(stateclass);
}

//==========================================================================
//
// Action function lookup
//
//==========================================================================

struct AFuncDesc
{
	const char *Name;
	actionf_p Function;
};

AFuncDesc *FindFunction(const char * string);


void ParseStates(FScanner &sc, FActorInfo *actor, AActor *defaults, Baggage &bag);

PSymbolActionFunction *FindGlobalActionFunction(const char *name);

//==========================================================================
//
// Property parser
//
//==========================================================================

FActorInfo *CreateNewActor(const FScriptPosition &sc, FName typeName, FName parentName, bool native);
PClass *DecoDerivedClass(const FScriptPosition &sc, PClass *parent, FName typeName);	// [Doruk-Aksoy] a class of a name already defined is renamed (uzdoom@d819aafcf3)
void SetReplacement(FScanner &sc, FActorInfo *info, FName replaceName);

void HandleActorFlag(FScanner &sc, Baggage &bag, const char *part1, const char *part2, int mod);
void FinishActor(const FScriptPosition &sc, FActorInfo *info, Baggage &bag);
FxExpression *ParseParameter(FScanner &sc, PClass *cls, char type, bool constant);
// [Doruk-Aksoy] Parses an action's argument list into StateParams, returning its index + 1, or 0 when it takes none.
int ParseActionParameters(FScanner &sc, PClass *cls, PSymbolActionFunction *afd, const FString &statestring, int stateCount);


enum 
{
	DEPF_UNUSED,
	DEPF_FIREDAMAGE,
	DEPF_ICEDAMAGE,
	DEPF_LOWGRAVITY,
	DEPF_LONGMELEERANGE,
	DEPF_SHORTMISSILERANGE,
	DEPF_PICKUPFLASH,
	DEPF_QUARTERGRAVITY,
	DEPF_FIRERESIST,
	DEPF_HERETICBOUNCE,
	DEPF_HEXENBOUNCE,
	DEPF_DOOMBOUNCE,
	DEPF_INTERHUBSTRIP,
	DEPF_HIGHERMPROB,	// [Doruk-Aksoy] UZDoom's MBF21 flag, MinMissileChance 160
};

enum
{
	ACMETA_BASE				= 0x83000,
	ACMETA_DropItems,		// Int (index into DropItemList)
	ACMETA_ExplosionDamage,
	ACMETA_ExplosionRadius,
	ACMETA_DontHurtShooter,
	ACMETA_MeleeSound,
	ACMETA_MeleeDamage,
	ACMETA_MissileName,
	ACMETA_MissileHeight,
	ACMETA_Lump,
};


// Types of old style decorations
enum EDefinitionType
{
	DEF_Decoration,
	DEF_BreakableDecoration,
	DEF_Pickup,
	DEF_Projectile,
};

#if defined(_MSC_VER)
#pragma data_seg(".areg$u")
#pragma data_seg(".greg$u")
#pragma data_seg(".mreg$u")
#pragma data_seg()

#define MSVC_ASEG __declspec(allocate(".areg$u"))
#define GCC_ASEG
#define MSVC_PSEG __declspec(allocate(".greg$u"))
#define GCC_PSEG
#define MSVC_MSEG __declspec(allocate(".mreg$u"))
#define GCC_MSEG
#else
#define MSVC_ASEG
// [rc4l] used, or a linker that collects unreferenced data (wasm-ld's --gc-sections) drops entries only the section walk reaches.
#define GCC_ASEG __attribute__((section(SECTION_AREG))) __attribute__((used))
#define MSVC_PSEG
#define GCC_PSEG __attribute__((section(SECTION_GREG))) __attribute__((used))
#define MSVC_MSEG
#define GCC_MSEG __attribute__((section(SECTION_MREG))) __attribute__((used))
#endif


union FPropParam
{
	int i;
	float f;
	const char *s;
};

typedef void (*PropHandler)(AActor *defaults, FActorInfo *info, Baggage &bag, FPropParam *params);

enum ECategory
{
	CAT_PROPERTY,	// Inheritable property
	CAT_INFO		// non-inheritable info (spawn ID, Doomednum, game filter, conversation ID)
};

struct FPropertyInfo
{
	const char *name;
	const char *params;
	const PClass *cls;
	PropHandler Handler;
	int category;
};

struct FVariableInfo
{
	const char *name;
	intptr_t address;
	const PClass *owner;
	zx::actorlayout::MemberBlock block;	// [Doruk-Aksoy] For a member kept off the object: the block its address counts from.
};


FPropertyInfo *FindProperty(const char * string);
FVariableInfo *FindVariable(const char * string, const PClass *cls);
int MatchString (const char *in, const char **strings);


#define DEFINE_PROPERTY_BASE(name, paramlist, clas, cat) \
	static void Handler_##name##_##paramlist##_##clas(A##clas *defaults, FActorInfo *info, Baggage &bag, FPropParam *params); \
	static FPropertyInfo Prop_##name##_##paramlist##_##clas = \
		{ #name, #paramlist, RUNTIME_CLASS(A##clas), (PropHandler)Handler_##name##_##paramlist##_##clas, cat }; \
	MSVC_PSEG FPropertyInfo *infoptr_##name##_##paramlist##_##clas GCC_PSEG = &Prop_##name##_##paramlist##_##clas; \
	static void Handler_##name##_##paramlist##_##clas(A##clas *defaults, FActorInfo *info, Baggage &bag, FPropParam *params)

#define DEFINE_PREFIXED_PROPERTY_BASE(prefix, name, paramlist, clas, cat) \
	static void Handler_##name##_##paramlist##_##clas(A##clas *defaults, FActorInfo *info, Baggage &bag, FPropParam *params); \
	static FPropertyInfo Prop_##name##_##paramlist##_##clas = \
{ #prefix"."#name, #paramlist, RUNTIME_CLASS(A##clas), (PropHandler)Handler_##name##_##paramlist##_##clas, cat }; \
	MSVC_PSEG FPropertyInfo *infoptr_##name##_##paramlist##_##clas GCC_PSEG = &Prop_##name##_##paramlist##_##clas; \
	static void Handler_##name##_##paramlist##_##clas(A##clas *defaults, FActorInfo *info, Baggage &bag, FPropParam *params)


#define DEFINE_PROPERTY(name, paramlist, clas) DEFINE_PROPERTY_BASE(name, paramlist, clas, CAT_PROPERTY)
#define DEFINE_INFO_PROPERTY(name, paramlist, clas) DEFINE_PROPERTY_BASE(name, paramlist, clas, CAT_INFO)

#define DEFINE_CLASS_PROPERTY(name, paramlist, clas) DEFINE_PREFIXED_PROPERTY_BASE(clas, name, paramlist, clas, CAT_PROPERTY)
#define DEFINE_CLASS_PROPERTY_PREFIX(prefix, name, paramlist, clas) DEFINE_PREFIXED_PROPERTY_BASE(prefix, name, paramlist, clas, CAT_PROPERTY)

#define PROP_PARM_COUNT (params[0].i)

#define PROP_STRING_PARM(var, no) \
	const char *var = params[(no)+1].s;

#define PROP_INT_PARM(var, no) \
	int var = params[(no)+1].i;

#define PROP_FLOAT_PARM(var, no) \
	float var = params[(no)+1].f;

#define PROP_FIXED_PARM(var, no) \
	fixed_t var = fixed_t(params[(no)+1].f * double(FRACUNIT));

#define PROP_COLOR_PARM(var, no) \
	int var = params[(no)+1].i== 0? params[(no)+2].i : V_GetColor(NULL, params[(no)+2].s);


#define DEFINE_GLOBAL_VARIABLE(name) \
	static FVariableInfo GlobalDef__##name = { #name, intptr_t(&name), NULL }; \
	MSVC_MSEG FVariableInfo *infoptr_GlobalDef__##name GCC_MSEG = &GlobalDef__##name;

#include "features/actor-layout/memberblocks.h"   // [Doruk-Aksoy] ExtBlock

#define DEFINE_MEMBER_VARIABLE(name, cls) \
	static FVariableInfo GlobalDef__##name = { #name, static_cast<intptr_t>(myoffsetof(cls, name)), RUNTIME_CLASS(cls) }; \
	MSVC_MSEG FVariableInfo *infoptr_GlobalDef__##name GCC_MSEG = &GlobalDef__##name;

// [Doruk-Aksoy] A native member of AActor kept in a block off the actor (features/actor-layout): its offset in Block, which the locator finds for each actor.
#define DEFINE_BLOCK_MEMBER_VARIABLE(name, Block, locator) \
	static FVariableInfo GlobalDef__##name = { #name, static_cast<intptr_t>(myoffsetof(Block, name)), RUNTIME_CLASS(AActor), locator }; \
	MSVC_MSEG FVariableInfo *infoptr_GlobalDef__##name GCC_MSEG = &GlobalDef__##name;

// [Doruk-Aksoy] A native member of AActor kept in its rare-field block, read through AActor::Ext.
#define DEFINE_EXT_MEMBER_VARIABLE(name) DEFINE_BLOCK_MEMBER_VARIABLE(name, ZxActorExt, zx::actorlayout::ExtBlock)

#define DEFINE_MEMBER_VARIABLE_ALIAS(name, alias, cls) \
	static FVariableInfo GlobalDef__##name = { #name, static_cast<intptr_t>(myoffsetof(cls, alias)), RUNTIME_CLASS(cls) }; \
	MSVC_MSEG FVariableInfo *infoptr_GlobalDef__##name GCC_MSEG = &GlobalDef__##name;

	


struct StateCallData
{
	FState *State;
	bool Result;
};

// Macros to handle action functions. These are here so that I don't have to
// change every single use in case the parameters change.
#define DECLARE_ACTION(name) void AF_##name(AActor *self, AActor *stateowner, FState *, int, StateCallData *);
#define DECLARE_ACTION_PARAMS(name) void AFP_##name(AActor *self, AActor *stateowner, FState *, int, StateCallData *);

// This distinction is here so that CALL_ACTION produces errors when trying to
// access a function that requires parameters.
#define DEFINE_ACTION_FUNCTION(cls, name) \
	void AF_##name (AActor *self, AActor *stateowner, FState *, int, StateCallData *); \
	static AFuncDesc info_##cls##_##name = { #name, AF_##name }; \
	MSVC_ASEG AFuncDesc *infoptr_##cls##_##name GCC_ASEG = &info_##cls##_##name; \
	void AF_##name (AActor *self, AActor *stateowner, FState *, int, StateCallData *statecall)

#define DEFINE_ACTION_FUNCTION_PARAMS(cls, name) \
	void AFP_##name (AActor *self, AActor *stateowner, FState *CallingState, int ParameterIndex, StateCallData *statecall); \
	static AFuncDesc info_##cls##_##name = { #name, AFP_##name }; \
	MSVC_ASEG AFuncDesc *infoptr_##cls##_##name GCC_ASEG = &info_##cls##_##name; \
	void AFP_##name (AActor *self, AActor *stateowner, FState *CallingState, int ParameterIndex, StateCallData *statecall)

// [Doruk-Aksoy] Another DECORATE name for a parameterized action function, which takes the same parameters in the same order.
#define DEFINE_ACTION_ALIAS(cls, alias, name) \
	void AFP_##name (AActor *self, AActor *stateowner, FState *CallingState, int ParameterIndex, StateCallData *statecall); \
	static AFuncDesc info_##cls##_##alias = { #alias, AFP_##name }; \
	MSVC_ASEG AFuncDesc *infoptr_##cls##_##alias GCC_ASEG = &info_##cls##_##alias;

#define DECLARE_PARAMINFO AActor *self, AActor *stateowner, FState *CallingState, int ParameterIndex, StateCallData *statecall
#define PUSH_PARAMINFO self, stateowner, CallingState, ParameterIndex, statecall

#define CALL_ACTION(name,self) AF_##name(self, self, NULL, 0, NULL)


int EvalExpressionI (DWORD x, AActor *self);
int EvalExpressionCol (DWORD x, AActor *self);
FSoundID EvalExpressionSnd (DWORD x, AActor *self);
double EvalExpressionF (DWORD x, AActor *self);
fixed_t EvalExpressionFix (DWORD x, AActor *self);
FState *EvalExpressionState (DWORD x, AActor *self);
const PClass *EvalExpressionClass (DWORD x, AActor *self);
FName EvalExpressionName (DWORD x, AActor *self);
FString EvalExpressionString (DWORD x, AActor *self);

#define ACTION_PARAM_START(count)

#define ACTION_PARAM_INT(var, i) \
	int var = EvalExpressionI(ParameterIndex+i, self);
#define ACTION_PARAM_BOOL(var,i) \
	bool var = !!EvalExpressionI(ParameterIndex+i, self);
#define ACTION_PARAM_FIXED(var,i) \
	fixed_t var = EvalExpressionFix(ParameterIndex+i, self);
#define ACTION_PARAM_FLOAT(var,i) \
	float var = float(EvalExpressionF(ParameterIndex+i, self));
#define ACTION_PARAM_DOUBLE(var,i) \
	double var = EvalExpressionF(ParameterIndex+i, self);
#define ACTION_PARAM_CLASS(var,i) \
	const PClass *var = EvalExpressionClass(ParameterIndex+i, self);
#define ACTION_PARAM_STATE(var,i) \
	FState *var = EvalExpressionState(ParameterIndex+i, stateowner);
#define ACTION_PARAM_COLOR(var,i) \
	PalEntry var = EvalExpressionCol(ParameterIndex+i, self);
#define ACTION_PARAM_SOUND(var,i) \
	FSoundID var = EvalExpressionSnd(ParameterIndex+i, self);
#define ACTION_PARAM_STRING(var,i) \
	const FString var##_zxText = EvalExpressionString(ParameterIndex+i, self); \
	const char *var = var##_zxText.GetChars();
#define ACTION_PARAM_NAME(var,i) \
	FName var = EvalExpressionName(ParameterIndex+i, self);
#define ACTION_PARAM_ANGLE(var,i) \
	angle_t var = FLOAT2ANGLE(EvalExpressionF(ParameterIndex+i, self));

// [Doruk-Aksoy] Evaluates its argument once, always, so an action whose result nothing reads still runs the call it wraps.
namespace zx { namespace decorateblocks { void NoteResult(const AActor *self, int result); } }
#define ACTION_SET_RESULT(v) do { const bool zx_result_ = !!(v); if (statecall != NULL) statecall->Result = zx_result_; zx::decorateblocks::NoteResult(self, zx_result_); } while (0)
// [Doruk-Aksoy] A count UZDoom's action returns, which a { } block reads whole and a state chain as nonzero.
#define ACTION_SET_RESULT_INT(n) do { const int zx_count_ = (n); if (statecall != NULL) statecall->Result = zx_count_ != 0; zx::decorateblocks::NoteResult(self, zx_count_); } while (0)

// Checks to see what called the current action function
#define ACTION_CALL_FROM_ACTOR() (CallingState == self->state)
#define ACTION_CALL_FROM_WEAPON() (self->player && CallingState != self->state && statecall == NULL)
#define ACTION_CALL_FROM_INVENTORY() (statecall != NULL)

// [Doruk-Aksoy] features/decorate-methods: where a change a method makes to self runs, a player's own weapon layer read from the action running now.
zx::decoratemethods::ChangeSide ACTION_ChangeSide(AActor *self);
#endif
