/*
** thingdef_states.cpp
**
** Actor definitions - the state parser
**
**---------------------------------------------------------------------------
** Copyright 2002-2007 Christoph Oelckers
** Copyright 2004-2007 Randy Heit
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
** 4. When not used as part of ZDoom or a ZDoom derivative, this code will be
**    covered by the terms of the GNU General Public License as published by
**    the Free Software Foundation; either version 2 of the License, or (at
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

#include "actor.h"
#include "info.h"
#include "sc_man.h"
#include "tarray.h"
#include "templates.h"
#include "cmdlib.h"
#include "p_lnspec.h"
#include "a_action.h"
#include "p_local.h"
#include "v_palette.h"
#include "doomerrors.h"
#include "thingdef.h"
#include "a_sharedglobal.h"
#include "s_sound.h"
#include "i_system.h"
#include "colormatcher.h"
#include "thingdef_exp.h"
#include "features/decorate-uzdoom/decorateexpr.h"
#include "features/decorate-uzdoom/computation/stateusage_compute.h"
#include "features/decorate-blocks/blocks.h"
#include "features/decorate-methods/methods.h"
#include "a_pickups.h"
#include "version.h"
#include "templates.h"
#include "features/subtic/computation/subtic_compute.h"

//==========================================================================
//***
// PrepareStateParameters
// creates an empty parameter list for a parameterized function call
//
//==========================================================================
int PrepareStateParameters(FState * state, int numparams, const PClass *cls)
{
	int paramindex=StateParams.Reserve(numparams, cls);
	state->ParameterIndex = paramindex+1;
	return paramindex;
}

//==========================================================================
//***
// DoActionSpecials
// handles action specials as code pointers
//
//==========================================================================
bool DoActionSpecials(FScanner &sc, FState & state, Baggage &bag)
{
	int i;
	int min_args, max_args;
	FString specname = sc.String;

	int special = P_FindLineSpecial(sc.String, &min_args, &max_args);

	if (special > 0 && min_args >= 0)
	{

		int paramindex=PrepareStateParameters(&state, 6, bag.Info->Class);

		StateParams.Set(paramindex, new FxConstant(special, sc));

		// Make this consistent with all other parameter parsing
		if (sc.CheckToken('('))
		{
			for (i = 0; i < 5;)
			{
				const unsigned int specialsBefore = FxActionSpecialResolveCount();
				const unsigned int userVarsBefore = FxUserVarReadResolveCount();	// [Kaori-Chani]
				const unsigned int methodsBefore = FxMethodCallResolveCount();	// [Kaori-Chani]
				StateParams.SetParsed(paramindex+i+1, ParseExpression (sc, bag.Info->Class),
					specialsBefore, userVarsBefore, methodsBefore);
				i++;
				if (!sc.CheckToken (',')) break;
			}
			sc.MustGetToken (')');
		}
		else i=0;

		if (i < min_args)
		{
			sc.ScriptError ("Too few arguments to %s", specname.GetChars());
		}
		if (i > max_args)
		{
			sc.ScriptError ("Too many arguments to %s", specname.GetChars());
		}

		state.SetAction(FindGlobalActionFunction("A_CallSpecial"), false);
		return true;
	}
	return false;
}

//==========================================================================
//
// ParseActionParameters
// [Doruk-Aksoy] An action function's parameters, after its name, for a frame or a call in a { } block (features/decorate-blocks).
//
//==========================================================================

int ParseActionParameters(FScanner &sc, PClass *cls, PSymbolActionFunction *afd, const FString &statestring, int stateCount)
{
	if (afd->Arguments.IsEmpty())
	{
		// [rc4l] uzdoom@320fb9aec -- accept an EMPTY parameter list on a function that
		// takes none, so DECORATE written for later GZDoom ("A_Scream()") parses here.
		// Passing an actual parameter is still an error. Upstream made this change inside
		// ParseFunctionParameters(), which our pre-VM parser does not have; the parsing
		// is inline here, so the same rule is expressed against the scanner directly.
		sc.MustGetString();
		if (sc.Compare("("))
		{
			if (!sc.CheckString(")"))
			{
				sc.ScriptError("You cannot pass parameters to '%s'\n", afd->SymbolName.GetChars());
			}
		}
		else
		{
			sc.UnGet();
		}
		return 0;
	}

	const char *params = afd->Arguments.GetChars();
	int numparams = (int)afd->Arguments.Len();

	if (!islower(*params))
	{
		sc.MustGetStringName("(");
	}
	else if (!sc.CheckString("("))
	{
		return afd->defaultparameterindex+1;
	}

	int paramindex = StateParams.Reserve(numparams, cls);
	const int parameterIndex = paramindex+1;
	int paramstart = paramindex;
	bool varargs = params[numparams - 1] == '+';
	int varargcount = 0;

	if (varargs)
	{
		paramindex++;
	}
	else if (afd->defaultparameterindex > -1)
	{
		StateParams.Copy(paramindex, afd->defaultparameterindex, int(afd->Arguments.Len()));
	}

	while (*params)
	{
		FxExpression *x;
		const unsigned int specialsBefore = FxActionSpecialResolveCount();
		const unsigned int userVarsBefore = FxUserVarReadResolveCount();	// [Kaori-Chani]
		const unsigned int methodsBefore = FxMethodCallResolveCount();	// [Kaori-Chani]
		if ((*params == 'l' || *params == 'L') && sc.CheckNumber())
		{
			// Special case: State label as an offset
			if (sc.Number > 0 && statestring.Len() > 1)
			{
				sc.ScriptError("You cannot use state jumps commands with a jump offset on multistate definitions\n");
			}

			int v=sc.Number;
			if (v<0)
			{
				sc.ScriptError("Negative jump offsets are not allowed");
			}

			if (v > 0)
			{
				x = new FxStateByIndex(stateCount + v, sc);
			}
			else
			{
				x = new FxConstant((FState*)NULL, sc);
			}
		}
		else
		{
			// Use the generic parameter parser for everything else
			x = ParseParameter(sc, cls, *params, false);
		}
		StateParams.SetParsed(paramindex++, x, specialsBefore, userVarsBefore, methodsBefore);
		params++;
		if (varargs)
		{
			varargcount++;
		}
		if (*params)
		{
			if (*params == '+')
			{
				if (sc.CheckString(")"))
				{
					StateParams.Set(paramstart, new FxConstant(varargcount, sc));
					return parameterIndex;
				}
				params--;
				StateParams.Reserve(1, cls);
			}
			else if ((islower(*params) || *params=='!') && sc.CheckString(")"))
			{
				return parameterIndex;
			}
			sc.MustGetStringName (",");
		}
	}
	sc.MustGetStringName(")");
	return parameterIndex;
}

//==========================================================================
//***
// Reads a state label that may contain '.'s.
// processes a state block
//
//==========================================================================
static FString ParseStateString(FScanner &sc)
{
	FString statestring;

	sc.MustGetString();
	statestring = sc.String;
	if (sc.CheckString("::"))
	{
		sc.MustGetString ();
		statestring << "::" << sc.String;
	}
	while (sc.CheckString ("."))
	{
		sc.MustGetString ();
		statestring << "." << sc.String;
	}
	return statestring;
}

//==========================================================================
//***
// ParseStates
// parses a state block
//
//==========================================================================
void ParseStates(FScanner &sc, FActorInfo * actor, AActor * defaults, Baggage &bag)
{
	FString statestring;
	FState state;
	char lastsprite[5]="";

	// [Doruk-Aksoy] uzdoom@62afe5f0a9: States(Actor, Overlay, Weapon, Item) names who the block's states run for, else the class's default does.
	using namespace zx::decorateuzdoom;
	const PClass *cls = actor->Class;
	int use = ComputeDefaultStateUse(cls->IsDescendantOf(RUNTIME_CLASS(AWeapon)), cls->IsDescendantOf(RUNTIME_CLASS(ACustomInventory)));
	if (sc.CheckString("("))
	{
		use = 0;
		do
		{
			sc.MustGetString();
			const int named = ComputeStateQualifier(sc.String);
			if (named == 0)
				sc.ScriptError("Unknown state block qualifier %s", sc.String);
			use |= named;
		} while (sc.CheckString(","));
		sc.MustGetStringName(")");
	}
	struct ParsingUse
	{
		explicit ParsingUse(bool ambiguous) { StateParams.SetParsingSelfAmbiguous(ambiguous); }
		~ParsingUse() { StateParams.SetParsingSelfAmbiguous(false); }
	} parsingUse(ComputeSelfAmbiguous(use));

	sc.MustGetStringName ("{");
	sc.SetEscape(false);	// disable escape sequences in the state parser
	while (!sc.CheckString ("}") && !sc.End)
	{
		memset(&state,0,sizeof(state));
		statestring = ParseStateString(sc);
		if (!statestring.CompareNoCase("GOTO"))
		{
do_goto:	
			statestring = ParseStateString(sc);
			if (sc.CheckString ("+"))
			{
				sc.MustGetNumber ();
				statestring += '+';
				statestring += sc.String;
			}
			if (!bag.statedef.SetGotoLabel(statestring))
			{
				sc.ScriptError("GOTO before first state");
			}
		}
		else if (!statestring.CompareNoCase("STOP"))
		{
do_stop:
			if (!bag.statedef.SetStop())
			{
				sc.ScriptError("STOP before first state");
				continue;
			}
		}
		else if (!statestring.CompareNoCase("WAIT") || !statestring.CompareNoCase("FAIL"))
		{
			if (!bag.statedef.SetWait())
			{
				sc.ScriptError("%s before first state", sc.String);
				continue;
			}
		}
		else if (!statestring.CompareNoCase("LOOP"))
		{
			if (!bag.statedef.SetLoop())
			{
				sc.ScriptError("LOOP before first state");
				continue;
			}
		}
		else
		{
			sc.MustGetString();
			if (sc.Compare (":"))
			{
				do
				{
					bag.statedef.AddStateLabel(statestring);
					statestring = ParseStateString(sc);
					if (!statestring.CompareNoCase("GOTO"))
					{
						goto do_goto;
					}
					else if (!statestring.CompareNoCase("STOP"))
					{
						goto do_stop;
					}
					sc.MustGetString ();
				} while (sc.Compare (":"));
//				continue;
			}

			sc.UnGet ();

			if (statestring.Len() != 4)
			{
				sc.ScriptError ("Sprite names must be exactly 4 characters\n");
			}

			state.sprite = GetSpriteIndex(statestring);
			state.Misc1 = state.Misc2 = 0;
			state.ParameterIndex = 0;
			sc.MustGetString();
			statestring = sc.String;

			if (sc.CheckString("RANDOM"))
			{
				int min, max;

				sc.MustGetStringName("(");
				sc.MustGetNumber();
				min = clamp<int>(sc.Number, -1, SHRT_MAX);
				sc.MustGetStringName(",");
				sc.MustGetNumber();
				max = clamp<int>(sc.Number, -1, SHRT_MAX);
				sc.MustGetStringName(")");
				if (min > max)
				{
					swapvalues(min, max);
				}
				state.Tics = min;
				state.TicRange = max - min;
			}
			else if (sc.CheckString("fua_Seconds"))
			{
				// [Doruk-Aksoy] features/subtic: a duration in seconds, as whole tics and a fraction.
				sc.MustGetStringName("(");
				sc.MustGetFloat();
				const zx::subtic::Duration d = zx::subtic::ComputeDurationFromSeconds(sc.Float);
				if (!d.ok)
					sc.ScriptError("A duration must be -1 or at least 0, not %s seconds", sc.String);
				sc.MustGetStringName(")");
				state.Tics = d.tics;
				state.TicFrac = d.frac;
				state.TicRange = 0;
			}
			else if (sc.CheckNumber())
			{
				state.Tics = clamp<int>(sc.Number, -1, SHRT_MAX);
				state.TicRange = 0;
			}
			else
			{
				// [Doruk-Aksoy] features/subtic: a decimal duration in tics.
				sc.MustGetFloat();
				const zx::subtic::Duration d = zx::subtic::ComputeDurationFromTics(sc.Float);
				if (!d.ok)
					sc.ScriptError("A duration must be -1 or at least 0, not %s", sc.String);
				state.Tics = d.tics;
				state.TicFrac = d.frac;
				state.TicRange = 0;
			}

			while (sc.GetString() && (!sc.Crossed || sc.Compare("{")))
			{
				if (sc.Compare("BRIGHT")) 
				{
					state.Fullbright = true;
					continue;
				}
				if (sc.Compare("FAST")) 
				{
					state.Fast = true;
					continue;
				}
				if (sc.Compare("SLOW")) 
				{
					state.Slow = true;
					continue;
				}
				// [Doruk-Aksoy] features/subtic: no speed factor changes this frame's time.
				if (sc.Compare("FUA_NOSCALE"))
				{
					state.NoScale = true;
					continue;
				}
				if (sc.Compare("NODELAY"))
				{
					if (bag.statedef.GetStateLabelIndex(NAME_Spawn) == bag.statedef.GetStateCount())
					{
						state.NoDelay = true;
					}
					else
					{
						sc.ScriptMessage("NODELAY may only be used immediately after Spawn:");
					}
					continue;
				}
				if (sc.Compare("OFFSET"))
				{
					// specify a weapon offset
					sc.MustGetStringName("(");
					sc.MustGetNumber();
					state.Misc1 = sc.Number;
					sc.MustGetStringName (",");
					sc.MustGetNumber();
					state.Misc2 = sc.Number;
					sc.MustGetStringName(")");
					continue;
				}
				if (sc.Compare("LIGHT"))
				{
					sc.MustGetStringName("(");
					do
					{
						sc.MustGetString();
						#ifdef DYNLIGHT
							AddStateLight(&state, sc.String);
						#endif
					}
					while (sc.CheckString(","));
					sc.MustGetStringName(")");
					continue;
				}
				if (sc.Compare("CANRAISE"))
				{
					state.CanRaise = true;
					continue;
				}

				// Make the action name lowercase
				strlwr (sc.String);

				// [Doruk-Aksoy] The frame state(N) counts on from, AddStates' first.
				zx::decorateuzdoom::SetParsingStateIndex(bag.statedef.GetStateCount());

				if (DoActionSpecials(sc, state, bag))
				{
					goto endofstate;
				}

				// [Doruk-Aksoy] features/decorate-blocks: a { } block, its brace on this line or the next (uzdoom@99fc685a01).
				if (sc.Compare("{"))
				{
					zx::decorateblocks::ParseBlockState(sc, bag.Info->Class, state);
					goto endofstate;
				}

				// [rc4l] uzdoom@b2abf224b -- keep the name; sc.String has moved on by the error below.
				FName funcname = FName(sc.String, true);
				PSymbol *sym = bag.Info->Class->Symbols.FindSymbol (funcname, true);
				if (sym != NULL && sym->SymbolType == SYM_ActionFunction)
				{
					PSymbolActionFunction *afd = static_cast<PSymbolActionFunction *>(sym);
					state.SetAction(afd, false);
					state.ParameterIndex = ParseActionParameters(sc, bag.Info->Class, afd, statestring, bag.statedef.GetStateCount());
					goto endofstate;
				}
				// [Doruk-Aksoy] features/decorate-methods: an Actor method as the frame's action, as UZDoom's DECORATE calls one.
				const FName methodname(sc.String);	// [Doruk-Aksoy] funcname is None for a name no table has created yet.
				if (zx::decorateuzdoom::IsActorMethodName(methodname))
				{
					sc.UnGet();
					zx::decorateblocks::ParseCallState(sc, bag.Info->Class, state, !zx::decoratemethods::IsVoidMethod(methodname));
					goto endofstate;
				}
				sc.ScriptError("Invalid state parameter %s\n", sc.String);
			}
			sc.UnGet();
endofstate:
			zx::decorateuzdoom::SetParsingStateIndex(-1);
			if (!bag.statedef.AddStates(&state, statestring))
			{
				sc.ScriptError ("Invalid frame character string '%s'", statestring.GetChars());
			}
		}
	}
	sc.SetEscape(true);	// re-enable escape sequences
}

