// [rc4l] Ported from uzdoom@da81b347eaa009b5a88a1aaf1d4b9406ffacc05f: src/common/scripting/vm/vmframe.cpp, adapted to FUA's object core inside namespace zs.
/*
** vmframe.cpp
**
**
**
**---------------------------------------------------------------------------
**
** Copyright 2009-2016 Marisa Heit
** Copyright 2016 Christoph Oelckers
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

#include <new>
#include "features/zscript/compat/objects.h"
#include "features/zscript/compat/printf.h"
#include "v_text.h"
#include "features/zscript/compat/engine.h"

#include "features/zscript/vm/vmintern.h"
#include "features/zscript/core/types.h"
#include "features/zscript/compat/jit.h"
#include "features/zscript/computation/blocklayout_compute.h"

namespace zs {

#ifdef HAVE_VM_JIT
#ifdef __DragonFly__
CUSTOM_CVAR(Bool, vm_jit, false, CVAR_NOINITCALL)
#else
CUSTOM_CVAR(Bool, vm_jit, true, CVAR_NOINITCALL)
#endif
{
	Printf("You must restart " GAMENAME " for this change to take effect.\n");
	Printf("This cvar is currently not saved. You must specify it on the command line.");
}
CUSTOM_CVAR(Bool, vm_jit_aot, true, CVAR_NOINITCALL)
{
	Printf("You must restart " GAMENAME " for this change to take effect.\n");
	Printf("This cvar is currently not saved. You must specify it on the command line.");
}
#else
FString JitCaptureStackTrace(int framesToSkip, bool includeNativeFrames, int maxFrames) { return FString(); }
void JitRelease() {}
#endif


#if 0
IMPLEMENT_CLASS(VMException, false, false)
#endif

TArray<VMFunction *> VMFunction::AllFunctions;

// Creates the register type list for a function.
// Native functions only need this to assert their parameters in debug mode, script functions use this to load their registers from the VMValues.
void VMFunction::CreateRegUse()
{
#ifdef NDEBUG
	if (VarFlags & VARF_Native) return;	// we do not need this for native functions in release builds.
#endif
	int count = 0;
	if (!Proto)
	{
		//if (RegTypes) return;
		//Printf(TEXTCOLOR_ORANGE "Function without prototype needs register info manually set: %s\n", PrintableName);
		return;
	}
	assert(Proto->isPrototype());

	for (auto arg : Proto->ArgumentTypes)
	{
		count += arg? arg->GetRegCount() : 1;
	}
	uint8_t *regp;
	RegTypes = regp = (uint8_t*)ClassDataAllocator.Alloc(count);
	count = 0;
	for (unsigned i = 0; i < Proto->ArgumentTypes.Size(); i++)
	{
		auto arg = Proto->ArgumentTypes[i];
		auto flg = ArgFlags.Size() > i ? ArgFlags[i] : 0;
		if (arg == nullptr)
		{
			// Marker for start of varargs.
			*regp++ = REGT_NIL;
		}
		else if ((flg & VARF_Out) && !arg->isPointer())
		{
			*regp++ = REGT_POINTER;
		}
		else for (int j = 0; j < arg->GetRegCount(); j++)
		{
			*regp++ = arg->GetRegType();
		}
	}
}

VMScriptFunction::VMScriptFunction(FName name)
{
	Name = name;
	LineInfo = nullptr;
	Code = NULL;
	KonstD = NULL;
	KonstF = NULL;
	KonstS = NULL;
	KonstA = NULL;
	LineInfoCount = 0;
	ExtraSpace = 0;
	CodeSize = 0;
	NumRegD = 0;
	NumRegF = 0;
	NumRegS = 0;
	NumRegA = 0;
	NumKonstD = 0;
	NumKonstF = 0;
	NumKonstS = 0;
	NumKonstA = 0;
	MaxParam = 0;
	NumArgs = 0;
	ScriptCall = &VMScriptFunction::FirstScriptCall;
}

VMScriptFunction::~VMScriptFunction()
{
	if (Code != NULL)
	{
		if (KonstS != NULL)
		{
			for (int i = 0; i < NumKonstS; ++i)
			{
				KonstS[i].~FString();
			}
		}
	}
}

void VMScriptFunction::Alloc(int numops, int numkonstd, int numkonstf, int numkonsts, int numkonsta, int numlinenumbers)
{
	assert(Code == NULL);
	assert(numops > 0);
	assert(numkonstd >= 0 && numkonstd <= 65535);
	assert(numkonstf >= 0 && numkonstf <= 65535);
	assert(numkonsts >= 0 && numkonsts <= 65535);
	assert(numkonsta >= 0 && numkonsta <= 65535);
	assert(numlinenumbers >= 0 && numlinenumbers <= 65535);
	// [rc4l] Each part starts on its own alignment, where UZDoom packs them and leaves the doubles and pointers after an odd count of instructions misaligned.
	const BlockPart parts[] =
	{
		{ size_t(numops), sizeof(VMOP), alignof(VMOP) },
		{ size_t(numlinenumbers), sizeof(FStatementInfo), alignof(FStatementInfo) },
		{ size_t(numkonstd), sizeof(int), alignof(int) },
		{ size_t(numkonstf), sizeof(double), alignof(double) },
		{ size_t(numkonsts), sizeof(FString), alignof(FString) },
		{ size_t(numkonsta), sizeof(FVoidObj), alignof(FVoidObj) },
	};
	size_t at[6];
	uint8_t *mem = (uint8_t *)ClassDataAllocator.Alloc(ComputeBlockLayout(parts, 6, at));
	Code = (VMOP *)(mem + at[0]);
	LineInfo = numlinenumbers > 0 ? (FStatementInfo *)(mem + at[1]) : nullptr;
	LineInfoCount = numlinenumbers;
	KonstD = numkonstd > 0 ? (int *)(mem + at[2]) : nullptr;
	KonstF = numkonstf > 0 ? (double *)(mem + at[3]) : nullptr;
	KonstS = numkonsts > 0 ? (FString *)(mem + at[4]) : nullptr;
	for (int i = 0; i < numkonsts; ++i)
	{
		::new(&KonstS[i]) FString;
	}
	KonstA = numkonsta > 0 ? (FVoidObj *)(mem + at[5]) : nullptr;
	CodeSize = numops;
	NumKonstD = numkonstd;
	NumKonstF = numkonstf;
	NumKonstS = numkonsts;
	NumKonstA = numkonsta;
}

void VMScriptFunction::InitExtra(void *addr)
{
	char *caddr = (char*)addr;

	for (auto tao : SpecialInits)
	{
		tao.first->InitializeValue(caddr + tao.second, nullptr);
	}
}

void VMScriptFunction::DestroyExtra(void *addr)
{
	char *caddr = (char*)addr;

	for (auto tao : SpecialInits)
	{
		tao.first->DestroyValue(caddr + tao.second);
	}
}

int VMScriptFunction::AllocExtraStack(PType *type)
{
	int address = ((ExtraSpace + type->Align - 1) / type->Align) * type->Align;
	ExtraSpace = address + type->Size;
	type->SetDefaultValue(nullptr, address, &SpecialInits);
	return address;
}

int VMScriptFunction::PCToLine(const VMOP *pc)
{
	int PCIndex = int(pc - Code);
	if (LineInfoCount == 1) return LineInfo[0].LineNumber;
	unsigned MaxIdx = 0;
	for (unsigned i = 1; i < LineInfoCount; i++)
	{
		if (LineInfo[i].InstructionIndex > PCIndex)
		{
			return LineInfo[i - 1].LineNumber;
		}
		if (LineInfo[i].InstructionIndex > LineInfo[MaxIdx].InstructionIndex)
		{
			MaxIdx = i;
		}
	}
	if (PCIndex < CodeSize)
	{
		return LineInfo[MaxIdx].LineNumber;
	}
	return -1;
}

TArray<VMLocalVariable> VMScriptFunction::GetLocalVariableBlocksAt(const VMOP *pc)
{
	TArray<VMLocalVariable> ret;
	// LocalVariableBlocks should already be sorted by start address.
	std::vector<std::pair<const VMOP*, const VMOP*>> ranges;
	for (auto &block : LocalVariableBlocks)
	{
		if (pc >= block.first.first && pc < block.first.second)
		{
			ranges.push_back(block.first);
			for (auto &var : block.second)
			{
				ret.Push(var);
			}
		}
	}
	return ret;
}

static bool CanJit(VMScriptFunction *func)
{
	// Asmjit has a 256 register limit. Stay safely away from it as the jit compiler uses a few for temporaries as well.
	// Any function exceeding the limit will use the VM - a fair punishment to someone for writing a function so bloated ;)

	if(func->blockJit) return false;

	int maxregs = 200;
	if (func->NumRegA + func->NumRegD + func->NumRegF + func->NumRegS < maxregs)
		return true;

	Printf(TEXTCOLOR_ORANGE "%s is using too many registers (%d of max %d)! Function will not use native code.\n", func->PrintableName, func->NumRegA + func->NumRegD + func->NumRegF + func->NumRegS, maxregs);

	return false;
}

void VMScriptFunction::JitCompile()
{
	if(!(VarFlags & VARF_Abstract))
	{
	#ifdef HAVE_VM_JIT
		if (vm_jit && CanJit(this))
		{
			ScriptCall = ::JitCompile(this);
			if (!ScriptCall)
				ScriptCall = VMExec;
		}
		else
	#endif // HAVE_VM_JIT
		{
			ScriptCall = VMExec;
		}
	}
}

int VMScriptFunction::FirstScriptCall(VMFunction *func, VMValue *params, int numparams, VMReturn *ret, int numret)
{
	// [Player701] Check that we aren't trying to call an abstract function.
	// This shouldn't happen normally, but if it does, let's catch this explicitly
	// rather than let GZDoom crash.
	if (func->VarFlags & VARF_Abstract)
	{
		ThrowAbortException(X_OTHER, "attempt to call abstract function %s.", func->PrintableName);
	}

	static_cast<VMScriptFunction*>(func)->JitCompile();

	return func->ScriptCall(func, params, numparams, ret, numret);
}

int VMNativeFunction::NativeScriptCall(VMFunction *func, VMValue *params, int numparams, VMReturn *returns, int numret)
{
	try
	{
		numret = static_cast<VMNativeFunction *>(func)->NativeCall(VM_INVOKE(params, numparams, returns, numret, func->RegTypes));

		return numret;
	}
	catch (CVMAbortException &err)
	{
		err.MaybePrintMessage();
		err.stacktrace.AppendFormat("Called from %s\n", func->PrintableName);
		throw;
	}
}

//===========================================================================
//
// VMFrame :: InitRegS
//
// Initialize the string registers of a newly-allocated VMFrame.
//
//===========================================================================

void VMFrame::InitRegS()
{
	FString *regs = GetRegS();
	for (int i = 0; i < NumRegS; ++i)
	{
		::new(&regs[i]) FString;
	}
}

//===========================================================================
//
// VMFrameStack - Constructor
//
//===========================================================================

VMFrameStack::VMFrameStack()
{
	Blocks = NULL;
	UnusedBlocks = NULL;
}

//===========================================================================
//
// VMFrameStack - Destructor
//
//===========================================================================

VMFrameStack::~VMFrameStack()
{
	while (PopFrame() != NULL)
	{ }
	if (Blocks != NULL)
	{
		BlockHeader *block, *next;
		for (block = Blocks; block != NULL; block = next)
		{
			next = block->NextBlock;
			delete[] (VM_UBYTE *)block;
		}
		Blocks = NULL;
	}
	if (UnusedBlocks != NULL)
	{
		BlockHeader *block, *next;
		for (block = UnusedBlocks; block != NULL; block = next)
		{
			next = block->NextBlock;
			delete[] (VM_UBYTE *)block;
		}
		UnusedBlocks = NULL;
	}
}

//===========================================================================
//
// VMFrameStack :: NewBlock
//
// [rc4l] Makes a block with room for a frame of size bytes the top block, reusing an unused one that is big enough.
//
//===========================================================================

VMFrameStack::BlockHeader *VMFrameStack::NewBlock(int size)
{
	BlockHeader *block, **blockp;
	int blocksize = ((sizeof(BlockHeader) + 15) & ~15) + size;
	if (blocksize < BLOCK_SIZE)
	{
		blocksize = BLOCK_SIZE;
	}
	// [rc4l] The search advances blockp too, or taking a block drops every unused block before it.
	for (blockp = &UnusedBlocks; (block = *blockp) != NULL; blockp = &block->NextBlock)
	{
		if (block->BlockSize >= blocksize)
		{
			break;
		}
	}
	if (block != NULL)
	{
		*blockp = block->NextBlock;
	}
	else
	{
		block = (BlockHeader *)new VM_UBYTE[blocksize];
		block->BlockSize = blocksize;
	}
	block->InitFreeSpace();
	block->LastFrame = NULL;
	block->NextBlock = Blocks;
	Blocks = block;
	return block;
}

//===========================================================================
//
// VMFrameStack :: PopBlock
//
// [rc4l] Finishes popping a frame whose parent is not in the top block: the stack empties, or the top block goes to the unused list.
//
//===========================================================================

VMFrame *VMFrameStack::PopBlock(VMFrame *parent)
{
	if (parent == NULL)
	{
		// Popping the last frame off the stack.
		assert(Blocks->NextBlock == NULL);
		Blocks->LastFrame = NULL;
		Blocks->InitFreeSpace();
		return NULL;
	}
	BlockHeader *next = Blocks->NextBlock;
	assert(next != NULL);
	assert((VM_UBYTE *)parent >= (VM_UBYTE *)next && (VM_UBYTE *)parent < (VM_UBYTE *)next + next->BlockSize);
	Blocks->NextBlock = UnusedBlocks;
	UnusedBlocks = Blocks;
	Blocks = next;
	return parent;
}

//===========================================================================
// Templates for calling ZScript from C++ with type checks

void VMCheckParamCount(VMFunction* func, int retcount, int argcount)
{
	if (func->Proto->ReturnTypes.SSize() != retcount)
		I_FatalError("Incorrect return value passed to %s", func->PrintableName);
	if (func->Proto->ArgumentTypes.SSize() != argcount)
		I_FatalError("Incorrect parameter count passed to %s", func->PrintableName);
}

template<> void VMCheckParam<int>(VMFunction* func, int index)
{
	if (!func->Proto->ArgumentTypes[index]->isIntCompatible())
		I_FatalError("%s argument %d is not an integer", func->PrintableName, index);
}

template<> void VMCheckParam<double>(VMFunction* func, int index)
{
	if (func->Proto->ArgumentTypes[index] != TypeFloat64)
		I_FatalError("%s argument %d is not a double", func->PrintableName, index);
}

template<> void VMCheckParam<DVector2>(VMFunction* func, int index)
{
	if (func->Proto->ArgumentTypes[index] != TypeVector2)
		I_FatalError("%s argument %d is not a vector2", func->PrintableName, index);
}

template<> void VMCheckParam<DVector3>(VMFunction* func, int index)
{
	if (func->Proto->ArgumentTypes[index] != TypeVector3)
		I_FatalError("%s argument %d is not a vector3", func->PrintableName, index);
}

template<> void VMCheckParam<DVector4>(VMFunction* func, int index)
{
	if (func->Proto->ArgumentTypes[index] != TypeVector4)
		I_FatalError("%s argument %d is not a vector4", func->PrintableName, index);
}

template<> void VMCheckParam<DQuaternion>(VMFunction* func, int index)
{
	if (func->Proto->ArgumentTypes[index] != TypeQuaternion)
		I_FatalError("%s argument %d is not a quat", func->PrintableName, index);
}

template<> void VMCheckParam<FString>(VMFunction* func, int index)
{
	if (func->Proto->ArgumentTypes[index] != TypeString)
		I_FatalError("%s argument %d is not a string", func->PrintableName, index);
}

template<> void VMCheckParam<DObject*>(VMFunction* func, int index)
{
	if (!func->Proto->ArgumentTypes[index]->isObjectPointer())
		I_FatalError("%s argument %d is not an object", func->PrintableName, index);
}

template<> void VMCheckReturn<void>(VMFunction* func, int index)
{
}

template<> void VMCheckReturn<int>(VMFunction* func, int index)
{
	if (!func->Proto->ReturnTypes[index]->isIntCompatible())
		I_FatalError("%s return value %d is not an integer", func->PrintableName, index);
}

template<> void VMCheckReturn<double>(VMFunction* func, int index)
{
	if (func->Proto->ReturnTypes[index] != TypeFloat64)
		I_FatalError("%s return value %d is not a double", func->PrintableName, index);
}

template<> void VMCheckReturn<DVector2>(VMFunction* func, int index)
{
	if (func->Proto->ReturnTypes[index] != TypeVector2)
		I_FatalError("%s return value %d is not a vector2", func->PrintableName, index);
}

template<> void VMCheckReturn<DVector3>(VMFunction* func, int index)
{
	if (func->Proto->ReturnTypes[index] != TypeVector3)
		I_FatalError("%s return value %d is not a vector3", func->PrintableName, index);
}

template<> void VMCheckReturn<DVector4>(VMFunction* func, int index)
{
	if (func->Proto->ReturnTypes[index] != TypeVector4)
		I_FatalError("%s return value %d is not a vector4", func->PrintableName, index);
}

template<> void VMCheckReturn<DQuaternion>(VMFunction* func, int index)
{
	if (func->Proto->ReturnTypes[index] != TypeQuaternion)
		I_FatalError("%s return value %d is not a quat", func->PrintableName, index);
}

template<> void VMCheckReturn<FString>(VMFunction* func, int index)
{
	if (func->Proto->ReturnTypes[index] != TypeString)
		I_FatalError("%s return value %d is not a string", func->PrintableName, index);
}

template<> void VMCheckReturn<DObject*>(VMFunction* func, int index)
{
	if (!func->Proto->ReturnTypes[index]->isObjectPointer())
		I_FatalError("%s return value %d is not an object", func->PrintableName, index);
}

void VMCallCheckResult(VMFunction* func, VMValue* params, int numparams, VMReturn* results, int numresults)
{
	int retval = VMCall(func, params, numparams, results, numresults);
	if (retval != numresults)
		I_FatalError("%s did not return the expected number of results", func->PrintableName);
}

//===========================================================================
//
// VMFrameStack :: Call
//
// Calls a function, either native or scripted. If an exception occurs while
// executing, the stack is cleaned up. If trap is non-NULL, it is set to the
// VMException that was caught and the return value is negative. Otherwise,
// any caught exceptions will be rethrown. Under normal termination, the
// return value is the number of results from the function.
//
//===========================================================================

int VMCall(VMFunction *func, VMValue *params, int numparams, VMReturn *results, int numresults/*, VMException **trap*/)
{
#if 0
	try
#endif
	{
		if (func->VarFlags & VARF_Native)
		{
			return static_cast<VMNativeFunction *>(func)->NativeCall(VM_INVOKE(params, numparams, results, numresults, func->RegTypes));
		}
		else
		{
			auto code = static_cast<VMScriptFunction *>(func)->Code;
			// handle empty functions consisting of a single return explicitly so that empty virtual callbacks do not need to set up an entire VM frame.
			// code cann be null here in case of some non-fatal DECORATE errors.
			if (code == nullptr || code->word == (0x00808000|OP_RET))
			{
				return 0;
			}
			else if (code->word == (0x00048000|OP_RET))
			{
				if (numresults == 0) return 0;
				results[0].SetInt(static_cast<VMScriptFunction *>(func)->KonstD[0]);
				return 1;
			}
			else
			{
				auto sfunc = static_cast<VMScriptFunction *>(func);
				return sfunc->ScriptCall(sfunc, params, numparams, results, numresults);
			}
		}
	}
#if 0
	catch (VMException *exception)
	{
		if (trap != NULL)
		{
			*trap = exception;
			return -1;
		}
		throw;
	}
#endif
}

int VMCallWithDefaults(VMFunction *func, TArray<VMValue> &params, VMReturn *results, int numresults/*, VMException **trap = NULL*/)
{
	if (func->DefaultArgs.Size() > params.Size())
	{
		auto oldp = params.Size();
		params.Resize(func->DefaultArgs.Size());
		for (unsigned i = oldp; i < params.Size(); i++)
		{
			params[i] = func->DefaultArgs[i];
		}
	}
	return VMCall(func, params.Data(), params.Size(), results, numresults);
}


// Exception stuff for the VM is intentionally placed there, because having this in vmexec.cpp would subject it to inlining
// which we do not want because it increases the local stack requirements of Exec which are already too high.
FString CVMAbortException::stacktrace;

CVMAbortException::CVMAbortException(EVMAbortException reason, const char *moreinfo, va_list ap)
{
	SetMessage("VM execution aborted: ");
	switch (reason)
	{
	case X_READ_NIL:
		AppendMessage("tried to read from address zero.");
		break;

	case X_WRITE_NIL:
		AppendMessage("tried to write to address zero.");
		break;

	case X_TOO_MANY_TRIES:
		AppendMessage("too many try-catch blocks.");
		break;

	case X_ARRAY_OUT_OF_BOUNDS:
		AppendMessage("array access out of bounds.");
		break;

	case X_DIVISION_BY_ZERO:
		AppendMessage("division by zero.");
		break;

	case X_BAD_SELF:
		AppendMessage("invalid self pointer.");
		break;

	case X_FORMAT_ERROR:
		AppendMessage("string format failed.");
		break;

	case X_OTHER:
		// no prepended message.
		break;

	default:
	{
		size_t len = strlen(m_Message);
		mysnprintf(m_Message + len, MAX_ERRORTEXT - len, "Unknown reason %d", reason);
		break;
	}
	}
	if (moreinfo != nullptr)
	{
		// [Player701] avoid double space
		if (reason != X_OTHER)
		{
			AppendMessage(" ");
		}
		size_t len = strlen(m_Message);
		myvsnprintf(m_Message + len, MAX_ERRORTEXT - len, moreinfo, ap);
	}

	if (vm_jit)
		stacktrace = JitCaptureStackTrace(1, false);
	else
		stacktrace = "";
}

// Print this only once on the first catch block.
void CVMAbortException::MaybePrintMessage()
{
	auto m = GetMessage();
	if (m != nullptr)
	{
		Printf(static_cast<PrintFlag>(PRINT_NONOTIFY | PRINT_BOLD), TEXTCOLOR_RED "%s\n", m);
		SetMessage("");
	}
}


[[noreturn]] void ThrowAbortException(EVMAbortException reason, const char *moreinfo, ...)
{
	va_list ap;
	va_start(ap, moreinfo);
	CVMAbortException err(reason, moreinfo, ap);
	throw err;
}

[[noreturn]] void ThrowAbortException(VMScriptFunction *sfunc, VMOP *line, EVMAbortException reason, const char *moreinfo, ...)
{
	va_list ap;
	va_start(ap, moreinfo);

	CVMAbortException err(reason, moreinfo, ap);

	err.stacktrace.AppendFormat("Called from %s at %s, line %d\n", sfunc->PrintableName, sfunc->SourceFileName.GetChars(), sfunc->PCToLine(line));
	throw err;
}

DEFINE_ACTION_FUNCTION(DObject, ThrowAbortException)
{
	PARAM_PROLOGUE;
	FString s = FStringFormat(VM_ARGS_NAMES);
	ThrowAbortException(X_OTHER, s.GetChars());
}

[[noreturn]] void NullParam(const char *varname)
{
	ThrowAbortException(X_READ_NIL, "In function parameter %s", varname);
}

#if 0
void ThrowVMException(VMException *x)
{
	throw x;
}
#endif


void ClearGlobalVMStack()
{
	while (GlobalVMStack.PopFrame() != nullptr)
	{
	}
}





} // namespace zs