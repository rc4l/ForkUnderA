// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-uzdoom/computation/decorateexpr_compute.h"

#include <gtest/gtest.h>

#include <set>
#include <string>

using namespace zx::decorateuzdoom;

TEST(EqualityKind, NumbersCompareAsFloatsOnceEitherSideIsOne)
{
	EXPECT_EQ(kEqCompareInt, ComputeEqualityKind(kEqInt, kEqInt));
	EXPECT_EQ(kEqCompareFloat, ComputeEqualityKind(kEqInt, kEqFloat));
	EXPECT_EQ(kEqCompareFloat, ComputeEqualityKind(kEqFloat, kEqInt));
	EXPECT_EQ(kEqCompareFloat, ComputeEqualityKind(kEqFloat, kEqFloat));
}

TEST(EqualityKind, TwoNamesCompareByNameAStringWithANameAsANameAndTwoStringsByText)
{
	EXPECT_EQ(kEqCompareName, ComputeEqualityKind(kEqName, kEqName));
	EXPECT_EQ(kEqCompareNameText, ComputeEqualityKind(kEqString, kEqName));
	EXPECT_EQ(kEqCompareNameText, ComputeEqualityKind(kEqName, kEqString));
	EXPECT_EQ(kEqCompareText, ComputeEqualityKind(kEqString, kEqString));
}

TEST(EqualityKind, SoundsAndColoursCompareWithTheirOwnKindOrTheTextNamingOne)
{
	EXPECT_EQ(kEqCompareRaw, ComputeEqualityKind(kEqSound, kEqSound));
	EXPECT_EQ(kEqCompareRaw, ComputeEqualityKind(kEqColor, kEqColor));
	EXPECT_EQ(kEqCompareSoundText, ComputeEqualityKind(kEqSound, kEqName));
	EXPECT_EQ(kEqCompareSoundText, ComputeEqualityKind(kEqString, kEqSound));
	EXPECT_EQ(kEqCompareColorText, ComputeEqualityKind(kEqColor, kEqString));
	EXPECT_EQ(kEqCompareColorText, ComputeEqualityKind(kEqName, kEqColor));
	EXPECT_EQ(kEqCompareInvalid, ComputeEqualityKind(kEqSound, kEqInt));
	EXPECT_EQ(kEqCompareInvalid, ComputeEqualityKind(kEqColor, kEqFloat));
	EXPECT_EQ(kEqCompareInvalid, ComputeEqualityKind(kEqSound, kEqColor));
	EXPECT_EQ(kEqCompareInvalid, ComputeEqualityKind(kEqInt, kEqName));
	EXPECT_EQ(kEqCompareInvalid, ComputeEqualityKind(kEqString, kEqFloat));
	EXPECT_EQ(kEqCompareInvalid, ComputeEqualityKind(kEqOther, kEqOther));
}

TEST(EqualityKind, TwoPointersCompareByWhatTheyPointAtAndNotWithANumber)
{
	EXPECT_EQ(kEqComparePointer, ComputeEqualityKind(kEqObject, kEqObject));
	EXPECT_EQ(kEqCompareInvalid, ComputeEqualityKind(kEqObject, kEqInt));
	EXPECT_EQ(kEqCompareInvalid, ComputeEqualityKind(kEqFloat, kEqObject));
	EXPECT_EQ(kEqCompareInvalid, ComputeEqualityKind(kEqObject, kEqOther));
}

TEST(EqualityKind, TwoStatesCompareByWhichStateTheyAreAndNotWithAnActor)
{
	EXPECT_EQ(kEqComparePointer, ComputeEqualityKind(kEqState, kEqState));
	EXPECT_EQ(kEqCompareInvalid, ComputeEqualityKind(kEqState, kEqObject));
	EXPECT_EQ(kEqCompareInvalid, ComputeEqualityKind(kEqInt, kEqState));
}

TEST(EqualityKind, TwoClassesCompareByWhichClassTheyAreAndAClassWithTextByTheClassItNames)
{
	EXPECT_EQ(kEqComparePointer, ComputeEqualityKind(kEqClass, kEqClass));
	EXPECT_EQ(kEqCompareClassText, ComputeEqualityKind(kEqClass, kEqString));
	EXPECT_EQ(kEqCompareClassText, ComputeEqualityKind(kEqName, kEqClass));
	EXPECT_EQ(kEqCompareInvalid, ComputeEqualityKind(kEqClass, kEqObject));
	EXPECT_EQ(kEqCompareInvalid, ComputeEqualityKind(kEqInt, kEqClass));
}

TEST(StateByOffset, CountsOnFromTheFrameWithinTheClassStates)
{
	EXPECT_EQ(5, ComputeStateByOffset(3, 2, 10));
	EXPECT_EQ(3, ComputeStateByOffset(3, 0, 10));
	EXPECT_EQ(9, ComputeStateByOffset(3, 6, 10));
	EXPECT_EQ(-1, ComputeStateByOffset(3, 7, 10));
}

TEST(StateByOffset, HoldsTheOffsetTo0Through32767)
{
	EXPECT_EQ(3, ComputeStateByOffset(3, -4, 10));
	EXPECT_EQ(32767, ComputeStateByOffset(0, 40000, 40000));
	EXPECT_EQ(-1, ComputeStateByOffset(-1, 0, 10));
}

TEST(TextEquals, IsCaseSensitiveAndTakesNullAsEmpty)
{
	EXPECT_TRUE(ComputeTextEquals("Doom", "Doom"));
	EXPECT_FALSE(ComputeTextEquals("Doom", "doom"));
	EXPECT_TRUE(ComputeTextEquals(nullptr, ""));
	EXPECT_TRUE(ComputeTextEquals("", nullptr));
	EXPECT_FALSE(ComputeTextEquals("a", nullptr));
}

TEST(NameTextEquals, IgnoresCaseAndTakesNullAsEmpty)
{
	EXPECT_TRUE(ComputeNameTextEquals("MixedVal", "mixedval"));
	EXPECT_TRUE(ComputeNameTextEquals("user_n", "USER_N"));
	EXPECT_FALSE(ComputeNameTextEquals("user_n", "user_m"));
	EXPECT_FALSE(ComputeNameTextEquals("user", "user_n"));
	EXPECT_FALSE(ComputeNameTextEquals("user_n", "user"));
	EXPECT_TRUE(ComputeNameTextEquals(nullptr, ""));
	EXPECT_TRUE(ComputeNameTextEquals("", nullptr));
}

TEST(OldActorMethod, OnlyTheOlderFunctionsUZDoomsActorHasAsMethods)
{
	EXPECT_TRUE(ComputeIsOldActorMethod("CheckClass"));
	EXPECT_TRUE(ComputeIsOldActorMethod("ispointerequal"));
	EXPECT_TRUE(ComputeIsOldActorMethod("OVERLAYID"));
	EXPECT_FALSE(ComputeIsOldActorMethod("Sin"));
	EXPECT_FALSE(ComputeIsOldActorMethod("Sqrt"));
	EXPECT_FALSE(ComputeIsOldActorMethod(""));
}

TEST(ArrayIndex, InsideFromZeroToOneBeforeTheSize)
{
	EXPECT_TRUE(ComputeArrayIndexInBounds(0, 3));
	EXPECT_TRUE(ComputeArrayIndexInBounds(2, 3));
	EXPECT_FALSE(ComputeArrayIndexInBounds(3, 3));
	EXPECT_FALSE(ComputeArrayIndexInBounds(-1, 3));
	EXPECT_FALSE(ComputeArrayIndexInBounds(0, 0));
}

TEST(RuntimeFault, NamesTheClassAndTheScriptLineWhenKnown)
{
	EXPECT_EQ("Division by 0 in class ZxProbe (\"mod.pk3:decorate.txt\" line 12)", ComputeRuntimeFaultText("Division by 0", "ZxProbe", "mod.pk3:decorate.txt", 12));
	EXPECT_EQ("Division by 0 in class ZxProbe", ComputeRuntimeFaultText("Division by 0", "ZxProbe", "", 0));
	EXPECT_EQ("Division by 0 (\"a.txt\" line 3)", ComputeRuntimeFaultText("Division by 0", nullptr, "a.txt", 3));
	EXPECT_EQ("Division by 0", ComputeRuntimeFaultText("Division by 0", "", nullptr, 0));
}

TEST(ColorText, ABloodOrStencilColourMatchesItsTextWhateverItsAlphaByteHolds)
{
	EXPECT_TRUE(ComputeColorTextEquals(0xFFFF0000u, 0x00FF0000u));
	EXPECT_TRUE(ComputeColorTextEquals(0x05FF0000u, 0x00FF0000u));
	EXPECT_FALSE(ComputeColorTextEquals(0xFFFF0000u, 0x00FE0000u));
	EXPECT_FALSE(ComputeColorTextEquals(0xFF00FF00u, 0x000000FFu));
	EXPECT_TRUE(ComputeColorTextEquals(0, 0));
}

TEST(ColorText, DigitsReadAsAColourOnlyInTheFormsTheParserTakes)
{
	EXPECT_TRUE(ComputeColorDigitsReadable("#f00"));
	EXPECT_TRUE(ComputeColorDigitsReadable("#ff0000"));
	EXPECT_TRUE(ComputeColorDigitsReadable("ff0000"));
	EXPECT_TRUE(ComputeColorDigitsReadable("ff 00 00"));
	EXPECT_TRUE(ComputeColorDigitsReadable(" f\t0 0 "));
	EXPECT_FALSE(ComputeColorDigitsReadable("#ff00"));
	EXPECT_FALSE(ComputeColorDigitsReadable("#gg0000"));
	EXPECT_FALSE(ComputeColorDigitsReadable("ff 00 00 00"));
	EXPECT_FALSE(ComputeColorDigitsReadable("redd"));
	EXPECT_FALSE(ComputeColorDigitsReadable("  "));
	EXPECT_FALSE(ComputeColorDigitsReadable(""));
	EXPECT_FALSE(ComputeColorDigitsReadable(nullptr));
}

TEST(MissingJump, IsToldOncePerClassAndLabelAndAgainAfterAReload)
{
	std::set<std::string> told;
	EXPECT_EQ("Jump target 'MRocket2' not found in TangoCyberBaron\n", ComputeMissingJumpText(told, "MRocket2", "TangoCyberBaron"));
	EXPECT_EQ("", ComputeMissingJumpText(told, "MRocket2", "TangoCyberBaron"));
	EXPECT_EQ("Jump target 'Death.Fire' not found in TangoCyberBaron\n", ComputeMissingJumpText(told, "Death.Fire", "TangoCyberBaron"));
	EXPECT_EQ("Jump target 'MRocket2' not found in BaronOfHell\n", ComputeMissingJumpText(told, "MRocket2", "BaronOfHell"));
	EXPECT_EQ("", ComputeMissingJumpText(told, "MRocket2", "TangoCyberBaron"));
	told.clear();
	EXPECT_EQ("Jump target 'MRocket2' not found in TangoCyberBaron\n", ComputeMissingJumpText(told, "MRocket2", "TangoCyberBaron"));
}
