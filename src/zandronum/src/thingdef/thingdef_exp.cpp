/*
** thingdef_exp.cpp
**
** Expression parsing for DECORATE
**
**---------------------------------------------------------------------------
** Copyright 2005 Jan Cholasta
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
#include "sc_man.h"
#include "tarray.h"
#include "templates.h"
#include "cmdlib.h"
#include "i_system.h"
#include "m_random.h"
#include "a_pickups.h"
#include "thingdef.h"
#include "p_lnspec.h"
#include "doomstat.h"
#include "thingdef_exp.h"
#include "features/decorate-uzdoom/decorateexpr.h"
#include "features/decorate-uzdoom/implicitpointers.h"
#include "features/decorate-blocks/blocks.h"
#include "features/decorate-methods/methods.h"
#include "features/decorate-uzdoom/computation/clientrandom_compute.h"

FRandom pr_exrandom ("EX_Random");
extern FRandom pr_crandom;	// [Doruk-Aksoy] crandom's stream when it names none (m_random.cpp)

//
// ParseExpression
// [GRB] Parses an expression and stores it into Expression array
//

static FxExpression *ParseExpressionM (FScanner &sc, const PClass *cls);
static FxExpression *ParseExpressionL (FScanner &sc, const PClass *cls);
static FxExpression *ParseExpressionK (FScanner &sc, const PClass *cls);
static FxExpression *ParseExpressionJ (FScanner &sc, const PClass *cls);
static FxExpression *ParseExpressionI (FScanner &sc, const PClass *cls);
static FxExpression *ParseExpressionH (FScanner &sc, const PClass *cls);
static FxExpression *ParseExpressionG (FScanner &sc, const PClass *cls);
static FxExpression *ParseExpressionF (FScanner &sc, const PClass *cls);
static FxExpression *ParseExpressionE (FScanner &sc, const PClass *cls);
static FxExpression *ParseExpressionD (FScanner &sc, const PClass *cls);
static FxExpression *ParseExpressionC (FScanner &sc, const PClass *cls);
static FxExpression *ParseExpressionB (FScanner &sc, const PClass *cls);
static FxExpression *ParseExpressionA (FScanner &sc, const PClass *cls);
static FxExpression *ParseExpression0 (FScanner &sc, const PClass *cls);

// [Doruk-Aksoy] Whether a class's own constant or variable has the name, which UZDoom's lookup finds before Actor's method.
static bool IsClassValueName (const PClass *cls, FName name)
{
	PSymbol *sym = cls != NULL ? cls->Symbols.FindSymbol(name, true) : NULL;
	return sym != NULL && sym->SymbolType != SYM_ActionFunction;
}

// [Doruk-Aksoy] uzdoom@62afe5f0a9: an argument read as UZDoom's ParseParameter reads its parameter: a word for a name, class or cvar, a state label quoted or as a frame offset.
static FxExpression *ParseCallArgument (FScanner &sc, const PClass *cls, FName identifier, unsigned index)
{
	if ((index == 0 && zx::decorateuzdoom::TakesNameFirst(identifier)) || zx::decoratemethods::ArgumentIsWord(identifier, index))
	{
		sc.SetEscape(true);
		sc.MustGetString();
		sc.SetEscape(false);
		ExpVal word;
		word.Type = VAL_Name;
		word.Int = FName(sc.String);
		word.String = sc.String;
		return new FxConstant(word, sc);
	}
	if (zx::decoratemethods::ArgumentIsStateLabel(identifier, index))
	{
		if (sc.CheckToken(TK_StringConst))
		{
			ExpVal label;
			label.Type = VAL_Name;
			label.Int = FName(sc.String);
			label.String = sc.String;
			return new FxConstant(label, sc);
		}
		FxExpression *offset = zx::decorateuzdoom::CreateJumpOffset(ParseExpression (sc, const_cast<PClass *>(cls)), sc);
		if (offset == NULL)
			sc.ScriptError("A state label outside a frame's action must be quoted");
		return offset;
	}
	return ParseExpressionM (sc, cls);
}

// [Doruk-Aksoy] A call's arguments, its '(' already read, through its ')'.
static FxExpression *ParseCallArguments (FScanner &sc, const PClass *cls, FName identifier)
{
	FArgumentList *args = NULL;
	try
	{
		if (!sc.CheckToken(')'))
		{
			args = new FArgumentList;
			do
			{
				args->Push(ParseCallArgument (sc, cls, identifier, args->Size()));
			}
			while (sc.CheckToken(','));
			sc.MustGetToken(')');
		}
		return new FxFunctionCall(NULL, identifier, args, sc);
	}
	catch (...)
	{
		delete args;
		throw;
	}
}

// [Doruk-Aksoy] A call whose name and '(' a parameter parser has read already, resolved as ParseExpression resolves.
FxExpression *ParseFunctionCall (FScanner &sc, PClass *cls, FName name)
{
	FxExpression *data = ParseCallArguments (sc, cls, name);
	FCompileContext ctx(cls, true);
	ctx.selfAmbiguous = StateParams.ParsingSelfAmbiguous();
	return data->Resolve(ctx);
}

FxExpression *ParseExpression (FScanner &sc, PClass *cls)
{
	FxExpression *data = ParseExpressionM (sc, cls);

	FCompileContext ctx;
	ctx.cls = cls;
	ctx.lax = true;
	// [Doruk-Aksoy] A state's parameter resolves as it is parsed, in the use of the States block around it.
	ctx.selfAmbiguous = StateParams.ParsingSelfAmbiguous();
	data = data->Resolve(ctx);

	return data;
}

FxExpression *ParseExpressionUnresolved (FScanner &sc, PClass *cls)
{
	return ParseExpressionM (sc, cls);
}

static FxExpression *ParseExpressionM (FScanner &sc, const PClass *cls)
{
	FxExpression *condition = ParseExpressionL (sc, cls);

	if (sc.CheckToken('?'))
	{
		FxExpression *truex = ParseExpressionM (sc, cls);
		sc.MustGetToken(':');
		FxExpression *falsex = ParseExpressionM (sc, cls);
		return new FxConditional(condition, truex, falsex);
	}
	// [Doruk-Aksoy] uzdoom@62afe5f0a9: a { } block assigns, right to left, at the lowest precedence.
	if (zx::decorateblocks::InBlock() && sc.GetToken())
	{
		if (zx::decorateblocks::IsAssignToken(sc.TokenType))
		{
			const int token = sc.TokenType;
			FScriptPosition pos(sc);
			return zx::decorateblocks::MakeAssignment(condition, token, ParseExpressionM (sc, cls), pos);
		}
		sc.UnGet();
	}
	return condition;
}

static FxExpression *ParseExpressionL (FScanner &sc, const PClass *cls)
{
	FxExpression *tmp = ParseExpressionK (sc, cls);

	while (sc.CheckToken(TK_OrOr))
	{
		FxExpression *right = ParseExpressionK (sc, cls);
		tmp = new FxBinaryLogical(TK_OrOr, tmp, right);
	}
	return tmp;
}

static FxExpression *ParseExpressionK (FScanner &sc, const PClass *cls)
{
	FxExpression *tmp = ParseExpressionJ (sc, cls);

	while (sc.CheckToken(TK_AndAnd))
	{
		FxExpression *right = ParseExpressionJ (sc, cls);
		tmp = new FxBinaryLogical(TK_AndAnd, tmp, right);
	}
	return tmp;
}

static FxExpression *ParseExpressionJ (FScanner &sc, const PClass *cls)
{
	FxExpression *tmp = ParseExpressionI (sc, cls);

	while (sc.CheckToken('|'))
	{
		FxExpression *right = ParseExpressionI (sc, cls);
		tmp = new FxBinaryInt('|', tmp, right);
	}
	return tmp;
}

static FxExpression *ParseExpressionI (FScanner &sc, const PClass *cls)
{
	FxExpression *tmp = ParseExpressionH (sc, cls);

	while (sc.CheckToken('^'))
	{
		FxExpression *right = ParseExpressionH (sc, cls);
		tmp = new FxBinaryInt('^', tmp, right);
	}
	return tmp;
}

static FxExpression *ParseExpressionH (FScanner &sc, const PClass *cls)
{
	FxExpression *tmp = ParseExpressionG (sc, cls);

	while (sc.CheckToken('&'))
	{
		FxExpression *right = ParseExpressionG (sc, cls);
		tmp = new FxBinaryInt('&', tmp, right);
	}
	return tmp;
}

static FxExpression *ParseExpressionG (FScanner &sc, const PClass *cls)
{
	FxExpression *tmp = ParseExpressionF (sc, cls);

	while (sc.GetToken() && (sc.TokenType == TK_Eq || sc.TokenType == TK_Neq))
	{
		int token = sc.TokenType;
		FxExpression *right = ParseExpressionF (sc, cls);
		tmp = new FxCompareEq(token, tmp, right);
	}
	if (!sc.End) sc.UnGet();
	return tmp;
}

static FxExpression *ParseExpressionF (FScanner &sc, const PClass *cls)
{
	FxExpression *tmp = ParseExpressionE (sc, cls);

	while (sc.GetToken() && (sc.TokenType == '<' || sc.TokenType == '>' || sc.TokenType == TK_Leq || sc.TokenType == TK_Geq))
	{
		int token = sc.TokenType;
		FxExpression *right = ParseExpressionE (sc, cls);
		tmp = new FxCompareRel(token, tmp, right);
	}
	if (!sc.End) sc.UnGet();
	return tmp;
}

static FxExpression *ParseExpressionE (FScanner &sc, const PClass *cls)
{
	FxExpression *tmp = ParseExpressionD (sc, cls);

	while (sc.GetToken() && (sc.TokenType == TK_LShift || sc.TokenType == TK_RShift || sc.TokenType == TK_URShift))
	{
		int token = sc.TokenType;
		FxExpression *right = ParseExpressionD (sc, cls);
		tmp = new FxBinaryInt(token, tmp, right);
	}
	if (!sc.End) sc.UnGet();
	return tmp;
}

static FxExpression *ParseExpressionD (FScanner &sc, const PClass *cls)
{
	FxExpression *tmp = ParseExpressionC (sc, cls);

	while (sc.GetToken() && (sc.TokenType == '+' || sc.TokenType == '-'))
	{
		int token = sc.TokenType;
		FxExpression *right = ParseExpressionC (sc, cls);
		tmp = new FxAddSub(token, tmp, right);
	}
	if (!sc.End) sc.UnGet();
	return tmp;
}

static FxExpression *ParseExpressionC (FScanner &sc, const PClass *cls)
{
	FxExpression *tmp = ParseExpressionB (sc, cls);

	while (sc.GetToken() && (sc.TokenType == '*' || sc.TokenType == '/' || sc.TokenType == '%'))
	{
		int token = sc.TokenType;
		FxExpression *right = ParseExpressionB (sc, cls);
		tmp = new FxMulDiv(token, tmp, right);
	}
	if (!sc.End) sc.UnGet();
	return tmp;
}

static FxExpression *ParseExpressionB (FScanner &sc, const PClass *cls)
{
	sc.GetToken();
	switch(sc.TokenType)
	{
	case '~':
		return new FxUnaryNotBitwise(ParseExpressionA (sc, cls));

	case '!':
		return new FxUnaryNotBoolean(ParseExpressionA (sc, cls));

	case '-':
		return new FxMinusSign(ParseExpressionA (sc, cls));

	case '+':
		return new FxPlusSign(ParseExpressionA (sc, cls));

	case TK_Incr:
	case TK_Decr:
		// [Doruk-Aksoy] uzdoom@62afe5f0a9: ++ and -- before a user variable in a { } block.
		if (zx::decorateblocks::InBlock())
		{
			const int token = sc.TokenType;
			FScriptPosition pos(sc);
			return zx::decorateblocks::MakeIncrDecr(ParseExpressionA (sc, cls), token, true, pos);
		}
		sc.UnGet();
		return ParseExpressionA (sc, cls);

	default:
		sc.UnGet();
		return ParseExpressionA (sc, cls);
	}
}

//==========================================================================
//
//	ParseExpressionB
//
//==========================================================================

static FxExpression *ParseExpressionA (FScanner &sc, const PClass *cls)
{
	FxExpression *base_expr = ParseExpression0 (sc, cls);

	while(1)
	{
		FScriptPosition pos(sc);

		// [Doruk-Aksoy] self.x, invoker.x and stateinfo.x, as ZScript reads them; UZDoom's DECORATE has no '.' after a value.
		if (sc.CheckToken('.'))
		{
			sc.MustGetToken(TK_Identifier);
			base_expr = zx::decorateuzdoom::CreateImplicitMember(base_expr, FName(sc.String), pos);
		}
		else
#if 0
		if (sc.CheckToken('.'))
		{
			if (sc.CheckToken(TK_Default))
			{
				sc.MustGetToken('.');
				base_expr = new FxClassDefaults(base_expr, pos);
			}
			sc.MustGetToken(TK_Identifier);

			FName FieldName = sc.String;
			pos = sc;
			/* later!
			if (SC_CheckToken('('))
			{
				if (base_expr->IsDefaultObject())
				{
					SC_ScriptError("Cannot call methods for default.");
				}
				base_expr = ParseFunctionCall(base_expr, FieldName, false, false, pos);
			}
			else
			*/
			{
				base_expr = new FxDotIdentifier(base_expr, FieldName, pos);
			}
		}
		else 
#endif
			if (sc.CheckToken('['))
		{
			FxExpression *index = ParseExpressionM(sc, cls);
			sc.MustGetToken(']');
			base_expr = new FxArrayElement(base_expr, index);
		}
		// [Doruk-Aksoy] uzdoom@62afe5f0a9: ++ and -- after a user variable in a { } block.
		else if (zx::decorateblocks::InBlock() && (sc.CheckToken(TK_Incr) || sc.CheckToken(TK_Decr)))
		{
			base_expr = zx::decorateblocks::MakeIncrDecr(base_expr, sc.TokenType, false, pos);
		}
		else break;
	} 

	return base_expr;
}


// [Doruk-Aksoy] uzdoom@597b06ae52: one parse for random and its family and crandom's twins, which draw on the client streams.
static FxExpression *ParseRandomCall (FScanner &sc, const PClass *cls, zx::decorateuzdoom::RandomFunction fn)
{
	FRandom *rng = fn.client ? &pr_crandom : &pr_exrandom;

	if (sc.CheckToken('['))
	{
		sc.MustGetToken(TK_Identifier);
		rng = FRandom::StaticFindRNG(sc.String, fn.client);
		sc.MustGetToken(']');
	}
	sc.MustGetToken('(');

	if (fn.kind == zx::decorateuzdoom::kRandom2)
	{
		FxExpression *mask = NULL;

		if (!sc.CheckToken(')'))
		{
			mask = ParseExpressionM(sc, cls);
			sc.MustGetToken(')');
		}
		return new FxRandom2(rng, mask, sc);
	}
	if (fn.kind == zx::decorateuzdoom::kRandomPick || fn.kind == zx::decorateuzdoom::kRandomFloatPick)
	{
		TArray<FxExpression*> list;

		for (;;)
		{
			list.Push(ParseExpressionM(sc, cls));
			if (sc.CheckToken(')'))
				break;
			sc.MustGetToken(',');
		}
		return new FxRandomPick(rng, list, fn.kind == zx::decorateuzdoom::kRandomFloatPick, sc);
	}

	FxExpression *min = ParseExpressionM (sc, cls);
	sc.MustGetToken(',');
	FxExpression *max = ParseExpressionM (sc, cls);
	sc.MustGetToken(')');

	if (fn.kind == zx::decorateuzdoom::kRandomFloat)
		return new FxFRandom(rng, min, max, sc);
	return new FxRandom(rng, min, max, sc);
}

static FxExpression *ParseExpression0 (FScanner &sc, const PClass *cls)
{
	FScriptPosition scpos(sc);
	if (sc.CheckToken('('))
	{
		FxExpression *data = ParseExpressionM (sc, cls);
		sc.MustGetToken(')');
		return data;
	}
	else if (sc.CheckToken(TK_True))
	{
		return new FxConstant(1, scpos);
	}
	else if (sc.CheckToken(TK_False))
	{
		return new FxConstant(0, scpos);
	}
	else if (sc.CheckToken(TK_IntConst))
	{
		return new FxConstant(sc.Number, scpos);
	}
	else if (sc.CheckToken(TK_FloatConst))
	{
		return new FxConstant(sc.Float, scpos);
	}
	// [Doruk-Aksoy] uzdoom@2ef51d0d50: bool(x), int(x) and float(x) casts, a bool one being !!x.
	else if (sc.CheckToken(TK_Bool) || sc.CheckToken(TK_Int) || sc.CheckToken(TK_Float))
	{
		const int type = sc.TokenType;
		sc.MustGetToken('(');
		FxExpression *exp = ParseExpressionM(sc, cls);
		sc.MustGetToken(')');
		if (type == TK_Bool)
			return new FxUnaryNotBoolean(new FxUnaryNotBoolean(exp));
		if (type == TK_Int)
			return new FxIntCast(exp);
		return new FxFloatCast(exp);
	}
	else if (sc.CheckToken(TK_NameConst))
	{
		return new FxConstant(sc.Name, scpos);
	}
	else if (sc.CheckToken(TK_StringConst))
	{
		// String parameters are converted to names. Technically, this should be
		// done at a higher level, as needed, but since no functions take string
		// arguments and ACS_NamedExecuteWithResult/CallACS need names, this is
		// a cheap way to get them working when people use "name" instead of 'name'.
		// [Doruk-Aksoy] It keeps its own spelling too, for a string comparison.
		ExpVal literal;
		literal.Type = VAL_Name;
		literal.Int = FName(sc.String);
		literal.String = sc.String;
		return new FxConstant(literal, scpos);
	}
	// [Doruk-Aksoy] uzdoom@597b06ae52: random, frandom, randompick, frandompick and random2, the keywords of the family.
	else if (sc.CheckToken(TK_Random) || sc.CheckToken(TK_FRandom) || sc.CheckToken(TK_RandomPick) || sc.CheckToken(TK_FRandomPick) || sc.CheckToken(TK_Random2))
	{
		return ParseRandomCall(sc, cls, zx::decorateuzdoom::ComputeRandomFunction(sc.String));
	}
	else if (sc.CheckToken(TK_Abs))
	{
		sc.MustGetToken('(');
		FxExpression *x = ParseExpressionM (sc, cls);
		sc.MustGetToken(')');
		return new FxAbs(x); 
	}
	else if (sc.CheckToken(TK_State))
	{
		// [Doruk-Aksoy] uzdoom@62afe5f0a9: state("Label"), state("") or state("None") for none, or state(N) frames on.
		sc.MustGetToken('(');
		FxExpression *exp;
		if (sc.CheckToken(TK_StringConst))
		{
			exp = (sc.String[0] == 0 || sc.Compare("None")) ? static_cast<FxExpression *>(new FxConstant((FState *)NULL, sc))
				: static_cast<FxExpression *>(new FxMultiNameState(sc.String, sc));
		}
		else
		{
			exp = zx::decorateuzdoom::CreateStateByOffset(ParseExpressionM(sc, cls), sc);
			if (exp == NULL)
				sc.ScriptError("state(N) is only allowed in a frame's action");
		}
		sc.MustGetToken(')');
		return exp;
	}
	else if (sc.CheckToken(TK_Identifier))
	{
		FName identifier = FName(sc.String);
		// [Doruk-Aksoy] uzdoom@597b06ae52: crandom and its family are names, not keywords, so a lump's own crandom stays a name.
		zx::decorateuzdoom::RandomFunction random = zx::decorateuzdoom::ComputeRandomFunction(sc.String);
		if (random.client && (sc.CheckToken('[') || sc.CheckToken('(')))
		{
			sc.UnGet();
			return ParseRandomCall(sc, cls, random);
		}
		// [Doruk-Aksoy] uzdoom@62afe5f0a9: an action function named in a { } block is a call, with or without its parentheses.
		if (FxExpression *action = zx::decorateblocks::ParseActionCall(sc, cls, identifier))
		{
			return action;
		}
		if (sc.CheckToken('('))
		{
			return zx::decorateblocks::GateSpecialCall(identifier, ParseCallArguments(sc, cls, identifier));
		}
		// [Doruk-Aksoy] uzdoom@62afe5f0a9: an actor method named without parentheses is a call with none, as in GetSpawnHealth/2, unless a constant or variable of the class has its name.
		else if (zx::decorateuzdoom::IsActorMethodName(identifier) && !IsClassValueName(cls, identifier))
		{
			return new FxFunctionCall(NULL, identifier, new FArgumentList, sc);
		}
		// [Doruk-Aksoy] invoker and stateinfo, the pointers UZDoom's action functions take, read in any expression of a state.
		else if (FxExpression *implicit = zx::decorateuzdoom::CreateImplicitPointer(identifier, sc))
		{
			return implicit;
		}
		else
		{
			return new FxIdentifier(identifier, sc);
		}
	}
	else if (sc.CheckToken(TK_Self))
	{
		return zx::decorateuzdoom::CreateSelfPointer(sc);
	}
	else
	{
		FString tokname = sc.TokenName(sc.TokenType, sc.String);
		sc.ScriptError ("Unexpected token %s", tokname.GetChars());
	}
	return NULL;
}


