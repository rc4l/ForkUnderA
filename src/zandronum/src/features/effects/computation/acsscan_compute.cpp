// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/effects/computation/acsscan_compute.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

namespace zx { namespace effects {

namespace {

// [Doruk-Aksoy] A stack slot's value, when the code pushed it as a literal.
struct Slot { bool known; int32_t value; };

// [Doruk-Aksoy] An unknown slot always holds 0, so two slots match when both fields do.
bool operator==(const Slot &a, const Slot &b)
{
	return a.known == b.known && a.value == b.value;
}

// [Doruk-Aksoy] Where a path goes on from, and its stack there.
struct Path { size_t pc; std::vector<Slot> stack; };

// [Doruk-Aksoy] One path's walk through the module's bytes, false once a read would pass its end.
struct Reader
{
	const uint8_t *data;
	size_t size;
	size_t pc;

	bool Byte(int &out)
	{
		if (pc + 1 > size) return false;
		out = data[pc++];
		return true;
	}

	bool Word(int32_t &out)
	{
		if (pc + 4 > size) return false;
		out = int32_t(uint32_t(data[pc]) | uint32_t(data[pc + 1]) << 8 | uint32_t(data[pc + 2]) << 16 | uint32_t(data[pc + 3]) << 24);
		pc += 4;
		return true;
	}

	bool Skip(size_t n)
	{
		if (pc + n > size) return false;
		pc += n;
		return true;
	}
};

Slot Pop(std::vector<Slot> &stack)
{
	if (stack.empty()) return { false, 0 };
	const Slot s = stack.back();
	stack.pop_back();
	return s;
}

void Drop(std::vector<Slot> &stack, int n)
{
	for (int i = 0; i < n; i++) Pop(stack);
}

void PushUnknown(std::vector<Slot> &stack)
{
	stack.push_back({ false, 0 });
}

bool IsBinary(int op)
{
	return (op >= kAcsAdd && op <= kAcsGe) || (op >= kAcsAndLogical && op <= kAcsEorBitwise)
		|| op == kAcsLShift || op == kAcsRShift || op == kAcsFixedMul || op == kAcsFixedDiv;
}

bool IsUnary(int op)
{
	return op == kAcsNegateLogical || op == kAcsUnaryMinus || op == kAcsNegateBinary;
}

bool IsScriptVarPop(int op)
{
	return op == kAcsAssignScriptVar || op == kAcsAddScriptVar || op == kAcsSubScriptVar
		|| op == kAcsMulScriptVar || op == kAcsDivScriptVar || op == kAcsModScriptVar;
}

bool IsWait(int op)
{
	return op == kAcsSuspend || op == kAcsDelay || op == kAcsDelayDirect || op == kAcsRestart;
}

} // namespace

ScriptScan ComputeScriptScan(const uint8_t *data, size_t size, uint32_t start, bool compressed)
{
	const ScriptScan bounds = { ScriptFault::Bounds, 0 }, complex = { ScriptFault::Complex, 0 };
	// [Doruk-Aksoy] Each p-code's stacks already followed from it, since another stack may give SetActorState another tid.
	std::map<size_t, std::vector<std::vector<Slot>>> seen;
	std::vector<Path> work = { { start, {} } };
	while (!work.empty())
	{
		Path path = work.back();
		work.pop_back();
		Reader r = { data, size, path.pc };
		std::vector<Slot> &stack = path.stack;
		for (bool going = true; going;)
		{
			if (r.pc >= size) return bounds;
			std::vector<std::vector<Slot>> &states = seen[r.pc];
			if (std::find(states.begin(), states.end(), stack) != states.end()) break;
			if (states.size() >= kAcsScanStates || stack.size() > kAcsScanDepth) return complex;
			states.push_back(stack);
			int op = 0;
			if (compressed)
			{
				// [Doruk-Aksoy] One byte, which the check above leaves room for, or two from 240 up.
				op = data[r.pc++];
				int second = 0;
				if (op >= 240 && !r.Byte(second)) return bounds;
				if (op >= 240) op = 240 + ((op - 240) << 8) + second;
			}
			else
			{
				int32_t word = 0;
				if (!r.Word(word)) return bounds;
				op = word;
			}
			int arg = 0;
			int32_t word = 0, target = 0;
			const size_t argSize = compressed ? 1 : 4;
			if (IsWait(op)) return { ScriptFault::Waits, op };
			if (IsBinary(op)) { Drop(stack, 2); PushUnknown(stack); continue; }
			if (IsUnary(op) || op == kAcsTagString || op == kAcsGetCVar) { Drop(stack, 1); PushUnknown(stack); continue; }
			if (IsScriptVarPop(op)) { if (!r.Skip(argSize)) return bounds; Drop(stack, 1); continue; }
			if (op >= kAcsPush2Bytes && op <= kAcsPush5Bytes)
			{
				const int n = op - kAcsPush2Bytes + 2;
				for (int i = 0; i < n; i++) { if (!r.Byte(arg)) return bounds; stack.push_back({ true, arg }); }
				continue;
			}
			switch (op)
			{
			case kAcsNop:
				break;
			case kAcsTerminate:
				going = false;
				break;
			case kAcsPushNumber:
				if (!r.Word(word)) return bounds;
				stack.push_back({ true, word });
				break;
			case kAcsPushByte:
				if (!r.Byte(arg)) return bounds;
				stack.push_back({ true, arg });
				break;
			case kAcsPushBytes:
				if (!r.Byte(arg)) return bounds;
				for (int i = 0; i < arg; i++) { int b = 0; if (!r.Byte(b)) return bounds; stack.push_back({ true, b }); }
				break;
			case kAcsPushScriptVar:
				if (!r.Skip(argSize)) return bounds;
				PushUnknown(stack);
				break;
			case kAcsIncScriptVar:
			case kAcsDecScriptVar:
				if (!r.Skip(argSize)) return bounds;
				break;
			case kAcsDrop:
				Drop(stack, 1);
				break;
			case kAcsDup:
			{
				const Slot top = Pop(stack);
				stack.push_back(top);
				stack.push_back(top);
				break;
			}
			case kAcsSwap:
			{
				const Slot a = Pop(stack), b = Pop(stack);
				stack.push_back(a);
				stack.push_back(b);
				break;
			}
			case kAcsGoto:
				if (!r.Word(target)) return bounds;
				r.pc = size_t(uint32_t(target));
				break;
			case kAcsIfGoto:
			case kAcsIfNotGoto:
				if (!r.Word(target)) return bounds;
				Drop(stack, 1);
				work.push_back({ size_t(uint32_t(target)), stack });
				break;
			case kAcsCaseGoto:
			{
				if (!r.Word(word) || !r.Word(target)) return bounds;
				std::vector<Slot> taken = stack;
				Drop(taken, 1);
				work.push_back({ size_t(uint32_t(target)), taken });
				break;
			}
			case kAcsCaseGotoSorted:
			{
				// [Doruk-Aksoy] The count and table sit at the next 4-byte boundary of the bytes in memory, as RunScript reads them.
				const size_t aligned = size_t(((uintptr_t(data) + r.pc + 3) & ~uintptr_t(3)) - uintptr_t(data));
				if (!r.Skip(aligned - r.pc) || !r.Word(word) || word < 0) return bounds;
				std::vector<Slot> taken = stack;
				Drop(taken, 1);
				for (int32_t i = 0; i < word; i++)
				{
					int32_t value = 0;
					if (!r.Word(value) || !r.Word(target)) return bounds;
					work.push_back({ size_t(uint32_t(target)), taken });
				}
				break;
			}
			case kAcsSetActorState:
			{
				// [Doruk-Aksoy] Its tid, the first of its three arguments, must be the literal 0 that names the activator.
				const Slot tid = stack.size() >= 3 ? stack[stack.size() - 3] : Slot{ false, 0 };
				if (!tid.known || tid.value != 0) return { ScriptFault::OtherActor, op };
				Drop(stack, 3);
				PushUnknown(stack);
				break;
			}
			default:
				return { ScriptFault::Op, op };
			}
		}
	}
	return { ScriptFault::None, 0 };
}

const char *ComputeScriptFaultText(ScriptFault fault)
{
	switch (fault)
	{
	case ScriptFault::Waits: return "waits";
	case ScriptFault::Op: return "runs a p-code effects cannot run";
	case ScriptFault::OtherActor: return "sets the state of an actor other than its activator";
	case ScriptFault::Bounds: return "runs past its module";
	case ScriptFault::Complex: return "branches past what a scan follows";
	case ScriptFault::None: break;
	}
	return "";
}

}} // namespace zx::effects
