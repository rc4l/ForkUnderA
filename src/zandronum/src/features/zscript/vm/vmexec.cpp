// [rc4l] Ported from uzdoom@da81b347eaa009b5a88a1aaf1d4b9406ffacc05f: src/common/scripting/vm/vmexec.cpp, adapted to FUA's object core inside namespace zs.
/*
** vmexec.cpp
**
**
**
**---------------------------------------------------------------------------
**
** Copyright 2009-2016 Marisa Heit
** Copyright 2017-2025 GZDoom Maintainers and Contributors
** Copyright 2025-2026 UZDoom Maintainers and Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Code written prior to 2026 is also licensed under:
**
** SPDX-License-Identifier: BSD-3-Clause
**
**---------------------------------------------------------------------------
**
*/

#include <math.h>
#include <assert.h>
#include "features/zscript/compat/engine.h"
#include "features/zscript/compat/basics.h"
//#include "r_state.h"
#include "features/zscript/vm/vmintern.h"
#include "features/zscript/vm/vmpairs.h"
#include "features/zscript/core/types.h"
#include "features/zscript/computation/calltrace_compute.h"
#include "features/zscript/computation/fixedfield_compute.h"
#include "features/zscript/computation/intwrap_compute.h"

namespace zs {


// THe sprite ID to string cast is game specific so let's do it with a callback to remove the dependency and allow easier reuse.
void (*VM_CastSpriteIDToString)(FString* a, unsigned int b) = [](FString* a, unsigned int b) { a->Format("%d", b); };

// intentionally implemented in a different source file to prevent inlining.
#if 0
void ThrowVMException(VMException *x);
#endif


#define IMPLEMENT_VMEXEC

#if !defined(COMPGOTO) && defined(__GNUC__)
#define COMPGOTO 1
#endif

// [rc4l] A diagnostics build counts the pairs run back to back while fua_zs_countpairs is on; a public build has no check at all.
#ifdef FUA_DIAGNOSTICS
#define COUNTPAIR	do { if (zs::PairCounting) zs::CountPair(pc); } while (0)
#else
#define COUNTPAIR	(void)0
#endif

#if COMPGOTO
#define OP(x)	x
#define NEXTOP	do { pc++; COUNTPAIR; unsigned op = pc->op; a = pc->a; goto *ops[op]; } while(0)
#else
#define OP(x)	case OP_##x
#define NEXTOP	pc++; COUNTPAIR; break
#endif

// [rc4l] Makes frame fr the one the loop runs, with its function's constants and registers.
#define VM_ENTER_FRAME(fr) \
	f = (fr); \
	sfunc = static_cast<VMScriptFunction *>(f->Func); \
	konstd = sfunc->KonstD; \
	konstf = sfunc->KonstF; \
	konsts = sfunc->KonstS; \
	konsta = sfunc->KonstA; \
	f->GetAllRegs(reg.d, reg.f, reg.s, reg.a, reg.param)

// [rc4l] A fused instruction's second half: the instruction after it, which stays in place, run by its own handler with no dispatch.
#define FUSED_THEN(second)	do { pc++; COUNTPAIR; a = pc->a; goto fuse_##second; } while (0)

// [rc4l] ADDA_RK's and ADDI's work, which their fused forms share.
#define ADDA_K		ASSERTA(a); ASSERTA(B); ASSERTKD(C); reg.a[a] = reg.a[B] == NULL ? NULL : (VM_UBYTE *)reg.a[B] + konstd[C]
#define ADD_I		ASSERTD(a); ASSERTD(B); reg.d[a] = ComputeWrapAdd(reg.d[B], Cs)

#define luai_nummod(a,b)        ((a) - floor((a)/(b))*(b))

#define A				(pc[0].a)
#define B				(pc[0].b)
#define C				(pc[0].c)
#define Cs				(pc[0].cs)
#define BC				(pc[0].i16u)
#define BCs				(pc[0].i16)
#define ABCs			(pc[0].i24)
#define JMPOFS(x)		((x)->i24)

#define KC				(konstd[C])
#define RC				(reg.d[C])

#define PA				(reg.a[A])
#define PB				(reg.a[B])

#define ASSERTD(x)		assert((unsigned)(x) < f->NumRegD)
#define ASSERTF(x)		assert((unsigned)(x) < f->NumRegF)
#define ASSERTA(x)		assert((unsigned)(x) < f->NumRegA)
#define ASSERTS(x)		assert((unsigned)(x) < f->NumRegS)

#define ASSERTKD(x)		assert(sfunc != NULL && (unsigned)(x) < sfunc->NumKonstD)
#define ASSERTKF(x)		assert(sfunc != NULL && (unsigned)(x) < sfunc->NumKonstF)
#define ASSERTKA(x)		assert(sfunc != NULL && (unsigned)(x) < sfunc->NumKonstA)
#define ASSERTKS(x)		assert(sfunc != NULL && (unsigned)(x) < sfunc->NumKonstS)

#define CMPJMP(test) \
	if ((test) == (a & CMP_CHECK)) { \
		assert(pc[1].op == OP_JMP); \
		pc += 1 + JMPOFS(pc+1); \
	} else { \
		pc += 1; \
	}

#define GETADDR(a,o,x) \
	if (a == NULL) { ThrowAbortException(x, nullptr); return 0; } \
	ptr = (VM_SBYTE *)a + o

#ifdef NDEBUG
#define WAS_NDEBUG 1
#else
#define WAS_NDEBUG 0
#endif

#if WAS_NDEBUG
#undef NDEBUG
#endif
#undef assert
#include <assert.h>
struct VMExec_Checked
{
#include "features/zscript/vm/vmexec.h"
};
#if WAS_NDEBUG
#define NDEBUG
#endif

#if !WAS_NDEBUG
#define NDEBUG
#endif
#undef assert
#include <assert.h>
struct VMExec_Unchecked
{
#include "features/zscript/vm/vmexec.h"
};
#if !WAS_NDEBUG
#undef NDEBUG
#endif
#undef assert
#include <assert.h>

int (*VMExec)(VMFunction *func, VMValue *params, int numparams, VMReturn *ret, int numret) =
#ifdef NDEBUG
VMExec_Unchecked::Exec
#else
VMExec_Checked::Exec
#endif
;

// Note: If the VM is being used in multiple threads, this should be declared as thread_local.
// ZDoom doesn't need this at the moment so this is disabled.

thread_local VMFrameStack GlobalVMStack;


//===========================================================================
//
// VMSelectEngine
//
// Selects the VM engine, either checked or unchecked. Default will decide
// based on the NDEBUG preprocessor definition.
//
//===========================================================================

void VMSelectEngine(EVMEngine engine)
{
	switch (engine)
	{
	case VMEngine_Default:
#ifdef NDEBUG
		VMExec = VMExec_Unchecked::Exec;
#else
#endif
		VMExec = VMExec_Checked::Exec;
		break;
	case VMEngine_Unchecked:
		VMExec = VMExec_Unchecked::Exec;
		break;
	case VMEngine_Checked:
		VMExec = VMExec_Checked::Exec;
		break;
	}
}

#ifndef NDEBUG
// [rc4l] FUA's DObject carries no magic number, so an object passes when its class is one the registry holds.
static bool IsRegisteredObject(DObject *obj)
{
	const PClass *cls = obj->GetClass();
	return cls != nullptr && cls->ClassIndex < PClass::m_Types.Size() && PClass::m_Types[cls->ClassIndex] == cls;
}

bool AssertObject(void * ob)
{
	auto obj = (DObject*)ob;
	if (obj == nullptr) return true;
#ifdef _MSC_VER
	__try
	{
		return IsRegisteredObject(obj);
	}
	__except (1)
	{
		return false;
	}
#else
	// No SEH on non-Microsoft compilers. :(
	return IsRegisteredObject(obj);
#endif
}
#endif


} // namespace zs